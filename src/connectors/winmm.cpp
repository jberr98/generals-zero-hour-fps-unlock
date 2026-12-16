// winmm connector: loads fps-unlock.dll and forwards every named export of
// the system winmm.dll. Generated from the Windows SysWOW64 export table;
// each stub is a naked tail jump through a pointer resolved from the real
// System32\winmm.dll at attach time (works for any stdcall/cdecl signature).

#include <windows.h>

#include "connector_common.h"

extern "C" void* g_winmm_proxy_ptrs[192] = {};
static const char* const kWinmmNames[192] = {
    "aux32Message", "auxGetDevCapsA", "auxGetDevCapsW", "auxGetNumDevs",
    "auxGetVolume", "auxOutMessage", "auxSetVolume", "CloseDriver",
    "DefDriverProc", "DriverCallback", "DrvGetModuleHandle", "GetDriverModuleHandle",
    "joy32Message", "joyConfigChanged", "joyGetDevCapsA", "joyGetDevCapsW",
    "joyGetNumDevs", "joyGetPos", "joyGetPosEx", "joyGetThreshold",
    "joyReleaseCapture", "joySetCapture", "joySetThreshold", "mci32Message",
    "mciDriverNotify", "mciDriverYield", "mciExecute", "mciFreeCommandResource",
    "mciGetCreatorTask", "mciGetDeviceIDA", "mciGetDeviceIDFromElementIDA", "mciGetDeviceIDFromElementIDW",
    "mciGetDeviceIDW", "mciGetDriverData", "mciGetErrorStringA", "mciGetErrorStringW",
    "mciGetYieldProc", "mciLoadCommandResource", "mciSendCommandA", "mciSendCommandW",
    "mciSendStringA", "mciSendStringW", "mciSetDriverData", "mciSetYieldProc",
    "mid32Message", "midiConnect", "midiDisconnect", "midiInAddBuffer",
    "midiInClose", "midiInGetDevCapsA", "midiInGetDevCapsW", "midiInGetErrorTextA",
    "midiInGetErrorTextW", "midiInGetID", "midiInGetNumDevs", "midiInMessage",
    "midiInOpen", "midiInPrepareHeader", "midiInReset", "midiInStart",
    "midiInStop", "midiInUnprepareHeader", "midiOutCacheDrumPatches", "midiOutCachePatches",
    "midiOutClose", "midiOutGetDevCapsA", "midiOutGetDevCapsW", "midiOutGetErrorTextA",
    "midiOutGetErrorTextW", "midiOutGetID", "midiOutGetNumDevs", "midiOutGetVolume",
    "midiOutLongMsg", "midiOutMessage", "midiOutOpen", "midiOutPrepareHeader",
    "midiOutReset", "midiOutSetVolume", "midiOutShortMsg", "midiOutUnprepareHeader",
    "midiStreamClose", "midiStreamOpen", "midiStreamOut", "midiStreamPause",
    "midiStreamPosition", "midiStreamProperty", "midiStreamRestart", "midiStreamStop",
    "mixerClose", "mixerGetControlDetailsA", "mixerGetControlDetailsW", "mixerGetDevCapsA",
    "mixerGetDevCapsW", "mixerGetID", "mixerGetLineControlsA", "mixerGetLineControlsW",
    "mixerGetLineInfoA", "mixerGetLineInfoW", "mixerGetNumDevs", "mixerMessage",
    "mixerOpen", "mixerSetControlDetails", "mmDrvInstall", "mmGetCurrentTask",
    "mmioAdvance", "mmioAscend", "mmioClose", "mmioCreateChunk",
    "mmioDescend", "mmioFlush", "mmioGetInfo", "mmioInstallIOProcA",
    "mmioInstallIOProcW", "mmioOpenA", "mmioOpenW", "mmioRead",
    "mmioRenameA", "mmioRenameW", "mmioSeek", "mmioSendMessage",
    "mmioSetBuffer", "mmioSetInfo", "mmioStringToFOURCCA", "mmioStringToFOURCCW",
    "mmioWrite", "mmsystemGetVersion", "mmTaskBlock", "mmTaskCreate",
    "mmTaskSignal", "mmTaskYield", "mod32Message", "mxd32Message",
    "NotifyCallbackData", "OpenDriver", "PlaySound", "PlaySoundA",
    "PlaySoundW", "SendDriverMessage", "sndPlaySoundA", "sndPlaySoundW",
    "tid32Message", "timeBeginPeriod", "timeEndPeriod", "timeGetDevCaps",
    "timeGetSystemTime", "timeGetTime", "timeKillEvent", "timeSetEvent",
    "waveInAddBuffer", "waveInClose", "waveInGetDevCapsA", "waveInGetDevCapsW",
    "waveInGetErrorTextA", "waveInGetErrorTextW", "waveInGetID", "waveInGetNumDevs",
    "waveInGetPosition", "waveInMessage", "waveInOpen", "waveInPrepareHeader",
    "waveInReset", "waveInStart", "waveInStop", "waveInUnprepareHeader",
    "waveOutBreakLoop", "waveOutClose", "waveOutGetDevCapsA", "waveOutGetDevCapsW",
    "waveOutGetErrorTextA", "waveOutGetErrorTextW", "waveOutGetID", "waveOutGetNumDevs",
    "waveOutGetPitch", "waveOutGetPlaybackRate", "waveOutGetPosition", "waveOutGetVolume",
    "waveOutMessage", "waveOutOpen", "waveOutPause", "waveOutPrepareHeader",
    "waveOutReset", "waveOutRestart", "waveOutSetPitch", "waveOutSetPlaybackRate",
    "waveOutSetVolume", "waveOutUnprepareHeader", "waveOutWrite", "wid32Message",
    "wod32Message", "WOW32DriverCallback", "WOW32ResolveMultiMediaHandle", "WOWAppExit",
};

