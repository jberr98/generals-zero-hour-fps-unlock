#include "hooks.h"

#include <windows.h>
#include <MinHook.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "config.h"
#include "interp.h"
#include "log.h"
#include "sigscan.h"

namespace {

struct Options
{
	int targetFps = cfg::kTargetFps;
	int logicHz = cfg::kLogicHz;
	bool decoupleLogic = true;
	bool animationClock = true;
	bool unlockDraw = true;
};

Options g_opt;

void loadOptions()
{
	char exe[MAX_PATH] = {0};
	GetModuleFileNameA(nullptr, exe, MAX_PATH);
	char* slash = strrchr(exe, '\\');
	if (slash)
		*slash = 0;

	char ini[MAX_PATH];
	_snprintf(ini, MAX_PATH, "%s\\zh-60fps.ini", exe);

	g_opt.targetFps = GetPrivateProfileIntA("fps", "TargetFps", cfg::kTargetFps, ini);
	g_opt.logicHz = GetPrivateProfileIntA("fps", "LogicHz", cfg::kLogicHz, ini);
	g_opt.decoupleLogic = GetPrivateProfileIntA("fps", "DecoupleLogic", 1, ini) != 0;
	g_opt.animationClock = GetPrivateProfileIntA("fps", "AnimationClock", 1, ini) != 0;
	g_opt.unlockDraw = GetPrivateProfileIntA("fps", "UnlockDraw", 1, ini) != 0;

	if (g_opt.targetFps < 30) g_opt.targetFps = 30;
	if (g_opt.targetFps > 1000) g_opt.targetFps = 1000;
	if (g_opt.logicHz < 1) g_opt.logicHz = 1;
	if (g_opt.logicHz > 240) g_opt.logicHz = 240;
}

// GameEngine::update: prologue + subsystem calls. Operands that change between
// builds (global addresses and relative calls) are wildcarded.
const char* kEngineUpdateSig =
	"A1 ? ? ? ? 8B 50 04 8D 48 04 FF 52 10 8B 0D ? ? ? ? 8B 01 FF 50 10 "
	"8B 0D ? ? ? ? 8B 11 FF 52 10 8B 0D ? ? ? ? E8 ? ? ? ? 8B 0D ? ? ? ? 85 C9 74 05";

// WW3D::Sync(unsigned int): its only caller is W3DDisplay::draw.
const char* kWw3dSyncSig =
	"A1 ? ? ? ? 8B 4C 24 04 A3 ? ? ? ? 89 0D ? ? ? ? C3";

// WaterTracksRenderSystem::flush(RenderInfoClass&): shore wave tracks. The
// compiler inlined WaterTracksObj::update() inside it as a fixed +33 ms add
// per call, which runs 8x too fast when rendering at 240 FPS.
const char* kWaterTracksFlushSig =
	"55 8B EC 81 EC 8C 00 00 00 A1 ? ? ? ? 53 56 57 8B F9 8A 48 74 84 C9 0F 84";

// W3DView::updateCameraMovements(): advances scripted camera movements
// (rotate/pitch/zoom count frames, waypoint paths add TheW3DFrameLengthInMsec).
const char* kViewCameraUpdateSig =
	"56 8B F1 8A 8E 34 01 00 00 32 C0 84 C9 74 09 8B CE E8 ? ? ? ? B0 01 "
	"8A 8E 10 01 00 00 84 C9 74 09";

using FnThiscall = void(__fastcall*)(void* self, void* edx);

uintptr_t g_base = 0;
size_t g_imageSize = 0;

FnThiscall g_origEngineUpdate = nullptr;
FnThiscall g_origLogicUpdate = nullptr;
FnThiscall g_origDraw = nullptr;
FnThiscall g_origTerrainVisualUpdate = nullptr;
bool g_logicHooked = false;
bool g_displayHooked = false;
bool g_terrainVisualHooked = false;

// WaterTracksRenderSystem::flush(this, edx dummy, rinfo on stack).
using WaterFlushFn = void(__fastcall*)(void* self, void* edx, void* rinfo);
WaterFlushFn g_origWaterFlush = nullptr;
bool g_waterFlushHooked = false;
double g_waveAccum = 0.0;
double g_waveLastMs = 0.0;
bool g_waveClockValid = false;

// W3DView::updateCameraMovements returns Bool (AL only!).
using ViewCameraFn = unsigned char(__fastcall*)(void* self, void* edx);
ViewCameraFn g_origViewCameraUpdate = nullptr;
bool g_viewCameraHooked = false;
int g_lastLoadScreen = -1;
int g_lastFpsLimit = -1;

using SyncFn = void(__cdecl*)(unsigned int);
SyncFn g_origSync = nullptr;
double g_animTimeMs = 0.0;
LARGE_INTEGER g_lastSyncReal = {};
bool g_syncClockValid = false;
uint64_t g_syncCalls = 0;

LARGE_INTEGER g_qpcFreq = {};
bool g_clockValid = false;
double g_accumSec = 0.0;
bool g_tickThisUpdate = true;
double g_lastUpdateMs = 0.0;
double g_tickTimeMs = 0.0;
bool g_tickClockValid = false;
double g_nextFrameMs = 0.0;
bool g_paceValid = false;
int g_dbgPaused = -1;
int g_activeState = -1;

// Camera scroll smoothing: vanilla GlobalData values plus a measured update
// rate. One MSG_FRAME_TICK is processed per engine iteration and the scroll
// factors are scaled so the total scroll speed matches the 30 Hz original.
bool g_scrollSaved = false;
float g_vanillaHScroll = 1.0f;
float g_vanillaVScroll = 1.0f;
float g_vanillaScrollCutoff = 10.0f;
double g_measuredRate = 0.0;
uint64_t g_rateCount = 0;
DWORD g_rateWindowStart = 0;

uint64_t g_engineCalls = 0;
uint64_t g_logicTicks = 0;
int g_lastFrameLenMs = 0;
DWORD g_lastReport = 0;

bool isReadable(const void* p, size_t n)
{
	MEMORY_BASIC_INFORMATION mbi;
	if (!VirtualQuery(p, &mbi, sizeof(mbi)))
		return false;
	if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
		return false;
	const uintptr_t end = (uintptr_t)p + n;
	const uintptr_t regionEnd = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
	return end <= regionEnd;
}

void* readGlobal(uintptr_t rva)
{
	const uintptr_t addr = g_base + rva;
	if (!isReadable((const void*)addr, sizeof(void*)))
		return nullptr;
	return *(void**)addr;
}

double qpcToMs(const LARGE_INTEGER& t)
{
	return (double)t.QuadPart * 1000.0 / (double)g_qpcFreq.QuadPart;
}

void reportLoop()
{
	DWORD now = GetTickCount();
	if (g_lastReport == 0)
	{
		g_lastReport = now;
		return;
	}
	DWORD elapsed = now - g_lastReport;
	if (elapsed < 2000)
		return;

	logLine("loop: %.1f updates/s, %.1f logic ticks/s, %.1f draws/s, active=%d, animMs=%.0f, paused=%d, interp=%d/%d, rate=%.1f",
		g_engineCalls * 1000.0 / elapsed,
		g_logicTicks * 1000.0 / elapsed, g_syncCalls * 1000.0 / elapsed,
		g_activeState, g_animTimeMs, g_dbgPaused,
		interp::trackedCount(), interp::blendedLastFrame(), g_measuredRate);

	g_engineCalls = 0;
	g_logicTicks = 0;
	g_syncCalls = 0;
	g_lastReport = now;
}

void saveScrollValues(char* gd)
{
	if (g_scrollSaved || !gd)
		return;
	g_vanillaHScroll = *(float*)(gd + cfg::kHorizontalScrollSpeedFactorOffset);
	g_vanillaVScroll = *(float*)(gd + cfg::kVerticalScrollSpeedFactorOffset);
	g_vanillaScrollCutoff = *(float*)(gd + cfg::kScrollAmountCutoffOffset);
	g_scrollSaved = true;
}

void restoreScrollValues(char* gd)
{
	if (!g_scrollSaved || !gd)
		return;
	*(float*)(gd + cfg::kHorizontalScrollSpeedFactorOffset) = g_vanillaHScroll;
	*(float*)(gd + cfg::kVerticalScrollSpeedFactorOffset) = g_vanillaVScroll;
	*(float*)(gd + cfg::kScrollAmountCutoffOffset) = g_vanillaScrollCutoff;
	g_scrollSaved = false;
}

void updateScrollScale(char* gd)
{
	// Measure the actual engine update rate over 0.5 s windows.
	g_rateCount++;
	const DWORD nowTick = GetTickCount();
	if (g_rateWindowStart == 0)
		g_rateWindowStart = nowTick;
	const DWORD elapsed = nowTick - g_rateWindowStart;
	if (elapsed >= 500)
	{
		const double rate = (double)g_rateCount * 1000.0 / (double)elapsed;
		g_measuredRate = (g_measuredRate > 0.0) ? (g_measuredRate * 0.5 + rate * 0.5) : rate;
		g_rateCount = 0;
		g_rateWindowStart = nowTick;
	}

	if (!gd || !g_scrollSaved)
		return;
	double rate = g_measuredRate;
	if (rate < (double)g_opt.logicHz)
		rate = (double)g_opt.logicHz;
	const float factor = (float)((double)g_opt.logicHz / rate);
	*(float*)(gd + cfg::kHorizontalScrollSpeedFactorOffset) = g_vanillaHScroll * factor;
	*(float*)(gd + cfg::kVerticalScrollSpeedFactorOffset) = g_vanillaVScroll * factor;
	*(float*)(gd + cfg::kScrollAmountCutoffOffset) = g_vanillaScrollCutoff * factor;
}

// TheGameClient->UPDATE() runs every frame (mouse, ghost placement preview,
// camera drag, UI and MSG_FRAME_TICK stay smooth at render rate). Scroll speed
// is compensated in updateScrollScale so it matches the 30 Hz original.

// TheGameLogic->UPDATE(): one tick per tick iteration (30 Hz real time).
void __fastcall HookLogicUpdate(void* self, void* edx)
{
	if (g_activeState == 1 && !g_tickThisUpdate)
		return;

	g_origLogicUpdate(self, edx);
	g_logicTicks++;

	if (g_activeState == 1)
	{
		LARGE_INTEGER now;
		QueryPerformanceCounter(&now);
		g_tickTimeMs = qpcToMs(now);
		g_tickClockValid = true;
	}
}

// Separate animation clock: advances with real time on every draw instead of
// a fixed 33 ms per logic tick. Logic still runs at 30 Hz.
void __cdecl HookSync(unsigned int gameTime)
{
	g_syncCalls++;

	if (g_activeState != 1)
	{
		g_syncClockValid = false;
		g_origSync(gameTime);
		return;
	}

	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);

