// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (10.12.): Felsdecke im Untergrund - siehe modceiling.h
#include "modceiling.h"
#include "modvoxel.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"

#include "display3d.h"
#include "game_world.h"
#include "map.h"
#include "modlayer.h"
#include "modlayermap.h"

#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/gtx/transform.hpp>

namespace modceiling
{
namespace
{
constexpr int ROCK_HEIGHT = 64;           // Felsfelder liegen bei 300, Boden bei 8 (modlayermap)
constexpr float BASE = 262.f;             // "nicht zu hoch": gut zwei Felder ueber dem Boden, unter den Felskuppen (300)
constexpr int CHUNK = 16;                 // Felder je Abschnitt (eigenes Modell)
constexpr float CAM_CLEAR = 34.f;         // so viel Abstand haelt die Kamera zur Decke

float hashf(int x, int y, int k)
{
	uint32_t h = static_cast<uint32_t>(x) * 73856093u ^ static_cast<uint32_t>(y) * 19349663u ^ static_cast<uint32_t>(k) * 83492791u;
	h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
	return static_cast<float>(h & 0xffffu) / 65535.f;
}

float vnoise(float u, float v, int k)
{
	const int x = static_cast<int>(std::floor(u)), y = static_cast<int>(std::floor(v));
	float tx = u - static_cast<float>(x), ty = v - static_cast<float>(y);
	tx = tx * tx * (3.f - 2.f * tx);
	ty = ty * ty * (3.f - 2.f * ty);
	return (hashf(x, y, k) * (1.f - tx) + hashf(x + 1, y, k) * tx) * (1.f - ty) + (hashf(x, y + 1, k) * (1.f - tx) + hashf(x + 1, y + 1, k) * tx) * ty;
}

struct Chunk
{
	uint32_t sum = 0;
	bool built = false;
	bool empty = true;
	const iIMDBaseShape *shape = nullptr;
};
std::vector<Chunk> s_chunks;
int s_cw = 0, s_ch = 0;
const MAPTILE *s_key = nullptr;
unsigned s_gen = 0;

bool open(const WorldMapState &m, int x, int y)
{
	// (11.12.) durchbrochene Deckenfelder (Grabepanzer von oben, modvoxel) bleiben offen
	return x >= 0 && y >= 0 && x < m.width && y < m.height && mapTile(m, x, y)->height <= ROCK_HEIGHT && !modvoxel::ceilingHole(x, y);
}

/// Pruefsumme eines Abschnitts (offen/Fels je Feld; aendert sich beim Bohren)
uint32_t chunkSum(const WorldMapState &m, int cx, int cy)
{
	uint32_t h = 2166136261u;
	for (int y = cy * CHUNK; y < std::min(m.height, (cy + 1) * CHUNK); ++y)
	{
		for (int x = cx * CHUNK; x < std::min(m.width, (cx + 1) * CHUNK); ++x) { h = (h ^ (open(m, x, y) ? 1u : 0u)) * 16777619u; }
	}
	return h;
}

/// Abschnitt als PIE-Modell: je offenes Feld ein Viereck nach unten (Ecken gemeinsam berechnet -> lueckenlos), raue Felsflaeche
std::string buildChunk(const WorldMapState &m, int cx, int cy, bool &empty)
{
	std::vector<glm::vec3> pts;
	std::vector<glm::vec3> nrm;
	struct Tri { int a, b, c; float ua, va, ub, vb, uc, vc; };
	std::vector<Tri> tris;
	auto corner = [&](int x, int y) {
		const float wx = static_cast<float>(world_coord(x)), wy = static_cast<float>(world_coord(y));
		return glm::vec3(wx, heightAt(wx, wy), -wy);
	};
	auto normalAt = [&](int x, int y) {
		const float wx = static_cast<float>(world_coord(x)), wy = static_cast<float>(world_coord(y));
		const float e = 24.f;
		const float hx = heightAt(wx + e, wy) - heightAt(wx - e, wy);
		const float hy = heightAt(wx, wy + e) - heightAt(wx, wy - e);
		// Deckenflaeche zeigt nach unten: Normale -y, vom Gefaelle geneigt
		return glm::normalize(glm::vec3(hx / (2.f * e), -1.f, -hy / (2.f * e)));
	};
	for (int y = cy * CHUNK; y < std::min(m.height, (cy + 1) * CHUNK); ++y)
	{
		for (int x = cx * CHUNK; x < std::min(m.width, (cx + 1) * CHUNK); ++x)
		{
			if (!open(m, x, y)) { continue; }
			const int base = static_cast<int>(pts.size());
			const int cs[4][2] = { {x, y}, {x, y + 1}, {x + 1, y + 1}, {x + 1, y} };
			for (const auto &c : cs) { pts.push_back(corner(c[0], c[1])); nrm.push_back(normalAt(c[0], c[1])); }
			// Felsstruktur je Feld anders gedreht/versetzt (die Textur wiederholt sich nicht sichtbar)
			const float o = hashf(x, y, 3) * 0.5f;
			const float u0 = o, u1 = o + 0.5f, v0 = hashf(x, y, 5) * 0.5f, v1 = v0 + 0.5f;
			// Vorderseite nach unten: cross(b-a, c-a) zeigt nach -y (WZ-Umlaufsinn: aussen gegen den Uhrzeigersinn)
			tris.push_back(Tri{base, base + 1, base + 2, u0, v0, u0, v1, u1, v1});
			tris.push_back(Tri{base, base + 2, base + 3, u0, v0, u1, v1, u1, v0});
		}
	}
	empty = tris.empty();
	if (empty) { return std::string(); }
	std::string s = "PIE 3\nTYPE 200\nTEXTURE 0 page-2973-modboulder.png 0 0\nSPECULARMAP 0 page-2973-modboulder_spec.png\nLEVELS 1\nLEVEL 1\n";
	char buf[160];
	snprintf(buf, sizeof(buf), "POINTS %zu\n", pts.size()); s += buf;
	for (const glm::vec3 &p : pts) { snprintf(buf, sizeof(buf), "\t%.1f %.1f %.1f\n", p.x, p.y, p.z); s += buf; }
	snprintf(buf, sizeof(buf), "NORMALS %zu\n", tris.size()); s += buf;
	for (const Tri &t : tris)
	{
		const glm::vec3 &a = nrm[static_cast<size_t>(t.a)], &b = nrm[static_cast<size_t>(t.b)], &c = nrm[static_cast<size_t>(t.c)];
		snprintf(buf, sizeof(buf), "\t%.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f\n", a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z); s += buf;
	}
	snprintf(buf, sizeof(buf), "POLYGONS %zu\n", tris.size()); s += buf;
	for (const Tri &t : tris)
	{
		snprintf(buf, sizeof(buf), "\t200 3 %d %d %d %.4f %.4f %.4f %.4f %.4f %.4f\n", t.a, t.b, t.c, t.ua, t.va, t.ub, t.vb, t.uc, t.vc); s += buf;
	}
	return s;
}

bool underground()
{
	return modlayermap::worldsExist() && modlayer::current() == modlayer::UNDERGROUND && gameWorld.map.tiles != nullptr;
}
}

bool active()
{
	return underground();
}

float heightAt(float worldX, float worldY)
{
	const float u = worldX / 128.f, v = worldY / 128.f;
	// grosse Wellen + kantige Felsbuckel; in der Mitte breiter Hoehlen etwas hoeher (wirkt gewachsen statt flach)
	const float big = vnoise(u / 5.f, v / 5.f, 11);
	const float mid = vnoise(u / 1.6f, v / 1.6f, 12);
	const float fine = vnoise(u * 1.3f, v * 1.3f, 13);
	return BASE + (big - 0.5f) * 46.f + (mid - 0.5f) * 26.f + (fine - 0.5f) * 10.f;
}

float maxCameraHeight(float pitchDownDeg, float targetGround)
{
	if (!underground()) { return -1.f; }
	// steile Draufsicht (gewohnte Strategie-Ansicht): keine Grenze - die Decke ist dann von oben unsichtbar. Je flacher die Kamera, desto
	// tiefer muss sie: ab ~28 Grad bleibt sie unter der Decke (weicher Uebergang, kein Springen)
	const float t = std::clamp((38.f - pitchDownDeg) / 10.f, 0.f, 1.f);
	if (t <= 0.f) { return -1.f; }
	const float s = t * t * (3.f - 2.f * t);
	const float under = std::max(40.f, BASE - 23.f - CAM_CLEAR - targetGround);   // tiefste Deckenstelle minus Abstand
	return under + (4000.f - under) * (1.f - s);
}

void draw(const glm::mat4 &viewMatrix)
{
	if (!underground()) { return; }
	const glm::vec3 eye(glm::inverse(viewMatrix)[3]);
	// Kamera ueber der Decke: nichts zeichnen (die Decke zeigt nach unten - von oben waere sie ohnehin unsichtbar, sie soll aber auch
	// keine Tiefe schreiben)
	if (eye.y > heightAt(eye.x, -eye.z) - 4.f) { return; }
	const WorldMapState &m = gameWorld.map;
	const int cw = (m.width + CHUNK - 1) / CHUNK, ch = (m.height + CHUNK - 1) / CHUNK;
	if (s_key != m.tiles.get() || cw != s_cw || ch != s_ch)
	{
		s_chunks.assign(static_cast<size_t>(cw * ch), Chunk());
		s_cw = cw; s_ch = ch; s_key = m.tiles.get();
		++s_gen;
	}
	// Abschnitte im Umkreis der Kamera (bei flachem Blick reicht die Sicht ohnehin nicht weit: Felswaende)
	const int ex = static_cast<int>(eye.x) / (CHUNK * TILE_UNITS), ey = static_cast<int>(-eye.z) / (CHUNK * TILE_UNITS);
	int rebuilt = 0;
	pie_SetModelFx(WZCOL_WHITE, 0, 255, 3);   // Hoehlen-Material: fast kein Grundlicht, nur die Lichter darunter (modcamo.glsl)
	for (int cy = std::max(0, ey - 2); cy <= std::min(ch - 1, ey + 2); ++cy)
	{
		for (int cx = std::max(0, ex - 2); cx <= std::min(cw - 1, ex + 2); ++cx)
		{
			Chunk &c = s_chunks[static_cast<size_t>(cx + cy * cw)];
			const uint32_t sum = chunkSum(m, cx, cy);
			if ((!c.built || c.sum != sum) && rebuilt < 2)   // je Bild hoechstens zwei neu (Bohren)
			{
				++rebuilt;
				c.built = true;
				c.sum = sum;
				bool empty = true;
				const std::string pie = buildChunk(m, cx, cy, empty);
				c.empty = empty;
				c.shape = empty ? nullptr : modelRegisterFromText(WzString::fromUtf8("modceiling_" + std::to_string(cx) + "_" + std::to_string(cy) + ".pie"), pie);
			}
			if (c.empty || c.shape == nullptr || c.shape->displayModel() == nullptr) { continue; }
			pie_Draw3DShape(c.shape->displayModel(), 0, 0, WZCOL_WHITE, 0, 0, glm::mat4(1.f), viewMatrix);
		}
	}
	pie_ClearModelFx();
}

void reset()
{
	s_chunks.clear();
	s_cw = s_ch = 0;
	s_key = nullptr;
}
}
