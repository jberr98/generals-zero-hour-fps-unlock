#include "interp.h"

#include <windows.h>

#include <cmath>
#include <cstring>

#include "config.h"

namespace interp {

namespace {

struct Entry
{
	void* obj;
	float prev[12];
	float cur[12];
	double changeMs;
	uint32_t seenGen;
	uint32_t drawableId;
	float savedPos[3];
	void* drawable;
	float savedDrawPos[3];
};

constexpr int kSlots = 8192;
constexpr uintptr_t kDrawableObjectOff = 0x88;
constexpr uintptr_t kDrawableIdOff = 0x8C;     // DrawableID m_id (unique per drawable)
constexpr uintptr_t kDrawableNextOff = 0x90;
constexpr uintptr_t kThingTransformOff = 0x8;
// Thing::m_cachedPos (Coord3D) follows m_transform in Thing: 8 + 48 = 0x38.
// HUD icons (health bar, veterancy, captions...) read it via
// Object::getHealthBoxPosition()/getPosition() during the draw.
constexpr uintptr_t kThingCachedPosOff = 0x38;
// Maximum jump (world units) interpolated in one tick. Above this it is
// treated as a teleport/spawn and the new state is shown directly.
constexpr float kMaxJump = 150.0f;
constexpr float kMaxJump2 = kMaxJump * kMaxJump;
constexpr int kMaxIter = 200000;

Entry g_entries[kSlots];
int g_count = 0;
uint32_t g_gen = 0;
Entry* g_touched[kSlots];
int g_touchedCount = 0;
int g_blendedLast = 0;

bool readable(const void* p, size_t n)
{
	if (p == nullptr)
		return false;
	MEMORY_BASIC_INFORMATION mbi;
	if (!VirtualQuery(p, &mbi, sizeof(mbi)))
		return false;
	if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
		return false;
	const uintptr_t end = (uintptr_t)p + n;
	const uintptr_t regionEnd = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
	return end <= regionEnd;
}

uint32_t hashPtr(void* p)
{
	return (uint32_t)(((uintptr_t)p >> 4) * 2654435761u) & (kSlots - 1);
}

Entry* findOrInsert(void* obj, bool& inserted)
{
	inserted = false;
	uint32_t idx = hashPtr(obj);
	for (int i = 0; i < kSlots; i++)
	{
		Entry& e = g_entries[idx];
		if (e.obj == nullptr)
		{
			memset(&e, 0, sizeof(e));
			e.obj = obj;
			g_count++;
			inserted = true;
			return &e;
		}
		if (e.obj == obj)
			return &e;
		idx = (idx + 1) & (kSlots - 1);
	}
	return nullptr;
}

bool finiteMatrix(const float* m)
{
	for (int i = 0; i < 12; i++)
	{
		if (!(m[i] == m[i]) || m[i] > 1.0e30f || m[i] < -1.0e30f)
			return false;
	}
	return true;
}

// Rotation matrix (Row[3][4] -> R[r][c] = m[r*4+c]) to quaternion (w,x,y,z).
bool matToQuat(const float* m, float q[4])
{
	const float r00 = m[0], r01 = m[1], r02 = m[2];
	const float r10 = m[4], r11 = m[5], r12 = m[6];
	const float r20 = m[8], r21 = m[9], r22 = m[10];
	const float trace = r00 + r11 + r22;

	if (trace > 0.0f)
	{
		float s = sqrtf(trace + 1.0f) * 2.0f;
		q[0] = 0.25f * s;
		q[1] = (r21 - r12) / s;
		q[2] = (r02 - r20) / s;
		q[3] = (r10 - r01) / s;
	}
	else if (r00 > r11 && r00 > r22)
	{
		float s = sqrtf(1.0f + r00 - r11 - r22) * 2.0f;
		q[0] = (r21 - r12) / s;
		q[1] = 0.25f * s;
		q[2] = (r01 + r10) / s;
		q[3] = (r02 + r20) / s;
	}
	else if (r11 > r22)
	{
		float s = sqrtf(1.0f + r11 - r00 - r22) * 2.0f;
		q[0] = (r02 - r20) / s;
		q[1] = (r01 + r10) / s;
		q[2] = 0.25f * s;
		q[3] = (r12 + r21) / s;
	}
	else
	{
		float s = sqrtf(1.0f + r22 - r00 - r11) * 2.0f;
		q[0] = (r10 - r01) / s;
		q[1] = (r02 + r20) / s;
		q[2] = (r12 + r21) / s;
		q[3] = 0.25f * s;
	}

	if (!(q[0] == q[0]) || !(q[1] == q[1]) || !(q[2] == q[2]) || !(q[3] == q[3]))
		return false;
	return true;
}

void quatToMat(const float q[4], float* m)
{
	const float w = q[0], x = q[1], y = q[2], z = q[3];
	const float xx = x * x, yy = y * y, zz = z * z;
	const float xy = x * y, xz = x * z, yz = y * z;
	const float wx = w * x, wy = w * y, wz = w * z;

	m[0] = 1.0f - 2.0f * (yy + zz);
	m[1] = 2.0f * (xy - wz);
	m[2] = 2.0f * (xz + wy);
	m[4] = 2.0f * (xy + wz);
	m[5] = 1.0f - 2.0f * (xx + zz);
	m[6] = 2.0f * (yz - wx);
	m[8] = 2.0f * (xz - wy);
	m[9] = 2.0f * (yz + wx);
	m[10] = 1.0f - 2.0f * (xx + yy);
}

void blendMatrix(const float* a, const float* b, float t, float* out)
{
	out[3] = a[3] + (b[3] - a[3]) * t;
	out[7] = a[7] + (b[7] - a[7]) * t;
	out[11] = a[11] + (b[11] - a[11]) * t;

	float qa[4], qb[4];
	if (!matToQuat(a, qa) || !matToQuat(b, qb))
	{
		memcpy(out, b, 48);
		return;
	}

	float dot = qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3];
	if (dot < 0.0f)
	{
		for (int i = 0; i < 4; i++)
			qb[i] = -qb[i];
	}

