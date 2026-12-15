// 32-bit test host: loads the dinput8 proxy and checks its export.
#include <windows.h>
#include <cstdio>

int main()
{
	HMODULE dll = LoadLibraryA("dinput8.dll");
	if (!dll)
	{
		printf("LoadLibrary failed: %lu\n", GetLastError());
		return 1;
	}

	FARPROC create = GetProcAddress(dll, "DirectInput8Create");
	printf("dll=%p DirectInput8Create=%p\n", (void*)dll, (void*)create);
	Sleep(500); // let the DLL init thread finish
	return create ? 0 : 2;
}
