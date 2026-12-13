// @limnixz
import { Fragment, memo, useEffect, useLayoutEffect, useRef, useState } from "react";
import { IconRadiusBottomRight, IconX } from "@tabler/icons-react";
import { usePanel } from "../utils/usePanel";
import { Divider } from "./Divider";
import { FeatureGrid } from "./FeatureGrid";
import { SwapTitle } from "./SwapTitle";

function TabHeaderView({ view, activeId, enteringDelays = {}, dividerDelays = {}, closingIds = new Set(), onSelectTab, onCloseTab, measureOnly = false }) {
    const previousActiveId = useRef(activeId);
    const activeSwapTimer = useRef(null);
    const [activeSwapIds, setActiveSwapIds] = useState([]);

    useEffect(() => {
        if (measureOnly) return;
        if (previousActiveId.current === activeId) return;
        setActiveSwapIds([previousActiveId.current, activeId].filter(Boolean));
        previousActiveId.current = activeId;
        clearTimeout(activeSwapTimer.current);
        activeSwapTimer.current = setTimeout(() => setActiveSwapIds([]), 180);
        return () => clearTimeout(activeSwapTimer.current);
    }, [activeId, measureOnly]);

    useEffect(() => () => clearTimeout(activeSwapTimer.current), []);

    if (view.mode === "title") {
        return (
            <div className="min-w-0 px-1 font-medium text-text-white">
                <SwapTitle category={view.category} title={view.title} />
            </div>
        );
    }

    const layoutTabs = view.tabs.filter((tab) => !closingIds.has(tab.id));
    const closingTabs = view.tabs.filter((tab) => closingIds.has(tab.id));
    const renderTab = (tab, closing = false, snapshot = null) => {
        const Icon = tab.icon;
        const active = snapshot?.active ?? tab.id === activeId;
        const entry = enteringDelays[tab.id];
        const entering = entry !== undefined && !closing;
        const activeSwap = !measureOnly && view.compact && activeSwapIds.includes(tab.id);
        const densityWidth = view.densityTransition
            ? view.densityTransition.phase === "prepare"
                ? view.densityTransition.from[tab.id]
                : view.densityTransition.to[tab.id]
            : undefined;
        const entryDelay = (part) => entering
            ? { animationDelay: `${entry[part]}ms` }
            : undefined;

        return (
            <div
                data-panel-drag
                data-tab-shell={tab.id}
                className={`group flex h-8 min-w-0 shrink items-center gap-1.5 overflow-hidden whitespace-nowrap rounded-md transition-[width,max-width,padding,background-color] duration-175 ease-slow ${
                    closing ? "tab-item-out pointer-events-none" : entering ? "tab-item-in" : ""
                } ${view.compact && !active ? "w-8 max-w-8 justify-center px-1" : "max-w-40 px-2"} ${active ? "bg-hover text-text-white" : "text-text-white/60 hover:bg-hover/60 hover:text-text-white"}`}
                style={{
                    ...(densityWidth !== undefined && !measureOnly && !closing ? {
                        width: `${densityWidth}px`,
                        flex: "0 0 auto",
                        transition: view.densityTransition.phase === "prepare"
                            ? "none"
                            : view.densityTransition.followingResize
                                ? "width 60ms var(--ease-slow), max-width 60ms var(--ease-slow), padding 60ms var(--ease-slow), background-color 60ms var(--ease-slow)"
                                : undefined,
                    } : {}),
                    ...(closing ? {
                        position: "absolute",
                        left: `${snapshot?.left ?? 0}px`,
                        top: "50%",
                        marginTop: "-1rem",
                        width: `${snapshot?.width ?? 0}px`,
                        flex: "0 0 auto",
                    } : {}),
                    ...(entering ? { animationDelay: `${entry.shell}ms` } : {}),
                }}
            >
                {view.compact && active ? (
                    <>
                        <button
                            type="button"
                            data-panel-no-drag
                            onClick={() => onCloseTab?.(tab.id)}
                            aria-label={`Close ${tab.tooltip}`}
                            className="grid size-4 shrink-0 cursor-pointer place-items-center rounded-sm text-text-white/60 transition-colors hover:bg-hover hover:text-text-white"
                        >
                            <IconX strokeWidth={2} className={`size-3 ${entering ? "tab-part-in" : view.densityAnimating ? "tab-density-in" : activeSwap ? "tab-active-swap-in" : ""} ${closing ? "tab-close-out" : ""}`} style={entryDelay("icon")} />
                        </button>
                        <button type="button" onClick={() => onSelectTab?.(tab.id)} aria-label={`Select ${tab.tooltip}`} className="min-w-0 flex-1 truncate text-left text-xs">
                            <span className={entering ? "tab-part-in" : view.densityAnimating ? "tab-density-in" : activeSwap ? "tab-active-swap-in" : ""} style={entryDelay("label")}>
                                {tab.tooltip.toLowerCase()}
                            </span>
                        </button>
                    </>
                ) : view.compact ? (
                    <button type="button" onClick={() => onSelectTab?.(tab.id)} aria-label={`Select ${tab.tooltip}`} className="grid size-full cursor-pointer place-items-center">
                        <Icon strokeWidth={2} className={`size-5 ${entering ? "tab-part-in" : view.densityAnimating ? "tab-density-in" : activeSwap ? "tab-active-swap-in" : ""}`} style={entryDelay("icon")} />
                    </button>
                ) : (
                    <>
                        <button
                            type="button"
                            onClick={() => onSelectTab?.(tab.id)}
                            aria-label={`Select ${tab.tooltip}`}
                            className="flex min-w-0 flex-1 cursor-pointer items-center gap-1.5 text-left text-xs"
                        >
                            <Icon strokeWidth={2} className={`size-5 shrink-0 ${entering ? "tab-part-in" : view.densityAnimating ? "tab-density-in" : ""}`} style={entryDelay("icon")} />
                            <span className={`truncate ${entering ? "tab-part-in" : view.densityAnimating ? "tab-density-in" : ""}`} style={entryDelay("label")}>
                                {tab.tooltip.toLowerCase()}
                            </span>
                        </button>
                        <button
                            type="button"
                            data-panel-no-drag
                            onClick={() => onCloseTab?.(tab.id)}
                            aria-label={`Close ${tab.tooltip}`}
                            className="grid size-4 shrink-0 cursor-pointer place-items-center rounded-sm text-text-white/60 transition-colors hover:bg-hover hover:text-text-white"
                        >
                            <IconX strokeWidth={2} className={`size-3 ${entering ? "tab-part-in" : view.densityAnimating ? "tab-density-in" : ""} ${closing ? "tab-close-out" : ""}`} style={entryDelay("close")} />
                        </button>
                    </>
                )}
                </div>
            );
        };

        return (
            <>
                {layoutTabs.map((tab, index) => {
                    const dividerDelay = index < layoutTabs.length - 1 ? dividerDelays[layoutTabs[index + 1].id] : undefined;
                    const dividerEntering = dividerDelay !== undefined;
                    return (
                        <Fragment key={tab.category === "global" ? `${tab.id}-${view.switcherMode}` : tab.id}>
                            {renderTab(tab)}
                            {index < layoutTabs.length - 1 && (
                                <span
                                    aria-hidden="true"
                                    data-tab-divider
                                    className={`h-4 w-[0.1rem] shrink-0 rounded-full bg-divider ${dividerEntering ? "tab-divider-in" : ""} ${
                                        layoutTabs[index + 1].category !== tab.category ? "h-5" : ""
                                    }`}
                                    style={dividerEntering ? { animationDelay: `${dividerDelay}ms` } : undefined}
                                />
                            )}
                        </Fragment>
                    );
                })}
                {closingTabs.map((tab) => (
                    <Fragment key={`closing-${tab.id}`}>
                        {renderTab(tab, true, view.closingTabSnapshots?.[tab.id])}
                    </Fragment>
                ))}
            </>
        );
}

