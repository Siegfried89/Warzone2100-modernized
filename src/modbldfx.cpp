// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Aufgaben der bisher funktionslosen Gebaeude (siehe modbldfx.h)
#include "modbldfx.h"

#include <algorithm>
#include <array>
#include <string>
#include <vector>
#include <map>
#include <memory>

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "droid.h"
#include "game_world.h"
#include "geometry.h"
#include "map.h"
#include "objmem.h"
#include "power.h"
#include "structure.h"
#include "template.h"
#include "multiplay.h"
#include "lib/netplay/sync_debug.h"

extern std::map<UDWORD, std::unique_ptr<DROID_TEMPLATE>> droidTemplates[MAX_PLAYERS];   // template.cpp

namespace modbldfx
{
namespace
{
// Kein eigener Zustand, der in Spielstaenden fehlen wuerde: alles folgt aus der Spielzeit und den Gebaeuden (Laden = gleicher Ablauf)
std::array<int, MAX_PLAYERS> s_huts{};          // Zwischenspeicher: fertige Huetten je Spieler ...
std::array<unsigned, MAX_PLAYERS> s_hutsTime{}; // ... zur Spielzeit

bool idIs(const STRUCTURE *s, const char *id) { return s->pStructureType->id == id; }
bool idStarts(const STRUCTURE *s, const char *prefix) { return s->pStructureType->id.startsWith(prefix); }

/// Energie je Sekunde eines Gebaeudes (0 = keine)
int powerPerSecond(const STRUCTURE *s)
{
	if (idIs(s, "MFS_X24") || idIs(s, "MFS_Y22") || idIs(s, "MFS_Z13")) { return 1; }   // Solarpaneele der drei Fraktionen
	if (idIs(s, "A0MaydaySolar")) { return 2; }                                       // Solarfeld (Mayday)
	if (idIs(s, "MFS_X3") || idIs(s, "MFS_Y3") || idIs(s, "MFS_Z3")) { return 3; }      // Materiewandler
	return 0;
}

/// bewohnbares Siedlungshaus (keine Ruine)
bool settlementHouse(const STRUCTURE *s)
{
	if (!idStarts(s, "A0SettleV-")) { return false; }
	const WzString &id = s->pStructureType->id;
	return !id.contains("Ruin") && !id.contains("Wrecked");
}

/// Deckung: Ruinen der Siedlungen (und ihr Platzhalter)
bool coverStructure(const STRUCTURE *s)
{
	return idStarts(s, "A0SettleV-D-Ruin") || idStarts(s, "A0SettleV-D-WreckedBuilding") || idIs(s, "A0SettleDesert");
}

bool nextToPowerGen(const STRUCTURE *s)
{
	const Vector2i t = map_coord(s->pos.xy());
	for (int dy = -3; dy <= 3; ++dy)
	{
		for (int dx = -3; dx <= 3; ++dx)
		{
			const int x = t.x + dx, y = t.y + dy;
			if (x < 0 || y < 0 || x >= gameWorld.map.width || y >= gameWorld.map.height) { continue; }
			const STRUCTURE *o = getTileStructure(gameWorld.map, static_cast<UDWORD>(x), static_cast<UDWORD>(y));
			if (o != nullptr && o->player == s->player && o->status == SS_BUILT && o->pStructureType->type == REF_POWER_GEN) { return true; }
		}
	}
	return false;
}
}

void tick()
{
	// nur, wenn dieser Takt eine volle Spielsekunde ueberschreitet
	const unsigned sec = gameTime / 1000;
	if (gameTime < deltaGameTime || sec == (gameTime - deltaGameTime) / 1000) { return; }
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		int perSec = 0, houses = 0, cooling = 0;
		for (const STRUCTURE *s : gameWorld.objects.structures[p])
		{
			if (s == nullptr || s->died || s->status != SS_BUILT) { continue; }
			perSec += powerPerSecond(s);
			if (settlementHouse(s)) { ++houses; }
			else if (idIs(s, "CoolingTower") && nextToPowerGen(s)) { ++cooling; }
		}
		// Siedlungshaus: +1 je 5 s, Kuehlturm: +1 je 2 s
		if (sec % 5 == 0) { perSec += houses; }
		if (sec % 2 == 0) { perSec += cooling; }
		if (perSec > 0) { addPower(static_cast<int>(p), perSec); }
	}
	// Absturzstelle: ein Lkw neben dem Wrack birgt einmalig 300 Energie (das Wrack verschwindet)
	std::vector<STRUCTURE *> wrecks;
	for (unsigned owner = 0; owner < MAX_PLAYERS; ++owner)
	{
		for (STRUCTURE *s : gameWorld.objects.structures[owner])
		{
			if (s != nullptr && !s->died && idIs(s, "WreckedTransporter")) { wrecks.push_back(s); }
		}
	}
	for (STRUCTURE *s : wrecks)
	{
		{
			for (unsigned p = 0; p < MAX_PLAYERS; ++p)
			{
				bool found = false;
				for (const DROID *d : gameWorld.objects.droids[p])
				{
					if (d == nullptr || d->died || (d->droidType != DROID_CONSTRUCT && d->droidType != DROID_CYBORG_CONSTRUCT)) { continue; }
					const int dx = d->pos.x - s->pos.x, dy = d->pos.y - s->pos.y;
					if (dx * dx + dy * dy <= (TILE_UNITS * 5 / 2) * (TILE_UNITS * 5 / 2)) { found = true; break; }
				}
				if (!found) { continue; }
				addPower(static_cast<int>(p), 300);
				syncDebug("modbldfx: Absturzstelle %u von Spieler %u geborgen", s->id, p);
				removeStruct(s, true, gameWorld);
				break;
			}
		}
	}
}

