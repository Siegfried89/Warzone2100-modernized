// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (10.12.): Abbau-Brocken im Untergrund - siehe modrubble.h
#include "modrubble.h"

#include <algorithm>
#include <cmath>

#include "lib/framework/frame.h"
#include "lib/framework/math_ext.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/netplay/sync_debug.h"
#include "lib/sound/audio.h"

#include "action.h"
#include "display3d.h"
#include "droid.h"
#include "effects.h"
#include "game_world.h"
#include "map.h"
#include "modlayer.h"
#include "objmem.h"
#include "order.h"
#include "power.h"
#include "random.h"

#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/gtx/transform.hpp>

namespace modrubble
{
namespace
{
constexpr int MAX_PILES = 400;
constexpr int SEARCH_TILES = 12;         // so weit sucht ein freier Radlader nach Brocken
constexpr int SCOOP_REACH = 110;         // so nah muss er heran
constexpr unsigned SCOOP_MS = 1400;      // Aufschaufeln
constexpr int POWER_PER_PILE = 6;        // Energie je weggeraeumtem Haufen (Erz)
constexpr unsigned FALL_MS = 650;        // Fallzeit aus der Wand (nur Anzeige)

struct Pile
{
	int32_t x = 0, y = 0;                // Weltlage
	int32_t fromX = 0, fromY = 0;        // Ausbruchstelle an der Wand (fuer das Herunterfallen)
	int8_t planet = 0;
	uint8_t model = 0;
	uint16_t yaw = 0;
	uint16_t scale = 100;                // Prozent
	uint32_t born = 0;                   // gameTime
	uint32_t reservedBy = 0;             // Radlader (id), 0 = frei
	uint32_t scoopSince = 0;             // gameTime, 0 = noch nicht
};
std::vector<Pile> s_piles;

bool isRRLoaderBody(const DROID *d)
{
	const BODY_STATS *b = d != nullptr ? d->getBodyStats() : nullptr;
	return b != nullptr && (b->id.contains("RRLoader") || b->id.contains("RRTipper"));
}

int planetOf(const DROID *d)
{
	return modlayer::layerOf(d).planet();
}
}

bool isLoader(const DROID *psDroid)
{
	return psDroid != nullptr && !psDroid->died && isRRLoaderBody(psDroid);
}

void spawnFromWall(int planet, int tileX, int tileY, const Vector2i &from)
{
	const int cx = world_coord(tileX) + TILE_UNITS / 2, cy = world_coord(tileY) + TILE_UNITS / 2;
	// Kachel-Viertelung: Feinfelder sind kleiner - je Feinfeld anteilig seltener (gleiche Menge je Flaeche)
	const int kSplit = std::max(1, 128 / static_cast<int>(TILE_UNITS));
	if (kSplit > 1 && gameRand(static_cast<uint32_t>(kSplit)) != 0) { return; }
	const int n = 1 + static_cast<int>(gameRand(3));   // 1-3 Haufen
	for (int i = 0; i < n; ++i)
	{
		if (static_cast<int>(s_piles.size()) >= MAX_PILES) { s_piles.erase(s_piles.begin()); }
		Pile p;
		// zum Bohrenden hin verschoben (der Brocken faellt aus der Wand nach vorn), etwas gestreut
		const int dx = from.x - cx, dy = from.y - cy;
		const int len = std::max(1, iHypot(dx, dy));
		p.x = cx + dx * 34 / len + static_cast<int>(gameRand(81)) - 40;
		p.y = cy + dy * 34 / len + static_cast<int>(gameRand(81)) - 40;
		p.fromX = cx;
		p.fromY = cy;
		p.planet = static_cast<int8_t>(planet);
		p.model = static_cast<uint8_t>(gameRand(2));
		p.yaw = static_cast<uint16_t>(gameRand(65536));
		p.scale = static_cast<uint16_t>(70u + gameRand(60));
		p.born = gameTime;
		s_piles.push_back(p);
	}
	syncDebug("rubble spawn %d,%d n=%d", tileX, tileY, n);
}

void tick(GameWorld &world)
{
	if (s_piles.empty()) { return; }
	// Reservierungen pruefen: Radlader weg, tot oder mit anderem Auftrag -> Haufen wieder frei
	for (Pile &p : s_piles)
	{
		if (p.reservedBy == 0) { continue; }
		DROID *d = nullptr;
		for (unsigned pl = 0; pl < MAX_PLAYERS && d == nullptr; ++pl) { d = IdToDroid(world.objects, p.reservedBy, pl); }
		const bool going = d != nullptr && !d->died && ((d->order.type == DORDER_MOVE && iHypot(d->order.pos - Vector2i(p.x, p.y)) < 64)
		                                               || ((d->order.type == DORDER_NONE || (d->order.type == DORDER_GUARD && d->order.psObj == nullptr))
		                                                   && iHypot(d->pos.xy() - Vector2i(p.x, p.y)) <= SCOOP_REACH + 40));
		if (!going) { p.reservedBy = 0; p.scoopSince = 0; continue; }
		// angekommen: aufschaufeln, dann weg und Energie
		if (iHypot(d->pos.xy() - Vector2i(p.x, p.y)) <= SCOOP_REACH)
		{
			if (d->order.type == DORDER_MOVE) { orderDroid(d, DORDER_STOP, ModeImmediate); }
			if (p.scoopSince == 0) { p.scoopSince = std::max(1u, gameTime); }
			else if (gameTime - p.scoopSince >= SCOOP_MS)
			{
				addPower(d->player, POWER_PER_PILE);
				p.reservedBy = UINT32_MAX;   // zum Entfernen markiert
				if (modlayer::layerOf(d) == modlayer::current() && d->visibleForLocalDisplay())
				{
					Vector3i pos(p.x, map_Height(world.map, p.x, p.y) + 10, p.y);
					addEffect(&pos, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING, false, nullptr, 0, gameTime - deltaGameTime / 2 + 1);
				}
			}
		}
	}
	s_piles.erase(std::remove_if(s_piles.begin(), s_piles.end(), [](const Pile &p) { return p.reservedBy == UINT32_MAX; }), s_piles.end());
	// freie Radlader ohne Auftrag holen sich den naechsten Haufen (automatischer Befehl, zweimal je Sekunde)
	if ((gameTime / 500) == ((gameTime - deltaGameTime) / 500)) { return; }
	for (unsigned pl = 0; pl < MAX_PLAYERS; ++pl)
	{
		for (DROID *d : world.objects.droids[pl])
		{
			// frei = kein Auftrag oder nur das automatische Bewachen der eigenen Stelle (Halte-Art Bewachen)
			const bool idle = d->order.type == DORDER_NONE || (d->order.type == DORDER_GUARD && d->order.psObj == nullptr);
			if (!isLoader(d) || !idle || (d->action != DACTION_NONE) || modlayer::layerOf(d).kind() != modlayer::UNDERGROUND) { continue; }
			bool busy = false;
			for (const Pile &p : s_piles) { if (p.reservedBy == d->id) { busy = true; break; } }
			if (busy) { continue; }
			Pile *best = nullptr;
			int bestD = SEARCH_TILES * TILE_UNITS;
			for (Pile &p : s_piles)
			{
				if (p.reservedBy != 0 || p.planet != planetOf(d) || gameTime - p.born < FALL_MS) { continue; }
				const int dist = iHypot(d->pos.xy() - Vector2i(p.x, p.y));
				if (dist < bestD) { bestD = dist; best = &p; }
			}
			if (best == nullptr) { continue; }
			best->reservedBy = d->id;
			if (bestD > SCOOP_REACH) { orderDroidLoc(d, DORDER_MOVE, best->x, best->y, ModeImmediate); }
			syncDebug("rubble loader %u -> %d,%d", d->id, best->x, best->y);
		}
	}
}

void draw(const glm::mat4 &viewMatrix)
{
	if (s_piles.empty() || modlayer::current().kind() != modlayer::UNDERGROUND) { return; }
	static const iIMDShape *shapes[2] = {};
	static unsigned gen = 0;
	if (modelCacheStale(gen))
	{
		for (int k = 0; k < 2; ++k)
		{
			const iIMDBaseShape *b = modelGet(WzString::fromUtf8("modrubble" + std::to_string(k + 1) + ".pie"));
			shapes[k] = b != nullptr ? b->displayModel() : nullptr;
		}
	}
	const int planet = modlayer::current().planet();
	for (const Pile &p : s_piles)
	{
		if (p.planet != planet || p.reservedBy == UINT32_MAX) { continue; }
		const iIMDShape *sh = shapes[p.model & 1];
		if (sh == nullptr || !clipXY(p.x, p.y)) { continue; }
		MAPTILE *t = worldTile(gameWorld.map, p.x, p.y);
		if (t == nullptr || !TEST_TILE_VISIBLE_TO_SELECTEDPLAYER(t)) { continue; }
		// aus der Wand herabfallen (Bogen, mit Aufprall), danach liegen; beim Aufschaufeln schrumpft der Haufen
		float fx = static_cast<float>(p.x), fy = static_cast<float>(p.y);
		float h = static_cast<float>(map_Height(gameWorld.map, p.x, p.y));
		const float age = static_cast<float>(graphicsTime - std::min(graphicsTime, p.born));
		float tilt = 0.f;
		if (age < static_cast<float>(FALL_MS))
		{
			const float f = age / static_cast<float>(FALL_MS);
			fx = static_cast<float>(p.fromX) + (fx - static_cast<float>(p.fromX)) * f;
			fy = static_cast<float>(p.fromY) + (fy - static_cast<float>(p.fromY)) * f;
			h += 110.f * (1.f - f * f);
			tilt = (1.f - f) * 1.4f;
		}
		float scale = static_cast<float>(p.scale) / 100.f;
		if (p.scoopSince != 0)
		{
			const float s = std::clamp(static_cast<float>(gameTime - p.scoopSince) / static_cast<float>(SCOOP_MS), 0.f, 1.f);
			scale *= 1.f - 0.75f * s;
		}
		const glm::mat4 m = glm::translate(glm::vec3(fx, h, -fy)) * glm::rotate(UNDEG(p.yaw), glm::vec3(0.f, 1.f, 0.f))
		                    * glm::rotate(tilt, glm::vec3(1.f, 0.f, 0.f)) * glm::scale(glm::vec3(scale));
		pie_Draw3DShape(sh, 0, 0, WZCOL_WHITE, 0, 0, m, viewMatrix);
	}
}

void reset()
{
	s_piles.clear();
}

void saveFull(std::vector<int64_t> &out)
{
	for (const Pile &p : s_piles)
	{
		if (p.reservedBy == UINT32_MAX) { continue; }
		out.push_back(p.x); out.push_back(p.y); out.push_back(p.fromX); out.push_back(p.fromY); out.push_back(p.planet);
		out.push_back(p.model); out.push_back(p.yaw); out.push_back(p.scale); out.push_back(p.born);
	}
}

void loadFull(const std::vector<int64_t> &in)
{
	s_piles.clear();
	for (size_t i = 0; i + 9 <= in.size(); i += 9)
	{
		Pile p;
		p.x = static_cast<int32_t>(in[i]); p.y = static_cast<int32_t>(in[i + 1]);
		p.fromX = static_cast<int32_t>(in[i + 2]); p.fromY = static_cast<int32_t>(in[i + 3]);
		p.planet = static_cast<int8_t>(in[i + 4]); p.model = static_cast<uint8_t>(in[i + 5]);
		p.yaw = static_cast<uint16_t>(in[i + 6]); p.scale = static_cast<uint16_t>(in[i + 7]);
		p.born = static_cast<uint32_t>(std::max<int64_t>(0, in[i + 8]));
		s_piles.push_back(p);
	}
}
}
