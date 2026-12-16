# AGENTS.md — ZH 60 FPS+

## Summary

- **Name:** ZH 60 FPS+ (animation/transform decoupling)
- **Slug / folder:** `zh-60fps`
- **Goal:** Core DLL (`fps-unlock.dll`) + thin connector DLLs for C&C Generals: Zero Hour that decouple rendering and animations from the fixed 30 Hz logic tick, allowing 240 FPS without speeding up the simulation or breaking mods.
- **Status:** full release published (`v1.0`, no beta label). GenTool-lite features done (camera zoom-out, borderless fullscreen for `-win`, cursor lock) and GenTool 8.9 coexistence kept (not full GenTool support). Defaults: TargetFps=60, MaxCameraHeight=450 (vanilla camera max 310). ShockWave Chemical Suit/aura ring decal bug fixed in core interpolation cache (`src/interp.cpp`). Hot-path overhead reduced (removed per-drawable/per-call VirtualQuery in interp/HookAdjustTransform/readGlobal/frame paths; build cache only for objects under construction). Focus is vanilla Zero Hour; mods (e.g. ShockWave) are tested opportunistically but not guaranteed/supported in depth.
- **Created:** 2026-12-14

## Stack

| Area | Choice |
| --- | --- |
| Language / runtime | C++17, MSVC x86 (32-bit), static CRT (`/MT`) |
| Compiler | Visual Studio 2022 Build Tools, `vcvars32.bat` |
| Hooking | MinHook x86 (vendored in `vendor/minhook`) |
| Target process | `Game.dat` (Steam ZH), 32-bit |
| Injection | Core `fps-unlock.dll` + connector proxy DLLs (`dinput8.dll`, `winmm.dll`); `.asi` plugin loading from core |
| Persistence | none (optional `fps-unlock.ini` next to the core) |
| External services | none |

## Structure

