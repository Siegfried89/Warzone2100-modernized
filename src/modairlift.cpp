// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Lufttransport wie in Supreme Commander (siehe modairlift.h)

#include "modairlift.h"
#include "modping.h"
#include "modbeam.h"
#include "modglow.h"
#include "modlayer.h"

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piematrix.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/pielighting.h"

#include "component.h"
#include "console.h"
#include "droid.h"
#include "group.h"
#include "game_world.h"
#include "levels.h"
#include "map.h"
#include "multiplay.h"
#include "order.h"
#include "stats.h"
#include "structure.h"
#include "transporter.h"
#include "miscimd.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/transform.hpp>

namespace modairlift
{
namespace
{
constexpr unsigned STEP_MS = 500;
constexpr int WAIT_TILES = 5;             // Einheiten in diesem Umkreis um den Faehrstart warten auf den Transport
constexpr int HOME_TILES = 4;             // Transporter gilt als "am Faehrstart"
constexpr unsigned LOAD_MAX_MS = 20000;   // spaetestens dann startet ein teilweise beladener Transporter
constexpr unsigned LOAD_MIN_MS = 5000;    // so lange wird mindestens auf weitere Einheiten gewartet
constexpr unsigned PICKUP_MAX_MS = 60000; // so lange fliegt ein Transporter hoechstens einsteigenden Einheiten hinterher
constexpr int EVAC_REPAIR_TILES = 20;     // Reparatur weiter weg als das: Evakuierung statt Fussmarsch
constexpr unsigned LIFT_MS = 850;         // Anzeige: Hochziehen
constexpr unsigned DROP_MS = 600;         // Anzeige: Absinken
constexpr int FLYAWAY_TILES = 7;          // nach dem Abladen ohne Faehre: so weit zurueck (Richtung Herkunft) abdrehen

enum FPhase { F_IDLE, F_LOADING, F_OUTBOUND, F_RETURNING };
struct Ferry
{
	bool on = false;
	Vector2i start{0, 0}, dest{0, 0};
	FPhase phase = F_IDLE;
	uint32_t since = 0;
};
struct TState
{
	bool pickup = false;
	uint32_t pickupSince = 0;
	bool evac = false;
	Vector2i evacDest{0, 0};
	uint32_t evacSince = 0;
	bool originSet = false;
	Vector2i origin{0, 0};
	uint32_t flyAway = 0;     // Spielzeit des Abladens (0 = nichts zu tun)
	Ferry ferry;
};
std::map<uint32_t, TState> s_t;           // geordnet: gleiche Reihenfolge bei jedem Lauf
std::set<uint32_t> s_autoEvac;            // Einheiten, fuer die der Reparatur-Rueckzug schon eine Evakuierung angefordert hat
uint32_t s_next = 0;

// nur Anzeige
struct Lift { uint32_t transporter = 0; glm::vec3 from{0.f}; uint32_t start = 0; };
std::map<uint32_t, Lift> s_lift;          // Einheit -> Hochziehen
struct Drop { uint32_t start = 0; float height = 0.f; uint32_t transporter = 0; };
std::map<uint32_t, Drop> s_drop;          // Einheit -> Absinken
bool s_picking = false;

int64_t d2(const Vector2i &a, const Vector2i &b)
{
	const int64_t dx = a.x - b.x, dy = a.y - b.y;
	return dx * dx + dy * dy;
}
int64_t r2(int tiles) { const int64_t r = static_cast<int64_t>(tiles) * DIST_TILE; return r * r; }   // Original-Kacheln (Abstand; auch im Viertel-Raster)

bool skirmish() { return game.type != LEVEL_TYPE::CAMPAIGN; }

bool usable(const DROID *t)
{
	return t != nullptr && !t->died && t->isTransporter() && modlayer::layerOf(t) == modlayer::SURFACE && !modlayer::inTransition(t);
}

bool idleOrder(const DROID *t) { return t->order.type == DORDER_NONE || t->order.type == DORDER_HOLD; }

bool carried(const DROID *d) { return d->psGroup != nullptr && d->psGroup->type == GT_TRANSPORTER; }

bool waitingUnit(const DROID *d, const Vector2i &home)
{
	if (d->died || d->isTransporter() || d->isVtol() || modlayer::isFlier(d) || carried(d)) { return false; }
	if (modlayer::layerOf(d) != modlayer::SURFACE) { return false; }
	if (d->order.type != DORDER_NONE && d->order.type != DORDER_GUARD) { return false; }
	if (d->droidType == DROID_CONSTRUCT || d->droidType == DROID_CYBORG_CONSTRUCT) { return false; }   // Baufahrzeuge bleiben daheim
	return d2(d->pos.xy(), home) <= r2(WAIT_TILES);
}

std::vector<DROID *> embarkersOf(GameWorld &world, const DROID *t)
{
	std::vector<DROID *> v;
	for (DROID *d : world.objects.droids[t->player])
	{
		if (d && !d->died && d->order.type == DORDER_EMBARK && d->order.psObj == t) { v.push_back(d); }
	}
	return v;
}

/// Ziel einer Evakuierung: naechste fertige Reparaturanlage, sonst HQ, sonst Fabrik, sonst da, wo der Transporter steht
Vector2i evacTarget(const GameWorld &world, unsigned p, const Vector2i &from)
{
	const STRUCTURE *best = nullptr;
	int rank = 99;
	int64_t bd = INT64_MAX;
	for (const STRUCTURE *s : world.objects.structures[p])
	{
		if (s == nullptr || s->died || s->status != SS_BUILT || s->pStructureType == nullptr) { continue; }
		const int r = s->pStructureType->type == REF_REPAIR_FACILITY ? 0 : (s->pStructureType->type == REF_HQ ? 1 : (s->pStructureType->type == REF_FACTORY || s->pStructureType->type == REF_CYBORG_FACTORY ? 2 : 99));
		if (r == 99) { continue; }
		const int64_t dd = d2(s->pos.xy(), from);
		if (r < rank || (r == rank && dd < bd)) { rank = r; bd = dd; best = s; }
	}
	return best != nullptr ? best->pos.xy() : from;
}

/// freier Transporter fuer eine Evakuierung (naechster mit genug Platz, nicht in einer Faehre, nicht unterwegs)
DROID *freeTransporter(GameWorld &world, unsigned p, const Vector2i &at, int need)
{
	DROID *best = nullptr;
	int64_t bd = INT64_MAX;
	for (DROID *t : world.objects.droids[p])
	{
		if (!usable(t)) { continue; }
		const TState *st = s_t.count(t->id) ? &s_t[t->id] : nullptr;
		if (st != nullptr && (st->ferry.on || st->evac || st->pickup)) { continue; }
		if (!idleOrder(t) || transporterFlying(t) || calcRemainingCapacity(t) < need) { continue; }
		const int64_t dd = d2(t->pos.xy(), at);
		if (dd < bd) { bd = dd; best = t; }
	}
	return best;
}

bool evacUnits(GameWorld &world, unsigned p, const std::vector<DROID *> &units)
{
	if (units.empty()) { return false; }
	Vector2i c(0, 0);
	for (const DROID *u : units) { c += u->pos.xy(); }
	c = c / static_cast<int>(units.size());
	DROID *t = freeTransporter(world, p, c, modairlift::spaceOf(units.front()));
	if (t == nullptr) { return false; }
	int space = calcRemainingCapacity(t);
	int n = 0;
	for (DROID *u : units)
	{
		const int need = modairlift::spaceOf(u);
		if (need > space) { continue; }
		orderDroidObj(u, DORDER_EMBARK, t, ModeImmediate);
		space -= need;
		++n;
	}
	if (n == 0) { return false; }
	TState &st = s_t[t->id];
	st.evac = true;
	st.evacSince = gameTime;
	st.evacDest = evacTarget(world, p, c);
	if (p == selectedPlayer)   // MOD (05.12.): SupCom-Pings - Abholpunkt und Landezone
	{
		modping::add(modping::TRANSPORT, c.x, c.y, "Evakuierung");
		modping::add(modping::LANDING, st.evacDest.x, st.evacDest.y);
	}
	return true;
}

void stepPickup(GameWorld &world, DROID *t, TState &st)
{
	const std::vector<DROID *> emb = embarkersOf(world, t);
	if (emb.empty())
	{
		st.pickup = false;
		return;
	}
	if (st.pickup && gameTime - st.pickupSince > PICKUP_MAX_MS) { st.pickup = false; return; }
	if (transporterFlying(t)) { return; }   // fliegt schon hin (oder woandershin)
	int64_t nearest = INT64_MAX;
	Vector2i c(0, 0);
	for (const DROID *u : emb) { nearest = std::min(nearest, d2(u->pos.xy(), t->pos.xy())); c += u->pos.xy(); }
	c = c / static_cast<int>(emb.size());
	const int64_t beam = static_cast<int64_t>(beamRange()) + DIST_TILE / 2;
	if (nearest <= beam * beam) { return; }   // in Reichweite: der Strahl zieht sie hoch (order.cpp)
	if (d2(c, t->pos.xy()) <= r2(2)) { return; }
	if (!idleOrder(t) && !st.pickup) { return; }   // der Spieler hat dem Transporter etwas anderes befohlen
	orderDroidLoc(t, DORDER_MOVE, c.x, c.y, ModeImmediate);
	if (!st.pickup) { st.pickupSince = gameTime; }
	st.pickup = true;
}

void stepEvac(GameWorld &world, DROID *t, TState &st)
{
	if (!st.evac) { return; }
	const bool waiting = !embarkersOf(world, t).empty();
	if (!waiting && !transporterIsEmpty(t) && !transporterFlying(t) && !st.pickup)
	{
		orderDroidLoc(t, DORDER_DISEMBARK, st.evacDest.x, st.evacDest.y, ModeImmediate);
		st.evac = false;
	}
	else if (!waiting && transporterIsEmpty(t) && gameTime - st.evacSince > 20000)
	{
		st.evac = false;   // niemand ist eingestiegen
	}
}

void stepFerry(GameWorld &world, DROID *t, TState &st, const std::vector<DROID *> &waiting)
{
	Ferry &f = st.ferry;
	if (!f.on) { return; }
	const bool atHome = d2(t->pos.xy(), f.start) <= r2(HOME_TILES);
	const bool idle = idleOrder(t);
	const bool empty = transporterIsEmpty(t);
	switch (f.phase)
	{
	case F_IDLE:
		if (!idle) { break; }
		if (!atHome)
		{
			if (empty) { orderDroidLoc(t, DORDER_MOVE, f.start.x, f.start.y, ModeImmediate); f.phase = F_RETURNING; f.since = gameTime; }
			break;
		}
		if (!waiting.empty())
		{
			int space = calcRemainingCapacity(t);
			for (DROID *u : waiting)
			{
				if (u->order.type == DORDER_EMBARK) { continue; }
				const int need = spaceOf(u);
				if (need > space) { continue; }
				orderDroidObj(u, DORDER_EMBARK, t, ModeImmediate);
				space -= need;
				if (space <= 0) { break; }
			}
			f.phase = F_LOADING;
			f.since = gameTime;
		}
		break;
	case F_LOADING:
	{
		const bool full = calcRemainingCapacity(t) <= 0;
		const bool stillComing = !embarkersOf(world, t).empty();
		const unsigned waited = gameTime - f.since;
		if (!empty && (full || waited >= LOAD_MAX_MS || (!stillComing && waited >= LOAD_MIN_MS)))
		{
			orderDroidLoc(t, DORDER_DISEMBARK, f.dest.x, f.dest.y, ModeImmediate);
			f.phase = F_OUTBOUND;
			f.since = gameTime;
		}
		else if (empty && waited >= LOAD_MAX_MS)
		{
			f.phase = F_IDLE;
		}
		break;
	}
	case F_OUTBOUND:
		if (empty && idle)
		{
			orderDroidLoc(t, DORDER_MOVE, f.start.x, f.start.y, ModeImmediate);   // abdrehen und zurueck
			f.phase = F_RETURNING;
			f.since = gameTime;
		}
		break;
	case F_RETURNING:
		if (atHome && idle) { f.phase = F_IDLE; f.since = gameTime; }
		else if (idle && !atHome && gameTime - f.since > 5000) { orderDroidLoc(t, DORDER_MOVE, f.start.x, f.start.y, ModeImmediate); f.since = gameTime; }
		break;
	}
}

void stepFlyAway(DROID *t, TState &st)
{
	if (t->order.type == DORDER_DISEMBARK && !st.originSet) { st.origin = t->pos.xy(); st.originSet = true; }
	if (st.flyAway == 0 || st.ferry.on || st.evac) { return; }
	if (!transporterIsEmpty(t)) { st.flyAway = 0; return; }
	if (!idleOrder(t)) { return; }
	// (SupCom) nach dem Abladen sofort abdrehen und steigen: ein Stueck zurueck Richtung Herkunft
	Vector2i dir = st.originSet ? st.origin - t->pos.xy() : Vector2i(0, DIST_TILE);
	const double len = std::sqrt(static_cast<double>(dir.x) * dir.x + static_cast<double>(dir.y) * dir.y);
	if (len < 1.0) { dir = Vector2i(0, DIST_TILE); }
	const double k = static_cast<double>(FLYAWAY_TILES) * DIST_TILE / std::max(1.0, len);
	Vector2i to = t->pos.xy() + Vector2i(static_cast<int>(dir.x * std::min(1.0, k)), static_cast<int>(dir.y * std::min(1.0, k)));
	to.x = std::clamp(to.x, world_coord(1), world_coord(gameWorld.map.width - 2));
	to.y = std::clamp(to.y, world_coord(1), world_coord(gameWorld.map.height - 2));
	orderDroidLoc(t, DORDER_MOVE, to.x, to.y, ModeImmediate);
	st.flyAway = 0;
	st.originSet = false;
}

void stepAutoEvac(GameWorld &world, unsigned p)
{
	std::vector<DROID *> want;
	for (DROID *d : world.objects.droids[p])
	{
		if (d == nullptr || d->died || carried(d) || !(d->isCyborg() || d->droidType == DROID_PERSON)) { continue; }
		const bool rtr = d->order.type == DORDER_RTR || d->order.type == DORDER_RTR_SPECIFIED;
		if (!rtr) { s_autoEvac.erase(d->id); continue; }
		if (s_autoEvac.count(d->id) || modlayer::layerOf(d) != modlayer::SURFACE) { continue; }
		const BASE_OBJECT *rep = d->order.psObj;
		if (rep != nullptr && d2(rep->pos.xy(), d->pos.xy()) <= r2(EVAC_REPAIR_TILES)) { continue; }
		want.push_back(d);
	}
	if (want.empty()) { return; }
	if (evacUnits(world, p, want))
	{
		for (const DROID *d : want) { s_autoEvac.insert(d->id); }
	}
}

void stepPlayer(GameWorld &world, unsigned p)
{
	for (DROID *t : world.objects.droids[p])
	{
		if (!usable(t)) { continue; }
		TState &st = s_t[t->id];
		stepPickup(world, t, st);
		stepEvac(world, t, st);
		if (st.ferry.on)
		{
			std::vector<DROID *> waiting;
			for (DROID *d : world.objects.droids[p]) { if (d && waitingUnit(d, st.ferry.start)) { waiting.push_back(d); } }
			stepFerry(world, t, st, waiting);
		}
		stepFlyAway(t, st);
	}
	stepAutoEvac(world, p);
}

// ---------------------------------------------------------------- Anzeige
bool project(const Vector3i &world, const glm::mat4 &m, Vector2i &out)
{
	const Vector3i pos(world.x, world.z, -world.y);
	return pie_RotateProjectWithPerspective(&pos, m, &out) > 0;
}

// Transportschleife wie in Supreme Commander (Wunsch 17.11. 15:34): Band mit laufenden Winkel-Pfeilen, lila-blau, grosse Spitze am Ziel
void softSeg(const glm::vec2 &a, const glm::vec2 &b, float w, PIELIGHT col)
{
	const glm::vec2 d = b - a;
	const float len = glm::length(d);
	if (len < 0.01f || w <= 0.5f) { return; }
	const glm::vec2 c = (a + b) * 0.5f;
	pie_DrawSoftRoundedBoxRotated(c.x, c.y, len + w * 0.5f, w, std::atan2(d.y, d.x), col, w * 0.5f, std::max(1.2f, w * 0.25f));
}

struct RoutePt { glm::vec2 c; float halfW; bool ok; };

RoutePt projectOnGround(const glm::vec2 &w, const glm::vec2 &perp, float halfW, const glm::mat4 &m)
{
	RoutePt r{ glm::vec2(0.f), 0.f, false };
	Vector2i a(0, 0), b(0, 0);
	const int wx = static_cast<int>(w.x), wy = static_cast<int>(w.y);
	if (wx < 0 || wy < 0 || wx >= world_coord(gameWorld.map.width) || wy >= world_coord(gameWorld.map.height)) { return r; }
	const int z = map_Height(gameWorld.map, wx, wy) + 6;
	if (!project(Vector3i(wx, wy, z), m, a)) { return r; }
	const glm::vec2 e = w + perp * halfW;
	if (!project(Vector3i(static_cast<int>(e.x), static_cast<int>(e.y), z), m, b)) { return r; }
	r.c = glm::vec2(a.x, a.y);
	r.halfW = glm::length(glm::vec2(b.x - a.x, b.y - a.y));
	r.ok = true;
	return r;
}

void drawFerryRoute(const Vector2i &from, const Vector2i &to, const glm::mat4 &m, bool hot)
{
	const glm::vec2 A(from.x, from.y), B(to.x, to.y);
	const float L = glm::length(B - A);
	if (L < DIST_TILE) { return; }
	const glm::vec2 dir = (B - A) / L, perp(-dir.y, dir.x);
	const float halfW = DIST_TILE * 0.42f;
	const float headL = DIST_TILE * 0.9f;
	const float bodyEnd = L - headL * 0.85f;
	const int alpha = hot ? 0xdd : 0xaa;
	{
		std::vector<glm::vec2> bp;
		std::vector<float> bw;
		for (float s = 0.f; ; s += DIST_TILE * 0.5f)
		{
			const float t = std::min(s, bodyEnd);
			const RoutePt cur = projectOnGround(A + dir * t, perp, halfW, m);
			if (cur.ok) { bp.push_back(cur.c); bw.push_back(cur.halfW); }
			if (t >= bodyEnd) { break; }
		}
		float wMax = 1.f;
		for (float w : bw) { wMax = std::max(wMax, w); }
		std::vector<float> scl(bw.size());
		for (size_t i = 0; i < bw.size(); ++i) { scl[i] = bw[i] / wMax; }
		modglow::ribbon(bp, wMax, std::max(4.f, wMax * 0.9f), modglow::Colour{ 0x75, 0x58, 0xe2 }, static_cast<float>(alpha) * 0.6f, false, scl, {}, true);
	}
	const float spacing = halfW * 4.f;
	const float shift = std::fmod(static_cast<float>(realTime) / 1000.f * 0.35f * spacing, spacing);
	const PIELIGHT arrowCol = pal_RGBA(0x9a, 0x86, 0xff, static_cast<UBYTE>(hot ? 235 : 190));
	const PIELIGHT arrowGlow = pal_RGBA(0x75, 0x58, 0xe2, static_cast<UBYTE>(hot ? 90 : 60));
	for (float s = shift + spacing * 0.5f; s < bodyEnd - spacing * 0.3f; s += spacing)
	{
		const float fade = std::min(1.f, std::min(s / spacing, (bodyEnd - s) / spacing));
		const glm::vec2 tipW = A + dir * (s + halfW * 0.55f);
		const glm::vec2 armW = A + dir * (s - halfW * 0.55f);
		const RoutePt tip = projectOnGround(tipW, perp, halfW, m);
		const RoutePt l = projectOnGround(armW + perp * (halfW * 0.78f), perp, halfW, m);
		const RoutePt r = projectOnGround(armW - perp * (halfW * 0.78f), perp, halfW, m);
		if (!tip.ok || !l.ok || !r.ok) { continue; }
		const float th = std::max(1.5f, tip.halfW * 0.42f);
		PIELIGHT c = arrowCol; c.byte.a = static_cast<UBYTE>(c.byte.a * fade);
		PIELIGHT g = arrowGlow; g.byte.a = static_cast<UBYTE>(g.byte.a * fade);
		softSeg(l.c, tip.c, th * 2.4f, g); softSeg(r.c, tip.c, th * 2.4f, g);
		softSeg(l.c, tip.c, th, c); softSeg(r.c, tip.c, th, c);
	}
	const RoutePt base = projectOnGround(A + dir * (L - headL), perp, halfW * 2.1f, m);
	const RoutePt tipP = projectOnGround(B, perp, halfW, m);
	if (base.ok && tipP.ok && glm::length(tipP.c - base.c) > 2.f)
	{
		modglow::arrowHead(base.c, tipP.c, base.halfW, std::max(4.f, base.halfW * 0.5f), modglow::Colour{ 0x75, 0x58, 0xe2 }, static_cast<float>(alpha));
	}
}

/// Klammerplatz k unter dem Rumpf (Modellraum des Transporters): zwei Reihen laengs, Groesse nach Rumpf
glm::vec3 slotOf(const iIMDShape *hull, int k, int n)
{
	const float minY = hull != nullptr ? static_cast<float>(hull->min.y) : 0.f;
	const float zLo = hull != nullptr ? static_cast<float>(hull->min.z) * 0.55f : -60.f;
	const float zHi = hull != nullptr ? static_cast<float>(hull->max.z) * 0.55f : 60.f;
	const float xw = hull != nullptr ? std::max(14.f, static_cast<float>(hull->max.x - hull->min.x) * 0.18f) : 20.f;
	const int rows = std::max(1, (n + 1) / 2);
	const int r = k / 2;
	const float z = rows == 1 ? (zLo + zHi) * 0.5f : zLo + (zHi - zLo) * static_cast<float>(r) / static_cast<float>(rows - 1);
	const float x = (k % 2 == 0 ? 1.f : -1.f) * xw;
	return glm::vec3(x, minY - 6.f, z);
}

float ease(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3.f - 2.f * t); }
} // namespace

