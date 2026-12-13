// @limnixz
import { useEffect, useState } from "react";
import { listPlayers } from "./backend";

const refresh = 5000;

export function usePlayers(active) {
    const [players, setPlayers] = useState([]);

    useEffect(() => {
        if (!active) return;
        let stopped = false;
        const load = () =>
            listPlayers()
                .then(
                    (list) =>
                        !stopped &&
                        Array.isArray(list) &&
                        setPlayers(list.map((player) => ({ username: player.username, headshot: player.headshot || "" }))),
                )
                .catch(() => {});
        load();
        const timer = setInterval(load, refresh);
        return () => {
            stopped = true;
            clearInterval(timer);
        };
    }, [active]);

    return players;
}