	// Shortest-path normalized linear interpolation (nlerp) of the rotation.
	const float wa = 1.0f - t;
	float q[4];
	q[0] = qa[0] * wa + qb[0] * t;
	q[1] = qa[1] * wa + qb[1] * t;
	q[2] = qa[2] * wa + qb[2] * t;
	q[3] = qa[3] * wa + qb[3] * t;

	const float len = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
	if (!(len > 0.0001f) || !(len == len))
	{
		memcpy(out, b, 48);
		return;
	}
	const float inv = 1.0f / len;
	q[0] *= inv;
	q[1] *= inv;
	q[2] *= inv;
	q[3] *= inv;

	quatToMat(q, out);
}

void processObject(void* obj, void* draw, double nowMs, double tickMs, double stepMs)
{
	// Hot path: obj/draw come from the live GameClient drawable list (single-
	// threaded between updates); avoid per-drawable VirtualQuery calls.
	float* mat = (float*)((char*)obj + kThingTransformOff);

	bool inserted = false;
	Entry* e = findOrInsert(obj, inserted);
	if (!e)
		return;
	if (!inserted && e->seenGen == g_gen)
		return; // same object seen twice in one frame
	uint32_t drawableId = 0;
	if (draw)
		drawableId = *(const uint32_t*)((char*)draw + kDrawableIdOff);
	// A cached slot whose Object/Drawable address was recycled or that was not
	// seen in the immediately preceding frame is a new/stale object (e.g.
	// short-lived ShockWave aura decal or projectile objects): start fresh
	// instead of interpolating from the dead object's old transform.
	const bool fresh = inserted || e->drawableId != drawableId ||
		e->seenGen != g_gen - 1;
	e->seenGen = g_gen;
	e->drawableId = drawableId;
	if (fresh)
	{
		memcpy(e->prev, mat, 48);
		memcpy(e->cur, mat, 48);
		e->changeMs = tickMs;
		return;
	}

	if (memcmp(e->cur, mat, 48) != 0)
	{
		bool snap = !finiteMatrix(mat);
		if (!snap)
		{
			const float dx = mat[3] - e->cur[3];
			const float dy = mat[7] - e->cur[7];
			const float dz = mat[11] - e->cur[11];
			snap = (dx * dx + dy * dy + dz * dz) > kMaxJump2;
		}
		if (snap)
		{
			memcpy(e->prev, mat, 48);
			memcpy(e->cur, mat, 48);
		}
		else
		{
			memcpy(e->prev, e->cur, 48);
			memcpy(e->cur, mat, 48);
		}
		e->changeMs = tickMs;
	}

	double alpha = (nowMs - e->changeMs) / stepMs;
	if (!(alpha >= 0.0))
		alpha = 0.0;
	if (alpha >= 1.0 || memcmp(e->prev, e->cur, 48) == 0)
		return; // the live matrix already is the current state

	blendMatrix(e->prev, e->cur, (float)alpha, mat);
	if (g_touchedCount < kSlots)
	{
		// Keep Object and Drawable cached positions in sync with the rendered
		// matrix: Object::getHealthBoxPosition() and Drawable::getPosition()
		// feed health bars and HUD icons during drawIconUI().
		float* cachedPos = (float*)((char*)e->obj + kThingCachedPosOff);
		e->savedPos[0] = cachedPos[0];
		e->savedPos[1] = cachedPos[1];
		e->savedPos[2] = cachedPos[2];
		cachedPos[0] = mat[3];
		cachedPos[1] = mat[7];
		cachedPos[2] = mat[11];
		e->drawable = draw;
		if (draw)
		{
			float* drawPos = (float*)((char*)draw + kThingCachedPosOff);
			e->savedDrawPos[0] = drawPos[0];
			e->savedDrawPos[1] = drawPos[1];
			e->savedDrawPos[2] = drawPos[2];
			drawPos[0] = mat[3];
			drawPos[1] = mat[7];
			drawPos[2] = mat[11];
		}
		g_touched[g_touchedCount++] = e;
	}
	g_blendedLast++;
}

} // namespace

