#include <windows.h>

#include "asi_loader.h"
#include "hooks.h"
#include "log.h"

static DWORD WINAPI initThread(LPVOID)
{
	char exe[MAX_PATH] = {0};
	GetModuleFileNameA(nullptr, exe, MAX_PATH);
	logLine("fps-unlock core loaded: exe=%s pid=%lu", exe, GetCurrentProcessId());

	char dir[MAX_PATH] = {0};
	lstrcpynA(dir, exe, MAX_PATH);
	char* slash = strrchr(dir, '\\');
	if (slash)
		*slash = 0;

	loadAsiPlugins(dir);

	installHooks();

	logLine("init complete");
	return 0;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID)
{
	if (reason == DLL_PROCESS_ATTACH)
	{
		DisableThreadLibraryCalls(inst);
		logInit(inst);
		CreateThread(nullptr, 0, initThread, inst, 0, nullptr);
	}
	return TRUE;
}
