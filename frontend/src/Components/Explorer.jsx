// @limnixz
import {
    IconChevronRight,
    IconRefresh,
    IconSearch,
    IconX,
} from "@tabler/icons-react";
import { memo, useCallback, useEffect, useLayoutEffect, useMemo, useRef, useState } from "react";
import genericClassIcon from "../assets/icons/studio-dark/Class.png";
import { invalidateInstances, loadInstances } from "../utils/instanceLoader";
import { parseExplorerQuery } from "../utils/explorerSearch";
import { useFixedPanel } from "../utils/usePanel";
import { Button } from "./Button";
import { Divider } from "./Divider";

const classIconLoaders = import.meta.glob("../assets/icons/studio-dark/*.png", {
    import: "default",
    query: "?url",
});
const fadeHeight = 44;
const fadeDuration = 300;
const pageSize = 200;
const flushDelay = 150;
const staleAfter = 30000;
const crawlConcurrency = 3;
const crawlMaxPages = 5;
const crawlMaxDepth = 12;
const crawlNodeLimit = 6000;
const rowHeight = 28;
const statusHeight = 24;
const moreHeight = 8;
const overscan = 240;
const animationLifetime = 500;
const leafClasses = new Set([
    "Decal",
    "Texture",
    "Weld",
    "WeldConstraint",
    "Motor6D",
    "SpecialMesh",
    "BlockMesh",
    "ObjectValue",
    "StringValue",
    "IntValue",
    "NumberValue",
    "BoolValue",
    "CFrameValue",
    "Vector3Value",
    "Color3Value",
    "BrickColorValue",
]);

const mayHaveChildren = (node, availability, branches = {}) => {
    const branch = branches[node.path];
    if (branch) return Boolean(branch.children?.length || branch.next);
    return availability[node.path] ?? node.hasChildren ?? !leafClasses.has(node.class);
};

const nodeNeedsChildProbe = (node, availability, branches, loading, errors) =>
    node.hasChildren === undefined &&
    availability[node.path] === undefined &&
    !branches[node.path] &&
    !leafClasses.has(node.class) &&
    !loading.has(node.path) &&
    !errors[node.path];

function ClassIcon({ className }) {
    const [src, setSrc] = useState(genericClassIcon);

    useEffect(() => {
        let cancelled = false;
        const loadIcon = classIconLoaders[`../assets/icons/studio-dark/${className}.png`];

        if (!loadIcon) {
            setSrc(genericClassIcon);
            return () => {
                cancelled = true;
            };
        }

        loadIcon().then((iconUrl) => {
            if (!cancelled) setSrc(iconUrl);
        }).catch((error) => {
            console.error(`Failed to load explorer icon for ${className}`, error);
            if (!cancelled) setSrc(genericClassIcon);
        });

        return () => {
            cancelled = true;
        };
    }, [className]);

    return <img src={src} alt="" aria-hidden="true" className="size-3.5 shrink-0 object-contain" />;
}

