// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 01.12. 23:46): Weltraum-Gefecht auf freischwebenden Asteroiden-Plattformen - siehe modspacemap.h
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
#include "feature.h"
#include "featuredef.h"
#include "game_world.h"
#include "map.h"
#include "modbiome.h"
#include "objmem.h"
#include "structure.h"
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
bool s_converted = false;
bool s_rocksBuilt = false;
std::vector<modlayermap::IslandModel> s_rocks;

constexpr int S = DIST_TILE / TILE_UNITS;      // Feinraster: Felder je Original-Kachel
constexpr int BASE_R = 10 * S;                  // Plattform um eine Startbasis (Radius)
constexpr int OIL_R = 3 * S;                    // Plattform um ein Oelfeld
constexpr int BRIDGE_HALF = 1 * S + S / 2;      // Steg: halbe Breite (3 Original-Felder)
constexpr int EDGE = 3;                         // Kartenrand bleibt leer

bool isVoid(const WorldMapState &m, int x, int y)
{
	return TileNumber_tile(mapTile(m, x, y)->texture) == MOD_TILE_SPACEVOID;
}

/// Asteroiden unter den Plattformen aus den Kacheln bestimmen (zusammenhaengende Plattform-Gebiete; Stege bekommen keinen Asteroiden)
void buildRocks()
{
	s_rocks.clear();
	s_rocksBuilt = true;
	const WorldMapState &m = gameWorld.map;
	const int W = m.width, H = m.height;
	if (W <= 0 || H <= 0) { return; }
	// Stege ausblenden: nur Felder mit vielen Plattform-Nachbarn zaehlen (Kern der Plattform)
	std::vector<uint8_t> core(static_cast<size_t>(W) * H, 0);
	const int R = BRIDGE_HALF + 1;
	for (int y = R; y < H - R; ++y)
	{
		for (int x = R; x < W - R; ++x)
		{
			bool all = true;
			for (int dy = -R; dy <= R && all; dy += R) { for (int dx = -R; dx <= R && all; dx += R) { all = !isVoid(m, x + dx, y + dy); } }
			core[static_cast<size_t>(x) + static_cast<size_t>(y) * W] = all ? 1 : 0;
		}
	}
	std::vector<int> stack;
	std::vector<uint8_t> seen(core.size(), 0);
	for (int y = 0; y < H; ++y)
	{
		for (int x = 0; x < W; ++x)
		{
			const size_t i0 = static_cast<size_t>(x) + static_cast<size_t>(y) * W;
			if (!core[i0] || seen[i0]) { continue; }
			int x0 = x, y0 = y, x1 = x, y1 = y, n = 0;
			stack.assign(1, static_cast<int>(i0));
			seen[i0] = 1;
			while (!stack.empty())
			{
				const int i = stack.back(); stack.pop_back();
				const int cx = i % W, cy = i / W;
				x0 = std::min(x0, cx); y0 = std::min(y0, cy); x1 = std::max(x1, cx); y1 = std::max(y1, cy); ++n;
				const int nb[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
				for (const auto &d : nb)
				{
					const int nx = cx + d[0], ny = cy + d[1];
					if (nx < 0 || ny < 0 || nx >= W || ny >= H) { continue; }
					const size_t j = static_cast<size_t>(nx) + static_cast<size_t>(ny) * W;
					if (core[j] && !seen[j]) { seen[j] = 1; stack.push_back(static_cast<int>(j)); }
				}
			}
			if (n < 9 * S * S) { continue; }
			modlayermap::IslandModel rm;
			if (modlayermap::asteroidFor(x0 - R, y0 - R, x1 - x0 + 1 + 2 * R, y1 - y0 + 1 + 2 * R, rm)) { s_rocks.push_back(rm); }
		}
	}
}
}

