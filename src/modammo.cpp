// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Munition - siehe modammo.h
#include "modcontrol.h"
#include "modammo.h"
#include "modcrates.h"

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "droid.h"
#include "game_world.h"
#include "map.h"
#include "modcombot.h"
#include "multiplay.h"
#include "order.h"
#include "statsdef.h"
#include "stats.h"
#include "structure.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>
#include <vector>

namespace modammo
{
namespace
{
constexpr int SEGMENTS = 10;   // (16.11. 19:28) Abschnitte halb so lang (wie alle Balken)
constexpr unsigned TICK_MS = 500;
constexpr int SUPPLY_RADIUS = 5 * DIST_TILE;
constexpr int DEPOT_RADIUS = 6 * DIST_TILE;
constexpr unsigned RESUPPLY_TIMEOUT_MS = 300000;   // nach 5 Minuten ohne Erfolg gibt die Einheit die Fahrt auf

struct State
{
	int left = -1;    // verbleibende Schuesse; -1 = noch nicht angelegt (voll)
	// Selbstversorgung: leere Einheiten fahren von selbst zum naechsten Munitionsdepot und danach zurueck an die Stelle, wo ihnen die Munition ausging
	bool resupply = false;
	int originX = 0, originY = 0, goalX = 0, goalY = 0;
	unsigned since = 0, nextAllowed = 0;
};

std::unordered_map<uint32_t, State> s_state;
unsigned s_nextTick = 0;

int capacityOf(const WEAPON_STATS *ws)
{
	if (ws == nullptr) { return 0; }
	switch (ws->weaponSubClass)
	{
	case WSC_MGUN: return 220;
	case WSC_CANNON: return 40;
	case WSC_MORTARS: return 28;
	case WSC_ROCKET: return 24;
	case WSC_MISSILE: return 12;
	case WSC_HOWITZERS: return 18;
	case WSC_SLOWROCKET:
	case WSC_SLOWMISSILE: return 10;
	case WSC_FLAME: return 120;
	case WSC_AAGUN: return 120;
	case WSC_BOMB: return 4;
	default: return 0;
	}
}

int capacity(const DROID *d)
{
	if (d == nullptr || d->numWeaps == 0 || d->asWeaps[0].nStat == 0) { return 0; }
	return capacityOf(d->getWeaponStats(0));
}

/// Nachschub-Rate einer Quelle: Anteil des Vorrats je Sekunde (0 = keine Munitionsquelle)
float rateOf(const STRUCTURE *s)
{
	if (s == nullptr || s->died || s->status != SS_BUILT || s->pStructureType == nullptr) { return 0.f; }
	const std::string id = s->pStructureType->id.toUtf8();
	if (id.find("AmmoDepot") != std::string::npos) { return 1.f / 5.f; }
	if (id.find("AmmoBox") != std::string::npos) { return 1.f / 8.f; }
	if (id.find("Outpost") != std::string::npos) { return 1.f / 25.f; }
	switch (s->pStructureType->type)
	{
	case REF_FACTORY:
	case REF_CYBORG_FACTORY:
	case REF_VTOL_FACTORY:
	case REF_HQ:
	case REF_REPAIR_FACILITY:
		return 1.f / 25.f;
	default:
		return 0.f;
	}
}

int radiusOf(const STRUCTURE *s)
{
	return s->pStructureType->id.toUtf8().find("AmmoDepot") != std::string::npos ? DEPOT_RADIUS : SUPPLY_RADIUS;
}

/// Nachschub-Rate der naechsten Quelle (0 = keine Quelle in der Naehe); src = die liefernde Quelle
float supplyRate(const DROID *d, const STRUCTURE **src = nullptr)
{
	float best = 0.f;
	for (const STRUCTURE *s : gameWorld.objects.structures[d->player])
	{
		const float rate = rateOf(s);
		if (rate <= 0.f || !modcrates::hasStock(s)) { continue; }   // MOD: leere Depots/Kisten/Haufen liefern nichts
		const int dx = s->pos.x - d->pos.x, dy = s->pos.y - d->pos.y, r = radiusOf(s);
		if (dx * dx + dy * dy > r * r) { continue; }
		if (rate > best) { best = rate; if (src) { *src = s; } }
	}
	return best;
}

/// naechste Munitionsquelle (Depots und Kisten gelten als naeher als gleich weit entfernte Fabriken: Entfernung / Rate-Gewicht)
const STRUCTURE *nearestSource(const DROID *d)
{
	const STRUCTURE *best = nullptr;
	float bestScore = 1e30f;
	for (const STRUCTURE *s : gameWorld.objects.structures[d->player])
	{
		const float rate = rateOf(s);
		if (rate <= 0.f || !modcrates::hasStock(s)) { continue; }   // MOD: leere Depots/Kisten/Haufen liefern nichts
		const float dx = static_cast<float>(s->pos.x - d->pos.x), dy = static_cast<float>(s->pos.y - d->pos.y);
		const float score = std::sqrt(dx * dx + dy * dy) * (rate >= 0.1f ? 0.7f : 1.f);
		if (score < bestScore) { bestScore = score; best = s; }
	}
	return best;
}

bool mayAutoResupply(const DROID *d)
{
	if (d->isVtol() || d->isTransporter()) { return false; }
	switch (d->order.type)
	{
	case DORDER_RTR:
	case DORDER_RTB:
	case DORDER_RECYCLE:
	case DORDER_EMBARK:
	case DORDER_DISEMBARK:
	case DORDER_BUILD:
	case DORDER_LINEBUILD:
	case DORDER_FORTIFY:
		return false;
	default:
		return true;
	}
}
} // namespace

bool isSource(const STRUCTURE *s)
{
	return rateOf(s) > 0.f;
}

bool usesAmmo(const DROID *d)
{
	if (d == nullptr || d->died) { return false; }
	if (!isHumanPlayer(d->player)) { return false; }
	if (modcombot::isModular(d)) { return false; }
	return capacity(d) > 0;
}

int segments(const DROID *d)
{
	if (!usesAmmo(d)) { return -1; }
	const int cap = capacity(d);
	const auto it = s_state.find(d->id);
	const int left = (it == s_state.end() || it->second.left < 0) ? cap : std::min(it->second.left, cap);
	if (left <= 0) { return 0; }
	return std::min(SEGMENTS, (left * SEGMENTS + cap - 1) / cap);   // angefangene Abschnitte zaehlen voll
}

bool outOfAmmo(const DROID *d)
{
	// (Wunsch 20.11. 15:52 "Die Sache mit der Unendlich-Munition muessen wir abschalten vorerst. Ist die Munition verbraucht - ist sie
	// weg."): bisher feuerte eine leere Waffe 10-mal so langsam weiter (Salvenwaffen merkten davon kaum etwas) - jetzt feuert sie nicht mehr
	if (!usesAmmo(d)) { return false; }
	const auto it = s_state.find(d->id);
	return it != s_state.end() && it->second.left == 0;
}

void onShot(const DROID *d)
{
	if (!usesAmmo(d)) { return; }
	State &st = s_state[d->id];
	const int cap = capacity(d);
	if (st.left < 0) { st.left = cap; }
	if (st.left > 0) { st.left--; }
}

void tick(GameWorld &world)
{
	if (gameTime < s_nextTick) { return; }
	s_nextTick = gameTime + TICK_MS;
	if (s_state.empty()) { return; }
	std::unordered_map<uint32_t, bool> seen;
	for (unsigned p = 0; p < MAX_PLAYERS; p++)
	{
		if (!isHumanPlayer(p)) { continue; }
		for (const DROID *d : world.objects.droids[p])
		{
			if (d == nullptr || d->died) { continue; }
			const auto it = s_state.find(d->id);
			if (it == s_state.end()) { continue; }
			seen[d->id] = true;
			const int cap = capacity(d);
			if (cap <= 0) { continue; }
			State &st = it->second;
			int &left = st.left;
			// Selbstversorgung: Rueckfahrt an die Stelle, wo die Munition ausging, sobald wieder alles voll ist
			if (st.resupply)
			{
				const bool full = left < 0 || left >= cap;
				const bool timedOut = gameTime - st.since > RESUPPLY_TIMEOUT_MS;
				bool taken = d->order.type != DORDER_MOVE && d->order.type != DORDER_NONE;   // Spieler hat der Einheit etwas anderes befohlen
				if (d->order.type == DORDER_MOVE)
				{
					const int ox = d->order.pos.x - st.goalX, oy = d->order.pos.y - st.goalY;
					if (ox * ox + oy * oy > 2 * DIST_TILE * 2 * DIST_TILE) { taken = true; }    // anderes Marschziel
				}
				if (full || timedOut || taken)
				{
					st.resupply = false;
					if (taken || timedOut) { st.nextAllowed = gameTime + 30000; }
					else
					{
						const int dx = st.originX - d->pos.x, dy = st.originY - d->pos.y;
						if (dx * dx + dy * dy > 6 * DIST_TILE * 6 * DIST_TILE)
						{
							orderDroidLoc(const_cast<DROID *>(d), DORDER_SCOUT, st.originX, st.originY, ModeImmediate);
						}
					}
				}
			}
			else if (left == 0 && gameTime >= st.nextAllowed && mayAutoResupply(d) && !modcontrol::manual(d))
			{
				const STRUCTURE *src = nearestSource(d);
				if (src != nullptr)
				{
					const int dx = src->pos.x - d->pos.x, dy = src->pos.y - d->pos.y, r = radiusOf(src);
					if (dx * dx + dy * dy > r * r)
					{
						// Zielpunkt: 3 Felder vor dem Depot, auf der Seite der Einheit
						const float len = std::max(1.f, std::sqrt(static_cast<float>(dx) * dx + static_cast<float>(dy) * dy));
						st.goalX = src->pos.x - static_cast<int>(static_cast<float>(dx) / len * 3.f * DIST_TILE);
						st.goalY = src->pos.y - static_cast<int>(static_cast<float>(dy) / len * 3.f * DIST_TILE);
						st.originX = d->pos.x; st.originY = d->pos.y;
						st.since = gameTime;
						st.resupply = true;
						orderDroidLoc(const_cast<DROID *>(d), DORDER_MOVE, st.goalX, st.goalY, ModeImmediate);
					}
				}
			}
			if (left < 0) { continue; }
			if (left >= cap) { if (!st.resupply) { left = -1; } continue; }
			const STRUCTURE *src = nullptr;
			const float rate = supplyRate(d, &src);
			if (rate > 0.f)
			{
				const float add = rate * static_cast<float>(cap) * (static_cast<float>(TICK_MS) / 1000.f);
				const int before = left;
				left = std::min(cap, left + std::max(1, static_cast<int>(add + 0.5f)));
				// MOD (16.11.): abgeladene Kistenhaufen verbrauchen sich (Anteil einer vollen Ladung in Promille)
				if (src != nullptr && left > before)
				{
					modcrates::consume(src, (left - before) * 1000 / std::max(1, cap));
				}
			}
		}
	}
	for (auto it = s_state.begin(); it != s_state.end();)
	{
		it = seen.count(it->first) ? std::next(it) : s_state.erase(it);
	}
}

void reset()
{
	s_state.clear();
	s_nextTick = 0;
}

void saveFull(std::vector<int64_t> &out)
{
	auto put = [&out](int tag, int64_t id, int64_t v) { out.push_back(tag); out.push_back(id); out.push_back(v); };
	put(1, 0, s_nextTick);
	for (const auto &kv : s_state)
	{
		const State &st = kv.second;
		const int64_t id = kv.first;
		put(10, id, st.left); put(11, id, st.resupply ? 1 : 0); put(12, id, st.originX); put(13, id, st.originY);
		put(14, id, st.goalX); put(15, id, st.goalY); put(16, id, st.since); put(17, id, st.nextAllowed);
	}
}

void loadFull(const std::vector<int64_t> &in)
{
	for (size_t i = 0; i + 3 <= in.size(); i += 3)
	{
		const uint32_t id = static_cast<uint32_t>(in[i + 1]);
		const int64_t v = in[i + 2];
		switch (static_cast<int>(in[i]))
		{
		case 1: s_nextTick = static_cast<unsigned>(std::max<int64_t>(0, v)); break;
		case 10: s_state[id].left = static_cast<int>(std::clamp<int64_t>(v, -1, 1000000)); break;
		case 11: s_state[id].resupply = v != 0; break;
		case 12: s_state[id].originX = static_cast<int>(v); break;
		case 13: s_state[id].originY = static_cast<int>(v); break;
		case 14: s_state[id].goalX = static_cast<int>(v); break;
		case 15: s_state[id].goalY = static_cast<int>(v); break;
		case 16: s_state[id].since = static_cast<unsigned>(std::max<int64_t>(0, v)); break;
		case 17: s_state[id].nextAllowed = static_cast<unsigned>(std::max<int64_t>(0, v)); break;
		default: break;
		}
	}
}
}
