// 32-bit test host: loads the connectors and checks their exports. Core DLL
// loading via the connectors must safely degrade outside Game.dat.
#include <windows.h>
#include <cstdio>

int main()
{
	int rc = 0;

	HMODULE din = LoadLibraryA("dinput8.dll");
	if (!din)
	{
		printf("LoadLibrary dinput8.dll failed: %lu\n", GetLastError());
		return 1;
	}
	FARPROC create = GetProcAddress(din, "DirectInput8Create");
	printf("dinput8=%p DirectInput8Create=%p\n", (void*)din, (void*)create);
	if (!create)
		rc = 2;

	HMODULE wmm = LoadLibraryA("winmm.dll");
	if (!wmm)
	{
		printf("LoadLibrary winmm.dll failed: %lu\n", GetLastError());
		return 1;
	}
	typedef int (__cdecl *ResolveAllFn)(void);
	ResolveAllFn resolveAll = (ResolveAllFn)(void*)GetProcAddress(wmm, "winmm_resolve_all");
	typedef DWORD (WINAPI *TimeGetTimeFn)(void);
	TimeGetTimeFn tgt = (TimeGetTimeFn)(void*)GetProcAddress(wmm, "timeGetTime");
	printf("winmm=%p timeGetTime=%p", (void*)wmm, (void*)tgt);
	if (tgt)
	{
		DWORD t = tgt();
		printf(" -> %lu", (unsigned long)t);
		if (t == 0)
			rc = 3;
	}
	else
	{
		rc = 2;
	}
	printf("\n");

	if (!resolveAll)
	{
		printf("winmm_resolve_all not exported\n");
		rc = 2;
	}
	else
	{
		const int resolved = resolveAll();
		printf("winmm resolved exports=%d/192\n", resolved);
		if (resolved != 192)
			rc = 4;
	}

	Sleep(500); // let the core init thread finish
	return rc;
}