void reset()
{
	memset(g_entries, 0, sizeof(g_entries));
	g_count = 0;
	g_gen = 0;
	g_touchedCount = 0;
	g_blendedLast = 0;
}

void begin(uintptr_t gameBase, double nowMs, double tickMs, double stepMs)
{
	g_touchedCount = 0;
	g_blendedLast = 0;
	if (gameBase == 0 || !(stepMs > 0.0))
		return;

	if (g_count > (kSlots * 3) / 4)
		reset();
	g_gen++;
	if (g_gen == 0)
	{
		reset();
		g_gen = 1;
	}

	void* client = *(void**)(gameBase + cfg::kTheGameClient);
	if (!readable(client, sizeof(void*)))
		return;
	void** vt = *(void***)client;
	if (!readable(vt, 0x30))
		return;

	// firstDrawable() is virtual slot 9 (vtable + 0x24).
	using FirstDrawableFn = void*(__fastcall*)(void*, void*);
	void* draw = ((FirstDrawableFn)vt[9])(client, nullptr);

	int iter = 0;
	while (draw && iter++ < kMaxIter)
	{
		void* obj = *(void**)((char*)draw + kDrawableObjectOff);
		void* next = *(void**)((char*)draw + kDrawableNextOff);
		if (obj)
			processObject(obj, draw, nowMs, tickMs, stepMs);
		draw = next;
	}
}

void end()
{
	for (int i = 0; i < g_touchedCount; i++)
	{
		Entry* e = g_touched[i];
		memcpy((char*)e->obj + kThingTransformOff, e->cur, 48);
		float* cachedPos = (float*)((char*)e->obj + kThingCachedPosOff);
		cachedPos[0] = e->savedPos[0];
		cachedPos[1] = e->savedPos[1];
		cachedPos[2] = e->savedPos[2];
		if (e->drawable)
		{
			float* drawPos = (float*)((char*)e->drawable + kThingCachedPosOff);
			drawPos[0] = e->savedDrawPos[0];
			drawPos[1] = e->savedDrawPos[1];
			drawPos[2] = e->savedDrawPos[2];
		}
	}
	g_touchedCount = 0;
}

int trackedCount()
{
	return g_count;
}

int blendedLastFrame()
{
	return g_blendedLast;
}

} // namespace interp
