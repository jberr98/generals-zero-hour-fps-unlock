#include "hooks.h"

#include <windows.h>
#include <tlhelp32.h>
#include <MinHook.h>

#pragma comment(lib, "user32.lib")

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <intrin.h>

#include "config.h"
#include "interp.h"
#include "log.h"
#include "sigscan.h"

// --- Direct NtProtectVirtualMemory syscall fallback (WOW64 / x86) ----------
// GenTool's d3d8.dll hooks VirtualProtect and ntdll!NtProtectVirtualMemory
// and rejects writes to the game image after its init. MinHook's
// VirtualProtect calls go through FpsUnlockVirtualProtect (see hook.c): try
// the normal API first, then issue the raw syscall.
extern "C" unsigned long g_ntProtectSyscallNo = 0;
extern "C" void* g_wow64ServiceCall = nullptr;

static long __stdcall rawNtProtect(HANDLE, void**, SIZE_T*, ULONG, PULONG);
__declspec(naked) static long __stdcall rawNtProtect(HANDLE, void**, SIZE_T*, ULONG, PULONG)
{
	__asm {
		mov eax, dword ptr [g_ntProtectSyscallNo]
		mov edx, dword ptr [g_wow64ServiceCall]
		call edx
		ret 0x14
	}
}

static unsigned long readNtProtectSyscallNoFromDisk()
{
	char path[MAX_PATH];
	UINT n = GetSystemDirectoryA(path, MAX_PATH);
	if (n == 0 || n >= MAX_PATH - 16)
		return 0;
	lstrcatA(path, "\\ntdll.dll");
	HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
	if (f == INVALID_HANDLE_VALUE)
		return 0;
	DWORD size = GetFileSize(f, nullptr);
	if (size == 0 || size > 32 * 1024 * 1024)
	{
		CloseHandle(f);
		return 0;
	}
	unsigned char* data = (unsigned char*)VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	DWORD read = 0;
	if (!data || !ReadFile(f, data, size, &read, nullptr) || read != size)
	{
		if (data) VirtualFree(data, 0, MEM_RELEASE);
		CloseHandle(f);
		return 0;
	}
	CloseHandle(f);

	unsigned long result = 0;
	__try
	{
		if (data[0] == 'M' && data[1] == 'Z')
		{
			const DWORD peOff = *(DWORD*)(data + 0x3C);
			const unsigned char* opt = data + peOff + 24;
			const DWORD expRva = *(const DWORD*)(opt + 96);
			const DWORD expSize = *(const DWORD*)(opt + 100);
			const WORD nsec = *(const WORD*)(data + peOff + 6);
			const WORD optSize = *(const WORD*)(data + peOff + 20);
			const unsigned char* sec = opt + optSize;
			auto rva2off = [&](DWORD rva, DWORD need) -> const unsigned char*
			{
				for (WORD i = 0; i < nsec; i++)
				{
					const unsigned char* s = sec + i * 40;
					DWORD va = *(const DWORD*)(s + 12);
					DWORD vsz = *(const DWORD*)(s + 8);
					DWORD raw = *(const DWORD*)(s + 20);
					if (rva >= va && rva + need <= va + (vsz > 0 ? vsz : 16))
						return data + raw + (rva - va);
				}
				return nullptr;
			};
			const unsigned char* exp = rva2off(expRva, 40);
			if (exp && expSize > 40)
			{
				const DWORD nNames = *(const DWORD*)(exp + 24);
				const DWORD namesRva = *(const DWORD*)(exp + 32);
				const DWORD ordsRva = *(const DWORD*)(exp + 36);
				const DWORD funcsRva = *(const DWORD*)(exp + 28);
				const unsigned char* names = rva2off(namesRva, nNames * 4);
				const unsigned char* ords = rva2off(ordsRva, nNames * 2);
				const unsigned char* funcs = rva2off(funcsRva, 4);
				if (names && ords && funcs)
				{
					for (DWORD i = 0; i < nNames; i++)
					{
						const unsigned char* nm = rva2off(*(const DWORD*)(names + i * 4), 2);
						if (!nm)
							continue;
						const char* s = (const char*)nm;
						if (strcmp(s, "NtProtectVirtualMemory") == 0)
						{
							const WORD ord = *(const WORD*)(ords + i * 2);
							const DWORD fnRva = *(const DWORD*)(funcs + ord * 4);
							const unsigned char* fn = rva2off(fnRva, 8);
							if (fn && fn[0] == 0xB8)
								result = *(const DWORD*)(fn + 1);
							break;
						}
					}
				}
			}
		}
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		result = 0;
	}
	VirtualFree(data, 0, MEM_RELEASE);
	return result;
}

static void* resolveWow64ServiceCall()
{
	HMODULE nt = GetModuleHandleA("ntdll.dll");
	if (!nt)
		return nullptr;
	static const char* kCandidates[] = {
		"NtClose", "NtQueryPerformanceCounter", "NtQuerySystemTime",
		"NtDelayExecution", "NtQueryInformationProcess", "NtFreeVirtualMemory"
	};
	for (const char* name : kCandidates)
	{
		const unsigned char* p = (const unsigned char*)GetProcAddress(nt, name);
		if (!p)
			continue;
		// WOW64 stub: B8 <syscall#> BA <Wow64SystemServiceCall> FF D2 C2 ..
		if (p[0] == 0xB8 && p[5] == 0xBA && p[10] == 0xFF && p[11] == 0xD2)
		{
			void* target = nullptr;
			memcpy(&target, p + 6, 4);
			return target;
		}
	}
	return nullptr;
}

extern "C" BOOL WINAPI FpsUnlockVirtualProtect(LPVOID lpAddress, SIZE_T dwSize,
	DWORD flNewProtect, PDWORD lpflOldProtect)
{
	if (VirtualProtect(lpAddress, dwSize, flNewProtect, lpflOldProtect))
		return TRUE;
	const DWORD savedErr = GetLastError();
	if (g_ntProtectSyscallNo == 0 || g_wow64ServiceCall == nullptr)
	{
		g_ntProtectSyscallNo = readNtProtectSyscallNoFromDisk();
		g_wow64ServiceCall = resolveWow64ServiceCall();
	}
	if (g_ntProtectSyscallNo == 0 || g_wow64ServiceCall == nullptr)
	{
		SetLastError(savedErr);
		return FALSE;
	}
	void* base = lpAddress;
	SIZE_T size = dwSize;
	unsigned long oldProt = 0;
	const long st = rawNtProtect(GetCurrentProcess(), &base, &size, flNewProtect, &oldProt);
	if (st >= 0)
	{
		if (lpflOldProtect)
			*lpflOldProtect = oldProt;
		return TRUE;
	}
	SetLastError(savedErr);
	return FALSE;
}
// ---------------------------------------------------------------------------

namespace {

struct Options
{
	int targetFps = cfg::kTargetFps;
	int logicHz = cfg::kLogicHz;
	bool decoupleLogic = true;
	bool animationClock = true;
	bool unlockDraw = true;
	int maxCameraHeight = 450;       // 0 = leave vanilla camera limits alone
	bool drawEntireTerrain = true;
	bool borderless = true;
	bool cursorLock = true;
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
	snprintf(ini, MAX_PATH, "%s\\fps-unlock.ini", exe);
	if (GetFileAttributesA(ini) == INVALID_FILE_ATTRIBUTES)
		snprintf(ini, MAX_PATH, "%s\\zh-60fps.ini", exe); // legacy name

	g_opt.targetFps = GetPrivateProfileIntA("fps", "TargetFps", cfg::kTargetFps, ini);
	g_opt.logicHz = GetPrivateProfileIntA("fps", "LogicHz", cfg::kLogicHz, ini);
	g_opt.decoupleLogic = GetPrivateProfileIntA("fps", "DecoupleLogic", 1, ini) != 0;
	g_opt.animationClock = GetPrivateProfileIntA("fps", "AnimationClock", 1, ini) != 0;
	g_opt.unlockDraw = GetPrivateProfileIntA("fps", "UnlockDraw", 1, ini) != 0;
	g_opt.maxCameraHeight = GetPrivateProfileIntA("camera", "MaxCameraHeight", 450, ini);
	g_opt.drawEntireTerrain = GetPrivateProfileIntA("camera", "DrawEntireTerrain", 1, ini) != 0;
	g_opt.borderless = GetPrivateProfileIntA("window", "Borderless", 1, ini) != 0;
	g_opt.cursorLock = GetPrivateProfileIntA("window", "CursorLock", 1, ini) != 0;

