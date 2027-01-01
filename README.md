# Generals Zero Hour FPS Unlock (ZH 60 FPS+)

**Languages:** **English** | [Español](README.es.md) | [Português (Brasil)](README.pt-BR.md)

> **Release 1.0.2.** This project was developed with AI assistance.
> It is provided "as is", without warranty of any kind, and you use it at your
> own risk. Back up your save files before testing. See [DISCLAIMER.md](DISCLAIMER.md).

Single-mod solution for **Command & Conquer: Generals – Zero Hour** (Steam
`Game.dat` / EA App `game.dat`, 2025-02-20 build) that raises the rendering
frame rate (**60 FPS** by default, configurable up to 1000 and tested up to
240 FPS) while keeping the simulation at vanilla speed (the original
**30 Hz** logic tick by default; the skirmish Game Speed slider still works).

**This is the FPS unlock for the original Zero Hour, with or without your
favourite mods.** It is a DLL-based mod: the real `Game.dat`, its rules, maps
and mods stay untouched.

![Before/after: vanilla 30 FPS vs Generals Zero Hour FPS Unlock at 240 FPS](https://raw.githubusercontent.com/jberr98/generals-zero-hour-fps-unlock/main/media/generals-zero-hour-fps-unlock-before-after.gif)

*Easy replay: 30 FPS (left) vs FPS Unlock at 240 FPS (right). [MP4 version](https://github.com/jberr98/generals-zero-hour-fps-unlock/blob/main/media/generals-zero-hour-fps-unlock-before-after.mp4).*

## Features

- **Configurable render cap (default 60 FPS, tested up to 240 FPS)** without
  speeding up the simulation beyond the game's own speed setting.
- **Logic follows the game speed** (30 Hz by default: deterministic vanilla
  timing; the skirmish Game Speed slider and script FPS changes take effect
  and scale logic, animations and effects like vanilla, capped by `TargetFps`
  for "no limit").
- **Real-time W3D animation clock**: animations run at render rate instead of
  stepping at 30 Hz.
- **Smooth weapon recoil and turret rotation** (time-scaled recoil
  integration and turret angle interpolation between logic ticks).
- **Interpolation between logic ticks** for unit/structure transforms,
  particles (explosion dirt, fire, smoke), laser beams (endpoints and width,
  including the Particle Cannon orbital laser), building construction height,
  and building build-clock overlays. Unit HUD icons (health bars, veterancy,
  captions, ammo/contained pips, construction percent) follow the smoothed
  unit position instead of stepping at 30 Hz on fast units.
- **Mouse-driven visuals** (camera scrolling, building placement ghost, drag
  rotation) update every rendered frame, with scroll speed compensated to
  vanilla.
- **Vanilla timing** for menus, in-game UI, keyboard auto-repeat, vehicle
  body physics, weapon recoil, camera shake, promotion/rank-up symbol rise,
  tree wind sway, tree toppling/sinking, blinking text caret and shore waves.
- **Loading screens and multiplayer:** the FPS unlock is off; loading screens
  stay vanilla and multiplayer runs at vanilla speed (30 FPS in standard
  multiplayer matches).
- **Mod compatibility goal**: aims for full compatibility with other mods
  (no game data modified, signature-based hooks, `.asi` loading preserved,
  connector options avoid DLL name conflicts), though full compatibility with
  every mod is not guaranteed.
- **Core + connectors layout**: one core DLL (`fps-unlock.dll`) and thin proxy
  connectors (`dinput8.dll`, `winmm.dll`) so you can pick a DLL name that does
  not conflict with other mods in your game folder.
- **Camera zoom-out** (`MaxCameraHeight`, default 450 vs vanilla 310) plus
  whole-terrain drawing, applied at runtime in memory (no game data files
  changed). Works in single-player, skirmish and replays; disabled in
  multiplayer.
- **Borderless fullscreen and cursor lock for `-win`**: positions the windowed
  game as a borderless fullscreen window and keeps the mouse inside the game
  window while it is focused.

## Tested mods

- **ShockWave:** tested in skirmish/combat; experience was rated **10/10**,
  even with some elements at 30 Hz. If you notice a notable minor issue that is
  not documented, please report it; most are minor details.
- **GenTool 8.9:** tested in coexistence mode only (not full GenTool support).
  Its `d3d8.dll` can stay in the game folder: the core keeps its periodic
  integrity check working, and the borderless restyle is skipped while GenTool
  handles window placement. If FPS seems stuck near 30, keep the windowed game
  in the foreground and raise or disable GenTool's own FPS Limit in its
  `Insert` menu. Other GenTool versions are untested.
- **Other mods:** patches and pull requests for mod compatibility are welcome
  (see [CONTRIBUTING.md](CONTRIBUTING.md)). Support is not guaranteed: mods can
  introduce new variables, assets, scripts and engine assumptions. Development
  and testing focus on **vanilla Zero Hour**; test with your own mod set.

## Other options

Different projects make different trade-offs. Depending on what you want, these may fit better:

- **Online multiplayer at 60 Hz — [Generals Online](https://www.generals.online/):** a free, community-run online service and launcher for Generals and Zero Hour. It also raises Zero Hour to high frame rates with its own implementation, and adds 60 Hz multiplayer, matchmaking, lobbies, profiles, add-ons and more. If multiplayer is your main goal, Generals Online is the better choice.
- **Updated version with extra balance and native high-FPS support — [Zero Hour Reforged](https://zerohour.gg/):** a rebuilt version for players who prefer ongoing updates, additional balance changes and native support for 60 FPS or more.

This mod has a deliberately narrow focus: a minimal drop-in install (`fps-unlock.dll` + one connector), no launcher or account, untouched game data and compatibility with the original Zero Hour and classic mods. Mod compatibility can vary between projects, so if keeping your classic mod setup working is the priority, this is the mod for you.

## Installation

Download the release ZIP. It extracts to one folder named
`generals-zero-hour-fps-unlock` with a simple layout:

```text
generals-zero-hour-fps-unlock/
  INSTALL.txt
  fps-unlock.dll
  fps-unlock.ini.example
  connectors/   (dinput8.dll, winmm.dll)
  docs/         (README translations, license, notes)
```

1. Close the game and extract the ZIP anywhere.
2. Copy `fps-unlock.dll` (core, required) and **one** connector from
   `connectors/` into the game folder next to `Game.dat` / `Generals.exe`:
   - `connectors\dinput8.dll` — default connector (forwards `DirectInput8Create`).
   - `connectors\winmm.dll` — alternative connector (forwards every named WinMM
     export). Use this if another mod already ships its own `dinput8.dll`.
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
loop: 60.0 updates/s, 30.0 logic ticks/s, 60.0 draws/s, active=1, animMs=..., paused=0, interp=..., parts=..., rate=60.0
```

Default target is **60 FPS rendering** (`TargetFps`, configurable; tested up
to 240). At the default game speed (30) logic must stay at **30.0 logic
ticks/s**; when the skirmish Game Speed slider is set to another value
(15-60), logic ticks follow that rate (e.g. 59 ticks/s at 59) and
animations/effects scale with it like vanilla. In the shell map at 4K the
frame rate can dip somewhat depending on scene/particle load. If the log
prints `note: update rate ... is below TargetFps=60; another limiter is
active`, check for another FPS limiter (vsync, driver cap or another overlay).

## Configuration (`fps-unlock.ini`)

| Section / Key | Default | Description |
| --- | --- | --- |
| `[fps] TargetFps` | `60` | Render cap (paced with QueryPerformanceCounter; raise as desired, tested up to 240). |
| `[fps] LogicHz` | `30` | Fallback logic rate if the game does not report one; the skirmish Game Speed slider / scripts control it while active. |
| `[fps] DecoupleLogic` | `1` | Decouple logic from rendering. |
| `[fps] AnimationClock` | `1` | Real-time clock for W3D animations. |
| `[fps] UnlockDraw` | `1` | Skip the internal draw limiter and enable interpolation. |
| `[camera] MaxCameraHeight` | `450` | Maximum zoom-out camera height (vanilla `310`). Set `0` to disable the camera override. Single-player/skirmish/replays only. |
| `[camera] DrawEntireTerrain` | `1` | Draw the whole terrain while zoomed out (avoids unrendered areas, can cost some FPS on big maps). |
| `[window] Borderless` | `1` | With `-win`, turn the game window into borderless fullscreen. Skipped automatically when GenTool `d3d8.dll` is present. |
| `[window] CursorLock` | `1` | Keep the mouse cursor inside the game window while it is in the foreground. |

## Connectors

| Connector DLL | Forwards to system DLL | Notes |
| --- | --- | --- |
| `dinput8.dll` | `DInput8.dll` (`DirectInput8Create`) | Default. Commonly used by ASI loaders; switch if it conflicts. |
| `winmm.dll` | `winmm.dll` (all named exports) | Good alternative when `dinput8.dll` is already taken. |

`fps-unlock.dll` is the only file that installs hooks; connectors only load it
and forward the system DLL calls to `System32`.

## Compatibility and known issues

- Tested with the Steam `Game.dat` (SHA256 `420FBA1D...83EA1`) and EA App
  `game.dat` (SHA256 `253FEBA0...C0221`) 2025-02-20 builds; their
  `.text/.rdata/.data/.data1/.rsrc` sections are byte-identical. Other
  executables are not supported (the mod logs a warning and disables itself if
  required signatures are missing).
- Smoke-tested up to 240 FPS rendering (default cap 60) / 30.0 logic ticks per
  second at the default Game Speed in the vanilla shell map; skirmish Game
  Speed, campaign and challenge modes still need full visual play-testing.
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
- **Multiplayer:** the FPS unlock, interpolation and QPC pacing are disabled,
  so the game uses its vanilla engine pacing (30 FPS in standard multiplayer
  matches), and the camera zoom-out override is restored/not applied. The
  `-win` borderless restyle and cursor lock are client-only window features and
  still apply in multiplayer.
- **Camera zoom-out:** only the maximum camera height and terrain draw range
  are overridden; other camera options and replay/observer/screenshot features
  are not included. Very high `MaxCameraHeight` values with
  `DrawEntireTerrain=1` can lower FPS on large maps; `0` disables the override
  and `310` matches vanilla zoom range. Borderless play assumes the game
  resolution matches the desktop resolution (otherwise the image is scaled).
- **Mod compatibility:** tested with ShockWave (experience rated 10/10) and
  GenTool 8.9 (coexistence mode only); support for them and other mods is
  **not guaranteed**; mods can add new variables and assets. Focus is vanilla
  Zero Hour.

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

Install with the helper script (writes to the game folder; confirm with `-Yes`
and pass your game folder with `-GameDir`):

```powershell
powershell -ExecutionPolicy Bypass -File scripts\install.ps1 -Yes -Connector dinput8 -GameDir "C:\Steam\steamapps\common\Command & Conquer Generals - Zero Hour"
# or: -Connector winmm
```

`scripts\test.ps1` builds a 32-bit host that loads both connectors and checks
their exports plus safe degradation of the core outside `Game.dat`.

Package the release ZIP (core, both connectors, example INI and docs):

```powershell
powershell -ExecutionPolicy Bypass -File scripts\package.ps1 -Version v1.0.2
```

Output: `bin\generals-zero-hour-fps-unlock-v1.0.2.zip`.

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
- Laser drawables (`W3DLaserDraw::doDrawModule`) blend `LaserUpdate` start/end
  positions and width between logic ticks while drawing, then restore the real
  logic values.
- Terrain-tree wind sway is scaled by the real frame time; toppling, sink and
  push-aside motion is frozen on intermediate frames so it keeps the vanilla
  30 Hz cadence.
- Terrain visual updates run once per logic tick; shore wave time and camera
  scroll/zoom-adjust speeds are compensated to vanilla timing.
- The promotion world-animation rise speed is scaled to the real render rate
  (keeping vanilla units/second), and camera shake replays the vanilla 30 Hz
  decay/oscillation step on intermediate frames.
- Camera zoom-out overrides the `GlobalData` camera height fields
  (`MaxCameraHeight`, `DrawEntireTerrain`) in memory, mirroring the new limit
  into the current `W3DView`'s cached maximum camera height so the game's own
  mouse-wheel zoom clamps against it; values are saved and restored around
  active state and never changed in multiplayer.
- A small background thread looks for the game window when launched with
  `-win`: it restyles it as a borderless popup sized to the monitor (skipped if
  GenTool `d3d8.dll` is present) and clips the cursor to the client area while
  the game is foreground.
- When GenTool's `d3d8.dll` is loaded, the core keeps GenTool's code-integrity
  snapshot in sync with the patched hook sites so its periodic verification
  passes.

Detailed offsets, signatures, traps and a porting recipe are in
[`docs/REVERSE_ENGINEERING.md`](docs/REVERSE_ENGINEERING.md).

## Contributing

Pull requests are welcome, especially for mod compatibility fixes and edge
cases. The base mod targets vanilla Zero Hour first; mod-specific
contributions should stay isolated and must not regress vanilla or change
game data files. See [CONTRIBUTING.md](CONTRIBUTING.md) for guidelines.

## Support

If you find this project useful and want to support its development:
https://ko-fi.com/jberr

## Credits and license

Project code is released under the MIT License; see [LICENSE](LICENSE).
`vendor/minhook` is MinHook by Tsuda Kageyu (BSD-2-Clause, see
`vendor/minhook/LICENSE.txt`). Command & Conquer and Generals are trademarks of
Electronic Arts; this project is not affiliated with or endorsed by EA, and it
does not include or redistribute any game assets.
