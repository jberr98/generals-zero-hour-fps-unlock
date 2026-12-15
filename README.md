# FPS Unlock for C&C Generals: Zero Hour (ZH 60 FPS+)

**Languages:** **English** | [Español](README.es.md) | [Português (Brasil)](README.pt-BR.md)

> **Beta release (v0.1.6-beta).** This project was developed with AI assistance.
> It is provided "as is", without warranty of any kind, and you use it at your
> own risk. Back up your save files before testing. See [DISCLAIMER.md](DISCLAIMER.md).

Single-mod solution for **Command & Conquer: Generals – Zero Hour** (Steam
`Game.dat` / EA App `game.dat`, 2025-02-20 build) that raises the rendering
frame rate up to
**240 FPS** while keeping the simulation at vanilla speed (the original
**30 Hz** logic tick by default; the skirmish Game Speed slider still works).

**This is the FPS unlock for the original Zero Hour, with or without your
favourite mods, not a replacement game.** Unlike *Zero Hour Reforged*
(zerohour.gg), a separate 64-bit source fork with its own rules, modes and
server that does not support classic mods, this project keeps the real
`Game.dat`, its rules, maps and mods untouched.

## Features

- **Up to 240 FPS rendering** (configurable) without speeding up the
  simulation beyond the game's own speed setting.
- **Logic follows the game speed** (30 Hz by default: deterministic vanilla
  timing; the skirmish Game Speed slider and script FPS changes take effect
  and scale logic, animations and effects like vanilla, capped by `TargetFps`
  for "no limit").
- **Real-time W3D animation clock**: animations run at render rate instead of
  stepping at 30 Hz.
- **Smooth weapon recoil and turret rotation** (time-scaled recoil
  integration and turret angle interpolation between logic ticks).
- **Interpolation between logic ticks** for unit/structure transforms,
  particles (explosion dirt, fire, smoke), building construction height, and
  building build-clock overlays. Unit HUD icons (health bars, veterancy,
  captions, ammo/contained pips, construction percent) follow the smoothed
  unit position instead of stepping at 30 Hz on fast units.
- **Mouse-driven visuals** (camera scrolling, building placement ghost, drag
  rotation) update every rendered frame, with scroll speed compensated to
  vanilla.
- **Vanilla timing** for menus, in-game UI, keyboard auto-repeat, vehicle
  body physics, weapon recoil, camera shake, promotion/rank-up symbol rise,
  tree wind sway, tree toppling/sinking, blinking text caret and shore waves.
- **Loading screens and multiplayer** are left untouched (100% vanilla).
- **Mod compatibility goal**: aims for full compatibility with other mods
  (no game data modified, signature-based hooks, `.asi` loading preserved,
  connector options avoid DLL name conflicts), though full compatibility with
  every mod is not guaranteed.
- **Core + connectors layout**: one core DLL (`fps-unlock.dll`) and thin proxy
  connectors (`dinput8.dll`, `winmm.dll`) so you can pick a DLL name that does
  not conflict with other mods in your game folder.
- **Works alongside GenTool 8.9**: the core syncs GenTool's code-integrity
  snapshot so GenTool's periodic check, overlay/menu and FPS counter keep
  working with the FPS unlock enabled.

## GenTool compatibility

**GenTool 8.9 is supported** alongside this mod (its `d3d8.dll` proxy stays in
the game folder). GenTool periodically verifies the `Game.dat` code image
against an encoded snapshot and blacks out the game if it sees modified code;
`fps-unlock.dll` locates that check and keeps the snapshot in sync with its own
hook sites, so GenTool's checker, overlay/menu (`Insert`) and this mod coexist.
Verified in the vanilla shell map with `-win`: GenTool's menu opens and draws
correctly, the Steam FPS overlay shows 240 FPS in menus and ~125-170 FPS in the
4K shell map, logic stays at 30.0 ticks/s and the screen stays visible across
repeated GenTool check passes (no blackouts).

If the game seems stuck at ~30 FPS with GenTool, make sure the windowed game
is in the foreground (GenTool caps a background window to ~30 FPS) and/or
raise or disable GenTool's own FPS Limit in its `Insert` menu (it is a cap,
not a speed-up). Other GenTool versions are not tested; the integrity-snapshot
sync is located by scanning, and the log warns if it is not found.

## Mods (ShockWave and others)

- The mod was **tested with ShockWave** (skirmish/combat): the game ran
  fluently and playability was rated **9.5–9.8/10** in that test. The core
  aims to stay out of the game's data and logic so classic mods keep working.
- **Support for ShockWave or any other mod is NOT guaranteed.** Mods can
  introduce new variables, assets, scripts and engine assumptions, and some
  mod-specific visual quirks are out of scope. Development and testing focus
  on **vanilla Zero Hour**; mod-specific problems are not investigated in
  depth. Test with your own mod set.
