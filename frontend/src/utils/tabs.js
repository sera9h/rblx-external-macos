// @limnixz
import { IconUser, IconEye, IconCrosshair, IconSettings, IconWorldMap, IconInfoCircle, IconScanTraces } from "@tabler/icons-react";

const divider = true;

export const withoutDividers = (tabs) => tabs.filter((tab) => !tab.divider);

export const externalTabs = [
    { id: "nav-player", icon: IconUser, tooltip: "Player" },
    { id: "nav-visual", icon: IconEye, tooltip: "Visual" },
    { id: "nav-combat", icon: IconCrosshair, tooltip: "Combat" },
];

export const globalTabs = [
    { id: "nav-explorer", icon: IconWorldMap, tooltip: "Explorer", standalone: true },
    { id: "nav-remotespy",  icon: IconScanTraces, tooltip: "RemoteSpy", standalone: true },
    { divider },
    { id: "nav-settings", icon: IconSettings, tooltip: "Settings" },
    { id: "nav-info", icon: IconInfoCircle, tooltip: "Info" },
];
