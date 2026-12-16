// Assert-based checks for pure core logic (no game process needed).
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "../src/interp.cpp"
#include "../src/sigscan.h"

static void testSigscan()
{
	const unsigned char buf[] = {0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
	const uintptr_t base = (uintptr_t)buf;
	assert(scanPattern(base, sizeof(buf), "00 11 22") == base);
	assert(scanPattern(base, sizeof(buf), "11 ? 33") == base + 1);
	assert(scanPattern(base, sizeof(buf), "22 33 ? 55 66") == base + 2);
	assert(scanPattern(base, sizeof(buf), "44 55 66") == base + 4);
	assert(scanPattern(base, sizeof(buf), "77 88") == 0);
	assert(scanPattern(base, 2, "00 11 22") == 0);
	assert(scanPattern(base, sizeof(buf), "zz") == 0);
}

static void testBlend()
{
	const float a[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
	const float b[12] = {1, 0, 0, 10, 0, 1, 0, 20, 0, 0, 1, 30};
	float out[12];

	interp::blendMatrix(a, b, 0.5f, out);
	assert(fabsf(out[3] - 5.0f) < 1.0e-4f);
	assert(fabsf(out[7] - 10.0f) < 1.0e-4f);
	assert(fabsf(out[11] - 15.0f) < 1.0e-4f);
	assert(fabsf(out[0] - 1.0f) < 1.0e-4f && fabsf(out[5] - 1.0f) < 1.0e-4f &&
		fabsf(out[10] - 1.0f) < 1.0e-4f);

	// Midpoint rotation stays finite and orthonormal.
	const float r1[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
	const float r2[12] = {0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1, 0};
	interp::blendMatrix(r1, r2, 0.5f, out);
	for (int i = 0; i < 12; i++)
		assert(out[i] == out[i]);
	for (int r = 0; r < 3; r++)
	{
		const float* row = out + r * 4;
		const float len = sqrtf(row[0] * row[0] + row[1] * row[1] + row[2] * row[2]);
		assert(fabsf(len - 1.0f) < 1.0e-3f);
	}

	// Non-finite rotation falls back to the current matrix.
	float bad[12];
	memcpy(bad, b, sizeof(bad));
	bad[0] = NAN;
	interp::blendMatrix(a, bad, 0.5f, out);
	assert(memcmp(out, bad, sizeof(bad)) == 0);
}

int main()
{
	testSigscan();
	testBlend();
	return 0;
}