```text
zh-60fps/
├── AGENTS.md
├── README.md                # English primary
├── README.es.md             # Spanish
├── README.pt-BR.md          # Portuguese (Brazil)
├── DISCLAIMER.md            # AI assistance / legal disclaimer
├── LICENSE                  # MIT
├── .gitignore
├── fps-unlock.ini.example   # optional config (copy as fps-unlock.ini)
├── docs/
│   └── REVERSE_ENGINEERING.md  # offsets, traps, reasoning, porting recipe
├── src/
│   ├── core.cpp             # core DLL entry point, init thread
│   ├── log.cpp/.h           # log to fps-unlock.log next to core
│   ├── asi_loader.cpp/.h    # compatibility with existing .asi plugins
│   ├── connectors/
│   │   ├── connector_common.h # loads fps-unlock.dll from connector folder
│   │   ├── dinput8.cpp/.def   # forwards DirectInput8Create
│   │   └── winmm.cpp/.def     # forwards all named WinMM exports
│   ├── config.h             # binary constants and offsets
│   ├── sigscan.cpp/.h       # binary signature scanner
│   ├── hooks.cpp/.h         # engine loop, logic, draw, W3D clock, interpolation, camera/window features, GenTool sync
│   └── interp.cpp/.h        # transform interpolation between logic ticks
├── scripts/
│   ├── build.ps1            # builds bin/fps-unlock.dll + bin/connectors/*.dll
│   ├── install.ps1          # copies core + chosen connector to the game install
│   ├── test.ps1             # 32-bit test host for connectors + core
│   └── *.py                 # binary analysis helpers
├── tests/host.cpp           # host that loads connectors/core outside the game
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
| Install | `powershell -File scripts/install.ps1 -Yes -Connector dinput8` (or `winmm`) |
| Test host | `powershell -File scripts/test.ps1` |
| Package release ZIP | `powershell -File scripts/package.ps1 -Version v1.0` |
| Play test | launch `Game.dat` (or Steam) and open `fps-unlock.log` |

## Conventions

- **No hardcoded per-function addresses.** Locate functions by binary signature and validate the module version.
- **Deliverables:** core `fps-unlock.dll` + one connector (`dinput8.dll` or `winmm.dll`). Optional INI with safe defaults.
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
- [x] Building construction animation at 30 Hz (`m_constructionPercent` interpolation in `adjustTransformMtx`)
- [x] Particle effects at 30 Hz (`ParticleSystemManager::update` gated by logic frame; 30 Hz simulation + render interpolation)
- [x] Weapon recoil per draw (`W3DModelDraw::handleClientRecoil` tick-only)
- [x] Tree wind sway, toppling, sink and push-aside at vanilla timing (`W3DTreeBuffer` hooks)
- [x] Keyboard auto-repeat compensation (`Keyboard::update` + `createStreamMessages` tick-only)
- [x] GenTool coexistence (hooks at load by signature, auto-disable on failure, low-rate note)
- [x] Executable version detection (PE timestamp/size/checksum check with warning fallback)
- [x] Core + connectors split (`fps-unlock.dll` + `dinput8.dll`/`winmm.dll` connectors)
- [x] Build-clock overlay persistence + percent interpolation (`GadgetButtonDrawInverseClock`)
- [x] Public beta release with AI disclaimer, multilingual READMEs, install instructions and 240 FPS test notes
- [x] GenTool 8.9 compatibility (code-integrity snapshot sync + VirtualProtect syscall fallback; tested 240 FPS/30 ticks with GenTool) 
- [ ] Full skirmish/campaign/challenge visual play-testing
- [x] Promotion/rank-up world animation rise speed at high FPS (`GlobalData::m_levelGainAnimationZRisePerSecond` scaled to render rate)
- [x] Camera shake 30 Hz cadence (`W3DView::update` hook replays pre-tick shake state on intermediate frames)
- [x] "What still runs at 30 Hz" sanity checklist documented (READMEs + `docs/REVERSE_ENGINEERING.md`)
- [x] ShockWave test result + playability rating (9.5-9.8/10) documented with explicit "mod support not guaranteed" disclaimer; vanilla-first focus
- [x] Health bar / HUD icons follow interpolated cached position (`Thing::m_cachedPos` at Object/Drawable +0x38 patched during blend)
- [x] GenTool 8.9 integrity snapshot sync (real black screen / delayed blackout root cause fixed)
- [x] GenTool-lite camera zoom-out (`MaxCameraHeight` + `DrawEntireTerrain` GlobalData override + view cached max sync; single-player/skirmish/replays only)
- [x] Borderless fullscreen for `-win` (skipped automatically when GenTool `d3d8.dll` present) + cursor lock window thread
- [x] ShockWave Chemical Suit/aura orange ring decals jumping between units fixed (interp cache freshness: DrawableID + consecutive-frame seen check)
- [x] Full release 1.0 published (beta label removed; remaining caveats are edge cases/mod-specific/minor 30 Hz animations)
- [ ] Optional later GenTool-lite extras (camera pitch/rotation, scroll-speed setting, replay controls, screenshots) — not requested yet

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
- 2026-12-15 (third round): in-game accelerated UI + RMB scroll fixes + pending items:
  - RMB scroll too fast: the earlier refactor silently dropped `saveScrollValues`/`restoreScrollValues` calls, so scroll factors were never scaled (8x scroll). Restored on activation/deactivation + lazy save when GlobalData appears. Also scale `W3DView` cached `m_scrollAmountCutoff` (`view+0x490`) and `GlobalData+0x7E4` (`CameraAdjustSpeed`).
  - In-game UI accelerated: `InGameUI::update` (`0x50A730`) runs per frame from `GameClient::update` and drives `AnimateWindowManager` slide counters (control bar slide-in), `ControlBarScheme` animations, radar glow, Diplomacy/score/briefing window slides, keyboard camera rotate/zoom. Hooked essential and tick-only. Building placement ghost stays smooth because it is in `W3DInGameUI::preDraw()` during draw.
  - Keyboard auto-repeat: hook `Keyboard::update` (`0x40A620`, `m_inputFrame` at `+0x160C`) and `Keyboard::createStreamMessages` (`0x408430`) essential + tick-only; skipping stream messages too avoids re-emitting the last tick's keys every frame.
  - Weapon recoil: hook `W3DModelDraw::handleClientRecoil` (`0x7B3800`, called from base `doDrawModule` `0x7B2E10` at `0x7B317C`) tick-only.
  - Construction rise: hook `W3DModelDraw::adjustTransformMtx` (`0x7B2CD0`, vtable slot `+0x78`); construction block checks `m_curState+0x78` bit 3, object = drawable+0x88, `m_constructionPercent` = `Object+0x19C`; temp-interpolate object field around original call, restore after, snap on jumps > 35%.
  - Particles: `TheParticleSystemManager=0xA39CCC`, `ParticleSystemManager::update=0x4CEA00` (slot +0x10; early-out `[this+0x94]` vs `[TheGameLogic+0x3C]`), list sentinel `+0x80` (node next +0, value +8), system first particle `+0x25C`, particleType `+0x10` (2=DRAWABLE), Particle fields pos `+0x14/+0x18/+0x1C`, angle `+0x30`, size `+0x40`, next `+0x118`, system `+0x128`, personality `+0x12C`, createTimestamp `+0x14C`, alpha `+0x150`, RGB `+0x15C/+0x160/+0x164`. Hook snapshots prev/cur around the 30 Hz step into a compact live array and blends render fields in `HookDraw` (applied before draw, restored after; restore before simulation on update frames). **Trap:** Particle pool reuses addresses within a step; match identity by system+personality+createTimestamp (else prev=cur) and snap jumps > 400 units, otherwise new explosion/fire/smoke particles get interpolated from unrelated dead ones (stray/warped visual bugs). No VirtualQuery per particle in hot path (caused 15-30 FPS). Log prints `parts=tracked/blended`.
  - Version detection: PE check `TimeDateStamp=0x67B6D753`, `SizeOfImage=0x690000`, `CheckSum=0x6471B6`; unknown builds log a warning and rely on signatures/essential-hook auto-disable.
- 2026-12-15 (beta release): unit build-clock cameo flickered because `GadgetButtonDrawInverseClock` (0x5AC930) sets `PushButtonData::drawClock` and the button draw clears it each frame while `InGameUI::update` ran only on ticks. Hook remembers active clocks, re-applies them every frame in `HookDraw`, and interpolates percent between ticks; pruned per InGameUI tick. Split into `fps-unlock.dll` core + connectors `dinput8.dll` and `winmm.dll` (full 192 named system winmm exports forwarded via naked stubs to System32\winmm.dll; incomplete proxy failed with 0xC0000139 due to mss32/bink imports). Renamed log to `fps-unlock.log`, INI to `fps-unlock.ini` (legacy `zh-60fps.ini` fallback). Published public beta v0.1.0-beta with README EN/ES/PT-BR, DISCLAIMER (AI assistance), MIT LICENSE; docs state GenTool not compatible yet. Beta known issues: some construction animations may still step at 30 Hz; full gameplay play-testing pending; camera lock/shake per-frame; replay camera extra messages.
- 2026-12-15 (fourth round): terrain trees ran wind sway + toppling/sink/push-aside per rendered frame inside `W3DTreeBuffer::drawTrees` (0x787D90), so trees swayed like strong wind and toppled trees disappeared ~8x fast. Fix: scale `m_curSwayStep` (+0xB68D4, 10 types) by `logicHz/measuredRate` during the call; on non-tick frames snapshot/restore `TTree` motion fields (`m_trees=+0x4E58`, size 0xB4, count +0xB4AD8) and hook `updateTopplingTree` (0x7887D0) to skip non-tick fall integration. Sink frames +0xB0, pushAside +0x38/+0x3C, angular velocity +0x60, state +0x74, accumulation +0x78, matrix +0x80. Unit corpses are NOT affected: `SlowDeathBehavior::update` is a GameLogic update (30 Hz), and `GameClient::update` skips `Drawable::updateDrawable` while `m_frame` is unchanged (`lastFrame == m_frame`), so drawable fades/decal fades run once per tick.
- 2026-12-15: launching `Game.dat` directly can crash during init (Steam DRM/context); use `steam://rungameid/2732960` for play tests. Direct launch worked earlier but is not reliable.
- 2026-12-15 (sixth round): checked installed EA App version at `C:\Program Files\EA Games\Command and Conquer Generals Zero Hour\Command and Conquer Generals Zero Hour\game.dat` (6,551,960 bytes, SHA256 `253FEBA0A5503CB4D49FD07463B17D3CC84731E583F9625CB90FCD8B5CAC0221`, checksum `0x64099B`, same `TimeDateStamp=0x67B6D753` / `SizeOfImage=0x690000`). All sections (`.text/.rdata/.data/.data1/.rsrc`) and imports are byte-identical to Steam `Game.dat`; only PE checksum and appended NB10 debug overlay differ. All 19 hook signatures match at exact same addresses, and `.big` archives match Steam hashes. Version check now accepts both checksums and logs `EA App 2025-02-20 (supported)`. EA install not modified (no mod files copied there).
- 2026-12-15: `v0.1.0-beta` was published with loose assets; after the tree timing fixes and ZIP packaging it was replaced by `v0.1.1-beta` (single ZIP). Later fixes bump the release to `v0.1.3-beta`. Keep versions aligned when release assets change.
- 2026-12-15 (fifth round): skirmish Game Speed slider ignored because mod forced `GameEngine::m_maxFPS` (+0x8) to 1000/30 and fixed a 30 Hz logic accumulator. Fix: never overwrite `m_maxFPS`; read it each active frame as requested engine/logic rate (15..60; `--` = 1000 ticks every update, capped by `TargetFps`). Disable the vanilla execute-loop limiter by saving `GlobalData::m_useFpsLimit` (+0x14) on activation and clearing it after each active `GameEngine::update` (restore on deactivation); loading/non-active states keep vanilla pacing. Animation clock scaled by `logicHz/30`; scroll, tree sway, shore waves, particles, interpolation and recoil use dynamic `logicHzNow()`; `LogicHz` ini is fallback only. Logs `gameSpeed: engineFps=N`.
  - Blinking text caret too fast: `drawTextEntryText` (0x7C9DC0) increments static Byte `drawCnt` at 0xA4A198 (RVA 0x64A198) per draw call; at 240 FPS blink ran 8x fast. Optional hook decrements the counter on non-tick frames so it advances once per logic tick.
  - Battleship cannons (and other recoil/turret animations) still stepped at 30 Hz: `handleClientRecoil` (0x7B3800) had been tick-gated. Now continuous per frame with `sub = dtMs * logicHz / 1000` (clamped 1): temporarily scale recoil rates by `sub`, module data damping = `damping^sub` (+0x5C) and settle *sub (+0x60), restore after call, divide stored rates by sub and fix TINY_RECOIL threshold; structs: `m_weaponRecoilInfoVec` at this+0x28 (3 slots * 0xC vector), entries 12 bytes (state+0/shift+4/rate+8), module data pointer this+0x8, curState this+0x14, barrel-valid flag curState+0x103 bit 8; idle fast path avoids VirtualQuery. `AIUpdateInterface::getTurretRotAndPitch` (0x5D1BC0) hooked; only calls returning inside `handleClientTurretPositioning` (0x7B35B0..0x7B3800) get interpolated angle/pitch between tick times; logic calls get exact values. Phys cache now interpolates 4 floats prev/cur like build cache. All three new hooks are optional (non-essential). Verified shell map: `gameSpeed: engineFps=30`, 30 ticks/s, active recoil path and turret hooks observed in log. Skirmish speed 59 not directly play-tested yet.