	if (!g_syncClockValid)
	{
		g_syncClockValid = true;
		g_lastSyncReal = now;
		g_animTimeMs = gameTime;
	}
	else
	{
		double dtMs = double(now.QuadPart - g_lastSyncReal.QuadPart) * 1000.0
			/ double(g_qpcFreq.QuadPart);
		g_lastSyncReal = now;
		if (dtMs > 100.0)
			dtMs = 100.0; // minimized or hitch
		if (dtMs > 0.0)
		{
			void* logic = readGlobal(cfg::kTheGameLogic);
			bool paused = false;
			if (logic)
			{
				// Bool in this binary: only AL is valid; read unsigned char.
				using PausedFn = unsigned char(__fastcall*)(void*, void*);
				paused = ((PausedFn)(g_base + cfg::kGameLogicIsPaused))(logic, nullptr) != 0;
			}
			if (!paused)
				g_animTimeMs += dtMs;
			g_dbgPaused = paused ? 1 : 0;
		}
	}

	g_origSync((unsigned int)g_animTimeMs);
}

// W3DDisplay::draw: while active, bypass the internal ~30 FPS limiter, defeat
// the sub-frame spin, and interpolate object transforms between the previous
// and the current logic tick.
void __fastcall HookDraw(void* self, void* edx)
{
	if (g_activeState != 1)
	{
		g_origDraw(self, edx);
		return;
	}

	char* gd = (char*)readGlobal(cfg::kTheGlobalData);
	char saved = 0;
	if (gd)
	{
		saved = gd[cfg::kUseFpsLimitOffset];
		gd[cfg::kUseFpsLimitOffset] = 0;
	}

	if (readGlobal(cfg::kTheNetwork) == nullptr && isReadable((void*)(g_base + cfg::kLastFrame), 4))
		*(unsigned int*)(g_base + cfg::kLastFrame) = 0xFFFFFFFF;

	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	const double nowMs = qpcToMs(now);
	interp::begin(g_base, nowMs, g_tickClockValid ? g_tickTimeMs : nowMs,
		1000.0 / (double)g_opt.logicHz);

	g_origDraw(self, edx);

	interp::end();

	if (gd)
		gd[cfg::kUseFpsLimitOffset] = saved;
}