int capacity(const DROID *transporter)
{
	if (!skirmish() || transporter == nullptr) { return TRANSPORTER_CAPACITY; }
	const BODY_STATS *b = transporter->getBodyStats();
	return (b != nullptr && b->transportSlots > 0) ? b->transportSlots : TRANSPORTER_CAPACITY;
}

int spaceOf(const DROID *droid)
{
	if (!bMultiPlayer || droid == nullptr) { return 1; }   // Kampagne: jede Einheit 1 (kanonisch)
	if (droid->isCyborg() || droid->droidType == DROID_PERSON) { return 1; }
	const BODY_STATS *b = droid->getBodyStats();
	if (b == nullptr) { return 1; }
	switch (b->size)
	{
	case SIZE_LIGHT: return 1;
	case SIZE_MEDIUM: return 2;
	default: return 4;   // schwer, superschwer
	}
}

int beamRange()
{
	return skirmish() ? DIST_TILE * 5 / 2 : DIST_TILE;
}

bool pickingUp(const DROID *transporter)
{
	if (transporter == nullptr) { return false; }
	const auto it = s_t.find(transporter->id);
	return it != s_t.end() && (it->second.pickup || it->second.evac || it->second.ferry.on);
}

void onBeamPickup(const DROID *unit, const DROID *transporter)
{
	if (unit == nullptr || transporter == nullptr) { return; }
	Lift l;
	l.transporter = transporter->id;
	l.from = glm::vec3(static_cast<float>(unit->pos.x), static_cast<float>(unit->pos.z), static_cast<float>(-unit->pos.y));
	l.start = std::max(1u, graphicsTime);
	s_lift[unit->id] = l;
}

