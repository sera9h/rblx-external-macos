// @limnixz
import { useEffect, useRef, useState } from "react";
import { externalTabs, globalTabs, withoutDividers } from "../utils/tabs";
import { useFixedPanel } from "../utils/usePanel";
import { Divider } from "./Divider";
import { SwapIcon } from "./SwapIcon";
import { Tooltip } from "./Tooltip";

export function Sidebar({ tabs = externalTabs, value = null, onChange, onContextTab, onCommandTab, selectedIds = [], disabledOptions = ["nav-remotespy"], registry, embedded = false }) {
    const rootRef = useRef(null);
    useFixedPanel(embedded ? null : registry, "sidebar", rootRef);

    const staggerms = 40;
    const hasMounted = useRef(false);
    useEffect(() => {
        hasMounted.current = true;
    }, []);

    const selectableTabs = withoutDividers(tabs);
    const selectableGlobalTabs = withoutDividers(globalTabs);
    const layout = [...tabs, { divider: true }, ...globalTabs];
    const modeKey = selectableTabs.map((t) => t.id).join(",");
    const [suppressedHoverId, setSuppressedHoverId] = useState(null);
    const activeTab = value;
    const selectable = [...selectableTabs, ...selectableGlobalTabs];
    const hasActive = selectable.some((t) => t.id === activeTab);
    const lastId = useRef(null);
    if (hasActive) lastId.current = activeTab;
    const shownId = hasActive ? activeTab : lastId.current;
    const shownLayoutIndex = layout.findIndex((item) => !item.divider && item.id === shownId);
    const itemsBefore = layout.slice(0, Math.max(0, shownLayoutIndex));
    const buttonsBefore = itemsBefore.filter((item) => !item.divider).length;
    const dividersBefore = itemsBefore.length - buttonsBefore;
    const inGlobal = selectableGlobalTabs.some((t) => t.id === shownId);
    const prevHasActive = useRef(hasActive);
    const snapPill = hasActive && !prevHasActive.current;
    useEffect(() => {
        prevHasActive.current = hasActive;
    });
    const tabsKey = inGlobal ? "global" : modeKey;

    const [squishKey, setSquishKey] = useState(0);
    const isFirstRender = useRef(true);

    useEffect(() => {
        if (isFirstRender.current) {
            isFirstRender.current = false;
            return;
        }
        setSquishKey((prev) => prev + 1);
    }, [activeTab]);

    const selectTab = (id) => onChange?.(id);
    const clickTab = (event, tab) => {
        if (disabledOptions.includes(tab.id)) return;
        if (event.metaKey && !tab.standalone) {
            onCommandTab?.(tab.id);
            return;
        }
        if (tab.id === activeTab) setSuppressedHoverId(tab.id);
        selectTab(tab.id);
    };
    const leaveTab = () => {
        setSuppressedHoverId(null);
        hideTooltip();
    };
    const contextTab = (event, tab) => {
        event.preventDefault();
        if (tab.standalone) return;
        if (tab.id === activeTab || selectedIds.includes(tab.id)) setSuppressedHoverId(tab.id);
        onContextTab?.(tab.id);
    };

    const [tooltips, setTooltips] = useState([]);
    const tooltipCounter = useRef(0);
    const activeTooltip = useRef(null);
    const hideTimer = useRef(null);
    const dismissTimers = useRef(new Set());

    useEffect(() => () => {
        clearTimeout(hideTimer.current);
        dismissTimers.current.forEach(clearTimeout);
    }, []);

    const dismissTooltip = (key) => {
        setTooltips((prev) => prev.map((t) => (t.key === key ? { ...t, leaving: true } : t)));
        const timer = setTimeout(() => {
            dismissTimers.current.delete(timer);
            setTooltips((prev) => prev.filter((t) => t.key !== key));
        }, 175);
        dismissTimers.current.add(timer);
    };

    const showTooltip = (event, tab) => {
        clearTimeout(hideTimer.current);
        if (disabledOptions.includes(tab.id)) return;
        if (activeTooltip.current?.tabId === tab.id) return;
        if (activeTooltip.current) dismissTooltip(activeTooltip.current.key);

        const rect = event.currentTarget.getBoundingClientRect();
        const key = ++tooltipCounter.current;
        activeTooltip.current = { tabId: tab.id, key };
        setTooltips((prev) => [
            ...prev,
            { key, text: tab.tooltip, top: rect.top + rect.height / 2, left: rect.right + 12, leaving: false },
        ]);
    };

    const hideTooltip = () => {
        clearTimeout(hideTimer.current);
        hideTimer.current = setTimeout(() => {
            if (activeTooltip.current) dismissTooltip(activeTooltip.current.key);
            activeTooltip.current = null;
        }, 60);
    };

    if (embedded) {
        return (
            <div ref={rootRef} data-solid className="flex items-center gap-6">
                {layout
                    .filter((tab) => !tab.divider && !disabledOptions.includes(tab.id))
                    .map((tab) => (
                        <button
                            key={tab.id}
                            id={tab.id}
                            type="button"
                            onClick={(event) => clickTab(event, tab)}
                            onContextMenu={(event) => contextTab(event, tab)}
                            className={`modern-tab ${tab.id === activeTab ? "is-active" : selectedIds.includes(tab.id) ? "is-selected" : ""}`}
                        >
                            {tab.tooltip}
                        </button>
                    ))}
            </div>
        );
    }

    return (
        <div
            ref={rootRef}
            data-solid
            className={embedded ? "relative flex flex-col w-fit px-1 py-1.5 gap-2 overflow-hidden" : "glass relative flex flex-col w-fit bg-toolbar px-1 py-1.5 rounded-full gap-2 border border-stroke overflow-hidden"}
            style={{
                height: `calc(${selectable.length} * 1.875rem + ${layout.length - selectable.length} * var(--divider-height) + ${tabs.length + globalTabs.length} * 0.5rem + 0.75rem + 4px)`,
                transition: "height 250ms var(--ease-slow)",
            }}
        >
            <div
                id="nav-active"
                className={`absolute left-1 top-1.5 size-7.5 ${snapPill ? "transition-opacity" : "transition-[transform,opacity]"} duration-350 ease-[cubic-bezier(0.22,1,0.36,1)] pointer-events-none`}
                style={{
                    opacity: hasActive ? 1 : 0,
                    transform: `translateY(calc(${buttonsBefore} * 2.375rem + ${dividersBefore} * (var(--divider-height) + 0.5rem)))`,
                }}
            >
                <div
                    key={tabsKey}
                    className={`size-full ${hasMounted.current ? "container-in" : ""}`}
                >
                    <div
                        key={squishKey}
                        className={`size-full rounded-full bg-tb-button ${squishKey > 0 ? "animate-switch-vertical" : ""}`}
                    />
                </div>
            </div>
            {tabs.map((tab, index) => {
                if (tab.divider) return <Divider key={`divider-${index}`} />;
                const isActive = tab.id === activeTab;
                const isSelected = selectedIds.includes(tab.id);

                return (
                    <button
                        key={index}
                        id={tab.id}
                        type="button"
                        onClick={(event) => clickTab(event, tab)}
                        onContextMenu={(event) => contextTab(event, tab)}
                        onMouseEnter={(event) => showTooltip(event, tab)}
                        onMouseLeave={leaveTab}
                        className={`relative z-10 p-1 rounded-full transition-colors duration-250 ease-slow ${
                            isActive ? "text-text-black" : `${isSelected ? "bg-hover text-text-white" : `text-text-white ${suppressedHoverId === tab.id ? "" : "hover:bg-hover"}`} cursor-pointer`
                        }`}
                    >
                        <span
                            key={isActive && squishKey > 0 ? squishKey : "idle"}
                            className={`block ${isActive && squishKey > 0 ? "animate-icon-select" : ""}`}
                        >
                            <SwapIcon icon={tab.icon} delay={selectable.indexOf(tab) * staggerms} animateIn={hasMounted.current} isActive={isActive} />
                        </span>
                    </button>
                );
            })}
            <div className="absolute inset-x-1 bottom-1.5 z-10 flex flex-col gap-2">
                <Divider />
                {globalTabs.map((tab, index) => {
                    if (tab.divider) return <Divider key={`divider-${index}`} />;
                    const isActive = tab.id === activeTab;
                    const isSelected = selectedIds.includes(tab.id);
                    const isDisabled = disabledOptions.includes(tab.id);

                    return (
                        <button
                            key={tab.id}
                            id={tab.id}
                            type="button"
                            disabled={isDisabled}
                            onClick={(event) => clickTab(event, tab)}
                            onContextMenu={(event) => contextTab(event, tab)}
                            onMouseEnter={(event) => showTooltip(event, tab)}
                            onMouseLeave={leaveTab}
                            className={`relative p-1 rounded-full transition-colors duration-250 ease-slow ${
                                isDisabled
                                    ? "cursor-not-allowed text-text-white/30"
                                    : isActive
                                        ? "text-text-black"
                                        : `${isSelected ? "bg-hover text-text-white" : `text-text-white ${suppressedHoverId === tab.id ? "" : "hover:bg-hover"}`} cursor-pointer`
                            }`}
                        >
                            <span
                                key={isActive && squishKey > 0 ? squishKey : "idle"}
                                className={`block ${isActive && squishKey > 0 ? "animate-icon-select" : ""}`}
                            >
                                <SwapIcon icon={tab.icon} replayKey={modeKey} delay={selectable.indexOf(tab) * staggerms} isActive={isActive} />
                            </span>
                        </button>
                    );
                })}
            </div>
            {tooltips.map((tip) => (
                <Tooltip key={tip.key} text={tip.text} top={tip.top} left={tip.left} leaving={tip.leaving} />
            ))}
        </div>
    );
}
