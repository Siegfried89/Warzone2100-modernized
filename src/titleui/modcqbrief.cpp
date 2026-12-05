// MOD (Wunsch 05.12. 01:11, siehe modcqbrief.h): Lagebild wie in der Missionsbesprechung von Mayday - gruenes Gelaende-Drahtgitter
// des Sektors mit taktischen Zeichen (Rahmen nach Zugehoerigkeit: eigene Rechteck, feindliche Raute, nicht aufgeklaert gestrichelt;
// Staerke-Striche I/III/X/XX ueber dem Rahmen). Alles nur Linien - kein fremdes Bildmaterial.
#include "modcqbrief.h"

#include "lib/framework/frame.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/png_util.h"
#include "lib/ivis_opengl/textdraw.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/gamelib/gtime.h"
#include "lib/framework/physfs_ext.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>

namespace modcqbrief
{
namespace
{
constexpr int N = 18;              // Gitterfelder je Seite
constexpr int NP = N + 1;
constexpr float PI_F = 3.14159265f;

PIELIGHT col(int r, int g, int b, int a)
{
	PIELIGHT p; p.byte.r = static_cast<uint8_t>(r); p.byte.g = static_cast<uint8_t>(g); p.byte.b = static_cast<uint8_t>(b); p.byte.a = static_cast<uint8_t>(std::clamp(a, 0, 255)); return p;
}
PIELIGHT withAlpha(PIELIGHT c, int a) { c.byte.a = static_cast<uint8_t>(std::clamp(a, 0, 255)); return c; }

struct HeightImg
{
	std::string path;
	int cols = 0, rows = 0, w = 0, h = 0;
	bool tried = false;
	std::vector<uint8_t> px;
};
HeightImg s_img;

struct Grid
{
	int sector = -2;
	std::string terrain;
	float y[NP][NP] = {};
	bool water[NP][NP] = {};
	float range = 0.f;             // Hoehenspanne an Land (fuer "flach / huegelig / gebirgig")
};
Grid s_grid;
UDWORD s_revealStart = 0;

struct Texts
{
	WzText title, sub, relief, north;
	std::string tTitle, tSub, tRelief, tNorth;
};
std::unique_ptr<Texts> s_txt;

void loadImage()
{
	if (s_img.tried) { return; }
	s_img.tried = true;
	if (s_img.path.empty() || !PHYSFS_exists(s_img.path.c_str())) { return; }
	iV_Image im;
	if (!iV_loadImage_PNG2(s_img.path.c_str(), im, false, true)) { return; }
	s_img.w = static_cast<int>(im.width()); s_img.h = static_cast<int>(im.height());
	const unsigned ch = std::max(1u, im.channels());
	const unsigned char *b = im.bmp();
	if (b == nullptr || s_img.w <= 0 || s_img.h <= 0) { s_img.w = s_img.h = 0; return; }
	s_img.px.resize(static_cast<size_t>(s_img.w) * static_cast<size_t>(s_img.h));
	for (size_t i = 0; i < s_img.px.size(); ++i) { s_img.px[i] = b[i * ch]; }
}

float sample(float x, float y)
{
	if (s_img.px.empty()) { return 0.f; }
	x = std::clamp(x, 0.f, static_cast<float>(s_img.w - 1)); y = std::clamp(y, 0.f, static_cast<float>(s_img.h - 1));
	const int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
	const int x1 = std::min(x0 + 1, s_img.w - 1), y1 = std::min(y0 + 1, s_img.h - 1);
	const float fx = x - static_cast<float>(x0), fy = y - static_cast<float>(y0);
	auto at = [](int xx, int yy) { return static_cast<float>(s_img.px[static_cast<size_t>(yy) * static_cast<size_t>(s_img.w) + static_cast<size_t>(xx)]) / 255.f; };
	return (at(x0, y0) * (1 - fx) + at(x1, y0) * fx) * (1 - fy) + (at(x0, y1) * (1 - fx) + at(x1, y1) * fx) * fy;
}

uint32_t hash(uint32_t a)
{
	a ^= a >> 16; a *= 0x7feb352du; a ^= a >> 15; a *= 0x846ca68bu; a ^= a >> 16; return a;
}

/// Gelaendeart -> Hoehen-Faktor und Mindest-Spanne (huegelig oder flach)
void terrainScale(const std::string &t, float &mul, float &minR)
{
	if (t == "Mountains") { mul = 1.00f; minR = 0.32f; }
	else if (t == "Forest") { mul = 0.75f; minR = 0.13f; }
	else if (t == "Plateau") { mul = 0.70f; minR = 0.11f; }
	else if (t == "Desert") { mul = 0.45f; minR = 0.05f; }
	else if (t == "Jungle") { mul = 0.70f; minR = 0.10f; }    // (05.12. M4) Mittelamerika
	else if (t == "Tundra") { mul = 0.50f; minR = 0.06f; }    // (05.12. M4) Kanada
	else { mul = 0.60f; minR = 0.08f; }
}

void buildGrid(const View &v)
{
	s_grid = Grid();
	s_grid.sector = v.sector; s_grid.terrain = v.terrain;
	float raw[NP][NP];
	if (!s_img.px.empty() && s_img.cols > 0 && s_img.rows > 0)
	{
		const float pw = static_cast<float>(s_img.w) / static_cast<float>(s_img.cols), ph = static_cast<float>(s_img.h) / static_cast<float>(s_img.rows);
		for (int j = 0; j < NP; ++j)
		{
			for (int i = 0; i < NP; ++i)
			{
				raw[j][i] = sample(static_cast<float>(v.col) * pw + static_cast<float>(i) * pw / N, static_cast<float>(v.row) * ph + static_cast<float>(j) * ph / N);
			}
		}
	}
	else
	{
		// ohne Hoehenbild: Wertrauschen je Sektor (gleiche Gelaendeart-Regeln)
		const uint32_t seed = static_cast<uint32_t>(v.sector) * 2654435761u;
		for (int j = 0; j < NP; ++j)
		{
			for (int i = 0; i < NP; ++i)
			{
				float s = 0.f, a = 0.5f;
				for (int o = 0; o < 3; ++o)
				{
					const int st = 6 >> o;
					const float fx = static_cast<float>(i % st) / static_cast<float>(st), fy = static_cast<float>(j % st) / static_cast<float>(st);
					const int gx = i / st, gy = j / st;
					auto r = [&](int xx, int yy) { return static_cast<float>(hash(seed ^ static_cast<uint32_t>(xx * 73856093) ^ static_cast<uint32_t>(yy * 19349663) ^ static_cast<uint32_t>(o * 83492791)) & 1023u) / 1023.f; };
					const float v0 = r(gx, gy) * (1 - fx) + r(gx + 1, gy) * fx, v1 = r(gx, gy + 1) * (1 - fx) + r(gx + 1, gy + 1) * fx;
					s += (v0 * (1 - fy) + v1 * fy) * a; a *= 0.5f;
				}
				raw[j][i] = 0.04f + s * 0.8f;
			}
		}
		if (v.land < 0.15f) { for (auto &row : raw) { for (float &f : row) { f = 0.f; } } }
	}
	float lo = 1e9f, hi = -1e9f;
	for (int j = 0; j < NP; ++j)
	{
		for (int i = 0; i < NP; ++i)
		{
			s_grid.water[j][i] = raw[j][i] < 0.02f;
			if (!s_grid.water[j][i]) { lo = std::min(lo, raw[j][i]); hi = std::max(hi, raw[j][i]); }
		}
	}
	float mul = 1.f, minR = 0.1f;
	terrainScale(v.terrain, mul, minR);
	float k = 0.f;
	if (hi > lo)
	{
		const float span = (hi - lo) * mul;
		k = mul;
		if (span < minR) { k = minR / (hi - lo); }
		if ((hi - lo) * k > 0.55f) { k = 0.55f / (hi - lo); }
		s_grid.range = (hi - lo) * k;
	}
	for (int j = 0; j < NP; ++j)
	{
		for (int i = 0; i < NP; ++i) { s_grid.y[j][i] = s_grid.water[j][i] ? 0.f : 0.035f + (raw[j][i] - lo) * k; }
	}
	s_revealStart = realTime;
}

struct Proj
{
	float cx = 0, cy = 0, S = 1, cosY = 1, sinY = 0, sinP = 0.64f, cosP = 0.77f;
	void at(float wx, float wy, float wz, float &sx, float &sy, float &dep) const
	{
		const float rx = wx * cosY - wz * sinY, rz = wx * sinY + wz * cosY;
		dep = rz * cosP + wy * sinP;
		const float f = 1.f / (1.f - dep * 0.11f);
		sx = cx + rx * S * f;
		sy = cy + (rz * sinP - wy * cosP) * S * f;
	}
};

float waterY(int i, int j)
{
	return 0.008f * std::sin(static_cast<float>(realTime) / 700.f + static_cast<float>(i) * 0.8f + static_cast<float>(j) * 0.5f);
}

void gridPoint(const Proj &p, int i, int j, float &sx, float &sy, float &dep)
{
	const float wy = s_grid.water[j][i] ? waterY(i, j) : s_grid.y[j][i];
	p.at(static_cast<float>(i) / N * 2.f - 1.f, wy, static_cast<float>(j) / N * 2.f - 1.f, sx, sy, dep);
}

/// Bodenpunkt an einer beliebigen Stelle (u, v 0..1)
void groundAt(const Proj &p, float u, float v, float &sx, float &sy, float &dep)
{
	u = std::clamp(u, 0.f, 1.f); v = std::clamp(v, 0.f, 1.f);
	const float fi = u * N, fj = v * N;
	const int i0 = std::min(static_cast<int>(fi), N - 1), j0 = std::min(static_cast<int>(fj), N - 1);
	const float ax = fi - static_cast<float>(i0), ay = fj - static_cast<float>(j0);
	auto Y = [](int i, int j) { return s_grid.water[j][i] ? 0.f : s_grid.y[j][i]; };
	const float wy = (Y(i0, j0) * (1 - ax) + Y(i0 + 1, j0) * ax) * (1 - ay) + (Y(i0, j0 + 1) * (1 - ax) + Y(i0 + 1, j0 + 1) * ax) * ay;
	p.at(u * 2.f - 1.f, wy, v * 2.f - 1.f, sx, sy, dep);
}

glm::ivec4 L(float x0, float y0, float x1, float y1)
{
	return glm::ivec4(static_cast<int>(std::lround(x0)), static_cast<int>(std::lround(y0)), static_cast<int>(std::lround(x1)), static_cast<int>(std::lround(y1)));
}

/// Vieleck (geschlossen oder offen) aus Punkten in Rahmen-Koordinaten (-1..1) -> Linien
void poly(std::vector<glm::ivec4> &out, float cx, float cy, float hw, float hh, std::initializer_list<float> pts, bool closed)
{
	std::vector<float> v(pts);
	const size_t n = v.size() / 2;
	for (size_t k = 0; k + 1 < n + (closed ? 1 : 0); ++k)
	{
		const size_t a = k, b = (k + 1) % n;
		out.push_back(L(cx + v[a * 2] * hw, cy + v[a * 2 + 1] * hh, cx + v[b * 2] * hw, cy + v[b * 2 + 1] * hh));
	}
}

void ellipse(std::vector<glm::ivec4> &out, float cx, float cy, float rx, float ry, int seg = 12, float a0 = 0.f, float a1 = 2.f * PI_F)
{
	for (int k = 0; k < seg; ++k)
	{
		const float t0 = a0 + (a1 - a0) * static_cast<float>(k) / static_cast<float>(seg), t1 = a0 + (a1 - a0) * static_cast<float>(k + 1) / static_cast<float>(seg);
		out.push_back(L(cx + std::cos(t0) * rx, cy + std::sin(t0) * ry, cx + std::cos(t1) * rx, cy + std::sin(t1) * ry));
	}
}

/// Zeichen im Rahmen (Mitte cx/cy, halbe Breite/Hoehe des Innenraums)
void glyph(std::vector<glm::ivec4> &o, Glyph g, float cx, float cy, float hw, float hh)
{
	switch (g)
	{
	case G_INF: poly(o, cx, cy, hw, hh, {-1, -1, 1, 1}, false); poly(o, cx, cy, hw, hh, {-1, 1, 1, -1}, false); break;
	case G_ARMOUR: ellipse(o, cx, cy, hw * 0.7f, hh * 0.5f); break;
	case G_ARTY: for (int k = -1; k <= 1; ++k) { o.push_back(L(cx - hh * 0.25f, cy + static_cast<float>(k), cx + hh * 0.25f, cy + static_cast<float>(k))); } break;
	case G_AA: ellipse(o, cx, cy + hh * 0.9f, hw * 0.75f, hh * 1.1f, 8, PI_F, 2.f * PI_F); break;
	case G_MIXED: poly(o, cx, cy, hw, hh, {-1, -1, 1, 1}, false); poly(o, cx, cy, hw, hh, {-1, 1, 1, -1}, false); ellipse(o, cx, cy, hw * 0.6f, hh * 0.45f); break;
	case G_AIR: poly(o, cx, cy, hw, hh, {-0.8f, -0.55f, 0.8f, 0.55f, 0.8f, -0.55f, -0.8f, 0.55f}, true); break;
	case G_UNKNOWN: ellipse(o, cx, cy - hh * 0.35f, hw * 0.3f, hh * 0.35f, 6, -PI_F, 0.5f * PI_F); o.push_back(L(cx, cy, cx, cy + hh * 0.35f)); o.push_back(L(cx, cy + hh * 0.7f, cx, cy + hh * 0.85f)); break;
	case G_BASE: o.push_back(L(cx - hw * 0.5f, cy + hh * 0.9f, cx - hw * 0.5f, cy - hh * 0.9f)); poly(o, cx, cy, hw, hh, {-0.5f, -0.9f, 0.7f, -0.45f, -0.5f, 0.0f}, false); break;
	case G_SENSOR: ellipse(o, cx, cy - hh * 0.1f, hw * 0.6f, hh * 0.55f, 6, 0.15f * PI_F, 0.85f * PI_F); o.push_back(L(cx, cy + hh * 0.3f, cx, cy + hh * 0.9f)); o.push_back(L(cx, cy + hh * 0.3f, cx + hw * 0.35f, cy - hh * 0.6f)); break;
	case G_FIRE: ellipse(o, cx, cy, hh * 0.7f, hh * 0.7f, 10); o.push_back(L(cx - hh, cy, cx + hh, cy)); o.push_back(L(cx, cy - hh, cx, cy + hh)); break;
	case G_AIRBASE: o.push_back(L(cx, cy - hh * 0.95f, cx, cy + hh * 0.95f)); poly(o, cx, cy, hw, hh, {-0.9f, 0.05f, 0.0f, -0.35f, 0.9f, 0.05f}, false); poly(o, cx, cy, hw, hh, {-0.35f, 0.9f, 0.0f, 0.7f, 0.35f, 0.9f}, false); break;
	case G_TOWN: poly(o, cx - hw * 0.45f, cy, hw * 0.4f, hh, {-1, 0.9f, -1, -0.1f, 0, -0.8f, 1, -0.1f, 1, 0.9f}, false); poly(o, cx + hw * 0.45f, cy, hw * 0.4f, hh, {-1, 0.9f, -1, -0.4f, 1, -0.4f, 1, 0.9f}, false); break;
	case G_NUKE: ellipse(o, cx, cy, hh * 0.2f, hh * 0.2f, 6); for (int k = 0; k < 3; ++k) { const float a = -PI_F / 2.f + static_cast<float>(k) * 2.f * PI_F / 3.f; ellipse(o, cx, cy, hh * 0.85f, hh * 0.85f, 3, a - 0.45f, a + 0.45f); o.push_back(L(cx + std::cos(a - 0.45f) * hh * 0.35f, cy + std::sin(a - 0.45f) * hh * 0.35f, cx + std::cos(a - 0.45f) * hh * 0.85f, cy + std::sin(a - 0.45f) * hh * 0.85f)); o.push_back(L(cx + std::cos(a + 0.45f) * hh * 0.35f, cy + std::sin(a + 0.45f) * hh * 0.35f, cx + std::cos(a + 0.45f) * hh * 0.85f, cy + std::sin(a + 0.45f) * hh * 0.85f)); } break;
	case G_SAT: poly(o, cx, cy, hw, hh, {-0.2f, -0.35f, 0.2f, -0.35f, 0.2f, 0.35f, -0.2f, 0.35f}, true); poly(o, cx, cy, hw, hh, {-0.95f, -0.25f, -0.35f, -0.25f, -0.35f, 0.25f, -0.95f, 0.25f}, true); poly(o, cx, cy, hw, hh, {0.35f, -0.25f, 0.95f, -0.25f, 0.95f, 0.25f, 0.35f, 0.25f}, true); break;
	case G_HQ:
	{
		std::vector<float> s;
		for (int k = 0; k < 10; ++k) { const float a = -PI_F / 2.f + static_cast<float>(k) * PI_F / 5.f, r = (k % 2) ? 0.42f : 1.f; s.push_back(std::cos(a) * r * hh / hw); s.push_back(std::sin(a) * r); }
		for (size_t k = 0; k < 10; ++k) { const size_t b = (k + 1) % 10; o.push_back(L(cx + s[k * 2] * hw, cy + s[k * 2 + 1] * hh, cx + s[b * 2] * hw, cy + s[b * 2 + 1] * hh)); }
		break;
	}
	case G_LAB:   // Forschungsbasis: Kolben
		o.push_back(L(cx - hw * 0.18f, cy - hh * 0.85f, cx - hw * 0.18f, cy - hh * 0.2f)); o.push_back(L(cx + hw * 0.18f, cy - hh * 0.85f, cx + hw * 0.18f, cy - hh * 0.2f));
		poly(o, cx, cy, hw, hh, {-0.18f, -0.2f, -0.7f, 0.85f, 0.7f, 0.85f, 0.18f, -0.2f}, false);
		o.push_back(L(cx - hw * 0.45f, cy + hh * 0.35f, cx + hw * 0.45f, cy + hh * 0.35f));
		break;
	case G_RESCUE: o.push_back(L(cx - hh * 0.8f, cy, cx + hh * 0.8f, cy)); o.push_back(L(cx, cy - hh * 0.8f, cx, cy + hh * 0.8f)); o.push_back(L(cx - hh * 0.8f, cy + 1, cx + hh * 0.8f, cy + 1)); o.push_back(L(cx + 1, cy - hh * 0.8f, cx + 1, cy + hh * 0.8f)); break;
	case G_CONVOY: poly(o, cx, cy, hw, hh, {-0.9f, 0.4f, -0.9f, -0.5f, 0.3f, -0.5f, 0.3f, 0.4f}, true); poly(o, cx, cy, hw, hh, {0.3f, -0.2f, 0.75f, -0.2f, 0.9f, 0.1f, 0.9f, 0.4f, 0.3f, 0.4f}, false); ellipse(o, cx - hw * 0.55f, cy + hh * 0.6f, hh * 0.2f, hh * 0.2f, 6); ellipse(o, cx + hw * 0.55f, cy + hh * 0.6f, hh * 0.2f, hh * 0.2f, 6); break;
	case G_PILOT: ellipse(o, cx, cy - hh * 0.1f, hw * 0.75f, hh * 0.7f, 8, PI_F, 2.f * PI_F); poly(o, cx, cy, hw, hh, {-0.75f, -0.1f, 0.0f, 0.8f, 0.75f, -0.1f}, false); o.push_back(L(cx, cy - hh * 0.1f, cx, cy + hh * 0.8f)); break;
	default: break;
	}
}

void lineDashed(std::vector<glm::ivec4> &o, float x0, float y0, float x1, float y1, float dash)
{
	const float len = std::hypot(x1 - x0, y1 - y0);
	const int n = std::max(1, static_cast<int>(len / dash));
	for (int k = 0; k < n; k += 2)
	{
		const float a = static_cast<float>(k) / static_cast<float>(n), b = std::min(1.f, static_cast<float>(k + 1) / static_cast<float>(n));
		o.push_back(L(x0 + (x1 - x0) * a, y0 + (y1 - y0) * a, x0 + (x1 - x0) * b, y0 + (y1 - y0) * b));
	}
}

struct Placed { const Symbol *s; float u, v, dep; };

void drawSymbol(const Proj &p, const Placed &pl, float sc)
{
	const Symbol &s = *pl.s;
	float gx, gy, gd; groundAt(p, pl.u, pl.v, gx, gy, gd);
	std::vector<glm::ivec4> o;
	const PIELIGHT c = s.colour;
	if (s.glyph == G_OIL)
	{
		// Pumpe(n) ("Pferdekopf"): Grundplatte, Bock, nickender Balken mit Kopf und Gestaenge
		const int n = std::clamp(s.count, 1, 3);
		for (int k = 0; k < n; ++k)
		{
			const float x = gx + (static_cast<float>(k) - static_cast<float>(n - 1) / 2.f) * 15.f * sc;
			const float a = 0.28f * std::sin(static_cast<float>(realTime) / 420.f + static_cast<float>(k) * 1.7f);
			const float py = gy - 9.f * sc, bl = 7.5f * sc;
			const float hx = x + std::cos(a) * bl, hy = py + std::sin(a) * bl, tx = x - std::cos(a) * bl * 0.8f, ty = py - std::sin(a) * bl * 0.8f;
			o.push_back(L(x - 8.f * sc, gy, x + 8.f * sc, gy));
			o.push_back(L(x - 3.f * sc, gy, x, py)); o.push_back(L(x + 3.f * sc, gy, x, py));
			o.push_back(L(tx, ty, hx, hy));
			o.push_back(L(hx, hy - 2.f * sc, hx + 1.5f * sc, hy + 2.f * sc));
			o.push_back(L(hx + 1.f * sc, hy + 2.f * sc, hx + 1.f * sc, gy));
			o.push_back(L(tx - 1.5f * sc, ty, tx - 1.5f * sc, ty + 3.f * sc)); o.push_back(L(tx + 0.5f * sc, ty, tx + 0.5f * sc, ty + 3.f * sc));
		}
		iV_Lines(o, c);
		return;
	}
	if (s.glyph == G_CRATER)
	{
		const int n = std::clamp(s.count, 1, 4);
		for (int k = 0; k < n; ++k)
		{
			const float x = gx + (static_cast<float>(k % 2) - 0.5f) * 9.f * sc, y = gy + (static_cast<float>(k / 2) - 0.3f) * 5.f * sc;
			ellipse(o, x, y, 3.5f * sc, 1.8f * sc, 8);
		}
		iV_Lines(o, c);
		return;
	}
	// Pfeil am Boden fuer Verbaende am Rand (Anmarsch / Abmarsch)
	if (s.edgeDx != 0.f || s.edgeDy != 0.f)
	{
		const float len = std::hypot(s.edgeDx, s.edgeDy);
		const float dx = s.edgeDx / len, dy = s.edgeDy / len;
		float ax, ay, ad, bx, by, bd;
		if (s.outward) { groundAt(p, pl.u, pl.v, ax, ay, ad); groundAt(p, pl.u + dx * 0.16f, pl.v + dy * 0.16f, bx, by, bd); }
		else { groundAt(p, pl.u, pl.v, ax, ay, ad); groundAt(p, pl.u - dx * 0.22f, pl.v - dy * 0.22f, bx, by, bd); }
		std::vector<glm::ivec4> ar;
		ar.push_back(L(ax, ay, bx, by)); ar.push_back(L(ax, ay + 1, bx, by + 1));
		const float hx = bx - ax, hy = by - ay, hl = std::max(1.f, std::hypot(hx, hy));
		const float ux = hx / hl, uy = hy / hl, hs = 6.f * sc;
		ar.push_back(L(bx, by, bx - ux * hs - uy * hs * 0.6f, by - uy * hs + ux * hs * 0.6f));
		ar.push_back(L(bx, by, bx - ux * hs + uy * hs * 0.6f, by - uy * hs - ux * hs * 0.6f));
		iV_Lines(ar, withAlpha(c, 230));
	}
	const float stem = 13.f * sc, hw = 11.f * sc, hh = 7.5f * sc;
	const float cx = gx, cy = gy - stem - hh;
	// Stiel mit Fusspunkt
	o.push_back(L(gx, gy, gx, cy + hh)); o.push_back(L(gx - 2.f * sc, gy, gx + 2.f * sc, gy));
	// dunkler Grund hinter dem Zeichen
	if (s.frame == F_HOSTILE)
	{
		std::vector<glm::ivec4> fill;
		const float r = hh * 1.6f;
		for (float yy = -r + 1; yy < r; yy += 1.f) { const float w = (r - std::abs(yy)) * (hw / hh) * 0.95f; fill.push_back(L(cx - w, cy + yy, cx + w, cy + yy)); }
		iV_Lines(fill, col(0, 10, 4, 215));
	}
	else { pie_UniTransBoxFill(cx - hw, cy - hh, cx + hw, cy + hh, col(0, 10, 4, 215)); }
	// Rahmen
	if (s.frame == F_HOSTILE)
	{
		const float r = hh * 1.6f, rw = r * (hw / hh) * 0.95f;
		const float P[4][2] = {{cx, cy - r}, {cx + rw, cy}, {cx, cy + r}, {cx - rw, cy}};
		for (int k = 0; k < 4; ++k)
		{
			const float *a = P[k], *b = P[(k + 1) % 4];
			if (s.unconfirmed) { lineDashed(o, a[0], a[1], b[0], b[1], 3.f * sc); } else { o.push_back(L(a[0], a[1], b[0], b[1])); }
		}
		if (s.installation) { o.push_back(L(cx - rw * 0.35f, cy - r * 0.65f - 3.f * sc, cx + rw * 0.35f, cy - r * 0.65f - 3.f * sc)); }
		glyph(o, s.glyph, cx, cy, hw * 0.55f, hh * 0.62f);
	}
	else
	{
		const float P[4][2] = {{cx - hw, cy - hh}, {cx + hw, cy - hh}, {cx + hw, cy + hh}, {cx - hw, cy + hh}};
		for (int k = 0; k < 4; ++k)
		{
			const float *a = P[k], *b = P[(k + 1) % 4];
			if (s.unconfirmed) { lineDashed(o, a[0], a[1], b[0], b[1], 3.f * sc); } else { o.push_back(L(a[0], a[1], b[0], b[1])); }
		}
		if (s.installation) { pie_UniTransBoxFill(cx - hw * 0.4f, cy - hh - 3.f * sc, cx + hw * 0.4f, cy - hh, c); }
		glyph(o, s.glyph, cx, cy, hw * 0.78f, hh * 0.72f);
	}
	// Staerke-Striche (I / III / X / XX)
	if (s.echelon > 0)
	{
		const float ey = cy - hh * (s.frame == F_HOSTILE ? 1.6f : 1.f) - 3.f * sc - (s.installation ? 3.f * sc : 0.f);
		const float t = 4.f * sc;
		auto bar = [&](float x) { o.push_back(L(x, ey, x, ey - t)); };
		auto cross = [&](float x) { o.push_back(L(x - t * 0.5f, ey, x + t * 0.5f, ey - t)); o.push_back(L(x - t * 0.5f, ey - t, x + t * 0.5f, ey)); };
		switch (s.echelon)
		{
		case 1: bar(cx); break;
		case 2: bar(cx - 3.f * sc); bar(cx); bar(cx + 3.f * sc); break;
		case 3: cross(cx); break;
		default: cross(cx - 3.f * sc); cross(cx + 3.f * sc); break;
		}
	}
	iV_Lines(o, c);
	// Staerke-Balken
	if (s.strength < 100)
	{
		const float by = cy + hh * (s.frame == F_HOSTILE ? 1.6f : 1.f) + 2.f * sc;
		pie_UniTransBoxFill(cx - hw, by, cx + hw, by + 2.f * sc, col(30, 30, 30, 220));
		const float f = std::clamp(static_cast<float>(s.strength) / 100.f, 0.f, 1.f);
		pie_UniTransBoxFill(cx - hw, by, cx - hw + 2.f * hw * f, by + 2.f * sc, f > 0.5f ? col(90, 230, 90, 240) : (f > 0.25f ? col(240, 200, 60, 240) : col(240, 70, 50, 240)));
	}
}

void setTextCached(WzText &t, std::string &cache, const std::string &s, iV_fonts f)
{
	if (cache != s) { cache = s; t.setText(WzString::fromUtf8(s), f); }
}
} // namespace

void setHeightImage(const std::string &path, int cols, int rows)
{
	if (s_img.path != path || s_img.cols != cols || s_img.rows != rows)
	{
		s_img = HeightImg();
		s_img.path = path; s_img.cols = cols; s_img.rows = rows;
		s_grid.sector = -2;
	}
}

void shutdown()
{
	s_txt.reset();
	s_img = HeightImg();
	s_grid = Grid();
}

void draw(float x0, float y0, float x1, float y1, const View &v)
{
	if (x1 - x0 < 120.f || y1 - y0 < 120.f) { return; }
	loadImage();
	if (!s_txt) { s_txt = std::make_unique<Texts>(); }
	if (v.sector != s_grid.sector || v.terrain != s_grid.terrain) { buildGrid(v); }
	const float W = x1 - x0, sc = std::clamp(W / 190.f, 0.9f, 2.0f);
	// Rahmen wie ein Monitor der Besprechung
	pie_DrawRoundedBox(x0, y0, x1, y1, col(2, 12, 6, 238), 4.f, col(70, 200, 100, 190), 1.5f);
	const float pad = 8.f;
	setTextCached(s_txt->title, s_txt->tTitle, v.title, font_regular_bold);
	setTextCached(s_txt->sub, s_txt->tSub, v.subtitle, font_small);
	const float lh1 = static_cast<float>(iV_GetTextLineSize(font_regular_bold)), lh2 = static_cast<float>(iV_GetTextLineSize(font_small));
	s_txt->title.render(x0 + pad, y0 + pad + lh1 * 0.75f, col(110, 255, 130, 255));
	s_txt->sub.render(x0 + pad, y0 + pad + lh1 + lh2 * 0.7f, col(80, 200, 110, 255));
	const float gy0 = y0 + pad + lh1 + lh2 + 6.f, gy1 = y1 - pad - lh2 - 4.f;
	// Gelaendegitter
	Proj p;
	const float yaw = 0.5f * std::sin(static_cast<float>(realTime) / 6500.f);
	p.cosY = std::cos(yaw); p.sinY = std::sin(yaw);
	p.cx = (x0 + x1) / 2.f;
	p.S = std::min(W / 3.25f, (gy1 - gy0) / 2.2f);
	p.cy = (gy0 + gy1) / 2.f + p.S * 0.05f;
	// Sockel: Kanten hinunter auf die Grundplatte (Holotisch)
	{
		std::vector<glm::ivec4> base;
		const float by = -0.10f;
		auto corner = [&](int i, int j, float &sx, float &sy) { float d; p.at(static_cast<float>(i) / N * 2.f - 1.f, by, static_cast<float>(j) / N * 2.f - 1.f, sx, sy, d); };
		float c[4][2];
		corner(0, 0, c[0][0], c[0][1]); corner(N, 0, c[1][0], c[1][1]); corner(N, N, c[2][0], c[2][1]); corner(0, N, c[3][0], c[3][1]);
		for (int k = 0; k < 4; ++k) { base.push_back(L(c[k][0], c[k][1], c[(k + 1) % 4][0], c[(k + 1) % 4][1])); }
		for (int k = 0; k <= N; k += 3)
		{
			const int pts[4][2] = {{k, 0}, {N, k}, {k, N}, {0, k}};
			for (const auto &q : pts)
			{
				float ax, ay, ad, bx, by2; gridPoint(p, q[0], q[1], ax, ay, ad); corner(q[0], q[1], bx, by2);
				base.push_back(L(ax, ay, bx, by2));
			}
		}
		iV_Lines(base, col(60, 170, 90, 90));
	}
	const float reveal = std::min(1.f, static_cast<float>(realTime - s_revealStart) / 420.f);
	const int revealRows = static_cast<int>(reveal * static_cast<float>(NP) + 0.999f);
	std::array<std::vector<glm::ivec4>, 4> landL, waterL;
	float SX[NP][NP], SY[NP][NP], SD[NP][NP];
	for (int j = 0; j < NP; ++j) { for (int i = 0; i < NP; ++i) { gridPoint(p, i, j, SX[j][i], SY[j][i], SD[j][i]); } }
	auto bucket = [](float d) { return std::clamp(static_cast<int>((d + 1.3f) / 2.6f * 4.f), 0, 3); };
	for (int j = 0; j < NP; ++j)
	{
		if (N - j >= revealRows) { continue; }   // Aufbau von vorn (Sueden) nach hinten
		for (int i = 0; i < NP; ++i)
		{
			if (i < N)
			{
				const bool w = s_grid.water[j][i] && s_grid.water[j][i + 1];
				(w ? waterL : landL)[static_cast<size_t>(bucket((SD[j][i] + SD[j][i + 1]) / 2.f))].push_back(L(SX[j][i], SY[j][i], SX[j][i + 1], SY[j][i + 1]));
			}
			if (j < N && N - (j + 1) < revealRows)
			{
				const bool w = s_grid.water[j][i] && s_grid.water[j + 1][i];
				(w ? waterL : landL)[static_cast<size_t>(bucket((SD[j][i] + SD[j + 1][i]) / 2.f))].push_back(L(SX[j][i], SY[j][i], SX[j + 1][i], SY[j + 1][i]));
			}
		}
	}
	static const int A[4] = {85, 135, 190, 250};
	for (int b = 0; b < 4; ++b)
	{
		if (!waterL[static_cast<size_t>(b)].empty()) { iV_Lines(waterL[static_cast<size_t>(b)], col(40, 170, 190, A[b] * 3 / 4)); }
		if (!landL[static_cast<size_t>(b)].empty()) { iV_Lines(landL[static_cast<size_t>(b)], col(80, 255, 110, A[b])); }
	}
	// Nordmarke ueber der hinteren Kante
	{
		float top = 0.f;
		for (int i = 0; i < NP; ++i) { top = std::max(top, s_grid.y[0][i]); }
		float nx, ny, nd; p.at(0.f, top + 0.08f, -1.08f, nx, ny, nd);
		setTextCached(s_txt->north, s_txt->tNorth, "N", font_small);
		const float tw = static_cast<float>(s_txt->north.width());
		pie_UniTransBoxFill(nx - tw / 2.f - 2.f, ny - static_cast<float>(iV_GetTextLineSize(font_small)) * 0.75f, nx + tw / 2.f + 2.f, ny + 2.f, col(2, 12, 6, 200));
		s_txt->north.render(nx - tw / 2.f, ny, col(120, 230, 140, 240));
	}
	// Abtastzeile laeuft alle 4 s von Norden nach Sueden ueber das Gitter
	if (reveal >= 1.f)
	{
		const int sj = static_cast<int>((realTime % 4000u) * static_cast<UDWORD>(NP) / 4000u);
		std::vector<glm::ivec4> sw;
		for (int i = 0; i < N; ++i) { sw.push_back(L(SX[sj][i], SY[sj][i], SX[sj][i + 1], SY[sj][i + 1])); }
		iV_Lines(sw, col(210, 255, 210, 200));
	}
	// Zeichen: Plaetze verteilen (Anlagen zuerst nahe der Mitte, dann Verbaende, dann Bohrtuerme/Krater), hinten zuerst zeichnen
	if (reveal >= 1.f)
	{
		std::vector<Placed> placed;
		std::vector<std::pair<float, float>> used;
		auto landAt = [](float u, float v) { const int i = std::clamp(static_cast<int>(std::lround(u * N)), 0, N), j = std::clamp(static_cast<int>(std::lround(v * N)), 0, N); return !s_grid.water[j][i]; };
		uint32_t hs = hash(static_cast<uint32_t>(v.sector) * 977u + 13u);
		for (int pass = 0; pass < 3; ++pass)
		{
			for (const Symbol &s : v.symbols)
			{
				const bool inst = s.installation, ground = s.glyph == G_OIL || s.glyph == G_CRATER;
				if ((ground ? 2 : (inst ? 0 : 1)) != pass) { continue; }
				float bu = 0.5f, bv = 0.5f;
				if (s.edgeDx != 0.f || s.edgeDy != 0.f)
				{
					const float len = std::hypot(s.edgeDx, s.edgeDy);
					bu = 0.5f + s.edgeDx / len * (s.outward ? 0.18f : 0.40f); bv = 0.5f + s.edgeDy / len * (s.outward ? 0.18f : 0.40f);
				}
				else
				{
					float best = -1.f;
					for (int k = 0; k < 40; ++k)
					{
						hs = hash(hs + static_cast<uint32_t>(k));
						const float u = 0.2f + 0.6f * static_cast<float>(hs & 1023u) / 1023.f, vv = 0.38f + 0.5f * static_cast<float>((hs >> 10) & 1023u) / 1023.f;   // vordere Haelfte: Zeichen bleiben im Bild
						float dmin = 10.f;
						for (const auto &q : used) { dmin = std::min(dmin, std::hypot(u - q.first, vv - q.second)); }
						float score = dmin - (inst ? std::hypot(u - 0.5f, vv - 0.5f) * 0.6f : 0.f) + (landAt(u, vv) ? 0.5f : 0.f);
						if (score > best) { best = score; bu = u; bv = vv; }
					}
				}
				used.push_back({bu, bv});
				float sx, sy, d; groundAt(p, bu, bv, sx, sy, d);
				placed.push_back({&s, bu, bv, d});
			}
		}
		std::stable_sort(placed.begin(), placed.end(), [](const Placed &a, const Placed &b) { return a.dep < b.dep; });
		for (const Placed &pl : placed) { drawSymbol(p, pl, sc); }
	}
	// Bildzeilen wie auf dem Monitor
	{
		std::vector<glm::ivec4> scan;
		for (float yy = y0 + 2.f; yy < y1 - 2.f; yy += 3.f) { scan.push_back(L(x0 + 2.f, yy, x1 - 2.f, yy)); }
		iV_Lines(scan, col(0, 0, 0, 45));
	}
	// Fusszeile: Relief
	const char *rel = s_grid.range > 0.30f ? N_("mountainous") : (s_grid.range > 0.11f ? N_("hilly") : N_("flat"));
	const std::string foot = v.land < 0.15f ? std::string(_("Relief: open sea")) : astringf(_("Relief: %s"), gettext(rel));
	setTextCached(s_txt->relief, s_txt->tRelief, foot, font_small);
	s_txt->relief.render(x0 + pad, y1 - pad, col(80, 200, 110, 255));
}
}