// W3DTerrainVisual::update(): called from GameClient::update on every rendered
// frame. It advances the river UV offsets and the water bump frame by a fixed
// amount per call, so it must run once per logic tick (30 Hz) like vanilla.
void __fastcall HookTerrainVisualUpdate(void* self, void* edx)
{
	if (g_activeState == 1 && !g_tickThisUpdate)
		return;
	g_origTerrainVisualUpdate(self, edx);
}

// Mirrors the early-out condition of WaterTracksRenderSystem::flush: if it
// returns before advancing the tracks, we must not compensate either.
bool waterFlushWillAdvance()
{
	char* gd = (char*)readGlobal(cfg::kTheGlobalData);
	if (!gd || !isReadable(gd + cfg::kSoftWaterEdgeOffset, 1) || gd[cfg::kSoftWaterEdgeOffset] == 0)
		return false;

	// TheWaterTransparency is an OVERRIDE<> pointer; follow the override chain
	// (+4) to the final object and read m_transparentWaterDepth (+0xC).
	void* raw = readGlobal(cfg::kWaterTransparency);
	if (!raw || !isReadable(raw, 0x10))
		return false;
	void* obj = raw;
	for (int i = 0; i < 64; i++)
	{
		if (!isReadable((char*)obj + 4, 4))
			return false;
		void* next = *(void**)((char*)obj + 4);
		if (!next)
			break;
		obj = next;
	}
	if (!isReadable((char*)obj + 0x10, 4))
		return false;
	return *(float*)((char*)obj + cfg::kWaterTransparencyDepthOffset) != 0.0f;
}

