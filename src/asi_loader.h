#pragma once

// Loads *.asi plugins from the given directory so mods that expect a standard
// ASI loader keep working. Returns how many were loaded.
int loadAsiPlugins(const char* dir);