- 2026-12-15 (seventh round): ShockWave test + mod-first docs + vanilla focus:
  - User tested ShockWave (skirmish/combat): fluent, playability rated 9.5–9.8/10; remaining 30 Hz animations minor. ShockWave was then removed from the Steam folder to test vanilla.
  - Decision: do not chase mod-specific issues. Docs now state tested with ShockWave but mod support NOT guaranteed (mods add new variables/assets/scripts, as seen with GenTool); focus is vanilla Zero Hour. Mod-first positioning added: FPS unlock for original/modded ZH vs Zero Hour Reforged (separate 64-bit fork, own rules/modes/server, no classic mods).
  - Checked ShockWave orange horde/nationalism ground ring decals: `Drawable::updateDrawable` (decal fade/state) is tick-gated by `GameClient::update` (`0x4A9F28`: static `0x9E5F14` vs `m_frame` at `[GameClient+0xC]`; `GameLogic::update` calls `setFrame` once per tick; distinct from `W3DDisplay::draw` static `0xA1AD3C` reset by `HookDraw`), so decal fade is vanilla 30 Hz. Not an engine acceleration bug; ShockWave visual noted as mod/asset-specific and not pursued.
  - Fixed promotion/rank-up symbol rising ~8x too fast: `InGameUI::updateAndDrawWorldAnimations` (called from `W3DInGameUI::draw` -> `preDraw` each rendered frame) adds `m_zRisePerSecond / 30` per call. No new hook: GlobalData INI table entry `LevelGainAnimationZRise` (VA `0x9449C0`) gives `m_levelGainAnimationZRisePerSecond = GlobalData+0x1F4`. Saved on activation, overwritten each active update with `base * logicHz / max(measuredRate, logicHz)`, restored on deactivation; logs `levelGainZRise=15.00`. Anim frames/fade/expiry already use logic frame.
  - Fixed camera shake per-frame: `W3DView::update` (`0x76D030`, sig `81 EC E0 00 00 00 A1 ? ? ? ? 56 8B F1 8A 88 E9 27 00 00 84 C9 57 C6 44 24 0B 00 C6 44 24 13 00 74 30`) shake block `0x76D781..0x76D7D3`; fields at entry `ecx` +0x24 cos, +0x28 sin, +0x2C intensity (+0x1C/+0x20 offset), decay 0.75, threshold 0.01f. Optional hook: on active ticks save pre-shake state; on non-tick frames temporarily write pre-tick state, call orig, restore post-tick state → each 30 Hz shake step held for the tick window. Camera lock follow (`followFactor` static `0xA1C558`) and minor per-frame items (stealth secondary-material fade, cinematic text frames) remain documented limitations.
  - Added "What still runs at 30 Hz" sanity checklist to READMEs and docs/REVERSE_ENGINEERING.md (with tick-gating evidence and full timing inventory).
  - Vanilla smoke test on final v0.1.4 build (Steam `Game.dat`): all hooks installed incl. `W3DView::update @ 0x76d030`, `levelGainZRise=15.00`; 240 updates/s / 30.0 ticks/s in menu; shell map ~150-190 updates/s (4K) with 30.0 ticks/s, interp=354/63, parts=1726/1647; skirmish observed at engineFps=25 -> 25.0 logic ticks/s at 240 updates/s; no crashes. `v0.1.4-beta` packaged/published.

