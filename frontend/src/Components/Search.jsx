// @limnixz
import { useEffect, useRef, useState } from "react";
import { IconSearch } from "@tabler/icons-react";
import { searchEntries } from "../utils/searchIndex";
import { Divider } from "./Divider";

const collapsedHeight = 60;
const expandedChrome = 59;
const rowHeight = 56;
const rowGap = 10;
const maxResults = 5;
const topOffset = 0.24;

const rowsThatFit = () => {
    const available = window.innerHeight * (1 - topOffset) - 32 - expandedChrome;
    return Math.max(1, Math.min(maxResults, Math.floor((available + rowGap) / (rowHeight + rowGap))));
};

function SearchPanel({ items, onSelect, onDismiss, leaving }) {
    const [query, setQuery] = useState("");
    const [highlighted, setHighlighted] = useState(0);
    const [fitRows, setFitRows] = useState(rowsThatFit);
    const inputRef = useRef(null);
    const panelRef = useRef(null);
    const leavingRef = useRef(leaving);
    leavingRef.current = leaving;

    useEffect(() => {
        if (leaving) {
            setQuery("");
            setHighlighted(0);
        }
    }, [leaving]);

    useEffect(() => {
        if (!leaving) inputRef.current?.focus();
    }, [leaving]);

    useEffect(() => {
        const onResize = () => setFitRows(rowsThatFit());
        const onDocumentClick = (event) => {
            if (panelRef.current?.contains(event.target) || event.target.closest?.("#nav-search")) return;
            onDismiss?.();
        };
        window.addEventListener("resize", onResize);
        document.addEventListener("click", onDocumentClick, true);
        document.addEventListener("seraph-outside-click", onDismiss);
        return () => {
            window.removeEventListener("resize", onResize);
            document.removeEventListener("click", onDocumentClick, true);
            document.removeEventListener("seraph-outside-click", onDismiss);
        };
    }, [onDismiss]);

    const expanded = query.trim().length > 0;
    const results = expanded ? searchEntries(items, query, fitRows) : [];
    const active = Math.min(highlighted, Math.max(0, results.length - 1));
    const rows = Math.max(1, results.length);
    const height = expanded
        ? `calc(${expandedChrome}px + var(--divider-height) + ${rows} * ${rowHeight}px + ${rows - 1} * ${rowGap}px)`
        : `${collapsedHeight}px`;

    const onKeyDown = (event) => {
        if (event.nativeEvent.isComposing) return;
        if (event.key === "ArrowDown" || event.key === "ArrowUp") {
            if (!results.length) return;
            event.preventDefault();
            const step = event.key === "ArrowDown" ? 1 : -1;
            setHighlighted((active + step + results.length) % results.length);
        } else if (event.key === "Enter") {
            event.preventDefault();
            if (results[active]) onSelect?.(results[active]);
        } else if (event.key === "Escape") {
            event.preventDefault();
            onDismiss?.();
        }
    };

    return (
        <div
            ref={panelRef}
            data-solid
            className={`fixed left-1/2 flex -translate-x-1/2 flex-col overflow-hidden rounded-2xl border-2 border-stroke bg-toolbar shadow-[0_8px_24px_rgba(0,0,0,0.45)] ${
                leaving ? "panel-out pointer-events-none" : "panel-in"
            }`}
            style={{
                "--search-w": "min(clamp(20rem, 58vw, 50rem), calc(100vw - 2rem))",
                "--search-h": height,
                top: `${topOffset * 100}%`,
                width: "var(--search-w)",
                height,
                transition: "height 250ms var(--ease-slow)",
            }}
        >
            <div
                className="flex shrink-0 items-start gap-1.5 px-3 transition-[height,padding] duration-250 ease-slow"
                style={{ height: expanded ? 38 : 56, paddingTop: expanded ? 13 : 18 }}
            >
                <IconSearch
                    strokeWidth={2}
                    className={`size-5 shrink-0 transition-colors duration-250 ease-slow ${
                        expanded ? "text-text-white" : "text-text-white/60"
                    }`}
                />
                <input
                    ref={inputRef}
                    value={query}
                    onChange={(event) => {
                        setQuery(event.target.value);
                        setHighlighted(0);
                    }}
                    onBlur={(event) => {
                        if (leaving || event.relatedTarget) return;
                        requestAnimationFrame(() => {
                            if (!leavingRef.current && document.activeElement === document.body) {
                                inputRef.current?.focus();
                            }
                        });
                    }}
                    onKeyDown={onKeyDown}
                    placeholder="search..."
                    spellCheck={false}
                    autoComplete="off"
                    className="h-5 min-w-0 flex-1 bg-transparent p-0 text-lg leading-5 text-text-white caret-text-white outline-none placeholder:text-text-white/60"
                />
            </div>
            {expanded && (
                <div className="tab-layout-in flex flex-col">
                    <Divider className="w-[calc(100%-1.5rem)]" />
                    <div className="flex flex-col gap-2.5 px-3 pb-3 pt-1.25">
                        {results.length ? (
                            results.map((entry, index) => {
                                const Icon = entry.icon;
                                const selected = index === active;
                                return (
                                    <button
                                        key={entry.key}
                                        type="button"
                                        onMouseEnter={() => setHighlighted(index)}
                                        onClick={() => onSelect?.(entry)}
                                        className={`flex h-14 shrink-0 cursor-pointer items-center gap-3 rounded-[0.875rem] border px-4 text-left text-[15px] transition-colors duration-175 ease-slow ${
                                            selected
                                                ? "border-[#3b82f6]/70 bg-[#2563eb]/22 text-text-white shadow-[inset_0_1px_0_rgba(255,255,255,0.14)]"
                                                : "border-transparent text-text-white/70"
                                        }`}
                                    >
                                        <Icon strokeWidth={2} className="size-5 shrink-0 opacity-60" />
                                        <span className="min-w-0 truncate">{entry.label.toLowerCase()}</span>
                                        {entry.path.length > 0 && (
                                            <span
                                                className={`ml-auto max-w-[45%] shrink-0 truncate pl-3 text-xs transition-colors duration-175 ease-slow ${
                                                    selected ? "text-text-white/60" : "text-text-white/40"
                                                }`}
                                            >
                                                {entry.path.join(" › ").toLowerCase()}
                                            </span>
                                        )}
                                    </button>
                                );
                            })
                        ) : (
                            <div className="flex h-14 items-center px-4 text-[15px] text-text-white/60">no results</div>
                        )}
                    </div>
                </div>
            )}
        </div>
    );
}

export function Search({ open, ...props }) {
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
    return <SearchPanel {...lastProps.current} leaving={!open} />;
}