- **ShockWave note:** some custom unit ground ring decals showed fast
  alternating/merging visuals in the ShockWave test. The engine's decal state
  and fade run once per logic tick (not per rendered frame), so this appears
  to be mod-specific behavior/assets and is not being chased for the beta.

## Installation

Download the release ZIP (it includes the core, both connectors, the example
INI, `INSTALL.txt` and the documentation):

1. Close the game and extract the ZIP anywhere.
2. Copy `fps-unlock.dll` (core, required) and **one** connector into the game
   folder next to `Game.dat` / `Generals.exe`:
   - `dinput8.dll` — default connector (forwards `DirectInput8Create`).
   - `winmm.dll` — alternative connector (forwards every named WinMM export).
     Use this if another mod already ships its own `dinput8.dll`.
3. Optional: copy `fps-unlock.ini.example` to `fps-unlock.ini` in the same
   folder and edit it.
4. Launch the game normally.

Quick instructions are also in [`INSTALL.txt`](INSTALL.txt) (English, Spanish
and Portuguese).

Only one connector is needed. They can coexist, but both simply load the same
core DLL. To uninstall, delete `fps-unlock.dll` and the connector DLL from the
game folder. Existing `.asi` plugins in the game folder are still loaded by
the core.

The log is written to `fps-unlock.log` next to the core DLL (or `%TEMP%` if the
game folder is read-only).

### Expected log (active mode)

```text
fps-unlock core loaded: exe=...\Game.dat pid=...
Game.dat build: Steam 2025-02-20 (supported)
hook GameEngine::update @ ...
...
hook: installed
init complete
active=1 (gameMode=..., loading=0 network=no)
gameSpeed: engineFps=30
loop: 240.0 updates/s, 30.0 logic ticks/s, 240.0 draws/s, active=1, animMs=..., paused=0, interp=..., parts=..., rate=240.0
```

Target is **240 FPS rendering**. At the default game speed (30) logic must
stay at **30.0 logic ticks/s**; when the skirmish Game Speed slider is set to
another value (15-60), logic ticks follow that rate (e.g. 59 ticks/s at 59)
and animations/effects scale with it like vanilla. In the shell map at 4K the
frame rate can dip somewhat depending on scene/particle load. If the log
prints `note: update rate ... is below TargetFps=240; another limiter is
active`, check for another FPS limiter (GenTool, vsync, driver cap).

## Configuration (`fps-unlock.ini`)

| Key | Default | Description |
| --- | --- | --- |
| `TargetFps` | `240` | Render cap (paced with QueryPerformanceCounter). |
| `LogicHz` | `30` | Fallback logic rate if the game does not report one; the skirmish Game Speed slider / scripts control it while active. |
| `DecoupleLogic` | `1` | Decouple logic from rendering. |
| `AnimationClock` | `1` | Real-time clock for W3D animations. |
| `UnlockDraw` | `1` | Skip the internal draw limiter and enable interpolation. |

## Connectors

| Connector DLL | Forwards to system DLL | Notes |
| --- | --- | --- |
| `dinput8.dll` | `DInput8.dll` (`DirectInput8Create`) | Default. Commonly used by ASI loaders; switch if it conflicts. |
| `winmm.dll` | `winmm.dll` (all named exports) | Good alternative when `dinput8.dll` is already taken. |

`fps-unlock.dll` is the only file that installs hooks; connectors only load it
and forward the system DLL calls to `System32`.

## Compatibility and known issues (beta)

- Tested with the Steam `Game.dat` (SHA256 `420FBA1D...83EA1`) and EA App
  `game.dat` (SHA256 `253FEBA0...C0221`) 2025-02-20 builds; their
  `.text/.rdata/.data/.data1/.rsrc` sections are byte-identical. Other
  executables are not supported (the mod logs a warning and disables itself if
  required signatures are missing).
- Smoke-tested up to 240 FPS rendering / 30.0 logic ticks per second at the
  default Game Speed in the vanilla shell map; skirmish Game Speed, campaign
  and challenge modes still need full visual play-testing.
- Some construction-related effects may still show occasional 30 Hz steps or
  visual edge cases (e.g. unit/production animations and a few building
  construction animations); the build-clock overlay is interpolated and kept
  visible every frame.
- Tree wind sway is smooth, but tree toppling, sink and push-aside motion keeps
  the vanilla 30 Hz step and can look stepped at high FPS.
- Camera shake keeps its vanilla 30 Hz cadence; camera lock follow smoothing
  and a few minor client effects (stealth secondary-material fade, mission
  cinematic text duration) are still per-frame client effects and finish
  faster than vanilla at high FPS.
- The `Save camera in replays` option can record extra replay camera messages
  at high FPS.