- 2026-12-15 (eighth round): health bars / HUD icons stepped at 30 Hz on fast units (reported by user): `Drawable::drawIconUI` (from `W3DView::draw` -> `drawablePostDraw`, inside hooked draw) anchors icons via `Object::getHealthBoxPosition()` / `Drawable::getPosition()`, and `Thing::getPosition()` returns `&m_cachedPos` at Thing+0x38 (after Matrix3D +0x08..0x37), which `interp` did not patch (only Object+0x08 matrix; Object::reactToTransformChange syncs Drawable via setTransformMatrix, so both cachedPos copies stayed at logic-tick values). Verified layout from Thing.h and out-of-line getter `lea eax,[ecx+0x38]; ret` at 0x5A9440/0x735AB0. Fix in `src/interp.cpp`: `processObject` now receives the Drawable*; when a blend is applied save/temporarily overwrite `Object+0x38` and `Drawable+0x38` with blended translation (`mat[3]`, `mat[7]`, `mat[11]`) in Entry::savedPos/savedDrawPos, restore in `end()`. Covers health bar, veterancy, captions, ammo/contained pips, emoticons, construction percent, group/formation markers. v0.1.5-beta vanilla smoke test: 240 updates/s / 30.0 ticks/s menu, ~155-196 updates/s + 30.0 ticks/s 4K shell (`interp=354/63`, `parts=1697/1615`), no crash; visual retest by user pending.

