#pragma once

#include <cstddef>
#include <cstdint>

// Finds a pattern like "A1 ? ? ? ? 8B 50 04" inside [start, start + size).
// Returns the absolute address of the first match, or 0.
uintptr_t scanPattern(uintptr_t start, size_t size, const char* pattern);
