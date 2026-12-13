// @limnixz
import { IconX } from "@tabler/icons-react";
import { usePlayers } from "../utils/usePlayers";
import { Dropdown } from "./Dropdown";

const triggerWidth = 112;

export function PlayerList({ value = [], onChange, label, visible = true, delay = 0, className = "" }) {
    const players = usePlayers(visible);
    const listed = new Set(value.map((name) => name.toLowerCase()));
    const options = players
        .filter((player) => !listed.has(player.username.toLowerCase()))
        .map((player) => ({ value: player.username, label: player.username, image: player.headshot }));
    const headshotOf = (name) => players.find((player) => player.username.toLowerCase() === name.toLowerCase())?.headshot;

    const add = (name) => onChange?.([...value, name]);
    const remove = (name) => onChange?.(value.filter((existing) => existing !== name));

    return (
        <div className={`flex w-full min-w-0 flex-col gap-1.5 ${className}`}>
            <Dropdown
                size="sm"
                fixedWidth={triggerWidth}
                label={label}
                options={options}
                value={null}
                placeholder={options.length ? "add player" : "no players"}
                disabled={!options.length}
                onChange={add}
                visible={visible}
                delay={delay}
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
                            {headshotOf(name) && <img src={headshotOf(name)} alt="" draggable={false} className="size-3.5 shrink-0 rounded-full bg-hover object-cover" />}
                            <span className="min-w-0 truncate">{name}</span>
                            <IconX strokeWidth={2} className="size-3 shrink-0" />
                        </button>
                    ))}
                </div>
            )}
        </div>
    );
}
