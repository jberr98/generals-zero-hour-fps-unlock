# Reverse engineering notes

This document explains how the mod works, where every offset/conclusion came
from, and the traps found along the way, so the same approach can be ported to
another SAGE game (or another build of Zero Hour).

Everything below was derived from the **Steam and EA App 2025 `Game.dat` /
`game.dat`** executables (32-bit, image base `0x400000`, identical
`.text/.rdata/.data/.data1/.rsrc` sections; Steam SHA256
`420FBA1D...83EA1`, checksum `0x6471B6`; EA App SHA256 `253FEBA0...C0221`,
checksum `0x64099B`) plus the public GPLv3 source of Zero Hour
(`vendor/zh-src`, used only as reading material).

## 1. Target executable and injection

- `Generals.exe` is only the launcher/patcher. The game is `Game.dat` (Steam)
  or `game.dat` (EA App, inside its `Command and Conquer Generals Zero Hour`
  subfolder). The EA App `Generals.exe` + `game.dat` layout is otherwise the
  same game data: all `.big` archives match Steam byte-for-byte.
- `Game.dat` imports `DirectInput8Create` from `DINPUT8.dll` and
  `timeGetTime`/`timeBeginPeriod`/`timeEndPeriod` from `WINMM.dll` (and
  `mss32.dll`/`binkw32.dll` import more WinMM functions). The build is split
  into a **core** `fps-unlock.dll` (all hooks, logging, `*.asi` loading) and
  thin **connectors**: `dinput8.dll` forwards `DirectInput8Create` to the
  system DLL; `winmm.dll` forwards every named export of the system WinMM
  (stubs jump through pointers resolved from `System32\winmm.dll` at attach
  time, which is needed because `mss32.dll`/`binkw32.dll` import 40 WinMM
  functions). Both connectors simply `LoadLibrary` the core from their folder
  (or parent folder in the `bin/connectors` build layout). This gives users a
  choice when another mod already occupies `dinput8.dll`.
- The real binary has **no RTTI** for its own classes and no PDB (`RTS.pdb`
  from EA's build machine). There are no symbols: anchors are debug strings,
  vtables and behavior.
- Thyme's 1.04 address list does **not** match this binary (only ~3.5% of
  addresses land on a plausible function prologue). It is useful as semantic
  reference only.

## 2. How the engine loop works (vanilla)

`GameEngine::execute()` (from the source) loops calling
`GameEngine::update()` and then sleeps to cap everything at `m_maxFPS`:

```
GameEngine::update():
  TheRadar/TheAudio/TheGameClient->UPDATE()
  TheMessageStream->propagateMessages()
  TheNetwork->UPDATE() if any
  if (!paused or network ready) TheGameLogic->UPDATE()
```

Inside `TheGameClient->UPDATE()` (`GameClient::update`):

- `TheDisplay->DRAW()` (`W3DDisplay::draw`) renders the whole frame.
- Drawables are only updated when `m_frame` changes (once per logic tick).
- `TheMouse->UPDATE()` / `TheKeyboard->UPDATE()` and their message generation
  run here, i.e. at engine rate.
- It appends one `MSG_FRAME_TICK` message per call.

`W3DDisplay::draw`:

- `W3DView::update()` runs once per view (from `Display::updateViews`): it
  updates camera movement **and draws all visible drawables**
  (`iterateDrawablesInRegion(..., drawDrawable, this)` → `Drawable::draw`).
- Has a second internal limiter: if `TheGlobalData->m_useFpsLimit` is set it
  busy-waits to ~30 FPS (skipped only when `m_loadScreenRender`).
- A static `lastFrame` guard sets `freezeTime=true` for a second draw in the
  same logic frame, which makes the `do { ... } while (freezeTime && camera
  moving)` loop spin while the camera moves.
- `syncTime += TheW3DFrameLengthInMsec; WW3D::Sync(syncTime);` advances the
  W3D animation clock by a fixed 33 ms per draw.

`TheGameLogic->UPDATE()` (`GameLogic::update`) advances one simulation tick
and increments `m_frame`.

Drawables (`W3DModelDraw::doDrawModule`, called from `Drawable::draw` every
render frame) read `Object::getTransformMatrix()` (the `Thing` matrix updated by
simulation, once per logic tick) and push it to the render object.

Animation objects (`Animatable3DObjClass::Render`) advance their frames from
`WW3D::Get_Sync_Time() - ModeAnim.LastSyncTime`.

## 3. Locating code in `Game.dat` without symbols

Tools in `scripts/` (Python + capstone, `pe.py` for VA/offset mapping):

