import { useEffect, useRef, useState } from "react";
import { captureBinding } from "../utils/backend";

// mac key codes -> the names the backend config understands
const names = {
    0: "A", 11: "B", 8: "C", 2: "D", 14: "E", 3: "F", 5: "G", 4: "H", 34: "I", 38: "J", 40: "K", 37: "L", 46: "M",
    45: "N", 31: "O", 35: "P", 12: "Q", 15: "R", 1: "S", 17: "T", 32: "U", 9: "V", 13: "W", 7: "X", 16: "Y", 6: "Z",
    29: "0", 18: "1", 19: "2", 20: "3", 21: "4", 23: "5", 22: "6", 26: "7", 28: "8", 25: "9",
    122: "F1", 120: "F2", 99: "F3", 118: "F4", 96: "F5", 97: "F6", 98: "F7", 100: "F8", 101: "F9", 109: "F10",
    103: "F11", 111: "F12", 105: "F13", 107: "F14", 113: "F15", 106: "F16", 64: "F17", 79: "F18", 80: "F19", 90: "F20",
    56: "Shift", 59: "Control", 58: "Option", 55: "Command", 60: "Right Shift", 62: "Right Control", 61: "Right Option",
    54: "Right Command", 57: "Caps Lock", 63: "Fn", 49: "Space", 48: "Tab", 36: "Return", 51: "Delete",
    27: "-", 24: "=", 33: "[", 30: "]", 42: "\\", 41: ";", 39: "'", 43: ",", 47: ".", 44: "/", 50: "`",
    123: "Left", 124: "Right", 125: "Down", 126: "Up",
    128: "Left Mouse", 129: "Right Mouse", 130: "Middle Mouse", 131: "Mouse 4", 132: "Mouse 5",
};

const labels = { "Mouse 4": "Mouse 4 (thumb)", "Mouse 5": "Mouse 5 (thumb)" };

export function KeybindField({ label, value, onChange, compact = false }) {
    const [listening, setListening] = useState(false);
    const session = useRef(0);

    useEffect(() => () => {
        session.current += 1;
    }, []);

    const listen = async () => {
        if (listening) {
            session.current += 1;
            setListening(false);
            return;
        }
        const id = ++session.current;
        setListening(true);
        for (let attempt = 0; attempt < 4 && session.current === id; attempt++) {
            let code;
            try {
                code = (await captureBinding())?.code;
            } catch {
                break;
            }
            if (session.current !== id) return;
            if (code === -1) break; // escape
            if (code === -2 || names[code] === undefined) continue;
            onChange?.(names[code]);
            break;
        }
        if (session.current === id) setListening(false);
    };

    const shown = value ? labels[value] ?? value : "none";

    // compact: a small key chip beside a switch; empty shows a faint "+ key" so it stays optional
    if (compact) {
        return (
            <div className="flex shrink-0 items-center gap-0.5 text-[0.6875rem]">
                <button
                    type="button"
                    aria-label={label}
                    title={value ? `${label}: ${shown}` : `${label} (optional)`}
                    onClick={listen}
                    className={`cursor-pointer rounded-md border px-1.5 py-0.5 text-center transition-colors ${
                        listening
                            ? "border-stroke-light bg-accent/20 text-text-white"
                            : value
                              ? "border-stroke bg-white/[0.06] text-text-white hover:bg-hover"
                              : "border-transparent text-text-white/35 hover:bg-hover hover:text-text-white/70"
                    }`}
                >
                    {listening ? "press…" : value ? shown : "+ key"}
                </button>
                {value && !listening && (
                    <button
                        type="button"
                        aria-label={`Clear ${label}`}
                        onClick={() => onChange?.("")}
                        className="grid size-4 cursor-pointer place-items-center rounded text-text-white/40 hover:bg-hover hover:text-text-white"
                    >
                        ×
                    </button>
                )}
            </div>
        );
    }

    return (
        <div className="flex w-full min-w-0 items-center justify-between gap-2 text-xs text-text-white">
            <span className="truncate">{label}</span>
            <div className="flex shrink-0 items-center gap-1">
                <button
                    type="button"
                    onClick={listen}
                    className={`min-w-20 cursor-pointer rounded-md border px-2 py-1 text-center transition-colors ${
                        listening ? "border-stroke-light bg-accent/20 text-text-white" : "border-stroke bg-white/[0.06] hover:bg-hover"
                    }`}
                >
                    {listening ? "press a key…" : shown}
                </button>
                {value && !listening && (
                    <button
                        type="button"
                        aria-label="Clear key"
                        onClick={() => onChange?.("")}
                        className="grid size-5 cursor-pointer place-items-center rounded-md text-text-white/50 hover:bg-hover hover:text-text-white"
                    >
                        ×
                    </button>
                )}
            </div>
        </div>
    );
}