void convertIfNeeded()
{
	if (s_converted || !modbiome::spaceActive()) { return; }
	s_converted = true;
	s_rocksBuilt = false;
	WorldMapState &m = gameWorld.map;
	const int W = m.width, H = m.height;
	if (W < 2 * EDGE + 8 || H < 2 * EDGE + 8) { return; }
	std::vector<uint8_t> keep(static_cast<size_t>(W) * H, 0);
	auto inside = [&](int x, int y) { return x >= EDGE && y >= EDGE && x < W - EDGE && y < H - EDGE; };
	auto disc = [&](int cx, int cy, int r) {
		for (int y = cy - r; y <= cy + r; ++y)
		{
			for (int x = cx - r; x <= cx + r; ++x)
			{
				if (!inside(x, y)) { continue; }
				const int dx = x - cx, dy = y - cy;
				if (dx * dx + dy * dy <= r * r) { keep[static_cast<size_t>(x) + static_cast<size_t>(y) * W] = 1; }
			}
		}
	};
	std::vector<uint8_t> plat;   // Plattform-Felder vor den Stegen (alles Weitere, was die Stege dazugeben, wird Gitter-Steg)
	struct Hub { int x, y; };
	std::vector<Hub> hubs;
	// Startbasen: Plattform um den Schwerpunkt aller Objekte des Spielers, dazu jedes Objekt mit Rand
	for (int p = 0; p < MAX_PLAYERS; ++p)
	{
		int64_t sx = 0, sy = 0, n = 0;
		for (const STRUCTURE *s : gameWorld.objects.structures[p]) { sx += map_coord(s->pos.x); sy += map_coord(s->pos.y); ++n; }
		for (const DROID *d : gameWorld.objects.droids[p]) { sx += map_coord(d->pos.x); sy += map_coord(d->pos.y); ++n; }
		if (n == 0) { continue; }
		const int cx = static_cast<int>(sx / n), cy = static_cast<int>(sy / n);
		disc(cx, cy, BASE_R);
		hubs.push_back({cx, cy});
		for (const STRUCTURE *s : gameWorld.objects.structures[p]) { disc(map_coord(s->pos.x), map_coord(s->pos.y), 2 * S); }
		for (const DROID *d : gameWorld.objects.droids[p]) { disc(map_coord(d->pos.x), map_coord(d->pos.y), S); }
	}
	// Oelfelder
	for (const FEATURE *f : gameWorld.objects.features[0])
	{
		if (f->died || f->psStats == nullptr || f->psStats->subType != FEAT_OIL_RESOURCE) { continue; }
		const int fx = map_coord(f->pos.x), fy = map_coord(f->pos.y);
		const bool covered = keep[static_cast<size_t>(std::clamp(fx, 0, W - 1)) + static_cast<size_t>(std::clamp(fy, 0, H - 1)) * W] != 0;
		disc(fx, fy, OIL_R);
		if (!covered) { hubs.push_back({fx, fy}); }
	}
	if (hubs.empty()) { s_converted = false; return; }
	plat = keep;
	// Stege: minimaler Spannbaum ueber alle Plattformen (Prim, feste Reihenfolge)
	{
		const size_t n = hubs.size();
		std::vector<uint8_t> in(n, 0);
		std::vector<int64_t> dist(n, INT64_MAX);
		std::vector<int> from(n, -1);
		dist[0] = 0;
		for (size_t it = 0; it < n; ++it)
		{
			int u = -1;
			for (size_t i = 0; i < n; ++i) { if (!in[i] && (u < 0 || dist[i] < dist[static_cast<size_t>(u)])) { u = static_cast<int>(i); } }
			if (u < 0) { break; }
			in[static_cast<size_t>(u)] = 1;
			if (from[static_cast<size_t>(u)] >= 0)
			{
				const Hub a = hubs[static_cast<size_t>(from[static_cast<size_t>(u)])], b = hubs[static_cast<size_t>(u)];
				const int steps = std::max(std::abs(b.x - a.x), std::abs(b.y - a.y));
				for (int k = 0; k <= steps; ++k)
				{
					const int x = a.x + (steps ? (b.x - a.x) * k / steps : 0), y = a.y + (steps ? (b.y - a.y) * k / steps : 0);
					disc(x, y, BRIDGE_HALF);
				}
			}
			for (size_t i = 0; i < n; ++i)
			{
				if (in[i]) { continue; }
				const int64_t dx = hubs[i].x - hubs[static_cast<size_t>(u)].x, dy = hubs[i].y - hubs[static_cast<size_t>(u)].y;
				const int64_t d = dx * dx + dy * dy;
				if (d < dist[i]) { dist[i] = d; from[i] = u; }
			}
		}
	}
	// Merkmale in der Leere (Baeume, Steine, Ruinen) verschwinden
	std::vector<FEATURE *> drop;
	for (FEATURE *f : gameWorld.objects.features[0])
	{
		if (f->died) { continue; }
		const int fx = std::clamp(map_coord(f->pos.x), 0, W - 1), fy = std::clamp(map_coord(f->pos.y), 0, H - 1);
		if (!keep[static_cast<size_t>(fx) + static_cast<size_t>(fy) * W]) { drop.push_back(f); }
	}
	for (FEATURE *f : drop) { removeFeature(f, gameWorld); }
	// Kacheln: Plattform (MF-Asteroiden-Kacheln) bzw. Leere; Sperren wie Fels
	int platforms = 0;
	for (int y = 0; y < H; ++y)
	{
		for (int x = 0; x < W; ++x)
		{
			MAPTILE *t = mapTile(m, x, y);
			if (keep[static_cast<size_t>(x) + static_cast<size_t>(y) * W])
			{
				const unsigned char before = terrainType(t);
				const int v = modlayermap::platformTile(x, y);
				const bool bridge = !plat[static_cast<size_t>(x) + static_cast<size_t>(y) * W] && !TileHasStructure(t);
				t->texture = static_cast<uint16_t>(bridge ? MOD_TILE_SPACEBRIDGE : MOD_TILE_ISLAND0 + std::max(0, v));
				// Wasser/Fels wird befahrbare Plattform; Sperren durch Bauwerke/Merkmale auf dem Feld bleiben
				if (before == TER_WATER) { auxClearBlocking(m, x, y, WATER_BLOCKED); auxSetBlocking(m, x, y, LAND_BLOCKED); }
				if (before == TER_CLIFFFACE && !TileHasStructure(t) && !TileHasFeature(t)) { auxClearBlocking(m, x, y, FEATURE_BLOCKED); }
				++platforms;
			}
			else
			{
				t->texture = static_cast<uint16_t>(MOD_TILE_SPACEVOID);
				auxSetBlocking(m, x, y, LAND_BLOCKED | FEATURE_BLOCKED);
				auxClearBlocking(m, x, y, WATER_BLOCKED);
			}
		}
	}
	mapFloodFillContinents(m);
	m.corridors.reset();
	dirtyAllSectors();
	debug(LOG_INFO, "MOD Weltraum: Karte zu %zu Plattformen umgebaut (%d Plattform-Felder, %zu Merkmale entfernt)", hubs.size(), platforms, drop.size());
}

void drawGrates(const glm::mat4 &viewMatrix)
{
	if (!s_converted || selectedPlayer >= MAX_PLAYERS) { return; }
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
	if (!s_rocksBuilt && s_converted) { buildRocks(); }
	return s_rocks;
}

bool converted() { return s_converted; }
void setConverted(bool done) { s_converted = done; s_rocksBuilt = false; }

void reset()
{
	s_converted = false;
	s_rocksBuilt = false;
	s_rocks.clear();
}
}