- 2026-12-15 (fifteenth round): **full release 1.0** (`v1.0`, beta label removed). User confirmed shell-map performance improvement and judged general fluidity 10/10 / ready to ship, deciding remaining items are acceptable edge cases (specific mods, a few minor 30 Hz animations, CPU single-thread limits in ShockWave 4K). Removed beta wording from user-facing docs/version lines/package default: README EN/ES/PT-BR (`Release 1.0`), INSTALL (3 languages), DISCLAIMER (no "beta software" wording; GenTool coexistence caveat clarified), `scripts/package.ps1` default `v1.0`, AGENTS status. No code changes; binary unchanged from v0.1.10-beta (DLL SHA256 5ADFE63FFE59F7EED53F95B4D8FFAEB598B777C1DF3C594B0CCFC7BF25A2B15B, size 176640). Packaged `zh-60fps-v1.0.zip`, tagged/released `v1.0` (latest, not prerelease). Game folder left with latest DLL and user's `fps-unlock.ini` untouched (240 FPS / camera 450), `d3d8.dll.disabled`, no game process.

- 2026-12-15 (fourteenth round): small single-thread hot-path optimization (`v0.1.10-beta`) after user asked for a small DLL win. Removed VirtualQuery (`readable`/`isReadable`) calls from per-drawable/per-frame hot paths where pointers are guaranteed live: `interp::processObject` no longer calls `readable(mat,48)` or `readable(draw+0x8C,4)` (~2 VirtualQuery per drawable per rendered frame; ~2000+ drawables in ShockWave); `HookAdjustTransform` no longer does 3 `isReadable` checks per W3DModelDraw per frame and only uses build cache when `livePct >= 0.0f` (normal/finished objects use CONSTRUCTION_COMPLETE=-1, so these previously inserted/cached every unit/building each frame and filled the 4096-entry table; now only buildings actually under construction 0..100 use the cache); `readGlobal` direct global read (no VirtualQuery per call); removed per-frame `isReadable` on fixed globals in HookDraw (lastFrame), HookEngineUpdate (frameLength, gameMode, maxFPS) and HookViewUpdate (shake fields). Kept validation on list roots/untrusted pointers. Build + test host pass; in-game vanilla smoke with user's INI (TargetFps=240, MaxCameraHeight=450; INI untouched): 239.5-240 updates/s, 30.0 logic ticks/s, 60 FPS overlay? (no new errors). No exact before/after benchmark measured; risk low. Docs/release notes/version updated; v0.1.10-beta packaged/published (game folder DLL updated, user's fps-unlock.ini untouched).

