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
#include "lib/ivis_opengl/imd.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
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
void ellipse(std::vector<glm::ivec4> &out, float cx, float cy, float rx, float ry, int seg = 12, float a0 = 0.f, float a1 = 2.f * PI_F)
{
	for (int k = 0; k < seg; ++k)
	{
		const float t0 = a0 + (a1 - a0) * static_cast<float>(k) / static_cast<float>(seg), t1 = a0 + (a1 - a0) * static_cast<float>(k + 1) / static_cast<float>(seg);
		out.push_back(L(cx + std::cos(t0) * rx, cy + std::sin(t0) * ry, cx + std::cos(t1) * rx, cy + std::sin(t1) * ry));
	}
}

/// Zeichen im Rahmen (Mitte cx/cy, halbe Breite/Hoehe des Innenraums)
// (05.12. Nutzer: "Jetzt nur noch die Symbole" - Mayday-Briefing): kleine Piktogramme wie im Mayday-Einsatzbriefing - eigene weiss, Feinde
// rot mit Schein, flaechig mit dunklen Innenlinien, direkt auf dem Gelaende stehend. '#' = Farbe, 'o' = dunkle Linie, '.' = frei.
// (Eigene Nachzeichnungen nach dem Briefing-Bildschirm; die Original-Symbole liefert der Nutzer spaeter nach.)
struct Pix { int w, h; const char *const *rows; };
#define MODCQ_PIX(name, ...) const char *const name##_rows[] = {__VA_ARGS__}; \
	const Pix name = {static_cast<int>(std::char_traits<char>::length(name##_rows[0])), static_cast<int>(sizeof(name##_rows) / sizeof(name##_rows[0])), name##_rows};
MODCQ_PIX(P_SOLDIER,
	"......##........",
	".....####.......",
	".....#oo#.......",
	"......##........",
	"....######......",
	"...########.....",
	"...#o####o######",
	"...#o####o######",
	"...########.....",
	"....###o##......",
	"....##..##......",
	"....##..##......",
	"...###..###.....")
MODCQ_PIX(P_TANK,
	"......######....",
	"#############...",
	"......#######...",
	"..############..",
	".##############.",
	".#o#o#o#o#o#o##.",
	".##############.",
	"..############..")
MODCQ_PIX(P_ARTY,
	"............###.",
	"..........###...",
	"........###.....",
	"......###.......",
	"...######.......",
	"..########......",
	".##########.....",
	".#o#o#o#o##.....",
	"..########......")
MODCQ_PIX(P_AA,
	"...#.....#......",
	"....#.....#.....",
	".....#.....#....",
	"......######....",
	".....#######....",
	"..############..",
	".##############.",
	".#o#o#o#o#o#o##.",
	"..############..")
MODCQ_PIX(P_AIR,
	".......##.......",
	".......##.......",
	"......####......",
	"..############..",
	"################",
	".......##.......",
	".......##.......",
	".....######.....",
	"......####......")
MODCQ_PIX(P_UNKNOWN,
	".....######.....",
	"....##....##....",
	"..........##....",
	".........##.....",
	"........##......",
	".......##.......",
	".......##.......",
	"................",
	".......##.......")
MODCQ_PIX(P_HQ,
	".......#........",
	".......#........",
	".....#####......",
	".....#ooo#......",
	".....#####......",
	".....#ooo#......",
	"....#######.....",
	"....#ooooo#.....",
	"..###########...",
	".#############..",
	".######o######..",
	".######o######..")
MODCQ_PIX(P_FACTORY,
	"......#..#......",
	"......#..#......",
	".....######.....",
	"....########....",
	"...##########...",
	"..############..",
	"..############..",
	".######oo######.",
	".#####oooo#####.",
	".#####oooo#####.")
MODCQ_PIX(P_HANGAR,
	"..........#.#...",
	"..........#.#...",
	"...##########...",
	"..############..",
	".#####oooo#####.",
	".####oooooo####.",
	".###oooooooo###.",
	".###oooooooo###.",
	"####oooooooo####")
MODCQ_PIX(P_SHIP,
	"..........#.....",
	"........####....",
	"....#..######...",
	"...###.######...",
	"################",
	".##############.",
	"..############..",
	"...oooooooooo...",
	"................")
MODCQ_PIX(P_PORT,
	".......##.......",
	"......#..#......",
	".......##.......",
	"....########....",
	".......##.......",
	".#.....##.....#.",
	".##....##....##.",
	"..###..##..###..",
	"....########....")
MODCQ_PIX(P_SENSOR,
	"..##........##..",
	"...##......##...",
	"....########....",
	".....######.....",
	"......####......",
	".......##.......",
	".......##.......",
	"......####......",
	".....######.....",
	"....########....")
MODCQ_PIX(P_FIRE,
	"................",
	"......#######...",
	"#############...",
	"......#######...",
	"...##########...",
	"..############..",
	".######oo######.",
	".#####oooo#####.",
	"################")
MODCQ_PIX(P_TOWN,
	"...##...........",
	"..####....####..",
	".######...#oo#..",
	"########..####..",
	".#o##o#...#oo#..",
	".######.######..",
	".#o##o#.#o##o#..",
	".######.######..")
MODCQ_PIX(P_CITY,
	"......###.......",
	"......#o#.......",
	"..###.###.......",
	"..#o#.#o#.###...",
	"..###.###.#o#...",
	"..#o#.#o#.###...",
	"..###.###.#o#...",
	"..#o#.#o#.###...",
	".##############.",
	".#o##o##o##o##o.")
MODCQ_PIX(P_NUKE,
	".......##.......",
	"......####......",
	"......#oo#......",
	"......####......",
	"......####......",
	"......####......",
	".....######.....",
	"..############..",
	".##oooooooooo##.",
	".##############.")
MODCQ_PIX(P_SAT,
	"#####..##..#####",
	"#o#o#.####.#o#o#",
	"#####o####o#####",
	"#o#o#.####.#o#o#",
	"#####..##..#####",
	".......##.......",
	"......####......")
MODCQ_PIX(P_LAB,
	".......#........",
	"......###.......",
	"....#######.....",
	"...##ooooo##....",
	"..###########...",
	"..#o#o#o#o#o#...",
	".#############..",
	".######o######..",
	".######o######..")
MODCQ_PIX(P_RESCUE,
	".....######.....",
	".....##oo##.....",
	".....##oo##.....",
	"..####oooo####..",
	"..#oooooooooo#..",
	"..#oooooooooo#..",
	"..####oooo####..",
	".....##oo##.....",
	".....##oo##.....",
	".....######.....")
MODCQ_PIX(P_CONVOY,
	"..........####..",
	"#########.#oo##.",
	"#########.#####.",
	"################",
	"################",
	".#o#.....#o#.#o#")
MODCQ_PIX(P_PILOT,
	"...##########...",
	".##############.",
	"#o....o##o....o#",
	".#....#..#....#.",
	"..#...#..#...#..",
	"...#..#..#..#...",
	"....#.#..#.#....",
	"......####......",
	".......##.......",
	"......#..#......")
#undef MODCQ_PIX

const Pix &pixFor(Glyph g)
{
	switch (g)
	{
	case G_INF: return P_SOLDIER;
	case G_ARMOUR: case G_MIXED: return P_TANK;
	case G_ARTY: return P_ARTY;
	case G_AA: return P_AA;
	case G_AIR: return P_AIR;
	case G_HQ: return P_HQ;
	case G_BASE: return P_FACTORY;
	case G_AIRBASE: return P_HANGAR;
	case G_SENSOR: return P_SENSOR;
	case G_FIRE: return P_FIRE;
	case G_TOWN: return P_TOWN;
	case G_CITY: return P_CITY;
	case G_NUKE: return P_NUKE;
	case G_SAT: return P_SAT;
	case G_LAB: return P_LAB;
	case G_SHIP: return P_SHIP;
	case G_PORT: return P_PORT;
	case G_RESCUE: return P_RESCUE;
	case G_CONVOY: return P_CONVOY;
	case G_PILOT: return P_PILOT;
	default: return P_UNKNOWN;
	}
}

/// Piktogramm zeichnen, unten mittig auf (cx, by); px = Bildpunktgroesse. Erst Schein/Schatten, dann Flaeche, dann dunkle Linien
/// (waagerechte Laeufe gleicher Farbe als ein Kasten - wenige Zeichenaufrufe)
void drawPix(const Pix &pc, float cx, float by, float px, PIELIGHT body, PIELIGHT glow, int alpha)
{
	const float x0 = cx - static_cast<float>(pc.w) * px * 0.5f, y0 = by - static_cast<float>(pc.h) * px;
	for (int pass = 0; pass < 3; ++pass)
	{
		for (int r = 0; r < pc.h; ++r)
		{
			const char *row = pc.rows[r];
			int c = 0;
			while (c < pc.w)
			{
				const char ch = row[c];
				int e = c + 1;
				const bool solid = ch == '#' || ch == 'o';
				if (pass < 2)
				{
					if (!solid) { c = e; continue; }
					while (e < pc.w && (row[e] == '#' || row[e] == 'o')) { ++e; }
				}
				else
				{
					if (ch != 'o') { c = e; continue; }
					while (e < pc.w && row[e] == 'o') { ++e; }
				}
				const float ax = x0 + static_cast<float>(c) * px, bx = x0 + static_cast<float>(e) * px;
				const float ay = y0 + static_cast<float>(r) * px, byy = ay + px;
				if (pass == 0)
				{
					const float g = std::max(1.f, px * 0.8f);   // Schein (Feind rot) bzw. dunkler Rand
					pie_UniTransBoxFill(ax - g, ay - g, bx + g, byy + g, withAlpha(glow, glow.byte.a * alpha / 255));
				}
				else if (pass == 1) { pie_UniTransBoxFill(ax, ay, bx, byy, withAlpha(body, alpha)); }
				else { pie_UniTransBoxFill(ax, ay, bx, byy, col(10, 14, 10, alpha)); }
				c = e;
			}
		}
	}
}

// (Wunsch 06.12. "Basisgebaeude als gruenes Gitternetz") Anlagen als Drahtgitter des echten WZ-Bauwerks auf dem Gelaendegitter -
// Kanten aus den Modell-Dreiecken, nur Rand- und Knickkanten (keine Diagonalen/Rundungs-Unterteilung) (sieht aus wie das gruene Gittermodell im WZ-Briefing)
struct Wire
{
	std::vector<Vector3f> pts;
	std::vector<std::pair<uint32_t, uint32_t>> edges;
	float extent = 1.f, minY = 0.f;
};

const char *wireModelFor(Glyph g)
{
	switch (g)
	{
	case G_HQ: return "blhq.pie";
	case G_BASE: return "blfact0.pie";
	case G_LAB: return "blresch0.pie";
	case G_AIRBASE: return "blvfact0.pie";
	case G_SENSOR: return "blguardr.pie";
	case G_FIRE: return "blhowmnt.pie";
	case G_SAT: return "miupbase.pie";
	case G_NUKE: return "blhardpt.pie";
	default: return nullptr;   // Siedlungen, Staedte, Marinebasen: Piktogramm
	}
}

const Wire *wireFor(const char *model)
{
	static std::map<std::string, Wire> cache;
	static unsigned gen = 0;
	if (modelCacheStale(gen)) { cache.clear(); }
	auto it = cache.find(model);
	if (it != cache.end()) { return it->second.edges.empty() ? nullptr : &it->second; }
	Wire &w = cache[model];
	const iIMDBaseShape *base = modelGet(WzString::fromUtf8(model));
	const iIMDShape *shape = base ? base->displayModel() : nullptr;
	if (shape == nullptr) { return nullptr; }
	struct Tri { uint32_t a, b, c; Vector3f n; };
	std::vector<Tri> tris;
	for (const iIMDShape *imd = shape; imd != nullptr; imd = imd->next.get())
	{
		const uint32_t off = static_cast<uint32_t>(w.pts.size());
		w.pts.insert(w.pts.end(), imd->points.begin(), imd->points.end());
		for (const iIMDPoly &pl : imd->polys)
		{
			const uint32_t a = pl.pindex[0] + off, b = pl.pindex[1] + off, c = pl.pindex[2] + off;
			if (a >= w.pts.size() || b >= w.pts.size() || c >= w.pts.size()) { continue; }
			const Vector3f n = glm::cross(w.pts[b] - w.pts[a], w.pts[c] - w.pts[a]);
			const float len = glm::length(n);
			tris.push_back({a, b, c, len > 1e-6f ? n / len : Vector3f(0.f, 1.f, 0.f)});
		}
	}
	if (w.pts.empty() || tris.empty()) { return nullptr; }
	std::map<std::pair<uint32_t, uint32_t>, std::vector<size_t>> edgeTris;
	for (size_t t = 0; t < tris.size(); ++t)
	{
		const uint32_t v[3] = {tris[t].a, tris[t].b, tris[t].c};
		for (int k = 0; k < 3; ++k)
		{
			const uint32_t p0 = v[k], p1 = v[(k + 1) % 3];
			edgeTris[{std::min(p0, p1), std::max(p0, p1)}].push_back(t);
		}
	}
	for (const auto &e : edgeTris)
	{
		const bool flatDiagonal = e.second.size() == 2 && glm::dot(tris[e.second[0]].n, tris[e.second[1]].n) > 0.94f;   // ebene/leicht gewoelbte Flaechen: nur Knickkanten
		if (!flatDiagonal) { w.edges.push_back(e.first); }
	}
	float ext = 1.f, minY = w.pts[0].y;
	for (const Vector3f &q : w.pts) { ext = std::max({ext, std::abs(q.x), std::abs(q.z)}); minY = std::min(minY, q.y); }
	w.extent = ext; w.minY = minY;
	return w.edges.empty() ? nullptr : &w;
}

/// Drahtgitter-Bauwerk auf dem Boden bei (u, v); halbe Breite hw in Gitter-Einheiten
void drawWire(const Proj &p, const Wire &w, float u, float v, float hw, PIELIGHT c)
{
	const float fi = std::clamp(u, 0.f, 1.f) * N, fj = std::clamp(v, 0.f, 1.f) * N;
	const int i0 = std::min(static_cast<int>(fi), N - 1), j0 = std::min(static_cast<int>(fj), N - 1);
	const float ax = fi - static_cast<float>(i0), ay = fj - static_cast<float>(j0);
	auto Y = [](int i, int j) { return s_grid.water[j][i] ? 0.f : s_grid.y[j][i]; };
	const float gy = (Y(i0, j0) * (1 - ax) + Y(i0 + 1, j0) * ax) * (1 - ay) + (Y(i0, j0 + 1) * (1 - ax) + Y(i0 + 1, j0 + 1) * ax) * ay;
	const float k = hw / w.extent, wx = u * 2.f - 1.f, wz = v * 2.f - 1.f;
	std::vector<float> sx(w.pts.size()), sy(w.pts.size());
	for (size_t i = 0; i < w.pts.size(); ++i)
	{
		float d;
		p.at(wx + w.pts[i].x * k, gy + (w.pts[i].y - w.minY) * k, wz - w.pts[i].z * k, sx[i], sy[i], d);
	}
	std::vector<glm::ivec4> lines;
	lines.reserve(w.edges.size());
	for (const auto &e : w.edges) { lines.push_back(L(sx[e.first], sy[e.first], sx[e.second], sy[e.second])); }
	iV_Lines(lines, c);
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
	// Anlagen: Drahtgitter des Bauwerks (eigene gruen, Feinde rot, sonstige in ihrer Farbe), Staerke-Balken darunter
	if (s.installation)
	{
		const char *wm = wireModelFor(s.glyph);
		const Wire *w = wm ? wireFor(wm) : nullptr;
		if (w != nullptr)
		{
			PIELIGHT wc = s.colour;
			if (s.frame == F_FRIEND) { wc = col(120, 255, 140, 255); }
			else if (s.frame == F_HOSTILE) { wc = col(255, 72, 52, 255); }
			int wa = 235;
			if (s.unconfirmed) { wa = 110 + static_cast<int>(60.f * std::sin(static_cast<float>(realTime) / 260.f)); }
			const float hw = 0.22f;
			drawWire(p, *w, pl.u, pl.v, hw, withAlpha(wc, wa));
			if (s.strength < 100)
			{
				const float bw = 9.f * sc, by = gy + 3.f * sc;
				pie_UniTransBoxFill(gx - bw, by, gx + bw, by + 2.f * sc, col(30, 30, 30, 220));
				const float f = std::clamp(static_cast<float>(s.strength) / 100.f, 0.f, 1.f);
				pie_UniTransBoxFill(gx - bw, by, gx - bw + 2.f * bw * f, by + 2.f * sc, f > 0.5f ? col(90, 230, 90, 240) : (f > 0.25f ? col(240, 200, 60, 240) : col(240, 70, 50, 240)));
			}
			return;
		}
	}
	// Mayday-Piktogramm(e) direkt auf dem Boden: eigene weiss, Feinde rot mit rotem Schein, sonstige in ihrer Farbe;
	// Verbandsgroesse = Anzahl der Figuren (Kompanie 1, Regiment 2, Brigade/Division 3), nicht aufgeklaert = blass und flackernd
	const Pix &pc = pixFor(s.glyph);
	const float px = std::max(1.f, 1.5f * sc);
	PIELIGHT body = s.colour, glow = col(0, 0, 0, 150);
	if (s.frame == F_FRIEND) { body = col(238, 242, 236, 255); glow = col(0, 0, 0, 150); }
	else if (s.frame == F_HOSTILE) { body = col(236, 46, 34, 255); glow = col(255, 40, 20, 45); }
	int alpha = 255;
	if (s.unconfirmed) { alpha = 120 + static_cast<int>(60.f * std::sin(static_cast<float>(realTime) / 260.f)); }
	const int figures = s.installation ? 1 : (s.echelon >= 3 ? 3 : std::max(1, s.echelon));
	const float step = static_cast<float>(pc.w) * px * 0.62f;
	for (int k = figures - 1; k >= 0; --k)   // hinten zuerst
	{
		const float off = (static_cast<float>(k) - static_cast<float>(figures - 1) / 2.f);
		const float fx = gx + off * step, fy = gy - (figures > 1 ? (k % 2) * 3.f * sc : 0.f);
		drawPix(pc, fx, fy, px, body, glow, alpha);
	}
	const float cx = gx, hw = std::max(static_cast<float>(pc.w) * px * 0.5f, step * static_cast<float>(figures) * 0.5f);
	// Staerke-Balken
	if (s.strength < 100)
	{
		const float by = gy + 2.f * sc;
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