// W3DView::updateCameraMovements(): scripted camera movements count frames
// (rotate/pitch/zoom) or add TheW3DFrameLengthInMsec (waypoint paths), assuming
// one call per 30 Hz logic frame. Run it once per tick so their timing matches
// vanilla regardless of render FPS. Interactive inputs (scrollBy, setAngle,
// setPitch, zoom) call setCameraTransform() immediately and stay smooth.
unsigned char __fastcall HookViewCameraUpdate(void* self, void* edx)
{
	if (g_activeState == 1 && !g_tickThisUpdate)
		return 0;
	return g_origViewCameraUpdate(self, edx);
}

// WaterTracksRenderSystem::flush(RenderInfoClass&): renders shore wave tracks.
// Its inlined update adds a fixed 33 ms to every track's m_elapsedMs per call.
// At 240 FPS that runs 8x too fast, so before the original call we subtract
// (33 - step), where step is the real-time advance in milliseconds. The
// compiled original then adds 33 back, leaving a net advance of `step` ms.
void __fastcall HookWaterFlush(void* self, void* edx, void* rinfo)
{
	if (g_activeState == 1)
	{
		LARGE_INTEGER now;
		QueryPerformanceCounter(&now);
		const double nowMs = qpcToMs(now);
		if (!g_waveClockValid)
		{
			g_waveClockValid = true;
			g_waveLastMs = nowMs;
			g_waveAccum = 0.0;
		}
		else
		{
			double dtMs = nowMs - g_waveLastMs;
			g_waveLastMs = nowMs;
			if (dtMs < 0.0) dtMs = 0.0;
			if (dtMs > 100.0) dtMs = 100.0;
			// Vanilla advances 33 ms per 30 Hz tick = 990 ms per real second.
			g_waveAccum += dtMs * (33.0 * (double)g_opt.logicHz / 1000.0);
			int step = (int)g_waveAccum;
			if (step > 33) step = 33;
			if (step < 0) step = 0;
			g_waveAccum -= step;

			const int delta = 33 - step;
			if (delta > 0 && waterFlushWillAdvance())
			{
				void* track = *(void**)((char*)self + cfg::kWaterTracksHeadOffset);
				int guard = 0;
				while (track && guard++ < 10000)
				{
					if (!isReadable((char*)track + cfg::kWaterTrackElapsedOffset, 4) ||
						!isReadable((char*)track + cfg::kWaterTrackNextOffset, 4))
						break;
					*(int*)((char*)track + cfg::kWaterTrackElapsedOffset) -= delta;
					track = *(void**)((char*)track + cfg::kWaterTrackNextOffset);
				}
			}
		}
	}

	g_origWaterFlush(self, edx, rinfo);
}

