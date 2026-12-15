// @limnixz
import { Fragment, useEffect, useLayoutEffect, useRef, useState } from "react";
import { features, formatFeatureText } from "../utils/features";
import { centerInScroller, revealEnd } from "../utils/smoothScroll";
import { usePlayers } from "../utils/usePlayers";
import { Button } from "./Button";
import { Divider } from "./Divider";
import { Dropdown } from "./Dropdown";
import { PlayerList } from "./PlayerList";
import { Slider } from "./Slider";
import { Switch } from "./Switch";
import { TextField } from "./TextField";
import { KeybindField } from "./KeybindField";
import { recentCommits } from "../utils/update";

const labelClass = "text-xs text-text-white";
const mutedClass = "text-xs text-text-white/60";

const minColumnWidth = 140;
const columnGap = 12;
const dividerWidth = 1.6;
const bodyPaddingX = 20;
const fill = "minmax(0,1fr)";
const fadeHeight = 44;
const fadeDuration = 300;

const focusDelay = 340;

function flashElement(element) {
    element.classList.remove("feature-flash");
    void element.offsetWidth;
    element.classList.add("feature-flash");
    const done = (event) => {
        if (event.animationName !== "feature-flash") return;
        element.classList.remove("feature-flash");
        element.removeEventListener("animationend", done);
    };
    element.addEventListener("animationend", done);
}

function useWidth(ref) {
    const [width, setWidth] = useState(0);
    useLayoutEffect(() => {
        const element = ref.current;
        if (!element) return;
        const measure = () => setWidth(element.clientWidth);
        measure();
        const observer = new ResizeObserver(measure);
        observer.observe(element);
        return () => observer.disconnect();
    }, [ref]);
    return width;
}

function columnCountFor(width, wanted) {
    if (!width) return wanted;
    const gaps = 2 * columnGap + dividerWidth;
    const fits = Math.floor((width - bodyPaddingX + gaps) / (minColumnWidth + gaps));
    return Math.max(1, Math.min(wanted, fits));
}

function regroup(columns, count) {
    if (count >= columns.length) return columns;
    const groups = Array.from({ length: count }, () => []);
    columns.forEach((column, index) => groups[Math.floor((index * count) / columns.length)].push(...column));
    return groups;
}

function SubSwitches({ open, children }) {
    const ref = useRef(null);
    const wasOpen = useRef(open);
    const undo = useRef(null);

    useEffect(() => {
        if (open === wasOpen.current) return;
        wasOpen.current = open;
        if (open) {
            undo.current = revealEnd(ref.current.closest("[data-group]") ?? ref.current);
        } else {
            undo.current?.();
            undo.current = null;
        }
    }, [open]);

    return (
        <div
            ref={ref}
            inert={!open}
            aria-hidden={!open}
            className={`grid transition-[grid-template-rows] duration-300 ease-slow ${
                open ? "grid-rows-[1fr]" : "pointer-events-none grid-rows-[0fr]"
            }`}
        >
            <div className="min-h-0 overflow-hidden">{children}</div>
        </div>
    );
}

const staggerStart = 60;
const staggerIn = 45;
const staggerOut = 20;

const staggerDelay = (open, index, count) => (open ? staggerStart + index * staggerIn : (count - 1 - index) * staggerOut);

function Staggered({ open, index, count, bare = false, featureId, children }) {
    if (bare) {
        return (
            <div data-feature={featureId} className="feature-target min-w-0">
                {children}
            </div>
        );
    }
    return (
        <div
            data-feature={featureId}
            className={`feature-target min-w-0 origin-center transition-[opacity,scale,filter] duration-250 ease-slow ${
                open ? "scale-100 opacity-100 blur-none" : "scale-105 opacity-0 blur-xs"
            }`}
            style={{ transitionDelay: `${staggerDelay(open, index, count)}ms` }}
        >
            {children}
        </div>
    );
}

function PlayerDropdown({ value, onChange, visible, delay }) {
    const players = usePlayers(visible);

    const entries = value && !players.some((player) => player.username === value) ? [{ username: value, headshot: "" }, ...players] : players;
    const options = [{ value: "", label: "none" }, ...entries.map((player) => ({ value: player.username, label: player.username, image: player.headshot }))];

    return <Dropdown size="sm" fullWidth options={options} value={value} onChange={onChange} visible={visible} delay={delay} />;
}