void onUnloaded(const DROID *transporter, const std::vector<uint32_t> &cargo)
{
	if (transporter == nullptr) { return; }
	if (transporter->player == selectedPlayer && !cargo.empty()) { modping::add(modping::LANDING, transporter->pos.x, transporter->pos.y); }   // MOD (05.12.)
	for (uint32_t id : cargo)
	{
		Drop d;
		d.start = std::max(1u, graphicsTime);
		d.height = 40.f;
		d.transporter = transporter->id;
		s_drop[id] = d;
		s_lift.erase(id);
	}
	if (skirmish())
	{
		TState &st = s_t[transporter->id];
		st.flyAway = std::max(1u, gameTime);
	}
}

void tick(GameWorld &world)
{
	if (!skirmish()) { return; }   // Kampagnen-Transporter gehoeren den Missionen
	if (gameTime < s_next) { return; }
	s_next = gameTime + STEP_MS;
	for (unsigned p = 0; p < MAX_PLAYERS; ++p) { stepPlayer(world, p); }
	for (auto it = s_t.begin(); it != s_t.end();)
	{
		bool alive = false;
		for (unsigned p = 0; p < MAX_PLAYERS && !alive; ++p) { alive = IdToDroid(world.objects, it->first, p) != nullptr; }
		it = alive ? std::next(it) : s_t.erase(it);
	}
}