function tabMetrics(row) {
    const shell = row?.querySelector("[data-tab-shell]");
    const icon = shell?.querySelector("svg");
    const select = shell?.querySelector("button");
    const close = shell?.querySelector("[data-panel-no-drag]");
    if (!shell || !icon || !select || !close) return null;
    const gapOf = (element) => parseFloat(getComputedStyle(element).columnGap) || 0;
    const shellStyle = getComputedStyle(shell);
    const divider = row.querySelector("[data-tab-divider]");
    return {
        tab:
            parseFloat(shellStyle.paddingLeft) +
            parseFloat(shellStyle.paddingRight) +
            icon.getBoundingClientRect().width +
            gapOf(select) +
            gapOf(shell) +
            close.getBoundingClientRect().width,
        spacing: 2 * gapOf(row) + (divider?.getBoundingClientRect().width ?? 0),
    };
}

const sameTabs = (a, b) => a.length === b.length && a.every((tab, index) => tab === b[index]);

const MeasureRow = memo(
    function MeasureRow({ rowRef, tabs, activeId, switcherMode, compact }) {
        const view = { mode: "tabs", tabs, compact, switcherMode, densityAnimating: false, densityTransition: null };
        return (
            <div
                ref={rowRef}
                aria-hidden="true"
                className="pointer-events-none invisible absolute inset-0 flex min-w-0 w-full items-center gap-1 overflow-hidden"
            >
                <TabHeaderView view={view} activeId={activeId} measureOnly />
            </div>
        );
    },
    (previous, next) =>
        previous.activeId === next.activeId &&
        previous.compact === next.compact &&
        previous.switcherMode === next.switcherMode &&
        sameTabs(previous.tabs, next.tabs),
);

