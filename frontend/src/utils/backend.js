// @limnixz
import { invoke } from "@tauri-apps/api/core";
import { features } from "./features";

const basePort = 6760;
const portSpan = 16;

const flatten = (sections) =>
    sections.flatMap((section) => [section, ...(section.alt ? [section.alt] : []), ...(section.hotkey ? [section.hotkey] : []), ...(section.alt?.hotkey ? [section.alt.hotkey] : []), ...flatten(section.sections ?? section.children ?? [])]);

export const bindings = {};
for (const [featureId, feature] of Object.entries(features)) {
    for (const item of flatten(feature.columns.flat())) {
        if (!item.api) continue;
        const [group, field = "enabled"] = [].concat(item.api);
        bindings[`${featureId}.${item.id}`] = { feature: group, field, invert: Boolean(item.invert) };
    }
}

let port = null;
let onSnapshot = null;
let connecting = null;
let configReady = false;
let lastSavedConfig = "";
let fileWrites = Promise.resolve();

const raw = (candidate, method, path, body) =>
    invoke("api_request", { port: candidate, method, path, body: body === undefined ? null : JSON.stringify(body) });

const sortKeys = (value) => {
    if (Array.isArray(value)) return value.map(sortKeys);
    if (value && typeof value === "object") {
        return Object.fromEntries(Object.keys(value).sort().map((key) => [key, sortKeys(value[key])]));
    }
    return value;
};

function persistField(group, field, value) {
    fileWrites = fileWrites
        .then(() => invoke("update_external_config", { group, field, value }))
        .catch(() => console.error("config write failed"));
}

async function connectBackend() {
    for (let offset = 0; offset < portSpan; offset++) {
        const candidate = basePort + offset;
        try {
            const [status] = await raw(candidate, "GET", "noclip");
            if (status !== 200) continue;

            port = candidate;
            configReady = false;
            try {
                const saved = await invoke("read_external_config");
                const [importStatus, text] = await raw(candidate, "POST", "import", saved);
                if (importStatus >= 400) throw new Error(`POST /import failed (${importStatus})`);
                const current = JSON.parse(text);
                configReady = true;
                lastSavedConfig = JSON.stringify(sortKeys(current));
                onSnapshot?.(current, true);
            } catch (error) {
                console.error("config restore failed", error);
            }

            return true;
        } catch {
            continue;
        }
    }
    port = null;
    return false;
}

async function connect() {
    if (port !== null) return true;
    if (connecting) return connecting;
    connecting = connectBackend();
    try {
        return await connecting;
    } finally {
        connecting = null;
    }
}

async function request(method, path, body) {
    if (port === null && !(await connect())) throw new Error("backend not running");
    let result;
    try {
        result = await raw(port, method, path, body);
    } catch (error) {
        port = null;
        throw error;
    }
    const [status, text] = result;
    if (status >= 400) throw new Error(`${method} /${path} failed (${status})`);
    return text ? JSON.parse(text) : null;
}

export const readAll = () => request("GET", "export");

export const listPlayers = () => request("GET", "players");

export const captureBinding = () => request("GET", "bindcapture");

export const checkVersion = () => request("GET", "version");

export const getInstances = (path = "instances") => request("GET", path.replace(/^\/+/, ""));

export async function importConfig(contents) {
    await fileWrites;
    const current = await request("POST", "import", contents);
    await invoke("write_external_config", { contents });
    lastSavedConfig = JSON.stringify(sortKeys(current));
    configReady = true;
    onSnapshot?.(current, true);
}

async function persistCurrent(force = false) {
    if (port === null || (!configReady && !force)) return;
    await fileWrites;
    let result;
    try {
        result = await raw(port, "GET", "export");
    } catch (error) {
        port = null;
        configReady = false;
        throw error;
    }
    const [status, text] = result;
    if (status >= 400) {
        port = null;
        configReady = false;
        throw new Error(`GET /export failed (${status})`);
    }
    const current = JSON.parse(text);
    const normalized = JSON.stringify(sortKeys(current));
    if (normalized === lastSavedConfig) return;
    await invoke("write_external_config", { contents: JSON.stringify(current, null, 4) });
    lastSavedConfig = normalized;
    configReady = true;
}

export function subscribe(handler) {
    onSnapshot = handler;
    let stopped = false;
    let timer = 0;

    const restoreSavedConfig = async () => {
        try {
            const saved = JSON.parse(await invoke("read_external_config"));
            if (!stopped) handler(saved, true);
        } catch (error) {
            if (!stopped) console.error("config restore failed", error);
        }
    };

    const ensure = async () => {
        if (stopped || port !== null) return;
        if (!(await connect()) && !stopped && !timer) {
            timer = setTimeout(() => {
                timer = 0;
                ensure();
            }, 1000);
        }
    };

    restoreSavedConfig();
    ensure();
    const persistTimer = setInterval(() => {
        if (port === null) {
            if (!timer) ensure();
            return;
        }
        persistCurrent().catch(() => console.error("config save failed"));
    }, 1000);

    return () => {
        stopped = true;
        clearTimeout(timer);
        clearInterval(persistTimer);
        if (onSnapshot === handler) onSnapshot = null;
    };
}

async function resync() {
    try {
        onSnapshot?.(await readAll(), true);
    } catch {}
}

export async function resetAll() {
    for (const group of Object.keys(await readAll())) {
        const { defaults } = await request("GET", group);
        const resetValues = { ...defaults };
        for (const [field, value] of Object.entries(resetValues)) {
            const isBinding =
                field === "toggle" ||
                ((group === "aimbot" || group === "clicktp") && field === "trigger") ||
                (group === "fly" && ["forward", "back", "left", "right", "up", "down"].includes(field));
            if (isBinding && value === "") resetValues[field] = -1;
        }
        await request("PATCH", group, resetValues);
    }
    await persistCurrent(true);
}

const pending = new Map();
let flushing = false;

async function flush() {
    if (flushing) return;
    flushing = true;
    try {
        while (pending.size) {
            await fileWrites;
            const [group, fields] = pending.entries().next().value;
            pending.delete(group);
            try {
                await request("PATCH", group, fields);
                await persistCurrent(true);
            } catch {
                resync();
            }
        }
    } finally {
        flushing = false;
    }
}

export function send(group, field, value) {
    persistField(group, field, value);
    pending.set(group, { ...pending.get(group), [field]: value });
    flush();
}
