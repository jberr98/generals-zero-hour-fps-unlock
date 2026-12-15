# AGENTS.md — ZH 60 FPS+

## Summary

- **Name:** ZH 60 FPS+ (animation/transform decoupling)
- **Slug / folder:** `zh-60fps`
- **Goal:** Single DLL for C&C Generals: Zero Hour that decouples rendering and animations from the fixed 30 Hz logic tick, allowing 240 FPS without speeding up the simulation or breaking mods.
- **Status:** in progress
- **Created:** 2026-12-14

## Stack

| Area | Choice |
| --- | --- |
| Language / runtime | C++17, MSVC x86 (32-bit), static CRT (`/MT`) |
| Compiler | Visual Studio 2022 Build Tools, `vcvars32.bat` |
| Hooking | MinHook x86 (vendored in `vendor/minhook`) |
| Target process | `Game.dat` (Steam ZH), 32-bit |
| Injection | `dinput8.dll` proxy (game imports `DirectInput8Create`) + `.asi` plugin loading |
| Persistence | none (optional INI next to the DLL) |
| External services | none |

## Structure

```text
zh-60fps/
├── AGENTS.md
├── README.md
├── .gitignore
├── zh-60fps.ini.example    # optional config (copy as zh-60fps.ini)
├── docs/
│   └── REVERSE_ENGINEERING.md  # offsets, traps, reasoning, porting recipe
├── src/
│   ├── dllmain.cpp          # entry point, init thread
│   ├── log.cpp/.h           # log to file next to the DLL
│   ├── asi_loader.cpp/.h    # compatibility with existing .asi plugins
│   ├── proxy_dinput8.cpp    # forwards DirectInput8Create to system dinput8
│   ├── dinput8.def          # proxy exports
│   ├── config.h             # binary constants and offsets
│   ├── sigscan.cpp/.h       # binary signature scanner
│   ├── hooks.cpp/.h         # engine loop, logic, draw, W3D clock, scroll scaling
│   └── interp.cpp/.h        # transform interpolation between logic ticks
├── scripts/
│   ├── build.ps1            # builds bin/dinput8.dll
│   ├── install.ps1          # copies the DLL to the game install
│   ├── test.ps1             # 32-bit test host
│   └── *.py                 # binary analysis helpers
├── tests/host.cpp           # host that loads the DLL outside the game
├── reference/               # Game.dat / Generals.exe for analysis (not versioned)
├── vendor/
│   ├── minhook/             # MinHook (versioned, needed to build)
│   ├── zh-src/              # original EA source (reference only, not versioned)
│   └── thyme/               # Thyme 1.04 (reference only, not versioned)
└── bin/                     # build output (not versioned)
```

## Commands

| Action | Command |
| --- | --- |
| Build | `powershell -File scripts/build.ps1` |
| Install | `powershell -File scripts/install.ps1 -Yes` (writes to the game folder) |
| Test host | `powershell -File scripts/test.ps1` |
| Play test | launch `Game.dat` (or Steam) and open `zh-60fps.log` |

## Conventions

- **No hardcoded per-function addresses.** Locate functions by binary signature and validate the module version.
- **Single deliverable:** `dinput8.dll`. Optional INI with safe defaults.
- **Do not touch game data** (`.big`, game INI files): the mod is code only.
- **Mod compatibility:** tolerate executable variants (vanilla, Shockwave, Super Patch).
- **Logic is untouched:** must stay at 30 Hz, deterministic, same CRC.
- **English only** in code, comments, INI and docs.
- `reference/` and `vendor/zh-src`, `vendor/thyme` are local analysis material only.

## Tasks

- [x] Identify real executable, toolchain and loop architecture
- [x] `dinput8` proxy DLL skeleton + logging + `.asi` loading
- [x] In-game smoke test (vanilla, `Game.dat`)
- [x] Static anchor: binary signature for `GameEngine::update`
- [x] Runtime vtable resolution (`GameClient::update`, `GameLogic::update`, `Display::draw`)
- [x] Logic at 30 Hz, render decoupled at 240 FPS (QPC pacing)
- [x] W3D animation clock driven by real time (`WW3D::Sync` hook)
- [x] Transform interpolation between logic ticks (`src/interp.cpp`)
- [x] Smooth camera scroll and mouse-driven visuals at render rate (scroll speed compensated)
- [x] Scripted camera timing fixed (30 Hz `updateCameraMovements`, constant 33 ms frame length)
- [x] Water fixes: `TerrainVisual::update` throttled to 30 Hz, shore waves time-compensated
- [x] Optional INI config (FPS cap and toggles)
- [x] Reverse engineering notes documented (`docs/REVERSE_ENGINEERING.md`)
- [ ] Verify skirmish, campaign and challenge mode in real play
- [ ] Building construction animation at 30 Hz (likely `m_constructionPercent` with `ADJUST_HEIGHT_BY_CONSTRUCTION_PERCENT`) — offset not located yet
- [ ] Particle effects at 30 Hz (`ParticleSystemManager::update` is gated by logic frame)
- [ ] Weapon recoil per draw (`W3DModelDraw::handleClientRecoil`)
- [ ] Keyboard auto-repeat compensation (currently repeats faster at high update rate)
- [x] GenTool coexistence (hooks at load by signature, auto-disable on failure, low-rate note)
- [ ] Executable version detection
- [ ] Push to GitHub (remote pending)

