// @limnixz
import { useEffect, useId, useLayoutEffect, useRef, useState } from "react";
import { createPortal } from "react-dom";
import { IconChevronDown } from "@tabler/icons-react";

const sizes = {
    md: { trigger: "h-7 px-2.5", option: "h-7 px-2.5", icon: "size-4", row: 28 },
    sm: { trigger: "h-6 px-2", option: "h-6 px-2", icon: "size-3.5", row: 24 },
};

const menuGap = 4;
const menuChrome = 12;
const optionGap = 2;
const maxMenuHeight = 192;
const edgePadding = 8;
const leaveDuration = 250;

const normalize = (option) => (option !== null && typeof option === "object" ? option : { value: option, label: String(option) });

function OptionImage({ src }) {
    const [failed, setFailed] = useState(false);
    useEffect(() => setFailed(false), [src]);
    return (
        <img
            src={src}
            alt=""
            draggable={false}
            loading="lazy"
            onError={() => setFailed(true)}
            className={`size-3.5 shrink-0 rounded-full bg-hover object-cover ${failed ? "invisible" : ""}`}
        />
    );
}

export function Dropdown({ options = [], value, onChange, size = "md", label, placeholder = "select...", disabled = false, visible = true, delay = 0, fullWidth = false, fixedWidth = 0, className = "" }) {
    const s = sizes[size] ?? sizes.md;
    const pop = `origin-center transition-[opacity,scale,filter] duration-250 ease-slow ${
        visible ? "scale-100 opacity-100 blur-none" : "scale-105 opacity-0 blur-[4px]"
    }`;
    const popStyle = { transitionDelay: `${delay}ms` };
    const triggerPop = `origin-center transition-[opacity,scale,filter,width] duration-250 ease-slow ${
        visible ? "scale-100 opacity-100 blur-none" : "scale-105 opacity-0 blur-[4px]"
    }`;
    const items = options.map(normalize);
    const imagePad = items.some((item) => item.image) ? "pl-5" : "";

    const [innerValue, setInnerValue] = useState(undefined);
    const current = value === undefined ? innerValue : value;
    const selectedIndex = items.findIndex((item) => item.value === current);
    const selected = items[selectedIndex];

    const [open, setOpen] = useState(false);
    const [mounted, setMounted] = useState(false);
    const [shown, setShown] = useState(false);
    const [highlighted, setHighlighted] = useState(0);
    const [pos, setPos] = useState(null);

    const triggerRef = useRef(null);
    const menuRef = useRef(null);
    const listId = useId();

    const rootRef = useRef(null);
    const labelRef = useRef(null);
    const measureRef = useRef(null);
    const [openWidth, setOpenWidth] = useState(fixedWidth);
    const [labelHidden, setLabelHidden] = useState(false);

    useLayoutEffect(() => {
        if (!fixedWidth) return;
        if (!open) {
            setLabelHidden(false);
            return;
        }
        const fit = () => {
            const root = rootRef.current;
            const measure = measureRef.current;
            if (!root || !measure) return;
            const wanted = Math.max(measure.offsetWidth, fixedWidth);
            const labelElement = labelRef.current;
            const labelWidth = labelElement ? labelElement.scrollWidth - parseFloat(getComputedStyle(labelElement).paddingRight) + 8 : 0;
            const fits = labelWidth + wanted <= root.clientWidth;
            setLabelHidden(!fits);
            setOpenWidth(Math.min(wanted, fits ? root.clientWidth - labelWidth : root.clientWidth));
        };
        fit();
        const observer = new ResizeObserver(fit);
        observer.observe(rootRef.current);
        return () => observer.disconnect();
    }, [open, fixedWidth, items.length, label, placeholder]);

    const place = () => {
        const rect = triggerRef.current?.getBoundingClientRect();
        if (!rect) return;
        const wanted = Math.min(maxMenuHeight, items.length * s.row + Math.max(0, items.length - 1) * optionGap + menuChrome);
        const below = window.innerHeight - rect.bottom - menuGap - edgePadding;
        const above = rect.top - menuGap - edgePadding;
        const up = below < wanted && above > below;
        setPos({
            up,
            right: window.innerWidth - rect.right,
            minWidth: rect.width,
            maxHeight: Math.max(s.row + menuChrome, Math.min(maxMenuHeight, up ? above : below)),
            ...(up ? { bottom: window.innerHeight - rect.top + menuGap } : { top: rect.bottom + menuGap }),
        });
    };
    const latestPlace = useRef(place);
    latestPlace.current = place;

    const openMenu = () => {
        if (disabled || !items.length) return;
        setHighlighted(selectedIndex >= 0 ? selectedIndex : 0);
        setOpen(true);
    };

    const select = (item) => {
        if (!item) return;
        if (value === undefined) setInnerValue(item.value);
        onChange?.(item.value);
        setOpen(false);
    };

    useLayoutEffect(() => {
        if (open) latestPlace.current();
    }, [open, items.length]);

    useEffect(() => {
        if (open) {
            setMounted(true);
            return;
        }
        const timeoutId = setTimeout(() => setMounted(false), leaveDuration);
        return () => clearTimeout(timeoutId);
    }, [open]);

    useEffect(() => {
        if (!open || !mounted) {
            setShown(false);
            return;
        }
        let inner = 0;
        const outer = requestAnimationFrame(() => {
            inner = requestAnimationFrame(() => setShown(true));
        });
        return () => {
            cancelAnimationFrame(outer);
            cancelAnimationFrame(inner);
        };
    }, [open, mounted]);

    useEffect(() => {
        if (!open) return;
        const close = () => setOpen(false);
        const reposition = () => latestPlace.current();
        const onPointerDown = (event) => {
            if (triggerRef.current?.contains(event.target) || menuRef.current?.contains(event.target)) return;
            close();
        };
        window.addEventListener("resize", reposition);
        window.addEventListener("scroll", reposition, true);
        document.addEventListener("pointerdown", onPointerDown, true);
        document.addEventListener("seraph-outside-click", close);
        return () => {
            window.removeEventListener("resize", reposition);
            window.removeEventListener("scroll", reposition, true);
            document.removeEventListener("pointerdown", onPointerDown, true);
            document.removeEventListener("seraph-outside-click", close);
        };
    }, [open]);

    useEffect(() => {
        if (!open || !mounted) return;
        menuRef.current?.querySelector(`[data-index="${highlighted}"]`)?.scrollIntoView({ block: "nearest" });
    }, [highlighted, open, mounted]);

    const onKeyDown = (event) => {
        if (disabled) return;
        if (!open) {
            if (["ArrowDown", "ArrowUp", "Enter", " "].includes(event.key)) {
                event.preventDefault();
                openMenu();
            }
            return;
        }
        const last = items.length - 1;
        switch (event.key) {
            case "ArrowDown":
                setHighlighted((index) => Math.min(last, index + 1));
                break;
            case "ArrowUp":
                setHighlighted((index) => Math.max(0, index - 1));
                break;
            case "Home":
                setHighlighted(0);
                break;
            case "End":
                setHighlighted(last);
                break;
            case "Enter":
            case " ":
                select(items[highlighted]);
                break;
            case "Escape":
                setOpen(false);
                break;
            case "Tab":
                setOpen(false);
                return;
            default:
                return;
        }
        event.preventDefault();
    };

    return (
        <div ref={rootRef} className={`relative flex w-full min-w-0 items-center ${fixedWidth ? "" : "gap-2"} ${className}`}>
            {label !== undefined && (
                <span
                    ref={labelRef}
                    className={
                        fixedWidth
                            ? `min-w-0 origin-center truncate text-xs text-text-white transition-[opacity,scale,filter,max-width,padding] duration-250 ease-slow ${
                                  labelHidden
                                      ? "max-w-0 scale-100 pr-0 opacity-0 blur-none"
                                      : `max-w-full pr-2 ${visible ? "scale-100 opacity-100 blur-none" : "scale-105 opacity-0 blur-[4px]"}`
                              }`
                            : `min-w-0 truncate text-xs text-text-white ${pop}`
                    }
                    style={fixedWidth ? { transitionDelay: `${delay}ms, ${delay}ms, ${delay}ms, 0ms, 0ms` } : popStyle}
                >
                    {label}
                </span>
            )}
            {!fullWidth && <span aria-hidden="true" className={fixedWidth ? "min-w-0 flex-1" : "min-w-2 flex-1"} />}
            <button
                ref={triggerRef}
                type="button"
                role="combobox"
                aria-haspopup="listbox"
                aria-expanded={open}
                aria-controls={open ? listId : undefined}
                aria-activedescendant={open ? `${listId}-${highlighted}` : undefined}
                aria-label={typeof label === "string" ? label : undefined}
                disabled={disabled}
                onClick={() => (open ? setOpen(false) : openMenu())}
                onKeyDown={onKeyDown}
                style={fixedWidth ? { transitionDelay: `${delay}ms, ${delay}ms, ${delay}ms, 0ms`, width: open ? openWidth : fixedWidth } : popStyle}
                className={`flex ${fullWidth ? "w-full min-w-0" : fixedWidth ? "max-w-full shrink-0" : "w-fit max-w-full shrink-0"} items-center gap-2 rounded-md border-2 bg-toolbar text-left text-xs outline-none disabled:cursor-not-allowed disabled:opacity-50 ${fixedWidth ? triggerPop : pop} ${s.trigger} ${
                    disabled ? "" : "cursor-pointer"
                } border-stroke`}
            >
                <span className={`grid min-w-0 ${fullWidth || fixedWidth ? "flex-1" : ""}`}>
                    {(fullWidth || fixedWidth ? [] : [...items.map((item) => item.label), placeholder]).map((text, index) => (
                        <span key={index} aria-hidden="true" className={`invisible col-start-1 row-start-1 truncate ${imagePad}`}>
                            {text}
                        </span>
                    ))}
                    <span className={`col-start-1 row-start-1 flex min-w-0 items-center gap-1.5 ${selected ? "text-text-white" : "text-text-white/60"}`}>
                        {selected?.image && <OptionImage src={selected.image} />}
                        <span className="min-w-0 truncate">{selected ? selected.label : placeholder}</span>
                    </span>
                </span>
                <IconChevronDown
                    strokeWidth={2}
                    className={`shrink-0 transition-[transform,color] duration-175 ease-out ${s.icon} ${open ? "rotate-180 text-text-white" : "text-text-white/60"}`}
                />
            </button>
            {fixedWidth > 0 && (
                <span
                    ref={measureRef}
                    aria-hidden="true"
                    className={`pointer-events-none invisible absolute left-0 top-0 flex items-center gap-2 whitespace-nowrap rounded-md border-2 text-xs ${s.trigger}`}
                >
                    <span className="grid">
                        {[...items.map((item) => item.label), placeholder].map((text, index) => (
                            <span key={index} className={`col-start-1 row-start-1 ${imagePad}`}>
                                {text}
                            </span>
                        ))}
                    </span>
                    <span className={`shrink-0 ${s.icon}`} />
                </span>
            )}
            {mounted &&
                pos &&
                createPortal(
                    <div
                        ref={menuRef}
                        id={listId}
                        role="listbox"
                        data-solid
                        onMouseDown={(event) => event.preventDefault()}
                        className={`fixed z-50 flex origin-center flex-col gap-0.5 overflow-y-auto rounded-lg border-2 border-stroke bg-toolbar p-1 shadow-[0_8px_24px_rgba(0,0,0,0.16)] transition-[opacity,scale,filter] duration-250 ease-slow [scrollbar-width:none] [&::-webkit-scrollbar]:hidden ${
                            open && shown ? "scale-100 opacity-100 blur-none" : "scale-105 opacity-0 blur-[4px]"
                        } ${open ? "" : "pointer-events-none"}`}
                        style={{
                            right: pos.right,
                            minWidth: pos.minWidth,
                            width: "max-content",
                            maxWidth: "calc(100vw - 1rem)",
                            top: pos.top,
                            bottom: pos.bottom,
                            maxHeight: pos.maxHeight,
                        }}
                    >
                        {items.map((item, index) => {
                            const active = index === selectedIndex;
                            return (
                                <div
                                    key={String(item.value)}
                                    id={`${listId}-${index}`}
                                    role="option"
                                    aria-selected={active}
                                    data-index={index}
                                    onMouseEnter={() => setHighlighted(index)}
                                    onClick={() => select(item)}
                                    className={`flex shrink-0 cursor-pointer items-center rounded-sm text-xs transition-colors duration-175 ease-slow ${s.option} ${
                                        active
                                            ? "bg-hover text-text-white"
                                            : index === highlighted
                                              ? "bg-hover/60 text-text-white"
                                              : "text-text-white/60"
                                    }`}
                                >
                                    {item.image && <OptionImage src={item.image} />}
                                    <span className={`min-w-0 truncate ${item.image ? "ml-1.5" : ""}`}>{item.label}</span>
                                </div>
                            );
                        })}
                    </div>,
                    document.body,
                )}
        </div>
    );
}
