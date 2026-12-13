// @limnixz
import { createPortal } from "react-dom";

export function Tooltip({ text, top, left, leaving = false }) {
    return createPortal(
        <div
            className={`fixed z-50 -translate-y-1/2 whitespace-nowrap pointer-events-none text-text-white glass bg-toolbar border border-stroke px-2.5 py-1 rounded-xl text-xs ${
                leaving ? "tooltip-out" : "tooltip-in"
            }`}
            style={{ top, left }}
        >
            {text}
        </div>,
        document.body,
    );
}