function SwitchSection({ section: base, read, write, flag }) {
    const swapped = Boolean(base.altWhen && flag(base.altWhen));
    const pick = (item) => ({ ...(swapped && item.alt ? { ...item, ...item.alt } : item), baseId: item.id });
    const section = pick(base);
    const children = base.children?.map(pick);
    const on = read(section);
    return (
        <div className="flex shrink-0 flex-col">
            <div className="flex min-w-0 items-center justify-between gap-2">
                <div data-feature={base.id} className="feature-target w-fit min-w-0 max-w-full">
                    <Switch label={section.label} checked={on} onChange={(next) => write(section, next)} />
                </div>
                {section.hotkey && (
                    <KeybindField compact label={`${section.label} toggle key`} value={read(section.hotkey)} onChange={(next) => write(section.hotkey, next)} />
                )}
            </div>
            {section.children && (
                <SubSwitches open={on}>
                    <div className="flex gap-2.5 pl-1.5 pr-2.5 pt-1.5">
                        <div className="shrink-0 self-stretch bg-divider" style={{ width: "var(--divider-height)" }} />
                        <div className="flex min-w-0 flex-1 flex-col gap-2.5 py-1">
                            {children.map((child, index) => (
                                <Staggered key={child.baseId} featureId={child.baseId} open={on} index={index} count={section.children.length} bare={child.kind === "dropdown" || child.kind === "text" || child.kind === "list" || child.kind === "color"}>
                                    {child.kind === "color" ? (
                                        <label className="flex w-full min-w-0 items-center justify-between gap-2 text-xs text-text-white">
                                            <span className="truncate">{child.label}</span>
                                            <input
                                                type="color"
                                                aria-label={child.label}
                                                value={read(child)}
                                                onChange={(event) => write(child, event.target.value)}
                                                className="h-6 w-8 cursor-pointer rounded border border-stroke bg-transparent p-0.5"
                                            />
                                        </label>
                                    ) : child.kind === "slider" ? (
                                        <Slider
                                            size="sm"
                                            label={child.label}
                                            min={child.min}
                                            max={child.max}
                                            step={child.step}
                                            unit={child.unit}
                                            value={read(child)}
                                            onChange={(next) => write(child, next)}
                                        />
                                    ) : child.kind === "dropdown" && child.options === "players" ? (
                                        <PlayerDropdown
                                            value={read(child)}
                                            onChange={(next) => write(child, next)}
                                            visible={on}
                                            delay={staggerDelay(on, index, section.children.length)}
                                        />
                                    ) : child.kind === "dropdown" ? (
                                        <Dropdown
                                            size="sm"
                                            label={child.label}
                                            options={child.options}
                                            value={read(child)}
                                            onChange={(next) => write(child, next)}
                                            visible={on}
                                            delay={staggerDelay(on, index, section.children.length)}
                                        />
                                    ) : child.kind === "text" ? (
                                        <TextField
                                            size="sm"
                                            label={child.label}
                                            placeholder={child.placeholder}
                                            value={read(child)}
                                            onChange={(next) => write(child, next)}
                                            visible={on}
                                            delay={staggerDelay(on, index, section.children.length)}
                                        />
                                    ) : child.kind === "keybind" ? (
                                        <KeybindField label={child.label} value={read(child)} onChange={(next) => write(child, next)} />
                                    ) : child.kind === "list" ? (
                                        <PlayerList
                                            label={child.label}
                                            value={read(child)}
                                            onChange={(next) => write(child, next)}
                                            visible={on}
                                            delay={staggerDelay(on, index, section.children.length)}
                                        />
                                    ) : (
                                        <Switch size="sm" label={child.label} checked={read(child)} onChange={(next) => write(child, next)} />
                                    )}
                                </Staggered>
                            ))}
                        </div>
                    </div>
                </SubSwitches>
            )}
        </div>
    );
}

function ActionSection({ section, onAction }) {
    return (
        <Button className="w-fit max-w-full self-start" onClick={() => onAction?.(section.id)}>
            {section.label}
        </Button>
    );
}

function DropdownSection({ section, read, write }) {
    return <Dropdown label={section.label} options={section.options} value={read(section)} onChange={(next) => write(section, next)} />;
}

function TextSection({ section, read, write }) {
    return <TextField label={section.label} placeholder={section.placeholder} value={read(section)} onChange={(next) => write(section, next)} />;
}

