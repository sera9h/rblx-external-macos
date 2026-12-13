// @limnixz
import { useLayoutEffect, useRef, useState } from "react";

const sizes = {
    md: "h-7 px-2.5",
    sm: "h-6 px-2",
};

const minWidth = 40;
const caretRoom = 2;

export function TextField({ value = "", onChange, label, placeholder = "", size = "md", visible = true, delay = 0, className = "" }) {
    const [draft, setDraft] = useState(null);
    const cancelled = useRef(false);
    const text = draft ?? value;

    const pop = `origin-center transition-[opacity,scale,filter] duration-250 ease-slow ${
        visible ? "scale-100 opacity-100 blur-none" : "scale-105 opacity-0 blur-[4px]"
    }`;
    const popStyle = { transitionDelay: `${delay}ms` };

    const measureRef = useRef(null);
    const [width, setWidth] = useState(null);
    useLayoutEffect(() => {
        if (measureRef.current) setWidth(Math.max(minWidth, measureRef.current.offsetWidth + caretRoom));
    }, [text, placeholder, size]);
    const inputPop = `origin-center transition-[opacity,scale,filter,width] duration-250 ease-slow ${
        visible ? "scale-100 opacity-100 blur-none" : "scale-105 opacity-0 blur-[4px]"
    }`;

    const commit = () => {
        const typed = draft?.trim();
        const skip = cancelled.current;
        cancelled.current = false;
        setDraft(null);
        if (skip || typed === undefined || typed === value) return;
        onChange?.(typed);
    };

    const onKeyDown = (event) => {
        event.stopPropagation();
        if (event.key === "Enter") event.currentTarget.blur();
        else if (event.key === "Escape") cancelled.current = true;
    };

    return (
        <div className={`relative flex w-full min-w-0 items-center gap-2 ${className}`}>
            {label !== undefined && (
                <span className={`min-w-0 truncate text-xs text-text-white ${pop}`} style={popStyle}>
                    {label}
                </span>
            )}
            <span aria-hidden="true" className="min-w-2 flex-1" />
            <input
                value={text}
                placeholder={placeholder}
                spellCheck={false}
                autoComplete="off"
                aria-label={typeof label === "string" ? label : undefined}
                onChange={(event) => setDraft(event.target.value)}
                onFocus={() => setDraft(value)}
                onBlur={commit}
                onKeyDown={onKeyDown}
                style={{
                    transitionDelay: `${delay}ms, ${delay}ms, ${delay}ms, 0ms`,
                    transitionDuration: "250ms, 250ms, 250ms, 150ms",
                    width: width ?? undefined,
                }}
                className={`max-w-full min-w-0 shrink rounded-md border-2 border-stroke bg-toolbar text-xs text-text-white caret-text-white outline-none placeholder:text-text-white/40 ${sizes[size] ?? sizes.md} ${inputPop}`}
            />
            <span
                ref={measureRef}
                aria-hidden="true"
                className={`pointer-events-none invisible absolute left-0 top-0 whitespace-pre rounded-md border-2 text-xs ${sizes[size] ?? sizes.md}`}
            >
                {text || placeholder || " "}
            </span>
        </div>
    );
}
