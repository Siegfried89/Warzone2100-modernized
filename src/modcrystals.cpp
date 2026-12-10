// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (07.12. 15:38): Kristallhoehlen im Untergrund - siehe modcrystals.h
#include "modcrystals.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/pielighting.h"
#include "display3d.h"
#include "game_world.h"
#include "map.h"
#include "modlayer.h"
#include "modlayermap.h"

#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/glm.hpp>
#include <glm/gtx/transform.hpp>

namespace modcrystals
{
namespace
{
enum Kind : uint8_t { CLUSTER1 = 0, CLUSTER2, CLUSTER3, PILLAR1, PILLAR2, WALL1, WALL2, KIND_COUNT };
const char *const MODELS[KIND_COUNT] = { "modcrystal_cluster1.pie", "modcrystal_cluster2.pie", "modcrystal_cluster3.pie",
                                         "modcrystal_pillar1.pie", "modcrystal_pillar2.pie", "modcrystal_wall1.pie", "modcrystal_wall2.pie" };
constexpr int ROCK_HEIGHT = 64;           // Untergrund: Felsfelder liegen bei 300, Boden bei 8 (modlayermap)
constexpr float VIEW_RADIUS = 16.f * 128.f;

struct Item
{
	float x, y, h;          // Weltlage (x, Karten-y, Hoehe)
	float yaw, tilt, scale;
	Kind kind;
	bool light;             // wirft violettes Licht
	float phase;
};

std::vector<Item> s_items;
const MAPTILE *s_key = nullptr;
int s_w = 0, s_h = 0;

uint32_t hash3(int x, int y, int k)
{
	uint32_t h = static_cast<uint32_t>(x) * 73856093u ^ static_cast<uint32_t>(y) * 19349663u ^ static_cast<uint32_t>(k) * 83492791u;
	h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
	return h;
}
float r01(uint32_t &s) { s = s * 1664525u + 1013904223u; return static_cast<float>(s >> 8) / 16777216.f; }

[[maybe_unused]] float vnoise(float u, float v, int seed)
{
	const int x = static_cast<int>(std::floor(u)), y = static_cast<int>(std::floor(v));
	float tx = u - static_cast<float>(x), ty = v - static_cast<float>(y);
	tx = tx * tx * (3.f - 2.f * tx);
	ty = ty * ty * (3.f - 2.f * ty);
	auto hv = [&](int a, int b) { return static_cast<float>(hash3(a, b, seed) & 0xffffu) / 65535.f; };
	return (hv(x, y) * (1.f - tx) + hv(x + 1, y) * tx) * (1.f - ty) + (hv(x, y + 1) * (1.f - tx) + hv(x + 1, y + 1) * tx) * ty;
}

bool rock(const WorldMapState &m, int x, int y)
{
	if (x < 0 || y < 0 || x >= m.width || y >= m.height) { return true; }
	return mapTile(m, x, y)->height > ROCK_HEIGHT;
}

/// Verteilung je Karte (fest nach Lage): Hoehlen-Gebiete aus zwei Rauschlagen (grob + fein = wild verzahnter Rand)
void place(const WorldMapState &m)
{
	s_items.clear();
	const int seed = static_cast<int>((m.width * 7919) ^ (m.height * 104729));
	const int planet = modlayermap::resident().planet();
	for (int ty = 2; ty < m.height - 2; ++ty)
	{
		for (int tx = 2; tx < m.width - 2; ++tx)
		{
			if (rock(m, tx, ty)) { continue; }
			uint32_t s = hash3(tx, ty, seed);
			// Kristallhoehlen = die verborgenen Hoehlen im Fels (modlayermap::crystalZone), sichtbar sobald angebohrt; am Rand duenner
			const float zone = modlayermap::crystalZone(planet, tx, ty);
			const float inside = std::clamp((zone - modlayermap::CRYSTAL_POCKET + 0.03f) / 0.09f, 0.f, 1.f);   // 0 aussen .. 1 tief innen
			// Nachbar-Fels (fuer Wandkristalle und Saeulen): Richtung zur Wand
			int wdx = 0, wdy = 0, nRock = 0;
			const int dirs[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
			for (const auto &d : dirs)
			{
				if (rock(m, tx + d[0], ty + d[1])) { wdx += d[0]; wdy += d[1]; ++nRock; }
			}
			const float cx = static_cast<float>(world_coord(tx)), cy = static_cast<float>(world_coord(ty));
			if (inside > 0.f)
			{
				// Boden: Kristallgruppen, innen dicht (bis 3 je Feld), am Rand vereinzelt und kleiner
				const int n = static_cast<int>(inside * 2.6f + r01(s) * 1.2f);
				for (int k = 0; k < n; ++k)
				{
					Item it;
					it.x = cx + 10.f + r01(s) * 108.f;
					it.y = cy + 10.f + r01(s) * 108.f;
					it.h = 4.f;
					it.yaw = r01(s) * 6.2831853f;
					it.tilt = 0.f;
					it.scale = (0.8f + 0.7f * r01(s)) * (0.6f + 0.4f * inside);
					const float pick = r01(s);
					it.kind = pick < 0.45f ? CLUSTER1 : (pick < 0.8f ? CLUSTER2 : CLUSTER3);
					it.light = inside > 0.6f && r01(s) < 0.12f;
					it.phase = r01(s) * 6.28f;
					s_items.push_back(it);
				}
				// Saeule an der Hoehlenwand (bleibt immer stehen - nur Anzeige)
				if (nRock > 0 && inside > 0.4f && r01(s) < 0.10f)
				{
					Item it;
					it.x = cx + 64.f + static_cast<float>(wdx) * 24.f;
					it.y = cy + 64.f + static_cast<float>(wdy) * 24.f;
					it.h = 0.f;
					it.yaw = r01(s) * 6.2831853f;
					it.tilt = 0.f;
					it.scale = 0.8f + 0.45f * r01(s);
					it.kind = r01(s) < 0.5f ? PILLAR1 : PILLAR2;
					it.light = true;
					it.phase = r01(s) * 6.28f;
					s_items.push_back(it);
				}
			}
			// Wandkristalle: in der Hoehle oft, sonst ab und zu ("ab und zu kristallen in den Waenden")
			if (nRock > 0 && (wdx != 0 || wdy != 0) && r01(s) < (inside > 0.f ? 0.45f * inside + 0.05f : 0.035f))
			{
				// die Wand steigt ueber das Felsfeld an: auf gut einem Drittel der Hoehe sitzt die Gruppe schraeg in der Wand
				const float len = std::sqrt(static_cast<float>(wdx * wdx + wdy * wdy));
				const float ux = static_cast<float>(wdx) / len, uy = static_cast<float>(wdy) / len;
				const float f = 0.25f + 0.25f * r01(s);
				Item it;
				it.x = cx + 64.f + ux * (64.f + f * 128.f) + (-uy) * (r01(s) - 0.5f) * 80.f;
				it.y = cy + 64.f + uy * (64.f + f * 128.f) + ux * (r01(s) - 0.5f) * 80.f;
				it.h = 8.f + f * 292.f - 18.f;
				it.yaw = std::atan2(-ux, -uy);          // Modell-vorn (-z) zeigt aus der Wand heraus (zum Boden)
				it.tilt = 0.41f;                        // die Wand steigt ueber ein Feld um ~290: Gruppe ~24 Grad mit der Wand zurueckgelehnt
				it.scale = 0.7f + 0.6f * r01(s);
				it.kind = r01(s) < 0.5f ? WALL1 : WALL2;
				it.light = inside > 0.f ? r01(s) < 0.15f : r01(s) < 0.5f;
				it.phase = r01(s) * 6.28f;
				s_items.push_back(it);
			}
		}
	}
	debug(LOG_INFO, "MOD Kristallhoehlen: %zu Kristalle", s_items.size());
}

bool active()
{
	return modlayermap::worldsExist() && modlayer::current() == modlayer::UNDERGROUND && gameWorld.map.tiles != nullptr;
}

uint32_t s_sum = 0;
unsigned s_lastCheck = 0;

/// Pruefsumme Boden/Fels (aendert sich beim Bohren)
uint32_t floorSum(const WorldMapState &m)
{
	uint32_t h = 2166136261u;
	for (int i = 0; i < m.width * m.height; ++i) { h = (h ^ (m.tiles[static_cast<size_t>(i)].height > ROCK_HEIGHT ? 1u : 0u)) * 16777619u; }
	return h;
}

void ensurePlaced()
{
	const WorldMapState &m = gameWorld.map;
	const bool newMap = s_key != m.tiles.get() || s_w != m.width || s_h != m.height;
	if (newMap || realTime - s_lastCheck > 1000u)
	{
		s_lastCheck = realTime;
		const uint32_t sum = floorSum(m);
		if (newMap || sum != s_sum)
		{
			s_key = m.tiles.get();
			s_w = m.width;
			s_h = m.height;
			s_sum = sum;
			place(m);
		}
	}
}

float pulse(const Item &it)
{
	const float t = static_cast<float>(graphicsTime % 600000u) / 1000.f;
	return 0.75f + 0.25f * std::sin(t * 0.9f + it.phase);
}
}

void emitLights(LightingData &lightData)
{
	if (!active()) { return; }
	ensurePlaced();
	const float px = static_cast<float>(playerPos.p.x), py = static_cast<float>(playerPos.p.z);
	int budget = 48;
	for (const Item &it : s_items)
	{
		if (!it.light) { continue; }
		const float dx = it.x - px, dy = it.y - py;
		if (dx * dx + dy * dy > VIEW_RADIUS * VIEW_RADIUS) { continue; }
		const bool pillar = it.kind == PILLAR1 || it.kind == PILLAR2;
		LIGHT l;
		l.position = Vector3i(static_cast<int>(it.x), static_cast<int>(it.h + (pillar ? 180.f : 50.f) * it.scale), static_cast<int>(it.y));
		l.range = pillar ? 640 : 380;
		l.colour = pal_RGBA(150, 70, 255, 255);
		l.intensity = (pillar ? 1.7f : 1.1f) * pulse(it);
		lightData.lights.push_back(l);
		if (--budget <= 0) { break; }
	}
}

void draw(const glm::mat4 &viewMatrix)
{
	if (!active() || selectedPlayer >= MAX_PLAYERS) { return; }
	ensurePlaced();
	static const iIMDShape *shapes[KIND_COUNT] = {};
	static unsigned gen = 0;
	if (modelCacheStale(gen))
	{
		for (int k = 0; k < KIND_COUNT; ++k)
		{
			const iIMDBaseShape *b = modelGet(WzString::fromUtf8(MODELS[k]));
			shapes[k] = b != nullptr ? b->displayModel() : nullptr;
		}
	}
	if (shapes[CLUSTER1] == nullptr) { return; }
	const float px = static_cast<float>(playerPos.p.x), py = static_cast<float>(playerPos.p.z);
	WorldMapState &m = gameWorld.map;
	for (const Item &it : s_items)
	{
		const float dx = it.x - px, dy = it.y - py;
		if (dx * dx + dy * dy > VIEW_RADIUS * VIEW_RADIUS) { continue; }
		const iIMDShape *sh = shapes[it.kind];
		if (sh == nullptr) { continue; }
		const int tx = std::clamp(map_coord(static_cast<int>(it.x)), 0, m.width - 1), ty = std::clamp(map_coord(static_cast<int>(it.y)), 0, m.height - 1);
		MAPTILE *tile = mapTile(m, tx, ty);
		// (10.12.) nicht durch Gebaeude stechen: die Rock-Raiders-Gebaeude (modrrstyle) sind groesser als ihre Grundflaeche - auch die
		// Nachbarfelder eines Gebaeudes bleiben frei
		bool built = false;
		for (int oy = -1; oy <= 1 && !built; ++oy)
		{
			for (int ox = -1; ox <= 1 && !built; ++ox)
			{
				const int nx = tx + ox, ny = ty + oy;
				built = nx >= 0 && ny >= 0 && nx < m.width && ny < m.height && TileHasStructure(mapTile(m, nx, ny));
			}
		}
		if (built) { continue; }
		PIELIGHT tint = WZCOL_WHITE;
		if (!hasSensorOnTile(tile, selectedPlayer)) { tint.byte.r /= 2; tint.byte.g /= 2; tint.byte.b /= 2; }
		const glm::mat4 mm = glm::translate(glm::vec3(it.x, it.h, -it.y)) * glm::rotate(it.yaw, glm::vec3(0.f, 1.f, 0.f))
		                     * glm::rotate(it.tilt, glm::vec3(1.f, 0.f, 0.f)) * glm::scale(glm::vec3(it.scale));
		pie_Draw3DShape(sh, 0, 0, tint, 0, 0, mm, viewMatrix);
	}
}

void reset()
{
	s_items.clear();
	s_key = nullptr;
	s_w = s_h = 0;
}
}
