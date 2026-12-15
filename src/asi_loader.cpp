#include "asi_loader.h"

#include <windows.h>

#include <cstdio>

#include "log.h"

int loadAsiPlugins(const char* dir)
{
	char pattern[MAX_PATH];
	_snprintf(pattern, MAX_PATH, "%s\\*.asi", dir);

	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA(pattern, &fd);
	if (h == INVALID_HANDLE_VALUE)
	{
		logLine("asi: none in %s", dir);
		return 0;
	}

	int loaded = 0;
	do
	{
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			continue;

		char full[MAX_PATH];
		_snprintf(full, MAX_PATH, "%s\\%s", dir, fd.cFileName);
		HMODULE m = LoadLibraryA(full);
		logLine("asi: %s -> %p", fd.cFileName, m);
		if (m)
			loaded++;
	} while (FindNextFileA(h, &fd));

	FindClose(h);
	return loaded;
}