void __fastcall HookEngineUpdate(void* self, void* edx)
{
	g_engineCalls++;

	void* network = readGlobal(cfg::kTheNetwork);
	char* gd = (char*)readGlobal(cfg::kTheGlobalData);
	const bool loading = gd && gd[cfg::kLoadScreenRenderOffset] != 0;

	void* logic = readGlobal(cfg::kTheGameLogic);
	int gameMode = -1;
	if (logic && isReadable((char*)logic + cfg::kGameModeOffset, 4))
		gameMode = *(int*)((char*)logic + cfg::kGameModeOffset);

	// Active in game and in the shell menu, never during loading screens or
	// in multiplayer.
	const bool active = (network == nullptr && !loading && g_opt.decoupleLogic);
	const int activeNow = active ? 1 : 0;
	if (activeNow != g_activeState)
	{
		logLine("active=%d (gameMode=%d loading=%d network=%s)", activeNow, gameMode,
			loading ? 1 : 0, network ? "yes" : "no");
		if (activeNow == 1)
		{
			saveScrollValues(gd);
			g_measuredRate = (double)g_opt.targetFps;
			g_rateCount = 0;
			g_rateWindowStart = 0;
		}
		else
		{
			restoreScrollValues(gd);
		}
		g_activeState = activeNow;
		g_clockValid = false;
		g_accumSec = 0.0;
		g_tickThisUpdate = true;
		g_paceValid = false;
		g_waveClockValid = false;
		interp::reset();
	}

	if (gd != nullptr)
	{
		const int load = loading ? 1 : 0;
		const int fpsLimit = gd[cfg::kUseFpsLimitOffset] ? 1 : 0;
		if (load != g_lastLoadScreen)
		{
			logLine("loadScreenRender=%d", load);
			g_lastLoadScreen = load;
		}
		if (fpsLimit != g_lastFpsLimit)
		{
			logLine("useFpsLimit=%d", fpsLimit);
			g_lastFpsLimit = fpsLimit;
		}
	}

	// Multiplayer is untouched. During loading, vanilla pacing (30).
	// While active the engine limiter is disabled (its integer-ms formula
	// cannot hit 240 exactly) and pacing is done with QPC at the end.
	if (network == nullptr && g_opt.decoupleLogic)
		*(int*)((char*)self + cfg::kMaxFpsOffset) = active ? 1000 : cfg::kLogicHz;

	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	const double nowMs = qpcToMs(now);

	if (active)
	{
		double dtMs = 1000.0 / (double)g_opt.targetFps;
		if (g_clockValid)
		{
			dtMs = nowMs - g_lastUpdateMs;
			if (dtMs < 0.0) dtMs = 0.0;
			if (dtMs > 250.0) dtMs = 250.0;
			g_accumSec += dtMs / 1000.0;
		}
		else
		{
			g_clockValid = true;
			g_tickTimeMs = nowMs;
			g_tickClockValid = true;
		}
		g_lastUpdateMs = nowMs;

		// One client+logic tick per 1/LogicHz step, even though rendering runs
		// much faster.
		const double step = 1.0 / (double)g_opt.logicHz;
		g_tickThisUpdate = g_accumSec >= step;
		if (g_tickThisUpdate)
		{
			g_accumSec -= step;
			if (g_accumSec > step)
				g_accumSec = step; // avoid spiral after a hitch
		}

		// Keep the vanilla 33 ms frame length: scripted camera setup/movement
		// counts frames assuming it (see HookViewCameraUpdate).
		g_lastFrameLenMs = cfg::kVanillaFrameLengthMs;
		if (isReadable((void*)(g_base + cfg::kFrameLengthInMsec), 4))
			*(int*)(g_base + cfg::kFrameLengthInMsec) = cfg::kVanillaFrameLengthMs;

		updateScrollScale(gd);
	}
	else if (network == nullptr)
	{
		if (isReadable((void*)(g_base + cfg::kFrameLengthInMsec), 4))
		{
			g_lastFrameLenMs = cfg::kVanillaFrameLengthMs;
			*(int*)(g_base + cfg::kFrameLengthInMsec) = cfg::kVanillaFrameLengthMs;
		}
	}

	if (network == nullptr)
	{
		if (!g_displayHooked)
		{
			if (void* display = readGlobal(cfg::kTheDisplay))
			{
				if (isReadable(display, sizeof(void*)))
				{
					void** vt = *(void***)display;
					if (vt && isReadable(vt, 0x24))
					{
						logLine("Display::update @ 0x%08x  Display::draw @ 0x%08x",
							(uintptr_t)vt[4], (uintptr_t)vt[5]);

						void* drawTarget = vt[5];
						if (!g_opt.unlockDraw)
						{
							logLine("hook: UnlockDraw disabled by config");
							g_displayHooked = true;
						}
						else if (MH_CreateHook(drawTarget, (LPVOID)&HookDraw,
								(LPVOID*)&g_origDraw) == MH_OK && MH_EnableHook(drawTarget) == MH_OK)
						{
							g_displayHooked = true;
							logLine("hook Display::draw @ 0x%08x", (uintptr_t)drawTarget);
						}
						else
						{
							logLine("hook Display::draw: failed");
						}
					}
				}
			}
		}

		if (!g_logicHooked)
		{
			if (void* logicPtr = readGlobal(cfg::kTheGameLogic))
			{
				if (isReadable(logicPtr, sizeof(void*)))
				{
					void** vt = *(void***)logicPtr;
					if (vt && isReadable(vt, 0x20))
					{
						void* target = vt[4];
						if (MH_CreateHook(target, (LPVOID)&HookLogicUpdate,
								(LPVOID*)&g_origLogicUpdate) == MH_OK &&
							MH_EnableHook(target) == MH_OK)
						{
							g_logicHooked = true;
							logLine("hook GameLogic::update @ 0x%08x", (uintptr_t)target);
						}
						else
						{
							logLine("hook GameLogic::update: MH_CreateHook failed");
						}
					}
				}
			}
		}

		if (!g_terrainVisualHooked)
		{
			if (void* tv = readGlobal(cfg::kTheTerrainVisual))
			{
				// TerrainVisual uses multiple inheritance: the SubsystemInterface
				// vtable (with UPDATE at slot 4) is at [object+4], not [object].
				if (isReadable(tv, 8))
				{
					void** vt = *(void***)((char*)tv + 4);
					if (vt && isReadable(vt, 0x20))
					{
						void* target = vt[4];
						if (MH_CreateHook(target, (LPVOID)&HookTerrainVisualUpdate,
								(LPVOID*)&g_origTerrainVisualUpdate) == MH_OK &&
							MH_EnableHook(target) == MH_OK)
						{
							g_terrainVisualHooked = true;
							logLine("hook TerrainVisual::update @ 0x%08x", (uintptr_t)target);
						}
						else
						{
							logLine("hook TerrainVisual::update: failed");
						}
					}
				}
			}
		}
	}

	g_origEngineUpdate(self, edx);

	reportLoop();

	// Precise QPC frame pacing.
	if (g_activeState == 1)
	{
		LARGE_INTEGER t;
		QueryPerformanceCounter(&t);
		const double tMs = qpcToMs(t);
		if (!g_paceValid)
		{
			g_paceValid = true;
			g_nextFrameMs = tMs;
		}
		g_nextFrameMs += 1000.0 / (double)g_opt.targetFps;
		if (g_nextFrameMs < tMs)
			g_nextFrameMs = tMs; // behind schedule: don't build up debt
		while (true)
		{
			LARGE_INTEGER w;
			QueryPerformanceCounter(&w);
			if (qpcToMs(w) >= g_nextFrameMs)
				break;
			::Sleep(0);
		}
	}
}

} // namespace