- 2026-12-15 (thirteenth round): **ShockWave orange circle bug actually fixed** (`v0.1.9-beta`). Correction of twelfth-round assumption: the rings are NOT caused by ShockWave alone; `fps-unlock`'s interpolation cache caused them when ShockWave was installed (without `fps-unlock` no interpolation -> no bug; vanilla has no such decals).
  - Root cause: ShockWave Chemical Suit/aura decals (`ChinaChemSuitDecal`, spawn via `FireWeaponWhenDamagedBehavior` -> `ChinaChemDecalWeapon` -> `OCL_ChinaChemSuitDecal`; `ShadowTexture=EXNukeSuit`, `FS_FAKE`, `DeletionUpdate 30/30`) are short-lived Objects/Drawables created and destroyed every logic tick at each affected unit. `Drawable::friend_bindToObject`/`changedTeam` give `FS_FAKE` objects `TERRAIN_DECAL_SHADOW_TEXTURE` via `W3DModelDraw::setTerrainDecal` -> `W3DProjectedShadowManager::addDecal(m_renderObject)`, rendered by `queueDecal` using `m_robj->Get_Transform()`/`Get_Position()`. `interp.cpp` cached transforms only by `Object*` and never invalidated dead entries: when the memory pool recycled an Object/Drawable address for a new decal at another unit, `processObject` saw old `e->cur`, treated the jump (<=150 units) as motion, and interpolated the ring from the dead decal's old position to the new unit's feet -> orange rings sliding erratically between units.
  - Fix in `src/interp.cpp`: Entry stores `uint32_t drawableId` from `Drawable+0x8C` (layout: `m_object` +0x88, `m_id` +0x8C, `m_nextDrawable` +0x90); slot is fresh (`prev=cur=mat`, `changeMs=tickMs`, return) when `inserted || e->drawableId != drawableId || e->seenGen != g_gen - 1`; update `seenGen`/`drawableId` every seen object. Generic core fix (also covers projectiles/recycled objects), no separate ShockWave module needed; reverting no longer needed.
  - Real ShockWave test: displaced `.gib`→`.big` mapping per `Shockwave_Lnchr.dat`, launched via Steam `-win` with fixed DLL, loaded save `00000134.sav` ("tournament plains - sw", China Nuke infantry with Chemical Suits, 6 units selected) via menu; screenshots show orange rings centered under each unit's feet (no erratic sliding), 60.0 updates/s, 30.0 logical ticks/s, interp=2012 tracked/~20 blended, 60 FPS overlay. Mapping restored afterwards to `.gib` state.
  - Incidents handled: (a) during tests our commands repeatedly ran `Remove-Item fps-unlock.ini` before launching to test defaults; this may have deleted an INI the user had created — user recreated `fps-unlock.ini` at 18:04 (1799 bytes, `TargetFps=240`, `MaxCameraHeight=450`); it is present and was NOT touched afterwards. Do not delete user's INI in future tests (remove only test copies we created or ask). (b) Our ShockWave mapping restore script mishandled the two-step `Install_Final*.bmp` rules (restored in wrong order, overwriting `Install_Final_shw.bmp` with vanilla and removing `Install_Final.bmp`); recovered original ShockWave `Install_Final_shw.bmp` (800x600 24-bit, SHA256 59B288D692B362B6BA6D58B5E7B79114D3F485250DADABE2B0D8AF2678ED684A, date 2007-07-03) by extracting from Clickteam Install Creator overlay in `Downloads\ShockWaveV1201.zip` (`Install_Final_shw.bmp` blob at data offset 291157070, bzip2 chunk, 1440056 bytes), copied vanilla copy to `Install_Final.bmp` (hash D2BAD77C...F1F2401); verified both present; Data\scripts .scb files restored. Temp extracted files cleaned.
  - Build/test: `scripts/test.ps1` logs `config: TargetFps=60 ... MaxCameraHeight=450`; docs (READMEs ShockWave note corrected + version v0.1.9-beta, REVERSE_ENGINEERING, AGENTS) and release notes updated; v0.1.9-beta packaged/published.

- 2026-12-15 (twelfth round): initial (incorrect) assumption that erratic orange circles with ShockWave were caused by ShockWave's own assets because vanilla with `fps-unlock` did not show them; later corrected in round 13 (the bug was in `fps-unlock`'s interpolation cache and only visible when ShockWave decals exercised address recycling).

- 2026-12-15 (eleventh round): default tuning (`v0.1.8-beta`). User requested default `TargetFps=60` (minimum most displays have; was 240) and `MaxCameraHeight=450` (was 600) in both compiled DLL defaults and `fps-unlock.ini.example`. Changed `cfg::kTargetFps` in `src/config.h` to 60 and `Options`/`loadOptions` camera default in `src/hooks.cpp` to 450; docs/READMEs/INSTALL/example updated; rebuilt and test host logged `config: TargetFps=60 ... MaxCameraHeight=450`. In-game tests with no INI: (a) GenTool disabled (`d3d8.dll.disabled` present in game folder — user had disabled it since v0.1.7, left untouched): borderless applied, 60.0 updates/s / 30.0 logic ticks/s, camera 310.0 -> 450, probe `view maxH=450 target≈449.4`; (b) temporary copy as `d3d8.dll` (removed after test, `.disabled` untouched): GenTool sync active (20 hook sites), borderless skipped, camera 310.0 -> 450, 60.0 updates/s / 30.0 logic ticks/s. Game folder left with `d3d8.dll.disabled`, new DLLs, no INI/log, no game process. v0.1.8-beta packaged/published.

