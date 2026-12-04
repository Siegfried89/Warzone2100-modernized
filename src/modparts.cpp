// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Teile-Schaden (siehe modparts.h)

#include "modparts.h"

#include "lib/framework/frame.h"
#include "lib/framework/vector.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/ivisdef.h"

#include "action.h"
#include "droid.h"
#include "effects.h"
#include "game_world.h"
#include "map.h"
#include "modarty.h"
#include "modcombot.h"
#include "modrecover.h"
#include "modvoice.h"
#include "move.h"
#include "objmem.h"
#include "order.h"
#include "projectile.h"
#include "random.h"
#include "stats.h"

#include <algorithm>
#include <cstdlib>
#include <unordered_map>
#include <vector>

#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/gtx/transform.hpp>   // glm::rotate/translate ohne Matrix-Argument

namespace modparts
{
namespace
{
constexpr unsigned TICK_MS = 250;
constexpr int TURRET_PERCENT = 12;      // Lebenspunkte des Turms in Prozent der Rumpf-Lebenspunkte
constexpr int TRACK_PERCENT = 14;       // Lebenspunkte des Laufwerks
constexpr int MIN_PART_HP = 30;

struct State
{
	unsigned player = 0;
	int turretHp = 0, turretMax = 0;
	int trackHp = 0, trackMax = 0;
	unsigned lastBody = 0;
	bool turretGone = false, trackGone = false;
	bool turretPending = false, trackPending = false;
	uint32_t shooterId = 0;
	unsigned shooterPlayer = 0;
	unsigned savedStat[MAX_WEAPONS] = {};
	unsigned savedAmmo[MAX_WEAPONS] = {};
};

std::unordered_map<uint32_t, State> s_state;
unsigned s_nextTick = 0;
unsigned s_smokeRound = 0;

bool hasTurret(const DROID *d)
{
	return d->numWeaps > 0 && d->asWeaps[0].nStat > 0;
}

State &stateOf(const DROID *d)
{
	auto it = s_state.find(d->id);
	if (it != s_state.end()) { return it->second; }
	State s;
	s.player = d->player;
	s.turretMax = std::max(MIN_PART_HP, static_cast<int>(d->originalBody) * TURRET_PERCENT / 100);
	s.trackMax = std::max(MIN_PART_HP, static_cast<int>(d->originalBody) * TRACK_PERCENT / 100);
	s.turretHp = s.turretMax;
	s.trackHp = s.trackMax;
	s.lastBody = d->body;
	return s_state.emplace(d->id, s).first->second;
}

bool visibleAt(int x, int y)
{
	if (!worldOnMap(gameWorld.map, x, y)) { return false; }
	MAPTILE *t = mapTile(gameWorld.map, map_coord(x), map_coord(y));
	return t != nullptr && TEST_TILE_VISIBLE_TO_SELECTEDPLAYER(t);
}

/// ein Truemmerstueck (Halterung oder Waffe) fliegt hoch, dreht sich, zieht eine Rauchspur und explodiert beim Aufprall
void launchPiece(const iIMDBaseShape *base, const Vector3i &pos)
{
	if (base == nullptr) { return; }
	Vector3f vel(static_cast<float>(rand() % 520 - 260), 0.f, static_cast<float>(rand() % 520 - 260));
	addEffect(&pos, EFFECT_GRAVITON, GRAVITON_TYPE_TURRET, true, base->displayModel(), 0, graphicsTime, nullptr, &vel);
}

void loseTurret(DROID *d, State &s, GameWorld &world)
{
	for (unsigned i = 0; i < MAX_WEAPONS; ++i)
	{
		s.savedStat[i] = d->asWeaps[i].nStat;
		s.savedAmmo[i] = d->asWeaps[i].ammo;
	}
	const unsigned firstStat = d->asWeaps[0].nStat;
	const bool show = visibleAt(d->pos.x, d->pos.y);
	const Vector3i top(d->pos.x, d->pos.z + 45, d->pos.y);
	for (unsigned i = 0; i < d->numWeaps && i < MAX_WEAPONS; ++i)
	{
		const unsigned stat = d->asWeaps[i].nStat;
		if (stat == 0) { continue; }
		if (show && stat < asWeaponStats.size())
		{
			const WEAPON_STATS &ws = asWeaponStats[stat];
			launchPiece(ws.pMountGraphic, top);
			launchPiece(ws.pIMD, top);
		}
		d->asWeaps[i].nStat = 0;
		d->asWeaps[i].ammo = 0;
	}
	if (show)
	{
		addEffect(&top, EFFECT_EXPLOSION, EXPLOSION_TYPE_MEDIUM, false, nullptr, 0);
		for (int k = 0; k < 3; ++k)
		{
			const Vector3i p(top.x + rand() % 40 - 20, top.y + rand() % 30, top.z + rand() % 40 - 20);
			addEffect(&p, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING, false, nullptr, 0);
		}
	}
	if (d->action == DACTION_ATTACK || d->action == DACTION_MOVETOATTACK || d->action == DACTION_ROTATETOATTACK || d->action == DACTION_MOVEFIRE)
	{
		actionDroid(d, DACTION_NONE);
	}
	if (d->order.type == DORDER_ATTACK)
	{
		orderDroid(d, DORDER_STOP, ModeImmediate);
	}
	modrecover::onTurretLost(d, firstStat);   // MOD (16.11.): Turm liegt am Boden, Fahrzeug faehrt in die Werkstatt
	// der Schuetze jubelt
	if (s.shooterId != 0)
	{
		const DROID *shooter = IdToDroid(world.objects, s.shooterId, s.shooterPlayer);
		if (shooter != nullptr && !shooter->died) { modvoice::onPartShot(shooter); }
	}
}

void loseTracks(DROID *d)
{
	orderDroid(d, DORDER_STOP, ModeImmediate);
	moveReallyStopDroid(d);
	if (visibleAt(d->pos.x, d->pos.y))
	{
		const Vector3i p(d->pos.x, d->pos.z + 20, d->pos.y);
		addEffect(&p, EFFECT_EXPLOSION, EXPLOSION_TYPE_SMALL, false, nullptr, 0);
		for (int k = 0; k < 2; ++k)
		{
			const Vector3i q(p.x + rand() % 60 - 30, p.y + rand() % 20, p.z + rand() % 60 - 30);
			addEffect(&q, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING, false, nullptr, 0);
		}
	}
}

void restore(DROID *d, State &s)
{
	if (s.turretGone)
	{
		for (unsigned i = 0; i < MAX_WEAPONS; ++i)
		{
			if (s.savedStat[i] != 0)
			{
				d->asWeaps[i].nStat = s.savedStat[i];
				d->asWeaps[i].ammo = s.savedAmmo[i];
			}
		}
		modarty::refresh(d);   // Artillerie-Modus: neu aufgesetzter Turm folgt dem eingestellten Modus
	}
}
} // namespace

bool applies(const DROID *d)
{
	if (d == nullptr || d->died) { return false; }
	if (d->droidType == DROID_PERSON || d->isCyborg() || d->isTransporter() || d->isVtol()) { return false; }
	if (modcombot::isModular(d)) { return false; }
	const PROPULSION_STATS *ps = d->getPropulsionStats();
	return ps != nullptr && !ps->alwaysFlying;
}

unsigned scaleDamage(const DROID *d, unsigned damage)
{
	if (s_state.empty() || d == nullptr) { return damage; }
	const auto it = s_state.find(d->id);
	if (it != s_state.end() && it->second.turretGone && it->second.trackGone) { return damage + damage / 2; }
	return damage;
}

void onHit(DROID *d, int hpLost, const PROJECTILE *proj)
{
	if (proj == nullptr || hpLost <= 0 || !applies(d)) { return; }
	State &s = stateOf(d);
	const bool arty = proj->psWStats != nullptr && (proj->psWStats->movementModel == MM_INDIRECT || proj->psWStats->weaponSubClass == WSC_MORTARS
	                  || proj->psWStats->weaponSubClass == WSC_HOWITZERS);
	int wTurret = arty ? 40 : 26;
	int wTrack = arty ? 12 : 26;
	if (s.turretGone || s.turretPending || (!hasTurret(d))) { wTurret = 0; }
	if (s.trackGone || s.trackPending) { wTrack = 0; }
	const int roll = static_cast<int>(gameRand(100));
	if (roll < wTurret)
	{
		s.turretHp -= hpLost;
		if (s.turretHp <= 0) { s.turretHp = 0; s.turretPending = true; }
	}
	else if (roll < wTurret + wTrack)
	{
		s.trackHp -= hpLost;
		if (s.trackHp <= 0) { s.trackHp = 0; s.trackPending = true; }
	}
	s.lastBody = d->body;
	if (proj->psSource != nullptr && proj->psSource->type == OBJ_DROID)
	{
		s.shooterId = proj->psSource->id;
		s.shooterPlayer = proj->psSource->player;
	}
}

bool immobile(const DROID *d)
{
	if (s_state.empty() || d == nullptr) { return false; }
	const auto it = s_state.find(d->id);
	return it != s_state.end() && it->second.trackGone;
}

bool turretGone(const DROID *d)
{
	if (s_state.empty() || d == nullptr) { return false; }
	const auto it = s_state.find(d->id);
	return it != s_state.end() && it->second.turretGone;
}

bool slump(const DROID *d, glm::mat4 &out)
{
	if (s_state.empty() || d == nullptr) { return false; }
	const auto it = s_state.find(d->id);
	if (it == s_state.end() || !it->second.trackGone) { return false; }
	const float side = (d->id & 1) ? 1.f : -1.f;
	out = glm::translate(glm::vec3(0.f, -4.f, 0.f))
	      * glm::rotate(glm::radians(side * 3.2f), glm::vec3(0.f, 0.f, 1.f))
	      * glm::rotate(glm::radians(1.6f), glm::vec3(1.f, 0.f, 0.f));
	return true;
}

void tick(GameWorld &world)
{
	if (gameTime < s_nextTick) { return; }
	s_nextTick = gameTime + TICK_MS;
	if (s_state.empty()) { return; }
	++s_smokeRound;
	// nach Kennung geordnet: die Reihenfolge einer unordered_map haengt davon ab, in welcher Reihenfolge eingetragen
	// wurde - nach dem Laden waere sie anders und die Folgen (Befehle, Bergung) liefen in anderer Reihenfolge ab
	std::vector<uint32_t> ids;
	ids.reserve(s_state.size());
	for (const auto &kv : s_state) { ids.push_back(kv.first); }
	std::sort(ids.begin(), ids.end());
	for (const uint32_t id : ids)
	{
		const auto it = s_state.find(id);
		if (it == s_state.end()) { continue; }
		State &s = it->second;
		DROID *d = IdToDroid(world.objects, it->first, s.player);
		if (d == nullptr || d->died) { s_state.erase(it); continue; }
		if (s.turretPending)
		{
			s.turretPending = false;
			s.turretGone = true;
			loseTurret(d, s, world);
		}
		if (s.trackPending)
		{
			s.trackPending = false;
			s.trackGone = true;
			loseTracks(d);
		}
		// Heilung: die Teile heilen mit dem Rumpf mit, zerstoerte Teile kommen erst bei voller Gesundheit zurueck
		if (d->body > s.lastBody && d->originalBody > 0)
		{
			const int delta = static_cast<int>(d->body - s.lastBody);
			if (!s.turretGone) { s.turretHp = std::min(s.turretMax, s.turretHp + delta * s.turretMax / static_cast<int>(d->originalBody)); }
			if (!s.trackGone) { s.trackHp = std::min(s.trackMax, s.trackHp + delta * s.trackMax / static_cast<int>(d->originalBody)); }
		}
		s.lastBody = d->body;
		if (d->body >= d->originalBody)
		{
			if (!s.turretGone || modrecover::partReady(d))
			{
				restore(d, s);
				modrecover::onRestored(d);
				s_state.erase(it);
				continue;
			}
			// MOD (16.11.): Rumpf heil, aber der Turm kommt erst mit dem geborgenen Teil (bzw. dem Ersatzteil der Werkstatt) zurueck
		}
		if (s.trackGone)
		{
			// bleibt stehen, auch wenn sich noch etwas bewegt (Rutschen, alte Wegpunkte)
			if (d->sMove.Status != MOVEINACTIVE && d->sMove.Status != MOVEHOVER)
			{
				moveReallyStopDroid(d);
			}
			// qualmt (nur Anzeige); mit zerstoertem Turm zusaetzlich dichter
			if (visibleAt(d->pos.x, d->pos.y) && ((s_smokeRound + d->id) % (s.turretGone ? 5u : 8u)) == 0)   // (04.12.) seltener
			{
				const Vector3i p(d->pos.x + rand() % 50 - 25, d->pos.z + 25, d->pos.y + rand() % 50 - 25);
				addEffect(&p, EFFECT_SMOKE, s.turretGone ? SMOKE_TYPE_BILLOW : SMOKE_TYPE_DRIFTING, false, nullptr, 0);
			}
		}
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
	put(2, 0, s_smokeRound);
	std::vector<uint32_t> ids;
	for (const auto &kv : s_state) { ids.push_back(kv.first); }
	std::sort(ids.begin(), ids.end());
	for (const uint32_t id : ids)
	{
		const State &s = s_state.at(id);
		put(10, id, s.player);
		put(11, id, s.turretHp); put(12, id, s.turretMax);
		put(13, id, s.trackHp); put(14, id, s.trackMax);
		put(15, id, s.lastBody);
		put(16, id, (s.turretGone ? 1 : 0) | (s.trackGone ? 2 : 0) | (s.turretPending ? 4 : 0) | (s.trackPending ? 8 : 0));
		put(17, id, s.shooterId); put(18, id, s.shooterPlayer);
		for (unsigned i = 0; i < MAX_WEAPONS; ++i)
		{
			if (s.savedStat[i] != 0) { put(20 + static_cast<int>(i), id, s.savedStat[i]); }
			if (s.savedAmmo[i] != 0) { put(40 + static_cast<int>(i), id, s.savedAmmo[i]); }
		}
	}
}

void loadFull(const std::vector<int64_t> &in)
{
	for (size_t i = 0; i + 3 <= in.size(); i += 3)
	{
		const int64_t tag = in[i], v = in[i + 2];
		const uint32_t id = static_cast<uint32_t>(in[i + 1]);
		const unsigned u = static_cast<unsigned>(std::max<int64_t>(0, v));
		if (tag == 1) { s_nextTick = u; continue; }
		if (tag == 2) { s_smokeRound = u; continue; }
		if (tag < 10) { continue; }
		State &s = s_state[id];
		switch (tag)
		{
		case 10: s.player = std::min<unsigned>(u, MAX_PLAYERS - 1); break;
		case 11: s.turretHp = static_cast<int>(v); break;
		case 12: s.turretMax = static_cast<int>(v); break;
		case 13: s.trackHp = static_cast<int>(v); break;
		case 14: s.trackMax = static_cast<int>(v); break;
		case 15: s.lastBody = u; break;
		case 16: s.turretGone = (v & 1) != 0; s.trackGone = (v & 2) != 0; s.turretPending = (v & 4) != 0; s.trackPending = (v & 8) != 0; break;
		case 17: s.shooterId = u; break;
		case 18: s.shooterPlayer = std::min<unsigned>(u, MAX_PLAYERS - 1); break;
		default:
			if (tag >= 20 && tag < 20 + static_cast<int64_t>(MAX_WEAPONS)) { s.savedStat[tag - 20] = u; }
			else if (tag >= 40 && tag < 40 + static_cast<int64_t>(MAX_WEAPONS)) { s.savedAmmo[tag - 40] = u; }
			break;
		}
	}
}
}
