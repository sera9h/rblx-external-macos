import { useEffect, useState } from "react";
import { games } from "../utils/games";
import { Button } from "./Button";
import { Dropdown } from "./Dropdown";

const options = games.map((game) => ({ value: game.id, label: game.name }));

// shown at every launch: pick the game in the list, then confirm
export function GamePicker({ open, current, onPick }) {
    const [choice, setChoice] = useState(current);

    useEffect(() => {
        if (open) setChoice(current);
    }, [open, current]);

    if (!open) return null;
    const picked = games.find((game) => game.id === choice);

    return (
        <div className="pointer-events-none fixed inset-0 z-50 grid place-items-center">
            <div
                data-solid
                className="modern glass panel-in pointer-events-auto flex w-[340px] flex-col gap-5 rounded-[14px] border border-stroke bg-toolbar p-6"
            >
                <div className="flex flex-col gap-1.5">
                    <span className="text-[22px] font-bold italic leading-none text-text-white" style={{ fontFamily: "Menlo, monospace" }}>
                        seraph
                    </span>
                    <span className="text-xs text-text-white/50">What are you playing?</span>
                </div>
                <div className="flex flex-col gap-1.5">
                    <Dropdown fullWidth options={options} value={choice} onChange={setChoice} />
                    <span className="min-h-4 text-xs text-text-white/40">{picked?.description}</span>
                </div>
                <Button className="w-full !bg-accent font-semibold !text-white hover:!bg-accent-stroke" onClick={() => onPick?.(choice)}>
                    Confirm
                </Button>
            </div>
        </div>
    );
}
