// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54): Teppichbombardement fuer Flieger - siehe modcarpet.h
#include "modcarpet.h"
#include <algorithm>
#include <vector>
#include "lib/framework/frame.h"
#include "lib/framework/fixedpoint.h"
#include "lib/framework/math_ext.h"
#include "lib/framework/trig.h"
#include "lib/gamelib/gtime.h"
#include "lib/netplay/sync_debug.h"
#include "droid.h"
#include "droiddef.h"
#include "game_world.h"
#include "map.h"
#include "multiplay.h"
#include "order.h"
#include "orderdef.h"
#include "projectile.h"
#include "random.h"
#include "statsdef.h"

namespace modcarpet
{
namespace
{
int s_pendingPct = 100;
// Strecken in Original-Kacheln (DIST_TILE, auch im Viertel-Raster 128 Welteinheiten)
constexpr int STRIP_LEN = 12 * DIST_TILE;     // Laenge der Strecke
constexpr int STRIP_WIDTH = 4 * DIST_TILE;    // Breite
constexpr int LEAD = DIST_TILE;               // Zielpunkt knapp vor dem Flieger
// Gesamtschaden aller Teilladungen (Prozent der verbleibenden Ladungen). Im Test (11.12., Panzergruppe, Splash-Radius der Bombe
// 0,75 Kacheln) bekam jeder Panzer im Streifen ~3-4 Teilladungen ab. 350 %: je Einheit im Streifen etwa 1,5 ganze Bomben - in EINEM
// Anflug auf die ganze Gruppe (normal: 2 Bomben je Anflug auf ein Ziel). 140 % waren zu schwach (wie vom Nutzer erwartet).
constexpr int TOTAL_PCT = 350;

struct Slot
{
	int slot = 0;
	int total = 0;     // Teilladungen dieser Waffe
	int done = 0;
	int pct = 100;     // Schaden je Teilladung (Prozent eines normalen Schusses)
};
struct Stick
{
	uint32_t droidId = 0;
	int player = 0;
	uint32_t start = 0;
	uint32_t dur = 1;  // Abwurfdauer in ms
	int total = 0;     // Teilladungen aller Waffen
	int done = 0;
	int x0 = 0, y0 = 0;        // Anfang der Strecke (Lage des Fliegers beim Ausloesen)
	int dirX = 0, dirY = 0;    // Richtung der Strecke (Fixpunkt 1 << 16)
	std::vector<Slot> slots;
};
std::vector<Stick> s_sticks;

bool carpetWeapon(const DROID *psDroid, int slot)
{
	const WEAPON_STATS *st = psDroid->getWeaponStats(slot);
	return st != nullptr && st->vtolAttackRuns > 0;
}

/// Waffe leer melden (wie nach dem letzten normalen Anflug)
void emptyWeapon(DROID *psDroid, int slot)
{
	psDroid->asWeaps[slot].usedAmmo = getNumAttackRuns(psDroid, slot);
	psDroid->asWeaps[slot].ammo = 0;
}

/// Teilladung k von n: Zielpunkt auf der geraden Strecke (in Flugrichtung beim Ausloesen, knapp vor dem Flieger beginnend), seitlich
/// gestreut - so entsteht der lange, breite Streifen auch dann, wenn der Flieger waehrend des Abwurfs schon abdreht
void release(DROID *psDroid, const Stick &st, Slot &s, int k)
{
	WEAPON &w = psDroid->asWeaps[s.slot];
	const unsigned used = w.usedAmmo;   // proj_SendProjectile zaehlt jeden Schuss als Anflug - die Kette ist EIN Anflug
	const int along = LEAD + (st.total > 1 ? k * STRIP_LEN / (st.total - 1) : 0) + static_cast<int>(gameRand(DIST_TILE / 2)) - DIST_TILE / 4;
	const int side = static_cast<int>(gameRand(STRIP_WIDTH)) - STRIP_WIDTH / 2;
	Vector3i p(st.x0, st.y0, 0);
	p.x += static_cast<int>((static_cast<int64_t>(st.dirX) * along + static_cast<int64_t>(st.dirY) * side) >> 16);
	p.y += static_cast<int>((static_cast<int64_t>(st.dirY) * along - static_cast<int64_t>(st.dirX) * side) >> 16);
	p.x = std::clamp(p.x, 0, world_coord(gameWorld.map.width - 1));
	p.y = std::clamp(p.y, 0, world_coord(gameWorld.map.height - 1));
	p.z = map_Height(gameWorld.map, p.x, p.y);
	s_pendingPct = s.pct;
	proj_SendProjectileAngled(&w, psDroid, psDroid->player, p, nullptr, true, s.slot, 0, gameTime);
	s_pendingPct = 100;
	w.usedAmmo = used;
	w.lastFired = gameTime;
	++s.done;
}
}

bool supported(const DROID *psDroid)
{
	if (psDroid == nullptr || !psDroid->isVtol() || psDroid->isTransporter()) { return false; }
	for (unsigned i = 0; i < psDroid->numWeaps && i < MAX_WEAPONS; ++i)
	{
		if (carpetWeapon(psDroid, static_cast<int>(i))) { return true; }
	}
	return false;
}

bool active(const DROID *psDroid)
{
	return supported(psDroid) && secondaryGetState(psDroid, DSO_ARTILLERY) == DSS_ARTY_SET;
}

bool busy(const DROID *psDroid)
{
	if (psDroid == nullptr || s_sticks.empty()) { return false; }
	return std::any_of(s_sticks.begin(), s_sticks.end(), [&](const Stick &s) { return s.droidId == psDroid->id; });
}

int pendingDamagePct()
{
	return s_pendingPct;
}

void reset()
{
	s_sticks.clear();
	s_pendingPct = 100;
}

bool fire(WEAPON *psWeap, DROID *psDroid, const Vector3i &target, int weaponSlot, uint32_t fireTime)
{
	(void)psWeap; (void)weaponSlot; (void)fireTime;
	if (!active(psDroid)) { return false; }
	if (busy(psDroid)) { return true; }
	Stick st;
	st.droidId = psDroid->id;
	st.player = psDroid->player;
	st.start = gameTime;
	// alle Anflug-Waffen des Fliegers werfen in diesem einen Anflug alles ab
	for (unsigned i = 0; i < psDroid->numWeaps && i < MAX_WEAPONS; ++i)
	{
		const int slot = static_cast<int>(i);
		if (!carpetWeapon(psDroid, slot)) { continue; }
		const int left = static_cast<int>(getNumAttackRuns(psDroid, slot)) - static_cast<int>(psDroid->asWeaps[slot].usedAmmo);
		if (left <= 0) { continue; }
		Slot s;
		s.slot = slot;
		s.total = std::clamp(left * 8, 16, 48);   // wirklich viele: 8 je verbleibender Ladung
		s.pct = std::max(1, TOTAL_PCT * left / s.total);
		st.slots.push_back(s);
		st.total += s.total;
	}
	if (st.slots.empty()) { return false; }
	// gerade Strecke ueber das Ziel hinweg: Richtung zum Ziel (sonst Flugrichtung)
	st.x0 = psDroid->pos.x; st.y0 = psDroid->pos.y;
	const Vector2i toTarget(target.x - psDroid->pos.x, target.y - psDroid->pos.y);
	const uint16_t dir = iHypot(toTarget) > DIST_TILE / 2 ? iAtan2(toTarget) : psDroid->rot.direction;
	st.dirX = iSin(dir); st.dirY = iCos(dir);
	// Abwurfdauer = Streckenlaenge / Grundtempo des Fliegers (die Teilladungen fallen etwa unter ihm), 0,9 .. 2,5 s
	const int speed = std::max(1, static_cast<int>(psDroid->baseSpeed));
	st.dur = static_cast<uint32_t>(std::clamp(STRIP_LEN * 1000 / speed, 900, 2500));
	syncDebug("modcarpet: droid %u start n=%d dur=%u", st.droidId, st.total, st.dur);
	s_sticks.push_back(st);
	update();   // erste Teilladung sofort
	return true;
}

void update()
{
	for (size_t i = 0; i < s_sticks.size();)
	{
		Stick &st = s_sticks[i];
		DROID *psDroid = IdToDroid(gameWorld.objects, st.droidId, static_cast<UDWORD>(st.player));
		if (psDroid == nullptr || psDroid->died)
		{
			s_sticks.erase(s_sticks.begin() + static_cast<std::ptrdiff_t>(i));
			continue;
		}
		// faellig bis jetzt: gleichmaessig ueber die Abwurfdauer verteilt
		const uint32_t el = gameTime - st.start;
		const int due = el >= st.dur ? st.total : std::min(st.total, 1 + static_cast<int>(static_cast<int64_t>(st.total) * el / st.dur));
		while (st.done < due)
		{
			// reihum ueber die Waffen: die mit dem groessten verbleibenden Anteil zuerst
			Slot *best = nullptr;
			for (Slot &s : st.slots)
			{
				if (s.done >= s.total) { continue; }
				if (best == nullptr || static_cast<int64_t>(s.total - s.done) * best->total > static_cast<int64_t>(best->total - best->done) * s.total) { best = &s; }
			}
			if (best == nullptr) { st.done = st.total; break; }
			release(psDroid, st, *best, st.done);
			++st.done;
		}
		if (st.done >= st.total)
		{
			for (const Slot &s : st.slots) { emptyWeapon(psDroid, s.slot); }
			syncDebug("modcarpet: droid %u done", st.droidId);
			s_sticks.erase(s_sticks.begin() + static_cast<std::ptrdiff_t>(i));
			continue;
		}
		++i;
	}
}
}