void drawCarried(const DROID *transporter, const glm::mat4 &modelMatrix, const glm::mat4 &viewMatrix)
{
	if (transporter == nullptr || transporter->psGroup == nullptr) { return; }
	const BODY_STATS *b = transporter->getBodyStats();
	const iIMDShape *hull = (b != nullptr && b->pIMD != nullptr) ? b->pIMD->displayModel() : nullptr;
	std::vector<const DROID *> cargo;
	for (const DROID *d : transporter->psGroup->psList)
	{
		if (d == transporter) { break; }
		if (d != nullptr && !d->died) { cargo.push_back(d); }
	}
	const int n = static_cast<int>(cargo.size());
	for (int k = 0; k < n; ++k)
	{
		const DROID *d = cargo[static_cast<size_t>(k)];
		const glm::vec3 slot = slotOf(hull, k, n);
		glm::mat4 m = modelMatrix * glm::translate(slot);
		const glm::vec3 slotWorld(m[3]);
		const glm::vec3 belly(modelMatrix * glm::vec4(slot.x * 0.6f, slot.y + 8.f, slot.z, 1.f));
		const auto li = s_lift.find(d->id);
		if (li != s_lift.end())
		{
			const float t = static_cast<float>(graphicsTime - li->second.start) / static_cast<float>(LIFT_MS);
			if (li->second.transporter == transporter->id && t < 1.f)
			{
				const float w = ease(t);
				const glm::vec3 p = li->second.from + (slotWorld - li->second.from) * w;
				m[3] = glm::vec4(p, 1.f);
				modbeam::drawTractor(belly, p + glm::vec3(0.f, 6.f, 0.f), 6.f, 1.f, d->id, viewMatrix);
			}
			else
			{
				s_lift.erase(li);
			}
		}
		else
		{
			// haengt in der Klammer: schwacher Haltestrahl
			modbeam::drawTractor(belly, slotWorld + glm::vec3(0.f, 4.f, 0.f), 3.f, 0.35f, d->id, viewMatrix);
		}
		displayCarriedDroid(d, m, viewMatrix);
	}
	// abgeladene Einheiten sinken noch am Strahl herab
	const glm::vec3 hullBottom(modelMatrix * glm::vec4(0.f, hull != nullptr ? static_cast<float>(hull->min.y) : 0.f, 0.f, 1.f));
	for (auto it = s_drop.begin(); it != s_drop.end(); ++it)
	{
		if (it->second.transporter != transporter->id) { continue; }
		const float t = static_cast<float>(graphicsTime - it->second.start) / static_cast<float>(DROP_MS);
		if (t >= 1.f) { continue; }
		for (unsigned p = 0; p < MAX_PLAYERS; ++p)
		{
			const DROID *u = IdToDroid(gameWorld.objects, it->first, p);
			if (u == nullptr) { continue; }
			const glm::vec3 up(static_cast<float>(u->pos.x), static_cast<float>(u->pos.z) + it->second.height * (1.f - ease(t)) + 6.f, static_cast<float>(-u->pos.y));
			modbeam::drawTractor(hullBottom, up, 6.f, 1.f - t, u->id, viewMatrix);
			break;
		}
	}
}

