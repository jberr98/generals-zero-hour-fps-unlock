// dinput8 connector: loads fps-unlock.dll and forwards DirectInput8Create to
// the real system dinput8.dll (never to us).

#include <windows.h>

#include "connector_common.h"

typedef HRESULT(WINAPI* PFN_DirectInput8Create)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);

static PFN_DirectInput8Create resolveSystem()
{
	static PFN_DirectInput8Create fn = nullptr;
	static INIT_ONCE once = INIT_ONCE_STATIC_INIT;

	InitOnceExecuteOnce(&once,
		[](PINIT_ONCE, PVOID param, PVOID*) -> BOOL
		{
			PFN_DirectInput8Create* out = (PFN_DirectInput8Create*)param;

			char path[MAX_PATH];
			UINT n = GetSystemDirectoryA(path, MAX_PATH);
			if (n == 0 || n >= MAX_PATH - 16)
				return FALSE;

			lstrcatA(path, "\\dinput8.dll");
			HMODULE h = LoadLibraryA(path);
			if (!h)
				return FALSE;

			*out = (PFN_DirectInput8Create)GetProcAddress(h, "DirectInput8Create");
			return *out != nullptr;
		},
		&fn, nullptr);

	return fn;
}

extern "C" HRESULT WINAPI DirectInput8Create(HINSTANCE hinst, DWORD version,
	REFIID riidltf, LPVOID* out, LPUNKNOWN outer)
{
	PFN_DirectInput8Create fn = resolveSystem();
	if (!fn)
		return E_FAIL;
	return fn(hinst, version, riidltf, out, outer);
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
