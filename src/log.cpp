#include "log.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

static CRITICAL_SECTION g_cs;
static bool g_csReady = false;
static HANDLE g_file = INVALID_HANDLE_VALUE;
static char g_path[MAX_PATH] = {0};

static bool openLog(const char* path)
{
	g_file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
		nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (g_file != INVALID_HANDLE_VALUE)
	{
		lstrcpynA(g_path, path, MAX_PATH);
		return true;
	}
	return false;
}

void logInit(HMODULE self)
{
	if (!g_csReady)
	{
		InitializeCriticalSection(&g_cs);
		g_csReady = true;
	}

	char mod[MAX_PATH] = {0};
	GetModuleFileNameA(self, mod, MAX_PATH);
	char* slash = strrchr(mod, '\\');
	if (slash)
		*slash = 0;

	char path[MAX_PATH];
	_snprintf(path, MAX_PATH, "%s\\fps-unlock.log", mod);

	if (!openLog(path))
	{
		// Game folder not writable (e.g. Program Files): fall back to TEMP.
		char tmp[MAX_PATH] = {0};
		GetTempPathA(MAX_PATH, tmp);
		_snprintf(path, MAX_PATH, "%sfps-unlock.log", tmp);
		openLog(path);
	}
}

void logLine(const char* fmt, ...)
{
	if (!g_csReady || g_file == INVALID_HANDLE_VALUE)
		return;

	char buf[1024];
	SYSTEMTIME st;
	GetLocalTime(&st);
	int n = _snprintf(buf, sizeof(buf), "[%02u:%02u:%02u.%03u] ",
		st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
	if (n < 0)
		return;

	va_list ap;
	va_start(ap, fmt);
	int m = _vsnprintf(buf + n, sizeof(buf) - (size_t)n - 2, fmt, ap);
	va_end(ap);
	if (m > 0)
		n += m;

	buf[n++] = '\r';
	buf[n++] = '\n';

	EnterCriticalSection(&g_cs);
	DWORD written = 0;
	WriteFile(g_file, buf, (DWORD)n, &written, nullptr);
	LeaveCriticalSection(&g_cs);
}