- Multiplayer is intentionally left vanilla.
- GenTool 8.9 is supported; other GenTool versions are untested (if the
  integrity-snapshot sync cannot be located, the log warns once).
- **Mod compatibility:** tested with ShockWave (rated 9.5–9.8/10 in that
  test), but support for ShockWave and other mods is **not guaranteed**; mods
  can add new variables and assets. Focus is vanilla Zero Hour.
- AI-assisted code may contain bugs; see [DISCLAIMER.md](DISCLAIMER.md).

## What still runs at 30 Hz (sanity checklist)

By design, the simulation and anything tied to it keep the original 30 Hz
cadence (or the game speed you pick). If you see one of these stepping at high
FPS it is expected, not a regression:

- Game logic, weapons, movement, pathfinding, veterancy, death/decay
  (`SlowDeathBehavior`) and the skirmish Game Speed setting.
- Particle simulation (explosions, fire, smoke, dirt) — simulated at 30 Hz
  and interpolated for rendering.
- Terrain/world decal fades and drawable fades/tints (including horde,
  nationalism/fanaticism, chem-suit and fake-building ground decals).
- Tree toppling, sinking and push-aside motion (wind sway is smooth).
- Promotion/rank-up world animation frames, fade and duration (the upward
  rise is smooth and now matches vanilla speed).
- Scripted camera zoom/pitch/rotate frame counts (scaled to real time).
- Floating combat text updates and the blinking text caret.

The complete timing inventory with technical details is in
[`docs/REVERSE_ENGINEERING.md`](docs/REVERSE_ENGINEERING.md).

## Build

Requirements: Windows, Visual Studio 2022 Build Tools (x86), PowerShell.

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1
```

Outputs:

- `bin\fps-unlock.dll` (core)
- `bin\connectors\dinput8.dll`
- `bin\connectors\winmm.dll`

Install with the helper script (writes to the game folder; confirm with `-Yes`):

```powershell
powershell -ExecutionPolicy Bypass -File scripts\install.ps1 -Yes -Connector dinput8
# or: -Connector winmm
```

`scripts\test.ps1` builds a 32-bit host that loads both connectors and checks
their exports plus safe degradation of the core outside `Game.dat`.

Package the release ZIP (core, both connectors, example INI and docs):

```powershell
powershell -ExecutionPolicy Bypass -File scripts\package.ps1 -Version v0.1.6-beta
```

Output: `bin\zh-60fps-v0.1.6-beta.zip`.

## How it works

- `GameEngine::update` is hooked by binary signature at DLL load time (before
  other mods initialize) and paces rendering with QueryPerformanceCounter;
  `GameLogic::update` is gated to the game's current speed setting (30 Hz
  default; skirmish Game Speed / script FPS limit, capped by `TargetFps`).
- `TheGameClient->UPDATE()` runs every rendered frame for smooth mouse,
  building placement ghost and camera drag; `W3DView` scripted camera movement
  uses the real frame delta.
- `WW3D::Sync` receives a QPC-based animation clock.
- A draw pass temporarily blends object matrices, cached object/drawable
  positions (used by health bars and HUD icons) and particle fields between
  the previous and current logic tick, then restores the real values.
- Frame-counted UI/input/physics (UI transitions, in-game UI, keyboard,
  vehicle physics, weapon recoil) are throttled to logic ticks; build clocks are
  re-applied and interpolated every rendered frame. Recoil is time-scaled per
  frame, turret angles are interpolated between logic ticks, and the
  text-entry caret blink counter advances only on logic ticks.
- Terrain-tree wind sway is scaled by the real frame time; toppling, sink and
  push-aside motion is frozen on intermediate frames so it keeps the vanilla
  30 Hz cadence.
- Terrain visual updates run once per logic tick; shore wave time and camera
  scroll/zoom-adjust speeds are compensated to vanilla timing.
- The promotion world-animation rise speed is scaled to the real render rate
  (keeping vanilla units/second), and camera shake replays the vanilla 30 Hz
  decay/oscillation step on intermediate frames.
- When GenTool's `d3d8.dll` is loaded, the core finds GenTool's incremental
  `Game.dat` code-integrity check and keeps its snapshot bytes in sync with the
  patched hook sites, so GenTool's periodic verification passes.

Detailed offsets, signatures, traps and a porting recipe are in
[`docs/REVERSE_ENGINEERING.md`](docs/REVERSE_ENGINEERING.md).

## Credits and license

Project code is released under the MIT License; see [LICENSE](LICENSE).
`vendor/minhook` is MinHook by Tsuda Kageyu (BSD-2-Clause, see
`vendor/minhook/LICENSE.txt`). Command & Conquer and Generals are trademarks of
Electronic Arts; this project is not affiliated with or endorsed by EA, and it
does not include or redistribute any game assets.
