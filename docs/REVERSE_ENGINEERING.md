# Reverse engineering notes

This document explains how the mod works, where every offset/conclusion came
from, and the traps found along the way, so the same approach can be ported to
another SAGE game (or another build of Zero Hour).

Everything below was derived from the **Steam 2025 `Game.dat`** (32-bit, image
base `0x400000`, SHA256 `420FBA1D...83EA1`) plus the public GPLv3 source of
Zero Hour (`vendor/zh-src`, used only as reading material).

## 1. Target executable and injection

- `Generals.exe` is only the Steam launcher (`patch.cpp`). The game is
  `Game.dat` (6.5 MB).
- `Game.dat` imports **only** `DirectInput8Create` from `DINPUT8.dll`.
  Therefore a proxy `dinput8.dll` placed next to it is loaded automatically.
  The proxy forwards the export to the system `dinput8.dll` and also loads
  `*.asi` plugins from the game folder (so existing mods keep working).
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

Useful scripts:

- `scripts/disasm_at.py`, `scripts/func_disasm.py`: linear / recursive disassembly.
- `scripts/func_candidates.py`, `scripts/find_draw_candidate.py`: find function starts by calls/padding and filter by instruction pattern.
- `scripts/string_xrefs.py`: find debug strings and their code references.
- `scripts/vtable_find.py`: given a method VA, dump the vtable around its slot.
- `scripts/dump_gd_table.py`: dump GlobalData INI table entries with offsets.

## 4. High-FPS architecture implemented

Active mode is `single player/shell && !loading && DecoupleLogic=1`
(multiplayer untouched).

1. **Logic stays at 30 Hz.** `HookEngineUpdate` accumulates real time and sets
   `g_tickThisUpdate` once per `1/LogicHz`. `HookLogicUpdate` only forwards to
   `GameLogic::update` on those iterations.
2. **The client runs every rendered frame.** `GameClient::update` runs at
   render rate so mouse updates, the building placement ghost, camera drag and
   UI message handling are smooth. It also appends one `MSG_FRAME_TICK` per
   call; see scroll compensation below.
3. **Render pacing.** The engine limiter computes `limit = (DWORD)(1000/fps - 1)`
   milliseconds (integer ms, with `timeGetTime` resolution), so `TargetFps=240`
   gave ~328 FPS (3 ms period). In active mode `m_maxFPS` (`GameEngine+0x8`) is
   set to 1000 (limiter disabled) and pacing is done with
   `QueryPerformanceCounter` at the end of `HookEngineUpdate`.
4. **Draw limiter bypassed.** In `HookDraw` (`W3DDisplay::draw`) the
   `m_useFpsLimit` byte is cleared for the duration of the call and the
   `lastFrame` static (`0xA1AD3C`) is set to `0xFFFFFFFF` so `freezeTime` is
   false and the sub-frame spin loop never blocks logic.
5. **Animation clock.** `HookSync` receives the draw's `syncTime` argument but
   passes a QPC-based millisecond clock instead (`g_animTimeMs`), frozen while
   `GameLogic::isGamePaused()` is true. W3D animations therefore advance every
   rendered frame at real-time speed.
6. **Transform interpolation (`src/interp.cpp`).** On every draw the drawable
   list is walked; per object the matrix at `Object+8` is compared with the
   stored current matrix. When it changes (a logic tick), `prev=cur`, `cur=new`,
   `changeMs=tickTime`. The matrix written for rendering is
   `blend(prev, cur, alpha)` with `alpha=(now-tickTime)/step` (clamped 0..1):
   translation lerp on indices 3/7/11 plus rotation quaternion nlerp
   (shortest path). After the draw the real `cur` matrix is restored. Jumps
   over 150 world units are treated as teleports and snap. Duplicate objects
   in one frame are skipped by generation.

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
- **`TheW3DFrameLengthInMsec` is a trap for scripted cameras.**
  `W3DView` camera commands compute `numFrames = milliseconds /
  TheW3DFrameLengthInMsec` when the command starts, and rotate/pitch/zoom
  advance `curFrame++` per update call; waypoint paths add
  `TheW3DFrameLengthInMsec` per call. Feeding the real frame delta (4 ms at
  240 FPS) makes commands created during loading (where frameLength was 33)
  play 8x too fast, and makes timing depend on the frame rate. Fix: keep
  `TheW3DFrameLengthInMsec = 33` and call `W3DView::updateCameraMovements`
  once per logic tick. Interactive controls (`scrollBy`, `setAngle`,
  `setPitch`, `zoom`) call `setCameraTransform()` immediately and remain
  smooth. Do **not** throttle `Display::updateViews`/`W3DView::update`: it
  also draws all drawables.
- **`MSG_FRAME_TICK` drives camera scrolling.** `LookAtXlat` applies one scroll
  offset per `MSG_FRAME_TICK`, computed from global scroll speed factors. With
  the client running at render rate there are `rate` messages per second; the
  factors are scaled by `logicHz / measuredRate` (EMA of measured engine
  updates/s) so scroll speed matches 30 Hz while being applied every frame.
  `m_scrollAmountCutoff` is scaled by the same factor because `W3DView::update`
  compares the stored scroll amount length against it to decide terrain-follow
  zoom adjustments.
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
- **Particles are logic-frame gated.** `ParticleSystemManager::update()` returns
  immediately if `TheGameLogic->getFrame()` has not changed, so explosion dirt
  and particle effects simulate at 30 Hz. This is a known limitation (not
  fixed; would need a separate time-scaled particle update).
- **Keyboard auto-repeat** is counted with `Keyboard::m_inputFrame++` per
  `Keyboard::UPDATE()`, so holding a key repeats faster while the client runs
  at render rate. Known limitation.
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

## 6. Verification notes

- `zh-60fps.log` (next to the exe) prints every 2 s:
  `loop: updates/s, logic ticks/s, draws/s, active, animMs, paused, interp=tracked/blended, rate`.
  Expected active values: ~240 updates/s, 30.0 logic ticks/s, same draws/s,
  `animMs` advancing in real time, `interp` hundreds tracked / dozens blended
  in the shell map.
- The game can be launched with `-win -nologo` to skip the intro movies in
  test runs; the shell map still takes ~25-30 s to load.
- `scripts/test.ps1` runs a 32-bit host that loads `bin/dinput8.dll` outside
  the game; the signature scan fails and the DLL logs it and leaves the process
  untouched (safe degradation check).
- Sound/visual checks must be done in-game: verify unit movement smoothness,
  skirmish camera scroll/rotation/zoom, menu camera speed, shore waves, river
  water animation, building placement ghost following the mouse.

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