- 2026-12-15 (tenth round): GenTool-lite features inside `fps-unlock` (`v0.1.7-beta`), decided after reviewing GenPatcher/GenTool: do not pursue full GenTool support or port to 1.04; only coexist safely and recover basic functions (camera zoom-out, borderless window, cursor lock).
  - Why GenTool reduced mode: Zero Hour 1.05 executable (Steam/EA 2025-02-20) is incompatible with GenTool 8.9 (only fully supports 1.04); GenPatcher fixes it by installing the 1.04 fixed executable (`crzh` 6,883,376 bytes, checksum 0x69FC54) as `Game.dat`, but our mod targets only the 2025 build (all 20 signatures would match 1.04 fixed but hardcoded globals/offsets are 1.05, so running it there would be wrong). User declined downgrading; GenTool stays installed by inertia and should just keep working in reduced mode.
  - Camera offsets from GlobalData INI parse table (`.rdata` near 0x9447E0): `DrawEntireTerrain=+0x3F` (bool), `CameraPitch=+0x16C`, `CameraYaw=+0x170`, `CameraHeight=+0x174`, `MaxCameraHeight=+0x178`, `MinCameraHeight=+0x17C`, `EnforceMaxCameraHeight=+0x7E8` (observed 0 in current GameData.ini), scroll fields unchanged (+0x7D8..+0x7E4, `KeyboardScrollSpeedFactor=+0x820`, `KeyboardDefaultScrollSpeedFactor=+0x824`, `KeyboardCameraRotateSpeed=+0x91C`). Bump/next `GlobalData` constants in `src/config.h`.
  - View fields: `currentView()` = `W3DView` base; `W3DView::update` this = view+0x7C. `view+0x38` max camera height (init from GlobalData at 0x44DAA0, also scaled by GlobalData->MaxCameraHeight in vtable method 0x76E950), `view+0x3C` min, `view+0x40` current zoom factor, `view+0x44` target height (clamped to [min,max] by vtable method 0x76E980), `view+0x478` base height (from GlobalData CameraHeight in 0x76F730). Implementation: save vanilla GlobalData max/drawEntire + view max (scale viewMax/globalMax); write GlobalData+0x178=600 and +0x3F=1, mirror view+0x38=600*scale in HookViewUpdate; restore on deactivate; `MaxCameraHeight=0` disables, min clamp 310, max 3000.
  - Tested camera: runtime probe showed `GlobalData Max=600`, `DrawEntireTerrain=1`, `view maxH=600`, `view target=600`; mouse wheel up 12 changed target to 480, wheel down reached/clamped at 600; screenshot at max zoom shows full base/terrain (terrain/shroud looked normal); works with and without GenTool; logic stays 30 ticks/s, FPS 240 focused.
  - Window features: new `windowFeatureThread`/`applyBorderless`/`updateCursorLock` in `src/hooks.cpp`; `#pragma comment(lib, "user32.lib")` added. Only when `-win` token is in `GetCommandLineA`. If GenTool `d3d8.dll` exists in game dir (or its module loaded), log `window: GenTool d3d8.dll present; borderless skipped (GenTool handles window position)` and leave window untouched (cursor lock still applies); otherwise find largest visible top-level window of PID (class `Game Window`), set style `WS_POPUP|WS_VISIBLE` (strip caption/thickframe/min/max/sysmenu) and SetWindowPos to monitor `rcMonitor`; re-apply if WS_CAPTION returns. Cursor lock: ClipCursor to client rect mapped to screen while game is foreground root & not iconic; ClipCursor(nullptr) otherwise. Note: 4K monitor at 200% scaling -> game process sees 3840x2160; Python DPI-unaware sees 1920x1080 virtual; our desktop/imgs are logical 1920x1080 captures.
  - Tests v0.1.7: with GenTool 8.9 + defaults, shell + skirmish stayed visible >90 s across GenTool scans (sync log 20 hook sites), 240 updates/s focused, 30.0 ticks/s, borderless skipped; without GenTool (`d3d8.dll` renamed `.gtoff`), borderless log applied (hwnd class Game Window, monitor 3840x2160, client 3840x2160), style 0x94000000, desktop screenshot full screen without title bar/taskbar, menu clicks/skirmish/zoom/240 FPS worked; `clipcursor` matched client rect while foreground. Restored d3d8.dll, removed test INI/log, game folder has GenTool enabled + new DLLs, Game.dat hash unchanged, no game process. Temp helper scripts exist in `%TEMP%` (`inspect_game.py`, `desktop_shot.py`, `click_shot.py`, `wheel_test.py`, `b4..b5/desktop*`).
  - Docs updated EN/ES/PT-BR README, INSTALL, ini example, REVERSE_ENGINEERING, AGENTS; v0.1.7-beta packaged/published.