## Decisions and notes

- 2026-12-14: `Game.dat` is the real game executable (6.5 MB, Steam 2025); `Generals.exe` is only the launcher. `Game.dat` SHA256: `420FBA1DBDC4C14E2418C2B0D3010B9FAC6F314EAFA1F3A101805B8D98883EA1`.
- 2026-12-14: `Game.dat` imports only `DirectInput8Create` from `DINPUT8.dll` → single-DLL proxy is viable.
- 2026-12-14: no RTTI for game classes → hooks via binary signatures and runtime vtables/globals.
- 2026-12-14: original GPLv3 source available in `vendor/zh-src` (archived EA repo); reference only, no code copied.
- 2026-12-14: verified anchors in the Steam `Game.dat`: `GameEngine::update = 0x40FF30` (vtable `0x944000` slot 4), `GameEngine::execute = 0x40FFC0` (slot 7). Globals read from `update()`: `TheGameLogic=0xA39B0C`, `TheGameClient=0xA39B18`, `TheAudio=0xA37A8C`, `TheNetwork=0xA3984C`, `TheCDManager=0xA39D68`, `TheDisplay=0xA385E8`, `TheGlobalData=0xA381BC`.
- 2026-12-14: Thyme (1.04) addresses do not match the Steam binary (~3.5%); discarded as direct map.
- 2026-12-14: frozen-animation root cause: `isGamePaused` returns `Bool` and only writes **AL** (`mov al,[ecx+0xa4]; ret`); reading it as `int` always said "paused". Fixed by reading `unsigned char`.
- 2026-12-14: `TheW3DFrameLengthInMsec` (0xA1C554) is fed the real frame delta; `lastFrame` static (0xA1AD3C) is reset before draw to defeat the sub-frame spin loop; `Display::draw=0x73DDE0`, `Display::update=0x421DC0`, `WW3D::Sync=0x83D000` (single caller: draw).
- 2026-12-14: `TheGameClient->UPDATE()` runs every rendered frame; `TheGameLogic->UPDATE()` only once per 1/30 s step (`g_tickThisUpdate`). Render pacing with QPC in `HookEngineUpdate`; engine limiter disabled by setting `m_maxFPS` (this+0x8) to 1000 in active mode (its `1000/fps - 1` integer-ms formula cannot produce 240).
- 2026-12-14: scroll smoothing: `LookAtXlat` applies scrolling per `MSG_FRAME_TICK`; with client at render rate there is one per frame, so `m_horizontalScrollSpeedFactor` (GlobalData+0x7D8), `m_verticalScrollSpeedFactor` (+0x7DC) and `m_scrollAmountCutoff` (+0x7E0) are scaled by `logicHz / measuredRate` (EMA over 0.5 s windows) and restored on deactivate. Offsets found via the GlobalData INI parse table at `0x945270`.
- 2026-12-14: interpolation in `src/interp.cpp`: every draw walks `TheGameClient->firstDrawable()` (vtable slot 9, returns `[GameClient+0x10]`), `Drawable+0x88` = `m_object`, `Drawable+0x90` = next, `Object+0x8` = `Thing::m_transform` (`float[12]`, translation in indices 3/7/11). Previous/current matrices are compared with `memcmp`; blend alpha = `(now - tickTime) / step`; position lerp + quaternion nlerp. Matrices are restored after draw. Jumps > 150 units snap. Verified in shell: ~390-410 objects tracked, 55-118 blended per frame.
- 2026-12-14: `LookAtXlat` camera rotation/pitch/zoom wheel and the building placement ghost follow the mouse through client messages, so they run at render rate (smooth) now that the client is not throttled.
- 2026-12-14: known baseline `m_saveCameraInReplay` is FALSE by default; if enabled it would append camera replay messages per frame tick.
- 2026-12-14: passed `-win -nologo` still takes ~25-30 s to reach the shell map in test runs (asset loading).
- 2026-12-15: **client runs every frame again** (mouse, building placement ghost, camera drag smooth); only logic is throttled. Consequences and fixes:
  - scroll speed: `LookAtXlat` applies one scroll per `MSG_FRAME_TICK`; GlobalData scroll factors (+0x7D8/+0x7DC) and `m_scrollAmountCutoff` (+0x7E0) scaled by `logicHz / measuredRate`.
  - `TerrainVisual::update`: `TheTerrainVisual` (0xA3A1A4) uses multiple inheritance, UPDATE is vtable slot 4 at `[obj+4]` (hooked `0x7AABD0`). Throttled to logic ticks (vanilla rate) because it calls `WaterRenderObjClass::update()` which advances river UVs and bump frames per call.
  - shore waves: `WaterTracksRenderSystem::flush` at `0x7A1120` (compiler inlined `WaterTracksObj::update` as `add dword ptr [esi+0x74], 0x21` = fixed 33 ms per draw). Hook subtracts `33 - step` from every track's `m_elapsedMs` (head `this+0x10`, next `+0xB0`, elapsed `+0x74`) before the original call, only if `m_showSoftWaterEdge` (GlobalData+0x74) and water transparency depth (`TheWaterTransparency` 0xA3CFE8, override chain +4, depth +0xC) are non-zero; `step` = real dt × 0.99 accumulated.
  - scripted camera: `TheW3DFrameLengthInMsec` kept at vanilla 33 (no real-dt write); `W3DView::updateCameraMovements` (`0x76CF80`, signature) called only on logic ticks so frame-counted rotate/pitch/zoom and waypoint paths run at vanilla speed. `Display::updateViews`/`W3DView::update` (`0x76D030`) must NOT be throttled because `W3DView::update` also draws all drawables via `iterateDrawablesInRegion`. `View::updateView=0x76D020`, `W3DView::update` reached via vtable at `[view+0x7c]+0x10`; `Display::updateViews=0x4218A0`, `m_viewList` at `Display+0x18`.
  - menu: `Shell::update()` already self-throttles to 30 Hz (`timeGetTime`), window animations time-based; "menu fast" was the scripted shell camera running 8x because its command started while frameLength was 33 and then advanced at 240 Hz.
  - particles: `ParticleSystemManager::update` returns early unless `TheGameLogic->getFrame()` changed → explosion dirt/particles remain 30 Hz (known limitation).
  - keyboard: `Keyboard::m_inputFrame++` per update → key auto-repeat faster (known limitation).
