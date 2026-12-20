// @limnixz
export function Switch({ checked = false, onChange, size = "md", label, className = "" }) {
    const sm = size === "sm";

    return (
        <button
            type="button"
            role="switch"
            aria-checked={checked}
            aria-label={typeof label === "string" ? label : undefined}
            onClick={() => onChange?.(!checked)}
            className={`flex w-full min-w-0 cursor-pointer items-center justify-between gap-3 text-xs ${sm ? "text-text-white/70" : "text-text-white"} ${className}`}
        >
            {label !== undefined && <span className="min-w-0 truncate text-left">{label}</span>}
            <span
                aria-hidden="true"
                className={`relative flex shrink-0 items-center rounded-full p-[2px] ${sm ? "h-4 w-7" : "h-[18px] w-8"} ${
                    checked ? "bg-accent" : "bg-black/[0.13]"
                }`}
            >
                <span
                    className={`rounded-full bg-white shadow-[0_1px_2px_rgba(0,0,0,0.3)] ${sm ? "size-3" : "size-3.5"} ${
                        checked ? (sm ? "translate-x-3" : "translate-x-3.5") : ""
                    }`}
                />
            </span>
        </button>
    );
}
