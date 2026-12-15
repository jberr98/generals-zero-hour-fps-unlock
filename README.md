# ZH 60 FPS+ (Command & Conquer: Generals – Zero Hour)

Single-DLL mod for **C&C Generals: Zero Hour** (Steam) that decouples rendering
from the game's fixed 30 Hz logic tick:

- **240 FPS rendering** (configurable) without speeding up the simulation.
- **Logic at exactly 30 Hz** (deterministic vanilla simulation speed).
- **W3D animations** driven by a real-time clock: they run at render rate, not 30 Hz.
- **Transform interpolation** between logic ticks: units no longer move in 30 Hz steps.
- **Smooth client effects:** particles (explosion dirt/smoke), building
  construction rise, vehicle body wobble, water and scripted camera movement
  render smoothly while simulation stays at 30 Hz.
- **Mouse-driven visuals** (camera scrolling, building placement ghost, drag
  rotation) update every rendered frame. Camera scroll speed is compensated to
  match the original 30 Hz speed.
- **Vanilla timing** for in-game UI (control bar slide/scheme animations,
  diplomacy/score/briefing windows, menus, keyboard auto-repeat, weapon recoil).
- **Loading screens and multiplayer** are left untouched (100% vanilla).

## Status

Work in progress, tested on the vanilla Steam `Game.dat` (2025 build).

Known limitations:
- The `Save camera in replays` option can record extra camera messages at high FPS.
- Camera lock follow and camera shake damping are still per-frame client effects
  and run faster than vanilla at high FPS.
- Only active in single player, skirmish, campaign/challenge and the shell menu;
  multiplayer is vanilla.
- GenTool (`d3d8.dll`) can be used together with this mod, but GenTool's own
  FPS Limit must be raised/disabled in its in-game menu (Insert), otherwise
  GenTool caps the game at ~30 FPS.
- Skirmish/campaign/challenge gameplay still needs visual play-testing beyond
  the shell map smoke test.

Reverse engineering notes, traps and porting recipe:
[`docs/REVERSE_ENGINEERING.md`](docs/REVERSE_ENGINEERING.md).

## Installation

1. Build `bin/dinput8.dll` (see below) or use a release.
2. Copy `dinput8.dll` next to `Game.dat` / `Generals.exe` in the game folder.
   - If another ASI loader already uses `dinput8.dll`, back it up first: `.asi`
     plugins in the game folder are still loaded automatically.
3. Optional: copy `zh-60fps.ini.example` as `zh-60fps.ini` and adjust values.

The log is written to `zh-60fps.log` next to the executable (or `%TEMP%`).

## Configuration (`zh-60fps.ini`)

| Key | Default | Description |
| --- | --- | --- |
| `TargetFps` | `240` | Render cap (QPC-paced). |
| `LogicHz` | `30` | Simulation ticks per second (30 = vanilla). |
| `DecoupleLogic` | `1` | Decouple logic from rendering. |
| `AnimationClock` | `1` | Real-time clock for W3D animations. |
| `UnlockDraw` | `1` | Skip the internal draw limiter and enable interpolation. |

## Build

Requirements: Windows, Visual Studio 2022 Build Tools (x86), PowerShell.

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1
```

Produces `bin\dinput8.dll` (32-bit). `scripts\install.ps1 -Yes` copies it to the
default game path when it matches. `scripts\test.ps1` builds and runs a 32-bit
host that loads the DLL outside the game (safe degradation check).

`vendor/minhook` is included (MinHook, BSD-2-Clause). The original Zero Hour
source (`vendor/zh-src`) and Thyme (`vendor/thyme`) were only used as analysis
reference and are not versioned or redistributed.

## How it works

- `dinput8.dll` proxy: the game imports `DirectInput8Create`; it is forwarded
  to the system `dinput8.dll` and `.asi` plugins in the game folder are loaded.
- `GameEngine::update`, `GameLogic::update`, `TerrainVisual::update`,
  `Display::draw`, `InGameUI::update`, `Keyboard::update` and
  `Keyboard::createStreamMessages` are hooked by binary signature at DLL load
  time (before other mods initialize); the rest are resolved by signature too.
  If an essential hook fails, the mod disables itself and keeps the game
  vanilla. `Game.dat` is checked against the supported Steam 2025-02-20 build
  (PE timestamp/size/checksum).
- `TheGameClient->UPDATE()` runs every rendered frame (mouse, building
  placement ghost, camera drag, frame tick) so mouse-driven visuals are smooth.
  `TheGameLogic->UPDATE()` runs once per 1/30 s step. Render pacing is done
  with QueryPerformanceCounter.
- `MSG_FRAME_TICK` drives camera scrolling in `LookAtXlat`; the GlobalData scroll
  speed factors, camera adjust speed and the cached W3DView scroll cutoff are
  scaled by `logicHz / measuredUpdateRate` so scrolling stays smooth every
  frame at vanilla speed.
- Scripted camera movements run every frame with the real frame delta in
  `TheW3DFrameLengthInMsec`; frame-counted rotate/pitch/zoom moves in progress
  during loading are rescaled on activation.
- Vanilla 30 Hz timing is kept for frame-counted UI and input: UI transitions
  (`GameWindowTransitionsHandler::update`), the whole in-game UI
  (`InGameUI::update`: control bar slide/scheme animations, radar glow,
  diplomacy/score/briefing windows, keyboard camera controls), keyboard polling
  and auto-repeat, and `Drawable::calcPhysicsXform` / weapon recoil (cached or
  tick-only).
- `WW3D::Sync` receives a QPC-based animation clock (frozen while the game is
  paused).
- `W3DTerrainVisual::update` (river UVs / water bump frames) runs once per logic
  tick; shore wave tracks in `WaterTracksRenderSystem::flush` have their fixed
  33 ms per-call advance compensated to real time.
- On every draw the drawable list is walked and each object matrix is replaced
  temporarily by a blend (linear position + quaternion rotation) of the previous
  and current tick state; real matrices are restored afterwards. Particle
  fields (position/size/angle/alpha/color) are blended the same way, and the
  building construction percent read by `W3DModelDraw::adjustTransformMtx` is
  interpolated between logic ticks.

## Credits & license

Original project code. MinHook © Tsuda Kageyu (BSD-2-Clause).
Command & Conquer and Generals are trademarks of Electronic Arts; this project
is not affiliated with EA. Project license: to be decided.