- 2026-12-15: docs/REVERSE_ENGINEERING.md written with all offsets, traps and a porting recipe; all code/docs/scripts switched to English and git history restarted from this point.
- 2026-12-15 (second round): menus still fast → `GameWindowTransitionsHandler::update` (0x5153C0) advances `TransitionGroup::m_currentFrame++` per call; hook runs it only on logic ticks. Intro camera now smooth and correct speed: `W3DView::updateCameraMovements` runs every frame; `TheW3DFrameLengthInMsec` = real frame delta while active; frame-counted rotate/pitch/zoom moves already in progress on activation are rescaled (`rescaleViewCameraAnimations`, offsets zoom +0x114/+0x118/+0x134, pitch +0xEC/+0xF0/+0x110, rotate +0xB8/+0xBC/+0xC8/+0xE8). Vehicle wobble ("radar van") was per-draw client physics: `Drawable::calcPhysicsXform` (0x470B60, found via `ShowClientPhysics` GlobalData offset 0x714 → `applyPhysicsXform` 0x470920) now runs on logic ticks only, with a per-drawable `PhysicsXformInfo` (4 floats) cache reused on intermediate frames.
- 2026-12-15: GenTool (`d3d8.dll` in game folder) coexistence. Hooks installed lazily at first update failed with MinHook status 10 (`MH_ERROR_MEMORY_PROTECT`) for Display::draw, GameLogic::update and TerrainVisual::update; half-active mode caused black screen (logic ran 8x). Fix: all hooks installed at DLL load by signature (essential: GameEngine::update, GameLogic::update, Display::draw, TerrainVisual::update; optional: Sync, WaterTracks flush, transitions, calcPhysics). If an essential hook fails, active mode stays off (`g_hooksFailed`) and the failure is logged once with MH status + target bytes; no retry loop. Tested with GenTool's d3d8.dll: all hooks install, game stable at ~30 FPS (GenTool's own FPS limiter caps it; raise/disable FPS Limit in its Insert menu for 240 FPS), `note: update rate ... below TargetFps` logged once. Without GenTool: 240 updates/s + 30.0 ticks/s before shell, ~230 in shell (445 tracked, ~70-120 blended), stable for 165 s.
- 2026-12-15: release build has no `-nologo`; intro movies take ~2 minutes before shell map loads. `Options.ini` observed with `ShowSoftWaterEdge = no` (water flush early-out guard required).

## Out of scope

- Rebuilding or redistributing the game or its assets.
- Changing simulation behavior (logic must remain 30 Hz and deterministic).
- Competitive multiplayer / anti-cheat.