	if (g_opt.targetFps < 30) g_opt.targetFps = 30;
	if (g_opt.targetFps > 1000) g_opt.targetFps = 1000;
	if (g_opt.logicHz < 1) g_opt.logicHz = 1;
	if (g_opt.logicHz > 240) g_opt.logicHz = 240;
	if (g_opt.maxCameraHeight < 0) g_opt.maxCameraHeight = 0;
	if (g_opt.maxCameraHeight > 0 && g_opt.maxCameraHeight < 310) g_opt.maxCameraHeight = 310;
	if (g_opt.maxCameraHeight > 3000) g_opt.maxCameraHeight = 3000;
}

// GameEngine::update: prologue + subsystem calls. Operands that change between
// builds (global addresses and relative calls) are wildcarded.
const char* kEngineUpdateSig =
	"A1 ? ? ? ? 8B 50 04 8D 48 04 FF 52 10 8B 0D ? ? ? ? 8B 01 FF 50 10 "
	"8B 0D ? ? ? ? 8B 11 FF 52 10 8B 0D ? ? ? ? E8 ? ? ? ? 8B 0D ? ? ? ? 85 C9 74 05";

// Essential anchors (installed at DLL load by signature so another mod
// cannot make the hook fail by touching those functions first).
const char* kDisplayDrawSig =
	"64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 A1 ? ? ? ? 64 89 25 00 00 00 00 "
	"83 EC 34 85 C0 53 55 56 57 8B E9";
const char* kGameLogicUpdateSig =
	"6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 83 EC 1C "
	"53 55 56 57 8B F9 8A 5F 54";
const char* kTerrainVisualUpdateSig =
	"56 8B F1 E8 ? ? ? ? 8B 4E 10 85 C9 5E 74 05 E9 ? ? ? ? C3";

// W3DView::update(): camera-shake block (0x76D781..0x76D7D3 in the reference
// build) decays m_shakeIntensity by 0.75 and flips the angle signs per call,
// assuming 30 Hz calls. Optional hook; only that block is time-corrected.
const char* kViewUpdateSig =
	"81 EC E0 00 00 00 A1 ? ? ? ? 56 8B F1 8A 88 E9 27 00 00 84 C9 57 "
	"C6 44 24 0B 00 C6 44 24 13 00 74 30";

// WW3D::Sync(unsigned int): its only caller is W3DDisplay::draw.
const char* kWw3dSyncSig =
	"A1 ? ? ? ? 8B 4C 24 04 A3 ? ? ? ? 89 0D ? ? ? ? C3";

// WaterTracksRenderSystem::flush(RenderInfoClass&): shore wave tracks. The
// compiler inlined WaterTracksObj::update() inside it as a fixed +33 ms add
// per call, which runs 8x too fast when rendering at 240 FPS.
const char* kWaterTracksFlushSig =
	"55 8B EC 81 EC 8C 00 00 00 A1 ? ? ? ? 53 56 57 8B F9 8A 48 74 84 C9 0F 84";

// GameWindowTransitionsHandler::update(): UI transition groups advance
// m_currentFrame++ per call (menu/button/window transitions, assumed 30 Hz).
const char* kTransitionsUpdateSig =
	"83 EC 08 53 55 8B E9 8B 45 14 56 8B 75 0C 33 DB 3B C6 74 05 89 45 18 EB 03 89 5D 18 3B F3";

// Drawable::calcPhysicsXform(PhysicsXformInfo&): per-draw client-only spring
// /damper simulation for vehicle body wobble (wheels, treads, hover, thrust).
const char* kCalcPhysicsXformSig =
	"53 55 8B E9 8B 85 88 00 00 00 85 C0 56 57 74 08 8B 80 7C 01 00 00 EB 02 33 C0";

// InGameUI::update(): per-frame game UI update. It runs the control bar
// animations (AnimateWindowManager slide counters, ControlBarScheme frame
// counters, radar glow), the diplomacy/score/briefing window layout slides and
// the keyboard camera rotate/zoom. All of those assume a 30 Hz update, so run
// InGameUI::update once per logic tick. The building placement ghost is updated
// in preDraw() during the draw, not here, so it stays smooth.
const char* kInGameUIUpdateSig =
	"55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 "
	"83 EC 30 53 56 8B F1 8B 8E 84 17 00 00 85 C9 57";

// Keyboard::update() increments m_inputFrame (at this+0x160c) and tail-calls
// updateKeys(); Keyboard::createStreamMessages() emits MSG_RAW_KEY_DOWN/UP
// from m_keys. Both are per client update; key auto-repeat is counted in
// m_inputFrame frames (KEY_REPEAT_DELAY=10, then every frame). Run both only
// on logic ticks while active so key repeat and input timing match vanilla.
// createStreamMessages must be skipped together with update, otherwise it
// would re-emit the previous tick's keys every frame.
const char* kKeyboardUpdateSig =
	"FF 81 0C 16 00 00 E9 ? ? ? ?";
const char* kKeyboardStreamSig =
	"8B C1 8B 0D ? ? ? ? 85 C9 56 57 74 5D 8D 70 0C 8A 06 33 FF 84 C0";

// W3DModelDraw::handleClientRecoil(): per-draw weapon recoil integration
// (m_shift += rate, damping, settle, bone control). Hooked to run with
// real-time scaled fractions so it stays smooth at render rate.
const char* kHandleRecoilSig =
	"83 EC 4C 8B 41 08 8B 51 14 89 44 24 08 F6 82 03 01 00 00 08 "
	"89 4C 24 00 0F 84 ? ? ? ? 53 55 56 57 33 ED";

// AIUpdateInterface::getTurretRotAndPitch(WhichTurretType, Real*, Real*):
// writes the logic turret angle (+0x1c of TurretAI) and pitch (+0x20).
// Interpolated only for the render-side caller (handleClientTurretPositioning).
const char* kGetTurretRotSig =
	"56 8B 74 24 08 8B 84 B1 D0 01 00 00 85 C0 74 ? 8B 54 24 0C 85 D2 "
	"74 ? D9 40 1C D9 1A 8B 44 24 10 85 C0 74 ? 8B 8C B1 D0 01 00 00 "
	"D9 41 20 D9 18 B0 01 5E C2 0C 00";

// drawTextEntryText(...): static helper in W3DTextEntry.cpp that draws the
// blinking text caret. Its static Byte drawCnt advances per call; at 240 FPS
// the caret blinks 8x too fast, so the hook cancels the increment on non-tick
// frames.
const char* kTextEntryTextSig =
	"6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 "
	"83 EC 2C 53 55 56 57 8B 7C 24 4C 8B CF E8 ? ? ? ? 51 8B E8 8B 75 00 "
	"8B CC 89 64 24 1C 33 DB";

// W3DModelDraw::adjustTransformMtx(Matrix3D&): applies model offsets and the
// construction-percent Z translation. Hooked to interpolate the construction
// percent read from the object between logic ticks.
const char* kAdjustTransformSig =
	"83 EC 3C 53 55 8B E9 8B 5D 0C 56 8B 75 08 8B 46 3C 85 C0 57 "
	"8B 7C 24 50 0F 84 ? ? ? ? 8A 48 04";

// ParticleSystemManager::update(): early-outs unless TheGameLogic frame
// changed; runs one 30 Hz particle simulation step. Hooked to snapshot
// particle states before/after the step and interpolate rendering.
const char* kParticleManagerUpdateSig =
	"A1 ? ? ? ? 8B 40 3C 55 8B E9 39 85 94 00 00 00 57 74 ? "
	"89 85 94 00 00 00 8B 85 80 00 00 00 8B 38 3B F8";

// W3DLaserDraw::doDrawModule(const Matrix3D*): renders laser beams (including
// the Particle Cannon orbital laser). LaserUpdate only refreshes beam start/end
// and width once per logic tick, so HookLaserDraw blends them while drawing.
const char* kLaserDrawSig =
	"55 8B EC 81 EC B4 00 00 00 A0 ? ? ? ? A8 01 53 56 8B F1 8B 5E 0C 57 8B 7E 08 "
	"89 75 C8 75 20";

// GadgetButtonDrawInverseClock(GameWindow*, Int percent, Color): sets the
// push-button build-clock data; the button draw clears drawClock after one
// frame. InGameUI::update is throttled to logic ticks, so this hook remembers
// active clocks and HookDraw re-applies them every rendered frame.
const char* kInverseClockSig =
	"56 8B 74 24 08 85 F6 74 29 8B CE E8 ? ? ? ? 85 C0 75 05 E8 ? ? ? ? "
	"8B 4C 24 0C 8B 54 24 10 89 48 04 50 8B CE C6 00 02 89 50 08 E8 ? ? ? ? 5E C3";

// W3DTreeBuffer::drawTrees(): advances the terrain-tree wind sway offset by
// m_curSwayStep[] on every render frame (m_curSwayOffset at this+0xB68AC,
// m_curSwayStep at this+0xB68D4, 10 types). Scale the step for the duration of
// the call so sway speed matches the vanilla 30 Hz rate, then restore the
// saved base steps (updateSway may have refreshed them inside the call).
// Its inlined tree-motion loop also advances toppling trees, sink timers and
// push-aside per render frame; those steps are held/frozen on non-tick frames
// in HookTreeDraw so they stay at 30 Hz like vanilla.
const char* kTreeDrawSig =
	"55 8B EC 81 EC BC 01 00 00 53 56 57 8B F9 8A 87 E0 4A 0B 00 84 C0 "
	"0F 84 ? ? ? ? 8B 0D ? ? ? ? 8D B1 9C 0D 01 00";

// W3DTreeBuffer::updateTopplingTree(TTree*): called only from drawTrees for
// TOPPLE_FALLING/TOPPLE_FOGGED trees; advances the fall and can trigger bounce
// FX. Skip it on non-tick frames together with the frozen motion fields.
const char* kToppleUpdateSig =
	"83 EC 24 56 8B 74 24 2C 8B 46 74 85 C0 57 0F 84 ? ? ? ? 83 F8 04 "
	"0F 84 ? ? ? ? 8B 46 18 8B D0 C1 E2 04 03 D0 A1 ? ? ? ? 85 C0 "
	"8B BC 91 ? ? ? ?";

using FnThiscall = void(__fastcall*)(void* self, void* edx);

uintptr_t g_base = 0;
size_t g_imageSize = 0;

// Hook target addresses patched in Game.dat (for GenTool integrity sync).
constexpr int kMaxHookTargets = 64;
uintptr_t g_hookTargets[kMaxHookTargets];
int g_hookTargetCount = 0;

FnThiscall g_origEngineUpdate = nullptr;
FnThiscall g_origLogicUpdate = nullptr;
FnThiscall g_origDraw = nullptr;
FnThiscall g_origTerrainVisualUpdate = nullptr;

// WaterTracksRenderSystem::flush(this, edx dummy, rinfo on stack).
using WaterFlushFn = void(__fastcall*)(void* self, void* edx, void* rinfo);
WaterFlushFn g_origWaterFlush = nullptr;
double g_waveAccum = 0.0;
double g_waveLastMs = 0.0;
bool g_waveClockValid = false;

// UI transitions and in-game UI (frame-counted per update: run on logic ticks
// only). InGameUI::update is essential: running it per frame accelerates the
// control bar slide/scheme animations, diplomacy/score/briefing slides and
// keyboard camera controls.
using TransitionsFn = void(__fastcall*)(void* self, void* edx);
TransitionsFn g_origTransitionsUpdate = nullptr;
TransitionsFn g_origInGameUIUpdate = nullptr;

// W3DView::update() camera shake: m_shakeAngleCos / m_shakeAngleSin /
// m_shakeIntensity at entry-ecx +0x24 / +0x28 / +0x2C (m_shakeOffset is
// +0x1C/+0x20). Runs per view per rendered frame; see HookViewUpdate.
using ViewUpdateFn = void(__fastcall*)(void* self, void* edx);
ViewUpdateFn g_origViewUpdate = nullptr;
constexpr int kViewShakeCosOffset = 0x24;
constexpr int kViewShakeSinOffset = 0x28;
constexpr int kViewShakeIntensityOffset = 0x2C;
float g_shakePrevCos = 0.0f;
float g_shakePrevSin = 0.0f;
float g_shakePrevIntensity = 0.0f;
bool g_shakePrevValid = false;

// Build-clock overlays on command buttons (set during InGameUI::update,
// consumed by the button draw each frame).
using InverseClockFn = void(__cdecl*)(void* win, int percent, unsigned int color);
InverseClockFn g_origInverseClock = nullptr;
struct ClockEntry
{
	void* win;
	int prevPercent;
	int curPercent;
	double changeMs;
	unsigned int color;
	uint32_t gen;
};
constexpr int kMaxClocks = 64;
ClockEntry g_clocks[kMaxClocks];
int g_clockCount = 0;
uint32_t g_clockGen = 1;

// Terrain tree sway (W3DTreeBuffer per-draw wind offsets) and tree motion
// (toppling/sinking/push-aside), updated inside W3DTreeBuffer::drawTrees.
using TreeDrawFn = void(__fastcall*)(void* self, void* edx, void* camera, void* lights);
TreeDrawFn g_origTreeDraw = nullptr;
using ToppleUpdateFn = void(__fastcall*)(void* self, void* edx, void* tree);
ToppleUpdateFn g_origUpdateTopplingTree = nullptr;
constexpr int kTreeSwayStepOffset = 0xB68D4;
constexpr int kTreeSwayTypes = 10;
// TTree layout / W3DTreeBuffer offsets from drawTrees and updateTopplingTree.
constexpr int kTreesOffset = 0x4E58;              // m_trees[0]
constexpr int kTreeArraySize = 0xB4;              // sizeof(TTree)
constexpr int kTreeCountOffset = 0xB4AD8;         // m_numTrees
constexpr int kMaxTrees = 4000;                   // m_trees[MAX_TREES]
constexpr int kTreeLocationZOffset = 0x08;
constexpr int kTreeTypeOffset = 0x18;
constexpr int kTreePushAsideOffset = 0x38;
constexpr int kTreePushAsideDeltaOffset = 0x3C;
constexpr int kTreeAngVelOffset = 0x60;
constexpr int kTreeToppleStateOffset = 0x74;
constexpr int kTreeAngAccumOffset = 0x78;
constexpr int kTreeMtxOffset = 0x80;              // Matrix3D (0x30 bytes)
constexpr int kTreeSinkFramesOffset = 0xB0;
struct TreeMotionSnapshot
{
	int index;
	float locationZ;
	float pushAside;
	float pushAsideDelta;
	float angularVelocity;
	float angularAccumulation;
	unsigned int sinkFramesLeft;
	int toppleState;
	unsigned char mtx[0x30];
};
TreeMotionSnapshot g_treeSnapshots[kMaxTrees];
int g_treeSnapshotCount = 0;

// Keyboard input (frame-counted key repeat: run on logic ticks only).
using KeyboardFn = void(__fastcall*)(void* self, void* edx);
KeyboardFn g_origKeyboardUpdate = nullptr;
KeyboardFn g_origKeyboardStream = nullptr;

// Weapon recoil and construction-percent model offset.
using RecoilFn = void(__fastcall*)(void* self, void* edx);
RecoilFn g_origHandleRecoil = nullptr;
using AdjustTransformFn = void(__fastcall*)(void* self, void* edx, void* mtx);
AdjustTransformFn g_origAdjustTransform = nullptr;
using GetTurretRotFn = unsigned char(__fastcall*)(void* self, void* edx, int turret, float* angle, float* pitch);
GetTurretRotFn g_origGetTurretRotAndPitch = nullptr;
using DrawTextEntryFn = void(__cdecl*)(void* window, void* instData, int textColor, int textDropColor,
	int compositeColor, int compositeDropColor, int x, int y, int width, int fontHeight);
DrawTextEntryFn g_origDrawTextEntryText = nullptr;

struct BuildCacheEntry
{
	void* obj;
	float prev;
	float cur;
	double changeMs;
	bool valid;
};
constexpr int kBuildSlots = 4096;
BuildCacheEntry g_buildCache[kBuildSlots];
double g_drawNowMs = 0.0;

// Particle interpolation between logic steps (rendering-only; simulation stays
// at 30 Hz inside ParticleSystemManager::update). A compact live array is
// rebuilt on each particle step; intermediate frames just iterate it, so the
// per-frame cost is one linear pass with no hash lookups.
struct ParticleState
{
	float px, py, pz;
	float size;
	float angle;
	float alpha;
	float r, g, b;
};
struct ParticleId
{
	uint32_t system;
	uint32_t personality;
	uint32_t createTs;
};
struct ParticleHashEntry
{
	void* p;
	ParticleId id;
	ParticleState state;
};
struct ParticleLive
{
	void* p;
	ParticleState prev;
	ParticleState cur;
	double changeMs;
	bool dirty;
};
constexpr int kParticleHashSlots = 16384;     // power of two, max load 75%
constexpr int kParticleLiveSlots = 12288;
constexpr int kParticleHashMaxLoad = (kParticleHashSlots / 4) * 3;
ParticleHashEntry g_particleHash[kParticleHashSlots];
ParticleLive g_particleLive[kParticleLiveSlots];
int g_particleHashCount = 0;
int g_particleLiveCount = 0;
int g_particleTracked = 0;
int g_particleBlended = 0;
using ParticleMgrUpdateFn = void(__fastcall*)(void* self, void* edx);
ParticleMgrUpdateFn g_origParticleManagerUpdate = nullptr;

// If any required hook cannot be installed (e.g. another mod already patched
// the same function), active mode is disabled so the game stays vanilla
// instead of running half-modded.
bool g_hooksFailed = false;
bool g_hooksFailedLogged = false;
bool g_lowRateHintLogged = false;

// Drawable::calcPhysicsXform cache: per-drawable PhysicsXformInfo (4 floats).
using CalcPhysFn = unsigned char(__fastcall*)(void* self, void* edx, void* info);
CalcPhysFn g_origCalcPhysicsXform = nullptr;

struct PhysCacheEntry
{
	void* drawable;
	uint32_t drawableId;
	float prev[4];
	float cur[4];
	double changeMs;
	bool valid;
};
constexpr int kPhysSlots = 4096;
constexpr int kPhysDrawableIdOffset = 0x8C; // Drawable::m_id
PhysCacheEntry g_physCache[kPhysSlots];
int g_physCount = 0;
int g_lastLoadScreen = -1;
int g_lastFpsLimit = -1;

// Current logic rate while active: follows the game's engine FPS setting
// (skirmish Game Speed slider / scripts) and is capped by TargetFps.
double g_logicHz = (double)cfg::kLogicHz;
bool g_useFpsLimitSaved = false;
unsigned char g_vanillaUseFpsLimit = 0;
int g_lastLoggedEngineFps = -1;

// W3DModelDraw offsets and per-frame recoil timing (time-scaled client-only
// recoil integration). Layout verified from handleClientRecoil 0x7B3800.
constexpr int kModelDrawModuleDataOffset = 0x08;
constexpr int kModelDrawCurStateOffset = 0x14;
constexpr int kModelDrawRecoilVecOffset = 0x28;
constexpr int kRecoilVecStride = 0x0C;
constexpr int kRecoilEntrySize = 0x0C;
constexpr int kModelDataMaxRecoilOffset = 0x58;
constexpr int kModelDataRecoilDampingOffset = 0x5C;
constexpr int kModelDataRecoilSettleOffset = 0x60;
struct RecoilScaledEntry
{
	float* shiftPtr;
	float* ratePtr;
	int* statePtr;
	int prevState;
};
constexpr int kMaxScaledRecoil = 64;
RecoilScaledEntry g_recoilScaled[kMaxScaledRecoil];
int g_recoilScaledCount = 0;
double g_recoilSub = 0.0;
bool g_recoilClockValid = false;
double g_lastRecoilDrawMs = 0.0;

// Renderer-side turret angle interpolation (AIUpdateInterface::getTurretRotAndPitch).
// The render return address lies inside handleClientTurretPositioning.
constexpr uintptr_t kTurretPositioningRva = 0x3B35B0;
constexpr uintptr_t kTurretPositioningEndRva = 0x3B3800;
struct TurretCacheEntry
{
	void* ai;
	int turret;
	bool initialized;
	float prevAngle;
	float curAngle;
	float prevPitch;
	float curPitch;
	double changeMs;
	uint32_t seenGen;
};
constexpr int kTurretSlots = 2048;
TurretCacheEntry g_turretCache[kTurretSlots];
int g_turretCount = 0;
uint32_t g_turretGen = 1;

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
float g_vanillaCameraAdjust = 1.0f;
bool g_viewCutoffSaved = false;
float g_vanillaViewCutoff = 10.0f;
double g_measuredRate = 0.0;
double g_activeIntervalSumMs = 0.0;
int g_activeIntervalCount = 0;
uint64_t g_rateCount = 0;
DWORD g_rateWindowStart = 0;
double g_frameLenResidual = 0.0;

// Promotion world animation (InGameUI::updateAndDrawWorldAnimations) adds
// m_zRisePerSecond / 30 to Z on every preDraw call, once per rendered frame.
// GlobalData::m_levelGainAnimationZRisePerSecond is scaled by logicHz /
// measuredRate while active (same scheme as scroll factors) so the total rise
// per second matches vanilla at the current logic speed.
bool g_levelGainSaved = false;
bool g_levelGainRejected = false;
float g_vanillaLevelGainZRise = 0.0f;

// Camera zoom-out (GenTool-like Camera Height): raise GlobalData
// m_maxCameraHeight (and optionally draw the whole terrain) while active, and
// mirror the new limit into the view's cached max camera height.
bool g_camSaved = false;
bool g_camRejected = false;
bool g_camLogged = false;
float g_vanillaMaxCameraHeight = 0.0f;
unsigned char g_vanillaDrawEntireTerrain = 0;
bool g_vanillaDrawCaptured = false;
const void* g_camViewPtr = nullptr;
bool g_viewMaxSaved = false;
float g_vanillaViewMaxCameraHeight = 0.0f;
float g_viewMaxScale = 1.0f;

// Activation rescale of frame-counted scripted camera moves in progress:
// capture the commands at activation, then convert them once the real frame
// interval has been measured (two frames later) so the factor follows the
// actual update rate, not TargetFps.
struct CamAnimSnap
{
	bool valid;
	int curFrame;
	int numFrames;
	int holdFrames;
};
CamAnimSnap g_camSnap[3] = {};
bool g_camRescalePending = false;
double g_camSnapScale = 1.0;

uint64_t g_engineCalls = 0;
uint64_t g_logicTicks = 0;
int g_lastFrameLenMs = 0;
DWORD g_lastReport = 0;

double logicHzNow()
{
	return g_logicHz > 0.0 ? g_logicHz : (double)g_opt.logicHz;
}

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
	// The Game.dat image (including its global slots) is mapped for the whole
	// process lifetime; callers validate the returned pointer as needed.
	return *(void**)(g_base + rva);
}

double qpcToMs(const LARGE_INTEGER& t)
{
	return (double)t.QuadPart * 1000.0 / (double)g_qpcFreq.QuadPart;
}

