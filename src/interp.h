#pragma once

#include <cstdint>

// Visual interpolation of object transforms between logic ticks.
// During each draw the object's matrix is temporarily replaced by a blend of
// the previous tick state and the current one.
namespace interp {

// Forget all state (mode change, loading, leaving a match...).
void reset();

// Before drawing: compute and apply the interpolated matrices.
void begin(uintptr_t gameBase, double nowMs, double tickMs, double stepMs);

// After drawing: restore the real logic matrices.
void end();

int trackedCount();
int blendedLastFrame();

} // namespace interp