function ListSection({ section, read, write }) {
    return <PlayerList label={section.label} value={read(section)} onChange={(next) => write(section, next)} />;
}

function InfoSection({ section }) {
    return (
        <div className="flex shrink-0 flex-col gap-0.5">
            <span className={`${mutedClass} whitespace-pre-wrap`}>{formatFeatureText(section.label)}</span>
            <span className={`${labelClass} whitespace-pre-wrap truncate`}>{formatFeatureText(section.value)}</span>
        </div>
    );
}

function ChangelogSection({ section }) {
    const [state, setState] = useState({ status: "loading", commits: [] });
    useEffect(() => {
        let alive = true;
        recentCommits(section.count ?? 8)
            .then((commits) => alive && setState({ status: "ok", commits }))
            .catch(() => alive && setState({ status: "error", commits: [] }));
        return () => {
            alive = false;
        };
    }, [section.count]);

    return (
        <div className="flex min-w-0 flex-col gap-1.5">
            <span className={labelClass}>{section.label}</span>
            {state.status === "loading" && <span className={mutedClass}>loading…</span>}
            {state.status === "error" && <span className={mutedClass}>couldn't reach GitHub</span>}
            {state.status === "ok" &&
                state.commits.map((commit) => (
                    <div key={commit.sha} className="flex min-w-0 flex-col">
                        <span className={`${labelClass} truncate`}>{commit.message}</span>
                        <span className={mutedClass}>
                            {commit.sha}
                            {commit.date ? ` · ${new Date(commit.date).toLocaleDateString()}` : ""}
                        </span>
                    </div>
                ))}
        </div>
    );
}

function AreaSection({ section }) {
    return (
        <div className="flex min-h-10 flex-1 flex-col gap-1.5">
            <span className={labelClass}>{section.label}</span>
            <div className="min-h-0 flex-1 text-xs text-text-white/40">{section.empty}</div>
        </div>
    );
}

function GroupSection({ section, read, write, onAction, flag }) {
    return (
        <div data-group className="flex shrink-0 flex-col gap-2.5 rounded-[10px] border border-stroke bg-white/[0.04] px-3 pb-2.5 pt-2">
            <div className="flex flex-col gap-1.5">
                <span className="text-[0.6875rem] font-semibold text-text-white/50">{section.label}</span>
                <Divider className="w-full" />
            </div>
            {section.sections.map((child) => (
                <Section key={child.id} section={child} read={read} write={write} onAction={onAction} flag={flag} />
            ))}
        </div>
    );
}

function Section({ section, read, write, onAction, flag }) {
    const target = (node) => (
        <div data-feature={section.id} className="feature-target min-w-0">
            {node}
        </div>
    );
    switch (section.kind) {
        case "hidden":
            return null;
        case "group":
            return <GroupSection section={section} read={read} write={write} onAction={onAction} flag={flag} />;
        case "action":
            return target(<ActionSection section={section} onAction={onAction} />);
        case "dropdown":
            return target(<DropdownSection section={section} read={read} write={write} />);
        case "text":
            return target(<TextSection section={section} read={read} write={write} />);
        case "list":
            return target(<ListSection section={section} read={read} write={write} />);
        case "info":
            return target(<InfoSection section={section} />);
        case "changelog":
            return target(<ChangelogSection section={section} />);
        case "area":
            return <AreaSection section={section} />;
        default:
            return <SwitchSection section={section} read={read} write={write} flag={flag} />;
    }
}

export function FeatureGrid({ featureId, values = {}, onValueChange, onAction, focus }) {
    const bodyRef = useRef(null);
    const width = useWidth(bodyRef);
    const contentRef = useRef(null);
    const spacerRef = useRef(null);
    const [scrollable, setScrollable] = useState(false);
    const [fade, setFade] = useState(false);

    useLayoutEffect(() => {
        const body = bodyRef.current;
        if (!body) return;
        const update = () => {
            const natural = body.scrollHeight - (spacerRef.current?.offsetHeight ?? 0);
            const needsScroll = natural > body.clientHeight + 1;
            setScrollable(needsScroll);
            setFade(needsScroll && body.scrollHeight - body.scrollTop - body.clientHeight > 2);
        };
        update();
        body.addEventListener("scroll", update, { passive: true });
        const observer = new ResizeObserver(update);
        observer.observe(body);
        if (contentRef.current) observer.observe(contentRef.current);
        return () => {
            body.removeEventListener("scroll", update);
            observer.disconnect();
        };
    }, [featureId, scrollable]);
    const fadeSize = useRef(0);
    useEffect(() => {
        const body = bodyRef.current;
        if (!body) return;
        const from = fadeSize.current;
        const to = fade ? fadeHeight : 0;
        if (from === to) return;
        const started = performance.now();
        let frame = 0;
        const tick = (now) => {
            const t = Math.min(1, (now - started) / fadeDuration);
            const eased = 1 - Math.pow(1 - t, 3);
            fadeSize.current = from + (to - from) * eased;
            body.style.setProperty("--fade-bottom", `${fadeSize.current}px`);
            if (t < 1) frame = requestAnimationFrame(tick);
        };
        frame = requestAnimationFrame(tick);
        return () => cancelAnimationFrame(frame);
    }, [fade]);

    const feature = features[featureId];

    const focusNonce = focus && focus.tabId === featureId ? focus.nonce : null;
    const handledFocus = useRef(null);
    useEffect(() => {
        if (focusNonce == null || handledFocus.current === focusNonce) return;
        const timer = setTimeout(() => {
            handledFocus.current = focusNonce;
            const find = (id) => (id ? bodyRef.current?.querySelector(`[data-feature="${id}"]`) : null);
            let target = find(focus.featureId);
            if (!target || target.closest("[inert]")) target = find(focus.parentId);
            if (!target || target.closest("[inert]")) return;
            centerInScroller(target);
            flashElement(target);
        }, focusDelay);
        return () => clearTimeout(timer);
    }, [focusNonce]);

    const keyOf = (item) => `${featureId}.${item.id}`;
    const read = (item) => {
        const stored = values[keyOf(item)];
        if (stored !== undefined) return stored;
        switch (item.kind) {
            case "slider":
            case "dropdown":
            case "color":
                return item.value;
            case "text":
            case "keybind":
                return item.value ?? "";
            case "list":
                return item.value ?? [];
            default:
                return item.on ?? false;
        }
    };
    const flatten = (sections) =>
        sections.flatMap((section) => [section, ...(section.alt ? [section.alt] : []), ...flatten(section.sections ?? section.children ?? [])]);
    const everyItem = feature ? flatten(feature.columns.flat()) : [];
    const flag = (id) => {
        const item = everyItem.find((other) => other.id === id);
        return item ? Boolean(read(item)) : false;
    };
    const write = (item, next) => {
        if (item.validate && !item.validate(next)) return;
        onValueChange?.(keyOf(item), next);
        item.sync?.(next, flag).forEach(([id, value]) => onValueChange?.(`${featureId}.${id}`, value));
        if (next !== true) return;
        everyItem.forEach((other) => {
            if (other.id === item.id) return;
            if (item.conflicts?.includes(other.id) || other.conflicts?.includes(item.id)) onValueChange?.(keyOf(other), false);
        });
    };

    let content = null;
    if (feature) {
        const count = columnCountFor(width, feature.columns.length);
        const columns = regroup(feature.columns, count);
        const tracks = count === feature.columns.length && feature.template ? feature.template.split(" ") : Array(count).fill(fill);

        content = (
            <div
                key={featureId}
                ref={contentRef}
                className="tab-layout-in grid min-h-full gap-x-3"
                style={{ gridTemplateColumns: tracks.join(" var(--divider-height) ") }}
            >
                {columns.map((column, index) => (
                    <Fragment key={index}>
                        {index > 0 && <div aria-hidden="true" className="self-stretch rounded-full bg-divider" style={{ width: "var(--divider-height)" }} />}
                        <div className="flex min-h-0 min-w-0 flex-col gap-2.5">
                            {column.map((section, position) => (
                                <Fragment key={section.id}>
                                    {position > 0 && <Divider className="w-full" />}
                                    <Section section={section} read={read} write={write} onAction={onAction} flag={flag} />
                                </Fragment>
                            ))}
                        </div>
                    </Fragment>
                ))}
            </div>
        );
    }

    return (
        <div
            ref={bodyRef}
            className="scroll-fade min-h-0 flex-1 overflow-y-auto overflow-x-hidden px-2.5 pb-2.5 pt-2 scrollbar-none [&::-webkit-scrollbar]:hidden"
        >
            {content}
            {scrollable && <div ref={spacerRef} aria-hidden="true" className="h-7 shrink-0" />}
        </div>
    );
}