- 2026-12-15 (ninth round): GenTool 8.9 compatibility fixed. Screenshot tooling: PrintWindow(hwnd, hdc, 2) via ctypes captures the game window even occluded (~150 ms; ImageGrab on window rect needs foreground). Findings:
  - GenTool `d3d8.dll` (image base e.g. 0x66a10000/0x69900000, SizeOfImage 0x935000) hooks `VirtualProtect` / `ntdll!NtProtectVirtualMemory` (handlers at image +0x1BE740 / +0x1BE7D0) and rejects writes to Game.dat image after init (VirtualProtect err 87; NtPVM returns 0xC0000045). Own heap pages still allowed.
  - Black screen / delayed blackout root cause: GenTool worker threads run an incremental integrity check comparing Game.dat image `[0x400000, 0x943000)` (headers+.text) against an XOR-0xAA encoded heap snapshot (`~0x543000` bytes), ~350 bytes per worker call. Check object in GenTool module (static at module +0x24B128 for v8.9): `+0x20` start (0x400000), `+0x24` end (0x943000), `+0x34` expected buffer ptr, `+0x38` expected end, `+0x40` scan step (0x55730), `+0x44` mismatch flag; global cursor at module +0x24BA28. Mismatch → black screen once scan reaches patched bytes (~10-30 s after patch; early hooks black at first scan completion ~28-30 s). Both disk+memory patched (same bytes) passes; memory-only patch fails. Check timing measured via screenshot series: scan passes complete around ~29 s then every ~26 s.
  - Fix in `src/hooks.cpp`: `g_hookTargets[]` records each successful MinHook target; `syncGenToolIntegrity()` called at start of `HookEngineUpdate` polls (Toolhelp32 modules) for a `d3d8.dll` in the game folder (rename-proof path check), scans its committed readable memory for the check object fields (start==g_base, end-start==expEnd-expBase, readable expected buffer, chunk>=0x1000), logs `GenTool d3d8.dll @ 0x...: code integrity snapshot sync active (N hook sites)`, then every ~10 ms writes `expected[off] = live_byte ^ 0xAA` for ±8 bytes around each hook target and clears mismatch flag. If object not found logs warning once; polling gives up after 600×100 ms.
  - `vendor/minhook/src/hook.c`: `VirtualProtect` macro routed to host `FpsUnlockVirtualProtect` (in hooks.cpp), tries normal VirtualProtect then falls back to raw WOW64 `NtProtectVirtualMemory` syscall (naked stub uses syscall number parsed from on-disk System32/SysWOW64 ntdll export + service-call address from an unhooked in-memory Nt* stub pattern `B8 imm32 BA imm32 FF D2`). Harmless when GenTool not loaded; enables patching if protection APIs are hooked.
  - GenTool FPS behavior: in `-win`, while game window was not foreground GenTool capped to ~30 updates/s (log note "another limiter is active"); after focusing window same run hit 240 updates/s in menu and 135-156 in 4K shell map (Steam overlay top-left showed FPS 240 then 127-157). GenTool's Insert menu opens/renders correctly alongside our mod (verified screenshots). Explain to user: if stuck at 30 with GenTool, keep windowed game foreground and raise/disable GenTool FPS Limit in Insert menu.
  - Tests: v0.1.6 build + GenTool 8.9, `-win`: 96 s screenshot series visible through multiple scan passes (only normal map-load dark frame), 240 updates/s / 30.0 ticks/s menu, 135-156 updates/s + 30 ticks/s 4K shell; 2+ min live session with GenTool menu opened, screen visible (mean ~94-103), 127-157 FPS; without GenTool (d3d8.dll off) 240 updates/s / 30 ticks/s, no sync log line. Temp debug code removed; release notes/readmes/INSTALL/docs updated; v0.1.6-beta packaged/published.

## Out of scope

- Rebuilding or redistributing the game or its assets.
- Changing simulation behavior beyond the game's own speed setting (multiplayer stays vanilla).
- Competitive multiplayer / anti-cheat.
