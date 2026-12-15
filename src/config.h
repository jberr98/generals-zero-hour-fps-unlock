#pragma once

#include <cstdint>

namespace cfg {

// Render FPS cap. Vanilla runs at 30.
constexpr int kTargetFps = 240;

// Simulation ticks per second: NEVER change this; the game is deterministic at 30.
constexpr int kLogicHz = 30;

// Addresses as RVAs from the Game.dat base (preferred base 0x400000, no ASLR).
// Taken from analysis of the Steam Game.dat and validated against its code.
constexpr uintptr_t kTheGameLogic  = 0x639B0C; // 0xA39B0C - 0x400000
constexpr uintptr_t kTheGameClient = 0x639B18;
constexpr uintptr_t kTheNetwork    = 0x63984C;
constexpr uintptr_t kTheDisplay    = 0x6385E8;
constexpr uintptr_t kTheGlobalData = 0x6381BC;
constexpr uintptr_t kTheTerrainVisual = 0x63A1A4;      // 0xA3A1A4 - 0x400000
constexpr uintptr_t kWaterTransparency = 0x63CFE8;     // OVERRIDE<WaterTransparencySetting>

// GlobalData fields (confirmed in GameEngine::execute / W3DDisplay::draw and
// the GlobalData INI parse table).
constexpr int kUseFpsLimitOffset = 0x14;
constexpr int kLoadScreenRenderOffset = 0x81D;
constexpr int kSoftWaterEdgeOffset = 0x74;             // m_showSoftWaterEdge
constexpr int kHorizontalScrollSpeedFactorOffset = 0x7D8;
constexpr int kVerticalScrollSpeedFactorOffset = 0x7DC;
constexpr int kScrollAmountCutoffOffset = 0x7E0;

// WaterTracksRenderSystem / WaterTracksObj fields (from W3DWaterTracks::flush).
constexpr int kWaterTracksHeadOffset = 0x10;           // m_usedModules
constexpr int kWaterTrackNextOffset = 0xB0;            // m_nextSystem
constexpr int kWaterTrackElapsedOffset = 0x74;         // m_elapsedMs
constexpr int kWaterTransparencyDepthOffset = 0xC;     // m_transparentWaterDepth

// GameEngine::m_maxFPS (seen in the FPS limiter inside GameEngine::execute).
constexpr int kMaxFpsOffset = 0x8;

// Render statics (W3DDisplay::draw).
constexpr uintptr_t kLastFrame         = 0x61AD3C; // static lastFrame
constexpr uintptr_t kFrameLengthInMsec = 0x61C554; // TheW3DFrameLengthInMsec

// GameLogic::isGamePaused(void) const (direct call in GameEngine::update).
constexpr uintptr_t kGameLogicIsPaused = 0xA4590;

// GameLogic::m_gameMode (read in GameLogic::update; see GameLogic.h enum).
constexpr int kGameModeOffset = 0x94;
constexpr int kGameModeShell = 4;
constexpr int kGameModeNone = 6;

// Vanilla value of TheW3DFrameLengthInMsec (1000/30).
constexpr int kVanillaFrameLengthMs = 33;

} // namespace cfg
