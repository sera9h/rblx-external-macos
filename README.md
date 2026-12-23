<div align="center">
  <img src=".github/logo.png" width="128" alt="Seraph logo" />
  <h1>Seraph</h1>
  <p>
    <strong>Roblox macOS External</strong><br>
    ARM64 & X86_64 - version-9dfb6a41b3924b16<br>
    by <a href="https://github.com/sera9h">@sera9h</a>
  </p>
</div>

> [!CAUTION]
> This project is intended strictly for educational and research purposes only.
> It is not designed, intended, or endorsed for use in any form of cheating, hacking, or violation of a game's Terms of Service.
>
> The author assumes no responsibility for how this code is used by others. Any misuse is solely the responsibility of the end user.
>
> By using or modifying this code, you agree that you understand and accept these terms.

> [!NOTE]
> This is a **work in progress**. Expect things to be unfinished or buggy. Contributions are welcome.

## Screenshots

<table>
  <tr>
    <td><img src=".github/screenshots/player.png" alt="Player tab" /></td>
    <td><img src=".github/screenshots/visual.png" alt="Visual tab" /></td>
  </tr>
  <tr>
    <td><img src=".github/screenshots/combat.png" alt="Combat tab" /></td>
    <td><img src=".github/screenshots/settings.png" alt="Settings tab" /></td>
  </tr>
</table>

## Features

### Combat
- **Aimbot**: camera, mouse, locked mouse or silent mode (plus silent grab in Fling Things and People)
  - locked mouse: sends real mouse movement, for games with their own camera and a locked cursor, with a speed setting to match your sensitivity
  - target part: head, torso, arms, legs or random
  - closest to the mouse, the player, or hybrid
  - smoothness slider, always on, lock on
  - prediction: leads moving targets using bullet speed and ping (camera and mouse modes)
  - reaction delay and aim spread: waits a moment before locking a new target and aims near the part instead of its exact center (camera and mouse modes)
  - custom trigger key: any keyboard key or mouse button, thumb buttons (Mouse 4 / Mouse 5) included
  - team, friend, alive and wall checks, NPC (humanoid) targets, whitelist
- **Triggerbot**: delay, random delay and random reaction ranges, team / friend / alive / wall checks, NPC targets
- **Hitbox expander**: adjustable size, friend / local player / team filters, NPC targets, whitelist
- **Universal whitelist**: players ignored by every feature

### Visual
- **ESP**: toggle box, skeleton and head dot separately, or all together
  - box style in the config file: 2D, 3D or corners
  - visible check: green when visible, red behind walls
  - health bars, health label, name tags
  - stabilizer and smoothing so boxes stay on the player
  - distance limit, friend check, local player / team, NPCs, whitelist
  - bots: also shows NPCs without a humanoid (found by their head, root part and torso)
- **FOV circle**: radius, thickness, color, fill and fill transparency
- **Camera**: field of view, freecam (with speed), spectate a player, unlocked zoom
- **World**: fullbright, no fog

### Player
- **Speed**: walkspeed or velocity speed
- **Jump**: jump height or jump power, infinite jump
- **Movement**: fly (speed and hover), click TP, noclip
- **Gravity**: custom gravity

### Tools
- **Player list** and **game explorer** (browse the game's instances)
- **Config**: saved automatically, show, import or restore defaults
- **Version check**: warns when Roblox updates and the offsets need a new dump
- **Update check**: tells you when a newer build is on GitHub, with an in-app list of recent changes

### Interface
- macOS-style frosted grey UI, opened and closed with **Right Shift**
- Search across every feature
- **Toggle keys**: give any feature an optional key (keyboard or mouse button) to turn it on or off in game, or clear it
- **Streamer mode**: hides the menu and the overlay from screen recordings and screen sharing

## Building

Requirements: macOS, Xcode command line tools, CMake, Node.js and Rust.

Clone with git (a ZIP download won't build: the dependencies are git submodules):

```bash
git clone https://github.com/sera9h/rblx-external-macos.git
cd rblx-external-macos/frontend
npm install
npx tauri build --bundles app
```

The app is written to `frontend/src-tauri/target/release/bundle/macos/Seraph.app` (the backend is built along with it).

Then, from the repo root, run `./codesign.sh` once so Seraph can read Roblox (Roblox must be closed; it is re-signed).

On first launch, allow Seraph in **System Settings → Privacy & Security** (Accessibility and Input Monitoring).

> [!IMPORTANT]
> The offsets in `backend/src/update` match Roblox **version-9dfb6a41b3924b16**. After a Roblox update, dump new offsets (see below) and rebuild, or the ESP and aimbot won't work.

## Dumping offsets

1. Download the 2.2.4 place file from [Theo's Rbx Dumper V2](https://git.imtheo.lol/theo/RbxDumperV2/releases/download/2.2.4/release.zip).
2. Extract the zip and open `place.rbxl` in [Roblox Studio](https://create.roblox.com/docs/studio/setup).
3. Publish the place to Roblox.
4. Open Terminal in this repo's root folder and run `./codesign.sh`.
5. Join the published dumper game in Roblox.
6. Run `./dumper/build.sh`.
7. Run `./dumper/build/dumper` to dump offsets for the running client.

Offsets go to `backend/src/update`. If that folder isn't there, they go to `dumper/build`.

## Credits

- **Seraph** by [@sera9h](https://github.com/sera9h)
- Based on [Noxium Revival](https://github.com/yeenrux/Noxium-Revival)
- The dumper is inspired by [Theo's Rbx Dumper V2](https://git.imtheo.lol/theo/RbxDumperV2/releases/tag/2.2.4).

### Reusing or forking

You're free to fork Seraph or reuse parts of it. If you do, credit me: tag [@sera9h](https://github.com/sera9h) and link back to this repo in your README or release post.

<div align="center">
  <br>
  <strong>Found a bug or a crash? <a href="https://github.com/sera9h/rblx-external-macos/issues">Open an issue on GitHub</a>.</strong>
</div>