function TabHeader({ tabs, activeId, category, title, switcherMode, enteringDelays, dividerDelays, closingIds, closingTabSnapshots, closingToTitle, onSelectTab, onCloseTab }) {
    const mode = tabs.length > 1 && !closingToTitle ? "tabs" : "title";
    const viewCategory = closingToTitle?.category ?? category;
    const viewTitle = closingToTitle?.title ?? title;
    const contentRef = useRef(null);
    const fullMeasureRef = useRef(null);
    const compactMeasureRef = useRef(null);
    const [compact, setCompact] = useState(false);
    const compactRef = useRef(compact);
    const densityTimer = useRef(null);
    const densityFrame = useRef(null);
    const densityTransitionId = useRef(0);
    const [densityTransition, setDensityTransition] = useState(null);
    const densityTransitionRef = useRef(densityTransition);
    densityTransitionRef.current = densityTransition;
    const densityAnimating = densityTransition !== null;
    const currentView = { mode, tabs, category: viewCategory, title: viewTitle, activeId, switcherMode, compact, densityAnimating, densityTransition, enteringDelays, dividerDelays, closingIds, closingTabSnapshots, closingToTitle };
    const previousView = useRef(currentView);
    const transitionTimer = useRef(null);
    const transitionCounter = useRef(0);
    const [outgoingView, setOutgoingView] = useState(null);
    const [transitionKey, setTransitionKey] = useState(0);

    useLayoutEffect(() => {
        const element = contentRef.current;
        if (!element) return;

        const measure = () => {
            const metrics = tabs.length > 1 ? tabMetrics(fullMeasureRef.current) : null;
            if (tabs.length > 1 && !metrics) return;
            const minimumWidth = metrics ? tabs.length * metrics.tab + (tabs.length - 1) * metrics.spacing : 0;
            const nextCompact = tabs.length > 1 && element.clientWidth < minimumWidth;
            if (compactRef.current !== nextCompact) {
                if (tabs.length < 2) {
                    compactRef.current = false;
                    setCompact(false);
                    setDensityTransition(null);
                    return;
                }
                const widthsIn = (row) => Object.fromEntries(
                    [...(row?.querySelectorAll("[data-tab-shell]") ?? [])]
                        .map((tab) => [tab.dataset.tabShell, tab.offsetWidth])
                );
                const from = widthsIn(element.querySelector("[data-tab-live-row]"));
                const to = widthsIn(nextCompact ? compactMeasureRef.current : fullMeasureRef.current);
                clearTimeout(densityTimer.current);
                cancelAnimationFrame(densityFrame.current);
                compactRef.current = nextCompact;
                setCompact(nextCompact);
                setDensityTransition({ from, to, phase: "prepare", id: ++densityTransitionId.current });
                densityTimer.current = setTimeout(() => setDensityTransition(null), 210);
            } else if (densityTransitionRef.current) {
                const widthsIn = (row) => Object.fromEntries(
                    [...(row?.querySelectorAll("[data-tab-shell]") ?? [])]
                        .map((tab) => [tab.dataset.tabShell, tab.offsetWidth])
                );
                const to = widthsIn(nextCompact ? compactMeasureRef.current : fullMeasureRef.current);
                setDensityTransition((current) => current ? { ...current, to, followingResize: true } : current);
            }
        };

        measure();
        const observer = new ResizeObserver(measure);
        observer.observe(element);
        return () => observer.disconnect();
    }, [tabs]);

    useLayoutEffect(() => {
        if (densityTransition?.phase !== "prepare") return;
        contentRef.current?.getBoundingClientRect();
        densityFrame.current = requestAnimationFrame(() => {
            setDensityTransition((current) => current?.phase === "prepare"
                ? { ...current, phase: "running" }
                : current);
        });
        return () => cancelAnimationFrame(densityFrame.current);
    }, [densityTransition?.id, densityTransition?.phase]);

    useLayoutEffect(() => {
        const previous = previousView.current;
        if (previous.mode !== mode) {
            const key = ++transitionCounter.current;
            const outgoing = { ...previous, key };
            if (previous.mode === "tabs") {
                const closingToTitleNow = Boolean(closingToTitle && previous.tabs.length === 2);
                outgoing.tabs = closingToTitleNow
                    ? previous.tabs
                    : previous.tabs.filter((tab) => !previous.closingIds.has(tab.id));
                outgoing.closingIds = closingToTitleNow ? closingIds : new Set();
                outgoing.closingTabSnapshots = closingToTitleNow ? closingTabSnapshots : {};
                if (!outgoing.tabs.some((tab) => tab.id === outgoing.activeId)) outgoing.activeId = activeId;
            }
            setOutgoingView(outgoing);
            setTransitionKey(key);
            clearTimeout(transitionTimer.current);
            transitionTimer.current = setTimeout(() => setOutgoingView(null), 220);
        }
        previousView.current = currentView;
    }, [mode, tabs, category, title, activeId, switcherMode, compact, densityAnimating, densityTransition, enteringDelays, dividerDelays, closingIds, closingTabSnapshots, closingToTitle]);

    useEffect(() => () => {
        clearTimeout(transitionTimer.current);
        clearTimeout(densityTimer.current);
        cancelAnimationFrame(densityFrame.current);
    }, []);

    const renderView = (view, outgoing = false) => (
        <div
            key={outgoing ? `out-${view.key}` : `current-${transitionKey}`}
            data-tab-live-row={!outgoing ? "true" : undefined}
            aria-hidden={outgoing || undefined}
            className={`${outgoing ? "tab-layout-out pointer-events-none absolute inset-0 flex items-center gap-1" : `relative flex min-w-0 w-full items-center gap-1 ${transitionKey ? "tab-layout-in" : ""}`}`}
        >
            <TabHeaderView
                view={view}
                activeId={view.activeId}
                enteringDelays={view.enteringDelays}
                dividerDelays={view.dividerDelays}
                closingIds={view.closingIds}
                onSelectTab={outgoing ? undefined : onSelectTab}
                onCloseTab={outgoing ? undefined : onCloseTab}
            />
        </div>
    );

    return (
        <div ref={contentRef} className="relative flex h-full min-w-0 flex-1 items-center">
            {outgoingView && renderView(outgoingView, true)}
            {renderView(currentView)}
            {mode === "tabs" && (
                <>
                    <MeasureRow rowRef={fullMeasureRef} tabs={tabs} activeId={activeId} switcherMode={switcherMode} compact={false} />
                    <MeasureRow rowRef={compactMeasureRef} tabs={tabs} activeId={activeId} switcherMode={switcherMode} compact />
                </>
            )}
        </div>
    );
}

