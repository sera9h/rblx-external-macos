// @limnixz
import { useEffect, useState } from "react";

export function SwapIcon({ icon, replayKey, delay = 25, animateIn = false, isActive = false }) {
    const [state, setState] = useState({ current: icon, key: replayKey, previous: null, swaps: 0, showBg: !isActive });

    if (state.current !== icon || state.key !== replayKey) {
        setState({ current: icon, key: replayKey, previous: state.current, swaps: state.swaps + 1, showBg: !isActive });
    }

    useEffect(() => {
        if (!state.previous) return;
        const timeoutId = setTimeout(
            () => setState((s) => ({ ...s, previous: null })),
            250 + delay
        );
        return () => clearTimeout(timeoutId);
    }, [state.swaps, state.previous, delay]);

    const Current = state.current;
    const Previous = state.previous;
    const style = { animationDelay: `${delay}ms` };
    const animated = state.swaps > 0 || animateIn;

    return (
        <span className="relative block size-5.5">
            {animated && state.showBg && (
                <span
                    key={`bg-${state.swaps}`}
                    className="icon-hover-fade absolute -inset-1 rounded-full bg-hover pointer-events-none"
                    style={{ animationDelay: `${delay}ms, ${delay + 250}ms` }}
                />
            )}
            {Previous && (
                <Previous key={`out-${state.swaps}`} className="icon-out absolute inset-0 size-5.5" strokeWidth={2} style={style} />
            )}
            <Current
                key={`in-${state.swaps}`}
                className={`absolute inset-0 size-5.5 ${animated ? "icon-in" : ""}`}
                strokeWidth={2}
                style={style}
            />
        </span>
    );
}
