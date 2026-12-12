// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Hochorbit (Weltraum-Ebene je Planet, freischwebende Asteroiden-Plattformen) - siehe modspacemap.h
#include "modspacemap.h"
#include "modlayer.h"
#include "modlayermap.h"

#include <algorithm>
#include <cmath>
#include <vector>
#include <unordered_map>

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"
#include "display3d.h"
#include "game_world.h"
#include "lighting.h"
#include "map.h"
#include "multiplay.h"
#include "research.h"
#include "stats.h"
#include "structure.h"
#include "structuredef.h"
#include "template.h"
#include "terrain.h"

#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/glm.hpp>
#include <glm/gtx/transform.hpp>

namespace modspacemap
{
namespace
{
bool s_active = false;
const MAPTILE *s_keyTiles = nullptr;   // fuer welche Karte s_active gilt (Ebenenwechsel tauscht die aktive Karte)
int s_keyW = 0, s_keyH = 0;
bool s_rulesDone = false;
// Asteroiden je Hochorbit-Karte (jeder Planet hat seine eigene; Schluessel = Kachelfeld der Karte)
std::unordered_map<const MAPTILE *, std::vector<modlayermap::IslandModel>> s_rocks;
const std::vector<modlayermap::IslandModel> kNoRocks;

unsigned tileOf(const WorldMapState &m, int x, int y) { return TileNumber_tile(mapTile(m, x, y)->texture); }

/// Asteroiden unter den Plattformen: je zusammenhaengendes Plattform-Gebiet (ohne Stege und Leere) ein MF-Asteroid in passender Form
void buildRocks(std::vector<modlayermap::IslandModel> &out)
{
	out.clear();
	const WorldMapState &m = gameWorld.map;
	const int W = m.width, H = m.height;
	if (W <= 0 || H <= 0 || m.tiles == nullptr) { return; }
	constexpr int S = DIST_TILE / TILE_UNITS;   // Feinraster: Felder je Original-Kachel
	auto plat = [&](int x, int y) { const unsigned t = tileOf(m, x, y); return t != MOD_TILE_SPACEVOID && t != MOD_TILE_SPACEBRIDGE; };
	std::vector<uint8_t> seen(static_cast<size_t>(W) * H, 0);
	std::vector<int> stack, members;
	for (int y = 0; y < H; ++y)
	{
		for (int x = 0; x < W; ++x)
		{
			const size_t i0 = static_cast<size_t>(x) + static_cast<size_t>(y) * W;
			if (seen[i0] || !plat(x, y)) { continue; }
			int x0 = x, y0 = y, x1 = x, y1 = y, n = 0;
			stack.assign(1, static_cast<int>(i0));
			members.clear();
			seen[i0] = 1;
			while (!stack.empty())
			{
				const int i = stack.back(); stack.pop_back();
				members.push_back(i);
				const int cx = i % W, cy = i / W;
				x0 = std::min(x0, cx); y0 = std::min(y0, cy); x1 = std::max(x1, cx); y1 = std::max(y1, cy); ++n;
				const int nb[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
				for (const auto &d : nb)
				{
					const int nx = cx + d[0], ny = cy + d[1];
					if (nx < 0 || ny < 0 || nx >= W || ny >= H) { continue; }
					const size_t j = static_cast<size_t>(nx) + static_cast<size_t>(ny) * W;
					if (!seen[j] && plat(nx, ny)) { seen[j] = 1; stack.push_back(static_cast<int>(j)); }
				}
			}
			if (n < 9 * S * S) { continue; }
			const int bw = x1 - x0 + 1, bh = y1 - y0 + 1;
			std::vector<uint8_t> cells(static_cast<size_t>(bw) * static_cast<size_t>(bh), 0);
			for (const int i : members) { cells[static_cast<size_t>(i % W - x0) + static_cast<size_t>(i / W - y0) * static_cast<size_t>(bw)] = 1; }
			modlayermap::IslandModel rm;
			if (modlayermap::asteroidForCells(x0, y0, bw, bh, cells, rm))
			{
				// (Wunsch 02.12. 03:02) eigene scharfe Asteroiden-Texturen nur im Weltraum: mfasteroidN.pie -> mfspaceasteroidN.pie
				if (rm.model.rfind("mfasteroid", 0) == 0)
				{
					const std::string sp = "mfspace" + rm.model.substr(2);
					if (modelGet(WzString::fromUtf8(sp)) != nullptr) { rm.model = sp; }
				}
				out.push_back(rm);
			}
		}
	}
	debug(LOG_INFO, "MOD Hochorbit: %zu Asteroiden unter den Plattformen", out.size());
}
}

bool allowedInSpace(const DROID_TEMPLATE *t)
{
	if (t == nullptr) { return false; }
	switch (t->droidType)
	{
	case DROID_CYBORG: case DROID_CYBORG_SUPER: case DROID_CYBORG_CONSTRUCT: case DROID_CYBORG_REPAIR: return true;
	default: return t->asParts[COMP_PROPULSION] && t->getPropulsionStats()->spaceDrive;   // Raumschiffe
	}
}

bool structureAllowed(const STRUCTURE_STATS *s)
{
	if (s == nullptr) { return true; }
	if (!active()) { return !s->shipyard; }   // die Raumschiff-Werft steht nur im Weltraum
	if (s->shipyard) { return true; }
	return s->type != REF_FACTORY && s->type != REF_VTOL_FACTORY;
}

void tick()
{
	if (s_rulesDone || !modlayer::kindEnabled(modlayer::HIGHORBIT) || gameTime < 1000) { return; }
	s_rulesDone = true;
	// Raumschiff-Werft und Raumschiff-Antrieb ab Start, sobald es einen Hochorbit gibt (die Raumschiffe selbst baut man in der Hull Forge;
	// die Werft steht nur im Hochorbit - dorthin kommt man mit der Rakete oder dem Transporter)
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (unsigned i = 0; i < numStructureStats; ++i)
		{
			if (asStructureStats[i].shipyard && apStructTypeLists[p] != nullptr) { apStructTypeLists[p][i] = AVAILABLE; }
		}
		if (apCompLists[p][COMP_PROPULSION] == nullptr) { continue; }
		for (size_t i = 0; i < asPropulsionStats.size(); ++i)
		{
			if (asPropulsionStats[i].spaceDrive) { apCompLists[p][COMP_PROPULSION][i] = AVAILABLE; }
		}
	}
	debug(LOG_INFO, "MOD Hochorbit: Raumschiff-Werft und -Antrieb ab Start");
}

bool active()
{
	const WorldMapState &m = gameWorld.map;
	if (m.tiles == nullptr || m.width <= 0 || m.height <= 0) { return false; }
	if (m.tiles.get() != s_keyTiles || m.width != s_keyW || m.height != s_keyH)
	{
		s_keyTiles = m.tiles.get(); s_keyW = m.width; s_keyH = m.height;
		size_t voids = 0;
		const size_t n = static_cast<size_t>(m.width) * static_cast<size_t>(m.height);
		for (size_t i = 0; i < n; ++i) { if (TileNumber_tile(m.tiles[i].texture) == MOD_TILE_SPACEVOID) { ++voids; } }
		s_active = voids * 20 >= n;   // mindestens 5 % Leere = Hochorbit-Karte
	}
	return s_active;
}

void drawGrates(const glm::mat4 &viewMatrix)
{
	if (!active() || selectedPlayer >= MAX_PLAYERS) { return; }
	static const iIMDShape *grate = nullptr, *rail = nullptr;
	static unsigned gen = 0;
	if (modelCacheStale(gen))
	{
		const iIMDBaseShape *g = modelGet("modgrate.pie"), *r = modelGet("modgraterail.pie");
		grate = g != nullptr ? g->displayModel() : nullptr;
		rail = r != nullptr ? r->displayModel() : nullptr;
	}
	if (grate == nullptr) { return; }
	WorldMapState &m = gameWorld.map;
	const int cx = map_coord(playerPos.p.x), cy = map_coord(playerPos.p.z);
	const int rx = visibleTiles.x / 2 + 2, ry = visibleTiles.y / 2 + 2;
	const float sc = static_cast<float>(TILE_UNITS) / 128.f;
	for (int y = std::max(1, cy - ry); y <= std::min(m.height - 2, cy + ry); ++y)
	{
		for (int x = std::max(1, cx - rx); x <= std::min(m.width - 2, cx + rx); ++x)
		{
			MAPTILE *t = mapTile(m, x, y);
			if (TileNumber_tile(t->texture) != MOD_TILE_SPACEBRIDGE) { continue; }
			// unerkundet: dunkel wie der Boden im Nebel des Krieges (der Steg ist trotzdem als Umriss zu sehen)
			const PIELIGHT col = TEST_TILE_VISIBLE_TO_SELECTEDPLAYER(t) ? WZCOL_WHITE : pal_RGBA(34, 34, 40, 255);
			const float h = 0.25f * static_cast<float>(map_TileHeight(m, x, y) + map_TileHeight(m, x + 1, y) + map_TileHeight(m, x, y + 1) + map_TileHeight(m, x + 1, y + 1));
			const glm::mat4 base = glm::translate(glm::vec3(static_cast<float>(world_coord(x) + TILE_UNITS / 2), h, -static_cast<float>(world_coord(y) + TILE_UNITS / 2)));
			pie_Draw3DShape(grate, 0, 0, col, pie_SHADOW, 0, base * glm::scale(glm::vec3(sc)), viewMatrix);
			if (rail == nullptr) { continue; }
			// Gelaender zur Leere hin: +x 0 Grad, -y (Modell +z) -90, -x 180, +y (Modell -z) +90
			const int nb[4][3] = { {1, 0, 0}, {0, 1, 90}, {-1, 0, 180}, {0, -1, -90} };
			for (const auto &d : nb)
			{
				if (TileNumber_tile(mapTile(m, x + d[0], y + d[1])->texture) != MOD_TILE_SPACEVOID) { continue; }
				pie_Draw3DShape(rail, 0, 0, col, pie_SHADOW, 0, base * glm::rotate(glm::radians(static_cast<float>(d[2])), glm::vec3(0.f, 1.f, 0.f)) * glm::scale(glm::vec3(sc)), viewMatrix);
			}
		}
	}
}

// MOD (Nutzer 11.12. 19:02 "Asteroiden und ganze Asteroidenfelder wandern in mittleren Entfernungen herum"): fuenf bis sieben Felder
// rund um die Plattformen (jenseits des Kartenrands, ueber und unter der Plattform-Ebene), je Feld 14-35 Brocken verschiedener Groesse
// (tools/collapse/asteroids_gen.py). Die Felder ziehen langsam um die Kartenmitte, jeder Brocken taumelt um eine eigene Achse. Lage je Karte
// fest (Kartenname), Bewegung nach der Grafikzeit - nur Anzeige, kein Spielzustand.
void drawAsteroidFields(const glm::mat4 &viewMatrix)
{
	if (!active()) { return; }
	static const iIMDShape *ast[4] = { nullptr, nullptr, nullptr, nullptr };
	static unsigned gen = 0;
	if (modelCacheStale(gen))
	{
		for (int k = 0; k < 4; ++k)
		{
			const iIMDBaseShape *b = modelGet(WzString::fromUtf8("modasteroid" + std::to_string(k + 1) + ".pie"));
			ast[k] = b != nullptr ? b->displayModel() : nullptr;
		}
	}
	if (ast[0] == nullptr) { return; }
	const WorldMapState &m = gameWorld.map;
	// Hoehe der Plattformen (Mittel der Nicht-Leere-Felder, einmal je Karte)
	static const MAPTILE *s_hKey = nullptr;
	static float s_platH = 0.f;
	if (s_hKey != m.tiles.get())
	{
		s_hKey = m.tiles.get();
		double sum = 0.0;
		size_t n = 0;
		for (int y = 0; y < m.height; y += 2)
		{
			for (int x = 0; x < m.width; x += 2)
			{
				if (TileNumber_tile(mapTile(m, x, y)->texture) == MOD_TILE_SPACEVOID) { continue; }
				sum += map_TileHeight(m, x, y);
				++n;
			}
		}
		s_platH = n > 0 ? static_cast<float>(sum / static_cast<double>(n)) : 0.f;
	}
	uint32_t seed = 2166136261u;
	for (const char *c = game.map; *c != '\0'; ++c) { seed = (seed ^ static_cast<uint8_t>(*c)) * 16777619u; }
	auto u = [](uint32_t a, uint32_t b) {
		uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u;
		h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
		return static_cast<float>(h & 0xFFFFFFu) / 16777216.f;
	};
	const float cx = static_cast<float>(world_coord(m.width)) * 0.5f, cy = static_cast<float>(world_coord(m.height)) * 0.5f;
	const float halfDiag = std::hypot(cx, cy);
	const float t = static_cast<float>(graphicsTime % 3600000u) / 1000.f;
	const int fields = 5 + static_cast<int>(u(seed, 1) * 3.f);
	for (int f = 0; f < fields; ++f)
	{
		const uint32_t fs = seed + static_cast<uint32_t>(f) * 7919u;
		const float omega = (0.0012f + 0.0026f * u(fs, 2)) * (u(fs, 3) < 0.5f ? -1.f : 1.f);   // rad/s um die Kartenmitte
		const float ang = (static_cast<float>(f) + 0.6f * u(fs, 4)) * 6.2831853f / static_cast<float>(fields) + omega * t;
		const float dist = halfDiag + 1600.f + 6500.f * u(fs, 5);
		const float fy = s_platH - 2600.f + 3400.f * u(fs, 6);
		const float spread = 800.f + 1200.f * u(fs, 7);
		const glm::vec3 c(cx + std::cos(ang) * dist, fy, cy + std::sin(ang) * dist);   // Karten-x, Hoehe, Karten-y
		const int count = 14 + static_cast<int>(u(fs, 8) * 22.f);
		for (int i = 0; i < count; ++i)
		{
			const uint32_t s = fs * 31u + static_cast<uint32_t>(i) * 104729u;
			// eher flache Wolke (breiter als hoch), dichte Mitte
			const glm::vec3 off((u(s, 1) + u(s, 2) - 1.f) * spread * 1.6f, (u(s, 3) + u(s, 4) - 1.f) * spread * 0.6f, (u(s, 5) + u(s, 6) - 1.f) * spread * 1.6f);
			const float size = 0.35f + 4.6f * std::pow(u(s, 7), 3.f) * (i == 0 ? 1.8f : 1.f);   // Halbmesser 35 .. 860
			glm::vec3 axis(u(s, 8) - 0.5f, u(s, 9) - 0.5f, u(s, 10) - 0.5f);
			if (glm::length(axis) < 1e-3f) { axis = glm::vec3(0.f, 1.f, 0.f); }
			axis = glm::normalize(axis);
			const float spin = (0.04f + 0.25f * u(s, 11)) / std::max(0.6f, size) * t + 6.2831853f * u(s, 12);   // grosse drehen langsamer
			const glm::vec3 p = c + off;
			const glm::mat4 M = glm::translate(glm::vec3(p.x, p.y, -p.z)) * glm::rotate(spin, axis) * glm::scale(glm::vec3(size));
			pie_Draw3DShape(ast[static_cast<int>(u(s, 13) * 4.f) & 3], 0, 0, WZCOL_WHITE, 0, 0, M, viewMatrix);
		}
	}
}

// MOD (Nutzer 11.12. 19:02 "In der Ferne im Hochorbit sieht man sich drehende schwebende Raumstationen und satelliten (satelliten sind
// bei nacht auch sichtbar vom Orbit)"): eigene Modelle (tools/collapse/station_gen.py). Im Hochorbit zwei bis drei Stationen weit
// draussen (Ringstation dreht sich um ihre Achse, Dockstation treibt langsam), dazu Satelliten auf naeheren Bahnen um die Kartenmitte; aus
// dem Orbit (Ebene ueber der Oberflaeche) nur die Satelliten hoch ueber der Insel - ihre Fenster und Positionslichter leuchten, daher
// sieht man sie auch nachts. Nur Anzeige (Grafikzeit), kein Spielzustand.
void drawOrbitals(const glm::mat4 &viewMatrix)
{
	const bool space = active();
	if (!space && modlayermap::viewLayer() != modlayer::ORBIT) { return; }
	static const iIMDShape *st1 = nullptr, *st2 = nullptr, *sat = nullptr;
	static unsigned gen = 0;
	if (modelCacheStale(gen))
	{
		auto get = [](const char *n) { const iIMDBaseShape *b = modelGet(n); return b != nullptr ? b->displayModel() : nullptr; };
		st1 = get("modstation1.pie"); st2 = get("modstation2.pie"); sat = get("modsatellite1.pie");
	}
	const WorldMapState &m = gameWorld.map;
	if (m.width <= 0 || m.height <= 0) { return; }
	uint32_t seed = 2166136261u;
	for (const char *c = game.map; *c != '\0'; ++c) { seed = (seed ^ static_cast<uint8_t>(*c)) * 16777619u; }
	auto u = [](uint32_t a, uint32_t b) {
		uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u;
		h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
		return static_cast<float>(h & 0xFFFFFFu) / 16777216.f;
	};
	const float cx = static_cast<float>(world_coord(m.width)) * 0.5f, cy = static_cast<float>(world_coord(m.height)) * 0.5f;
	const float halfDiag = std::hypot(cx, cy);
	const float t = static_cast<float>(graphicsTime % 3600000u) / 1000.f;
	const float baseH = static_cast<float>(map_Height(m, static_cast<int>(cx), static_cast<int>(cy)));
	auto place = [](float x, float h, float y) { return glm::translate(glm::vec3(x, h, -y)); };
	if (space)
	{
		const int n = 2 + static_cast<int>(u(seed, 41) * 2.f);
		for (int i = 0; i < n; ++i)
		{
			const uint32_t s = seed + 977u * static_cast<uint32_t>(i + 1);
			const iIMDShape *sh = (i % 2 == 0) ? st1 : st2;
			if (sh == nullptr) { continue; }
			const float ang = 6.2831853f * (u(s, 1) + static_cast<float>(i) / static_cast<float>(n)) + 0.0004f * t;
			const float dist = halfDiag + 13000.f + 7000.f * u(s, 2);
			const float h = baseH + 1200.f + 3600.f * u(s, 3);
			const float sc = 6.f + 4.f * u(s, 4);
			const glm::vec3 tilt = glm::normalize(glm::vec3(u(s, 5) - 0.5f, 2.f, u(s, 6) - 0.5f));
			glm::mat4 M = place(cx + std::cos(ang) * dist, h, cy + std::sin(ang) * dist)
			              * glm::rotate(0.35f * (u(s, 7) - 0.5f), glm::vec3(1.f, 0.f, 0.f)) * glm::rotate(0.35f * (u(s, 8) - 0.5f), glm::vec3(0.f, 0.f, 1.f));
			if (sh == st1) { M = M * glm::rotate(0.05f * t, tilt) * glm::scale(glm::vec3(sc)); }                 // Wohnring dreht sich
			else { M = M * glm::rotate(6.2831853f * u(s, 9) + 0.01f * t, glm::vec3(0.f, 1.f, 0.f)) * glm::scale(glm::vec3(sc * 0.9f)); }
			pie_Draw3DShape(sh, 0, 0, WZCOL_WHITE, 0, 0, M, viewMatrix);
		}
	}
	if (sat == nullptr) { return; }
	const int ns = space ? 5 : 4;
	for (int i = 0; i < ns; ++i)
	{
		const uint32_t s = seed + 3571u * static_cast<uint32_t>(i + 7);
		const float w = (0.006f + 0.01f * u(s, 1)) * (u(s, 2) < 0.5f ? -1.f : 1.f);   // Bahnen sichtbar schnell
		const float ang = 6.2831853f * u(s, 3) + w * t;
		const float r = space ? halfDiag + 3500.f + 4500.f * u(s, 4) : halfDiag * 0.6f + 2500.f * u(s, 4);
		const float h = baseH + (space ? 600.f + 2500.f * u(s, 5) : 2600.f + 1800.f * u(s, 5));
		// Bahnneigung: die Hoehe schwankt entlang der Bahn
		const float hh = h + std::sin(ang * 1.0f + 6.2831853f * u(s, 6)) * (space ? 900.f : 600.f);
		const float sc = space ? 3.f + 3.f * u(s, 7) : 2.5f + 1.5f * u(s, 7);
		const glm::mat4 M = place(cx + std::cos(ang) * r, hh, cy + std::sin(ang) * r)
		                    * glm::rotate(-ang + 1.5707963f, glm::vec3(0.f, 1.f, 0.f)) * glm::rotate(0.15f * t + u(s, 8) * 6.28f, glm::vec3(0.f, 0.f, 1.f))
		                    * glm::scale(glm::vec3(sc));
		pie_Draw3DShape(sat, 0, 0, WZCOL_WHITE, 0, 0, M, viewMatrix);
	}
}

const std::vector<modlayermap::IslandModel> &rocks()
{
	if (!active()) { return kNoRocks; }
	const auto it = s_rocks.find(gameWorld.map.tiles.get());
	if (it != s_rocks.end()) { return it->second; }
	std::vector<modlayermap::IslandModel> &v = s_rocks[gameWorld.map.tiles.get()];
	buildRocks(v);
	return v;
}

void reset()
{
	s_active = false;
	s_keyTiles = nullptr; s_keyW = s_keyH = 0;
	s_rulesDone = false;
	s_rocks.clear();
}
}