function TabPanel({ sidebar, registry, onClose, onRegisterCloseTab, onCloseTabStart, tabs = [], activeId, onSelectTab, category, title, mode, leaving, values, onValueChange, onAction, focus }) {
    const { panel, dragProps, resizeProps } = usePanel("tab", registry);
    const previousTabIds = useRef([]);
    const previousMode = useRef(mode);
    const closeTimers = useRef(new Map());
    const entryTimers = useRef(new Map());
    const closingIdsRef = useRef(new Set());
    const [enteringDelays, setEnteringDelays] = useState({});
    const [dividerDelays, setDividerDelays] = useState({});
    const [closingIds, setClosingIds] = useState(new Set());
    const [closingToTitle, setClosingToTitle] = useState(null);
    const [closingTabSnapshots, setClosingTabSnapshots] = useState({});
    const [removedTabIds, setRemovedTabIds] = useState(new Set());
    const closeOrder = useRef(0);
    const latestTabIds = useRef([]);
    latestTabIds.current = tabs.map((tab) => tab.id);
    const panelTabs = tabs.filter((tab) => !removedTabIds.has(tab.id));
    Object.values(closingTabSnapshots)
        .sort((a, b) => a.index - b.index || a.order - b.order)
        .forEach(({ tab, index }) => {
            if (!panelTabs.some((item) => item.id === tab.id)) {
                panelTabs.splice(Math.min(index, panelTabs.length), 0, tab);
            }
        });

    useLayoutEffect(() => {
        const currentIds = tabs.map((tab) => tab.id);
        const previousIds = previousTabIds.current;
        const addedIds = currentIds.filter((id) => !previousIds.includes(id));
        const replayGlobalIds = previousMode.current !== mode
            ? tabs.filter((tab) => tab.category === "global").map((tab) => tab.id)
            : [];
        const enteringIds = new Set([...addedIds, ...replayGlobalIds]);

        if (addedIds.length) {
            setRemovedTabIds((current) => {
                if (!addedIds.some((id) => current.has(id))) return current;
                const next = new Set(current);
                addedIds.forEach((id) => next.delete(id));
                return next;
            });
        }

        if (enteringIds.size || previousIds.some((id) => !currentIds.includes(id))) {
            let stagger = 0;
            const nextEntries = {};
            const nextDividers = {};
            currentIds.forEach((id, index) => {
                if (enteringIds.has(id)) {
                    nextEntries[id] = {
                        shell: stagger * 40,
                        icon: stagger++ * 40,
                        label: stagger++ * 40,
                        close: stagger++ * 40,
                    };
                }
                const nextId = currentIds[index + 1];
                if (nextId && (enteringIds.has(id) || enteringIds.has(nextId))) {
                    nextDividers[nextId] = stagger++ * 40;
                }
            });

            const scheduleEntryCleanup = (key, delay, remove) => {
                clearTimeout(entryTimers.current.get(key));
                const timer = setTimeout(() => {
                    entryTimers.current.delete(key);
                    remove();
                }, delay);
                entryTimers.current.set(key, timer);
            };

            Object.entries(nextEntries).forEach(([id, entry]) => {
                const duration = Math.max(...Object.values(entry)) + 260;
                scheduleEntryCleanup(`tab:${id}`, duration, () => {
                    setEnteringDelays((current) => {
                        if (!(id in current)) return current;
                        const next = { ...current };
                        delete next[id];
                        return next;
                    });
                });
            });
            Object.entries(nextDividers).forEach(([id, delay]) => {
                scheduleEntryCleanup(`divider:${id}`, delay + 220, () => {
                    setDividerDelays((current) => {
                        if (!(id in current)) return current;
                        const next = { ...current };
                        delete next[id];
                        return next;
                    });
                });
            });
            previousIds.filter((id) => !currentIds.includes(id)).forEach((id) => {
                clearTimeout(entryTimers.current.get(`tab:${id}`));
                clearTimeout(entryTimers.current.get(`divider:${id}`));
                entryTimers.current.delete(`tab:${id}`);
                entryTimers.current.delete(`divider:${id}`);
            });

            setEnteringDelays((current) => {
                const next = Object.fromEntries(Object.entries(current).filter(([id]) => currentIds.includes(id)));
                return { ...next, ...nextEntries };
            });
            setDividerDelays((current) => {
                const visibleDividerIds = currentIds.slice(1);
                const next = Object.fromEntries(Object.entries(current).filter(([id]) => visibleDividerIds.includes(id)));
                return { ...next, ...nextDividers };
            });
        }
        previousTabIds.current = currentIds;
        previousMode.current = mode;
    }, [tabs, mode]);

    useEffect(() => {
        if (closingToTitle && !panelTabs.some((tab) => tab.id === closingToTitle.id)) {
            setClosingToTitle(null);
        }
    }, [tabs, closingTabSnapshots, removedTabIds, closingToTitle]);

    useEffect(() => () => {
        closeTimers.current.forEach(clearTimeout);
        closeTimers.current.clear();
        entryTimers.current.forEach(clearTimeout);
        entryTimers.current.clear();
    }, []);

    const closeTab = (id) => {
        if (closingIdsRef.current.has(id)) return;
        const tabIndex = panelTabs.findIndex((tab) => tab.id === id);
        const closingTab = panelTabs[tabIndex];
        if (!closingTab) return;
        const row = panel.current?.querySelector("[data-tab-live-row]");
        const shell = [...(row?.querySelectorAll("[data-tab-shell]") ?? [])].find((item) => item.dataset.tabShell === id);
        const shellRect = shell?.getBoundingClientRect();
        const rowRect = row?.getBoundingClientRect();
        setClosingTabSnapshots((current) => ({
            ...current,
            [id]: {
                tab: closingTab,
                index: tabIndex,
                order: closeOrder.current++,
                left: shellRect && rowRect ? shellRect.left - rowRect.left : 0,
                width: shellRect?.width ?? 0,
                active: id === activeId,
            },
        }));
        const remainingTab = panelTabs.find((tab) => tab.id !== id && !closingIdsRef.current.has(tab.id));
        if (panelTabs.length - closingIdsRef.current.size === 2 && remainingTab) {
            setClosingToTitle({ id, category: remainingTab.category, title: remainingTab.tooltip.toLowerCase() });
        }
        closingIdsRef.current.add(id);
        setClosingIds(new Set(closingIdsRef.current));
        onCloseTabStart?.(id);
        const timer = setTimeout(() => {
            closingIdsRef.current.delete(id);
            closeTimers.current.delete(id);
            setClosingIds(new Set(closingIdsRef.current));
            setClosingTabSnapshots((current) => {
                if (!(id in current)) return current;
                const next = { ...current };
                delete next[id];
                return next;
            });
            if (!latestTabIds.current.includes(id)) setRemovedTabIds((current) => new Set(current).add(id));
        }, 180);
        closeTimers.current.set(id, timer);
    };
    const closeTabRef = useRef(closeTab);
    closeTabRef.current = closeTab;

    useEffect(() => {
        if (!onRegisterCloseTab) return;
        onRegisterCloseTab((id) => closeTabRef.current(id));
        return () => onRegisterCloseTab(null);
    }, [onRegisterCloseTab]);

    const trafficLights = (
        <div className="traffic shrink-0">
                    <button type="button" aria-label="Close" onClick={onClose} className="tl-close">
                        <svg viewBox="0 0 8 8" fill="none" stroke="currentColor" strokeWidth="1.2" strokeLinecap="round"><path d="M1.5 1.5l5 5M6.5 1.5l-5 5" /></svg>
                    </button>
                    <button type="button" aria-label="Minimize" onClick={onClose} className="tl-min">
                        <svg viewBox="0 0 8 8" fill="none" stroke="currentColor" strokeWidth="1.2" strokeLinecap="round"><path d="M1.5 4h5" /></svg>
                    </button>
                    <button type="button" aria-label="Zoom" className="tl-zoom">
                        <svg viewBox="0 0 8 8" fill="currentColor"><path d="M1.6 1.6h3.4L1.6 5z M6.4 6.4H3L6.4 3z" /></svg>
                    </button>
                </div>
    );

    return (
        <section
            ref={panel}
            data-solid
            className={`fixed left-0 top-0 glass flex h-[420px] w-[640px] select-none flex-row overflow-hidden rounded-[0.875rem] border border-stroke bg-toolbar ${
                leaving ? "panel-out pointer-events-none" : "panel-in"
            }`}
        >
            {sidebar && (
                <aside className="flex shrink-0 flex-col items-center gap-2 border-r border-divider bg-black/25 px-1.5 pt-3.5 pb-2">
                    <div {...dragProps} className="flex h-4 items-center pl-0.5">{trafficLights}</div>
                    <div className="flex flex-1 items-center">{sidebar}</div>
                </aside>
            )}
            <div className="flex min-w-0 flex-1 flex-col">
            <header {...dragProps} className="flex h-10 shrink-0 items-center gap-1.5 px-2">
                {!sidebar && trafficLights}
                <TabHeader
                    tabs={panelTabs}
                    activeId={activeId}
                    category={category}
                    title={title}
                    switcherMode={mode}
                    enteringDelays={enteringDelays}
                    dividerDelays={dividerDelays}
                    closingIds={closingIds}
                    closingTabSnapshots={closingTabSnapshots}
                    closingToTitle={closingToTitle}
                    onSelectTab={onSelectTab}
                    onCloseTab={closeTab}
                />
            </header>
            <Divider className="w-[calc(95%+5.7px)]" />
            <FeatureGrid featureId={activeId} values={values} onValueChange={onValueChange} onAction={onAction} focus={focus} />
            </div>
            <button
                type="button"
                aria-label="Resize tab"
                {...resizeProps}
                className="tab-resizer absolute bottom-1 right-1 z-10 grid size-7 cursor-nwse-resize place-items-center rounded-md text-text-white/50 hover:text-text-white"
            >
                <IconRadiusBottomRight strokeWidth={2} className="size-5.5" />
            </button>
        </section>
    );
}

export function Tab({ open, ...props }) {
    const [mounted, setMounted] = useState(open);
    const lastProps = useRef(props);
    if (open) lastProps.current = props;

    useEffect(() => {
        if (open) {
            setMounted(true);
            return;
        }
        const timeoutId = setTimeout(() => setMounted(false), 275);
        return () => clearTimeout(timeoutId);
    }, [open]);

    if (!open && !mounted) return null;
    return <TabPanel {...lastProps.current} leaving={!open} />;
}
