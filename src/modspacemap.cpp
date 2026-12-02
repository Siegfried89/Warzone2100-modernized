// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Weltraumkarten (eigene Spielwelt, freischwebende Asteroiden-Plattformen) - siehe modspacemap.h
#include "modspacemap.h"

#include <algorithm>
#include <cmath>
#include <vector>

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
bool s_rocksBuilt = false;
bool s_rulesDone = false;
std::vector<modlayermap::IslandModel> s_rocks;

unsigned tileOf(const WorldMapState &m, int x, int y) { return TileNumber_tile(mapTile(m, x, y)->texture); }

/// Asteroiden unter den Plattformen: je zusammenhaengendes Plattform-Gebiet (ohne Stege und Leere) ein MF-Asteroid in passender Form
void buildRocks()
{
	s_rocks.clear();
	s_rocksBuilt = true;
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
				s_rocks.push_back(rm);
			}
		}
	}
	debug(LOG_INFO, "MOD Weltraum: %zu Asteroiden unter den Plattformen", s_rocks.size());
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
	if (s_rulesDone || !active()) { return; }
	s_rulesDone = true;
	// Forschung "Cyborgfabrik" (Bauwerk + Cyborg-Koerper/-Beine) und MG-Cyborg fuer alle: im Weltraum gibt es keine andere Fabrik -
	// so hat man dort ab Start, was man auf Planeten mit Fabrik und MG-Fahrzeug hat
	for (const char *name : {"R-Struc-Factory-Cyborg", "R-Cyborg-Wpn-MG"})
	{
		RESEARCH *r = getResearch(name);
		if (r == nullptr || r->index >= asResearch.size()) { continue; }
		for (unsigned p = 0; p < MAX_PLAYERS; ++p)
		{
			if (!IsResearchCompleted(&asPlayerResList[p][r->index])) { researchResult(r->index, static_cast<UBYTE>(p), false, nullptr, false); }
		}
	}
	// Raumschiff-Werft und Raumschiff-Antrieb ab Start (die Raumschiffe selbst baut man in der Hull Forge)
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
	debug(LOG_INFO, "MOD Weltraum: Cyborgfabrik, MG-Cyborg, Raumschiff-Werft und -Antrieb ab Start");
}

bool isSpaceLevel(const std::string &levelName)
{
	return levelName.rfind("Sk-Weltraum-", 0) == 0;
}

bool active()
{
	const WorldMapState &m = gameWorld.map;
	if (!bMultiPlayer || m.tiles == nullptr || m.width <= 0 || m.height <= 0) { return false; }
	if (m.tiles.get() != s_keyTiles || m.width != s_keyW || m.height != s_keyH)
	{
		s_keyTiles = m.tiles.get(); s_keyW = m.width; s_keyH = m.height;
		size_t voids = 0;
		const size_t n = static_cast<size_t>(m.width) * static_cast<size_t>(m.height);
		for (size_t i = 0; i < n; ++i) { if (TileNumber_tile(m.tiles[i].texture) == MOD_TILE_SPACEVOID) { ++voids; } }
		const bool was = s_active;
		s_active = voids * 20 >= n;   // mindestens 5 % Leere
		s_rocksBuilt = false;
		if (s_active && !was)
		{
			debug(LOG_INFO, "MOD Weltraum: Weltraumkarte erkannt (%zu von %zu Feldern Leere)", voids, n);
			setDefaultFogColour();   // dunkler Weltraum-Dunst (falls die Ansicht vor dem Laden der Karte eingerichtet wurde)
		}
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
			pie_Draw3DShape(grate, 0, 0, col, 0, 0, base * glm::scale(glm::vec3(sc)), viewMatrix);
			if (rail == nullptr) { continue; }
			// Gelaender zur Leere hin: +x 0 Grad, -y (Modell +z) -90, -x 180, +y (Modell -z) +90
			const int nb[4][3] = { {1, 0, 0}, {0, 1, 90}, {-1, 0, 180}, {0, -1, -90} };
			for (const auto &d : nb)
			{
				if (TileNumber_tile(mapTile(m, x + d[0], y + d[1])->texture) != MOD_TILE_SPACEVOID) { continue; }
				pie_Draw3DShape(rail, 0, 0, col, 0, 0, base * glm::rotate(glm::radians(static_cast<float>(d[2])), glm::vec3(0.f, 1.f, 0.f)) * glm::scale(glm::vec3(sc)), viewMatrix);
			}
		}
	}
}

const std::vector<modlayermap::IslandModel> &rocks()
{
	if (active() && !s_rocksBuilt) { buildRocks(); }
	return s_rocks;
}

void reset()
{
	s_active = false;
	s_keyTiles = nullptr; s_keyW = s_keyH = 0;
	s_rocksBuilt = false;
	s_rulesDone = false;
	s_rocks.clear();
}
}
