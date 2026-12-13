// @limnixz
import { useEffect, useRef, useState } from "react";

const sizes = {
    md: { bar: "h-2.5", knob: 16, knobClass: "size-4", box: "h-4" },
    sm: { bar: "h-2", knob: 14, knobClass: "size-3.5", box: "h-3.5" },
};

const clamp = (value, min, max) => Math.min(max, Math.max(min, value));
const decimalsOf = (step) => String(step).split(".")[1]?.length ?? 0;

export function Slider({ value = 0, min = 0, max = 100, step = 1, onChange, size = "md", label, unit = "", className = "" }) {
    const s = sizes[size] ?? sizes.md;
    const trackRef = useRef(null);
    const [dragging, setDragging] = useState(false);
    const [draft, setDraft] = useState(null);
    const cancelled = useRef(false);

    const range = max - min;
    const current = clamp(value, min, max);
    const progress = range > 0 ? (current - min) / range : 0;
    const shown = Number.isFinite(value) ? Math.max(min, value) : current;
    const text = draft ?? String(shown);

    const commit = () => {
        const typed = draft?.trim();
        const skip = cancelled.current;
        cancelled.current = false;
        setDraft(null);
        if (skip || !typed) return;
        const number = Number(typed);
        if (!Number.isFinite(number)) return;
        const next = Number(Math.max(min, number).toFixed(decimalsOf(step)));
        if (next !== shown) onChange?.(next);
    };

    const onFieldKeyDown = (event) => {
        event.stopPropagation();
        if (event.key === "Enter") event.currentTarget.blur();
        else if (event.key === "Escape") cancelled.current = true;
    };

    const valueAt = (clientX) => {
        const rect = trackRef.current.getBoundingClientRect();
        const usable = rect.width - s.knob;
        const ratio = usable > 0 ? clamp((clientX - rect.left - s.knob / 2) / usable, 0, 1) : 0;
        const stepped = Math.round((ratio * range) / step) * step + min;
        return clamp(Number(stepped.toFixed(decimalsOf(step))), min, max);
    };

    const latest = useRef({});
    latest.current = { valueAt, onChange };

    useEffect(() => {
        if (!dragging) return;
        const move = (event) => latest.current.onChange?.(latest.current.valueAt(event.clientX));
        const stop = () => setDragging(false);
        window.addEventListener("pointermove", move);
        window.addEventListener("pointerup", stop);
        return () => {
            window.removeEventListener("pointermove", move);
            window.removeEventListener("pointerup", stop);
        };
    }, [dragging]);

    const onPointerDown = (event) => {
        if (event.button !== 0) return;
        setDragging(true);
        onChange?.(valueAt(event.clientX));
    };

    const onKeyDown = (event) => {
        const next = {
            ArrowLeft: current - step,
            ArrowDown: current - step,
            ArrowRight: current + step,
            ArrowUp: current + step,
            Home: min,
            End: max,
        }[event.key];
        if (next === undefined) return;
        event.preventDefault();
        onChange?.(clamp(Number(next.toFixed(decimalsOf(step))), min, max));
    };

    const glide = dragging ? "" : "transition-[left,width] duration-175 ease-slow";

    return (
        <div className={`flex w-[45%] min-w-24 flex-col gap-1.5 ${className}`}>
            <div className="flex items-baseline justify-between gap-2 text-xs">
                <span className="min-w-0 truncate text-text-white">{label}</span>
                <span className="flex shrink-0 items-baseline tabular-nums">
                    <input
                        value={text}
                        inputMode="decimal"
                        data-select-all
                        onClick={(event) => event.currentTarget.select()}
                        spellCheck={false}
                        autoComplete="off"
                        aria-label={typeof label === "string" ? `${label} value` : undefined}
                        onFocus={(event) => {
                            setDraft(String(shown));
                            event.currentTarget.select();
                        }}
                        onChange={(event) => {
                            if (/^-?\d*\.?\d*$/.test(event.target.value)) setDraft(event.target.value);
                        }}
                        onBlur={commit}
                        onKeyDown={onFieldKeyDown}
                        className={`bg-transparent p-0 text-right text-xs outline-none ${draft === null ? "text-text-white/60" : "text-text-white"}`}
                        style={{ width: `${Math.max(1, text.length)}ch` }}
                    />
                    <span className="text-text-white/60">{unit}</span>
                </span>
            </div>
            <div
                ref={trackRef}
                role="slider"
                tabIndex={0}
                aria-label={typeof label === "string" ? label : undefined}
                aria-valuemin={min}
                aria-valuemax={max}
                aria-valuenow={current}
                onPointerDown={onPointerDown}
                onKeyDown={onKeyDown}
                className={`relative w-full cursor-pointer touch-none outline-none ${s.box}`}
                style={{ "--p": progress, "--k": `${s.knob}px` }}
            >
                <div className={`absolute inset-x-0 top-1/2 -translate-y-1/2 overflow-hidden rounded-full border border-stroke bg-toolbar ${s.bar}`}>
                    <div
                        className={`h-full rounded-full bg-tb-button ${glide}`}
                        style={{ width: "calc(var(--p) * (100% - var(--k)) + var(--k) / 2)" }}
                    />
                </div>
                <div
                    className={`absolute top-1/2 -translate-y-1/2 rounded-full border-2 border-white/80 bg-white shadow-[0_1px_4px_rgba(0,0,0,0.5)] ${s.knobClass} ${glide}`}
                    style={{ left: "calc(var(--p) * (100% - var(--k)))" }}
                />
            </div>
        </div>
    );
}
