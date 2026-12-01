// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Turm-Teile bergen und Reparatur mit Teil (siehe modrecover.h)

#include "modcontrol.h"
#include "modcrates.h"
#include "modrecover.h"
#include "modtempo.h"   // MOD (01.12.): schnelles Gefechts-Tempo
#include "modclock.h"
#include "modwreck.h"
#include "modbuild.h"   // (27.11.) Bagger raeumen Wracks
#include "modoil.h"     // (27.11.) Einnahmen-Buch "Bergung"
#include "power.h"

#include "lib/framework/frame.h"
#include "lib/framework/fixedpoint.h"
#include "lib/framework/trig.h"
#include "lib/gamelib/gtime.h"
#include "lib/sound/audio.h"

#include "ai.h"
#include "droid.h"
#include "effects.h"
#include "feature.h"
#include "game_world.h"
#include "map.h"
#include "mapgrid.h"
#include "multiplay.h"
#include "objmem.h"
#include "order.h"
#include "ordersource.h"
#include "stats.h"
#include "structure.h"
#include "template.h"
#include "console.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <unordered_map>

namespace modrecover
{
namespace
{
constexpr unsigned SPARE_MS = 150000;        // Ersatzteil aus der Werkstatt nach 2,5 Minuten Warten
constexpr int NEAR_FACILITY = 3 * DIST_TILE;
constexpr int HELPER_RANGE = 16 * DIST_TILE;
constexpr unsigned TICK_MS = 300;   // (30.11.) frueher 250 - lief wegen der 100-ms-Spielschritte ohnehin alle 300 ms

struct Part
{
	FEATURE *feature = nullptr;
	uint32_t ownerId = 0;
	uint8_t ownerPlayer = 0;
	unsigned weapon = 0;
	uint32_t helperId = 0;
	unsigned helperRetry = 0;
};
struct Wait
{
	uint8_t player = 0;
	unsigned weapon = 0;
	unsigned since = 0;
	bool ready = false;
	unsigned nextRtr = 0;
};
struct Carry
{
	uint8_t player = 0;          // Spieler des Traegers
	uint32_t ownerId = 0;
	uint8_t ownerPlayer = 0;
	unsigned weapon = 0;
};

std::map<uint32_t, Part> s_parts;     // Feature-ID -> Teil
std::map<uint32_t, Wait> s_wait;      // Fahrzeug-ID -> wartet auf seinen Turm
std::map<uint32_t, Carry> s_carry;    // Traeger-ID -> traegt ein Teil
struct Tow
{
	uint8_t player = 0;
	modwreck::WreckInfo info;
	unsigned nextOrder = 0;
};
std::map<uint32_t, Tow> s_tow;        // (17.11.) Abschlepp-Lkw-ID -> geladenes Wrack
constexpr int TOW_REACH = DIST_TILE * 2;      // so nah muss der Lkw an das Wrack (das Wrack sperrt seine Kachel)
FEATURE_STATS *s_partStats = nullptr;
const FEATURE_STATS *s_statsBase = nullptr;

FEATURE_STATS *partStats()
{
	if (s_statsBase != asFeatureStats.data())
	{
		s_statsBase = asFeatureStats.data();
		s_partStats = nullptr;
		for (auto &s : asFeatureStats)
		{
			if (s.id == "ModTurretPart") { s_partStats = &s; break; }
		}
	}
	return s_partStats;
}

bool support(const DROID *d)
{
	return d->droidType == DROID_CONSTRUCT || d->droidType == DROID_CYBORG_CONSTRUCT || d->droidType == DROID_REPAIR || d->droidType == DROID_CYBORG_REPAIR;
}

int64_t dist2(const Vector2i &a, const Vector2i &b)
{
	const int64_t dx = a.x - b.x, dy = a.y - b.y;
	return dx * dx + dy * dy;
}

const STRUCTURE *nearestFacility(unsigned player, const Vector2i &pos)
{
	if (player >= MAX_PLAYERS) { return nullptr; }
	const STRUCTURE *best = nullptr;
	int64_t bestD = 0;
	for (const STRUCTURE *s : gameWorld.objects.structures[player])
	{
		if (s->died || s->status != SS_BUILT || s->pStructureType->type != REF_REPAIR_FACILITY) { continue; }
		const int64_t d = dist2(s->pos.xy(), pos);
		if (best == nullptr || d < bestD) { best = s; bestD = d; }
	}
	return best;
}

bool nearFacility(unsigned player, const Vector2i &pos)
{
	const STRUCTURE *s = nearestFacility(player, pos);
	return s != nullptr && dist2(s->pos.xy(), pos) <= static_cast<int64_t>(NEAR_FACILITY) * NEAR_FACILITY;
}

void sendToFacility(DROID *d, unsigned player, const Vector2i &from)
{
	const STRUCTURE *s = nearestFacility(player, from);
	if (s == nullptr) { return; }
	// neben die Werkstatt (nicht hinein), Seite aus der ID
	const int side = (d->id & 1u) ? DIST_TILE * 3 / 2 : -DIST_TILE * 3 / 2;
	orderDroidLoc(d, DORDER_MOVE, static_cast<UDWORD>(std::max(TILE_UNITS, s->pos.x + side)), static_cast<UDWORD>(std::max(TILE_UNITS, s->pos.y + DIST_TILE)), ModeImmediate);
}

bool freeSpot(int x, int y)
{
	const int tx = map_coord(x), ty = map_coord(y);
	if (tx < 1 || ty < 1 || tx >= gameWorld.map.width - 1 || ty >= gameWorld.map.height - 1) { return false; }
	MAPTILE *t = mapTile(gameWorld.map, tx, ty);
	return t != nullptr && !TileIsOccupied(t) && terrainType(t) != TER_WATER && terrainType(t) != TER_CLIFFFACE;
}
bool towTruck(const DROID *d)
{
	if (d == nullptr || d->died || d->isVtol() || d->isTransporter()) { return false; }
	const CONSTRUCT_STATS *cs = d->getConstructStats();
	return cs != nullptr && cs->id.toUtf8().compare(0, 7, "ScavBed") == 0;
}

/// freier Platz neben der Werkstatt fuer das wiederhergestellte Fahrzeug
bool spotNear(const STRUCTURE *s, uint32_t seed, Vector2i &out)
{
	for (int ring = 2; ring <= 4; ++ring)
	{
		for (int k = 0; k < 8; ++k)
		{
			const uint16_t dir = static_cast<uint16_t>(seed * 2654435761u + static_cast<unsigned>(k) * DEG(45));
			const int x = s->pos.x + iSinR(dir, ring * DIST_TILE), y = s->pos.y + iCosR(dir, ring * DIST_TILE);
			if (freeSpot(x, y)) { out = Vector2i(x, y); return true; }
		}
	}
	return false;
}

/// Wrack an der Werkstatt abliefern: daraus wird wieder ein Fahrzeug fuer den Spieler, der es geborgen hat
bool restoreWreck(const Tow &t, const DROID *truck)
{
	const STRUCTURE *fac = nearestFacility(t.player, truck->pos.xy());
	if (fac == nullptr) { return false; }
	DROID_TEMPLATE templ;
	templ.name = WzString::fromUtf8("Salvaged vehicle");
	for (int c = 0; c < DROID_MAXCOMP; ++c) { templ.asParts[c] = static_cast<uint16_t>(t.info.parts[c]); }
	templ.numWeaps = static_cast<int8_t>(std::min<unsigned>(t.info.numWeaps, MAX_WEAPONS));
	for (int i = 0; i < templ.numWeaps; ++i) { templ.asWeaps[i] = t.info.weaps[i]; }
	templ.droidType = static_cast<DROID_TYPE>(t.info.droidType);
	templ.modSlots = t.info.slots;   // (23.11. 02:16) Turm-Belegung wie vorher
	if (templ.asParts[COMP_BODY] >= asBodyStats.size() || templ.asParts[COMP_PROPULSION] >= asPropulsionStats.size()) { return false; }
	Vector2i p;
	if (!spotNear(fac, truck->id, p)) { p = Vector2i(fac->pos.x + DIST_TILE * 2, fac->pos.y + DIST_TILE * 2); }
	DROID *nd = reallyBuildDroid(gameWorld, &templ, Position(p.x, p.y, 0), t.player, false, truck->rot);
	if (nd == nullptr) { return false; }
	addDroid(nd, gameWorld.objects.droids);
	nd->body = std::max<unsigned>(1, nd->originalBody / 4);   // stark beschaedigt - die Werkstatt setzt es instand
	orderDroid(nd, DORDER_RTR, ModeImmediate);
	if (t.player == selectedPlayer)
	{
		addConsoleMessage(_("Salvaged wreck restored at the repair facility"), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
	}
	return true;
}
} // namespace

bool isTowTruck(const DROID *psDroid)
{
	return towTruck(psDroid);
}

bool isTowable(const FEATURE *psFeature)
{
	modwreck::WreckInfo info;
	return modwreck::wreckInfo(psFeature, info);
}

bool isWreckClearer(const DROID *psDroid)
{
	return psDroid != nullptr && modbuild::isExcavator(psDroid);
}

bool isClearableWreck(const FEATURE *psFeature)
{
	return psFeature != nullptr && !psFeature->died && modwreck::isWreckStats(psFeature->psStats) && modwreck::landed(psFeature);
}

std::vector<std::pair<uint32_t, modwreck::WreckInfo>> saveTows()
{
	std::vector<std::pair<uint32_t, modwreck::WreckInfo>> out;
	for (const auto &kv : s_tow) { out.emplace_back(kv.first, kv.second.info); }
	return out;
}

namespace
{
std::map<uint32_t, unsigned> s_loadedTowNext;   // (30.11.) aus loadFull, fuer loadTows (laeuft danach)
}

void loadTows(const std::vector<std::pair<uint32_t, modwreck::WreckInfo>> &tows)
{
	for (const auto &t : tows)
	{
		for (unsigned p = 0; p < MAX_PLAYERS; ++p)
		{
			DROID *d = IdToDroid(gameWorld.objects, t.first, p);
			if (d == nullptr || d->died) { continue; }
			Tow tw;
			tw.player = static_cast<uint8_t>(p);
			tw.info = t.second;
			const auto nx = s_loadedTowNext.find(d->id);
			tw.nextOrder = nx != s_loadedTowNext.end() ? nx->second : gameTime + 2000;
			s_tow[d->id] = tw;
			break;
		}
	}
	s_loadedTowNext.clear();
}

// (30.11.) Spielstand: abgeschossene Tuerme (liegende Teile, wartende Fahrzeuge, Traeger). Frueher fehlte das - nach dem Laden galt
// jedes Fahrzeug ohne Turm als "Teil bereit": bei voller Gesundheit bekam es Turm und Laufwerk sofort zurueck.
void saveFull(std::vector<int64_t> &out)
{
	auto put = [&out](int tag, int64_t id, int64_t v) { out.push_back(tag); out.push_back(id); out.push_back(v); };
	for (const auto &kv : s_parts)
	{
		const Part &p = kv.second;
		if (p.feature == nullptr || p.feature->died) { continue; }
		put(10, kv.first, p.ownerId); put(11, kv.first, p.ownerPlayer); put(12, kv.first, p.weapon); put(13, kv.first, p.helperId); put(14, kv.first, p.helperRetry);
	}
	for (const auto &kv : s_wait)
	{
		const Wait &w = kv.second;
		put(20, kv.first, w.player); put(21, kv.first, w.weapon); put(22, kv.first, w.since); put(23, kv.first, w.ready ? 1 : 0); put(24, kv.first, w.nextRtr);
	}
	for (const auto &kv : s_carry)
	{
		const Carry &c = kv.second;
		put(30, kv.first, c.player); put(31, kv.first, c.ownerId); put(32, kv.first, c.ownerPlayer); put(33, kv.first, c.weapon);
	}
	for (const auto &kv : s_tow) { put(40, kv.first, kv.second.nextOrder); }
}

void loadFull(const std::vector<int64_t> &in)
{
	s_parts.clear();
	s_wait.clear();
	s_carry.clear();
	s_loadedTowNext.clear();
	for (size_t i = 0; i + 3 <= in.size(); i += 3)
	{
		const int64_t tag = in[i], v = in[i + 2];
		const uint32_t id = static_cast<uint32_t>(in[i + 1]);
		const unsigned u = static_cast<unsigned>(std::max<int64_t>(0, v));
		const uint8_t pl = static_cast<uint8_t>(std::min<unsigned>(u, MAX_PLAYERS - 1));
		if (tag >= 10 && tag <= 14)
		{
			Part &p = s_parts[id];
			switch (tag)
			{
			case 10: p.ownerId = u; break;
			case 11: p.ownerPlayer = pl; break;
			case 12: p.weapon = u; break;
			case 13: p.helperId = u; break;
			case 14: p.helperRetry = u; break;
			}
		}
		else if (tag >= 20 && tag <= 24)
		{
			Wait &w = s_wait[id];
			switch (tag)
			{
			case 20: w.player = pl; break;
			case 21: w.weapon = u; break;
			case 22: w.since = u; break;
			case 23: w.ready = v != 0; break;
			case 24: w.nextRtr = u; break;
			}
		}
		else if (tag >= 30 && tag <= 33)
		{
			Carry &c = s_carry[id];
			switch (tag)
			{
			case 30: c.player = pl; break;
			case 31: c.ownerId = u; break;
			case 32: c.ownerPlayer = pl; break;
			case 33: c.weapon = u; break;
			}
		}
		else if (tag == 40) { s_loadedTowNext[id] = u; }
	}
	// liegende Teile: das Feature muss noch da sein (sonst wie ein unbekanntes Teil)
	for (auto it = s_parts.begin(); it != s_parts.end();)
	{
		FEATURE *f = IdToFeature(gameWorld.objects, it->first, 0);
		if (f == nullptr || f->died) { it = s_parts.erase(it); continue; }
		it->second.feature = f;
		++it;
	}
}

bool carrying(const DROID *psDroid)
{
	return psDroid != nullptr && (s_carry.count(psDroid->id) != 0 || s_tow.count(psDroid->id) != 0);
}

const void *towedWreckStats(const DROID *psDroid)
{
	if (psDroid == nullptr) { return nullptr; }
	auto it = s_tow.find(psDroid->id);
	return it == s_tow.end() ? nullptr : static_cast<const void *>(it->second.info.stats);
}

void onTurretLost(DROID *d, unsigned weaponStat)
{
	if (d == nullptr || d->died) { return; }
	Wait w;
	w.player = static_cast<uint8_t>(d->player);
	w.weapon = weaponStat;
	w.since = gameTime;
	w.nextRtr = gameTime;
	s_wait[d->id] = w;

	// Teil faellt neben das Fahrzeug
	FEATURE_STATS *fs = partStats();
	if (fs != nullptr)
	{
		const uint16_t baseDir = static_cast<uint16_t>((d->id * 40503u + gameTime * 7u) & 0xffffu);
		for (int k = 0; k < 6; ++k)
		{
			const uint16_t dir = static_cast<uint16_t>(baseDir + k * DEG(60));
			const int dist = DIST_TILE + static_cast<int>(d->id % 48u);
			const int x = d->pos.x + iSinR(dir, dist), y = d->pos.y + iCosR(dir, dist);
			if (!freeSpot(x, y)) { continue; }
			FEATURE *f = buildFeature(gameWorld, fs, static_cast<UDWORD>(x), static_cast<UDWORD>(y), false);
			if (f == nullptr) { continue; }
			f->rot.direction = dir;
			Part p;
			p.feature = f;
			p.ownerId = d->id;
			p.ownerPlayer = static_cast<uint8_t>(d->player);
			p.weapon = weaponStat;
			s_parts[f->id] = p;
			break;
		}
	}
	// ohne Waffe sofort in die Werkstatt
	if (nearestFacility(d->player, d->pos.xy()) != nullptr)
	{
		orderDroid(d, DORDER_RTR, ModeImmediate);
	}
}

bool partReady(const DROID *d)
{
	auto it = s_wait.find(d->id);
	return it == s_wait.end() || it->second.ready;
}

void onRestored(const DROID *d)
{
	s_wait.erase(d->id);
}

void onFeatureRemoved(const FEATURE *f)
{
	s_parts.erase(f->id);
}

bool blocksPickup(const FEATURE *f, const DROID *d)
{
	if (f == nullptr || d == nullptr || f->psStats != partStats()) { return false; }
	auto it = s_parts.find(f->id);
	if (it == s_parts.end()) { return false; }
	const bool friendly = d->player == it->second.ownerPlayer || (d->player < MAX_PLAYERS && it->second.ownerPlayer < MAX_PLAYERS && aiCheckAlliances(d->player, it->second.ownerPlayer));
	return friendly && !support(d);
}

bool onPickup(FEATURE *f, DROID *d)
{
	if (f == nullptr || d == nullptr || f->psStats != partStats()) { return false; }
	auto it = s_parts.find(f->id);
	if (it == s_parts.end()) { return false; }   // unbekanntes Teil (z. B. nach dem Laden): Schrott wie ein Oelfass
	const Part p = it->second;
	s_parts.erase(it);
	const bool friendly = d->player == p.ownerPlayer || (d->player < MAX_PLAYERS && p.ownerPlayer < MAX_PLAYERS && aiCheckAlliances(d->player, p.ownerPlayer));
	if (!friendly)
	{
		return false;   // Gegner: verschrottet (normales Oelfass-Verhalten = Energie)
	}
	Carry c;
	c.player = static_cast<uint8_t>(d->player);
	c.ownerId = p.ownerId;
	c.ownerPlayer = p.ownerPlayer;
	c.weapon = p.weapon;
	s_carry[d->id] = c;
	if (support(d) || !isHumanPlayer(d->player))
	{
		const DROID *owner = IdToDroid(gameWorld.objects, p.ownerId, p.ownerPlayer);
		sendToFacility(d, p.ownerPlayer, owner ? owner->pos.xy() : d->pos.xy());
	}
	return true;
}

void tick()
{
	if (!modclock::every(TICK_MS, 200)) { return; }

	// Traeger: an der Werkstatt angekommen -> Teil abgeliefert
	for (auto it = s_carry.begin(); it != s_carry.end();)
	{
		DROID *c = IdToDroid(gameWorld.objects, it->first, it->second.player);
		if (c == nullptr || c->died) { it = s_carry.erase(it); continue; }   // Teil verloren -> Ersatzteil nach Wartezeit
		if (nearFacility(it->second.ownerPlayer, c->pos.xy()))
		{
			auto w = s_wait.find(it->second.ownerId);
			if (w != s_wait.end()) { w->second.ready = true; }
			it = s_carry.erase(it);
			continue;
		}
		++it;
	}

	// (17.11.) Abschlepp-Lkw: Wrack aufladen, wenn der Lkw mit dem Befehl "Bergen" nah genug dran ist
	for (unsigned pl = 0; pl < MAX_PLAYERS; ++pl)
	{
		for (DROID *d : gameWorld.objects.droids[pl])
		{
			if (d->died || d->order.type != DORDER_RECOVER || d->order.psObj == nullptr || d->order.psObj->type != OBJ_FEATURE) { continue; }
			if (!towTruck(d) || s_tow.count(d->id) != 0 || modcrates::crates(d) > 0) { continue; }
			FEATURE *f = static_cast<FEATURE *>(d->order.psObj);
			if (f->died || dist2(d->pos.xy(), f->pos.xy()) > static_cast<int64_t>(TOW_REACH) * TOW_REACH) { continue; }
			Tow t;
			t.player = static_cast<uint8_t>(d->player);
			if (!modwreck::takeWreck(f, gameWorld, t.info)) { continue; }   // entfernt das Feature (Befehl endet von selbst)
			t.nextOrder = gameTime + 8000;
			s_tow[d->id] = t;
			sendToFacility(d, d->player, d->pos.xy());
		}
	}
	// (Wunsch 27.11.) Bagger mit dem Befehl "Bergen" am Wrack: wegraeumen (Staub), Kachel frei, Schrott als Energie
	for (unsigned pl = 0; pl < MAX_PLAYERS; ++pl)
	{
		for (DROID *d : gameWorld.objects.droids[pl])
		{
			if (d->died || d->order.type != DORDER_RECOVER || d->order.psObj == nullptr || d->order.psObj->type != OBJ_FEATURE) { continue; }
			if (!isWreckClearer(d)) { continue; }
			FEATURE *f = static_cast<FEATURE *>(d->order.psObj);
			if (!isClearableWreck(f) || dist2(d->pos.xy(), f->pos.xy()) > static_cast<int64_t>(TOW_REACH) * TOW_REACH) { continue; }
			Vector3i at(f->pos.x, f->pos.z + 8, f->pos.y);
			const int scrap = modwreck::clearWreck(f, gameWorld);
			if (scrap < 0) { continue; }
			for (int k = 0; k < 3; ++k)
			{
				Vector3i p(at.x + (k - 1) * 18, at.y, at.z + ((k * 7) % 3 - 1) * 14);
				addEffect(&p, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING_HIGH, false, nullptr, 0, gameTime - deltaGameTime + 1);
			}
			const int power = modtempo::income(scrap * modoil::INCOME_MULT);   // (24.11. 15:19) alle Einnahmen x3, (01.12.) Gefechts-Tempo
			addPower(static_cast<int>(pl), power);
			modoil::noteIncome(static_cast<int>(pl), modoil::INC_SALVAGE, power);
			if (pl == selectedPlayer)
			{
				char msg[120];
				snprintf(msg, sizeof(msg), _("Wreck cleared: +%d power from scrap"), power);
				addConsoleMessage(msg, DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
			}
			orderDroid(d, DORDER_NONE, ModeImmediate);
		}
	}
	for (auto it = s_tow.begin(); it != s_tow.end();)
	{
		DROID *d = IdToDroid(gameWorld.objects, it->first, it->second.player);
		if (d == nullptr || d->died) { it = s_tow.erase(it); continue; }   // Lkw zerstoert: Wrack verloren
		if (nearFacility(it->second.player, d->pos.xy()))
		{
			if (restoreWreck(it->second, d)) { it = s_tow.erase(it); continue; }
		}
		else if (d->order.type == DORDER_NONE && gameTime >= it->second.nextOrder && !modcontrol::manual(d))
		{
			sendToFacility(d, d->player, d->pos.xy());   // steht herum: weiter zur Werkstatt
			it->second.nextOrder = gameTime + 8000;
		}
		++it;
	}

	// wartende Fahrzeuge
	for (auto it = s_wait.begin(); it != s_wait.end();)
	{
		Wait &w = it->second;
		DROID *d = IdToDroid(gameWorld.objects, it->first, w.player);
		if (d == nullptr || d->died) { it = s_wait.erase(it); continue; }
		if (!w.ready)
		{
			const bool atFac = nearFacility(w.player, d->pos.xy());
			if (atFac && gameTime - w.since >= SPARE_MS)
			{
				w.ready = true;   // Werkstatt hat ein Ersatzteil gebaut
			}
			else if (!atFac && d->order.type == DORDER_NONE && gameTime >= w.nextRtr && !modcontrol::manual(d) && nearestFacility(w.player, d->pos.xy()) != nullptr)
			{
				orderDroid(d, DORDER_RTR, ModeImmediate);   // steht untaetig herum: zurueck in die Werkstatt
				w.nextRtr = gameTime + 8000;
			}
		}
		++it;
	}

	// liegende Teile: ein freies Bau-/Reparaturfahrzeug des Besitzers in der Naehe holt sie
	for (auto &kv : s_parts)
	{
		Part &p = kv.second;
		if (p.feature == nullptr || p.feature->died) { continue; }
		if (p.helperId != 0)
		{
			DROID *h = IdToDroid(gameWorld.objects, p.helperId, p.ownerPlayer);
			if (h != nullptr && !h->died && h->order.type == DORDER_RECOVER) { continue; }
			p.helperId = 0;
			p.helperRetry = gameTime + 6000;
		}
		if (gameTime < p.helperRetry) { continue; }
		DROID *best = nullptr;
		int64_t bestD = 0;
		for (BASE_OBJECT *o : gridStartIterate(p.feature->pos.x, p.feature->pos.y, HELPER_RANGE))
		{
			if (o->type != OBJ_DROID || o->died || o->player != p.ownerPlayer) { continue; }
			DROID *h = static_cast<DROID *>(o);
			if (!support(h) || h->order.type != DORDER_NONE || h->isVtol()) { continue; }
			if (s_carry.count(h->id) != 0) { continue; }
			const int64_t dd = dist2(h->pos.xy(), p.feature->pos.xy());
			if (best == nullptr || dd < bestD || (dd == bestD && h->id < best->id)) { best = h; bestD = dd; }
		}
		if (best != nullptr)
		{
			orderDroidObj(best, DORDER_RECOVER, p.feature, ModeImmediate);
			p.helperId = best->id;
		}
		else
		{
			p.helperRetry = gameTime + 3000;
		}
	}
}

void reset()
{
	s_parts.clear();
	s_wait.clear();
	s_carry.clear();
	s_tow.clear();
	s_statsBase = nullptr;
	s_partStats = nullptr;
}

void recoverWithSelection(const std::vector<DROID *> &units)
{
	std::vector<FEATURE *> free;
	for (auto &kv : s_parts)
	{
		if (kv.second.feature != nullptr && !kv.second.feature->died) { free.push_back(kv.second.feature); }
	}
	for (DROID *d : units)
	{
		if (d == nullptr || d->died || d->isVtol() || !support(d)) { continue; }
		FEATURE *best = nullptr;
		int64_t bestD = 0;
		for (FEATURE *f : free)
		{
			auto it = s_parts.find(f->id);
			if (it == s_parts.end()) { continue; }
			const bool friendly = d->player == it->second.ownerPlayer || (d->player < MAX_PLAYERS && it->second.ownerPlayer < MAX_PLAYERS && aiCheckAlliances(d->player, it->second.ownerPlayer));
			if (!friendly) { continue; }
			const int64_t dd = dist2(d->pos.xy(), f->pos.xy());
			if (best == nullptr || dd < bestD) { best = f; bestD = dd; }
		}
		if (best == nullptr) { continue; }
		free.erase(std::remove(free.begin(), free.end(), best), free.end());
		sendDroidInfo(d, DroidOrder(DORDER_RECOVER, best), false, currentOrderSource());
	}
}

unsigned partWeapon(const FEATURE *f)
{
	if (f == nullptr) { return 0; }
	auto it = s_parts.find(f->id);
	return it == s_parts.end() ? 0 : it->second.weapon;
}

void repairEffects(const STRUCTURE *s, const DROID *target, int &pitchWobble, int &dirWobble)
{
	pitchWobble = 0;
	dirWobble = 0;
	if (s == nullptr || target == nullptr) { return; }
	if (dist2(s->pos.xy(), target->pos.xy()) > static_cast<int64_t>(DIST_TILE * 5 / 2) * (DIST_TILE * 5 / 2)) { return; }
	// Arm bewegt sich leicht (Anzeige)
	pitchWobble = iSinSR(static_cast<int32_t>(graphicsTime + s->id * 97u), 1100, DEG(7));
	dirWobble = iSinSR(static_cast<int32_t>(graphicsTime + s->id * 131u), 1700, DEG(9));
	if (!s->visibleForLocalDisplay()) { return; }
	static std::unordered_map<uint32_t, unsigned> s_nextSpark, s_nextZap;
	static int s_zap[3] = { -2, -2, -2 };
	unsigned &ns = s_nextSpark[s->id];
	if (graphicsTime >= ns)
	{
		ns = graphicsTime + 140 + static_cast<unsigned>(rand() % 160);
		// blaue Funken am Fahrzeug
		Vector3i p(target->pos.x + rand() % 50 - 25, target->pos.z + 18 + rand() % 22, target->pos.y + rand() % 50 - 25);
		addEffect(&p, EFFECT_EXPLOSION, EXPLOSION_TYPE_TESLA, false, nullptr, 0);
	}
	unsigned &nz = s_nextZap[s->id];
	if (graphicsTime >= nz)
	{
		nz = graphicsTime + 1100 + static_cast<unsigned>(rand() % 900);
		const int k = rand() % 3;
		if (s_zap[k] == -2)
		{
			char fn[32];
			snprintf(fn, sizeof(fn), "repair_zap_%d.ogg", k);
			s_zap[k] = audio_GetTrackID(fn);
		}
		if (s_zap[k] >= 0) { audio_PlayStaticTrack(target->pos.x, target->pos.y, s_zap[k]); }
	}
}
} // namespace modrecover
