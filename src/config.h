#pragma once

#include <cstdint>

namespace cfg {

// Default render FPS cap. Vanilla runs at 30; raise via TargetFps in the INI.
constexpr int kTargetFps = 60;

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
constexpr uintptr_t kTheParticleSystemManager = 0x639CCC; // 0xA39CCC

// ParticleSystemManager / ParticleSystem / Particle fields (from
// ParticleSystemManager::update and W3DParticleSystemManager::doParticles).
constexpr int kParticleSystemListHeadOffset = 0x80;    // std::list sentinel pointer
constexpr int kParticleLastLogicFrameOffset = 0x94;
constexpr int kParticleSystemTypeOffset = 0x10;        // ParticleSystemInfo::m_particleType
constexpr int kParticleSystemFirstOffset = 0x25C;      // m_systemParticlesHead
constexpr int kParticlePosXOffset = 0x14;
constexpr int kParticleAngleOffset = 0x30;
constexpr int kParticleSizeOffset = 0x40;
constexpr int kParticleNextOffset = 0x118;             // m_systemNext
constexpr int kParticleSystemPtrOffset = 0x128;        // m_system
constexpr int kParticlePersonalityOffset = 0x12C;      // m_personality
constexpr int kParticleCreateTimeOffset = 0x14C;       // m_createTimestamp
constexpr int kParticleAlphaOffset = 0x150;
constexpr int kParticleColorOffset = 0x15C;            // RGBColor (3 floats)

// W3DModelDraw / Object offsets (from W3DModelDraw::adjustTransformMtx and
// doDrawModule disassemblies).
constexpr int kModelDrawDrawableOffset = 0x0C;
constexpr int kObjectConstructionPercentOffset = 0x19C;
constexpr int kLogicFrameOffset = 0x3C;

// GlobalData fields (confirmed in GameEngine::execute / W3DDisplay::draw and
// the GlobalData INI parse table).
constexpr int kUseFpsLimitOffset = 0x14;
constexpr int kLoadScreenRenderOffset = 0x81D;
constexpr int kSoftWaterEdgeOffset = 0x74;             // m_showSoftWaterEdge
constexpr int kHorizontalScrollSpeedFactorOffset = 0x7D8;
constexpr int kVerticalScrollSpeedFactorOffset = 0x7DC;
constexpr int kScrollAmountCutoffOffset = 0x7E0;
constexpr int kCameraAdjustSpeedOffset = 0x7E4;        // m_cameraAdjustSpeed
constexpr int kDrawEntireTerrainOffset = 0x3F;         // m_drawEntireTerrain
constexpr int kCameraHeightOffset = 0x174;             // m_cameraHeight
constexpr int kMaxCameraHeightOffset = 0x178;          // m_maxCameraHeight
constexpr int kMinCameraHeightOffset = 0x17C;          // m_minCameraHeight

// View base fields (currentView(); W3DView::update this = view + 0x7C).
constexpr int kViewMaxCameraHeightOffset = 0x38;
constexpr int kViewMinCameraHeightOffset = 0x3C;
constexpr int kViewUpdateSelfOffset = 0x7C;
// Promotion world animation rise: GlobalData INI table entry
// "LevelGainAnimationZRise" at VA 0x9449C0 holds this offset.
constexpr int kLevelGainAnimationZRiseOffset = 0x1F4;  // m_levelGainAnimationZRisePerSecond

// W3DView cached copies (view instance from Display::m_viewList at Display+0x18).
constexpr int kViewScrollAmountCutoffOffset = 0x490;   // m_scrollAmountCutoff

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

// Text-entry caret blink counter (static Byte drawCnt in W3DTextEntry.cpp,
// incremented once per drawTextEntryText call; blink toggles every 8 calls).
constexpr uintptr_t kTextEntryBlinkCounter = 0x64A198;

// GameLogic::isGamePaused(void) const (direct call in GameEngine::update).
constexpr uintptr_t kGameLogicIsPaused = 0xA4590;

// GameLogic::m_gameMode (read in GameLogic::update; see GameLogic.h enum).
constexpr int kGameModeOffset = 0x94;
constexpr int kGameModeShell = 4;
constexpr int kGameModeNone = 6;

// Vanilla value of TheW3DFrameLengthInMsec (1000/30).
constexpr int kVanillaFrameLengthMs = 33;

} // namespace cfg
