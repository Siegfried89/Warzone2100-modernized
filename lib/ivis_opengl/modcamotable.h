// ERZEUGT von gen_camo.py (Tarnmuster-Spielerfarben) - nicht von Hand aendern
#pragma once
#include <cmath>
#include <cstdint>

namespace modcamo
{
struct Scheme { const char *name; int style; float scale; uint8_t pal[4][3]; uint8_t mid[3]; };
constexpr int NUM_SCHEMES = 22;
const Scheme SCHEMES[NUM_SCHEMES] = {
	{ "Woodland", 1, 1.00f, { { 92, 107, 64 }, { 102, 77, 51 }, { 30, 30, 26 }, { 153, 143, 102 } }, { 98, 97, 63 } },
	{ "Desert tiger", 2, 1.00f, { { 189, 163, 117 }, { 133, 97, 61 }, { 77, 56, 38 }, { 217, 199, 158 } }, { 161, 134, 96 } },
	{ "Urban", 0, 1.00f, { { 168, 168, 168 }, { 120, 120, 122 }, { 72, 72, 74 }, { 31, 31, 33 } }, { 134, 134, 135 } },
	{ "Night", 1, 1.10f, { { 51, 51, 54 }, { 20, 20, 23 }, { 77, 79, 69 }, { 97, 97, 102 } }, { 55, 55, 57 } },
	{ "Rust", 1, 1.30f, { { 140, 77, 46 }, { 77, 46, 31 }, { 36, 28, 23 }, { 179, 115, 64 } }, { 119, 70, 43 } },
	{ "Navy", 0, 1.00f, { { 51, 66, 97 }, { 89, 102, 128 }, { 26, 31, 46 }, { 128, 133, 143 } }, { 57, 70, 96 } },
	{ "Flecktarn", 3, 1.40f, { { 133, 148, 84 }, { 84, 110, 56 }, { 107, 77, 51 }, { 36, 38, 28 } }, { 113, 122, 70 } },
	{ "Splinter", 4, 1.00f, { { 140, 143, 115 }, { 115, 84, 59 }, { 77, 97, 61 }, { 51, 61, 41 } }, { 117, 115, 86 } },
	{ "Chocolate chip", 5, 1.20f, { { 204, 184, 143 }, { 140, 107, 71 }, { 89, 64, 43 }, { 28, 26, 24 } }, { 169, 146, 110 } },
	{ "Tiger stripes", 2, 1.00f, { { 97, 112, 66 }, { 128, 128, 82 }, { 69, 51, 36 }, { 26, 26, 20 } }, { 93, 98, 60 } },
	{ "Snow", 0, 1.00f, { { 230, 232, 235 }, { 189, 194, 199 }, { 140, 145, 153 }, { 77, 79, 84 } }, { 198, 202, 206 } },
	{ "Sky grey", 4, 1.10f, { { 158, 173, 189 }, { 122, 133, 143 }, { 199, 207, 214 }, { 82, 92, 107 } }, { 153, 166, 178 } },
	{ "Digital woodland", 0, 0.90f, { { 92, 102, 66 }, { 107, 87, 61 }, { 148, 138, 102 }, { 33, 33, 28 } }, { 106, 104, 71 } },
	{ "Danish dots", 6, 1.30f, { { 140, 158, 77 }, { 92, 115, 51 }, { 51, 71, 36 }, { 20, 23, 18 } }, { 106, 125, 60 } },
	{ "Multi-terrain", 1, 0.80f, { { 158, 145, 110 }, { 107, 112, 77 }, { 115, 87, 61 }, { 199, 189, 158 } }, { 147, 138, 105 } },
	{ "Autumn", 1, 1.00f, { { 115, 84, 56 }, { 71, 51, 36 }, { 158, 138, 97 }, { 31, 28, 23 } }, { 94, 72, 50 } },
	{ "Desert camo", 0, 1.00f, { { 205, 187, 149 }, { 171, 149, 113 }, { 128, 106, 77 }, { 225, 214, 184 } }, { 181, 161, 126 } },
	{ "Alien splinter", 1, 0.85f, { { 24, 26, 28 }, { 0, 214, 232 }, { 64, 68, 72 }, { 128, 134, 138 } }, { 42, 97, 104 } },
	{ "Teal camo", 1, 1.15f, { { 18, 150, 148 }, { 10, 12, 13 }, { 12, 84, 90 }, { 96, 196, 190 } }, { 29, 116, 115 } },
	{ "Alien hex", 7, 1.00f, { { 26, 32, 34 }, { 62, 196, 186 }, { 18, 82, 84 }, { 6, 7, 8 } }, { 29, 71, 70 } },
	{ "Teal digital", 0, 1.00f, { { 0, 132, 132 }, { 232, 238, 236 }, { 8, 10, 10 }, { 0, 86, 88 } }, { 62, 134, 134 } },
	{ "Tiger stripes white", 2, 1.00f, { { 226, 228, 226 }, { 196, 198, 198 }, { 18, 18, 20 }, { 60, 62, 64 } }, { 171, 173, 172 } },
};

/// Tabellenzeile zu einer Spielerfarbe (0..16 Tarnmuster, 33.. Alien-Muster); -1 = kein Tarnmuster
inline int schemeOf(int colour) { return (colour >= 0 && colour < 17) ? colour : ((colour >= 33 && colour < 38) ? colour - 16 : -1); }

// Ton 0..3 des Musters am Punkt (x, y, z) - dasselbe Verfahren wie modCamoIndex im Shader (fuer die Farbfelder im Menue)
inline float hash3(float x, float y, float z) { const float v = std::sin(x * 12.9898f + y * 78.233f + z * 37.719f) * 43758.5453f; return v - std::floor(v); }
inline float noise3(float x, float y, float z)
{
	const float ix = std::floor(x), iy = std::floor(y), iz = std::floor(z);
	float fx = x - ix, fy = y - iy, fz = z - iz;
	fx = fx * fx * (3.f - 2.f * fx); fy = fy * fy * (3.f - 2.f * fy); fz = fz * fz * (3.f - 2.f * fz);
	auto H = [&](float a, float b, float c) { return hash3(ix + a, iy + b, iz + c); };
	auto L = [](float a, float b, float t) { return a + (b - a) * t; };
	const float x0 = L(H(0, 0, 0), H(1, 0, 0), fx), x1 = L(H(0, 1, 0), H(1, 1, 0), fx), x2 = L(H(0, 0, 1), H(1, 0, 1), fx), x3 = L(H(0, 1, 1), H(1, 1, 1), fx);
	return L(L(x0, x1, fy), L(x2, x3, fy), fz);
}
inline int sampleIndex(int scheme, float x, float y, float z = 0.f)   // (x, y, z: Punkt im Modell)
{
	if (scheme < 0 || scheme >= NUM_SCHEMES) { return 0; }
	const int style = SCHEMES[scheme].style;
	const float sc = SCHEMES[scheme].scale;
	int idx = 0;
	const float ox = x, oy = y, oz = z;
	if (style == 1 || style == 3 || style == 5 || style == 6 || style == 7)
	{
		x = 0.732f * ox - 0.358f * oy + 0.58f * oz; y = 0.62f * ox + 0.702f * oy - 0.349f * oz; z = -0.282f * ox + 0.616f * oy + 0.736f * oz;
	}
	if (style == 0)
	{
		const float c = 1.8f * sc, qx = std::floor(x / c), qy = std::floor(y / c), qz = std::floor(z / c);
		const float big = noise3(qx / 4.5f + 17.f, qy / 4.5f + 17.f, qz / 4.5f + 17.f), mid = noise3(qx / 1.9f + 3.f, qy / 1.9f + 3.f, qz / 1.9f + 3.f), px = hash3(qx, qy, qz);
		const float v = 0.60f * big + 0.30f * mid + 0.10f * px;
		idx = v > 0.595f ? 2 : (v > 0.50f ? 1 : (px > 0.93f ? 3 : 0));
	}
	else if (style == 1 || style == 5)
	{
		float rx = x / (9.f * sc), ry = y / (9.f * sc), rz = z / (9.f * sc);
		const float wx = noise3(rx * 1.7f + 40.f, ry * 1.7f + 40.f, rz * 1.7f + 40.f), wy = noise3(rx * 1.7f + 50.f, ry * 1.7f + 50.f, rz * 1.7f + 50.f), wz = noise3(rx * 1.7f + 60.f, ry * 1.7f + 60.f, rz * 1.7f + 60.f);
		rx += 0.45f * wx; ry += 0.45f * wy; rz += 0.45f * wz;
		const float n1 = 0.70f * noise3(rx + 5.3f, ry + 5.3f, rz + 5.3f) + 0.30f * noise3(rx * 2.3f + 1.7f, ry * 2.3f + 1.7f, rz * 2.3f + 1.7f);
		const float n2 = 0.70f * noise3(rx * 1.3f + 11.1f, ry * 1.3f + 11.1f, rz * 1.3f + 11.1f) + 0.30f * noise3(rx * 2.9f + 7.7f, ry * 2.9f + 7.7f, rz * 2.9f + 7.7f);
		if (n1 > 0.57f) { idx = 1; }
		if (n2 > 0.63f) { idx = 2; }
		if (n1 < 0.34f && n2 < 0.46f) { idx = 3; }
		if (style == 5)
		{
			idx = n1 > 0.55f ? 1 : 0;
			if (n2 > 0.66f) { idx = 2; }
			const float c = 1.3f * sc, h = hash3(std::floor(x / c), std::floor(y / c), std::floor(z / c));
			const float cl = noise3(x / (5.f * sc) + 31.f, y / (5.f * sc) + 31.f, z / (5.f * sc) + 31.f);
			if (h > 0.90f && cl > 0.55f) { idx = 3; } else if (h < 0.06f && cl > 0.5f) { idx = 0; }
		}
	}
	else if (style == 2)
	{
		const float rx = x / (14.f * sc), ry = y / (2.4f * sc), rz = z / (14.f * sc);
		const float warp = noise3(rx + 3.1f, ry * 0.25f + 3.1f, rz + 3.1f) * 2.4f;
		const float stripe = noise3(rx * 0.9f + 4.f, ry + warp, rz * 0.9f - 2.f);
		const float big = noise3(x / (12.f * sc) + 21.f, y / (12.f * sc) + 21.f, z / (12.f * sc) + 21.f);
		if (big > 0.60f) { idx = 1; }
		if (stripe > 0.60f) { idx = 2; }
		if (stripe > 0.73f) { idx = 3; }
	}
	else if (style == 3)
	{
		const float m = noise3(x / (7.f * sc) + 8.f, y / (7.f * sc) + 8.f, z / (7.f * sc) + 8.f);
		const float a = noise3(x / (2.f * sc) + 2.f, y / (2.f * sc) + 2.f, z / (2.f * sc) + 2.f);
		const float b = noise3(x / (2.f * sc) + 31.f, y / (2.f * sc) + 31.f, z / (2.f * sc) + 31.f);
		const float c = noise3(x / (1.6f * sc) + 57.f, y / (1.6f * sc) + 57.f, z / (1.6f * sc) + 57.f);
		if (a > 0.62f && m > 0.40f) { idx = 1; }
		if (b > 0.66f && m < 0.62f) { idx = 2; }
		if (c > 0.74f && m > 0.52f) { idx = 3; }
	}
	else if (style == 4)
	{
		const float ca = 0.819f, sa = 0.574f, px = ca * x - sa * z, py = y, pz = sa * x + ca * z;
		const float gx = std::floor((px + 0.45f * py) / (6.f * sc)), gy = std::floor(py / (4.5f * sc)), gz = std::floor((pz - 0.30f * px) / (6.f * sc));
		const float v = 0.65f * noise3(gx * 0.6f + 1.f, gy * 0.6f + 1.f, gz * 0.6f + 1.f) + 0.35f * hash3(gx, gy, gz);
		idx = v > 0.60f ? 1 : (v < 0.32f ? 2 : 0);
		float rain = x / (1.1f * sc) + 0.31f * std::floor(z / (1.1f * sc)); rain -= std::floor(rain);
		if (rain < 0.10f && noise3(x / (3.f * sc) + 9.f, y * 0.4f / (3.f * sc) + 9.f, z / (3.f * sc) + 9.f) > 0.62f) { idx = 3; }
	}
	else if (style == 7)
	{
		auto md = [](float a, float b) { return a - b * std::floor(a / b); };
		const float hx = (x + 0.35f * y) / (2.4f * sc), hy = (z - 0.25f * y) / (2.4f * sc);
		const float ax = md(hx, 1.f) - 0.5f, ay = md(hy, 1.7320508f) - 0.8660254f;
		const float bx = md(hx - 0.5f, 1.f) - 0.5f, by = md(hy - 0.8660254f, 1.7320508f) - 0.8660254f;
		const bool useA = ax * ax + ay * ay < bx * bx + by * by;
		const float gx = useA ? ax : bx, gy = useA ? ay : by;
		const float cx = hx - gx, cy = hy - gy;
		const float d = std::max(std::fabs(gx), 0.5f * std::fabs(gx) + 0.8660254f * std::fabs(gy));
		const float n = 0.65f * noise3(cx * 0.32f, cy * 0.32f, 3.7f) + 0.35f * hash3(std::floor(cx * 4.f + 0.5f), std::floor(cy * 4.f + 0.5f), 1.3f);
		const float m = noise3(x / (10.f * sc) + 13.f, y / (10.f * sc) + 13.f, z / (10.f * sc) + 13.f);
		if (n > 0.66f - 0.18f * m) { idx = 1; } else if (n > 0.46f) { idx = 2; }
		if (d > 0.43f) { idx = 3; }
	}
	else
	{
		const float m = noise3(x / (6.f * sc) + 4.f, y / (6.f * sc) + 4.f, z / (6.f * sc) + 4.f);
		const float a = noise3(x / (1.7f * sc) + 1.3f, y / (1.7f * sc) + 1.3f, z / (1.7f * sc) + 1.3f);
		const float b = noise3(x / (1.7f * sc) + 23.7f, y / (1.7f * sc) + 23.7f, z / (1.7f * sc) + 23.7f);
		const float c = noise3(x / (1.3f * sc) + 51.1f, y / (1.3f * sc) + 51.1f, z / (1.3f * sc) + 51.1f);
		if (a > 0.60f - 0.10f * m) { idx = 1; }
		if (b > 0.68f - 0.08f * m) { idx = 2; }
		if (c > 0.76f && m > 0.35f) { idx = 3; }
	}
	return idx;
}
}