// ---------------------------------------------------------------------------
// Construction-percent interpolation cache (W3DModelDraw::adjustTransformMtx)
// ---------------------------------------------------------------------------
void buildCacheReset()
{
	memset(g_buildCache, 0, sizeof(g_buildCache));
}

BuildCacheEntry* buildFind(void* obj, bool create)
{
	uint32_t idx = (uint32_t)(((uintptr_t)obj >> 4) * 2654435761u) & (kBuildSlots - 1);
	for (int i = 0; i < kBuildSlots; i++)
	{
		BuildCacheEntry& e = g_buildCache[idx];
		if (e.obj == obj)
			return &e;
		if (e.obj == nullptr)
		{
			if (!create)
				return nullptr;
			memset(&e, 0, sizeof(e));
			e.obj = obj;
			return &e;
		}
		idx = (idx + 1) & (kBuildSlots - 1);
	}
	return nullptr;
}

// ---------------------------------------------------------------------------
// Particle interpolation: ParticleSystemManager::update() runs one 30 Hz
// simulation step. Snapshot each particle before/after that step and blend
// the render-visible fields (pos, size, angle, alpha, RGB) between steps.
// ---------------------------------------------------------------------------
// Hot path: pointers come from the live engine particle list (single-threaded
// between updates), so no per-field VirtualQuery here. Callers validate list
// roots once and guard iteration counts.
bool particleReadState(void* p, ParticleState& s)
{
	if (!p)
		return false;
	const char* b = (const char*)p;
	s.px = *(const float*)(b + cfg::kParticlePosXOffset);
	s.py = *(const float*)(b + cfg::kParticlePosXOffset + 4);
	s.pz = *(const float*)(b + cfg::kParticlePosXOffset + 8);
	s.size = *(const float*)(b + cfg::kParticleSizeOffset);
	s.angle = *(const float*)(b + cfg::kParticleAngleOffset);
	s.alpha = *(const float*)(b + cfg::kParticleAlphaOffset);
	s.r = *(const float*)(b + cfg::kParticleColorOffset);
	s.g = *(const float*)(b + cfg::kParticleColorOffset + 4);
	s.b = *(const float*)(b + cfg::kParticleColorOffset + 8);
	return true;
}

// Particle memory pool reuses freed Particle addresses aggressively, so a
// pointer alone cannot tell a survivor from a particle spawned in the same
// update. Identity = owning system + per-system personality + creation frame.
void particleReadId(void* p, ParticleId& id)
{
	const char* b = (const char*)p;
	id.system = *(const uint32_t*)(b + cfg::kParticleSystemPtrOffset);
	id.personality = *(const uint32_t*)(b + cfg::kParticlePersonalityOffset);
	id.createTs = *(const uint32_t*)(b + cfg::kParticleCreateTimeOffset);
}

bool particleIdEqual(const ParticleId& a, const ParticleId& b)
{
	return a.system == b.system && a.personality == b.personality && a.createTs == b.createTs;
}

void particleWriteState(void* p, const ParticleState& s)
{
	if (!p)
		return;
	char* b = (char*)p;
	*(float*)(b + cfg::kParticlePosXOffset) = s.px;
	*(float*)(b + cfg::kParticlePosXOffset + 4) = s.py;
	*(float*)(b + cfg::kParticlePosXOffset + 8) = s.pz;
	*(float*)(b + cfg::kParticleSizeOffset) = s.size;
	*(float*)(b + cfg::kParticleAngleOffset) = s.angle;
	*(float*)(b + cfg::kParticleAlphaOffset) = s.alpha;
	*(float*)(b + cfg::kParticleColorOffset) = s.r;
	*(float*)(b + cfg::kParticleColorOffset + 4) = s.g;
	*(float*)(b + cfg::kParticleColorOffset + 8) = s.b;
}

ParticleState particleLerp(const ParticleState& a, const ParticleState& b, float t)
{
	ParticleState o;
	o.px = a.px + (b.px - a.px) * t;
	o.py = a.py + (b.py - a.py) * t;
	o.pz = a.pz + (b.pz - a.pz) * t;
	o.size = a.size + (b.size - a.size) * t;
	o.angle = a.angle + (b.angle - a.angle) * t;
	o.alpha = a.alpha + (b.alpha - a.alpha) * t;
	o.r = a.r + (b.r - a.r) * t;
	o.g = a.g + (b.g - a.g) * t;
	o.b = a.b + (b.b - a.b) * t;
	return o;
}

bool particleStateDiffers(const ParticleState& a, const ParticleState& b)
{
	return memcmp(&a, &b, sizeof(ParticleState)) != 0;
}

template <typename Fn>
void forEachParticle(void* mgr, Fn&& fn)
{
	if (!mgr || !isReadable((char*)mgr + cfg::kParticleSystemListHeadOffset, 4))
		return;
	void* sentinel = *(void**)((char*)mgr + cfg::kParticleSystemListHeadOffset);
	if (!sentinel || !isReadable(sentinel, 8))
		return;
	void* node = *(void**)sentinel;
	int sysGuard = 0;
	while (node && node != sentinel && sysGuard++ < 8192)
	{
		void* sys = *(void**)((char*)node + 8);
		node = *(void**)node;
		if (!sys)
			continue;
		// Skip drawable-based particle systems (their particles are not drawn by
		// W3DParticleSystemManager::doParticles).
		if (*(const int*)((const char*)sys + cfg::kParticleSystemTypeOffset) == 2)
			continue;
		void* p = *(void**)((char*)sys + cfg::kParticleSystemFirstOffset);
		int pGuard = 0;
		while (p && pGuard++ < 20000)
		{
			void* next = *(void**)((char*)p + cfg::kParticleNextOffset);
			ParticleState st;
			if (particleReadState(p, st))
				fn(p, st);
			p = next;
		}
	}
}

ParticleHashEntry* particleHashFind(void* p, bool insert)
{
	if (insert && g_particleHashCount >= kParticleHashMaxLoad)
		return nullptr; // keep load below 75% so probes stay short
	uint32_t idx = (uint32_t)(((uintptr_t)p >> 4) * 2654435761u) & (kParticleHashSlots - 1);
	for (int i = 0; i < kParticleHashSlots; i++)
	{
		ParticleHashEntry& e = g_particleHash[idx];
		if (e.p == p)
			return &e;
		if (e.p == nullptr)
		{
			if (!insert)
				return nullptr;
			e.p = p;
			g_particleHashCount++;
			return &e;
		}
		idx = (idx + 1) & (kParticleHashSlots - 1);
	}
	return nullptr;
}

void particleRestore()
{
	for (int i = 0; i < g_particleLiveCount; i++)
	{
		ParticleLive& lp = g_particleLive[i];
		if (!lp.dirty)
			continue;
		particleWriteState(lp.p, lp.cur);
		lp.dirty = false;
	}
}

void particleInterpReset()
{
	memset(g_particleLive, 0, sizeof(g_particleLive));
	memset(g_particleHash, 0, sizeof(g_particleHash));
	g_particleHashCount = 0;
	g_particleLiveCount = 0;
	g_particleTracked = 0;
	g_particleBlended = 0;
}

void particleInterpApply(double nowMs, double stepMs)
{
	g_particleBlended = 0;
	for (int i = 0; i < g_particleLiveCount; i++)
	{
		ParticleLive& lp = g_particleLive[i];
		if (lp.dirty)
			continue;
		if (!particleStateDiffers(lp.prev, lp.cur))
			continue;
		double alpha = (nowMs - lp.changeMs) / stepMs;
		if (!(alpha > 0.0))
			alpha = 0.0;
		if (alpha >= 1.0)
			continue;
		particleWriteState(lp.p, particleLerp(lp.prev, lp.cur, (float)alpha));
		lp.dirty = true;
		g_particleBlended++;
	}
}

// --- Laser beam interpolation ----------------------------------------------
// W3DLaserDraw::doDrawModule reads LaserUpdate::m_startPos (+0x10), m_endPos
// (+0x1c), m_dirty (+0x30) and m_currentWidthScalar (+0x48). Those fields are
// refreshed once per logic tick (ParticleUplinkCannonUpdate::update calls
// initLaser every tick; LaserUpdate::clientUpdate runs on tick frames). Blend
// previous/current values while drawing each frame and restore them after.
using LaserDrawFn = void(__fastcall*)(void* self, void* edx, const void* mtx);
LaserDrawFn g_origLaserDraw = nullptr;
constexpr int kLaserSlots = 512;
constexpr uintptr_t kLaserDrawableOffset = 0x0C;       // DrawModule::m_drawable
constexpr uintptr_t kLaserDrawableIdOffset = 0x8C;     // Drawable::m_id
constexpr uintptr_t kDrawableClientUpdateListOffset = 0xC4;
constexpr uintptr_t kLaserUpdateStartOffset = 0x10;
constexpr uintptr_t kLaserUpdateEndOffset = 0x1C;
constexpr uintptr_t kLaserUpdateDirtyOffset = 0x30;
constexpr uintptr_t kLaserUpdateWidthOffset = 0x48;
struct LaserCacheEntry
{
	void* update;
	uint32_t drawableId;
	uint32_t seenGen;
	float prevStart[3];
	float curStart[3];
	float prevEnd[3];
	float curEnd[3];
	float prevWidth;
	float curWidth;
	double changeMs;
};
LaserCacheEntry g_laserCache[kLaserSlots];
int g_laserCount = 0;
uint32_t g_laserGen = 0;
uint32_t g_laserUpdateKey = 0;
bool g_laserBlendLogged = false;

void laserCacheReset()
{
	memset(g_laserCache, 0, sizeof(g_laserCache));
	g_laserCount = 0;
	g_laserGen = 0;
}

void laserFrameBegin()
{
	if (g_laserCount > (kLaserSlots * 3) / 4)
		laserCacheReset();
	g_laserGen++;
	if (g_laserGen == 0)
	{
		laserCacheReset();
		g_laserGen = 1;
	}
}

LaserCacheEntry* laserFind(void* update, bool& inserted)
{
	inserted = false;
	uint32_t idx = (uint32_t)(((uintptr_t)update >> 4) * 2654435761u) & (kLaserSlots - 1);
	for (int i = 0; i < kLaserSlots; i++)
	{
		LaserCacheEntry& e = g_laserCache[idx];
		if (e.update == update)
			return &e;
		if (e.update == nullptr)
		{
			memset(&e, 0, sizeof(e));
			e.update = update;
			g_laserCount++;
			inserted = true;
			return &e;
		}
		idx = (idx + 1) & (kLaserSlots - 1);
	}
	return nullptr;
}

void* findLaserUpdate(void* drawable)
{
	if (!drawable || g_laserUpdateKey == 0)
		return nullptr;
	void** modules = *(void***)((char*)drawable + kDrawableClientUpdateListOffset);
	if (!modules)
		return nullptr;
	typedef uint32_t(__fastcall* ModuleKeyFn)(void*, void*);
	for (int i = 0; i < 16; i++)
	{
		void* mod = modules[i];
		if (!mod)
			break;
		void** vt = *(void***)mod;
		if (!vt)
			break;
		if (((ModuleKeyFn)vt[2])(mod, nullptr) == g_laserUpdateKey)
			return mod;
	}
	return nullptr;
}

void __fastcall HookLaserDraw(void* self, void* edx, const void* mtx)
{
	if (g_activeState != 1 || !self)
	{
		g_origLaserDraw(self, edx, mtx);
		return;
	}
	if (g_laserUpdateKey == 0)
	{
		// The original caches NameKey("LaserUpdate") in a static on first use.
		g_origLaserDraw(self, edx, mtx);
		g_laserUpdateKey = *(const uint32_t*)(g_base + cfg::kLaserUpdateNameKey);
		return;
	}
	void* drawable = *(void**)((char*)self + kLaserDrawableOffset);
	void* update = findLaserUpdate(drawable);
	if (!update)
	{
		g_origLaserDraw(self, edx, mtx);
		return;
	}
	uint32_t drawableId = *(const uint32_t*)((char*)drawable + kLaserDrawableIdOffset);
	bool inserted = false;
	LaserCacheEntry* e = laserFind(update, inserted);
	if (!e)
	{
		g_origLaserDraw(self, edx, mtx);
		return;
	}
	float* start = (float*)((char*)update + kLaserUpdateStartOffset);
	float* end = (float*)((char*)update + kLaserUpdateEndOffset);
	float* width = (float*)((char*)update + kLaserUpdateWidthOffset);
	const bool fresh = inserted || e->drawableId != drawableId || e->seenGen != g_laserGen - 1;
	e->seenGen = g_laserGen;
	e->drawableId = drawableId;
	const double changeMs = g_tickClockValid ? g_tickTimeMs : g_drawNowMs;
	if (fresh)
	{
		memcpy(e->prevStart, start, 12);
		memcpy(e->curStart, start, 12);
		memcpy(e->prevEnd, end, 12);
		memcpy(e->curEnd, end, 12);
		e->prevWidth = e->curWidth = *width;
		e->changeMs = changeMs;
		g_origLaserDraw(self, edx, mtx);
		return;
	}
	if (memcmp(e->curStart, start, 12) != 0 || memcmp(e->curEnd, end, 12) != 0 ||
		e->curWidth != *width)
	{
		const float dx = start[0] - e->curStart[0];
		const float dy = start[1] - e->curStart[1];
		const float dz = start[2] - e->curStart[2];
		const float ex = end[0] - e->curEnd[0];
		const float ey = end[1] - e->curEnd[1];
		const float ez = end[2] - e->curEnd[2];
		bool snap = (dx * dx + dy * dy + dz * dz) > 400.0f * 400.0f ||
			(ex * ex + ey * ey + ez * ez) > 400.0f * 400.0f ||
			fabsf(*width - e->curWidth) > 0.5f;
		if (snap)
		{
			memcpy(e->prevStart, start, 12);
			memcpy(e->curStart, start, 12);
			memcpy(e->prevEnd, end, 12);
			memcpy(e->curEnd, end, 12);
			e->prevWidth = e->curWidth = *width;
		}
		else
		{
			memcpy(e->prevStart, e->curStart, 12);
			memcpy(e->curStart, start, 12);
			memcpy(e->prevEnd, e->curEnd, 12);
			memcpy(e->curEnd, end, 12);
			e->prevWidth = e->curWidth;
			e->curWidth = *width;
		}
		e->changeMs = changeMs;
	}
	const double stepMs = 1000.0 / logicHzNow();
	double alpha = stepMs > 0.0 ? (g_drawNowMs - e->changeMs) / stepMs : 1.0;
	if (!(alpha > 0.0)) alpha = 0.0;
	const bool hasDelta = memcmp(e->prevStart, e->curStart, 12) != 0 ||
		memcmp(e->prevEnd, e->curEnd, 12) != 0 || e->prevWidth != e->curWidth;
	if (alpha >= 1.0 || !hasDelta)
	{
		g_origLaserDraw(self, edx, mtx);
		return;
	}
	const float t = (float)alpha;
	float savedStart[3], savedEnd[3];
	memcpy(savedStart, start, 12);
	memcpy(savedEnd, end, 12);
	const float savedWidth = *width;
	for (int i = 0; i < 3; i++)
	{
		start[i] = e->prevStart[i] + (e->curStart[i] - e->prevStart[i]) * t;
		end[i] = e->prevEnd[i] + (e->curEnd[i] - e->prevEnd[i]) * t;
	}
	*width = e->prevWidth + (e->curWidth - e->prevWidth) * t;
	*(unsigned char*)((char*)update + kLaserUpdateDirtyOffset) = 1;
	g_origLaserDraw(self, edx, mtx);
	memcpy(start, savedStart, 12);
	memcpy(end, savedEnd, 12);
	*width = savedWidth;
	*(unsigned char*)((char*)update + kLaserUpdateDirtyOffset) = 0;
	if (!g_laserBlendLogged)
	{
		g_laserBlendLogged = true;
		logLine("laser: interpolating beam between logic ticks");
	}
}