| What | How it was found |
| --- | --- |
| `GameEngine::execute` | xref of debug string `"Uncaught Exception in GameEngine::update"` (`string_xrefs.py`), then find the enclosing function start. |
| `GameEngine::update` | `execute` calls `[vtable+0x10]` on `this` → `GameEngine` vtable at `0x944000`, slot 4 = `0x40FF30`. The signature in `config`/`hooks.cpp` is taken from its first instructions (wildcards for relocated addresses). |
| Globals in `update()` | Disassembly loads pointers from absolute addresses: `TheGameLogic=0xA39B0C`, `TheGameClient=0xA39B18`, `TheNetwork=0xA3984C`, `TheAudio=0xA37A8C`, `TheCDManager=0xA39D68`. |
| `TheDisplay` | `GameClient::update` loads `TheDisplay` from `0xA385E8`; its vtable slots: `[4]=0x421DC0` (update), `[5]=0x73DDE0` (draw). |
| `TheGlobalData` | Loaded as `0xA381BC` all over the code. |
| `WW3D::Sync` | Signature `A1 ? ? ? ? 8B 4C 24 04 A3 ? ? ? ? 89 0D ? ? ? ? C3` (it was the only writer of the sync-time global `0xA71D9C`). |
| `GameLogic::isGamePaused` | Direct call `call 0x4A4590` in `GameEngine::update`; function is `mov al,[ecx+0xa4]; ret`. |
| `GameLogic::m_gameMode` | `GameLogic::update` compares `[obj+0x94]` against `4` (`GAME_SHELL`) and `6` (`GAME_NONE`). |
| `Drawable::updateDrawable` | Direct call in the drawable loop of `GameClient::update` (`0x46FDA0`). |
| `Drawable` fields | Drawable loop: `[drawable+0x88]` = `m_object`, `[drawable+0x90]` = next drawable. |
| `Drawable::getTransformMatrix` | Small function `mov eax,[ecx+0x88]; test eax,eax; je; add eax,8; ret; lea eax,[ecx+8]` at `0x476A90`. So `Thing::m_transform` is at `+8` of `Drawable`/`Object` (`Matrix3D` = `float[12]`, translation at indices 3/7/11). |
| `TheGameClient->firstDrawable` | Virtual slot 9 (`[vtable+0x24]`) returns `[GameClient+0x10]`. |
| `TheTerrainVisual` | `GameClient::update` loads `0xA3A1A4` then uses `[obj+4]` as vtable and `ecx+4` as `this` (multiple inheritance). Its UPDATE is vtable slot 4 of that secondary vtable. |
| `Display::updateViews` / `drawViews` | `0x4218A0` / `0x421870`: iterate `Display::m_viewList` (`[this+0x18]`) calling `[view_vt+0x14C]` / `+0x148` and `next = [view_vt+0x184]`. |
| `W3DView::update` | `View::updateView` (`0x76D020`) is `mov eax,[ecx+0x7c]; add ecx,0x7c; jmp [eax+0x10]`; the target slot gave `0x76D030`. |
| `W3DView::updateCameraMovements` | Called from `W3DView::update` at `0x76CF80` (also called by `W3DDisplay::draw` in fast-time mode). |
| `GlobalData` float fields | The GlobalData INI parse table in `.rdata` holds `{name ptr, parse fn, userData, offsetof}`. Searching the string `HorizontalScrollSpeedFactor` (VA `0x9D2100`, table entry at `0x945270`) gave `m_horizontalScrollSpeedFactor=+0x7D8`, `m_verticalScrollSpeedFactor=+0x7DC`, `m_scrollAmountCutoff=+0x7E0`; `m_useFpsLimit=+0x14` and `m_loadScreenRender=+0x81D` from code; `m_showSoftWaterEdge=+0x74` from `WaterTracksRenderSystem::flush`. |
| `WaterTracksRenderSystem::flush` | The `.wak` string is referenced by `saveTracks`/`loadTracks`; the whole `WaterTracks*` code sits around `0x7A0C50-0x7A19A0`. `flush` starts at `0x7A1120` and is matched by the signature in the code. |
| `TheWaterTransparency` | `0xA3CFE8` is an `OVERRIDE<WaterTransparencySetting>`: code follows `[obj+4]` chain (helper `0x422340`) and reads `m_transparentWaterDepth` at `+0xC`. |
| `GameWindowTransitionsHandler::update` | String `Data\INI\WindowTransitions.ini` xref → `load` at `0x515340`; the next function `0x5153C0` is `update` (checks `m_drawGroup`/`m_currentGroup` at `+0xC/+0x14`). |
| `Drawable::calcPhysicsXform` | GlobalData INI table entry `ShowClientPhysics` = `+0x714`; code reading `[GlobalData+0x714]` at `0x470920` is `Drawable::applyPhysicsXform`; it calls `0x470B60` (`calcPhysicsXform`), which switches on locomotor appearance and runs the spring/damper functions. |
| `Display::draw` / `GameLogic::update` / `TerrainVisual::update` signatures | Taken from their prologues so they can be hooked at DLL load time (see GenTool trap below). |
| `InGameUI::update` | Ref of `"ControlBar.wnd:MoneyDisplay"` (in the money-display block) and `"MilitarySubtitlesTyping"` static in the subtitle block; function entry `0x50A730` (the preceding `W3DInGameUI::update` virtual slot `+0x10` in the `TheInGameUI` vtable calls it). Signature from its prologue/SEH frame. |
| `Keyboard::update` / `createStreamMessages` | Runtime vtable dump of `TheKeyboard` (`0xA37A90`): slot `+0x10` -> thunk `0x7AC550` -> `jmp 0x40A620` (`inc dword ptr [ecx+0x160C]` = `m_inputFrame`, then `jmp updateKeys 0x4084A0`); slot `+0x1C` -> `0x408430` (`MSG_RAW_KEY_DOWN/UP` appender using `TheMessageStream=0xA37A94`). |
| `W3DModelDraw` vtable and fields | Runtime dump of a drawable's first draw module (`Drawable+0xC0` = draw-module array pointer, first entry = `W3DModelDraw*`): primary vtable `0x96A870` (base) / subclass vtables (e.g. `0x96B0A0`); object layout: `+0x08` module data, `+0x0C` drawable, `+0x10` ObjectDrawInterface vptr, `+0x14` `m_curState`, `+0x28/+0x34` `m_weaponRecoilInfoVec[2]`, `+0x50` `m_renderObject`. Primary vtable slot `+0x1C` = `doDrawModule` (base `0x7B2E10`), slot `+0x78` = `adjustTransformMtx` (`0x7B2CD0`). |
| `W3DModelDraw::handleClientRecoil` | Last call in `W3DModelDraw::doDrawModule` (`0x7B2E10`, call at `0x7B317C`) -> `0x7B3800`; switch on `WeaponRecoilInfo::m_state` (IDLE/RECOIL_START/RECOIL/SETTLE) at `this+0x28` vectors, reads module data `+0x58/+0x5C/+0x60` (`maxRecoil`, `recoilDamping`, `recoilSettle`). |
| `W3DModelDraw::adjustTransformMtx` construction offset | `0x7B2CD0`: checks `m_curState->m_flags` (`+0x78`) bit 3 (`ADJUST_HEIGHT_BY_CONSTRUCTION_PERCENT`), object = `drawable+0x88`, reads `Object+0x19C` = `m_constructionPercent`, height via `GeometryInfo` at `Object+0x88` (call `0x5CFB40`), multiplies by `0.01f` (`0x943EC8`). |
| `ParticleSystemManager` / `ParticleSystem` / `Particle` | `TheParticleSystemManager = 0xA39CCC` (vtable `0x969268`, slot `+0x10` = `update` at `0x4CEA00`, called from `W3DDisplay::draw` at `0x73E08F`). `update` early-outs unless `[this+0x94] == [TheGameLogic(0xA39B0C)+0x3C]`; `m_allParticleSystemList` sentinel pointer at `this+0x80` (node: next `+0`, value `+8`). `W3DParticleSystemManager::doParticles` at `0x778590`; `ParticleSystem+0x10` = `m_particleType` (2 = DRAWABLE), `+0x25C` = `m_systemParticlesHead`. `Particle`: pos `+0x14/+0x18/+0x1C`, angle `+0x30`, size `+0x40`, `m_systemNext` `+0x118`, alpha `+0x150`, RGB color `+0x15C/+0x160/+0x164`. |
| Executable build check | PE header of `Game.dat`: `TimeDateStamp=0x67B6D753` (2025-02-20), `SizeOfImage=0x690000`, `CheckSum=0x6471B6` (Steam) or `0x64099B` (EA App; identical sections); a different build logs a warning and falls back to signature scan + essential-hook disable. |
| `GadgetButtonDrawInverseClock` | Called from `ControlBar::updateContextCommand` after the `"ControlBar.wnd:ButtonQueue01"` lookup (`0x5A4113`) -> `0x5AC930` (`__cdecl(GameWindow*, Int percent, Color)`); sets the push-button `drawClock=2`, `percentClock`, `colorClock` and `winSetUserData`. |

Useful scripts:

- `scripts/disasm_at.py`, `scripts/func_disasm.py`: linear / recursive disassembly.
- `scripts/func_candidates.py`, `scripts/find_draw_candidate.py`: find function starts by calls/padding and filter by instruction pattern.
- `scripts/string_xrefs.py`: find debug strings and their code references.
- `scripts/vtable_find.py`: given a method VA, dump the vtable around its slot.
- `scripts/dump_gd_table.py`: dump GlobalData INI table entries with offsets.

## 4. High-FPS architecture implemented

Active mode is `single player/shell && !loading && DecoupleLogic=1`
(multiplayer untouched).

1. **Logic follows the game speed (30 Hz default).** `HookEngineUpdate`
   accumulates real time and sets `g_tickThisUpdate` once per `1/g_logicHz`:
   `g_logicHz` comes from the game's `GameEngine::m_maxFPS` (`+0x8`, skirmish
   Game Speed 15..60 / script FPS limit; `--` ticks every update, capped by
   `TargetFps`). `HookLogicUpdate` only forwards to `GameLogic::update` on
   those iterations. `LogicHz` in the INI is only a fallback.
2. **The client runs every rendered frame.** `GameClient::update` runs at
   render rate so mouse updates, the building placement ghost, camera drag and
   UI handling are smooth. It also appends one `MSG_FRAME_TICK` per call; see
   scroll compensation below.