extern "C" void* __cdecl winmmResolveStub(int idx);

// Lazy resolution on first call keeps LoadLibrary out of DllMain (loader lock)
// while preserving every forwarded function's calling convention: the helper
// only clobbers eax/ecx/edx and the original stack arguments are untouched.
#define WINMM_STUB(i) \
    extern "C" __declspec(naked) void winmm_stub_##i(void) { \
        __asm mov eax, dword ptr [g_winmm_proxy_ptrs + i*4] \
        __asm test eax, eax \
        __asm jnz winmm_ready_##i \
        __asm push i \
        __asm call winmmResolveStub \
        __asm add esp, 4 \
        __asm winmm_ready_##i: \
        __asm jmp eax \
    }
WINMM_STUB(0)
WINMM_STUB(1)
WINMM_STUB(2)
WINMM_STUB(3)
WINMM_STUB(4)
WINMM_STUB(5)
WINMM_STUB(6)
WINMM_STUB(7)
WINMM_STUB(8)
WINMM_STUB(9)
WINMM_STUB(10)
WINMM_STUB(11)
WINMM_STUB(12)
WINMM_STUB(13)
WINMM_STUB(14)
WINMM_STUB(15)
WINMM_STUB(16)
WINMM_STUB(17)
WINMM_STUB(18)
WINMM_STUB(19)
WINMM_STUB(20)
WINMM_STUB(21)
WINMM_STUB(22)
WINMM_STUB(23)
WINMM_STUB(24)
WINMM_STUB(25)
WINMM_STUB(26)
WINMM_STUB(27)
WINMM_STUB(28)
WINMM_STUB(29)
WINMM_STUB(30)
WINMM_STUB(31)
WINMM_STUB(32)
WINMM_STUB(33)
WINMM_STUB(34)
WINMM_STUB(35)
WINMM_STUB(36)
WINMM_STUB(37)
WINMM_STUB(38)
WINMM_STUB(39)
WINMM_STUB(40)
WINMM_STUB(41)
WINMM_STUB(42)
WINMM_STUB(43)
WINMM_STUB(44)
WINMM_STUB(45)
WINMM_STUB(46)
WINMM_STUB(47)
WINMM_STUB(48)
WINMM_STUB(49)
WINMM_STUB(50)
WINMM_STUB(51)
WINMM_STUB(52)
WINMM_STUB(53)
WINMM_STUB(54)
WINMM_STUB(55)
WINMM_STUB(56)
WINMM_STUB(57)
WINMM_STUB(58)
WINMM_STUB(59)
WINMM_STUB(60)
WINMM_STUB(61)
WINMM_STUB(62)
WINMM_STUB(63)
WINMM_STUB(64)
WINMM_STUB(65)
WINMM_STUB(66)
WINMM_STUB(67)
WINMM_STUB(68)
WINMM_STUB(69)
WINMM_STUB(70)
WINMM_STUB(71)
WINMM_STUB(72)
WINMM_STUB(73)
WINMM_STUB(74)
WINMM_STUB(75)
WINMM_STUB(76)
WINMM_STUB(77)
WINMM_STUB(78)
WINMM_STUB(79)
WINMM_STUB(80)
WINMM_STUB(81)
WINMM_STUB(82)
WINMM_STUB(83)
WINMM_STUB(84)
WINMM_STUB(85)
WINMM_STUB(86)
WINMM_STUB(87)
WINMM_STUB(88)
WINMM_STUB(89)
WINMM_STUB(90)
WINMM_STUB(91)
WINMM_STUB(92)
WINMM_STUB(93)
WINMM_STUB(94)
WINMM_STUB(95)
WINMM_STUB(96)
WINMM_STUB(97)
WINMM_STUB(98)
WINMM_STUB(99)
WINMM_STUB(100)
WINMM_STUB(101)
WINMM_STUB(102)
WINMM_STUB(103)
WINMM_STUB(104)
WINMM_STUB(105)
WINMM_STUB(106)
WINMM_STUB(107)
WINMM_STUB(108)
WINMM_STUB(109)
WINMM_STUB(110)
WINMM_STUB(111)
WINMM_STUB(112)
WINMM_STUB(113)
WINMM_STUB(114)
WINMM_STUB(115)
WINMM_STUB(116)
WINMM_STUB(117)
WINMM_STUB(118)
WINMM_STUB(119)
WINMM_STUB(120)
WINMM_STUB(121)
WINMM_STUB(122)
WINMM_STUB(123)
WINMM_STUB(124)
WINMM_STUB(125)
WINMM_STUB(126)
WINMM_STUB(127)
WINMM_STUB(128)
WINMM_STUB(129)
WINMM_STUB(130)
WINMM_STUB(131)
WINMM_STUB(132)
WINMM_STUB(133)
WINMM_STUB(134)
WINMM_STUB(135)
WINMM_STUB(136)
WINMM_STUB(137)
WINMM_STUB(138)
WINMM_STUB(139)
WINMM_STUB(140)
WINMM_STUB(141)
WINMM_STUB(142)
WINMM_STUB(143)
WINMM_STUB(144)
WINMM_STUB(145)
WINMM_STUB(146)
WINMM_STUB(147)
WINMM_STUB(148)
WINMM_STUB(149)
WINMM_STUB(150)
WINMM_STUB(151)
WINMM_STUB(152)
WINMM_STUB(153)
WINMM_STUB(154)
WINMM_STUB(155)
WINMM_STUB(156)
WINMM_STUB(157)
WINMM_STUB(158)
WINMM_STUB(159)
WINMM_STUB(160)
WINMM_STUB(161)
WINMM_STUB(162)
WINMM_STUB(163)
WINMM_STUB(164)
WINMM_STUB(165)
WINMM_STUB(166)
WINMM_STUB(167)
WINMM_STUB(168)
WINMM_STUB(169)
WINMM_STUB(170)
WINMM_STUB(171)
WINMM_STUB(172)
WINMM_STUB(173)
WINMM_STUB(174)
WINMM_STUB(175)
WINMM_STUB(176)
WINMM_STUB(177)
WINMM_STUB(178)
WINMM_STUB(179)
WINMM_STUB(180)
WINMM_STUB(181)
WINMM_STUB(182)
WINMM_STUB(183)
WINMM_STUB(184)
WINMM_STUB(185)
WINMM_STUB(186)
WINMM_STUB(187)
WINMM_STUB(188)
WINMM_STUB(189)
WINMM_STUB(190)
WINMM_STUB(191)

