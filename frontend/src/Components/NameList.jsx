// @limnixz
import { useState } from "react";
import { IconX } from "@tabler/icons-react";

export function NameList({ value = [], onChange, label, placeholder = "add name...", className = "" }) {
    const [draft, setDraft] = useState("");

    const add = () => {
        const name = draft.trim();
        setDraft("");
        if (!name || value.some((existing) => existing.toLowerCase() === name.toLowerCase())) return;
        onChange?.([...value, name]);
    };

    const remove = (name) => onChange?.(value.filter((existing) => existing !== name));

    return (
        <div className={`flex w-full min-w-0 flex-col gap-1.5 ${className}`}>
            <span className="min-w-0 truncate text-xs text-text-white">{label}</span>
            <input
                value={draft}
                placeholder={placeholder}
                spellCheck={false}
                autoComplete="off"
                aria-label={typeof label === "string" ? `add to ${label}` : undefined}
                onChange={(event) => setDraft(event.target.value)}
                onKeyDown={(event) => {
                    event.stopPropagation();
                    if (event.key === "Enter") add();
                    else if (event.key === "Escape") setDraft("");
                }}
                className="h-6 w-full min-w-0 rounded-md border-2 border-stroke bg-toolbar px-2 text-xs text-text-white caret-text-white outline-none placeholder:text-text-white/40"
            />
            {value.length > 0 && (
                <div className="flex flex-wrap gap-1">
                    {value.map((name) => (
                        <button
                            key={name}
                            type="button"
                            aria-label={`remove ${name}`}
                            onClick={() => remove(name)}
                            className="flex h-5 max-w-full cursor-pointer items-center gap-1 rounded-md border-2 border-stroke bg-toolbar pl-1.5 pr-1 text-xs text-text-white/70 transition-colors duration-175 ease-slow hover:bg-hover hover:text-text-white"
                        >
                            <span className="min-w-0 truncate">{name}</span>
                            <IconX strokeWidth={2} className="size-3 shrink-0" />
                        </button>
                    ))}
                </div>
            )}
        </div>
    );
}