function layoutRows({ root, branches, expanded, unfilteredPaths, collapsedSearchPaths, query, filter, loadingPaths, errors, childAvailability }) {
    const classOf = (node) => String(node.class ?? "").toLowerCase();
    const hasCache = new Map();
    const descendantHas = (node) => {
        const cached = hasCache.get(node.path);
        if (cached !== undefined) return cached;
        const result = (branches[node.path]?.children ?? []).some(
            (child) => filter.has.has(classOf(child)) || descendantHas(child),
        );
        hasCache.set(node.path, result);
        return result;
    };
    const directMatch = (node) =>
        (!filter.text || `${node.name} ${node.class}`.toLowerCase().includes(filter.text)) &&
        (!filter.is || filter.is.has(classOf(node))) &&
        (!filter.has || descendantHas(node));
    const matchCache = new Map();
    const matches = (node) => {
        if (!query) return true;
        const cached = matchCache.get(node.path);
        if (cached !== undefined) return cached;
        const result =
            directMatch(node) ||
            Boolean(branches[node.path]?.next) ||
            (branches[node.path]?.children ?? []).some(matches);
        matchCache.set(node.path, result);
        return result;
    };

    const rows = [];
    const visibleNodes = [];
    const hasSearchResults = !query || Boolean(root && matches(root));

    const walk = (node, depth, isFirst, isLast, lines, parent) => {
        const branch = branches[node.path];
        const children = (branch?.children ?? []).filter(
            (child) => unfilteredPaths.has(node.path) || matches(child),
        );
        const open =
            expanded.has(node.path) ||
            Boolean(query && children.length && !collapsedSearchPaths.has(node.path));
        visibleNodes.push(node);
        rows.push({
            kind: "node",
            key: node.path,
            node,
            depth,
            isFirst,
            isLast,
            lines,
            parent,
            open,
            canExpand: mayHaveChildren(node, childAvailability, branches),
            height: rowHeight,
        });
        if (!open) return;

        const childLines = depth > 0 && !isLast ? [...lines, depth * 12 - 8] : lines;
        const status = (kind, extra) =>
            rows.push({
                kind,
                key: `${node.path}#${kind}`,
                lines: childLines,
                height: kind === "more" ? moreHeight : statusHeight,
                ...extra,
            });
        const loading = loadingPaths.has(node.path);
        const error = errors[node.path];

        if (loading) status("loading");
        if (error) status("error", { node, message: error });
        children.forEach((child, index) =>
            walk(child, depth + 1, index === 0, index === children.length - 1, childLines, node.path),
        );
        if (branch && !branch.children?.length && !loading && !error) status("empty");
        if (branch?.next && !error) status("more", { path: node.path, next: branch.next });
    };

    if (root && hasSearchResults) walk(root, 0, true, true, [], null);

    const offsets = new Array(rows.length + 1);
    let total = 0;
    for (let index = 0; index < rows.length; index++) {
        offsets[index] = total;
        total += rows[index].height;
    }
    offsets[rows.length] = total;

    return { rows, offsets, total, visibleNodes, hasSearchResults };
}

const indexAt = (offsets, y) => {
    let low = 0;
    let high = offsets.length - 1;
    while (low < high) {
        const mid = (low + high + 1) >> 1;
        if (offsets[mid] <= y) low = mid;
        else high = mid - 1;
    }
    return low;
};

function Lines({ lines }) {
    return lines.map((x) => (
        <span
            key={x}
            aria-hidden="true"
            className="absolute inset-y-0 z-0 rounded-full bg-divider"
            style={{ left: `${x}px`, width: "var(--divider-height)" }}
        />
    ));
}

const Row = memo(function Row({ row, top, selected, animation, actions }) {
    const style = { top, height: row.height };

    if (row.kind === "more") {
        return (
            <div className="absolute inset-x-0" style={style}>
                <Lines lines={row.lines} />
            </div>
        );
    }

    if (row.kind !== "node") {
        return (
            <div className="absolute inset-x-0" style={style}>
                <Lines lines={row.lines} />
                {row.kind === "error" ? (
                    <div className="relative z-10 flex h-full items-center justify-between gap-2 pl-9 pr-2">
                        <span className="min-w-0 truncate text-[10px] text-text-white/50" title={row.message}>{row.message}</span>
                        <button
                            type="button"
                            onClick={() => actions.retry(row.node)}
                            className="shrink-0 cursor-pointer rounded-md border-2 border-transparent px-1.5 py-0.5 text-[10px] text-text-white/70 transition-colors hover:border-hover"
                        >
                            retry
                        </button>
                    </div>
                ) : (
                    <p className={`relative z-10 flex h-full items-center pl-9 text-[10px] ${row.kind === "loading" ? "text-text-white/40" : "text-text-white/35"}`}>
                        {row.kind === "loading" ? "loading..." : "empty"}
                    </p>
                )}
            </div>
        );
    }

    const { node, depth, isFirst, isLast, open, canExpand } = row;
    const connectorX = depth * 12 - 8;

    return (
        <div className="absolute inset-x-0" style={style} data-tree-node={node.path}>
            <Lines lines={row.lines} />
            {depth > 0 && !isFirst && (
                <span
                    aria-hidden="true"
                    className="absolute top-0 z-0 rounded-full bg-divider"
                    style={{ left: `${connectorX}px`, width: "var(--divider-height)", height: "14px" }}
                />
            )}
            {depth > 0 && !isLast && (
                <span
                    aria-hidden="true"
                    className="absolute bottom-0 top-3.5 z-0 rounded-full bg-divider"
                    style={{ left: `${connectorX}px`, width: "var(--divider-height)" }}
                />
            )}
            <div
                data-tree-row
                className={`relative z-10 flex h-7 min-w-0 items-center gap-1 ${animation ? "explorer-row-in" : ""}`}
                style={{
                    paddingLeft: `${depth * 12}px`,
                    animationDelay: animation == null ? undefined : `${animation.delay}ms`,
                }}
            >
                <button
                    type="button"
                    aria-label={canExpand ? `${open ? "Collapse" : "Expand"} ${node.name}` : `${node.name} has no children`}
                    aria-expanded={open}
                    disabled={!canExpand}
                    onClick={() => actions.toggle(node, open)}
                    className={`flex size-6 shrink-0 items-center justify-center rounded-md ${
                        canExpand
                            ? "cursor-pointer text-text-white/50 transition-colors hover:bg-hover hover:text-text-white"
                            : "cursor-default text-text-white/50 opacity-30"
                    }`}
                >
                    {canExpand && <IconChevronRight className={`size-3.5 transition-transform ${open ? "rotate-90" : ""}`} />}
                </button>
                <button
                    type="button"
                    title={node.path}
                    aria-selected={selected}
                    onClick={(event) => actions.select(node, event)}
                    className={`flex h-7 min-w-0 flex-1 items-center gap-2 rounded-md px-1.5 text-left transition-colors ${
                        selected
                            ? "bg-hover text-text-white"
                            : "text-text-white/75 hover:bg-hover/70 hover:text-text-white"
                    }`}
                    style={{ paddingLeft: "6px" }}
                >
                    <ClassIcon className={node.class} />
                    <span className="min-w-0 flex-1 truncate text-xs">{node.name || "(unnamed)"}</span>
                    <span className="shrink-0 truncate text-[10px] text-text-white/40">{node.class}</span>
                </button>
            </div>
        </div>
    );
});