void __fastcall HookParticleManagerUpdate(void* self, void* edx)
{
	if (g_activeState != 1)
	{
		g_origParticleManagerUpdate(self, edx);
		return;
	}
	// The original early-outs unless TheGameLogic frame changed.
	void* logic = readGlobal(cfg::kTheGameLogic);
	bool willUpdate = false;
	if (logic && isReadable((char*)logic + cfg::kLogicFrameOffset, 4) &&
		self && isReadable((char*)self + cfg::kParticleLastLogicFrameOffset, 4))
	{
		willUpdate = *(const unsigned*)((char*)self + cfg::kParticleLastLogicFrameOffset) !=
			*(const unsigned*)((char*)logic + cfg::kLogicFrameOffset);
	}
	if (!willUpdate)
	{
		g_origParticleManagerUpdate(self, edx);
		return;
	}

	// Restore any interpolated fields before the simulation reads/writes them.
	particleRestore();

	memset(g_particleHash, 0, sizeof(g_particleHash));
	g_particleHashCount = 0;
	forEachParticle(self, [&](void* p, const ParticleState& st) {
		ParticleHashEntry* h = particleHashFind(p, true);
		if (h)
		{
			particleReadId(p, h->id);
			h->state = st;
		}
	});

	g_origParticleManagerUpdate(self, edx);

	const double stepMs = 1000.0 / logicHzNow();
	const double changeMs = g_tickClockValid ? g_tickTimeMs : g_drawNowMs;
	double alpha = (g_drawNowMs - changeMs) / stepMs;
	if (!(alpha > 0.0))
		alpha = 0.0;
	if (alpha > 1.0)
		alpha = 1.0;
	g_particleLiveCount = 0;
	g_particleBlended = 0;

	forEachParticle(self, [&](void* p, const ParticleState& st) {
		if (g_particleLiveCount >= kParticleLiveSlots)
			return;
		ParticleLive& lp = g_particleLive[g_particleLiveCount++];
		lp.p = p;
		lp.cur = st;
		lp.changeMs = changeMs;
		lp.dirty = false;
		ParticleHashEntry* h = particleHashFind(p, false);
		bool sameParticle = false;
		if (h)
		{
			ParticleId id;
			particleReadId(p, id);
			sameParticle = particleIdEqual(h->id, id);
		}
		lp.prev = sameParticle ? h->state : st;
		// Defensive: never interpolate across a teleport/state jump.
		if (sameParticle)
		{
			const float dx = lp.cur.px - lp.prev.px;
			const float dy = lp.cur.py - lp.prev.py;
			const float dz = lp.cur.pz - lp.prev.pz;
			if (dx * dx + dy * dy + dz * dz > 400.0f * 400.0f)
				lp.prev = lp.cur;
		}
		if (alpha < 1.0 && particleStateDiffers(lp.prev, lp.cur))
		{
			particleWriteState(p, particleLerp(lp.prev, lp.cur, (float)alpha));
			lp.dirty = true;
			g_particleBlended++;
		}
	});
	g_particleTracked = g_particleLiveCount;
}

// ---------------------------------------------------------------------------
// Construction-percent interpolation and weapon recoil hooks
// ---------------------------------------------------------------------------
void __fastcall HookAdjustTransform(void* self, void* edx, void* mtx)
{
	void* obj = nullptr;
	float livePct = 0.0f;
	bool patched = false;
	if (g_activeState == 1 && self)
	{
		void* drawable = *(void**)((char*)self + cfg::kModelDrawDrawableOffset);
		if (drawable)
		{
			obj = *(void**)((char*)drawable + 0x88);
			if (obj)
				livePct = *(float*)((char*)obj + cfg::kObjectConstructionPercentOffset);
		}
	}

	// Normal/finished objects use CONSTRUCTION_COMPLETE = -1.0f; only objects
	// actually under construction (0..100) need the interpolation cache.
	if (obj && livePct >= 0.0f && livePct == livePct)
	{
		BuildCacheEntry* e = buildFind(obj, true);
		if (e)
		{
			if (!e->valid)
			{
				e->prev = livePct;
				e->cur = livePct;
				e->changeMs = g_tickClockValid ? g_tickTimeMs : g_drawNowMs;
				e->valid = true;
			}
			else if (livePct != e->cur)
			{
				float diff = livePct - e->cur;
				if (diff < 0.0f)
					diff = -diff;
				if (diff > 35.0f)
				{
					// New object at the same address, load, etc.: snap.
					e->prev = livePct;
					e->cur = livePct;
				}
				else
				{
					e->prev = e->cur;
					e->cur = livePct;
				}
				e->changeMs = g_tickClockValid ? g_tickTimeMs : g_drawNowMs;
			}
			if (e->prev != e->cur)
			{
				const double stepMs = 1000.0 / logicHzNow();
				double alpha = (g_drawNowMs - e->changeMs) / stepMs;
				if (!(alpha > 0.0))
					alpha = 0.0;
				if (alpha < 1.0)
				{
					float interp = e->prev + (e->cur - e->prev) * (float)alpha;
					*(float*)((char*)obj + cfg::kObjectConstructionPercentOffset) = interp;
					patched = true;
				}
			}
		}
	}

	g_origAdjustTransform(self, edx, mtx);

	if (patched)
		*(float*)((char*)obj + cfg::kObjectConstructionPercentOffset) = livePct;
}

void __fastcall HookHandleRecoil(void* self, void* edx)
{
	if (g_activeState != 1 || !self)
	{
		if (self)
			g_origHandleRecoil(self, edx);
		return;
	}
	void* curState = *(void**)((char*)self + kModelDrawCurStateOffset);
	if (!curState || (*(unsigned char*)((char*)curState + 0x103) & 8) == 0)
		return; // original early-out: no barrels in current state

	const double sub = g_recoilSub;
	if (sub >= 0.999)
	{
		g_origHandleRecoil(self, edx);
		return;
	}
	if (!(sub > 0.0001))
	{
		// First active frame (no frame delta yet): keep old tick-only fallback.
		if (g_tickThisUpdate)
			g_origHandleRecoil(self, edx);
		return;
	}

	// Collect active recoil entries (IDLE=0, RECOIL_START=1, RECOIL=2,
	// SETTLE=3). Pre-scale active recoil rates by sub so the original step
	// advances by rate*sub; stored rates are restored after the call.
	g_recoilScaledCount = 0;
	bool anyRecoil = false;
	bool anySettle = false;
	for (int wslot = 0; wslot < 3; wslot++)
	{
		char* vec = (char*)self + kModelDrawRecoilVecOffset + wslot * kRecoilVecStride;
		char* begin = *(char**)vec;
		char* end = *(char**)(vec + 4);
		if (!begin || end <= begin)
			continue;
		const size_t bytes = (size_t)(end - begin);
		if ((bytes % kRecoilEntrySize) != 0)
			continue;
		const int count = (int)(bytes / kRecoilEntrySize);
		for (int i = 0; i < count; i++)
		{
			char* rec = begin + (size_t)i * kRecoilEntrySize;
			const int state = *(int*)rec;
			if (state == 3)
			{
				anySettle = true;
			}
			else if (state == 1 || state == 2)
			{
				anyRecoil = true;
				if (g_recoilScaledCount < kMaxScaledRecoil)
				{
					RecoilScaledEntry& s = g_recoilScaled[g_recoilScaledCount++];
					s.shiftPtr = (float*)(rec + 4);
					s.ratePtr = (float*)(rec + 8);
					s.statePtr = (int*)rec;
					s.prevState = state;
					*s.ratePtr = *s.ratePtr * (float)sub;
				}
			}
		}
	}

	if (!anyRecoil && !anySettle)
	{
		// All barrels idle: no state evolution, just let the original apply
		// the (zero) bone transforms like vanilla.
		g_origHandleRecoil(self, edx);
		return;
	}

	float* modData = (float*)(*(void**)((char*)self + kModelDrawModuleDataOffset));
	if (!modData)
	{
		// Restore any pre-scaled rates; fallback to tick-only.
		for (int i = 0; i < g_recoilScaledCount; i++)
			*g_recoilScaled[i].ratePtr /= (float)sub;
		g_recoilScaledCount = 0;
		if (g_tickThisUpdate)
			g_origHandleRecoil(self, edx);
		return;
	}
	char* md = (char*)modData;
	const float maxRecoil = *(float*)(md + kModelDataMaxRecoilOffset);
	const float oldDamping = *(float*)(md + kModelDataRecoilDampingOffset);
	const float oldSettle = *(float*)(md + kModelDataRecoilSettleOffset);
	float dampEff = oldDamping;
	if (anyRecoil)
	{
		if (oldDamping > 0.0f && oldDamping < 1.0f)
			dampEff = powf(oldDamping, (float)sub);
		else if (oldDamping >= 1.0f)
			dampEff = 1.0f;
		else
			dampEff = 0.0f;
		*(float*)(md + kModelDataRecoilDampingOffset) = dampEff;
	}
	*(float*)(md + kModelDataRecoilSettleOffset) = oldSettle * (float)sub;
	g_origHandleRecoil(self, edx);
	if (anyRecoil)
		*(float*)(md + kModelDataRecoilDampingOffset) = oldDamping;
	*(float*)(md + kModelDataRecoilSettleOffset) = oldSettle;

	// Undo the rate scaling and fix the TINY_RECOIL threshold checks, which
	// saw the sub-scaled rate inside the original.
	const float tiny = 0.01f;
	for (int i = 0; i < g_recoilScaledCount; i++)
	{
		RecoilScaledEntry& s = g_recoilScaled[i];
		const float trueRate = *s.ratePtr / (float)sub;
		*s.ratePtr = trueRate;
		const int newState = *s.statePtr;
		const float shift = *s.shiftPtr;
		if (newState == 3 && s.prevState != 3 && shift < maxRecoil - 1e-4f)
		{
			if (fabsf(trueRate) >= tiny)
				*s.statePtr = s.prevState;
		}
		else if ((newState == 1 || newState == 2) &&
			shift < maxRecoil - 1e-4f && fabsf(trueRate) < tiny)
		{
			*s.statePtr = 3;
		}
	}
	g_recoilScaledCount = 0;
}

void turretCacheRebuild()
{
	static TurretCacheEntry tmp[kTurretSlots];
	memset(tmp, 0, sizeof(tmp));
	int kept = 0;
	for (int i = 0; i < kTurretSlots; i++)
	{
		TurretCacheEntry& e = g_turretCache[i];
		if (e.ai == nullptr)
			continue;
		if (e.seenGen != g_turretGen && e.seenGen != g_turretGen - 1)
			continue; // drop dead AI entries
		uint32_t idx = (uint32_t)((((uintptr_t)e.ai >> 4) * 2654435761u) ^
			((uint32_t)e.turret * 2246822519u)) & (kTurretSlots - 1);
		while (tmp[idx].ai != nullptr)
			idx = (idx + 1) & (kTurretSlots - 1);
		tmp[idx] = e;
		kept++;
	}
	memcpy(g_turretCache, tmp, sizeof(g_turretCache));
	g_turretCount = kept;
}

TurretCacheEntry* turretCacheFind(void* ai, int turret, bool create, bool& fresh)
{
	fresh = false;
	if (create && g_turretCount >= (kTurretSlots * 3) / 4)
		turretCacheRebuild();
	uint32_t idx = (uint32_t)((((uintptr_t)ai >> 4) * 2654435761u) ^
		((uint32_t)turret * 2246822519u)) & (kTurretSlots - 1);
	for (int i = 0; i < kTurretSlots; i++)
	{
		TurretCacheEntry& e = g_turretCache[idx];
		if (e.ai == ai && e.turret == turret)
		{
			if (e.seenGen != g_turretGen && e.seenGen != g_turretGen - 1)
				fresh = true; // AI was not rendered last frame: view changed/recycled
			return &e;
		}
		if (e.ai == nullptr)
		{
			if (!create)
				return nullptr;
			memset(&e, 0, sizeof(e));
			e.ai = ai;
			e.turret = turret;
			g_turretCount++;
			fresh = true;
			return &e;
		}
		idx = (idx + 1) & (kTurretSlots - 1);
	}
	return nullptr;
}

void turretFrameBegin()
{
	if (g_turretGen == 0xFFFFFFFFu)
	{
		memset(g_turretCache, 0, sizeof(g_turretCache));
		g_turretCount = 0;
		g_turretGen = 1;
	}
	else
		g_turretGen++;
}

// AIUpdateInterface::getTurretRotAndPitch(): logic still reads the exact
// values; only calls from W3DModelDraw::handleClientTurretPositioning get
// render interpolation between logic ticks.
unsigned char __fastcall HookGetTurretRotAndPitch(void* self, void* edx, int turret, float* angle, float* pitch)
{
	const unsigned char r = g_origGetTurretRotAndPitch(self, edx, turret, angle, pitch);
	if (g_activeState != 1 || !r || !self || turret < 0 || turret >= 8)
		return r;
	const uintptr_t ret = (uintptr_t)_ReturnAddress();
	if (ret < g_base + kTurretPositioningRva || ret >= g_base + kTurretPositioningEndRva)
		return r;
	if (!angle || !pitch)
		return r;

	bool fresh = false;
	TurretCacheEntry* e = turretCacheFind(self, turret, true, fresh);
	if (!e)
		return r;
	e->seenGen = g_turretGen;
	const float curAngle = *angle;
	const float curPitch = *pitch;
	const double stepMs = 1000.0 / logicHzNow();
	const double changeMs = g_tickClockValid ? g_tickTimeMs : g_drawNowMs;
	if (!e->initialized || fresh)
	{
		e->prevAngle = e->curAngle = curAngle;
		e->prevPitch = e->curPitch = curPitch;
		e->changeMs = changeMs;
		e->initialized = true;
		return r;
	}
	if (curAngle != e->curAngle || curPitch != e->curPitch)
	{
		float da = curAngle - e->curAngle;
		while (da > 3.14159265f) da -= 6.2831853f;
		while (da < -3.14159265f) da += 6.2831853f;
		if (fabsf(da) > 1.2f || fabsf(curPitch - e->curPitch) > 1.2f)
		{
			e->prevAngle = e->curAngle = curAngle;
			e->prevPitch = e->curPitch = curPitch;
		}
		else
		{
			e->prevAngle = e->curAngle;
			e->prevPitch = e->curPitch;
			e->curAngle = curAngle;
			e->curPitch = curPitch;
		}
		e->changeMs = changeMs;
	}
	double alpha = (g_drawNowMs - e->changeMs) / stepMs;
	if (!(alpha > 0.0)) alpha = 0.0;
	if (alpha > 1.0) alpha = 1.0;
	float da = e->curAngle - e->prevAngle;
	while (da > 3.14159265f) da -= 6.2831853f;
	while (da < -3.14159265f) da += 6.2831853f;
	*angle = e->prevAngle + da * (float)alpha;
	*pitch = e->prevPitch + (e->curPitch - e->prevPitch) * (float)alpha;
	return r;
}

// drawTextEntryText(): cancel the per-call caret blink counter increment on
// intermediate render frames so the caret blinks at the vanilla 30 Hz rate.
void __cdecl HookDrawTextEntryText(void* window, void* instData, int textColor, int textDropColor,
	int compositeColor, int compositeDropColor, int x, int y, int width, int fontHeight)
{
	g_origDrawTextEntryText(window, instData, textColor, textDropColor,
		compositeColor, compositeDropColor, x, y, width, fontHeight);
	if (g_activeState == 1 && !g_tickThisUpdate)
	{
		unsigned char* counter = (unsigned char*)(g_base + cfg::kTextEntryBlinkCounter);
		(*counter)--;
	}
}

