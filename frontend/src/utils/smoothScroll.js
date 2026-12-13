// @limnixz
const smoothing = 90;
const lineHeight = 16;
const settleDistance = 0.4;
const shrinkTime = 340;

const states = new WeakMap();

const axes = {
    y: { scroll: "scrollTop", size: "scrollHeight", client: "clientHeight", overflow: "overflowY" },
    x: { scroll: "scrollLeft", size: "scrollWidth", client: "clientWidth", overflow: "overflowX" },
};

const toPixels = (delta, mode, page) => (mode === 1 ? delta * lineHeight : mode === 2 ? delta * page : delta);

function scrollerFor(start, axis, delta) {
    const a = axes[axis];
    for (let element = start; element && element !== document.documentElement; element = element.parentElement) {
        if (!(element instanceof HTMLElement)) continue;
        if (element === document.body) continue;
        const overflow = getComputedStyle(element)[a.overflow];
        if (overflow !== "auto" && overflow !== "scroll") continue;
        const max = element[a.size] - element[a.client];
        if (max <= 1) continue;
        const position = element[a.scroll];
        if ((delta < 0 && position > 0) || (delta > 0 && position < max - 1)) return element;
    }
    return null;
}

function stateFor(element) {
    let state = states.get(element);
    if (!state) {
        state = { y: null, x: null, frame: 0, last: 0 };
        states.set(element, state);
    }
    return state;
}

function step(element, state, now) {
    const dt = Math.min(64, now - state.last || 16);
    state.last = now;
    const ease = 1 - Math.exp(-dt / smoothing);
    let moving = false;

    for (const axis of ["y", "x"]) {
        const track = state[axis];
        if (!track) continue;
        const a = axes[axis];
        const max = element[a.size] - element[a.client];
        track.target = Math.max(0, Math.min(max, track.target));
        const remaining = track.target - track.position;
        if (Math.abs(remaining) <= settleDistance) {
            track.position = track.target;
            element[a.scroll] = track.target;
            state[axis] = null;
            continue;
        }
        track.position += remaining * ease;
        element[a.scroll] = track.position;
        track.written = element[a.scroll];
        moving = true;
    }

    state.frame = moving ? requestAnimationFrame((time) => step(element, state, time)) : 0;
}

function push(element, axis, delta) {
    const state = stateFor(element);
    const a = axes[axis];
    const current = element[a.scroll];
    let track = state[axis];
    if (!track || Math.abs(current - track.written) > 1.5) {
        track = state[axis] = { position: current, target: current, written: current };
    }
    track.target += delta;
    if (!state.frame) {
        state.last = performance.now();
        state.frame = requestAnimationFrame((time) => step(element, state, time));
    }
}

function onWheel(event) {
    if (event.defaultPrevented || event.ctrlKey || event.metaKey) return;
    if (!(event.target instanceof Element)) return;
    const panel = event.target.closest("[data-solid]");
    if (!panel) return;

    let deltaX = event.deltaX;
    let deltaY = event.deltaY;
    if (event.shiftKey && !deltaX) [deltaX, deltaY] = [deltaY, 0];

    for (const [axis, raw] of [["y", deltaY], ["x", deltaX]]) {
        if (!raw) continue;
        const scroller = scrollerFor(event.target, axis, raw);
        if (!scroller || !panel.contains(scroller)) continue;
        push(scroller, axis, toPixels(raw, event.deltaMode, scroller[axes[axis].client]));
    }
    event.preventDefault();
}

export function revealEnd(element, { padding = 12, duration = 340 } = {}) {
    if (!element) return () => {};
    const a = axes.y;
    let scroller = null;
    for (let parent = element.parentElement; parent && parent !== document.documentElement; parent = parent.parentElement) {
        const overflow = getComputedStyle(parent)[a.overflow];
        if (overflow === "auto" || overflow === "scroll") {
            scroller = parent;
            break;
        }
    }
    if (!scroller) return () => {};

    const targetOf = () => {
        const track = stateFor(scroller).y;
        return track && Math.abs(scroller.scrollTop - track.written) <= 1.5 ? track.target : scroller.scrollTop;
    };
    const origin = targetOf();
    let moved = false;
    let cancelled = false;

    const started = performance.now();
    const follow = (now) => {
        if (cancelled || !element.isConnected) return;
        const hidden = element.getBoundingClientRect().bottom - (scroller.getBoundingClientRect().bottom - padding);
        if (hidden > 1) {
            const base = targetOf();
            const wanted = scroller.scrollTop + hidden;
            if (wanted > base) {
                moved = true;
                push(scroller, "y", wanted - base);
            }
        }
        if (now - started < duration) requestAnimationFrame(follow);
    };
    follow(started);

    return () => {
        cancelled = true;
        if (!moved || !scroller.isConnected || scroller.scrollTop < origin - 1) return;

        const basePadding = parseFloat(getComputedStyle(scroller).paddingBottom) || 0;
        const total = scroller.scrollHeight;
        let padding = basePadding;
        const begin = performance.now();

        const hold = (now) => {
            const natural = scroller.scrollHeight - (padding - basePadding);
            padding = basePadding + Math.max(0, total - natural);
            scroller.style.paddingBottom = `${padding}px`;
            if (now - begin < shrinkTime || stateFor(scroller).y) {
                requestAnimationFrame(hold);
                return;
            }
            scroller.style.paddingBottom = "";
            scroller.dispatchEvent(new Event("scroll"));
        };
        hold(begin);
        push(scroller, "y", origin - targetOf());
    };
}

export function centerInScroller(element) {
    if (!element) return;
    const a = axes.y;
    let scroller = null;
    for (let parent = element.parentElement; parent && parent !== document.documentElement; parent = parent.parentElement) {
        const overflow = getComputedStyle(parent)[a.overflow];
        if (overflow === "auto" || overflow === "scroll") {
            scroller = parent;
            break;
        }
    }
    if (!scroller || scroller[a.size] - scroller[a.client] <= 1) return;

    const box = element.getBoundingClientRect();
    const view = scroller.getBoundingClientRect();
    const track = stateFor(scroller).y;
    const pending = track && Math.abs(scroller.scrollTop - track.written) <= 1.5 ? track.target - scroller.scrollTop : 0;
    const delta = box.top - view.top - (view.height - box.height) / 2 - pending;
    if (Math.abs(delta) > 1) push(scroller, "y", delta);
}

let installed = false;

export function installSmoothScroll() {
    if (installed || typeof document === "undefined") return;
    if (window.matchMedia?.("(prefers-reduced-motion: reduce)").matches) return;
    installed = true;
    document.addEventListener("wheel", onWheel, { capture: true, passive: false });
}