function ExplorerPanel({ registry, leaving, onClose }) {
    const panelRef = useRef(null);
    const scrollRef = useRef(null);
    const contentRef = useRef(null);
    const listRef = useRef(null);
    const spacerRef = useRef(null);
    const loadingRef = useRef(new Set());
    const [root, setRoot] = useState(null);
    const [branches, setBranches] = useState({});
    const [expanded, setExpanded] = useState(() => new Set());
    const [unfilteredPaths, setUnfilteredPaths] = useState(() => new Set());
    const [collapsedSearchPaths, setCollapsedSearchPaths] = useState(() => new Set());
    const [childAvailability, setChildAvailability] = useState({});
    const [loadingPaths, setLoadingPaths] = useState(() => new Set());
    const [errors, setErrors] = useState({});
    const [selected, setSelected] = useState(null);
    const [selectedPaths, setSelectedPaths] = useState(() => new Set());
    const selectionAnchor = useRef(null);
    const [search, setSearch] = useState("");
    const [rootLoading, setRootLoading] = useState(true);
    const [rootError, setRootError] = useState("");
    const [scrollable, setScrollable] = useState(false);
    const [fade, setFade] = useState(false);
    const [refreshKey, setRefreshKey] = useState(0);
    const [indexing, setIndexing] = useState(0);
    const [range, setRange] = useState({ start: 0, end: 60 });
    const [animated, setAnimated] = useState({});
    const fadeSize = useRef(0);
    const branchesRef = useRef({});
    const availabilityRef = useRef({});
    const flushTimerRef = useRef(0);
    const progressRef = useRef(0);
    const crawlTokenRef = useRef(0);
    const lastRefreshRef = useRef(Date.now());
    const rootShownRef = useRef(false);
    const pendingAnimationRef = useRef(null);
    const animationTimerRef = useRef(0);
    const layoutRef = useRef({ offsets: [0] });
    const actionsRef = useRef({});
    const expandedRef = useRef(expanded);
    expandedRef.current = expanded;
    useFixedPanel(registry, "explorer", panelRef);

    useLayoutEffect(() => {
        const body = scrollRef.current;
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
    }, []);

    useEffect(() => {
        const body = scrollRef.current;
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

    const computeRange = useCallback(() => {
        const scroll = scrollRef.current;
        const list = listRef.current;
        if (!scroll || !list) return;
        const { offsets } = layoutRef.current;
        const count = offsets.length - 1;
        const top = scroll.getBoundingClientRect().top - list.getBoundingClientRect().top - overscan;
        const bottom = top + scroll.clientHeight + overscan * 2;
        const start = Math.min(count, Math.max(0, indexAt(offsets, top)));
        const end = Math.min(count, indexAt(offsets, bottom) + 1);
        setRange((current) => (current.start === start && current.end === end ? current : { start, end }));
    }, []);

    useEffect(() => {
        const body = scrollRef.current;
        if (!body) return;
        let frame = 0;
        const onScroll = () => {
            if (frame) return;
            frame = requestAnimationFrame(() => {
                frame = 0;
                computeRange();
            });
        };
        body.addEventListener("scroll", onScroll, { passive: true });
        const observer = new ResizeObserver(computeRange);
        observer.observe(body);
        return () => {
            cancelAnimationFrame(frame);
            body.removeEventListener("scroll", onScroll);
            observer.disconnect();
        };
    }, [computeRange]);

    const flushNow = useCallback(() => {
        clearTimeout(flushTimerRef.current);
        flushTimerRef.current = 0;
        setBranches({ ...branchesRef.current });
        setChildAvailability({ ...availabilityRef.current });
        setIndexing(progressRef.current);
    }, []);

    const scheduleFlush = useCallback(() => {
        if (!flushTimerRef.current) flushTimerRef.current = setTimeout(flushNow, flushDelay);
    }, [flushNow]);

    useEffect(
        () => () => {
            clearTimeout(flushTimerRef.current);
            clearTimeout(animationTimerRef.current);
            crawlTokenRef.current += 1;
        },
        [],
    );

    const appendPage = (path, endpoint, page) => {
        const current = branchesRef.current[path];
        if (!current || current.next !== endpoint) return false;
        branchesRef.current[path] = { ...page, path, children: [...current.children, ...page.children] };
        return true;
    };

    useEffect(() => {
        let cancelled = false;
        setRootError("");
        setRootLoading(true);
        if (refreshKey > 0) invalidateInstances();

        loadInstances("instances", "high")
            .then((data) => {
                if (!Array.isArray(data?.children) || typeof data.path !== "string") {
                    throw new Error("The instances API returned an invalid tree.");
                }
                if (cancelled) return;
                const keep = expandedRef.current;
                branchesRef.current = Object.fromEntries(
                    Object.entries(branchesRef.current).filter(([path]) => keep.has(path)),
                );
                availabilityRef.current = Object.fromEntries(
                    Object.entries(branchesRef.current).map(([path, branch]) => [
                        path,
                        Boolean(branch.children?.length || branch.next),
                    ]),
                );
                branchesRef.current[data.path] = data;
                availabilityRef.current[data.path] = data.children.length > 0 || Boolean(data.next);
                lastRefreshRef.current = Date.now();
                if (!rootShownRef.current) {
                    rootShownRef.current = true;
                    pendingAnimationRef.current = data.path;
                }
                setRoot(data);
                flushNow();
                if (refreshKey > 0) {
                    for (const path of keep) {
                        if (path !== data.path) loadPage(path, path, false, "low");
                    }
                }
                setExpanded((current) => new Set(current).add(data.path));
                setSelected((current) => current?.path === data.path ? data : current ?? data);
                setSelectedPaths((current) => current.size ? current : new Set([data.path]));
            })
            .catch((error) => {
                if (!cancelled) setRootError(error instanceof Error ? error.message : String(error));
            })
            .finally(() => {
                if (!cancelled) setRootLoading(false);
            });

        return () => {
            cancelled = true;
        };
    }, [refreshKey, flushNow]);

    const loadPage = async (path, endpoint = path, append = false, priority = "high") => {
        if (loadingRef.current.has(path)) return;
        loadingRef.current.add(path);
        setLoadingPaths((current) => new Set(current).add(path));
        setErrors((current) => {
            const next = { ...current };
            delete next[path];
            return next;
        });

        try {
            const page = await loadInstances(endpoint, priority);
            if (!Array.isArray(page?.children)) {
                throw new Error("The instances API returned an invalid tree.");
            }
            if (append) appendPage(path, endpoint, page);
            else branchesRef.current[path] = { ...page, path };
            availabilityRef.current[path] = append || page.children.length > 0 || Boolean(page.next);
            flushNow();
        } catch (error) {
            if (error?.cancelled) return;
            setErrors((current) => ({
                ...current,
                [path]: error instanceof Error ? error.message : String(error),
            }));
        } finally {
            loadingRef.current.delete(path);
            setLoadingPaths((current) => {
                const next = new Set(current);
                next.delete(path);
                return next;
            });
        }
    };

    const filter = useMemo(() => parseExplorerQuery(search), [search]);
    const query = filter.active ? search.trim().toLowerCase() : "";

    const toggleNode = (node, isExpanded) => {
        if (isExpanded) {
            setExpanded((current) => {
                const next = new Set(current);
                next.delete(node.path);
                return next;
            });
            if (pendingAnimationRef.current === node.path) pendingAnimationRef.current = null;
            if (query) {
                setUnfilteredPaths((current) => {
                    const next = new Set(current);
                    next.delete(node.path);
                    return next;
                });
                setCollapsedSearchPaths((current) => new Set(current).add(node.path));
            }
            return;
        }
        pendingAnimationRef.current = node.path;
        setExpanded((current) => new Set(current).add(node.path));
        if (query) {
            setUnfilteredPaths((current) => new Set(current).add(node.path));
            setCollapsedSearchPaths((current) => {
                const next = new Set(current);
                next.delete(node.path);
                return next;
            });
        }
        if (!branchesRef.current[node.path] && mayHaveChildren(node, availabilityRef.current, branchesRef.current)) {
            loadPage(node.path);
        }
    };

    const loadMore = (path, next) => loadPage(path, next, true);

    useEffect(() => {
        if (!filter.active || !root || rootLoading) {
            progressRef.current = 0;
            setIndexing(0);
            return;
        }

        const token = ++crawlTokenRef.current;
        const queue = [{ path: root.path, depth: 0 }];
        const queued = new Set([root.path]);
        let running = 0;
        let visitedCount = 0;

        const enqueueChildren = (children, depth) => {
            if (depth > crawlMaxDepth) return;
            for (const child of children) {
                if (queued.has(child.path) || !mayHaveChildren(child, availabilityRef.current, branchesRef.current)) continue;
                queued.add(child.path);
                queue.push({ path: child.path, depth });
            }
        };

        const visit = async ({ path, depth }) => {
            let branch = branchesRef.current[path];
            if (!branch) {
                const page = await loadInstances(path, "low");
                if (token !== crawlTokenRef.current) return;
                branchesRef.current[path] ??= { ...page, path };
                branch = branchesRef.current[path];
                availabilityRef.current[path] = branch.children.length > 0 || Boolean(branch.next);
            }
            enqueueChildren(branch.children, depth + 1);

            while (branch.next && Math.ceil(branch.children.length / pageSize) < crawlMaxPages) {
                const endpoint = branch.next;
                const page = await loadInstances(endpoint, "low");
                if (token !== crawlTokenRef.current) return;
                appendPage(path, endpoint, page);
                branch = branchesRef.current[path];
                enqueueChildren(branch.children, depth + 1);
                scheduleFlush();
                if (!page.children.length) break;
            }
        };

        const pump = () => {
            if (token !== crawlTokenRef.current) return;
            while (running < crawlConcurrency && queue.length && visitedCount < crawlNodeLimit) {
                const item = queue.shift();
                visitedCount += 1;
                running += 1;
                visit(item)
                    .catch(() => {})
                    .finally(() => {
                        running -= 1;
                        pump();
                    });
            }
            progressRef.current = visitedCount >= crawlNodeLimit ? 0 : queue.length + running;
            scheduleFlush();
        };

        pump();
        return () => {
            crawlTokenRef.current += 1;
        };
    }, [filter.active, root, rootLoading, scheduleFlush]);

    const { rows, offsets, total, visibleNodes, hasSearchResults } = useMemo(
        () =>
            layoutRows({
                root,
                branches,
                expanded,
                unfilteredPaths,
                collapsedSearchPaths,
                query,
                filter,
                loadingPaths,
                errors,
                childAvailability,
            }),
        [root, branches, expanded, unfilteredPaths, collapsedSearchPaths, query, filter, loadingPaths, errors, childAvailability],
    );
    layoutRef.current = { offsets };

    useLayoutEffect(() => {
        computeRange();
    }, [rows, computeRange]);

    useLayoutEffect(() => {
        const pending = pendingAnimationRef.current;
        if (!pending) return;
        if (errors[pending] || !expanded.has(pending)) {
            pendingAnimationRef.current = null;
            return;
        }
        if (!branches[pending]) return;
        pendingAnimationRef.current = null;

        const scroll = scrollRef.current;
        const list = listRef.current;
        if (!scroll || !list) return;
        const viewTop = scroll.getBoundingClientRect().top - list.getBoundingClientRect().top;
        const viewBottom = viewTop + scroll.clientHeight;
        const next = {};
        let order = 0;
        rows.forEach((row, index) => {
            if (row.kind !== "node" || row.parent !== pending) return;
            if (offsets[index + 1] <= viewTop || offsets[index] >= viewBottom) return;
            next[row.key] = { delay: order * 7 };
            order += 1;
        });
        clearTimeout(animationTimerRef.current);
        setAnimated(next);
        animationTimerRef.current = setTimeout(() => setAnimated({}), animationLifetime);
    }, [rows, offsets, branches, errors, expanded]);

    useEffect(() => {
        const end = Math.min(range.end, rows.length);
        for (let index = range.start; index < end; index++) {
            const row = rows[index];
            if (row.kind === "more") {
                loadMore(row.path, row.next);
                continue;
            }
            if (
                row.kind === "node" &&
                !filter.active &&
                nodeNeedsChildProbe(row.node, availabilityRef.current, branchesRef.current, loadingRef.current, errors)
            ) {
                loadPage(row.node.path, row.node.path, false, "low");
            }
        }
    }, [rows, range, filter.active, errors]);

    const expandAncestors = (path) => {
        const ancestors = [];
        const find = (node) => {
            if (node.path === path) return true;
            for (const child of branches[node.path]?.children ?? []) {
                ancestors.push(node.path);
                if (find(child)) return true;
                ancestors.pop();
            }
            return false;
        };
        if (root && find(root)) {
            setExpanded((current) => new Set([...current, ...ancestors]));
        }
    };

    const selectNode = (node, event) => {
        const currentIndex = visibleNodes.findIndex((item) => item.path === node.path);
        const anchorIndex = visibleNodes.findIndex((item) => item.path === selectionAnchor.current);

        if (event.shiftKey && anchorIndex >= 0) {
            const start = Math.min(anchorIndex, currentIndex);
            const end = Math.max(anchorIndex, currentIndex);
            const selection = visibleNodes.slice(start, end + 1);
            setSelectedPaths(new Set(selection.map((item) => item.path)));
            setSelected(node);
            if (query) expandAncestors(node.path);
            return;
        }

        if (event.metaKey || event.ctrlKey) {
            const next = new Set(selectedPaths);
            if (next.has(node.path)) next.delete(node.path);
            else next.add(node.path);
            setSelectedPaths(next);
            const primaryPath = next.has(node.path) ? node.path : [...next].at(-1);
            const primaryNode = visibleNodes.find((item) => item.path === primaryPath) ?? null;
            setSelected(primaryNode);
            selectionAnchor.current = node.path;
            if (query && primaryNode) expandAncestors(primaryNode.path);
            return;
        }

        setSelectedPaths(new Set([node.path]));
        setSelected(node);
        selectionAnchor.current = node.path;
        if (query) expandAncestors(node.path);
    };

    const retryNode = (node) => {
        const branch = branchesRef.current[node.path];
        return branch?.next ? loadPage(node.path, branch.next, true) : loadPage(node.path);
    };

    actionsRef.current = { select: selectNode, toggle: toggleNode, retry: retryNode };
    const actions = useMemo(
        () => ({
            select: (node, event) => actionsRef.current.select(node, event),
            toggle: (node, isExpanded) => actionsRef.current.toggle(node, isExpanded),
            retry: (node) => actionsRef.current.retry(node),
        }),
        [],
    );

    const rendered = rows.slice(range.start, Math.min(range.end, rows.length));

    return (
        <aside
            ref={panelRef}
            data-solid
            className={`fixed bottom-4 right-4 top-4 flex w-80 max-w-[calc(100vw-2rem)] select-none flex-col overflow-hidden rounded-2xl border-3 border-stroke bg-toolbar shadow-[0_2px_8px_1px_rgba(0,0,0,0.27)] ${
                leaving ? "panel-out pointer-events-none" : "panel-in"
            }`}
        >
            <header className="flex h-10 shrink-0 items-center justify-between px-3">
                <span className="min-w-0 truncate font-medium text-text-white">explorer</span>
                <div className="flex items-center gap-1">
                    <Button
                        aria-label="Refresh explorer"
                        title="Refresh"
                        onClick={() => setRefreshKey((current) => current + 1)}
                        className="size-7 rounded-md p-1"
                    >
                        <IconRefresh className="size-4" />
                    </Button>
                    <button
                        type="button"
                        aria-label="Close"
                        onClick={onClose}
                        className="rounded-md p-0.5 cursor-pointer text-text-white/60 transition-colors border-2 border-transparent hover:border-hover"
                    >
                        <IconX strokeWidth={2} className="size-5.5" />
                    </button>
                </div>
            </header>
            <div className="shrink-0 px-3 pb-2">
                <div className="flex h-8 items-center gap-2 rounded-lg border-2 border-stroke bg-toolbar px-2">
                    <IconSearch className="size-3.5 shrink-0 text-text-white/45" />
                    <input
                        value={search}
                        onFocus={() => {
                            if (Date.now() - lastRefreshRef.current > staleAfter) setRefreshKey((current) => current + 1);
                        }}
                        onChange={(event) => {
                            setSearch(event.target.value);
                            setUnfilteredPaths(new Set());
                            setCollapsedSearchPaths(new Set());
                        }}
                        placeholder="search..."
                        spellCheck={false}
                        autoComplete="off"
                        className="min-w-0 flex-1 bg-transparent text-xs text-text-white outline-none placeholder:text-text-white/40"
                    />
                    {search && (
                        <button
                            type="button"
                            aria-label="Clear search"
                            onClick={() => setSearch("")}
                            className="shrink-0 cursor-pointer rounded p-0.5 text-text-white/50 transition-colors hover:bg-hover hover:text-text-white"
                        >
                            <IconX className="size-3.5" />
                        </button>
                    )}
                </div>
            </div>
            <Divider className="w-[calc(100%-1.5rem)]" />
            <div
                ref={scrollRef}
                className="scroll-fade min-h-0 flex-1 overflow-y-auto overflow-x-hidden px-2 py-2 scrollbar-none [&::-webkit-scrollbar]:hidden"
            >
                <div ref={contentRef}>
                    {rootLoading && <p className="px-2 py-1 text-xs text-text-white/50">loading instances...</p>}
                    {rootError && (
                        <div className="flex flex-col items-start gap-2 px-2 py-1">
                            <p className="wrap-break-word text-xs text-text-white/55">{rootError}</p>
                            <Button onClick={() => setRefreshKey((current) => current + 1)}>retry</Button>
                        </div>
                    )}
                    <div ref={listRef} className="relative" style={{ height: total }}>
                        {rendered.map((row, offset) => (
                            <Row
                                key={row.key}
                                row={row}
                                top={offsets[range.start + offset]}
                                selected={row.kind === "node" && selectedPaths.has(row.node.path)}
                                animation={animated[row.key]}
                                actions={actions}
                            />
                        ))}
                    </div>
                    {root && query && !hasSearchResults && indexing === 0 && (
                        <p className="px-2 py-1 text-xs text-text-white/45">no matching instances</p>
                    )}
                </div>
                {scrollable && <div ref={spacerRef} aria-hidden="true" className="h-7 shrink-0" />}
            </div>
            <Divider className="w-[calc(100%-1.5rem)]" />
            <footer className="shrink-0 px-3 py-2">
                <p className="truncate text-xs font-medium text-text-white">{selected?.name ?? "no selection"}</p>
                {selected && (
                    <>
                        <p className="truncate text-[10px] text-text-white/45">{selected.class}</p>
                        <p className="break-all text-[10px] text-text-white/35">{selected.path}</p>
                    </>
                )}
            </footer>
        </aside>
    );
}

export function Explorer({ open, ...props }) {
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
    return <ExplorerPanel {...lastProps.current} leaving={!open} />;
}
