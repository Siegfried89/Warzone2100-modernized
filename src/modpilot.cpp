// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54): Pilot-Modus - siehe modpilot.h
#include "modpilot.h"

#include "lib/framework/frame.h"
#include "lib/framework/input.h"
#include "lib/framework/trig.h"
#include "lib/gamelib/gtime.h"
#include "ai.h"
#include "console.h"
#include "droid.h"
#include "game_world.h"
#include "map.h"
#include "modlayer.h"
#include "objmem.h"
#include "order.h"
#include "projectile.h"
#include "stats.h"
#include "warcam.h"

#include <algorithm>
#include <cmath>

namespace modpilot
{
namespace
{
uint32_t s_droid = 0;          // gesteuerte Einheit
float s_heading = 0.f;         // Sollrichtung (Bogenmass, WZ-Richtung wie rot.direction)
unsigned s_lastOrder = 0;      // letzter Fahrbefehl (Echtzeit)
unsigned s_lastFrame = 0;
bool s_moving = false;
bool s_active = false;
bool s_hinted = false;

DROID *pilotDroid()
{
	if (!getWarCamStatus() || selectedPlayer >= MAX_PLAYERS) { return nullptr; }
	DROID *d = getTrackingDroid();
	if (d == nullptr || d->died || d->player != selectedPlayer || !d->selected || d->isTransporter()) { return nullptr; }
	// genau eine Einheit gewaehlt (sonst steuert die Gruppe wie gewohnt)
	int n = 0;
	for (const DROID *o : gameWorld.objects.droids[selectedPlayer]) { if (o->selected && !o->died) { if (++n > 1) { return nullptr; } } }
	return d;
}

float headingOf(const DROID *d) { return static_cast<float>(d->rot.direction) * 6.2831853f / 65536.f; }

/// Punkt in Richtung h, dist Welt-Einheiten vor der Einheit (auf der Karte)
Vector2i ahead(const DROID *d, float h, int dist)
{
	// WZ-Richtung wie in move.cpp: x = sin, y = cos
	const float dx = std::sin(h), dy = std::cos(h);
	const int maxX = world_coord(gameWorld.map.width) - TILE_UNITS * 2, maxY = world_coord(gameWorld.map.height) - TILE_UNITS * 2;
	return Vector2i(std::clamp(d->pos.x + static_cast<int>(dx * dist), TILE_UNITS * 2, maxX), std::clamp(d->pos.y + static_cast<int>(dy * dist), TILE_UNITS * 2, maxY));
}

/// Ziel vor dem Bug: naechster sichtbarer Feind in Waffenreichweite, hoechstens 40 Grad neben der Flugrichtung
BASE_OBJECT *targetAhead(const DROID *d)
{
	if (d->numWeaps == 0) { return nullptr; }
	int range = 0;
	for (unsigned w = 0; w < d->numWeaps; ++w) { range = std::max(range, proj_GetLongRange(*d->getWeaponStats(static_cast<int>(w)), d->player)); }
	range = std::max(range, TILE_UNITS * 4);
	const float h = headingOf(d);
	const float fx = std::sin(h), fy = std::cos(h);
	BASE_OBJECT *best = nullptr;
	int64_t bestD = INT64_MAX;
	auto consider = [&](BASE_OBJECT *o) {
		if (o == nullptr || o->died || aiCheckAlliances(o->player, d->player) || !modlayer::canInteract(d, o)) { return; }
		if (o->visible[d->player] == 0) { return; }
		const int64_t dx = o->pos.x - d->pos.x, dy = o->pos.y - d->pos.y;
		const int64_t d2 = dx * dx + dy * dy;
		if (d2 > static_cast<int64_t>(range) * range || d2 >= bestD) { return; }
		const float len = std::sqrt(static_cast<float>(d2)) + 1.f;
		if ((static_cast<float>(dx) * fx + static_cast<float>(dy) * fy) / len < 0.766f) { return; }   // 40 Grad
		best = o; bestD = d2;
	};
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		if (p == d->player) { continue; }
		for (DROID *o : gameWorld.objects.droids[p]) { consider(o); }
		for (STRUCTURE *o : gameWorld.objects.structures[p]) { consider(o); }
	}
	return best;
}
}

bool active()
{
	return s_active;
}

void frame()
{
	DROID *d = pilotDroid();
	const unsigned now = realTime;
	const float dt = s_lastFrame == 0 ? 0.f : std::min(0.1f, static_cast<float>(now - s_lastFrame) / 1000.f);
	s_lastFrame = now;
	if (d == nullptr)
	{
		s_active = false;
		s_droid = 0;
		s_moving = false;
		return;
	}
	if (!s_active || s_droid != d->id)
	{
		s_active = true;
		s_droid = d->id;
		s_heading = headingOf(d);
		s_moving = false;
		if (!s_hinted)
		{
			s_hinted = true;
			addConsoleMessage(_("Pilot mode: W thrust, S brake, A/D turn, Ctrl fire at the target ahead - Space ends the follow camera"), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
		}
	}
	const bool w = keyDown(KEY_W), s = keyDown(KEY_S), a = keyDown(KEY_A), dd = keyDown(KEY_D);
	const bool fire = keyDown(KEY_LCTRL) || keyDown(KEY_RCTRL);
	// drehen: Flieger schneller als Bodeneinheiten
	const float turnRate = (d->isVtol() || d->getPropulsionStats()->spaceDrive || d->getPropulsionStats()->alwaysFlying) ? 2.0f : 1.3f;
	// WZ-Richtung waechst gegen den Uhrzeigersinn (von oben, Norden oben) = nach links aus Sicht der Einheit
	if (a) { s_heading += turnRate * dt; }
	if (dd) { s_heading -= turnRate * dt; }
	s_heading = std::remainder(s_heading, 6.2831853f);
	if (fire && now - s_lastOrder > 400u)
	{
		if (BASE_OBJECT *t = targetAhead(d))
		{
			orderDroidObj(d, DORDER_ATTACK, t, ModeImmediate);
			s_lastOrder = now;
			s_moving = false;
			return;
		}
	}
	const bool steer = w || a || dd;
	if (steer && now - s_lastOrder > 300u)
	{
		// Schub: Ziel gut drei Felder voraus (die Einheit beschleunigt und lenkt dorthin); nur Drehen: ein kurzes Stueck
		const int dist = w ? TILE_UNITS * 3 + TILE_UNITS / 2 : TILE_UNITS;
		const Vector2i p = ahead(d, s_heading, dist);
		orderDroidLoc(d, DORDER_MOVE, static_cast<UDWORD>(p.x), static_cast<UDWORD>(p.y), ModeImmediate);
		s_lastOrder = now;
		s_moving = true;
	}
	else if (s && now - s_lastOrder > 300u)
	{
		// bremsen; gedrueckt halten: ein Stueck zuruecksetzen
		const Vector2i p = ahead(d, s_heading + 3.1415927f, TILE_UNITS);
		if (s_moving) { orderDroid(d, DORDER_STOP, ModeImmediate); s_moving = false; }
		else { orderDroidLoc(d, DORDER_MOVE, static_cast<UDWORD>(p.x), static_cast<UDWORD>(p.y), ModeImmediate); }
		s_lastOrder = now;
	}
	else if (!steer && !s && s_moving && now - s_lastOrder > 300u)
	{
		orderDroid(d, DORDER_STOP, ModeImmediate);   // keine Eingabe: anhalten (Raumschiffe schweben)
		s_lastOrder = now;
		s_moving = false;
	}
}
}