float dropHeight(const DROID *droid)
{
	if (droid == nullptr || s_drop.empty()) { return 0.f; }
	const auto it = s_drop.find(droid->id);
	if (it == s_drop.end()) { return 0.f; }
	const float t = static_cast<float>(graphicsTime - it->second.start) / static_cast<float>(DROP_MS);
	if (t >= 1.f) { s_drop.erase(it); return 0.f; }
	return it->second.height * (1.f - ease(t));
}

bool hasFerry(const DROID *transporter)
{
	if (transporter == nullptr) { return false; }
	const auto it = s_t.find(transporter->id);
	return it != s_t.end() && it->second.ferry.on;
}

void beginFerryPick()
{
	bool any = false;
	if (selectedPlayer < MAX_PLAYERS)
	{
		for (const DROID *d : gameWorld.objects.droids[selectedPlayer]) { if (d && d->selected && usable(d)) { any = true; break; } }
	}
	if (!any)
	{
		addConsoleMessage(_("Ferry: select one or more air transports first"), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
		return;
	}
	s_picking = true;
	addConsoleMessage(_("Ferry: click the destination (the transports' current position is the pick-up point; right click cancels)"), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
}

bool ferryPicking() { return s_picking; }

void cancelFerryPick() { s_picking = false; }

bool ferryClick(const Vector2i &world)
{
	if (!s_picking || selectedPlayer >= MAX_PLAYERS) { return false; }
	s_picking = false;
	int n = 0;
	for (DROID *t : gameWorld.objects.droids[selectedPlayer])
	{
		if (t == nullptr || !t->selected || !usable(t)) { continue; }
		TState &st = s_t[t->id];
		st.ferry = Ferry();
		st.ferry.on = true;
		st.ferry.start = t->pos.xy();
		st.ferry.dest = world;
		st.ferry.phase = F_IDLE;
		st.ferry.since = gameTime;
		st.flyAway = 0;
		++n;
	}
	if (n > 0)
	{
		addConsoleMessage(_("Ferry route set: units waiting at the pick-up point are flown to the destination automatically"), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
		modping::add(modping::TRANSPORT, world.x, world.y, "Faehrziel");   // MOD (05.12.): SupCom-Ping
	}
	return true;
}

void setFerry(DROID *transporter, const Vector2i &start, const Vector2i &dest)
{
	if (!usable(transporter)) { return; }
	TState &st = s_t[transporter->id];
	if (st.ferry.on && st.ferry.start == start && st.ferry.dest == dest) { return; }
	if (!st.ferry.on) { st.ferry = Ferry(); st.ferry.phase = F_IDLE; st.ferry.since = gameTime; }
	st.ferry.on = true;
	st.ferry.start = start;
	st.ferry.dest = dest;
	st.flyAway = 0;
}

bool evacuate(unsigned player, const std::vector<DROID *> &units)
{
	if (player >= MAX_PLAYERS) { return false; }
	std::vector<DROID *> ok;
	for (DROID *d : units)
	{
		if (d && !d->died && !carried(d) && (d->isCyborg() || d->droidType == DROID_PERSON) && modlayer::layerOf(d) == modlayer::SURFACE) { ok.push_back(d); }
	}
	return evacUnits(gameWorld, player, ok);
}

void clearFerry(DROID *transporter)
{
	if (transporter == nullptr) { return; }
	const auto it = s_t.find(transporter->id);
	if (it != s_t.end()) { it->second.ferry = Ferry(); }
}

void requestEvac(unsigned player)
{
	if (player >= MAX_PLAYERS) { return; }
	std::vector<DROID *> units;
	for (DROID *d : gameWorld.objects.droids[player])
	{
		if (d && !d->died && d->selected && !carried(d) && (d->isCyborg() || d->droidType == DROID_PERSON) && modlayer::layerOf(d) == modlayer::SURFACE)
		{
			units.push_back(d);
		}
	}
	if (units.empty())
	{
		addConsoleMessage(_("Evacuation: select cyborgs or infantry"), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
		return;
	}
	if (!evacUnits(gameWorld, player, units))
	{
		addConsoleMessage(_("Evacuation: no free air transport"), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
		return;
	}
	addConsoleMessage(_("Evacuation requested: a transport is on its way"), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
}

void drawRoute(const Vector2i &from, const Vector2i &to, const glm::mat4 &m, bool hot)
{
	if (modlayer::current() != modlayer::SURFACE) { return; }
	drawFerryRoute(from, to, m, hot);
}

void drawOverlay(const glm::mat4 &m)
{
	if (selectedPlayer >= MAX_PLAYERS || modlayer::current() != modlayer::SURFACE) { return; }
	std::set<std::pair<int64_t, int64_t>> done;   // gleiche Faehre mehrerer Transporter nur einmal
	for (const DROID *t : gameWorld.objects.droids[selectedPlayer])
	{
		if (t == nullptr || t->died || !t->isTransporter()) { continue; }
		const auto it = s_t.find(t->id);
		if (it == s_t.end() || !it->second.ferry.on) { continue; }
		const Ferry &f = it->second.ferry;
		const auto key = std::make_pair(static_cast<int64_t>(f.start.x) * 100000 + f.start.y, static_cast<int64_t>(f.dest.x) * 100000 + f.dest.y);
		if (done.count(key) && !t->selected) { continue; }
		done.insert(key);
		drawFerryRoute(f.start, f.dest, m, t->selected);
	}
}

/// (Nutzer 04.12. 01:28 "die leuchtenden Punkte, die immer bei den WZ-Landezonen sind - kein Gebaeude, nichts Baubares - einfach neben
/// dem ATC und immer wie jede LZ blinken"): neben jedem fertigen Flugkontrollturm (Transporter-Werk) eine Landezone mit den WZ-Landelichtern -
/// gleiches Modell (MI_LANDING), gleiche Lage (Mitte, innen 4, aussen 4) und gleicher Blinktakt wie mission.cpp/effects.cpp. Nur Anzeige.
static void drawAtcLights(const glm::mat4 &viewMatrix)
{
	const iIMDShape *imd = getDisplayImdFromIndex(MI_LANDING);
	if (imd == nullptr) { return; }
	const glm::mat4 bill(glm::transpose(glm::mat3(viewMatrix)));
	const unsigned slice = graphicsTime % 2000u;
	// 0 Mitte, 1 innen, 2 aussen - welche gerade leuchten (wie rejectLandLight)
	const auto lit = [slice](int spec) {
		if (slice < 400u || slice >= 1600u) { return spec == 0; }
		if (slice < 800u || slice >= 1200u) { return spec != 2; }
		return true;
	};
	// Lage in Original-Kacheln (DIST_TILE, auch in der Viertel-Fassung): aussen +-1 Kachel, innen +-1/2
	const int A = DIST_TILE, I = DIST_TILE / 2;
	const int L[9][3] = { {0, 0, 0}, {A, A, 2}, {A, -A, 2}, {-A, A, 2}, {-A, -A, 2}, {I, I, 1}, {I, -I, 1}, {-I, I, 1}, {-I, -I, 1} };
	const int frames = std::max(1, static_cast<int>(imd->numFrames));
	const int frame = static_cast<int>((graphicsTime / 120u) % static_cast<unsigned>(frames));
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (const STRUCTURE *s : gameWorld.objects.structures[p])
		{
			if (s == nullptr || s->died || !s->pStructureType->transportFactory || s->status != SS_BUILT || !s->visibleForLocalDisplay()) { continue; }
			const int cx = s->pos.x, cy = s->pos.y + 2 * DIST_TILE;   // Landezone zwei Felder vor (suedlich) dem Turm
			for (const auto &l : L)
			{
				if (!lit(l[2])) { continue; }
				const int wx = cx + l[0], wy = cy + l[1];
				if (wx < 0 || wy < 0 || wx >= world_coord(gameWorld.map.width) || wy >= world_coord(gameWorld.map.height)) { continue; }
				const glm::vec3 pos(static_cast<float>(wx), static_cast<float>(map_Height(gameWorld.map, wx, wy) + 16), static_cast<float>(-wy));
				const glm::mat4 m = glm::translate(glm::mat4(1.f), pos) * glm::mat4(bill) * glm::scale(glm::mat4(1.f), glm::vec3(1.2f));
				pie_Draw3DShape(imd, frame, 0, WZCOL_WHITE, pie_ADDITIVE | pie_NODEPTHWRITE, 164, m, viewMatrix);
			}
		}
	}
}

void draw3D(const glm::mat4 &viewMatrix)
{
	// Faehrstart: vier blinkende gruene Lichter am Boden (wie die Reparaturstation) - kein Gebaeude
	if (selectedPlayer >= MAX_PLAYERS || modlayer::current() != modlayer::SURFACE) { return; }
	drawAtcLights(viewMatrix);
	static const iIMDBaseShape *s_shape = nullptr;
	static unsigned s_gen = 0;
	if (modelCacheStale(s_gen)) { s_shape = modelGet(WzString::fromUtf8("modrallybeacon.pie")); }
	if (s_shape == nullptr) { return; }
	const glm::mat4 bill(glm::transpose(glm::mat3(viewMatrix)));
	const unsigned phase = graphicsTime % 1000u;
	std::set<int64_t> done;
	for (const DROID *t : gameWorld.objects.droids[selectedPlayer])
	{
		if (t == nullptr || t->died || !t->isTransporter()) { continue; }
		const auto it = s_t.find(t->id);
		if (it == s_t.end() || !it->second.ferry.on) { continue; }
		const Vector2i s = it->second.ferry.start;
		if (!done.insert(static_cast<int64_t>(s.x) * 100000 + s.y).second) { continue; }
		static const int C[4][2] = { { -1, -1 }, { 1, 1 }, { 1, -1 }, { -1, 1 } };
		for (int k = 0; k < 4; ++k)
		{
			const unsigned ph = (k < 2) ? phase : (phase + 500u) % 1000u;
			const bool on = ph < 520u;
			const int wx = s.x + C[k][0] * (DIST_TILE * 3 / 2), wy = s.y + C[k][1] * (DIST_TILE * 3 / 2);
			if (wx < 0 || wy < 0 || wx >= world_coord(gameWorld.map.width) || wy >= world_coord(gameWorld.map.height)) { continue; }
			const glm::vec3 pos(static_cast<float>(wx), static_cast<float>(map_Height(gameWorld.map, wx, wy) + 14), static_cast<float>(-wy));
			const float sc = on ? 2.2f : 1.3f;
			const int alpha = on ? 235 : 60;
			const glm::mat4 bb = glm::translate(glm::mat4(1.f), pos) * glm::mat4(bill) * glm::scale(glm::mat4(1.f), glm::vec3(sc));
			pie_Draw3DShape(s_shape->displayModel(), 0, 0, WZCOL_WHITE, pie_ADDITIVE, alpha, bb, viewMatrix, 0.f, true);
		}
	}
}

void reset()
{
	s_t.clear();
	s_autoEvac.clear();
	s_lift.clear();
	s_drop.clear();
	s_next = 0;
	s_picking = false;
}

void saveFull(std::vector<int64_t> &out)
{
	out.push_back(1); out.push_back(0); out.push_back(s_next);
	for (const auto &kv : s_t)
	{
		const TState &st = kv.second;
		const int64_t id = kv.first;
		out.push_back(10); out.push_back(id); out.push_back(st.pickup ? 1 : 0);
		out.push_back(11); out.push_back(id); out.push_back(st.pickupSince);
		out.push_back(12); out.push_back(id); out.push_back(st.evac ? 1 : 0);
		out.push_back(13); out.push_back(id); out.push_back(st.evacDest.x);
		out.push_back(14); out.push_back(id); out.push_back(st.evacDest.y);
		out.push_back(15); out.push_back(id); out.push_back(st.evacSince);
		out.push_back(16); out.push_back(id); out.push_back(st.originSet ? 1 : 0);
		out.push_back(17); out.push_back(id); out.push_back(st.origin.x);
		out.push_back(18); out.push_back(id); out.push_back(st.origin.y);
		out.push_back(19); out.push_back(id); out.push_back(st.flyAway);
		out.push_back(20); out.push_back(id); out.push_back(st.ferry.on ? 1 : 0);
		out.push_back(21); out.push_back(id); out.push_back(st.ferry.start.x);
		out.push_back(22); out.push_back(id); out.push_back(st.ferry.start.y);
		out.push_back(23); out.push_back(id); out.push_back(st.ferry.dest.x);
		out.push_back(24); out.push_back(id); out.push_back(st.ferry.dest.y);
		out.push_back(25); out.push_back(id); out.push_back(static_cast<int>(st.ferry.phase));
		out.push_back(26); out.push_back(id); out.push_back(st.ferry.since);
	}
	for (uint32_t id : s_autoEvac) { out.push_back(30); out.push_back(id); out.push_back(1); }
}

void loadFull(const std::vector<int64_t> &in)
{
	for (size_t i = 0; i + 3 <= in.size(); i += 3)
	{
		const int64_t tag = in[i], v = in[i + 2];
		const uint32_t id = static_cast<uint32_t>(in[i + 1]);
		const uint32_t u = static_cast<uint32_t>(std::max<int64_t>(0, v));
		const int iv = static_cast<int>(v);
		if (tag == 1) { s_next = u; continue; }
		if (tag == 30) { s_autoEvac.insert(id); continue; }
		if (tag < 10 || tag > 26) { continue; }
		TState &st = s_t[id];
		switch (tag)
		{
		case 10: st.pickup = v != 0; break;
		case 11: st.pickupSince = u; break;
		case 12: st.evac = v != 0; break;
		case 13: st.evacDest.x = iv; break;
		case 14: st.evacDest.y = iv; break;
		case 15: st.evacSince = u; break;
		case 16: st.originSet = v != 0; break;
		case 17: st.origin.x = iv; break;
		case 18: st.origin.y = iv; break;
		case 19: st.flyAway = u; break;
		case 20: st.ferry.on = v != 0; break;
		case 21: st.ferry.start.x = iv; break;
		case 22: st.ferry.start.y = iv; break;
		case 23: st.ferry.dest.x = iv; break;
		case 24: st.ferry.dest.y = iv; break;
		case 25: st.ferry.phase = (v >= F_IDLE && v <= F_RETURNING) ? static_cast<FPhase>(v) : F_IDLE; break;
		case 26: st.ferry.since = u; break;
		default: break;
		}
	}
}
}
