/*
	This file is part of Warzone 2100.
	Copyright (C) 2026  Warzone 2100 Project

	Warzone 2100 is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 2 of the License, or
	(at your option) any later version.

	Warzone 2100 is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with Warzone 2100; if not, write to the Free Software
	Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA
*/
/** @file modterrainmacro.cpp
 * MOD (07.12., Supreme-Commander-Studie): Makrokarte des Gelaendes (Upper Albedo + Gelaendenormale), siehe modterrainmacro.h.
 */

#include "lib/framework/frame.h"
#include "modterrainmacro.h"

#include "map.h"
#include "modterrain.h"
#include "terrain_surface.h"
#include "modlayermap.h"   // (10.12.) Kristallhoehlen in der Makrokarte
#include "modvoxel.h"   // (11.12.) Einstiegsloecher des Grabepanzers
#include "modgfxquality.h"   // (11.12.) Jahreszeit
#include <cstring>

#include "lib/framework/frame.h"
#include "lib/framework/wzapp.h"
#include "lib/ivis_opengl/gfx_api.h"
#include "lib/ivis_opengl/pietypes.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <vector>

namespace modterrainmacro
{

namespace
{

constexpr int TPT = 4;                   // Texel je Feld
constexpr int RELIEF_RADIUS = 4;         // Felder: Bezugshoehe fuer Senken/Kuppen
constexpr int WATER_DIST_MAX = 8;        // Felder
constexpr uint32_t REGION_INTERVAL_MS = 500;

class MacroImage : public iV_BaseImage
{
public:
	MacroImage(unsigned int w, unsigned int h) : m_w(w), m_h(h), m_data(static_cast<size_t>(w) * h * 4) {}
	unsigned int width() const override { return m_w; }
	unsigned int height() const override { return m_h; }
	gfx_api::pixel_format pixel_format() const override { return gfx_api::pixel_format::FORMAT_RGBA8_UNORM_PACK8; }
	const unsigned char *data() const override { return m_data.data(); }
	size_t data_size() const override { return m_data.size(); }
	unsigned int bufferRowLength() const override { return m_w; }
	unsigned int bufferImageHeight() const override { return m_h; }
	unsigned char *dataWritable() { return m_data.data(); }
private:
	unsigned int m_w, m_h;
	std::vector<unsigned char> m_data;
};

gfx_api::texture *s_tex = nullptr;
int s_w = 0, s_h = 0;                  // Karte in Feldern
bool s_full = true;
bool s_regionDirty = false;
int s_rx0 = 0, s_ry0 = 0, s_rx1 = 0, s_ry1 = 0;
uint32_t s_lastRegion = 0;
std::vector<float> s_corner;           // Eckhoehen
std::vector<float> s_relief;           // geglaettete Eckhoehen
std::vector<float> s_waterDist;        // Entfernung zum Wasser je Ecke (Felder)
std::vector<float> s_waterH;           // (10.12.) Hoehe der naechsten Wasserecke (fuer den Strand: nur knapp ueber dem Wasser)
std::vector<float> s_beachF;           // Ecke an Strasse/Klippe/Eis: kein Sand (1)
std::vector<uint8_t> s_underWater;     // Ecke liegt unter Wasser
float s_beachStyle = 0.f;              // 0 kein Strand, 1 heller Sand, 2 grauer Kies (Gebirge/Winter)
uint32_t s_seed = 0;

inline float corner(int x, int y)
{
	x = std::clamp(x, 0, s_w - 1);
	y = std::clamp(y, 0, s_h - 1);
	return s_corner[static_cast<size_t>(x) + static_cast<size_t>(y) * s_w];
}

inline float bilinear(const std::vector<float> &g, float u, float v)
{
	const float fu = std::clamp(u, 0.f, static_cast<float>(s_w - 1));
	const float fv = std::clamp(v, 0.f, static_cast<float>(s_h - 1));
	const int x0 = std::min(static_cast<int>(fu), s_w - 2 < 0 ? 0 : s_w - 2);
	const int y0 = std::min(static_cast<int>(fv), s_h - 2 < 0 ? 0 : s_h - 2);
	const int x1 = std::min(x0 + 1, s_w - 1), y1 = std::min(y0 + 1, s_h - 1);
	const float tx = fu - x0, ty = fv - y0;
	const auto at = [&](int x, int y) { return g[static_cast<size_t>(x) + static_cast<size_t>(y) * s_w]; };
	return (at(x0, y0) * (1 - tx) + at(x1, y0) * tx) * (1 - ty) + (at(x0, y1) * (1 - tx) + at(x1, y1) * tx) * ty;
}

inline float catmull(float p0, float p1, float p2, float p3, float t)
{
	return p1 + 0.5f * t * (p2 - p0 + t * (2.f * p0 - 5.f * p1 + 4.f * p2 - p3 + t * (3.f * (p1 - p2) + p3 - p0)));
}

/// bikubisch (Catmull-Rom) geglaettete Hoehe an der Feldkoordinate (u, v)
float smoothHeight(float u, float v)
{
	const int x = static_cast<int>(std::floor(u)), y = static_cast<int>(std::floor(v));
	const float tx = u - x, ty = v - y;
	float rows[4];
	for (int j = 0; j < 4; j++)
	{
		rows[j] = catmull(corner(x - 1, y - 1 + j), corner(x, y - 1 + j), corner(x + 1, y - 1 + j), corner(x + 2, y - 1 + j), tx);
	}
	return catmull(rows[0], rows[1], rows[2], rows[3], ty);
}

inline float hash2(int x, int y)
{
	uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + s_seed * 2246822519u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return static_cast<float>((h ^ (h >> 16)) & 0xffff) / 65535.f;
}

float valueNoise(float u, float v)
{
	const int x = static_cast<int>(std::floor(u)), y = static_cast<int>(std::floor(v));
	float tx = u - x, ty = v - y;
	tx = tx * tx * (3.f - 2.f * tx);
	ty = ty * ty * (3.f - 2.f * ty);
	const float a = hash2(x, y), b = hash2(x + 1, y), c = hash2(x, y + 1), d = hash2(x + 1, y + 1);
	return (a * (1 - tx) + b * tx) * (1 - ty) + (c * (1 - tx) + d * tx) * ty;
}

void readCorners(const WorldMapState &mapState)
{
	s_corner.assign(static_cast<size_t>(s_w) * s_h, 0.f);
	s_underWater.assign(static_cast<size_t>(s_w) * s_h, 0);
	for (int y = 0; y < s_h; y++)
	{
		for (int x = 0; x < s_w; x++)
		{
			const size_t i = static_cast<size_t>(x) + static_cast<size_t>(y) * s_w;
			s_corner[i] = static_cast<float>(map_TileHeight(mapState, x, y) - modterrain::sinkAtCorner(mapState, x, y));
			s_underWater[i] = isWaterVertex(mapState, x, y) ? 1 : 0;
		}
	}
	// (10.12.) Strand nur auf Naturboden: an Strassen/Beton, Klippen und Eis bleibt der Boden, wie er ist
	s_beachF.assign(static_cast<size_t>(s_w) * s_h, 0.f);
	for (int y = 0; y < s_h; y++)
	{
		for (int x = 0; x < s_w; x++)
		{
			bool no = false;
			for (int dy = -1; dy <= 0 && !no; dy++)
			{
				for (int dx = -1; dx <= 0 && !no; dx++)
				{
					const int tx = x + dx, ty = y + dy;
					if (tx < 0 || ty < 0 || tx >= s_w || ty >= s_h) { continue; }
					const int t = terrainType(mapTile(mapState, tx, ty));
					no = t == TER_ROAD || t == TER_CLIFFFACE || t == TER_SHEETICE;
				}
			}
			s_beachF[static_cast<size_t>(x) + static_cast<size_t>(y) * s_w] = no ? 1.f : 0.f;
		}
	}
	// Art nach dem Kartensatz (wie Gras und Krater): Wueste/Gruen heller Sand, Gebirge/Winter grauer Kies, Stadt ohne Strand
	const char *suffix = modterrain::craterSetSuffix();
	s_beachStyle = std::strcmp(suffix, "_urban") == 0 ? 0.f : (std::strcmp(suffix, "_rockies") == 0 ? 2.f : 1.f);
}

/// Bezugshoehe: Kastenfilter (zweimal, ergibt ein weiches Dreieck) ueber RELIEF_RADIUS Felder
void computeRelief()
{
	std::vector<float> tmp(s_corner.size());
	s_relief = s_corner;
	for (int pass = 0; pass < 2; pass++)
	{
		for (int y = 0; y < s_h; y++)
		{
			for (int x = 0; x < s_w; x++)
			{
				float sum = 0.f;
				for (int k = -RELIEF_RADIUS; k <= RELIEF_RADIUS; k++)
				{
					sum += s_relief[static_cast<size_t>(std::clamp(x + k, 0, s_w - 1)) + static_cast<size_t>(y) * s_w];
				}
				tmp[static_cast<size_t>(x) + static_cast<size_t>(y) * s_w] = sum / (2 * RELIEF_RADIUS + 1);
			}
		}
		for (int y = 0; y < s_h; y++)
		{
			for (int x = 0; x < s_w; x++)
			{
				float sum = 0.f;
				for (int k = -RELIEF_RADIUS; k <= RELIEF_RADIUS; k++)
				{
					sum += tmp[static_cast<size_t>(x) + static_cast<size_t>(std::clamp(y + k, 0, s_h - 1)) * s_w];
				}
				s_relief[static_cast<size_t>(x) + static_cast<size_t>(y) * s_w] = sum / (2 * RELIEF_RADIUS + 1);
			}
		}
	}
}

/// Entfernung zur naechsten Wasserecke (Felder, 8er-Nachbarschaft), gedeckelt
void computeWaterDistance()
{
	s_waterDist.assign(s_corner.size(), static_cast<float>(WATER_DIST_MAX));
	s_waterH.assign(s_corner.size(), -1e6f);
	std::deque<int> queue;
	for (size_t i = 0; i < s_underWater.size(); i++)
	{
		if (s_underWater[i]) { s_waterDist[i] = 0.f; s_waterH[i] = s_corner[i]; queue.push_back(static_cast<int>(i)); }
	}
	while (!queue.empty())
	{
		const int i = queue.front();
		queue.pop_front();
		const int x = i % s_w, y = i / s_w;
		const float d = s_waterDist[static_cast<size_t>(i)];
		for (int dy = -1; dy <= 1; dy++)
		{
			for (int dx = -1; dx <= 1; dx++)
			{
				const int nx = x + dx, ny = y + dy;
				if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= s_w || ny >= s_h) { continue; }
				const float nd = d + ((dx != 0 && dy != 0) ? 1.4142f : 1.f);
				float &cur = s_waterDist[static_cast<size_t>(nx) + static_cast<size_t>(ny) * s_w];
				if (nd < cur && nd < static_cast<float>(WATER_DIST_MAX))
				{
					cur = nd;
					s_waterH[static_cast<size_t>(nx) + static_cast<size_t>(ny) * s_w] = s_waterH[static_cast<size_t>(i)];
					queue.push_back(nx + ny * s_w);
				}
			}
		}
	}
}

inline unsigned char enc(float v)
{
	return static_cast<unsigned char>(std::clamp(static_cast<int>(v * 255.f + 0.5f), 0, 255));
}

/// Texelbereich [tx0,tx1) x [ty0,ty1) backen. Die geglaettete Hoehe wird einmal je Texelecke berechnet, Normale und
/// Mittelwert je Texel aus den vier Ecken (ein Fuenftel der Arbeit gegenueber fuenf Abtastungen je Texel).
void bakeRegion(MacroImage &img, MacroImage &extra, int imgX0, int imgY0, int tx0, int ty0, int tx1, int ty1)
{
	const int iw = static_cast<int>(img.width());
	unsigned char *out = img.dataWritable();
	unsigned char *outE = extra.dataWritable();
	const int gw = tx1 - tx0 + 1, gh = ty1 - ty0 + 1;
	std::vector<float> g(static_cast<size_t>(gw) * gh);
	for (int j = 0; j < gh; j++)
	{
		for (int i = 0; i < gw; i++)
		{
			g[static_cast<size_t>(i) + static_cast<size_t>(j) * gw] = smoothHeight(static_cast<float>(tx0 + i) / TPT, static_cast<float>(ty0 + j) / TPT);
		}
	}
	const float texelWorld = 128.f / TPT;
	const bool undergroundNow = terrainSurface::undergroundWalls();
	const int planet = undergroundNow ? modlayermap::resident().planet() : 0;
	// (Nutzer 11.12. 23:12 "Lochrand oben ... bitte unbedingt schoen machen"): Einstiegsloecher - offen/zu je Texel (mit Rand), daraus ein
	// Abstandsfeld zur Lochkante im Alpha der rechten Haelfte (0,5 = Kante, 0 = 96 Einheiten innen, 1 = 96 Einheiten aussen und weiter)
	constexpr int HM = 4;   // Rand in Texeln (128 Einheiten)
	const modlayer::Layer holeLayer = modlayermap::viewLayer();
	const bool holes = !undergroundNow && modvoxel::anySurfaceHoles(holeLayer);
	const int hw = tx1 - tx0 + 2 * HM, hh = ty1 - ty0 + 2 * HM;
	std::vector<uint8_t> openT;
	if (holes)
	{
		openT.assign(static_cast<size_t>(hw) * hh, 0);
		for (int j = 0; j < hh; ++j)
		{
			for (int i = 0; i < hw; ++i)
			{
				const float wx = (static_cast<float>(tx0 - HM + i) + 0.5f) * texelWorld, wy = (static_cast<float>(ty0 - HM + j) + 0.5f) * texelWorld;
				openT[static_cast<size_t>(i) + static_cast<size_t>(j) * hw] = modvoxel::surfaceOpen(holeLayer, wx, wy) >= 0.5f ? 1 : 0;
			}
		}
	}
	auto holeField = [&](int tx, int ty) -> float {
		const int ci = tx - tx0 + HM, cj = ty - ty0 + HM;
		const uint8_t me = openT[static_cast<size_t>(ci) + static_cast<size_t>(cj) * hw];
		float best = 1e9f;
		for (int dj = -HM; dj <= HM; ++dj)
		{
			for (int di = -HM; di <= HM; ++di)
			{
				const int i = ci + di, j = cj + dj;
				if (i < 0 || j < 0 || i >= hw || j >= hh) { continue; }
				if (openT[static_cast<size_t>(i) + static_cast<size_t>(j) * hw] == me) { continue; }
				best = std::min(best, std::sqrt(static_cast<float>(di * di + dj * dj)));
			}
		}
		const float d = best > 1e8f ? 99.f : (best - 0.5f) * texelWorld;   // Weg bis zur Kante (zwischen den Texelmitten)
		const float sd = me ? -d : d;
		return std::clamp(0.5f + sd / 192.f, 0.f, 1.f);
	};
	for (int ty = ty0; ty < ty1; ty++)
	{
		for (int tx = tx0; tx < tx1; tx++)
		{
			const size_t gi = static_cast<size_t>(tx - tx0) + static_cast<size_t>(ty - ty0) * gw;
			const float h00 = g[gi], h10 = g[gi + 1], h01 = g[gi + gw], h11 = g[gi + gw + 1];
			const float u = (tx + 0.5f) / TPT, v = (ty + 0.5f) / TPT;
			const float h = 0.25f * (h00 + h10 + h01 + h11);
			// Gelaendenormale aus der geglaetteten Hoehe (Weltraum: x = Feld-x * 128, z = -Feld-y * 128)
			const float dhdx = 0.5f * ((h10 + h11) - (h00 + h01)) / texelWorld;
			const float dhdy = 0.5f * ((h01 + h11) - (h00 + h10)) / texelWorld;
			const glm::vec3 n = glm::normalize(glm::vec3(-dhdx, 1.f, dhdy));

			const float relief = h - bilinear(s_relief, u, v);
			const float water = bilinear(s_waterDist, u, v);
			const bool under = water < 0.35f;
			const float wet = under ? 0.f : 1.f - std::clamp((water - 0.6f) / 3.0f, 0.f, 1.f);
			const float n1 = valueNoise(u / 11.f, v / 11.f) * 0.65f + valueNoise(u / 4.3f + 7.1f, v / 4.3f + 3.3f) * 0.35f;
			const float n2 = valueNoise(u / 23.f + 19.7f, v / 23.f + 5.9f);

			float bright = 1.f;
			bright *= 1.f + std::clamp(relief / 170.f, -0.15f, 0.09f);    // Senken dunkler, Kuppen heller
			bright *= 1.f - 0.17f * wet;                                   // nasser Boden am Ufer
			bright *= 0.93f + 0.14f * n1;                                  // grossflaechige Flecken
			const float tint = 0.5f + 0.16f * (n2 - 0.5f) - 0.14f * wet + std::clamp(relief / 900.f, -0.05f, 0.05f);

			unsigned char *p = out + (static_cast<size_t>(tx - imgX0) + static_cast<size_t>(ty - imgY0) * iw) * 4;
			p[0] = enc(bright * 0.5f);
			p[1] = enc(tint);
			p[2] = enc(n.x * 0.5f + 0.5f);
			p[3] = enc(n.z * 0.5f + 0.5f);

			// (Wunsch 07.12. 17:47 "den strandbereich so nah wie moeglich an den screenshot heranzubekommen" - Supreme Commander):
			// zweite Haelfte der Karte: R = Sand (breiter heller Strand am Wasser, unter Wasser weiter Sand), G = nass (dunkler Saum an der
			// Wasserlinie), B = Entfernung zum Wasser. Der Shader zieht die Kante mit Rauschen wild hin und her (klar, nicht verschwommen).
			const float above = h - bilinear(s_waterH, u, v);
			const float noB = bilinear(s_beachF, u, v);
			float beach = under ? 1.f : (1.f - std::clamp((water - 0.95f) / 1.0f, 0.f, 1.f)) * (1.f - std::clamp((above - 120.f) / 110.f, 0.f, 1.f));
			beach *= 1.f - noB;
			const float wetB = under ? 1.f : 1.f - std::clamp((water - 0.15f) / 0.75f, 0.f, 1.f);
			unsigned char *e = outE + (static_cast<size_t>(tx - imgX0) + static_cast<size_t>(ty - imgY0) * iw) * 4;
			e[0] = enc(beach);
			e[1] = enc(wetB);
			e[2] = enc(water / static_cast<float>(WATER_DIST_MAX));
			// (10.12.) im Untergrund: A = Kristallhoehle (0 aussen .. 1 tief innen) - der Gelaende-Shader laesst dort oefter die alte graue
			// Bodenkachel stehen (Nutzer 22:26 "den Grauen eher in den Kristallhoehlen verwenden (aber nur selten!)")
			if (undergroundNow)
			{
				const float zone = modlayermap::crystalZone(planet, static_cast<int>(u), static_cast<int>(v));
				e[3] = enc(std::clamp((zone - modlayermap::CRYSTAL_POCKET + 0.03f) / 0.09f, 0.f, 1.f));
				// (11.12.) R = Lava-Anteil (je Feldecke weich; der Gelaende-Shader zeichnet dort fliessende, gluehende Lava)
				const float lu = u - 0.5f, lv = v - 0.5f;
				const int lx = static_cast<int>(std::floor(lu)), ly = static_cast<int>(std::floor(lv));
				const float fx = lu - static_cast<float>(lx), fy = lv - static_cast<float>(ly);
				auto lv01 = [](int x, int y) { return modlayermap::isLavaTile(x, y) ? 1.f : 0.f; };
				const float lava = (lv01(lx, ly) * (1.f - fx) + lv01(lx + 1, ly) * fx) * (1.f - fy) + (lv01(lx, ly + 1) * (1.f - fx) + lv01(lx + 1, ly + 1) * fx) * fy;
				e[0] = enc(lava);
			}
			else
			{
				e[3] = holes ? enc(holeField(tx, ty)) : 255;
			}
		}
	}
}

} // namespace