bool installHooks()
{
	HMODULE mod = GetModuleHandleA(nullptr);
	if (!mod)
	{
		logLine("hook: no main module");
		return false;
	}
	g_base = (uintptr_t)mod;

	const IMAGE_DOS_HEADER* dos = (const IMAGE_DOS_HEADER*)g_base;
	const IMAGE_NT_HEADERS32* nt = (const IMAGE_NT_HEADERS32*)(g_base + dos->e_lfanew);
	g_imageSize = nt->OptionalHeader.SizeOfImage;

	uintptr_t target = scanPattern(g_base, g_imageSize, kEngineUpdateSig);
	if (!target)
	{
		logLine("hook: GameEngine::update signature not found (different exe version?)");
		return false;
	}
	logLine("hook: GameEngine::update @ 0x%08x (base 0x%08x)", target, g_base);

	if (MH_Initialize() != MH_OK)
	{
		logLine("hook: MH_Initialize failed");
		return false;
	}
	if (MH_CreateHook((LPVOID)target, (LPVOID)&HookEngineUpdate,
			(LPVOID*)&g_origEngineUpdate) != MH_OK)
	{
		logLine("hook: MH_CreateHook failed");
		return false;
	}
	if (MH_EnableHook((LPVOID)target) != MH_OK)
	{
		logLine("hook: MH_EnableHook failed");
		return false;
	}

	QueryPerformanceFrequency(&g_qpcFreq);

	loadOptions();
	logLine("config: TargetFps=%d LogicHz=%d DecoupleLogic=%d AnimationClock=%d UnlockDraw=%d",
		g_opt.targetFps, g_opt.logicHz, g_opt.decoupleLogic ? 1 : 0,
		g_opt.animationClock ? 1 : 0, g_opt.unlockDraw ? 1 : 0);

	if (!g_opt.animationClock)
	{
		logLine("hook: animation clock disabled by config");
	}
	else
	{
		uintptr_t syncTarget = scanPattern(g_base, g_imageSize, kWw3dSyncSig);
		if (!syncTarget)
		{
			logLine("hook: WW3D::Sync signature not found; animations untouched");
		}
		else if (MH_CreateHook((LPVOID)syncTarget, (LPVOID)&HookSync,
				(LPVOID*)&g_origSync) == MH_OK && MH_EnableHook((LPVOID)syncTarget) == MH_OK)
		{
			logLine("hook: WW3D::Sync @ 0x%08x", syncTarget);
		}
		else
		{
			logLine("hook: could not hook WW3D::Sync");
		}
	}

	uintptr_t waterFlushTarget = scanPattern(g_base, g_imageSize, kWaterTracksFlushSig);
	if (!waterFlushTarget)
	{
		logLine("hook: WaterTracksRenderSystem::flush signature not found; shore waves untouched");
	}
	else if (MH_CreateHook((LPVOID)waterFlushTarget, (LPVOID)&HookWaterFlush,
			(LPVOID*)&g_origWaterFlush) == MH_OK && MH_EnableHook((LPVOID)waterFlushTarget) == MH_OK)
	{
		g_waterFlushHooked = true;
		logLine("hook: WaterTracksRenderSystem::flush @ 0x%08x", waterFlushTarget);
	}
	else
	{
		logLine("hook: could not hook WaterTracksRenderSystem::flush");
	}

	uintptr_t viewCamTarget = scanPattern(g_base, g_imageSize, kViewCameraUpdateSig);
	if (!viewCamTarget)
	{
		logLine("hook: W3DView::updateCameraMovements signature not found; scripted cameras untouched");
	}
	else if (MH_CreateHook((LPVOID)viewCamTarget, (LPVOID)&HookViewCameraUpdate,
			(LPVOID*)&g_origViewCameraUpdate) == MH_OK && MH_EnableHook((LPVOID)viewCamTarget) == MH_OK)
	{
		g_viewCameraHooked = true;
		logLine("hook: W3DView::updateCameraMovements @ 0x%08x", viewCamTarget);
	}
	else
	{
		logLine("hook: could not hook W3DView::updateCameraMovements");
	}

	logLine("hook: installed");
	return true;
}
