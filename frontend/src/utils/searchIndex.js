// @limnixz
import { allTabs } from "./tabState";
import { features, formatFeatureText } from "./features";

const lower = (text) => String(text ?? "").toLowerCase();
const squash = (text) => lower(text).replace(/\s+/g, "");

function tidy(path, label) {
    const crumbs = path.filter((crumb, index) => index === 0 || lower(crumb) !== lower(path[index - 1]));
    while (crumbs.length > 1 && lower(crumbs[crumbs.length - 1]) === lower(label)) crumbs.pop();
    return crumbs;
}

function collect(sections, trail, tab, parent, entries) {
    for (const section of sections ?? []) {
        if (!section || section.kind === "hidden") continue;
        if (section.kind === "group") {
            collect(section.sections, [...trail, section.label], tab, parent, entries);
            continue;
        }
        entries.push({
            key: `${tab.id}:${parent?.id ?? "root"}:${section.id}`,
            tabId: tab.id,
            category: tab.category,
            icon: tab.icon,
            label: formatFeatureText(section.label),
            aliases: [section.alt?.label].map(formatFeatureText).filter(Boolean),
            path: tidy([tab.tooltip, ...trail], section.label),
            featureId: section.id,
            parentId: parent?.id ?? null,
        });
        if (section.children) collect(section.children, [...trail, section.label], tab, section, entries);
    }
}

function build() {
    const entries = [];
    for (const tab of allTabs) {
        entries.push({
            key: tab.id,
            tabId: tab.id,
            category: tab.category,
            icon: tab.icon,
            label: tab.tooltip,
            aliases: [],
            path: [],
            featureId: null,
            parentId: null,
        });
        collect(features[tab.id]?.columns.flat(), [], tab, null, entries);
    }
    return entries;
}

export const searchIndex = build();

function scoreOf(entry, text) {
    const label = lower(entry.label);
    if (label === text) return 0;
    if (label.startsWith(text)) return 1;
    if (label.split(/\s+/).some((word) => word.startsWith(text))) return 2;
    if (label.includes(text) || squash(label).includes(squash(text))) return 3;
    if (entry.aliases.some((alias) => lower(alias).includes(text))) return 4;
    return 5;
}

export function searchEntries(entries, query, limit = Infinity) {
    const text = lower(query).trim().replace(/\s+/g, " ");
    if (!text) return [];
    const words = text.split(" ");
    const ranked = [];
    entries.forEach((entry, order) => {
        const haystack = [entry.label, ...entry.aliases, ...entry.path].map(lower).join(" ");
        if (!words.every((word) => haystack.includes(word)) && !squash(haystack).includes(squash(text))) return;
        ranked.push({ entry, order, score: scoreOf(entry, text) });
    });
    ranked.sort((a, b) => a.score - b.score || a.order - b.order);
    return ranked.slice(0, limit).map(({ entry }) => entry);
}