void reset()
{
	delete s_tex;
	s_tex = nullptr;
	s_w = s_h = 0;
	s_full = true;
	s_regionDirty = false;
}

void markDirty(int x0, int y0, int x1, int y1)
{
	if (s_regionDirty)
	{
		s_rx0 = std::min(s_rx0, x0); s_ry0 = std::min(s_ry0, y0);
		s_rx1 = std::max(s_rx1, x1); s_ry1 = std::max(s_ry1, y1);
	}
	else
	{
		s_rx0 = x0; s_ry0 = y0; s_rx1 = x1; s_ry1 = y1;
		s_regionDirty = true;
	}
}

void update(const WorldMapState &mapState)
{
	if (mapState.width <= 1 || mapState.height <= 1)
	{
		return;
	}
	if (s_w != mapState.width || s_h != mapState.height || s_tex == nullptr)
	{
		s_full = true;
	}
	if (s_full)
	{
		const uint32_t t0 = wzGetTicks();
		s_full = false;
		s_regionDirty = false;
		s_w = mapState.width;
		s_h = mapState.height;
		s_seed = static_cast<uint32_t>(s_w * 73856093) ^ static_cast<uint32_t>(s_h * 19349663);
		readCorners(mapState);
		computeRelief();
		computeWaterDistance();
		MacroImage img(static_cast<unsigned int>(s_w * TPT), static_cast<unsigned int>(s_h * TPT));
		MacroImage extra(static_cast<unsigned int>(s_w * TPT), static_cast<unsigned int>(s_h * TPT));
		bakeRegion(img, extra, 0, 0, 0, 0, s_w * TPT, s_h * TPT);
		delete s_tex;
		// (10.12.) doppelt breit: links die Makrokarte, rechts die Stranddaten (eine Bindung, der Shader liest beide Haelften)
		s_tex = gfx_api::context::get().create_texture(1, 2 * s_w * TPT, s_h * TPT, gfx_api::pixel_format::FORMAT_RGBA8_UNORM_PACK8, "mem::modTerrainMacro");
		if (s_tex)
		{
			s_tex->upload_sub(0, 0, 0, img);
			s_tex->upload_sub(0, static_cast<size_t>(s_w * TPT), 0, extra);
		}
		debug(LOG_INFO, "Gelaende-Makrokarte %d x %d in %u ms", s_w * TPT, s_h * TPT, wzGetTicks() - t0);
		return;
	}
	if (s_regionDirty && s_tex && wzGetTicks() - s_lastRegion >= REGION_INTERVAL_MS)
	{
		s_regionDirty = false;
		s_lastRegion = wzGetTicks();
		readCorners(mapState);
		computeRelief();
		// Bereich plus Rand (Glaettung, Bezugshoehe), in Texeln
		const int m = RELIEF_RADIUS * 2 + 2;
		const int x0 = std::max(0, s_rx0 - m) * TPT, y0 = std::max(0, s_ry0 - m) * TPT;
		const int x1 = std::min(s_w, s_rx1 + m + 1) * TPT, y1 = std::min(s_h, s_ry1 + m + 1) * TPT;
		if (x1 <= x0 || y1 <= y0)
		{
			return;
		}
		MacroImage img(static_cast<unsigned int>(x1 - x0), static_cast<unsigned int>(y1 - y0));
		MacroImage extra(static_cast<unsigned int>(x1 - x0), static_cast<unsigned int>(y1 - y0));
		computeWaterDistance();
		bakeRegion(img, extra, x0, y0, x0, y0, x1, y1);
		s_tex->upload_sub(0, static_cast<size_t>(x0), static_cast<size_t>(y0), img);
		s_tex->upload_sub(0, static_cast<size_t>(s_w * TPT + x0), static_cast<size_t>(y0), extra);
	}
}

gfx_api::texture *texture()
{
	return s_tex;
}

glm::vec4 params()
{
	// w: Strandstil (1 Sand, 2 Fels-Kies) - im Untergrund -1 (die Gelaende-Shader blenden dort die Felswand nach oben ins Schwarze)
	// (11.12.) .w = Strandsorte + 10 x Jahreszeit (modgfxquality::season); Untergrund -1
	const float w = terrainSurface::undergroundWalls() ? -1.f : (s_tex ? s_beachStyle : 0.f) + 10.f * static_cast<float>(modgfxquality::season());
	return glm::vec4(s_w > 0 ? 1.f / static_cast<float>(s_w) : 0.f, s_h > 0 ? 1.f / static_cast<float>(s_h) : 0.f, s_tex ? 1.f : 0.f, w);
}

} // namespace modterrainmacro
