// @limnixz
const group = (id, label, sections) => ({ kind: "group", id, label, sections });

const aimParts = [
    { value: "Head", label: "head" },
    { value: "Torso", label: "torso" },
    { value: "ArmL", label: "left arm" },
    { value: "ArmR", label: "right arm" },
    { value: "LegL", label: "left leg" },
    { value: "LegR", label: "right leg" },
    { value: "Random", label: "random" },
];

const aimModes = [
    { value: "Camera", label: "camera" },
    { value: "Mouse", label: "mouse" },
    { value: "Relative", label: "locked mouse" },
    { value: "Silent", label: "silent" },
    { value: "SilentGrab", label: "silent grab" },
];

const aimTargets = [
    { value: "Mouse", label: "mouse" },
    { value: "Player", label: "player" },
    { value: "Hybrid", label: "hybrid" },
];

const validRange = (text) => {
    const match = /^(\d+)-(\d+)$/.exec(text);
    return Boolean(match) && Number(match[1]) <= Number(match[2]);
};

export const formatFeatureText = (text) => String(text ?? "")
    .replace(/\\n/g, "\n")
    .replace(/\\i/g, "    ");

export const features = {
    "nav-player": {
        columns: [
            [
                group("speedGroup", "speed", [
                    {
                        id: "walkSpeed",
                        label: "Walkspeed",
                        api: "walkspeed",
                        conflicts: ["velocitySpeed"],
                        children: [
                            { kind: "slider", id: "walkspeedValue", label: "speed", min: 0, max: 100, step: 1, value: 17.6, api: ["walkspeed", "speed"] },
                        ],
                    },
                    {
                        id: "velocitySpeed",
                        label: "Velocity Speed",
                        api: "velocityspeed",
                        children: [
                            { kind: "slider", id: "vspeedValue", label: "speed", min: 0, max: 200, step: 1, value: 80, api: ["velocityspeed", "speed"] },
                        ],
                    },
                ]),
                group("jumpGroup", "jump", [
                    {
                        id: "jumpHeight",
                        label: "JumpHeight",
                        api: "jumpheight",
                        alt: { id: "jumpPower", label: "JumpPower", api: "jumppower" },
                        altWhen: "useJumpPower",
                        sync: (next) => [["jumpOverride", next]],
                        children: [
                            {
                                kind: "slider",
                                id: "jumpHeightValue",
                                label: "Height",
                                min: 0,
                                max: 100,
                                step: 1,
                                value: 7,
                                api: ["jumpheight", "value"],
                                alt: { id: "jumpPowerValue", label: "Power", value: 100, api: ["jumppower", "value"] },
                            },
                            {
                                id: "useJumpPower",
                                label: "Use JumpPower",
                                api: ["usejumppower", "value"],
                                sync: (next, flag) => {
                                    const on = next ? flag("jumpHeight") : flag("jumpPower");
                                    return next ? [["jumpPower", on], ["jumpHeight", false]] : [["jumpHeight", on], ["jumpPower", false]];
                                },
                            },
                        ],
                    },
                    { kind: "hidden", id: "jumpOverride", api: "usejumppower" },
                    { id: "infiniteJump", label: "Infinite Jump", api: "infjump" },
                ]),
            ],
            [
                group("movementGroup", "movement", [
                    {
                        id: "fly",
                        label: "Fly",
                        api: "fly",
                        conflicts: ["velocitySpeed"],
                        children: [
                            { kind: "slider", id: "flySpeed", label: "Speed", min: 0, max: 500, step: 5, value: 140, api: ["fly", "speed"] },
                            { kind: "slider", id: "flyHover", label: "Hover", min: 0, max: 10, step: 0.1, value: 3.3, api: ["fly", "hover"] },
                        ],
                    },
                    { id: "clickTp", label: "Click TP", api: "clicktp" },
                    { id: "noclip", label: "Noclip", api: "noclip" },
                ]),
                group("miscGroup", "misc", [
                    {
                        id: "gravity",
                        label: "Gravity",
                        api: "gravity",
                        children: [
                            { kind: "slider", id: "gravityValue", label: "gravity", min: 0, max: 500, step: 1, value: 196, api: ["gravity", "value"] },
                        ],
                    },
                ]),
            ],
        ],
    },

    "nav-visual": {
        columns: [
            [
                group("espGroup", "esp", [
                    {
                        id: "esp",
                        label: "ESP",
                        api: "esp",
                        children: [
                            { id: "espBox", label: "box", on: true, api: ["esp", "box"] },
                            { id: "espSkeleton", label: "skeleton", api: ["esp", "skeleton"] },
                            { id: "espHeadDot", label: "head dot", api: ["esp", "head_dot"] },
                            { id: "espVisibleCheck", label: "visible check", api: ["esp", "visible_check"] },
                            { id: "espStabilizer", label: "stabilizer", api: ["esp", "stabilizer"] },
                            { id: "espSmoothing", label: "smoothing", api: ["esp", "smoothing"] },
                            { id: "espHealthBars", label: "health bars", api: ["esp", "health_bar"] },
                            { id: "espHealthLabel", label: "health label", api: ["esp", "health_label"] },
                            { id: "espNameTags", label: "name tags", api: ["esp", "player_name"] },
                            { kind: "slider", id: "espDistanceLimit", label: "distance limit", min: 0, max: 10000, step: 50, value: 0, unit: "studs", api: ["esp", "distance_limit_max"] },
                            { id: "espFriendcheck", label: "friend check", api: ["esp", "friendcheck"] },
                            { id: "espLocalPlayer", label: "local player", api: ["esp", "allow_localplayer"] },
                            { id: "espLocalTeam", label: "local team", api: ["esp", "allow_localplayer_team"] },
                            { id: "espHumanoids", label: "humanoids", api: ["esp", "humanoids"] },
                            { id: "espBots", label: "bots (no humanoid)", api: ["esp", "bots"] },
                            { kind: "list", id: "espWhitelist", label: "whitelist", placeholder: "add name...", api: ["whitelist", "esp"] },
                        ],
                    },
                ]),
                group("fovGroup", "fov circle", [
                    {
                        id: "fovCircle",
                        label: "FOV Circle",
                        api: "fovcircle",
                        children: [
                            { id: "fovCircleFill", label: "fill", on: true, api: ["fovcircle", "fill"] },
                            { kind: "slider", id: "fovCircleFillTransparency", label: "fill transparency", min: 0, max: 100, step: 1, value: 85, unit: "%", api: ["fovcircle", "fill_transparency"] },
                            { kind: "slider", id: "fovCircleRadius", label: "radius", min: 10, max: 400, step: 10, value: 220, unit: "px", api: ["fovcircle", "radius"] },
                            { kind: "slider", id: "fovCircleThickness", label: "thickness", min: 1, max: 10, step: 1, value: 2, unit: "px", api: ["fovcircle", "thickness"] },
                            { kind: "color", id: "fovCircleColor", label: "color", value: "#ffffff", api: ["fovcircle", "color"] },
                        ],
                    },
                ]),
            ],
            [
                group("cameraGroup", "camera", [
                    {
                        id: "fov",
                        label: "Field of View",
                        api: "fov",
                        children: [
                            { kind: "slider", id: "fovValue", label: "FOV", min: 1, max: 120, step: 1, value: 70, api: ["fov", "value"] },
                        ],
                    },
                    {
                        id: "freecam",
                        label: "Freecam",
                        api: "freecam",
                        children: [
                            { kind: "slider", id: "freecamSpeed", label: "speed", min: 0, max: 500, step: 5, value: 100, api: ["freecam", "speed"] },
                        ],
                    },
                    {
                        id: "spectate",
                        label: "Spectate",
                        api: "spectate",
                        children: [
                            { kind: "dropdown", id: "spectatePlayer", label: "player", options: "players", value: "", api: ["spectate", "username"] },
                        ],
                    },
                    { id: "unlockedZoom", label: "Unlocked Zoom", api: "unlockedcamerazoom" },
                ]),
                group("worldGroup", "world", [
                    { id: "fullbright", label: "Fullbright", api: "fullbright" },
                    { id: "noFog", label: "No Fog", api: "nofog" },
                ]),
            ],
        ],
    },

    "nav-combat": {
        columns: [
            [
                group("aimbotGroup", "aimbot", [
                    {
                        id: "aimbot",
                        label: "Aimbot",
                        api: "aimbot",
                        children: [
                            { kind: "keybind", id: "aimbotTrigger", label: "trigger key", value: "Right Mouse", api: ["aimbot", "trigger"] },
                            { kind: "dropdown", id: "aimbotPart", label: "part", options: aimParts, value: "Head", api: ["aimbot", "part"] },
                            { kind: "dropdown", id: "aimbotMode", label: "mode", options: aimModes, value: "Camera", api: ["aimbot", "mode"] },
                            { kind: "slider", id: "aimbotMouseSpeed", label: "locked mouse speed", min: 1, max: 200, step: 1, value: 50, unit: "%", api: ["aimbot", "mouse_speed"] },
                            { kind: "dropdown", id: "aimbotClosestTo", label: "closest to", options: aimTargets, value: "Mouse", api: ["aimbot", "closest_to"] },
                            { id: "aimbotAlwaysOn", label: "always on", api: ["aimbot", "always_on"] },
                            { id: "aimbotLockOn", label: "lock on", on: true, api: ["aimbot", "lock_on"] },
                            { kind: "slider", id: "aimbotSmoothness", label: "smoothness", min: 0, max: 100, step: 1, value: 0, unit: "%", api: ["aimbot", "smoothness"] },
                            { kind: "slider", id: "aimbotReaction", label: "reaction delay", min: 0, max: 500, step: 10, value: 0, unit: "ms", api: ["aimbot", "reaction_delay"] },
                            { kind: "slider", id: "aimbotSpread", label: "aim spread", min: 0, max: 100, step: 5, value: 0, unit: "%", api: ["aimbot", "aim_spread"] },
                            { id: "aimbotPrediction", label: "prediction", api: ["aimbot", "prediction"] },
                            { kind: "slider", id: "aimbotBulletSpeed", label: "bullet speed", min: 0, max: 5000, step: 50, value: 1000, unit: "studs/s", api: ["aimbot", "bullet_speed"] },
                            { kind: "slider", id: "aimbotPredictionPing", label: "ping", min: 0, max: 300, step: 5, value: 0, unit: "ms", api: ["aimbot", "prediction_ping"] },
                            { id: "aimbotTeamcheck", label: "team check", api: ["aimbot", "teamcheck"] },
                            { id: "aimbotFriendcheck", label: "friend check", api: ["aimbot", "friendcheck"] },
                            { id: "aimbotAlivecheck", label: "alive check", api: ["aimbot", "alivecheck"] },
                            { id: "aimbotWallcheck", label: "wall check", api: ["aimbot", "wallcheck"] },
                            { id: "aimbotHumanoids", label: "humanoids", api: ["aimbot", "humanoids"] },
                            { kind: "list", id: "aimbotWhitelist", label: "whitelist", placeholder: "add name...", api: ["whitelist", "aimbot"] },
                        ],
                    },
                ]),
                group("whitelistGroup", "whitelist", [
                    {
                        id: "whitelistUniversal",
                        label: "Universal Whitelist",
                        api: ["whitelist", "universal"],
                        children: [
                            { kind: "list", id: "whitelistPlayers", label: "players", placeholder: "add name...", api: ["whitelist", "players"] },
                        ],
                    },
                ]),
            ],
            [
                group("triggerbotGroup", "triggerbot", [
                    {
                        id: "triggerbot",
                        label: "Triggerbot",
                        api: "triggerbot",
                        children: [
                            { kind: "slider", id: "triggerbotDelay", label: "delay", min: 0, max: 500, step: 1, value: 1, unit: "ms", api: ["triggerbot", "delay"] },
                            { id: "triggerbotRandomDelay", label: "random delay", api: ["triggerbot", "randomized_delay"] },
                            { kind: "text", id: "triggerbotDelayRange", label: "delay range", placeholder: "1-28", validate: validRange, api: ["triggerbot", "randomized_delay_range"] },
                            { id: "triggerbotRandomReaction", label: "random reaction", api: ["triggerbot", "randomized_reaction_time"] },
                            { kind: "text", id: "triggerbotReactionRange", label: "reaction range", placeholder: "128-210", validate: validRange, api: ["triggerbot", "randomized_reaction_time_range"] },
                            { id: "triggerbotTeamcheck", label: "team check", api: ["triggerbot", "teamcheck"] },
                            { id: "triggerbotFriendcheck", label: "friend check", api: ["triggerbot", "friendcheck"] },
                            { id: "triggerbotAlivecheck", label: "alive check", api: ["triggerbot", "alivecheck"] },
                            { id: "triggerbotWallcheck", label: "wall check", api: ["triggerbot", "wallcheck"] },
                            { id: "triggerbotHumanoids", label: "humanoids", api: ["triggerbot", "humanoids"] },
                        ],
                    },
                ]),
                group("hitboxGroup", "hitbox expander", [
                    {
                        id: "hitboxExpander",
                        label: "Hitbox Expander",
                        api: "hitboxexpander",
                        children: [
                            { kind: "slider", id: "hitboxSize", label: "size", min: 1, max: 20, step: 0.5, value: 4, unit: "x", api: ["hitboxexpander", "size"] },
                            { id: "hitboxFriendcheck", label: "friend check", api: ["hitboxexpander", "friendcheck"] },
                            { id: "hitboxLocalPlayer", label: "local player", api: ["hitboxexpander", "allow_localplayer"] },
                            { id: "hitboxLocalTeam", label: "local team", api: ["hitboxexpander", "allow_localplayer_team"] },
                            { id: "hitboxHumanoids", label: "humanoids", api: ["hitboxexpander", "humanoids"] },
                            { kind: "list", id: "hitboxWhitelist", label: "whitelist", placeholder: "add name...", api: ["whitelist", "hitboxexpander"] },
                        ],
                    },
                ]),
            ],
        ],
    },

    "nav-info": {
        columns: [
            [
                group("creditsGroup", "credits", [
                    { kind: "info", id: "seraph", label: "@seraph\\n\\igithub.com/sera9h" },
                ]),

                group("testGroup", "tests", [
                    { kind: "action", id: "testNotification", label: "test notification" },
                    {
                        kind: "toggle",
                        id: "testToggle",
                        label: "toggle",
                        "children": [
                            { kind: "slider", id: "testSlider", label: "child element/slider", min: 1, max: 20, step: 0.5, value: 4, unit: "px"},
                            { kind: "text", id: "testText", label: "child element/text", placeholder: "add text..." },
                            { kind: "list", id: "testList", label: "child element/list/dropdown", placeholder: "add player" },
                        ]
                    },
                ]),
            ],
        ],
    },

    "nav-settings": {
        columns: [
            [
                group("settingsGroup", "config", [
                    { kind: "action", id: "showConfig", label: "show config" },
                    { kind: "action", id: "importConfig", label: "import config" },
                    { kind: "action", id: "resetSettings", label: "restore defaults" },
                    { kind: "action", id: "checkUpdate", label: "check for updates" },
                    { kind: "action", id: "openGithub", label: "open github" },
                ]),
                group("privacyGroup", "privacy", [
                    { id: "streamerMode", label: "Streamer Mode", api: "streamer" },
                ]),
                group("changelogGroup", "recent changes", [
                    { kind: "changelog", id: "changelog", label: "latest from GitHub", count: 6 },
                ]),
                group("sInfoGroup", "info", [
                    { kind: "info", id: "sInfo", label: "more settings will be added later, themes, etc." },
                ])
            ]
        ],
    },
};

// optional toggle key on each feature switch: pressing it in game turns the feature on or off.
// the backend already reads the "toggle" field of these groups; an empty key means none.
const toggleable = new Set([
    "esp", "aimbot", "fovcircle", "triggerbot", "fly", "walkspeed", "jumppower", "jumpheight", "velocityspeed",
    "freecam", "infjump", "gravity", "fullbright", "fov", "nofog", "unlockedcamerazoom", "spectate", "clicktp",
    "hitboxexpander", "noclip",
]);

const addHotkey = (item) => {
    if (!item || item.kind || typeof item.api !== "string" || !toggleable.has(item.api)) return;
    item.hotkey = { kind: "keybind", id: `${item.id}Hotkey`, label: "toggle key", value: "", api: [item.api, "toggle"] };
};

const walk = (sections) => {
    for (const section of sections ?? []) {
        if (!section) continue;
        if (section.kind === "group") {
            walk(section.sections);
            continue;
        }
        addHotkey(section);
        // the alt version (e.g. JumpPower) gets its own key; it replaces the base one when swapped in
        if (section.alt && !section.kind) addHotkey(section.alt);
    }
};

for (const feature of Object.values(features)) walk(feature.columns.flat());