static HMODULE loadSystemWinmm()
{
    char path[MAX_PATH];
    UINT len = GetSystemDirectoryA(path, MAX_PATH);
    if (!len || len >= MAX_PATH - 20)
        return nullptr;
    lstrcatA(path, "\\winmm.dll");
    return LoadLibraryA(path);
}

static INIT_ONCE g_winmmOnce = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK initWinmmOnce(PINIT_ONCE, PVOID, PVOID*)
{
    HMODULE real = loadSystemWinmm();
    if (!real)
        return FALSE;
    for (int i = 0; i < 192; i++)
        g_winmm_proxy_ptrs[i] = (void*)GetProcAddress(real, kWinmmNames[i]);
    return TRUE;
}

extern "C" void* __cdecl winmmResolveStub(int idx)
{
    InitOnceExecuteOnce(&g_winmmOnce, initWinmmOnce, nullptr, nullptr);
    if (idx < 0 || idx >= 192)
        return nullptr;
    return g_winmm_proxy_ptrs[idx];
}

extern "C" int __cdecl winmm_resolve_all(void)
{
    InitOnceExecuteOnce(&g_winmmOnce, initWinmmOnce, nullptr, nullptr);
    int ok = 0;
    for (int i = 0; i < 192; i++)
    {
        if (g_winmm_proxy_ptrs[i])
            ok++;
    }
    return ok;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(inst);
        loadFpsUnlockCoreAsync(inst);
    }
    return TRUE;
}
