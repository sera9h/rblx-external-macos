// @limnixz
import { useEffect, useState } from "react";

const categoryLabels = { external: "seraph" };

export function SwapTitle({ category: rawCategory, title }) {
    const category = categoryLabels[rawCategory] ?? rawCategory;
    const current = { category, title };
    const [state, setState] = useState({ current, previous: null, swaps: 0 });

    if (state.current.category !== category || state.current.title !== title) {
        setState({ current, previous: state.current, swaps: state.swaps + 1 });
    }

    useEffect(() => {
        if (!state.previous) return;
        const timeoutId = setTimeout(() => setState((s) => ({ ...s, previous: null })), 450);
        return () => clearTimeout(timeoutId);
    }, [state.swaps, state.previous]);

    const textParts = (value, direction, animate) => {
        let wordIndex = 0;
        const renderWords = (text) => String(text ?? "").split(/(\s+)/).map((part, index) => {
            if (!part) return null;
            if (/^\s+$/.test(part)) return part;
            const delay = `${wordIndex++ * 40}ms`;
            return (
                <span
                    key={`${index}-${part}`}
                    className={`inline-block leading-none ${animate ? `tab-title-${direction}` : ""}`}
                    style={{ animationDelay: delay }}
                >
                    {part}
                </span>
            );
        });
        const dividerDelay = `${wordIndex * 40}ms`;
        wordIndex += 1;

        return (
            <>
                <span className="text-text-white/45">{renderWords(value.category)}</span>{" "}
            <span
                className={`inline-block leading-none text-text-white/25 ${animate ? `tab-divider-${direction}` : ""}`}
                    style={{ animationDelay: dividerDelay }}
                >
                    ›
                </span>
                {" "}{renderWords(value.title)}
            </>
        );
    };

    return (
        <span className="relative block min-w-0 whitespace-nowrap leading-none">
            {state.previous && (
                <span key={`out-${state.swaps}`} className="absolute inset-0 whitespace-nowrap leading-none">
                    {textParts(state.previous, "out", true)}
                </span>
            )}
            <span key={`in-${state.swaps}`} className="relative whitespace-nowrap leading-none">
                {textParts(state.current, "in", state.swaps > 0)}
            </span>
        </span>
    );
}