3. **All hooks are installed at DLL load time by binary signature**, before
   other mods (GenTool's `d3d8.dll`) initialize. If an essential hook
   (`GameEngine::update`, `GameLogic::update`, `Display::draw`,
   `TerrainVisual::update`, `InGameUI::update`, `Keyboard::update`,
   `Keyboard::createStreamMessages`) fails, the mod logs it and stays inactive
   (vanilla behavior) instead of running half-modded. Optional hooks (Sync,
   WaterTracks flush, transitions, calcPhysicsXform, ParticleSystemManager
   update, adjustTransformMtx, handleClientRecoil, getTurretRotAndPitch,
   drawTextEntryText, W3DView::update, tree draw/topple) only disable their
   own subsystem if they fail.
4. **Render pacing.** The engine limiter computes `limit = (DWORD)(1000/fps - 1)`
   milliseconds (integer ms, with `timeGetTime` resolution), so `TargetFps=240`
   gave ~328 FPS (3 ms period). In active mode `GlobalData::m_useFpsLimit`
   (`+0x14`) is saved on activation and cleared after each update (restored on
   deactivation) so the execute-loop limiter is off without touching
   `m_maxFPS`; pacing is done with `QueryPerformanceCounter` at the end of
   `HookEngineUpdate`. If another limiter is active (e.g. GenTool's FPS Limit)
   the measured rate stays below the target and a one-shot note is logged.
5. **Draw limiter bypassed.** In `HookDraw` (`W3DDisplay::draw`) the
   `m_useFpsLimit` byte is cleared for the duration of the call and the
   `lastFrame` static (`0xA1AD3C`) is set to `0xFFFFFFFF` so `freezeTime` is
   false and the sub-frame spin loop never blocks logic.
6. **Animation clock.** `HookSync` receives the draw's `syncTime` argument but
   passes a QPC-based millisecond clock instead (`g_animTimeMs`), frozen while
   `GameLogic::isGamePaused()` is true and scaled by `g_logicHz / 30` so
   animations follow the game speed like vanilla. W3D animations therefore
   advance every rendered frame at real-time speed.
7. **Transform interpolation (`src/interp.cpp`).** On every draw the drawable
   list is walked; per object the matrix at `Object+8` is compared with the
   stored current matrix. When it changes (a logic tick), `prev=cur`, `cur=new`,
   `changeMs=tickTime`. The matrix written for rendering is
   `blend(prev, cur, alpha)` with `alpha=(now-tickTime)/step` (clamped 0..1):
   translation lerp on indices 3/7/11 plus rotation quaternion nlerp
   (shortest path). After the draw the real `cur` matrix is restored. Jumps
   over 150 world units are treated as teleports and snap. Duplicate objects
   in one frame are skipped by generation. For blended objects the temporary
   blended translation is also written into `Object+0x38` and `Drawable+0x38`
   (`Thing::m_cachedPos`, see trap below) and restored in `end()`.

## 5. Traps found (and the fixes)

- **Bool return values are AL-only.** `isGamePaused()` is
  `mov al,[ecx+0xa4]; ret`. Calling it through `int(*)(void)` reads garbage in
  the high 24 bits of EAX and always reports "paused" → the animation clock
  froze at 33 ms. Fix: declare the hook return type as `unsigned char`.
- **`W3DDisplay::draw` has its own 30 FPS limiter.** If `m_useFpsLimit` is set
  it busy-waits inside `draw` (skipped while `m_loadScreenRender`). At high
  render rates it must be cleared during the draw call.
- **`lastFrame` spin.** The second draw in the same logic frame gets
  `freezeTime=true`; the `do/while` loop around the draw then spins until the
  camera stops moving, blocking the logic update. Resetting `lastFrame` before
  drawing avoids it.
- **`TheW3DFrameLengthInMsec` and scripted cameras.** `W3DView` camera
  commands compute `numFrames = milliseconds / TheW3DFrameLengthInMsec` when
  the command starts; rotate/pitch/zoom advance `curFrame++` per update call
  and waypoint paths add `TheW3DFrameLengthInMsec` per call.
  - First attempt (throttle `updateCameraMovements` to 30 Hz with a constant
    33 ms frame length) kept the right speed but made the intro/menu camera
    step at 30 Hz.
  - Final fix: `W3DView::updateCameraMovements` runs every frame and
    `TheW3DFrameLengthInMsec` receives the real frame delta while active. The
    fractional millisecond is carried between frames so the integer millisecond
    value averages real time (plain truncation runs 4-14% slow depending on
    FPS). Any frame-counted movement already running when active mode starts
    (started during loading with 33 ms units) is rescaled on activation
    (`rescaleViewCameraAnimations(33 / frameMs)`): multiply `curFrame` and
    `numFrames` (and `numHoldFrames` for rotate) by the ratio. Commands
    running at activation are captured and corrected two frames later with the
    measured frame interval (the nominal `TargetFps` factor can be far off
    under load or another limiter); commands started while active already use
    the real frame length. W3DView offsets:
    zoom `curFrame+0x118 numFrames+0x114 active+0x134`, pitch
    `+0xF0/+0xEC/+0x110`, rotate `+0xBC/+0xB8/+0xC8 active+0xE8`; view pointer
    from `Display::m_viewList` (`Display+0x18`).
  - Do **not** throttle `Display::updateViews`/`W3DView::update`: it also draws
    all drawables (`W3DView::update` ends with `iterateDrawablesInRegion(...,
    drawDrawable, this)`).
- **UI transitions are frame-counted.** `TransitionGroup::update()` does
  `m_currentFrame++` per call and drives menu/window transition windows
  (assumed 30 Hz). It is called from `GameWindowTransitionsHandler::update()`
  via `GameWindowManager::update()` → `TheWindowManager->UPDATE()` every
  client frame, so menu transitions ran 8x fast. Fix: run
  `GameWindowTransitionsHandler::update` only on logic ticks. (`Shell::update`
  already self-throttles its windows/animations to 30 Hz with `timeGetTime`;
  window slide/fade animations are time-based.)
- **Client-only vehicle physics are per draw.** `Drawable::draw` calls
  `applyPhysicsXform` → `calcPhysicsXform`, which integrates spring/damper
  wobble for wheels/treads/hover/thrust and adds random bounce kicks *per
  call*. At 240 Hz the wobble runs 8x faster (radar van / vehicles shaking).
  Fix: `HookCalcPhysicsXform` calls the original only on logic ticks and caches
  the resulting `PhysicsXformInfo` (4 floats: pitch, roll, yaw, z) per drawable
  in a small hash table; intermediate frames get the cached values (or zero
  when no cache yet). `CalcPhysicsXform` returns Bool (AL only).
- **`MSG_FRAME_TICK` drives camera scrolling.** `LookAtXlat` applies one scroll
  offset per `MSG_FRAME_TICK`, computed from global scroll speed factors. With
  the client running at render rate there are `rate` messages per second; the
  factors are scaled by `logicHz / measuredRate` (EMA of measured engine
  updates/s) so scroll speed matches 30 Hz while being applied every frame.
  - **Regression trap:** in one refactor the `saveScrollValues` /
    `restoreScrollValues` calls were accidentally dropped while keeping
    `updateScrollScale`, so `g_scrollSaved` stayed false, no factor was ever
    scaled, and right-click drag / keyboard / edge scrolling ran 8x fast. The
    values are saved on activation (and lazily as soon as `TheGlobalData`
    exists) and restored on deactivation.
  - `W3DView` copies `m_scrollAmountCutoff` from GlobalData once in `init()`
    (view field `+0x490`) and compares it with the per-frame scroll amount in
    `W3DView::update`; scale that cached field too, plus `m_cameraAdjustSpeed`
    (`GlobalData+0x7E4`) because `W3DView::update` settles camera zoom per
    call. GlobalData `+0x7E4` = `CameraAdjustSpeed` (`0x9452A0`), confirmed in
    the INI parse table.
- **In-game UI (control bar, diplomacy/briefing/score window) is frame-counted
  per call.** `InGameUI::update()` runs from `GameClient::update` and calls:
  - `TheControlBar->update()` -> `AnimateWindowManager::update` (slide-in
    animations do `curPos.x += vel.x` per call), `ControlBarSchemeManager::
    update` (`ControlBarSchemeAnimation::m_currentFrame++` for `SLIDE_RIGHT`),
    `ControlBar::updateRadarAttackGlow` (frame countdown per call).
  - `m_windowLayouts` -> `Diplomacy` window layout update (`updateFunc` runs
    its own `AnimateWindowManager`, used for the in-game scoreboard/diplomacy
    panel and the single-player briefing transcript).
  - Keyboard camera rotation/zoom (`setAngle` +/- `m_keyboardCameraRotateSpeed`,
    `zoomIn`/`zoomOut` per call).
  Fix: hook `InGameUI::update` (`0x50A730`) and run it only on logic ticks.
  The building placement ghost is updated in `W3DInGameUI::preDraw()` during
  the draw (not in `InGameUI::update`), so it stays smooth. This restores
  vanilla 30 Hz behavior for the whole in-game UI.
  - **Trap: build-clock overlays are consumed by the button draw.**
    `GadgetButtonDrawInverseClock` sets `PushButtonData::drawClock` at
    state offset 0 and the button draw clears it to `NO_CLOCK` after drawing
    one frame (`W3DPushButton.cpp`). With `InGameUI::update` throttled to logic
    ticks the clock was only set every ~8th rendered frame, so it appeared
    only one frame out of every tick window (flickering/disappearing build
    clock on unit/building production cameos). Fix: hook
    `GadgetButtonDrawInverseClock` (`0x5AC930`), remember active clocks
    (window, prev/cur percent, color, tick generation), re-apply them in
    `HookDraw` before every draw and interpolate the percent between logic
    ticks (`alpha = (now - changeMs) / step`). Prune clocks not refreshed by
    the latest `InGameUI::update` tick and clear on active-state changes.
- **Keyboard auto-repeat is counted in input frames.** `Keyboard::update()`
  does `m_inputFrame++` (`this+0x160C`) and `updateKeys()`; `checkKeyRepeat`
  repeats a held key once `m_inputFrame - sequence > KEY_REPEAT_DELAY` (10),
  then every frame. `createStreamMessages()` emits `MSG_RAW_KEY_DOWN/UP` from
  `m_keys`. Run both hooks only on logic ticks while active; `createStream-
  Messages` must be skipped together with `update`, otherwise it re-emits the
  previous tick's keys every frame. Mouse input stays per-frame (smooth).
- **Weapon recoil is per draw.** `W3DModelDraw::handleClientRecoil()`
  (`0x7B3800`) integrates `m_shift += m_recoilRate`, damping and settle on
  every `doDrawModule`. Hook it to run only on logic ticks (`g_tickThisUpdate`);
  `Capture_Bone`/`Control_Bone` and muzzle-flash visibility persist between
  runs. Base `W3DModelDraw::doDrawModule` (`0x7B2E10`) calls it at `0x7B317C`.
- **Building construction rise is per logic tick.** `W3DModelDraw::adjust-
  TransformMtx` (`0x7B2CD0`) translates the model by
  `-height + height * pct / 100`, reading `Object::m_constructionPercent`
  (`Object+0x19C`). Hook it: keep a per-object cache (`prev`/`cur` percent +
  tick time), temporarily write the interpolated percent into the object field
  around the original call and restore it immediately. Jumps > 35% snap (new
  object at reused address / map load).
- **`TheTerrainVisual` uses multiple inheritance.** Its `UPDATE` virtual is in
  the vtable at `[object+4]`, not `[object]`. Hooking `[object]` slot 4 lands
  on an unrelated function (`0x7AB2C0`), leaving water untouched.
- **Water runs per call in two places.**
  1. `W3DTerrainVisual::update()` (called every `GameClient::update`) calls
     `m_waterRenderObject->update()`, which does
     `m_riverVOrigin += 0.002f; m_riverXOffset += ...; m_riverYOffset += ...;
     m_iBumpFrame++` unconditionally per call (its grid physics part is already
     gated by logic frame). Fix: run `TerrainVisual::update` once per logic
     tick like vanilla.
  2. `WaterTracksRenderSystem::flush()` (shore waves) renders and, inlined,
     advances every track with a **fixed `add dword ptr [esi+0x74], 0x21`**
     (33 ms) per call. Fix: before the original call, subtract
     `33 - step` from each track's `m_elapsedMs` (list head at `this+0x10`,
     next at `+0xB0`, elapsed at `+0x74`), where `step` is the real-time
     advance (fractional accumulator, 0.99 scaling to match vanilla's
     33 ms × 30 Hz). Only do this when the original will not early-return
     (`TheGlobalData->m_showSoftWaterEdge` (`+0x74`) and
     `TheWaterTransparency->m_transparentWaterDepth` (`+0xC`) non-zero).
- **Terrain-tree sway/topple advances per draw.** `W3DTreeBuffer::drawTrees`
  (`0x787D90`) runs from the terrain render pass every frame. Its inlined loop
  advances wind sway (`m_curSwayStep`/`m_curSwayOffset` at `this+0xB68D4` /
  `+0xB68AC`, 10 types), toppling (`updateTopplingTree`, `0x7887D0`), sink
  timers (`TTree+0xB0`) and push-aside (`TTree+0x38/+0x3C`); at 240 FPS that
  runs 8x. Fix: scale the sway step by `logicHz / measuredRate` for the call
  (and keep refreshed steps from `updateSway`); on non-tick frames snapshot and
  restore the toppling/push fields around the call and skip
  `updateTopplingTree` so topple/sink/push keep the vanilla 30 Hz cadence.
  `m_trees` is at `W3DTreeBuffer+0x4E58` (`sizeof(TTree)=0xB4`, `m_numTrees` at
  `+0xB4AD8`, max 4000). `TTree` fields used: location Z `+0x08`, treeType
  `+0x18`, pushAside `+0x38`, pushAsideDelta `+0x3C`, angular velocity `+0x60`,
  topple state `+0x74`, angular accumulation `+0x78`, matrix `+0x80`
  (0x30 bytes), sink frames `+0xB0`.
- **Do not throttle `Drawable::updateDrawable`.** `GameClient::update` already
  skips it when the logic frame did not change (`lastFrame == m_frame`), so
  drawable fades, terrain-decal fade, client update modules and death visuals
  run once per logic tick. `SlowDeathBehavior::update` (unit corpses sinking
  and disappearing) is a GameLogic update and therefore stays 30 Hz; the tree
  toppling/sink bug was entirely in `W3DTreeBuffer::drawTrees`.
- **Game Speed slider was ignored.** Skirmish Game Speed / script FPS limit is
  stored in `GameEngine::m_maxFPS` (`this+0x8`); vanilla runs both client and
  logic once per engine update at that rate. Forcing `m_maxFPS` to 30/1000 and
  gating logic with a fixed 30 Hz accumulator broke it. Fix: never overwrite
  `m_maxFPS`; read it each active frame as the requested logic rate (15..60;
  slider `--` / >=1000 ticks every update, capped by `TargetFps`). Disable the
  vanilla execute-loop limiter by saving `GlobalData::m_useFpsLimit` (+0x14)
  on activation and clearing it after each active update (restore when active
  ends); loading/menu/multiplayer keep vanilla pacing. Scale the animation
  clock by `logicHzNow()/30` and use `logicHzNow()` in scroll, tree, wave,
  particle, interpolation and recoil timing. `LogicHz` in the INI is fallback
  only. Logs `gameSpeed: engineFps=N`.
- **Blinking text caret ran 8x fast.** `drawTextEntryText` (`0x7C9DC0`)
  increments static `Byte drawCnt` at `0xA4A198` (RVA `0x64A198`) on every
  draw call and toggles the caret on `(drawCnt >> 3) & 1`. At 240 FPS that
  blinked 8x too fast. Hook cancels the increment on non-tick frames so the
  counter advances once per logic tick (30 Hz vanilla cadence).
- **Weapon recoil and turret aiming stepped at 30 Hz.** `W3DModelDraw::
  handleClientRecoil` (`0x7B3800`) had been tick-gated to fix 8x recoil.
  Now it runs every rendered frame with `sub = dtMs * logicHz / 1000`
  (clamped 1): temporarily scale each active recoil rate (`this+0x28` +
  slot*0xC vector of 12-byte entries state+0/shift+4/rate+8) by `sub`, set
  module data (`this+0x8`) damping (+0x5C) to `damping^sub` and settle (+0x60)
  to `settle*sub`, call the original, restore, divide stored rates by `sub` and
  fix the TINY_RECOIL threshold checks. Idle barrels (all state 0) take a fast
  path with no scaling. `AIUpdateInterface::getTurretRotAndPitch` (`0x5D1BC0`)
  is hooked only for calls returning inside `handleClientTurretPositioning`
  (`0x7B35B0..0x7B3800`, render side): angle/pitch are interpolated between
  tick times (shortest-arc angle, snap on >1.2 rad jumps); logic callers still
  receive exact values. Vehicle body physics cache now also interpolates its
  4 output floats between ticks instead of repeating the last tick value.
- **Health bars and HUD icons stepped at 30 Hz on fast units.**
  `Drawable::drawIconUI()` runs from `W3DView::draw()` -> `drawablePostDraw`
  (inside the hooked draw) every rendered frame. The health bar region comes
  from `computeHealthRegion` -> `Object::getHealthBoxPosition()` ->
  `getPosition()`, and other icons/captions call `Drawable::getPosition()`
  directly. `Thing::getPosition()` returns `&m_cachedPos`, NOT the matrix:
  in `Thing` the layout is vptr/template (`+0x00..+0x07`), `Matrix3D
  m_transform` (`+0x08..+0x37`), `Coord3D m_cachedPos` (`+0x38..+0x43`),
  `m_cachedAngle` (`+0x44`). The compiler emits out-of-line copies of the
  getter (`lea eax,[ecx+0x38]; ret` at `0x5A9440` / `0x735AB0`).
  `Object::reactToTransformChange` keeps `Drawable` in sync with
  `Drawable::setTransformMatrix(Object::getTransformMatrix())`, so both
  cached positions were still the logic-tick values while `interp` only
  patched the matrix: the model moved smoothly but the health bar jumped at
  30 Hz.
  Fix in `src/interp.cpp`: `processObject(obj, draw, ...)` receives the
  drawable too. When a blend is applied (and the touched entry is recorded),
  save and temporarily overwrite `Object+0x38` and `Drawable+0x38` with the
  blended translation (`mat[3]`, `mat[7]`, `mat[11]`); `end()` restores both
  cached positions together with the matrix. This covers health bars,
  veterancy, ammo/contained pips, emoticons, captions, construction percent
  and group-numeral/formation markers. Do not patch `m_cachedAngle` /
  `m_cachedDirVector` here; orientation caches are left alone.
- **Promotion / rank-up world animation rose ~8x too fast.**
  `Object::onVeterancyLevelChanged` (`Object.cpp`) spawns the level-gain world
  animation via `InGameUI::addWorldAnimation(..., LevelGainAnimationZRise)`.
  `InGameUI::updateAndDrawWorldAnimations` runs from `W3DInGameUI::draw` ->
  `preDraw()` once per **rendered frame**, and does
  `wad->m_worldPos.z += wad->m_zRisePerSecond / LOGICFRAMES_PER_SECOND;`
  (fixed 1/30 per call, no frame check). At 240 FPS the symbol shot to the
  sky in ~0.5 s instead of 4 s. Its animation frames (`Anim2D::
  tryNextFrame`), fade (`framesTillExpire`) and expiry already use
  `TheGameLogic->getFrame()`, so only the Z step was wrong.
  Fix (no new hook needed): the GlobalData INI table entry
  `"LevelGainAnimationZRise"` at VA `0x9449C0` gives
  `GlobalData::m_levelGainAnimationZRisePerSecond = +0x1F4`. While active,
  save that float on activation and write
  `base * logicHz / max(measuredRate, logicHz)` every update (same measured
  render-rate EMA as scroll/tree compensation); restore on deactivation.
  Total rise per second = `base * logicHz / 30`, matching vanilla at the
  current game speed. Runtime validation rejects values outside 0..1000 and
  logs `levelGainZRise=15.00` once.
- **Camera shake ran per rendered frame.** `W3DView::update` (`0x76D030`,
  entered via `View::updateView` at `0x76D020`) contains the camera shake block
  (`0x76D781..0x76D7D3` in the reference build): threshold `0.01f`, writes
  `m_shakeOffset.x/.y`, multiplies `m_shakeIntensity` by `0.75f`, negates
  `m_shakeAngleCos/Sin`. Fields relative to the entry `ecx` (the function does
  `mov esi, ecx` and keeps it; the `View` base is `ecx - 0x7C`): offset
  `+0x1C/+0x20`, cos `+0x24`, sin `+0x28`, intensity `+0x2C`. With 240 calls/s
  the shake decayed 8x faster and oscillated at render rate.
  Fix: optional signature hook `W3DView::update` (`81 EC E0 00 00 00 A1 ? ? ?
  ? 56 8B F1 8A 88 E9 27 00 00 84 C9 57 C6 44 24 0B 00 C6 44 24 13 00 74 30`,
  unique at `0x76D030`). On active logic ticks copy the three shake fields into
  statics (`g_shakePrev*`); on non-tick active frames save the current
  post-tick fields, write the pre-tick ones, call the original (camera uses
  the same offset as the tick frame, fields advance by one 30 Hz step), then
  restore the post-tick fields. Each vanilla 30 Hz shake step is therefore
  held for the whole tick window. Reset on active-state change; skip if fields
  are unreadable.
- **Particles simulate at 30 Hz but are interpolated for rendering.**
  `ParticleSystemManager::update()` (`0x4CEA00`) returns immediately if
  `TheGameLogic->getFrame()` (`[TheGameLogic+0x3C]`) has not changed; it runs
  the 30 Hz particle step inside `W3DDisplay::draw` (before scene rendering).
  The simulation is left untouched (deterministic, vanilla speed). Hook
  `ParticleSystemManager::update`: before the original step insert every live
  particle's state into a hash table, then iterate the post-step list and
  build a compact `ParticleLive` array with prev/cur + `g_tickTimeMs`. The
  per-frame pass over that array blends the render-visible fields (position,
  size, angle, alpha, RGB); `HookDraw` applies the blend before `Display::draw`
  (non-update frames) and restores the current values after drawing. On the
  update frame the hook restores any prior blend before simulating, then
  patches immediately after the step (particles are rendered later in the same
  draw). Only systems with `m_particleType != 2` (DRAWABLE) are touched. New
  particles appear at their spawn state on their first frame.
  - **Trap: Particle memory-pool address reuse.** Particles are allocated from
    a pool, so within one simulation step a dying particle's address is often
    immediately reused by a newly emitted one. Matching survivors by pointer
    alone interpolated new particles from an unrelated old particle's
    position/color/size, producing obvious visual artifacts (stray streaks,
    warped/flickering explosion, fire and smoke particles). Match identity
    with `(m_system +0x128, m_personality +0x12C, m_createTimestamp +0x14C)`;
    if any differ (or the position jumps > 400 units), treat it as a new
    particle with `prev = cur` (no blend for that tick).
  - The pointer hash uses 16384 slots capped at 75% load (inserts stop past
    12288 entries, keeping misses O(1) and without the full-table scan); the
    live array holds up to 12288 particles.
- **Shell UI is already self-throttled.** `Shell::update()` runs window
  updates/animations at 30 Hz using `timeGetTime()`, and window transition
  animations (`ProcessAnimateWindow`) are time-based, so they are not affected
  by the client update rate. Scripted shell camera movement is covered by the
  `updateCameraMovements` throttle.
- **Loading screens** set `m_loadScreenRender` (`GlobalData+0x81D`). While
  loading, active mode is disabled (engine 30 FPS, vanilla limits, scroll
  factors restored, `Sync` receives the original clock, interpolation state
  reset). This avoids the initial-menu freeze that happens when the engine
  load loop is throttled.
- **Multiplayer**: when `TheNetwork` is non-null nothing is modified.
- **Replay camera option**: `TheGlobalData->m_saveCameraInReplay` (default
  false) makes `LookAtXlat` append a `MSG_SET_REPLAY_CAMERA` on every
  `MSG_FRAME_TICK`; at high update rates that means extra replay camera
  entries if the user enabled that option.
- **Other client effects:**
  - `W3DModelDraw::handleClientTurretPositioning()` reads the turret angle from
    logic (30 Hz) and is fine.
  - Camera shake is now kept at its vanilla 30 Hz cadence (see trap above).
  - Camera lock follow smoothing (`followFactor += 0.05` per `W3DView::update`,
    static at `0xA1C558`, plus per-call position/tether lerps) is still
    per-call and therefore converges faster at high FPS. Only affects
    scripted/cinematic camera locks; documented, not fixed.
  - Minor remaining per-frame items: `Drawable::draw` multiplies
    `m_secondMaterialPassOpacity` by `MATERIAL_PASS_OPACITY_FADE_SCALAR` per
    frame (stealth secondary-material fade finishes faster), and
    `W3DDisplay::draw` decrements `m_cinematicTextFrames` per frame (mission
    cinematic text display time is shorter). Visual impact is minimal.
  - `m_saveCameraInReplay` can still append extra replay camera messages per
    frame tick.
- **Mods and ShockWave (supported? no):** the project focuses on vanilla Zero
  Hour. ShockWave was tested (skirmish/combat) and rated 10/10 in that
  session, but mod support is not guaranteed: mods can change assets, scripts,
  behaviors and engine assumptions.
  - **ShockWave Chemical Suit/aura ring bug (fixed in v0.1.9-beta).** In the
    ShockWave test, yellow Nuke-General infantry with Chemical Suits showed
    orange ring-like ground decals moving erratically between units. Those
    rings are ShockWave aura decal objects (`ChinaChemSuitDecal`,
    `ShadowTexture = EXNukeSuit`, `KindOf = ... FS_FAKE`, `Scale = 50`,
    `ShadowSizeX/Y = 15`, `DeletionUpdate 30/30`) spawned at each affected
    unit's feet by `FireWeaponWhenDamagedBehavior` -> `ChinaChemDecalWeapon` ->
    `FireOCL = OCL_ChinaChemSuitDecal` (same pattern as `AmbulanceHealDecal`,
    `ECMTankJammerDecal`, `SpeakerTowerPropagandaDecal`, etc.). Because
    `Drawable::friend_bindToObject`/`changedTeam` treat `KINDOF_FS_FAKE`
    objects as terrain decals (`Drawable::setTerrainDecal(
    TERRAIN_DECAL_SHADOW_TEXTURE)` -> `W3DModelDraw::setTerrainDecal` ->
    `W3DProjectedShadowManager::addDecal(m_renderObject)`, rendered by
    `queueDecal` from `robj->Get_Transform()`), each decal follows its own
    short-lived Object/Drawable. With ShockWave installed, dozens/hundreds of
    these decal objects are destroyed and recreated every logic tick. The
    interpolation cache in `src/interp.cpp` was keyed only by `Object*`, and
    dead entries were never invalidated: when the object pool recycled an
    Object/Drawable address for a new decal at another unit, the cache treated
    it as the same object and blended from the dead decal's old transform to
    the new one (within `kMaxJump = 150`), so rings slid erratically between
    units. Fix: every `Entry` now stores the Drawable's unique `DrawableID`
    (`Drawable+0x8C`; layout from Drawable.h: `m_object` +0x88, `m_id` +0x8C,
    `m_nextDrawable` +0x90); `processObject` treats the slot as fresh
    (`prev = cur = mat`, no blend) when the cache entry was newly inserted,
    when `DrawableID` changed, or when the slot was not seen in the previous
    frame (`seenGen != g_gen - 1`). This is a generic interpolation-cache fix
    in the core, not a ShockWave-only module; it also protects other
    short-lived/recycled objects.
  - The earlier horde/nationalism/fanaticism decal analysis remains valid:
    those decals are attached to the unit's own Drawable and fade in
    `Drawable::updateDrawable`, which `GameClient::update` only runs when
    `m_frame` changes (`0x4A9F28`: static `0x9E5F14` vs `[GameClient+0xC]`,
    distinct from the `W3DDisplay::draw` static `0xA1AD3C` reset by
    `HookDraw`), so their timing is per logic tick.

### Laser beam interpolation (2026-12-31)

- **Laser beams** (`W3DLaserDraw::doDrawModule`, signature
  `55 8B EC 81 EC B4 00 00 00 A0 ? ? ? ? A8 01 53 56 8B F1 8B 5E 0C 57 8B 7E 08 89 75 C8 75 20`,
  reference VA `0x7BEA30`): `ParticleUplinkCannonUpdate::update` calls
  `LaserUpdate::initLaser` once per logic tick for the particle cannon orbital
  beam, and `LaserUpdate::clientUpdate` also only runs on tick frames, so
  `m_startPos` (+0x10), `m_endPos` (+0x1C) and `m_currentWidthScalar` (+0x48)
  step at 30 Hz while the line render object draws every frame. `HookLaserDraw`
  finds the `LaserUpdate` module through `Drawable+0xC4` (client update module
  list, vtable slot 2 module name key compared against the cached
  `NameKey("LaserUpdate")` at RVA `0x64A074`), caches prev/cur values keyed by
  `LaserUpdate*` + DrawableID (`Drawable+0x8C`) with a per-frame generation for
  recycled memory, blends them by tick alpha while calling the original (forcing
  `m_dirty` byte +0x30 so line points/width are recalculated), then restores the
  real values. Jumps >400 world units or width delta >0.5 snap. `m_selfDirty` is
  at `W3DLaserDraw+0x20`; drawable at `+0x0C`. UV scroll is already time-based
  via `WW3D::Sync`, which the mod scales to real time.

### What intentionally stays at 30 Hz (sanity checklist)

Things tied to the simulation or written as per-logic-frame state (they keep
the vanilla cadence, or follow the skirmish Game Speed setting; seeing them
step at high FPS is expected):

- `GameLogic::update` (weapons, movement, pathfinding, veterancy, upgrades,
  production, death/decay `SlowDeathBehavior`) — one tick per `1/logicHz`.
- `Drawable::updateDrawable` runs once per logic tick because
  `GameClient::update` skips the drawable loop while `m_frame` is unchanged:
  drawable fade in/out (`m_fadeMode`/`m_timeElapsedFade`), terrain decal fade
  (`m_decalOpacity`, including horde/nationalism/fanaticism, chem-suit and
  fake-building decals), hit flash (`m_flashCount`), tint/selection envelopes
  (`TintEnvelope::update`), `SwayClientUpdate` (flags/props breeze phase),
  `AnimatedParticleSysBoneClientUpdate`, `BeaconClientUpdate`, ambient sound
  checks.
- Particle simulation: `ParticleSystemManager::update` early-outs unless the
  logic frame changed (30 Hz step); rendering interpolates between steps.
- `InGameUI::update` (control bar/radar glow, layout slides, keyboard camera
  rotate/zoom, `updateFloatingText` which also self-guards on logic frame) —
  tick-gated; build placement ghost / radius cursor drawing stays per frame in
  `preDraw`.
- World animation (`updateAndDrawWorldAnimations`): `Anim2D` frame advance
  (`tryNextFrame` compares logic frames), expiry (`m_expireFrame`) and fade
  (`framesTillExpire`) are logic-frame based; only its Z-rise step runs per
  `preDraw` call and is time-scaled via the GlobalData field.
- `Keyboard::update` / `createStreamMessages` (key auto-repeat in
  `m_inputFrame`), `GameWindowTransitionsHandler::update` (transition frame
  counters), `InGameUI::update`'s frame-counted UI animations — tick-gated.
- `W3DTerrainVisual::update` (river UVs, water bump frame), tree
  toppling/sinking/push-aside (`updateTopplingTree` skipped on non-tick
  frames; motion fields snapshotted/restored) — tick cadence, with wind sway
  and shore wave time-scaling applied per frame.
- Scripted camera rotate/pitch/zoom frame counters (scaled on activation and
  advanced with real frame time via `TheW3DFrameLengthInMsec`), and camera
  shake (replays one 30 Hz step per logic tick).
- Text-entry caret blink counter (advances only on logic ticks).
- Leaving the game speed at 30 is what keeps all of the above deterministic
  and vanilla-paced; changing the skirmish Game Speed scales the logic tick and
  most time-scaled visual clocks by `logicHz / 30`.
- **GenTool 8.9 coexistence (not full feature support).** GenTool v8.9
  ships a protected 3.8 MB `d3d8.dll` proxy in the game folder (loaded when
  WW3D creates the D3D8 device). History and root cause:
  - When hooks were installed lazily on the first engine update,
    `MH_CreateHook`/`MH_EnableHook` failed with `MH_ERROR_MEMORY_PROTECT` (10)
    for `Display::draw`, `GameLogic::update` and `TerrainVisual::update`.
    Installing every hook at DLL load time (before GenTool loads) avoids that;
    essential-hook failure still disables active mode.
  - Black screen root cause (found with window screenshots + process memory
    probes): GenTool's `d3d8.dll` hooks `VirtualProtect` and
    `ntdll!NtProtectVirtualMemory` in-process (hook targets at image
    `+0x1BE740` / `+0x1BE7D0` in v8.9) and rejects protection changes on the
    `Game.dat` image once initialized (`VirtualProtect` fails with error 87,
    `NtProtectVirtualMemory` returns `0xC0000045`). It also runs an
    incremental code-integrity check on a worker thread: it compares the
    `Game.dat` image range `[0x400000, 0x943000)` (PE headers + `.text`)
    against an XOR-0xAA encoded snapshot in its heap (`~0x543000` bytes),
    advancing ~350 bytes per worker callback. If any live byte differs from
    `snapshot ^ 0xAA`, it sets the mismatch flag and the game goes black once
    the scan reaches it (~10-30 s after the code patch). The check structure
    in the GenTool module (v8.9: module `+0x24B128`) has `+0x20` range start,
    `+0x24` range end, `+0x34` expected buffer, `+0x38` expected buffer end,
    `+0x40` scan step `0x55730`, `+0x44` mismatch flag. Pre-modifying both
    disk and memory (same bytes) passed its check; modifying only memory
    failed, confirming the snapshot is the integrity reference.
  - Fix in `src/hooks.cpp`: every successful MinHook target is recorded
    (`g_hookTargets`). `syncGenToolIntegrity()` runs at the start of
    `HookEngineUpdate`: it polls for a `d3d8.dll` module inside the game
    folder via Toolhelp32, scans its committed memory for the check structure
    (fields matching `start == g_base`, `end - start == expectedEnd -
    expectedBase`, readable expected buffer), logs `GenTool d3d8.dll @ 0x...:
    code integrity snapshot sync active (N hook sites)`, and every ~10 ms
    writes `expected[off] = live_byte ^ 0xAA` for ±8 bytes around each hook
    target (and clears the mismatch flag). The check then passes on every
    pass while GenTool's overlay/menu/FPS counter keep working. If the
    structure is not found (another GenTool build), it logs a warning once.
  - MinHook's `VirtualProtect` calls go through `FpsUnlockVirtualProtect`
    (see the small change in `vendor/minhook/src/hook.c`), which falls back to
    a raw `NtProtectVirtualMemory` syscall (syscall number parsed from the
    on-disk WOW64 `ntdll.dll`, WOW64 service-call target read from an
    unhooked in-memory `Nt*` stub) if a protection hook blocks the write.
  - GenTool FPS behavior: while the game is in `-win` and its window is not
    in the foreground, GenTool caps it to ~30 updates/s (log note: another
    limiter is active); focusing the game window lets it run at the mod's
    target (240 updates/s in menus, ~125-170 in the 4K shell map). GenTool's
    own "FPS Limit" option in its Insert menu is a cap, not a speed-up — set
    it high/disabled if desired. GenTool's `d3d8.dll` is separate from our
    `dinput8.dll` connector; both load independently.
  - GenTool 8.9 on the 2025 Steam/EA build runs in reduced feature mode
    (executable is 1.05, GenTool only fully supports 1.04). GenTool is
    therefore not required by this mod; its window position presets (for
    example TOP used as borderless fullscreen with `-win`) still work in
    reduced mode, so `v0.1.7-beta` deliberately skips its own borderless
    restyle when GenTool's `d3d8.dll` is present.

### GenTool-lite features added in v0.1.7-beta

Goal: keep the mod standalone and recover only the basic GenTool functions
needed with the current build (camera zoom-out for single-player/skirmish/
replays, borderless fullscreen for `-win`, cursor lock); multiplayer stays
vanilla and GenTool coexistence remains the only GenTool goal.

- **Camera zoom-out (runtime memory override, no game data files touched).**
  GlobalData INI parse table entries (`.rdata` near `0x9447E0`) give:
  `CameraPitch=+0x16C`, `CameraYaw=+0x170`, `CameraHeight=+0x174`,
  `MaxCameraHeight=+0x178`, `MinCameraHeight=+0x17C`,
  `DrawEntireTerrain=+0x3F` (bool; default false), `EnforceMaxCameraHeight=
  +0x7E8` (observed 0 in the current GameData.ini), plus the known scroll
  fields (`+0x7D8..+0x7E4`).
  - `W3DDisplay::m_viewList` pointer (`Display+0x18`, `currentView()`) points
    to the `W3DView` base; `W3DView::update`'s `this` is `view + 0x7C`
    (`View::updateView=0x76D020` does `mov eax,[ecx+0x7C]; add ecx,0x7C; jmp
    [eax+0x10]`).
  - Cached camera limits live in the view base: `view+0x38` max camera height
    (copied from `GlobalData->MaxCameraHeight` at View init,
    `0x44DAA0`; also scaled from `GlobalData->MaxCameraHeight` in the vtable
    method `0x76E950`), `view+0x3C` min camera height, `view+0x40` current
    zoom factor, `view+0x44` target camera height (clamped to
    `[min,max]` by vtable method `0x76E980`), `view+0x478` base camera height
    (computed from `GlobalData->CameraHeight` in `0x76F730`). Runtime memory
    probe confirmed `view+0x38` tracks the applied limit and the mouse wheel
    clamps `view+0x44` to it.
  - Implementation (`saveCameraValues`, `updateCameraHeight`,
    `applyCameraToView`, `restoreCameraHeight` in `src/hooks.cpp`): on active
    state save vanilla `GlobalData+0x178`/`+0x3F` and view max (scale factor
    `viewMax/globalMax`, normally 1), write `MaxCameraHeight = [camera]
    MaxCameraHeight` (default 450 since v0.1.8-beta; 600 in v0.1.7-beta) and `DrawEntireTerrain = 1` (if
    `DrawEntireTerrain=1`, default), and mirror
    `view+0x38 = MaxCameraHeight * scale` before every `W3DView::update` call so
    the game's own zoom input (mouse wheel) respects the new maximum. All values
    are restored when active state ends (loading screens, menu transitions,
    multiplayer). `MaxCameraHeight=0` disables the override; values below 310
    are clamped to 310. Logs `camera: MaxCameraHeight 310.0 -> 450,
    DrawEntireTerrain=1 (view limit scaled)`.
  - Not implemented (out of scope for now): GenTool camera pitch/rotation
    hotkeys, adjustable scroll-speed setting, replay controls/observer,
    screenshots, brightness, online/anti-cheat.
- **Borderless fullscreen + cursor lock (`windowFeatureThread`,
  `applyBorderless`, `updateCursorLock` in `src/hooks.cpp`).**
  - Started at the end of a successful `installHooks` when `[window]
    Borderless` or `CursorLock` is enabled. Only acts when the game was
    launched with `-win` (token check on `GetCommandLineA`); logs
    `window: -win not detected; borderless/cursor lock skipped` otherwise.
  - Finds the game's visible top-level window for the current PID (largest
    area, class `Game Window`) via `EnumWindows`. If GenTool `d3d8.dll` exists
    in the game folder (or a `d3d8.dll` module from the game folder is loaded;
    `genToolDllInGameDir`/`findGenToolModule`), logs `GenTool d3d8.dll present;
    borderless skipped (GenTool handles window position)` and does not touch
    the window style; cursor lock still applies. Otherwise removes
    caption/frame styles (`WS_POPUP|WS_VISIBLE`) and calls `SetWindowPos` to the
    monitor's full bounds (`GetMonitorInfo`); re-applies if a caption style is
    restored (e.g. options resolution change). Logs `window: borderless
    fullscreen applied (hwnd=..., monitor=..., client=...)`. In a 4K monitor at
    200% DPI scaling the game process sees 3840x2160 and the borderless popup
    fills it; `-win` still comes from the game itself.
  - Cursor lock calls `ClipCursor` with the client rect mapped to screen
    coordinates while the game window is the foreground root window (and not
    minimized), and `ClipCursor(nullptr)` when focus is lost. This complements
    GenTool (which may manage mouse capture itself) and prevents the pointer
    from leaving on multi-monitor setups.
  - Note: `user32.lib` is linked via `#pragma comment(lib, "user32.lib")` in
    `src/hooks.cpp` (the build script did not link it before).
