#pragma once

#include <windows.h>

// Initializes the log file next to the DLL (or in %TEMP% if that directory is
// not writable).
void logInit(HMODULE self);

// Writes one timestamped line. Thread-safe.
void logLine(const char* fmt, ...);