void logHookFailure(const char* name, void* target, MH_STATUS st)
{
	const unsigned char* b = (const unsigned char*)target;
	logLine("hook %s: failed, MH status %d, target=0x%08x bytes=%02x %02x %02x %02x %02x %02x",
		name, (int)st, (uintptr_t)target, b[0], b[1], b[2], b[3], b[4], b[5]);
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

	const double updatesPerSec = g_engineCalls * 1000.0 / elapsed;
	if (g_activeState == 1 && g_measuredRate > 0.0)
	{
		if (g_measuredRate < (double)g_opt.targetFps * 0.75)
		{
			if (!g_lowRateHintLogged)
			{
				g_lowRateHintLogged = true;
				logLine("note: update rate %.1f/s is below TargetFps=%d; another limiter is active "
					"(e.g. GenTool FPS Limit in its Insert menu, or vsync)",
					updatesPerSec, g_opt.targetFps);
			}
		}
		else
		{
			g_lowRateHintLogged = false;
		}
	}

	logLine("loop: %.1f updates/s, %.1f logic ticks/s, %.1f draws/s, active=%d, animMs=%.0f, paused=%d, interp=%d/%d, parts=%d/%d, rate=%.1f",
		updatesPerSec,
		g_logicTicks * 1000.0 / elapsed, g_syncCalls * 1000.0 / elapsed,
		g_activeState, g_animTimeMs, g_dbgPaused,
		interp::trackedCount(), interp::blendedLastFrame(),
		g_particleTracked, g_particleBlended, g_measuredRate);

	g_engineCalls = 0;
	g_logicTicks = 0;
	g_syncCalls = 0;
	g_lastReport = now;
}

void* currentView()
{
	void* display = readGlobal(cfg::kTheDisplay);
	if (!display || !isReadable((char*)display + 0x1C, 4))
		return nullptr;
	void* view = *(void**)((char*)display + 0x18);
	if (!view || !isReadable((char*)view + cfg::kViewScrollAmountCutoffOffset, 4))
		return nullptr;
	return view;
}

void saveScrollValues(char* gd)
{
	if (g_scrollSaved || !gd)
		return;
	g_vanillaHScroll = *(float*)(gd + cfg::kHorizontalScrollSpeedFactorOffset);
	g_vanillaVScroll = *(float*)(gd + cfg::kVerticalScrollSpeedFactorOffset);
	g_vanillaScrollCutoff = *(float*)(gd + cfg::kScrollAmountCutoffOffset);
	g_vanillaCameraAdjust = *(float*)(gd + cfg::kCameraAdjustSpeedOffset);
	if (void* view = currentView())
	{
		g_vanillaViewCutoff = *(float*)((char*)view + cfg::kViewScrollAmountCutoffOffset);
		g_viewCutoffSaved = true;
	}
	g_scrollSaved = true;
}

void restoreScrollValues(char* gd)
{
	if (!g_scrollSaved || !gd)
		return;
	*(float*)(gd + cfg::kHorizontalScrollSpeedFactorOffset) = g_vanillaHScroll;
	*(float*)(gd + cfg::kVerticalScrollSpeedFactorOffset) = g_vanillaVScroll;
	*(float*)(gd + cfg::kScrollAmountCutoffOffset) = g_vanillaScrollCutoff;
	*(float*)(gd + cfg::kCameraAdjustSpeedOffset) = g_vanillaCameraAdjust;
	if (g_viewCutoffSaved)
	{
		if (void* view = currentView())
			*(float*)((char*)view + cfg::kViewScrollAmountCutoffOffset) = g_vanillaViewCutoff;
	}
	g_viewCutoffSaved = false;
	g_scrollSaved = false;
}

// --- Camera height / zoom-out (GlobalData INI table: CameraHeight=+0x174,
// MaxCameraHeight=+0x178, MinCameraHeight=+0x17C, DrawEntireTerrain=+0x3F).
// W3DView (base pointer from currentView()) caches its max camera height at
// view+0x38 when the view is initialized and the zoom target is clamped to it.
void saveCameraValues(char* gd)
{
	if (g_camSaved || g_camRejected || !gd || g_opt.maxCameraHeight <= 0)
		return;
	if (!isReadable(gd + cfg::kMaxCameraHeightOffset, 4) ||
		!isReadable(gd + cfg::kDrawEntireTerrainOffset, 1))
		return;
	const float maxH = *(float*)(gd + cfg::kMaxCameraHeightOffset);
	if (!(maxH > 50.0f && maxH < 5000.0f))
	{
		g_camRejected = true;
		logLine("camera: unexpected MaxCameraHeight %.2f at GlobalData+0x%x; zoom-out skipped",
			maxH, cfg::kMaxCameraHeightOffset);
		return;
	}
	g_vanillaMaxCameraHeight = maxH;
	if (!g_vanillaDrawCaptured)
	{
		g_vanillaDrawEntireTerrain = (unsigned char)gd[cfg::kDrawEntireTerrainOffset];
		g_vanillaDrawCaptured = true;
	}
	g_camSaved = true;

	if (void* view = currentView())
	{
		if (isReadable((char*)view + cfg::kViewMaxCameraHeightOffset, 4))
		{
			const float viewMax = *(float*)((char*)view + cfg::kViewMaxCameraHeightOffset);
			if (viewMax > 50.0f && viewMax < 5000.0f)
			{
				g_camViewPtr = view;
				g_vanillaViewMaxCameraHeight = viewMax;
				g_viewMaxScale = viewMax / maxH;
				g_viewMaxSaved = true;
			}
		}
	}
	if (!g_camLogged)
	{
		g_camLogged = true;
		logLine("camera: MaxCameraHeight %.1f -> %d, DrawEntireTerrain=%d%s",
			g_vanillaMaxCameraHeight, g_opt.maxCameraHeight,
			g_opt.drawEntireTerrain ? 1 : 0,
			g_viewMaxSaved ? " (view limit scaled)" : "");
	}
}

void updateCameraHeight(char* gd)
{
	if (!gd || !g_camSaved || g_opt.maxCameraHeight <= 0)
		return;
	*(float*)(gd + cfg::kMaxCameraHeightOffset) = (float)g_opt.maxCameraHeight;
	if (g_opt.drawEntireTerrain)
		gd[cfg::kDrawEntireTerrainOffset] = 1;
}

void restoreCameraHeight(char* gd)
{
	if (gd && g_camSaved)
	{
		*(float*)(gd + cfg::kMaxCameraHeightOffset) = g_vanillaMaxCameraHeight;
		gd[cfg::kDrawEntireTerrainOffset] = (char)g_vanillaDrawEntireTerrain;
	}
	if (g_viewMaxSaved)
	{
		if (void* view = currentView())
		{
			if (view == g_camViewPtr &&
				isReadable((char*)view + cfg::kViewMaxCameraHeightOffset, 4))
				*(float*)((char*)view + cfg::kViewMaxCameraHeightOffset) =
					g_vanillaViewMaxCameraHeight;
		}
	}
	g_camSaved = false;
	g_camRejected = false;
	g_camViewPtr = nullptr;
	g_viewMaxSaved = false;
}

// Apply the configured camera limit to the view passed to W3DView::update
// (self = view base + 0x7C). Called before the original update so the game's
// own zoom input clamps against the new limit.
void applyCameraToView(void* self)
{
	if (!self || g_opt.maxCameraHeight <= 0 || g_camRejected)
		return;
	char* view = (char*)self - cfg::kViewUpdateSelfOffset;
	if (!isReadable(view + cfg::kViewMaxCameraHeightOffset, 4) ||
		!isReadable(view + cfg::kViewMinCameraHeightOffset, 4))
		return;

	if (g_activeState == 1 && g_camSaved)
	{
		if (!g_viewMaxSaved || g_camViewPtr != view)
		{
			// View created while active already saw the overridden GlobalData
			// limit; recover its scale factor (widescreen adjustments).
			const float cur = *(float*)(view + cfg::kViewMaxCameraHeightOffset);
			float scale = 1.0f;
			if (cur > 50.0f && cur < 5000.0f)
				scale = cur / (float)g_opt.maxCameraHeight;
			if (!(scale > 0.1f && scale < 10.0f))
				scale = 1.0f;
			g_camViewPtr = view;
			g_viewMaxScale = scale;
			g_vanillaViewMaxCameraHeight = g_vanillaMaxCameraHeight * scale;
			g_viewMaxSaved = true;
		}
		float target = (float)g_opt.maxCameraHeight * g_viewMaxScale;
		const float minH = *(float*)(view + cfg::kViewMinCameraHeightOffset);
		if (minH > 0.0f && target < minH)
			target = minH;
		*(float*)(view + cfg::kViewMaxCameraHeightOffset) = target;
	}
	else if (g_viewMaxSaved && g_camViewPtr == view)
	{
		*(float*)(view + cfg::kViewMaxCameraHeightOffset) = g_vanillaViewMaxCameraHeight;
		g_viewMaxSaved = false;
	}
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
	const double hz = logicHzNow();
	if (rate < hz)
		rate = hz;
	const float factor = (float)(hz / rate);
	*(float*)(gd + cfg::kHorizontalScrollSpeedFactorOffset) = g_vanillaHScroll * factor;
	*(float*)(gd + cfg::kVerticalScrollSpeedFactorOffset) = g_vanillaVScroll * factor;
	*(float*)(gd + cfg::kScrollAmountCutoffOffset) = g_vanillaScrollCutoff * factor;
	// W3DView copies the cutoff once in init() and settles zoom with
	// cameraAdjustSpeed per update call; scale both so vanilla timing is kept.
	*(float*)(gd + cfg::kCameraAdjustSpeedOffset) = g_vanillaCameraAdjust * factor;
	if (!g_viewCutoffSaved)
	{
		// The view may be created after the first activation (intro movies).
		if (void* view = currentView())
		{
			g_vanillaViewCutoff = *(float*)((char*)view + cfg::kViewScrollAmountCutoffOffset);
			g_viewCutoffSaved = true;
		}
	}
	if (g_viewCutoffSaved)
	{
		if (void* view = currentView())
			*(float*)((char*)view + cfg::kViewScrollAmountCutoffOffset) = g_vanillaViewCutoff * factor;
	}
}

// Promotion rank symbol ("LevelGainAnimation"): InGameUI::preDraw calls
// updateAndDrawWorldAnimations on every rendered frame and adds zRise/30 per
// call, so at 240 FPS the symbol shot up 8x faster. Scale the GlobalData value
// the animation is created from; animation frames/fade/expiry already use
// logic frames. Table entry "LevelGainAnimationZRise" (VA 0x9449C0) gives the
// offset GlobalData+0x1F4.
void updateLevelGainZRise(char* gd)
{
	if (!gd)
		return;
	if (!g_levelGainSaved)
	{
		if (g_levelGainRejected)
			return;
		float* field = (float*)(gd + cfg::kLevelGainAnimationZRiseOffset);
		if (!isReadable(field, 4))
			return;
		const float value = *field;
		if (!(value >= 0.0f && value <= 1000.0f))
		{
			g_levelGainRejected = true;
			logLine("levelGainZRise: unexpected value %.3f at GlobalData+0x%x; scaling skipped",
				value, cfg::kLevelGainAnimationZRiseOffset);
			return;
		}
		g_vanillaLevelGainZRise = value;
		g_levelGainSaved = true;
		logLine("levelGainZRise=%.2f (promotion animation rise scaled to render rate)", value);
	}
	double rate = g_measuredRate;
	const double hz = logicHzNow();
	if (!(rate > hz))
		rate = hz;
	*(float*)(gd + cfg::kLevelGainAnimationZRiseOffset) =
		(float)(g_vanillaLevelGainZRise * (hz / rate));
}

void restoreLevelGainZRise(char* gd)
{
	if (gd && g_levelGainSaved)
		*(float*)(gd + cfg::kLevelGainAnimationZRiseOffset) = g_vanillaLevelGainZRise;
	g_levelGainSaved = false;
}

