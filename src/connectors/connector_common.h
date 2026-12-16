#pragma once

#include <windows.h>
#include <cstring>

// Loads fps-unlock.dll from the folder containing this connector DLL. Falls
// back to the parent folder so the bin/connectors build layout works without
// copying the core DLL. The core stays loaded for the process lifetime.
inline HMODULE loadFpsUnlockCore(HMODULE self)
{
	static HMODULE core = nullptr;
	if (core)
		return core;

	char mod[MAX_PATH] = {0};
	if (!GetModuleFileNameA(self, mod, MAX_PATH))
		return nullptr;
	char* modSlash = strrchr(mod, '\\');
	if (!modSlash)
		return nullptr;
	*modSlash = 0; // directory containing this connector

	char path[MAX_PATH];
	lstrcpynA(path, mod, MAX_PATH);
	lstrcatA(path, "\\fps-unlock.dll");
	core = LoadLibraryA(path);
	if (core)
		return core;

	// Fallback: <parent>\fps-unlock.dll (bin\connectors\x.dll -> bin\fps-unlock.dll)
	char* parentSlash = strrchr(mod, '\\');
	if (parentSlash)
	{
		parentSlash[1] = 0;
		lstrcpynA(path, mod, MAX_PATH);
		lstrcatA(path, "fps-unlock.dll");
		core = LoadLibraryA(path);
	}
	return core;
}

inline DWORD WINAPI loadCoreThreadProc(LPVOID self)
{
	loadFpsUnlockCore((HMODULE)self);
	return 0;
}

// LoadLibrary must not run inside DllMain (loader lock): let a short worker
// thread load the core, blocking on the loader lock until DllMain returns.
inline void loadFpsUnlockCoreAsync(HMODULE self)
{
	HANDLE th = CreateThread(nullptr, 0, loadCoreThreadProc, self, 0, nullptr);
	if (th)
		CloseHandle(th);
}