int extraDroids(unsigned player)
{
	if (player >= MAX_PLAYERS) { return 0; }
	if (s_hutsTime[player] != gameTime || gameTime == 0)
	{
		int n = 0;
		for (const STRUCTURE *s : gameWorld.objects.structures[player]) { if (s != nullptr && !s->died && s->status == SS_BUILT && idIs(s, "A0BaBaHut")) { ++n; } }
		s_huts[player] = n;
		s_hutsTime[player] = gameTime;
	}
	return 2 * s_huts[player];
}

int coverArmour(const BASE_OBJECT *psObj, int armour)
{
	if (psObj == nullptr || psObj->type != OBJ_DROID) { return armour; }
	const DROID *d = static_cast<const DROID *>(psObj);
	if (d->droidType != DROID_PERSON && !d->isCyborg()) { return armour; }
	const Vector2i t = map_coord(d->pos.xy());
	for (int dy = -1; dy <= 1; ++dy)
	{
		for (int dx = -1; dx <= 1; ++dx)
		{
			const int x = t.x + dx, y = t.y + dy;
			if (x < 0 || y < 0 || x >= gameWorld.map.width || y >= gameWorld.map.height) { continue; }
			const STRUCTURE *o = getTileStructure(gameWorld.map, static_cast<UDWORD>(x), static_cast<UDWORD>(y));
			if (o != nullptr && !o->died && coverStructure(o)) { return armour + std::max(1, armour / 4); }
		}
	}
	return armour;
}

unsigned firePause(const BASE_OBJECT *psAttacker, unsigned pause)
{
	if (psAttacker == nullptr || psAttacker->type != OBJ_STRUCTURE || psAttacker->player >= MAX_PLAYERS) { return pause; }
	const Vector2i t = map_coord(psAttacker->pos.xy());
	for (int dy = -6; dy <= 6; ++dy)
	{
		for (int dx = -6; dx <= 6; ++dx)
		{
			const int x = t.x + dx, y = t.y + dy;
			if (x < 0 || y < 0 || x >= gameWorld.map.width || y >= gameWorld.map.height) { continue; }
			const STRUCTURE *o = getTileStructure(gameWorld.map, static_cast<UDWORD>(x), static_cast<UDWORD>(y));
			if (o != nullptr && !o->died && o->player == psAttacker->player && o->status == SS_BUILT && idIs(o, "A0BaBaWarehouse3")) { return pause * 85 / 100; }
		}
	}
	return pause;
}

unsigned researchPoints(unsigned player, unsigned points)
{
	if (player >= MAX_PLAYERS) { return points; }
	static std::array<int, MAX_PLAYERS> bonus{};
	static std::array<unsigned, MAX_PLAYERS> stamp{};
	if (stamp[player] != gameTime || gameTime == 0)
	{
		int n = 0;
		for (const STRUCTURE *s : gameWorld.objects.structures[player])
		{
			if (s == nullptr || s->died || s->status != SS_BUILT) { continue; }
			if (idIs(s, "MFS_X7") || idIs(s, "MFS_Y7") || idIs(s, "MFS_Z7") || idIs(s, "A0LabIndirect") || idIs(s, "A0LabHeavyWeapons") || idIs(s, "A0LabLaserOptics")) { ++n; }
		}
		bonus[player] = std::min(50, 10 * n);
		stamp[player] = gameTime;
	}
	return points * static_cast<unsigned>(100 + bonus[player]) / 100;
}

void onDroidDestroyed(const DROID *psDroid)
{
	if (psDroid == nullptr) { return; }
	const int value = static_cast<int>(calcDroidPower(psDroid)) / 10;
	if (value <= 0) { return; }
	const int64_t r2 = static_cast<int64_t>(8 * TILE_UNITS) * (8 * TILE_UNITS);
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (const STRUCTURE *s : gameWorld.objects.structures[p])
		{
			if (s == nullptr || s->died || s->status != SS_BUILT || !idIs(s, "A0BaBaWarehouse1")) { continue; }
			const int64_t dx = psDroid->pos.x - s->pos.x, dy = psDroid->pos.y - s->pos.y;
			if (dx * dx + dy * dy > r2) { continue; }
			addPower(static_cast<int>(p), value);   // je Besitzer einmal, auch bei mehreren Lagern
			break;
		}
	}
}

void onStructureDestroyed(const STRUCTURE *psStruct)
{
	if (psStruct == nullptr || psStruct->status != SS_BUILT || !idIs(psStruct, "A0BaBaHut") || psStruct->player >= MAX_PLAYERS) { return; }
	// zwei Scav-Infanteristen fliehen aus der Huette (Vorlage "BaBaScav" des Besitzers, sonst keine)
	DROID_TEMPLATE *t = nullptr;
	for (auto &kv : droidTemplates[psStruct->player])
	{
		if (kv.second && kv.second->id == "BaBaScav") { t = kv.second.get(); break; }
	}
	if (t == nullptr) { return; }
	for (int k = 0; k < 2; ++k)
	{
		const UDWORD x = static_cast<UDWORD>(std::max(TILE_UNITS, psStruct->pos.x + (k == 0 ? -TILE_UNITS : TILE_UNITS)));
		DROID *d = buildDroid(gameWorld, t, x, static_cast<UDWORD>(psStruct->pos.y + TILE_UNITS), psStruct->player, false, nullptr);
		if (d != nullptr) { addDroid(d, gameWorld.objects.droids); }
	}
}
}