// W3DView::update() camera shake: decays m_shakeIntensity by 0.75 and flips
// the angle cos/sin signs on every call (written for 30 Hz updates). While
// active, remember the pre-tick shake state on logic ticks and replay it on
// intermediate frames, restoring the post-tick state afterwards, so the camera
// holds each vanilla 30 Hz shake step.
void __fastcall HookViewUpdate(void* self, void* edx)
{
	if (self)
		applyCameraToView(self);
	if (g_activeState != 1 || !self)
	{
		g_shakePrevValid = false;
		g_origViewUpdate(self, edx);
		return;
	}
	float* cosPtr = (float*)((char*)self + kViewShakeCosOffset);
	float* sinPtr = (float*)((char*)self + kViewShakeSinOffset);
	float* intensityPtr = (float*)((char*)self + kViewShakeIntensityOffset);
	if (g_tickThisUpdate)
	{
		g_shakePrevCos = *cosPtr;
		g_shakePrevSin = *sinPtr;
		g_shakePrevIntensity = *intensityPtr;
		g_shakePrevValid = true;
		g_origViewUpdate(self, edx);
		return;
	}
	if (!g_shakePrevValid)
	{
		g_origViewUpdate(self, edx);
		return;
	}
	const float postCos = *cosPtr;
	const float postSin = *sinPtr;
	const float postIntensity = *intensityPtr;
	*cosPtr = g_shakePrevCos;
	*sinPtr = g_shakePrevSin;
	*intensityPtr = g_shakePrevIntensity;
	g_origViewUpdate(self, edx);
	*cosPtr = postCos;
	*sinPtr = postSin;
	*intensityPtr = postIntensity;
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
				g_animTimeMs += dtMs * (logicHzNow() / (double)cfg::kLogicHz);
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

	*(unsigned int*)(g_base + cfg::kLastFrame) = 0xFFFFFFFF;
	laserFrameBegin();

	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	const double nowMs = qpcToMs(now);
	g_drawNowMs = nowMs;
	if (g_recoilClockValid)
	{
		double dtMs = nowMs - g_lastRecoilDrawMs;
		if (dtMs < 0.0) dtMs = 0.0;
		if (dtMs > 100.0) dtMs = 100.0;
		double sub = dtMs * logicHzNow() / 1000.0;
		if (sub > 1.0) sub = 1.0;
		g_recoilSub = sub;
	}
	else
	{
		g_recoilClockValid = true;
		g_recoilSub = 0.0;
	}
	g_lastRecoilDrawMs = nowMs;
	const double stepMs = 1000.0 / logicHzNow();
	turretFrameBegin();
	particleInterpApply(nowMs, stepMs);
	if (g_origInverseClock)
	{
		for (int i = 0; i < g_clockCount; i++)
		{
			ClockEntry& e = g_clocks[i];
			if (e.gen != g_clockGen || !isReadable(e.win, 4))
				continue;
			int percent = e.curPercent;
			if (e.prevPercent != e.curPercent)
			{
				double alpha = (nowMs - e.changeMs) / stepMs;
				if (!(alpha > 0.0))
					alpha = 0.0;
				if (alpha > 1.0)
					alpha = 1.0;
				percent = e.prevPercent + (int)((e.curPercent - e.prevPercent) * alpha);
			}
			g_origInverseClock(e.win, percent, e.color);
		}
	}
	interp::begin(g_base, nowMs, g_tickClockValid ? g_tickTimeMs : nowMs, stepMs);

	g_origDraw(self, edx);

	interp::end();
	particleRestore();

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

// W3DView::updateCameraMovements() note: W3DView::update also draws all
// drawables, so the view update cannot be throttled. TheW3DFrameLengthInMsec
// is fed the real frame delta while active (waypoint paths advance in real
// time); frame-counted rotate/pitch/zoom commands started during loading
// (33 ms units) are rescaled on activation by rescaleViewCameraAnimations().

// GameWindowTransitionsHandler::update(): UI transition groups advance
// m_currentFrame++ per call (menu/button/window transitions, assumed 30 Hz).
void __fastcall HookTransitionsUpdate(void* self, void* edx)
{
	if (g_activeState == 1 && !g_tickThisUpdate)
		return;
	g_origTransitionsUpdate(self, edx);
}

void __fastcall HookUpdateTopplingTree(void* self, void* edx, void* tree)
{
	if (g_activeState == 1 && !g_tickThisUpdate)
		return;
	g_origUpdateTopplingTree(self, edx, tree);
}

void snapshotTreeMotions(void* self)
{
	g_treeSnapshotCount = 0;
	if (!isReadable((char*)self + kTreeCountOffset, 4))
		return;
	const int count = *(const int*)((char*)self + kTreeCountOffset);
	if (count <= 0 || count > kMaxTrees ||
		!isReadable((char*)self + kTreesOffset, (size_t)count * kTreeArraySize))
		return;
	const char* base = (const char*)self + kTreesOffset;
	for (int i = 0; i < count; i++)
	{
		const char* t = base + (size_t)i * kTreeArraySize;
		const int treeType = *(const int*)(t + kTreeTypeOffset);
		const int state = *(const int*)(t + kTreeToppleStateOffset);
		const float pushDelta = *(const float*)(t + kTreePushAsideDeltaOffset);
		if (treeType < 0 || (state == 0 && pushDelta == 0.0f))
			continue;
		TreeMotionSnapshot& s = g_treeSnapshots[g_treeSnapshotCount++];
		s.index = i;
		s.locationZ = *(const float*)(t + kTreeLocationZOffset);
		s.pushAside = *(const float*)(t + kTreePushAsideOffset);
		s.pushAsideDelta = pushDelta;
		s.angularVelocity = *(const float*)(t + kTreeAngVelOffset);
		s.angularAccumulation = *(const float*)(t + kTreeAngAccumOffset);
		s.sinkFramesLeft = *(const unsigned int*)(t + kTreeSinkFramesOffset);
		s.toppleState = state;
		memcpy(s.mtx, t + kTreeMtxOffset, sizeof(s.mtx));
	}
}

void restoreTreeMotions(void* self)
{
	if (g_treeSnapshotCount <= 0)
		return;
	char* base = (char*)self + kTreesOffset;
	for (int i = 0; i < g_treeSnapshotCount; i++)
	{
		const TreeMotionSnapshot& s = g_treeSnapshots[i];
		char* t = base + (size_t)s.index * kTreeArraySize;
		*(float*)(t + kTreeLocationZOffset) = s.locationZ;
		*(float*)(t + kTreePushAsideOffset) = s.pushAside;
		*(float*)(t + kTreePushAsideDeltaOffset) = s.pushAsideDelta;
		*(float*)(t + kTreeAngVelOffset) = s.angularVelocity;
		*(float*)(t + kTreeAngAccumOffset) = s.angularAccumulation;
		*(unsigned int*)(t + kTreeSinkFramesOffset) = s.sinkFramesLeft;
		*(int*)(t + kTreeToppleStateOffset) = s.toppleState;
		memcpy(t + kTreeMtxOffset, s.mtx, sizeof(s.mtx));
	}
	g_treeSnapshotCount = 0;
}

void __fastcall HookTreeDraw(void* self, void* edx, void* camera, void* lights)
{
	if (g_activeState != 1 || !self ||
		!isReadable((char*)self + kTreeSwayStepOffset, kTreeSwayTypes * 4))
	{
		g_origTreeDraw(self, edx, camera, lights);
		return;
	}
	const bool freezeMotion = !g_tickThisUpdate;
	if (freezeMotion)
		snapshotTreeMotions(self);

	double rate = g_measuredRate;
	const double hz = logicHzNow();
	if (rate < hz)
		rate = hz;
	const float factor = (float)(hz / rate);
	bool scaled = factor < 0.999f;
	float oldSteps[kTreeSwayTypes];
	float scaledSteps[kTreeSwayTypes];
	float* stepPtr = (float*)((char*)self + kTreeSwayStepOffset);
	if (scaled)
	{
		for (int i = 0; i < kTreeSwayTypes; i++)
		{
			oldSteps[i] = stepPtr[i];
			scaledSteps[i] = oldSteps[i] * factor;
			stepPtr[i] = scaledSteps[i];
		}
	}

	g_origTreeDraw(self, edx, camera, lights);

	if (scaled)
	{
		// If updateSway ran inside the call it replaced the array with fresh
		// unscaled base steps; keep those. Otherwise restore the base steps.
		bool unchanged = true;
		for (int i = 0; i < kTreeSwayTypes; i++)
		{
			if (stepPtr[i] != scaledSteps[i])
			{
				unchanged = false;
				break;
			}
		}
		if (unchanged)
		{
			for (int i = 0; i < kTreeSwayTypes; i++)
				stepPtr[i] = oldSteps[i];
		}
	}
	if (freezeMotion)
		restoreTreeMotions(self);
}

// InGameUI::update(): run once per logic tick while active (vanilla 30 Hz).
void __fastcall HookInGameUIUpdate(void* self, void* edx)
{
	if (g_activeState == 1 && !g_tickThisUpdate)
		return;
	if (g_activeState == 1)
	{
		g_clockGen++;
		if (g_clockGen == 0)
			g_clockGen = 1;
	}
	g_origInGameUIUpdate(self, edx);
	if (g_activeState == 1)
	{
		int w = 0;
		for (int i = 0; i < g_clockCount; i++)
		{
			if (g_clocks[i].gen == g_clockGen)
				g_clocks[w++] = g_clocks[i];
		}
		g_clockCount = w;
	}
}

void __cdecl HookInverseClock(void* win, int percent, unsigned int color)
{
	g_origInverseClock(win, percent, color);
	if (g_activeState != 1 || !win)
		return;
	const double changeMs = g_tickClockValid ? g_tickTimeMs : g_drawNowMs;
	for (int i = 0; i < g_clockCount; i++)
	{
		ClockEntry& e = g_clocks[i];
		if (e.win == win)
		{
			if (percent != e.curPercent)
			{
				e.prevPercent = e.curPercent;
				e.curPercent = percent;
				e.changeMs = changeMs;
			}
			e.color = color;
			e.gen = g_clockGen;
			return;
		}
	}
	if (g_clockCount < kMaxClocks)
	{
		ClockEntry& e = g_clocks[g_clockCount++];
		e.win = win;
		e.prevPercent = percent;
		e.curPercent = percent;
		e.changeMs = changeMs;
		e.color = color;
		e.gen = g_clockGen;
	}
}

// Keyboard input: poll keys and emit raw key messages once per logic tick so
// m_inputFrame-based auto-repeat stays at vanilla speed (30 Hz).
void __fastcall HookKeyboardUpdate(void* self, void* edx)
{
	if (g_activeState == 1 && !g_tickThisUpdate)
		return;
	g_origKeyboardUpdate(self, edx);
}

void __fastcall HookKeyboardStream(void* self, void* edx)
{
	if (g_activeState == 1 && !g_tickThisUpdate)
		return;
	g_origKeyboardStream(self, edx);
}

void physCacheReset()
{
	memset(g_physCache, 0, sizeof(g_physCache));
	g_physCount = 0;
}

PhysCacheEntry* physFind(void* drawable, uint32_t drawableId, bool create)
{
	if (create && g_physCount >= (kPhysSlots * 3) / 4)
	{
		// Rare in huge scenes: rebuild instead of probing a nearly full table.
		// Entries repopulate on the following ticks.
		memset(g_physCache, 0, sizeof(g_physCache));
		g_physCount = 0;
	}
	uint32_t idx = (uint32_t)(((uintptr_t)drawable >> 4) * 2654435761u) & (kPhysSlots - 1);
	for (int i = 0; i < kPhysSlots; i++)
	{
		PhysCacheEntry& e = g_physCache[idx];
		if (e.drawable == drawable)
		{
			if (e.drawableId != drawableId)
			{
				// Drawable address recycled for a new unit.
				memset(&e, 0, sizeof(e));
				e.drawable = drawable;
				e.drawableId = drawableId;
			}
			return &e;
		}
		if (e.drawable == nullptr)
		{
			if (!create)
				return nullptr;
			memset(&e, 0, sizeof(e));
			e.drawable = drawable;
			e.drawableId = drawableId;
			g_physCount++;
			return &e;
		}
		idx = (idx + 1) & (kPhysSlots - 1);
	}
	return nullptr;
}

// Drawable::calcPhysicsXform(PhysicsXformInfo&): client-only spring/damper
// simulation for vehicle body wobble (wheels, treads, hover, thrust). It is
// called from Drawable::draw once per rendered frame and integrates its state
// per call, so at 240 FPS the wobble runs 8x too fast. Run the simulation once
// per logic tick, then interpolate the 4 output floats between ticks for
// smooth rendering.
unsigned char __fastcall HookCalcPhysicsXform(void* self, void* edx, void* info)
{
	if (g_activeState != 1)
		return g_origCalcPhysicsXform(self, edx, info);

	const uint32_t drawableId = self ? *(const uint32_t*)((const char*)self + kPhysDrawableIdOffset) : 0;
	if (!g_tickThisUpdate)
	{
		PhysCacheEntry* e = physFind(self, drawableId, false);
		if (!e || !e->valid)
			return 0;
		double alpha = (g_drawNowMs - e->changeMs) / (1000.0 / logicHzNow());
		if (!(alpha > 0.0)) alpha = 0.0;
		if (alpha > 1.0) alpha = 1.0;
		float out[4];
		for (int i = 0; i < 4; i++)
			out[i] = e->prev[i] + (e->cur[i] - e->prev[i]) * (float)alpha;
		memcpy(info, out, sizeof(out));
		return 1;
	}

	float next[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	const unsigned char r = g_origCalcPhysicsXform(self, edx, next);
	PhysCacheEntry* e = physFind(self, drawableId, true);
	if (!e)
	{
		if (r)
			memcpy(info, next, sizeof(next));
		return r;
	}
	if (!r)
	{
		e->valid = false;
		return r;
	}
	if (e->valid && memcmp(next, e->cur, sizeof(next)) != 0)
	{
		memcpy(e->prev, e->cur, sizeof(next));
		memcpy(e->cur, next, sizeof(next));
	}
	else if (!e->valid)
	{
		memcpy(e->prev, next, sizeof(next));
		memcpy(e->cur, next, sizeof(next));
		e->valid = true;
	}
	else
	{
		memcpy(e->prev, e->cur, sizeof(next));
	}
	e->changeMs = g_drawNowMs;
	memcpy(info, e->prev, sizeof(next));
	return 1;
}

// Scripted camera animations (rotate, pitch, zoom) are frame-counted: commands
// compute numFrames from TheW3DFrameLengthInMsec and advance curFrame++ per
// W3DView::updateCameraMovements call. Offsets found in the *CameraOneFrame
// disassemblies (0x770FC0 / 0x771440 / 0x7714E0).
char* cameraAnimationView()
{
	void* display = readGlobal(cfg::kTheDisplay);
	if (!display || !isReadable((char*)display + 0x1C, 4))
		return nullptr;
	void* view = *(void**)((char*)display + 0x18); // Display::m_viewList
	if (!view || !isReadable(view, 0x138))
		return nullptr;
	return (char*)view;
}

double clampCameraRescale(double scale)
{
	if (scale < 0.05) scale = 0.05;
	if (scale > 100.0) scale = 100.0;
	return scale;
}

// Convert every in-progress camera command from 33 ms frame units to the
// current frame rate (or back).
void rescaleViewCameraAnimations(double scale)
{
	if (!(scale > 0.0) || scale == 1.0)
		return;
	scale = clampCameraRescale(scale);
	char* v = cameraAnimationView();
	if (!v)
		return;

	// m_zcInfo (zoom): curFrame +0x118, numFrames +0x114, active +0x134
	if (v[0x134])
	{
		*(int*)(v + 0x118) = (int)(*(int*)(v + 0x118) * scale);
		*(int*)(v + 0x114) = (int)(*(int*)(v + 0x114) * scale);
	}
	// m_pcInfo (pitch): curFrame +0xF0, numFrames +0xEC, active +0x110
	if (v[0x110])
	{
		*(int*)(v + 0xF0) = (int)(*(int*)(v + 0xF0) * scale);
		*(int*)(v + 0xEC) = (int)(*(int*)(v + 0xEC) * scale);
	}
	// m_rcInfo (rotate): curFrame +0xBC, numFrames +0xB8, hold +0xC8, active +0xE8
	if (v[0xE8])
	{
		*(int*)(v + 0xBC) = (int)(*(int*)(v + 0xBC) * scale);
		*(int*)(v + 0xB8) = (int)(*(int*)(v + 0xB8) * scale);
		*(int*)(v + 0xC8) = (int)(*(int*)(v + 0xC8) * scale);
	}
}

// Remember the 33 ms-unit camera commands running when active mode starts.
void captureCameraAnimations()
{
	memset(g_camSnap, 0, sizeof(g_camSnap));
	g_camRescalePending = false;
	char* v = cameraAnimationView();
	if (!v)
		return;
	if (v[0x134])
	{
		g_camSnap[0].valid = true;
		g_camSnap[0].curFrame = *(int*)(v + 0x118);
		g_camSnap[0].numFrames = *(int*)(v + 0x114);
		g_camRescalePending = true;
	}
	if (v[0x110])
	{
		g_camSnap[1].valid = true;
		g_camSnap[1].curFrame = *(int*)(v + 0xF0);
		g_camSnap[1].numFrames = *(int*)(v + 0xEC);
		g_camRescalePending = true;
	}
	if (v[0xE8])
	{
		g_camSnap[2].valid = true;
		g_camSnap[2].curFrame = *(int*)(v + 0xBC);
		g_camSnap[2].numFrames = *(int*)(v + 0xB8);
		g_camSnap[2].holdFrames = *(int*)(v + 0xC8);
		g_camRescalePending = true;
	}
}

// Correct the captured commands once the real frame interval is known: they
// were first rescaled at activation with the nominal TargetFps factor. Only
// commands still showing that rescaled numFrames are touched (finished or
// replaced by commands started while active are skipped).
void applyCapturedCameraAnimationRescale(double scale)
{
	if (!(scale > 0.0))
		return;
	scale = clampCameraRescale(scale);
	if (fabs(scale - g_camSnapScale) <= 0.02 * g_camSnapScale)
		return; // activation factor was already close enough
	char* v = cameraAnimationView();
	if (!v)
		return;
	static const int kCurOff[3] = {0x118, 0xF0, 0xBC};
	static const int kNumOff[3] = {0x114, 0xEC, 0xB8};
	static const int kActiveOff[3] = {0x134, 0x110, 0xE8};
	for (int i = 0; i < 3; i++)
	{
		const CamAnimSnap& s = g_camSnap[i];
		if (!s.valid || !v[kActiveOff[i]])
			continue;
		const int curNow = *(int*)(v + kCurOff[i]);
		const int numNow = *(int*)(v + kNumOff[i]);
		const int curStart = (int)((double)s.curFrame * g_camSnapScale);
		const int expectedNum = (int)((double)s.numFrames * g_camSnapScale);
		const int elapsed = curNow - curStart;
		if (numNow != expectedNum || elapsed < 0 || elapsed > 4)
			continue;
		const int scaledCur = (int)((double)s.curFrame * scale + 0.5) + elapsed;
		int scaledNum = (int)((double)s.numFrames * scale + 0.5);
		if (scaledNum <= scaledCur)
			scaledNum = scaledCur + 1;
		*(int*)(v + kCurOff[i]) = scaledCur;
		*(int*)(v + kNumOff[i]) = scaledNum;
		if (i == 2)
		{
			int hold = (int)((double)s.holdFrames * scale + 0.5);
			if (hold < 0) hold = 0;
			*(int*)(v + 0xC8) = hold;
		}
	}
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
			// Vanilla advances 33 ms per engine update (30 Hz at default speed).
			g_waveAccum += dtMs * (33.0 * logicHzNow() / 1000.0);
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

// GenTool's d3d8.dll proxy verifies the Game.dat image (headers + .text)
// incrementally on a worker thread against an XOR-0xAA encoded snapshot kept
// in its heap, and blacks out the game when a runtime code patch makes the
// snapshot and live image disagree. Locate that check structure in the
// GenTool module and keep the snapshot bytes covering our hook patches in
// sync with the live game code.
uintptr_t g_genCheckStart = 0;
uintptr_t g_genCheckEnd = 0;
uint32_t g_genExpectedBase = 0;
uint32_t g_genExpectedEnd = 0;
unsigned char* g_genCheckObj = nullptr;
uintptr_t g_genModuleBase = 0;
size_t g_genModuleSize = 0;
bool g_genModuleFound = false;
bool g_genObjectFound = false;
int g_genPollAttempts = 0;
DWORD g_lastGenPoll = 0;
DWORD g_lastGenSync = 0;

bool pathEndsWithD3d8(const char* path)
{
	if (!path)
		return false;
	const char* base = path;
	for (const char* p = path; *p; ++p)
		if (*p == '\\' || *p == '/')
			base = p + 1;
	return _stricmp(base, "d3d8.dll") == 0;
}

bool findGenToolModule(uintptr_t& modBase, size_t& modSize)
{
	char exe[MAX_PATH] = {0};
	if (!GetModuleFileNameA((HMODULE)g_base, exe, MAX_PATH))
		return false;
	char* slash = strrchr(exe, '\\');
	if (!slash)
		return false;
	*slash = 0;
	HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
	if (snap == INVALID_HANDLE_VALUE)
		return false;
	MODULEENTRY32 me = {};
	me.dwSize = sizeof(me);
	bool found = false;
	if (Module32First(snap, &me))
	{
		do
		{
			if (!pathEndsWithD3d8(me.szExePath))
				continue;
			char dir[MAX_PATH];
			lstrcpynA(dir, me.szExePath, MAX_PATH);
			char* s = strrchr(dir, '\\');
			if (s)
				*s = 0;
			if (_stricmp(dir, exe) == 0)
			{
				modBase = (uintptr_t)me.modBaseAddr;
				modSize = me.modBaseSize;
				found = true;
				break;
			}
		} while (Module32Next(snap, &me));
	}
	CloseHandle(snap);
	return found;
}

bool findGenCheckObject(uintptr_t modBase, size_t modSize)
{
	uintptr_t addr = modBase;
	const uintptr_t modEnd = modBase + modSize;
	while (addr < modEnd)
	{
		MEMORY_BASIC_INFORMATION mbi;
		if (!VirtualQuery((void*)addr, &mbi, sizeof(mbi)))
			break;
		const uintptr_t base = (uintptr_t)mbi.BaseAddress;
		const uintptr_t end = base + mbi.RegionSize;
		const DWORD prot = mbi.Protect & 0xFF;
		if (mbi.State == MEM_COMMIT &&
			(prot == PAGE_READONLY || prot == PAGE_READWRITE || prot == PAGE_WRITECOPY ||
			 prot == PAGE_EXECUTE_READ || prot == PAGE_EXECUTE_READWRITE || prot == PAGE_EXECUTE_WRITECOPY))
		{
			const uintptr_t scanStart = (base + 3) & ~(uintptr_t)3;
			const uintptr_t scanEnd = end > 0x50 ? end - 0x50 : 0;
			for (uintptr_t a = scanStart; a < scanEnd; a += 4)
			{
				uint32_t* p = (uint32_t*)a;
				if (p[8] != (uint32_t)g_base)
					continue;
				const uint32_t start = p[8], endv = p[9], eb = p[13], ee = p[14], chunk = p[16];
				if (endv <= start || endv - start > 0x2000000u)
					continue;
				if (ee <= eb || ee - eb != endv - start || chunk < 0x1000)
					continue;
				MEMORY_BASIC_INFORMATION mbi2;
				if (!VirtualQuery((void*)(uintptr_t)eb, &mbi2, sizeof(mbi2)))
					continue;
				if (mbi2.State != MEM_COMMIT || (mbi2.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
					continue;
				g_genCheckStart = start;
				g_genCheckEnd = endv;
				g_genExpectedBase = eb;
				g_genExpectedEnd = ee;
				g_genCheckObj = (unsigned char*)p;
				return true;
			}
		}
		addr = end;
	}
	return false;
}

void syncGenToolIntegrity()
{
	if (!g_genModuleFound || !g_genObjectFound)
	{
		// d3d8.dll loads at process start; poll briefly in case our first
		// GameEngine::update runs before GenTool's check object is ready.
		if (g_genPollAttempts >= 20)
			return;
		const DWORD pollNow = GetTickCount();
		if (g_genPollAttempts > 0 && (DWORD)(pollNow - g_lastGenPoll) < 100)
			return;
		g_lastGenPoll = pollNow;
		g_genPollAttempts++;
		if (!g_genModuleFound)
		{
			if (!findGenToolModule(g_genModuleBase, g_genModuleSize))
				return;
			g_genModuleFound = true;
		}
		if (!findGenCheckObject(g_genModuleBase, g_genModuleSize))
		{
			if (g_genPollAttempts >= 20)
				logLine("GenTool d3d8.dll @ 0x%08x detected, code integrity check not found; sync skipped",
					g_genModuleBase);
			return;
		}
		g_genObjectFound = true;
		logLine("GenTool d3d8.dll @ 0x%08x: code integrity snapshot sync active (%d hook sites)",
			g_genModuleBase, g_hookTargetCount);
	}
	const DWORD now = GetTickCount();
	if ((DWORD)(now - g_lastGenSync) < 10)
		return;
	g_lastGenSync = now;
	if (g_genCheckObj[0x44] != 0)
		g_genCheckObj[0x44] = 0;
	for (int i = 0; i < g_hookTargetCount; i++)
	{
		const uintptr_t target = g_hookTargets[i];
		for (int d = -8; d < 8; d++)
		{
			const uintptr_t addr = target + d;
			if (addr < g_genCheckStart || addr >= g_genCheckEnd)
				continue;
			const uint32_t off = (uint32_t)(addr - g_genCheckStart);
			if (g_genExpectedBase + off >= g_genExpectedEnd)
				continue;
			const unsigned char live = *(const unsigned char*)addr;
			unsigned char* expected = (unsigned char*)(uintptr_t)(g_genExpectedBase + off);
			const unsigned char want = (unsigned char)(live ^ 0xAA);
			if (*expected != want)
				*expected = want;
		}
	}
}

void __fastcall HookEngineUpdate(void* self, void* edx)
{
	g_engineCalls++;
	syncGenToolIntegrity();

	void* network = readGlobal(cfg::kTheNetwork);
	char* gd = (char*)readGlobal(cfg::kTheGlobalData);
	const bool loading = gd && gd[cfg::kLoadScreenRenderOffset] != 0;
	// Capture the vanilla drawEntireTerrain value before HookEngineUpdate ever
	// overrides it so map loads during loading screens see DrawEntireTerrain=1
	// (WorldHeightMap initializes its full-map draw size in the constructor).
	if (gd && !g_vanillaDrawCaptured && isReadable(gd + cfg::kDrawEntireTerrainOffset, 1))
	{
		g_vanillaDrawEntireTerrain = (unsigned char)gd[cfg::kDrawEntireTerrainOffset];
		g_vanillaDrawCaptured = true;
	}

	void* logic = readGlobal(cfg::kTheGameLogic);
	int gameMode = -1;
	if (logic)
		gameMode = *(int*)((char*)logic + cfg::kGameModeOffset);

	// Active in game and in the shell menu, never during loading screens or
	// in multiplayer.
	const bool active = (!g_hooksFailed) && network == nullptr && !loading && g_opt.decoupleLogic;
	const int activeNow = active ? 1 : 0;
	if (activeNow != g_activeState)
	{
		logLine("active=%d (gameMode=%d loading=%d network=%s)", activeNow, gameMode,
			loading ? 1 : 0, network ? "yes" : "no");
		const int prevState = g_activeState;
		const double activeFrameMs = 1000.0 / (double)g_opt.targetFps;
		if (activeNow == 1)
		{
			if (prevState != 1)
			{
				if (gd && !g_useFpsLimitSaved)
				{
					g_vanillaUseFpsLimit = gd[cfg::kUseFpsLimitOffset];
					g_useFpsLimitSaved = true;
				}
				captureCameraAnimations();
				g_camSnapScale = clampCameraRescale(33.0 / activeFrameMs);
				rescaleViewCameraAnimations(33.0 / activeFrameMs);
				saveScrollValues(gd);
				saveCameraValues(gd);
				g_measuredRate = 0.0; // seeded from the first real frame intervals
				g_activeIntervalCount = 0;
				g_activeIntervalSumMs = 0.0;
				g_rateCount = 0;
				g_rateWindowStart = GetTickCount();
			}
		}
		else if (prevState == 1)
		{
			if (gd && g_useFpsLimitSaved)
			{
				gd[cfg::kUseFpsLimitOffset] = g_vanillaUseFpsLimit;
				g_useFpsLimitSaved = false;
			}
			// Use the measured update interval (falls back to TargetFps only if
			// active mode ended before a real frame interval was sampled).
			const double actualFrameMs = g_measuredRate > 1.0 ? 1000.0 / g_measuredRate : activeFrameMs;
			rescaleViewCameraAnimations(actualFrameMs / 33.0);
			g_camRescalePending = false;
			g_lastFrameLenMs = cfg::kVanillaFrameLengthMs;
			*(int*)(g_base + cfg::kFrameLengthInMsec) = cfg::kVanillaFrameLengthMs;
			g_frameLenResidual = 0.0;
			restoreScrollValues(gd);
			restoreLevelGainZRise(gd);
			restoreCameraHeight(gd);
		}
		g_activeState = activeNow;
		g_clockValid = false;
		g_accumSec = 0.0;
		g_tickThisUpdate = true;
		g_paceValid = false;
		g_waveClockValid = false;
		g_drawNowMs = 0.0;
		g_clockCount = 0;
		g_clockGen = 1;
		g_logicHz = (double)g_opt.logicHz;
		g_lastLoggedEngineFps = -1;
		g_recoilClockValid = false;
		g_recoilSub = 0.0;
		g_recoilScaledCount = 0;
		g_shakePrevValid = false;
		memset(g_turretCache, 0, sizeof(g_turretCache));
		g_turretCount = 0;
		g_turretGen = 1;
		physCacheReset();
		buildCacheReset();
		particleInterpReset();
		laserCacheReset();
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

	// Multiplayer is untouched. Loading/non-active states keep the game's
	// vanilla pacing (m_maxFPS). While active the engine limiter is disabled
	// through m_useFpsLimit (its integer-ms formula cannot hit 240 exactly)
	// and pacing is done with QPC at the end. m_maxFPS is never overwritten so
	// the skirmish Game Speed slider / scripts remain readable as the logic Hz.
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	const double nowMs = qpcToMs(now);

	if (active)
	{
		if (gd && !g_useFpsLimitSaved)
		{
			g_vanillaUseFpsLimit = gd[cfg::kUseFpsLimitOffset];
			g_useFpsLimitSaved = true;
		}
		int engineFps = cfg::kLogicHz;
		if (self)
			engineFps = *(int*)((char*)self + cfg::kMaxFpsOffset);
		if (engineFps != g_lastLoggedEngineFps)
		{
			g_lastLoggedEngineFps = engineFps;
			logLine("gameSpeed: engineFps=%d", engineFps);
		}
		const double requestedHz = engineFps > 0 ? (double)engineFps : (double)g_opt.logicHz;
		const bool unlimited = engineFps > 0 && engineFps >= g_opt.targetFps;
		if (unlimited)
		{
			double measured = g_measuredRate;
			if (!(measured > 1.0) || measured > (double)g_opt.targetFps)
				measured = (double)g_opt.targetFps;
			g_logicHz = measured;
		}
		else
		{
			g_logicHz = requestedHz;
		}
		if (!(g_logicHz > 0.0))
			g_logicHz = (double)g_opt.logicHz;

		double dtMs = 1000.0 / (double)g_opt.targetFps;
		bool firstClockFrame = false;
		if (g_clockValid)
		{
			dtMs = nowMs - g_lastUpdateMs;
			if (dtMs < 0.0) dtMs = 0.0;
			if (dtMs > 250.0) dtMs = 250.0;
		}
		else
		{
			g_clockValid = true;
			firstClockFrame = true;
			g_tickTimeMs = nowMs;
			g_tickClockValid = true;
		}
		g_lastUpdateMs = nowMs;

		// After activation, seed the measured update rate and rescale the
		// camera commands captured at activation once two real frame intervals
		// are known (actual rate can be well below TargetFps under load or
		// with another limiter).
		if (!firstClockFrame && g_activeIntervalCount < 2)
		{
			g_activeIntervalSumMs += dtMs;
			g_activeIntervalCount++;
			if (g_activeIntervalCount == 2)
			{
				const double avgFrameMs = g_activeIntervalSumMs / 2.0;
				if (avgFrameMs > 0.05)
				{
					g_measuredRate = 1000.0 / avgFrameMs;
					if (g_camRescalePending)
					{
						applyCapturedCameraAnimationRescale(33.0 / avgFrameMs);
						g_camRescalePending = false;
					}
				}
			}
		}

		// One client+logic tick per 1/gameSpeed step, even though rendering
		// runs much faster. "No FPS limit" (>= TargetFps) ticks every update.
		if (unlimited)
		{
			g_accumSec = 0.0;
			g_tickThisUpdate = true;
		}
		else
		{
			if (!firstClockFrame)
				g_accumSec += dtMs / 1000.0;
			const double step = 1.0 / g_logicHz;
			g_tickThisUpdate = g_accumSec >= step;
			if (g_tickThisUpdate)
			{
				g_accumSec -= step;
				if (g_accumSec > step)
					g_accumSec = step; // avoid spiral after a hitch
			}
		}

		// Feed the real frame delta: waypoint camera paths add
		// TheW3DFrameLengthInMsec per call and camera commands started while
		// active compute numFrames = ms / frameLength. Carry the fractional
		// millisecond so the average stays real-time (truncating every frame
		// would run 4-14% slow depending on FPS).
		double lenMs = dtMs + g_frameLenResidual;
		if (lenMs > (double)cfg::kVanillaFrameLengthMs)
			lenMs = (double)cfg::kVanillaFrameLengthMs;
		int lenInt = (int)lenMs;
		if (lenInt < 1)
			lenInt = 1;
		g_frameLenResidual = lenMs - (double)lenInt;
		if (g_frameLenResidual < 0.0)
			g_frameLenResidual = 0.0;
		g_lastFrameLenMs = lenInt;
		*(int*)(g_base + cfg::kFrameLengthInMsec) = g_lastFrameLenMs;

		// GlobalData may not exist yet on the very first active frame; save the
		// vanilla scroll values as soon as it does.
		if (gd && !g_scrollSaved)
			saveScrollValues(gd);
		if (gd && !g_camSaved)
			saveCameraValues(gd);
		updateScrollScale(gd);
		updateLevelGainZRise(gd);
		updateCameraHeight(gd);
	}
	else if (network == nullptr)
	{
		g_lastFrameLenMs = cfg::kVanillaFrameLengthMs;
		*(int*)(g_base + cfg::kFrameLengthInMsec) = cfg::kVanillaFrameLengthMs;
		// Single-player map loads happen while inactive (loading screen); keep
		// DrawEntireTerrain enabled so the terrain is built with the full-map
		// draw size it needs when the camera zoom-out override activates.
		if (gd && g_opt.drawEntireTerrain && g_opt.maxCameraHeight > 0 && !g_camRejected)
			gd[cfg::kDrawEntireTerrainOffset] = 1;
	}

	if (g_hooksFailed && !g_hooksFailedLogged)
	{
		g_hooksFailedLogged = true;
		logLine("required hooks failed; high-FPS mode disabled (vanilla behavior kept)");
	}

	g_origEngineUpdate(self, edx);

	// Keep the vanilla execute-loop limiter off while active so the QPC
	// target render rate is the only cap. Restored when active mode ends.
	if (g_activeState == 1 && gd)
		gd[cfg::kUseFpsLimitOffset] = 0;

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
		// Sleep most of the wait (the game calls timeBeginPeriod(1)) and spin
		// only the last ~1.5 ms so idle/menu frames do not burn a full core.
		while (true)
		{
			LARGE_INTEGER w;
			QueryPerformanceCounter(&w);
			const double wMs = qpcToMs(w);
			if (wMs >= g_nextFrameMs)
				break;
			if (g_nextFrameMs - wMs > 1.5)
				::Sleep(1);
			else
				::YieldProcessor();
		}
	}
}

// --- Window features: borderless fullscreen for -win + cursor lock. ---------
// GenTool 8.9 keeps its window position presets even in reduced feature mode,
// so when its d3d8.dll is present we skip our borderless restyle and let
// GenTool manage window placement (cursor lock still applies).

bool isWindowedLaunch()
{
	const char* cmd = GetCommandLineA();
	if (!cmd)
		return false;
	for (const char* p = cmd; *p; ++p)
	{
		if (*p != '-' && *p != '/')
			continue;
		if (_strnicmp(p + 1, "win", 3) == 0)
		{
			const char next = p[4];
			if (next == 0 || next == ' ' || next == '\t' || next == '"')
				return true;
		}
	}
	return false;
}

bool genToolDllInGameDir()
{
	char exe[MAX_PATH] = {0};
	if (!GetModuleFileNameA((HMODULE)g_base, exe, MAX_PATH))
		return false;
	char* slash = strrchr(exe, '\\');
	if (!slash)
		return false;
	*(slash + 1) = 0;
	lstrcatA(exe, "d3d8.dll");
	return GetFileAttributesA(exe) != INVALID_FILE_ATTRIBUTES;
}

bool genToolPresentForWindow()
{
	// Cache the result: neither the file nor a loaded module appears later.
	static int cached = -1;
	if (cached < 0)
	{
		uintptr_t mb = 0;
		size_t ms = 0;
		cached = (genToolDllInGameDir() || findGenToolModule(mb, ms)) ? 1 : 0;
	}
	return cached != 0;
}

struct FindGameWindowData
{
	DWORD pid;
	HWND best;
	long long bestArea;
};

BOOL CALLBACK findGameWindowProc(HWND hwnd, LPARAM lp)
{
	FindGameWindowData* d = (FindGameWindowData*)lp;
	DWORD pid = 0;
	GetWindowThreadProcessId(hwnd, &pid);
	if (pid != d->pid || !IsWindowVisible(hwnd))
		return TRUE;
	if (GetWindow(hwnd, GW_OWNER) != nullptr)
		return TRUE;
	const LONG_PTR style = GetWindowLongPtrA(hwnd, GWL_STYLE);
	if (style & WS_CHILD)
		return TRUE;
	if (GetWindowLongPtrA(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW)
		return TRUE;
	RECT r;
	if (!GetWindowRect(hwnd, &r))
		return TRUE;
	const long long w = (long long)r.right - r.left;
	const long long h = (long long)r.bottom - r.top;
	if (w < 320 || h < 200)
		return TRUE;
	const long long area = w * h;
	if (area > d->bestArea)
	{
		d->bestArea = area;
		d->best = hwnd;
	}
	return TRUE;
}

HWND findGameWindow()
{
	FindGameWindowData d = {GetCurrentProcessId(), nullptr, 0};
	EnumWindows(findGameWindowProc, (LPARAM)&d);
	return d.best;
}

void applyBorderless(HWND hwnd)
{
	RECT rc = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
	HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
	MONITORINFO mi;
	mi.cbSize = sizeof(mi);
	if (mon && GetMonitorInfoA(mon, &mi))
		rc = mi.rcMonitor;

	LONG_PTR style = GetWindowLongPtrA(hwnd, GWL_STYLE);
	style &= ~(LONG_PTR)(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU);
	style |= (LONG_PTR)(WS_POPUP | WS_VISIBLE);
	SetWindowLongPtrA(hwnd, GWL_STYLE, style);
	SetWindowPos(hwnd, HWND_TOP, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
		SWP_FRAMECHANGED | SWP_SHOWWINDOW);

	char cls[64] = {0};
	GetClassNameA(hwnd, cls, sizeof(cls));
	RECT cr;
	GetClientRect(hwnd, &cr);
	logLine("window: borderless fullscreen applied (hwnd=0x%08x class=%s monitor=%dx%d at %d,%d client=%dx%d)",
		(unsigned)(uintptr_t)hwnd, cls, rc.right - rc.left, rc.bottom - rc.top,
		rc.left, rc.top, cr.right - cr.left, cr.bottom - cr.top);
}

void updateCursorLock(HWND hwnd, bool& clipped)
{
	const HWND fg = GetForegroundWindow();
	const bool foreground = fg && GetAncestor(fg, GA_ROOT) == hwnd && !IsIconic(hwnd);
	if (foreground)
	{
		RECT cr;
		if (GetClientRect(hwnd, &cr))
		{
			POINT tl = {cr.left, cr.top};
			POINT br = {cr.right, cr.bottom};
			ClientToScreen(hwnd, &tl);
			ClientToScreen(hwnd, &br);
			RECT clip = {tl.x, tl.y, br.x, br.y};
			if (clip.right > clip.left && clip.bottom > clip.top)
			{
				ClipCursor(&clip);
				clipped = true;
				return;
			}
		}
	}
	if (clipped)
	{
		ClipCursor(nullptr);
		clipped = false;
	}
}

DWORD WINAPI windowFeatureThread(LPVOID)
{
	if (!g_opt.borderless && !g_opt.cursorLock)
		return 0;
	if (!isWindowedLaunch())
	{
		logLine("window: -win not detected; borderless/cursor lock skipped");
		return 0;
	}

	HWND hwnd = nullptr;
	HWND borderlessHwnd = nullptr;
	bool genLogged = false;
	bool clipped = false;
	bool windowLogged = false;

	while (true)
	{
		if (!hwnd || !IsWindow(hwnd))
		{
			hwnd = findGameWindow();
			borderlessHwnd = nullptr;
			if (hwnd)
			{
				if (!windowLogged)
				{
					char cls[64] = {0};
					GetClassNameA(hwnd, cls, sizeof(cls));
					logLine("window: game window found hwnd=0x%08x class=%s", (unsigned)(uintptr_t)hwnd, cls);
					windowLogged = true;
				}
			}
			else
			{
				Sleep(50);
				continue;
			}
		}

		const bool genTool = genToolPresentForWindow();
		if (g_opt.borderless)
		{
			if (genTool)
			{
				if (!genLogged)
				{
					genLogged = true;
					logLine("window: GenTool d3d8.dll present; borderless skipped (GenTool handles window position)");
				}
			}
			else if (borderlessHwnd != hwnd ||
				(GetWindowLongPtrA(hwnd, GWL_STYLE) & WS_CAPTION) != 0)
			{
				applyBorderless(hwnd);
				borderlessHwnd = hwnd;
			}
		}

		if (g_opt.cursorLock)
			updateCursorLock(hwnd, clipped);
		else if (clipped)
		{
			ClipCursor(nullptr);
			clipped = false;
		}

		Sleep(50);
	}
}

} // namespace

namespace {

// Installs one hook located by binary signature. Essential hooks disable
// active mode if they fail; optional ones only log.
bool installSigHook(const char* name, const char* sig, LPVOID detour, LPVOID* orig, bool essential,
	bool enableNow = true, LPVOID* targetOut = nullptr)
{
	if (targetOut)
		*targetOut = nullptr;
	uintptr_t target = scanPattern(g_base, g_imageSize, sig);
	if (!target)
	{
		logLine("hook %s: signature not found", name);
		if (essential)
			g_hooksFailed = true;
		return false;
	}
	if (targetOut)
		*targetOut = (LPVOID)target;
	MH_STATUS st = MH_CreateHook((LPVOID)target, detour, orig);
	if (st == MH_OK && enableNow)
		st = MH_EnableHook((LPVOID)target);
	if (st != MH_OK)
	{
		logHookFailure(name, (void*)target, st);
		if (essential)
			g_hooksFailed = true;
		return false;
	}
	if (enableNow)
		logLine("hook %s @ 0x%08x", name, target);
	if (g_hookTargetCount < kMaxHookTargets)
		g_hookTargets[g_hookTargetCount++] = target;
	return true;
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

	// Executable version detection: the Steam 2025-02-20 Game.dat and the
	// EA App 2025-02-20 game.dat have byte-identical .text/.rdata/.data/
	// .data1/.rsrc sections (same hook signatures and hardcoded offsets); only
	// the PE checksum and appended debug overlay differ. A different build logs
	// a warning and relies on the signature scan + essential-hook fallback.
	{
		const DWORD buildStamp = nt->FileHeader.TimeDateStamp;
		const DWORD buildSize = nt->OptionalHeader.SizeOfImage;
		const DWORD buildChecksum = nt->OptionalHeader.CheckSum;
		if (buildStamp == 0x67B6D753 && buildSize == 0x690000 &&
			(buildChecksum == 0x6471B6 || buildChecksum == 0x64099B))
		{
			logLine("Game.dat build: %s 2025-02-20 (supported)",
				buildChecksum == 0x6471B6 ? "Steam" : "EA App");
		}
		else
			logLine("warning: unrecognized Game.dat build (stamp=%08x size=%x checksum=%x); "
				"signatures target Steam/EA 2025-02-20", buildStamp, buildSize, buildChecksum);
	}

	QueryPerformanceFrequency(&g_qpcFreq);
	loadOptions();
	logLine("config: TargetFps=%d LogicHz=%d DecoupleLogic=%d AnimationClock=%d UnlockDraw=%d MaxCameraHeight=%d DrawEntireTerrain=%d Borderless=%d CursorLock=%d",
		g_opt.targetFps, g_opt.logicHz, g_opt.decoupleLogic ? 1 : 0,
		g_opt.animationClock ? 1 : 0, g_opt.unlockDraw ? 1 : 0,
		g_opt.maxCameraHeight, g_opt.drawEntireTerrain ? 1 : 0,
		g_opt.borderless ? 1 : 0, g_opt.cursorLock ? 1 : 0);

	if (MH_Initialize() != MH_OK)
	{
		logLine("hook: MH_Initialize failed");
		return false;
	}

	// Essential hooks are installed by signature at DLL load time, before
	// other mods (e.g. GenTool via d3d8.dll) initialize and touch game code.
	// The engine update hook is created first but enabled last, so the game
	// main loop cannot enter active mode while other hooks are still missing.
	LPVOID engineUpdateTarget = nullptr;
	if (!installSigHook("GameEngine::update", kEngineUpdateSig,
			(LPVOID)&HookEngineUpdate, (LPVOID*)&g_origEngineUpdate, true,
			false, &engineUpdateTarget))
	{
		logLine("hook: essential anchor not found (different exe version?)");
		return false;
	}
	installSigHook("GameLogic::update", kGameLogicUpdateSig,
		(LPVOID)&HookLogicUpdate, (LPVOID*)&g_origLogicUpdate, true);
	installSigHook("TerrainVisual::update", kTerrainVisualUpdateSig,
		(LPVOID)&HookTerrainVisualUpdate, (LPVOID*)&g_origTerrainVisualUpdate, true);
	if (g_opt.unlockDraw)
		installSigHook("Display::draw", kDisplayDrawSig,
			(LPVOID)&HookDraw, (LPVOID*)&g_origDraw, true);

	// Optional hooks: a failure only leaves that subsystem vanilla.
	if (g_opt.animationClock)
	{
		installSigHook("WW3D::Sync", kWw3dSyncSig,
			(LPVOID)&HookSync, (LPVOID*)&g_origSync, false);
	}
	else
	{
		logLine("hook: animation clock disabled by config");
	}
	installSigHook("WaterTracksRenderSystem::flush", kWaterTracksFlushSig,
		(LPVOID)&HookWaterFlush, (LPVOID*)&g_origWaterFlush, false);
	installSigHook("GameWindowTransitionsHandler::update", kTransitionsUpdateSig,
		(LPVOID)&HookTransitionsUpdate, (LPVOID*)&g_origTransitionsUpdate, false);
	installSigHook("W3DTreeBuffer::drawTrees", kTreeDrawSig,
		(LPVOID)&HookTreeDraw, (LPVOID*)&g_origTreeDraw, true);
	installSigHook("W3DTreeBuffer::updateTopplingTree", kToppleUpdateSig,
		(LPVOID)&HookUpdateTopplingTree, (LPVOID*)&g_origUpdateTopplingTree, false);
	installSigHook("InGameUI::update", kInGameUIUpdateSig,
		(LPVOID)&HookInGameUIUpdate, (LPVOID*)&g_origInGameUIUpdate, true);
	installSigHook("GadgetButtonDrawInverseClock", kInverseClockSig,
		(LPVOID)&HookInverseClock, (LPVOID*)&g_origInverseClock, true);
	installSigHook("Keyboard::update", kKeyboardUpdateSig,
		(LPVOID)&HookKeyboardUpdate, (LPVOID*)&g_origKeyboardUpdate, true);
	installSigHook("Keyboard::createStreamMessages", kKeyboardStreamSig,
		(LPVOID)&HookKeyboardStream, (LPVOID*)&g_origKeyboardStream, true);
	installSigHook("Drawable::calcPhysicsXform", kCalcPhysicsXformSig,
		(LPVOID)&HookCalcPhysicsXform, (LPVOID*)&g_origCalcPhysicsXform, false);
	installSigHook("ParticleSystemManager::update", kParticleManagerUpdateSig,
		(LPVOID)&HookParticleManagerUpdate, (LPVOID*)&g_origParticleManagerUpdate, false);
	installSigHook("W3DLaserDraw::doDrawModule", kLaserDrawSig,
		(LPVOID)&HookLaserDraw, (LPVOID*)&g_origLaserDraw, false);
	installSigHook("W3DModelDraw::adjustTransformMtx", kAdjustTransformSig,
		(LPVOID)&HookAdjustTransform, (LPVOID*)&g_origAdjustTransform, false);
	installSigHook("W3DModelDraw::handleClientRecoil", kHandleRecoilSig,
		(LPVOID)&HookHandleRecoil, (LPVOID*)&g_origHandleRecoil, false);
	installSigHook("AIUpdateInterface::getTurretRotAndPitch", kGetTurretRotSig,
		(LPVOID)&HookGetTurretRotAndPitch, (LPVOID*)&g_origGetTurretRotAndPitch, false);
	installSigHook("drawTextEntryText", kTextEntryTextSig,
		(LPVOID)&HookDrawTextEntryText, (LPVOID*)&g_origDrawTextEntryText, false);
	installSigHook("W3DView::update", kViewUpdateSig,
		(LPVOID)&HookViewUpdate, (LPVOID*)&g_origViewUpdate, false);

	{
		const MH_STATUS st = MH_EnableHook(engineUpdateTarget);
		if (st != MH_OK)
		{
			logHookFailure("GameEngine::update", engineUpdateTarget, st);
			g_hooksFailed = true;
		}
		else
			logLine("hook GameEngine::update @ 0x%08x", (uintptr_t)engineUpdateTarget);
	}

	if (g_hooksFailed)
		logLine("required hooks failed; high-FPS mode disabled (vanilla behavior kept)");
	else
	{
		logLine("hook: installed");
		if (g_opt.borderless || g_opt.cursorLock)
		{
			HANDLE th = CreateThread(nullptr, 0, windowFeatureThread, nullptr, 0, nullptr);
			if (th)
				CloseHandle(th);
		}
	}
	return !g_hooksFailed;
}