- **GenTool snapshot sync untouched:** the new features use no new MinHook
  targets (only writes to heap/GlobalData/view fields and Win32 window calls),
  so `g_hookTargets`/GenTool integrity snapshot sync and the raw
  `NtProtectVirtualMemory` fallback continue to work unchanged. Runtime data
  writes are outside GenTool's checked `.text` snapshot range
  `[0x400000, 0x943000)`.

## 6. Verification notes

- `fps-unlock.log` (next to the core `fps-unlock.dll`) prints every 2 s:
  `loop: updates/s, logic ticks/s, draws/s, active, animMs, paused, interp=tracked/blended, parts=tracked/blended, rate`.
  Expected active values without another limiter: ~230-240 updates/s (the
  shell map with ~445 objects can dip to ~190 at 4K), 30.0 logic ticks/s, same
  draws/s, `animMs` advancing in real time, `interp` hundreds tracked / dozens
  to ~120 blended in the shell map. `parts` shows live particle count and how
  many were blended on the last frame (0/0 in the shell map if it has no
  particle effects).
- The release build has no `-nologo`; the intro movies play for roughly two
  minutes before the shell map loads (loading happens synchronously and shows
  up as a multi-second hitch in the log). Plan test runs accordingly.
- With GenTool 8.9's `d3d8.dll` present, the log shows `GenTool d3d8.dll @
  0x...: code integrity snapshot sync active (20 hook sites)` and the game
  renders normally across GenTool's periodic integrity scans. If the windowed
  game is not foreground, GenTool caps it to ~30 updates/s and the note
  `another limiter is active` appears; once focused it reaches 240 updates/s
  in menus and ~125-170 in the 4K shell map (Steam FPS overlay shows the live
  FPS).
- `scripts/test.ps1` runs a 32-bit host from `bin/connectors` that loads both
  `dinput8.dll` and `winmm.dll` (the connectors load `bin/fps-unlock.dll` via
  the parent-folder fallback and verify `DirectInput8Create`/`timeGetTime`).
  Outside `Game.dat` the signature scan fails and the core logs it and leaves
  the process untouched (safe degradation check).
- Connector smoke test in-game: both `dinput8.dll` and `winmm.dll` were
  verified to load the core and reach 240 updates/s with 30.0 logic ticks/s
  during the intro movie. `winmm.dll` must export all 192 named system
  exports; an incomplete WinMM proxy fails process start with
  `0xC0000139` (`STATUS_ENTRYPOINT_NOT_FOUND`) because `mss32.dll`/`binkw32.dll`
  import WinMM functions too.
- Sound/visual checks must be done in-game: verify unit movement smoothness,
  skirmish camera scroll/rotation/zoom, menu camera speed, shore waves, river
  water animation, building placement ghost following the mouse.
- `v0.1.4-beta` vanilla smoke test (Steam `Game.dat`, ShockWave removed from
  the game folder): all hooks including `W3DView::update @ 0x76d030` installed,
  `levelGainZRise=15.00` logged on activation, `gameSpeed: engineFps=30`,
  240 updates/s / 30.0 logic ticks/s in the menu, ~150-190 updates/s with
  30 logic ticks/s in the 4K shell map (state/particle interpolation active,
  `interp=354/63`, `parts=1726/1647`), no crash. A skirmish session at Game
  Speed 25 was also observed in the log (25.0 logic ticks/s at 240 updates/s).
- `v0.1.5-beta` fix: health bar / HUD icon anchoring now uses the blended
  cached positions (see trap above). Vanilla smoke test of this build: all
  hooks installed, 240 updates/s / 30.0 logic ticks/s in the menu, ~155-196
  updates/s with 30.0 logic ticks/s in the 4K shell map (`interp=354/63`,
  `parts=1697/1615`), no crash. Visual confirmation on fast-moving units is
  pending user retest.
- ShockWave test (earlier build, mod since removed): skirmish/combat ran
  fluently; playability rated 10/10 by the tester, with some custom unit
  ground ring decals showing fast alternate/merge visuals (see mods note
  above). Mod support is not guaranteed.
- `v0.1.6-beta` GenTool 8.9 test (Steam `Game.dat`, GenTool `d3d8.dll`
  enabled, `-win`): sync hook line logged with 20 hook sites; 96 s screenshot
  series stayed visible through multiple integrity scan passes (only a normal
  map-loading dark frame), 240 updates/s / 30.0 logic ticks/s in menu and
  135-156 updates/s + 30.0 ticks/s in the 4K shell map; 2+ min live session
  with GenTool menu opened (`Insert`) rendered correctly at 127-157 FPS shell
  (Steam overlay: 240 in menus), 30.0 logic ticks/s, no blackouts. Without
  GenTool (`d3d8.dll` renamed): 240.0 updates/s / 30.0 logic ticks/s and no
  sync log line.
- `v0.1.7-beta` tests (Steam `Game.dat`, `-win`, default INI values):
  - With GenTool 8.9 `d3d8.dll` enabled: log shows `GenTool d3d8.dll @ 0x...:
    code integrity snapshot sync active (20 hook sites)`, `window: GenTool
    d3d8.dll present; borderless skipped (GenTool handles window position)`,
    `camera: MaxCameraHeight 310.0 -> 600, DrawEntireTerrain=1 (view limit
    scaled)`. Shell and skirmish stayed visible across multiple GenTool scan
    passes (>90 s, screenshots full brightness), 240 updates/s in focused
    skirmish with 30.0 ticks/s. Runtime probe: `GlobalData MaxCameraHeight=600`,
    `DrawEntireTerrain=1`, `view maxH=600`, `view target=600`; mouse wheel up
    lowered target (600 -> 480) and wheel down raised zoom/clamped at 600, so
    the game's zoom input respects the raised maximum. GenTool's own window
    preset/title bar remained untouched.
  - Without GenTool (`d3d8.dll` renamed off): log shows `window: game window
    found ... class=Game Window`, `window: borderless fullscreen applied
    (monitor=3840x2160 at 0,0 client=3840x2160)`; window style became
    `WS_POPUP|WS_VISIBLE|WS_CLIPSIBLINGS` with rect covering the full monitor
    (no title bar/taskbar in desktop screenshot) and client size = monitor; no
    GenTool sync log line. Menu clicks, skirmish load and zoom-out worked,
    Steam FPS overlay showed 240 FPS, 30.0 logic ticks/s, `view maxH/target =
    600`, `clipcursor` equal to the window client rect while foreground.
- `v0.1.8-beta` default changes: compiled defaults and `fps-unlock.ini.example`
  now use `TargetFps=60` (was 240) and `MaxCameraHeight=450` (was 600). Tested
  with no `fps-unlock.ini`:
  - GenTool disabled (`d3d8.dll.disabled`, as left by the user): log shows
    `config: TargetFps=60 ... MaxCameraHeight=450 ...`, `window: borderless
    fullscreen applied` (no GenTool line), `camera: MaxCameraHeight 310.0 ->
    450, DrawEntireTerrain=1`, 60.0 updates/s with 30.0 logic ticks/s, and
    probe showed `view maxH=450`, `view target≈449.4`.
  - GenTool d3d8.dll temporarily present: `GenTool d3d8.dll ... code integrity
    snapshot sync active (20 hook sites)`, `borderless skipped`, `camera:
    MaxCameraHeight 310.0 -> 450`, 60.0 updates/s with 30.0 logic ticks/s; the
    temporary copy was removed afterwards (user's `d3d8.dll.disabled` intact).
- `v0.1.9-beta` interpolation-cache fix tested in ShockWave (activated by the
  launcher's `.gib`->`.big` mapping, loaded save with China Nuke General
  infantry + Chemical Suits): 60.0 updates/s, 30.0 logic ticks/s, interp
  tracked ~2012 drawables, orange `EXNukeSuit` rings stayed centered under the
  infantry's feet (desktop screenshots) instead of sliding between units;
  vanilla smoke tests after the change remained 60 FPS / 30 ticks. All
  ShockWave mapping files were restored afterwards.
- `v0.1.10-beta` hot-path cleanup (no behavior change): `interp::processObject`
  no longer calls `VirtualQuery` per drawable (`readable` for the transform and
  DrawableID); `HookAdjustTransform` reads the drawable/object pointers
  directly and skips the construction cache when `m_constructionPercent < 0`
  (CONSTRUCTION_COMPLETE = -1.0f for every normal/finished object; only
  objects actually under construction 0..100 use the cache);
  `readGlobal`/fixed-global frame writes in HookDraw/HookEngineUpdate/
  HookViewUpdate no longer call `VirtualQuery`. Vanilla in-game smoke test with
  the user's INI (`TargetFps=240`, `MaxCameraHeight=450`): 239.5-240 updates/s,
  30.0 logic ticks/s, no errors.

## 7. Porting recipe to another SAGE game

1. Identify the real game executable and a DLL it imports unconditionally
   (proxy) or another injection vector; add `.asi` loading for mod
   compatibility.
2. Find `GameEngine::execute`/`update` (debug strings or loop shape), hook the
   update loop by signature, locate the singletons (`TheGameClient`,
   `TheGameLogic`, `TheDisplay`, `TheGlobalData`) from the disassembly.
3. Hook `Sync` (or whatever sets the render clock) and feed a real-time clock.
4. Find the engine/main draw path; disable internal FPS limiters during the
   call; keep the logic tick at its original rate with an accumulator; run the
   client/input at render rate and compensate any per-message/per-call speeds
   (scroll factors, fixed timesteps).
5. Interpolate render transforms by walking the client drawable list and
   temporarily blending the object matrices between ticks (restore after draw).
6. Search the source for constants like `1.0f/30.0f`, `frameRate`,
   `timeGetTime`, `TheW3DFrameLengthInMsec` and per-update `++`/`+=` counters
   in rendering code; each one is a potential 30 Hz assumption that breaks at
   high FPS.
