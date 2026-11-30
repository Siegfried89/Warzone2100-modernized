// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Infanterie in Deckung bringen (siehe modcover.h)

#include "modcover.h"
#include "modclock.h"

#include "lib/framework/frame.h"

#include "console.h"
#include "droid.h"
#include "feature.h"
#include "fpath.h"
#include "game_world.h"
#include "map.h"
#include "modfort.h"
#include "modoil.h"
#include "modterrain.h"
#include "objmem.h"
#include "order.h"
#include "ordersource.h"
#include "multiplay.h"
#include "structure.h"
#include "ai.h"
#include "lib/gamelib/gtime.h"
#include "lib/framework/fixedpoint.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <queue>
#include <set>
#include <utility>

namespace modcover
{
namespace
{
constexpr int NETWORK_MAX_TILES = 600;
constexpr int COVER_RANGE_TILES = 20;    // "Take cover": so weit sucht jeder Infanterist nach einer Stellung
constexpr int OFFSET = 30;               // zwei Plaetze je Feld, so weit links/rechts der Feldmitte

enum class Kind { TRENCH, HOUSE, CRATER };

struct Slot
{
	int tx, ty;
	Kind kind;
	int used = 0;
};

bool ownTrenchTile(unsigned player, int x, int y)
{
	if (!tileOnMap(gameWorld.map, x, y)) { return false; }
	const MAPTILE *t = mapTile(gameWorld.map, x, y);
	if (t == nullptr || t->psObject == nullptr || t->psObject->type != OBJ_STRUCTURE) { return false; }
	const STRUCTURE *s = static_cast<const STRUCTURE *>(t->psObject);
	return !s->died && s->player == player && s->pStructureType != nullptr && s->pStructureType->infantryPassable && s->status == SS_BUILT;
}

bool houseTile(int x, int y)
{
	if (!tileOnMap(gameWorld.map, x, y)) { return false; }
	const MAPTILE *t = mapTile(gameWorld.map, x, y);
	return t != nullptr && t->psObject != nullptr && t->psObject->type == OBJ_FEATURE && modoil::tileHasHouse(gameWorld.map, x, y)
	       && modoil::tilePassableForInfantry(gameWorld.map, x, y);
}

int64_t dist2(int ax, int ay, int bx, int by)
{
	const int64_t dx = ax - bx, dy = ay - by;
	return dx * dx + dy * dy;
}

Vector2i slotPos(const Slot &s, int k)
{
	int cx = world_coord(s.tx) + TILE_UNITS / 2, cy = world_coord(s.ty) + TILE_UNITS / 2;
	int off = std::min(OFFSET, TILE_UNITS / 4);
	bool alongY = false;
	if (s.kind == Kind::TRENCH)
	{
		// (17.11. 14:14) im Graben bleiben: Plaetze entlang des Gangs (offene Seiten), nicht in der Sandsackwand/auf dem Erdwall
		const MAPTILE *t = mapTile(gameWorld.map, s.tx, s.ty);
		if (t != nullptr && t->psObject != nullptr && t->psObject->type == OBJ_STRUCTURE)
		{
			const STRUCTURE *st = static_cast<const STRUCTURE *>(t->psObject);
			cx = st->pos.x; cy = st->pos.y;   // Feinraster: Mitte des 2x2-Blocks
			const uint8_t sd = modfort::sides(s.tx, s.ty);
			const bool ns = (sd & 0x5) != 0, ew = (sd & 0xa) != 0;
			if ((sd & 0x10) != 0 && ns && !ew) { alongY = true; }
			if ((sd & 0x10) != 0 && !ns && !ew) { off = std::min(off, 12); }   // einzelnes Loch ohne Gaenge
		}
	}
	if (s.kind == Kind::CRATER)
	{
		// (Wunsch 26.11. "Infanterie ist nicht in der Mitte von Kratern beim Deckung nehmen, eher am Rand"): in die tiefste Stelle des
		// Kraters, zwei Mann dicht nebeneinander
		const Vector2i c = modterrain::craterCenter(s.tx, s.ty);
		cx = c.x; cy = c.y;
		off = 7;
	}
	if (k >= 2) { off = off / 2; alongY = !alongY; }
	const int d = (k & 1) ? off : -off;
	return alongY ? Vector2i(cx, cy + d) : Vector2i(cx + d, cy);
}

void sendTo(DROID *d, const Vector2i &p)
{
	orderDroidLoc(d, DORDER_MOVE, static_cast<UDWORD>(p.x), static_cast<UDWORD>(p.y), ModeQueue);
}

/// Infanteristen auf Plaetze verteilen: Runde fuer Runde (Kapazitaet 1, dann 2 ...) geht jeder zum naechsten freien Platz
int assign(std::vector<DROID *> &droids, std::vector<Slot> &slots, int maxPerSlot, int64_t maxDist2, std::vector<DROID *> *left)
{
	int sent = 0;
	std::vector<bool> done(droids.size(), false);
	for (int cap = 1; cap <= maxPerSlot; ++cap)
	{
		for (size_t i = 0; i < droids.size(); ++i)
		{
			if (done[i]) { continue; }
			DROID *d = droids[i];
			int best = -1;
			int64_t bestD = 0;
			for (size_t k = 0; k < slots.size(); ++k)
			{
				const Slot &s = slots[k];
				if (s.used >= cap) { continue; }
				if (s.kind == Kind::HOUSE && !modoil::isHouseOccupant(d)) { continue; }
				const int64_t dd = dist2(d->pos.x, d->pos.y, world_coord(s.tx) + TILE_UNITS / 2, world_coord(s.ty) + TILE_UNITS / 2);
				if (dd > maxDist2) { continue; }
				if (best < 0 || dd < bestD) { best = static_cast<int>(k); bestD = dd; }
			}
			if (best < 0) { continue; }
			Slot &s = slots[static_cast<size_t>(best)];
			sendTo(d, slotPos(s, s.used));
			++s.used;
			done[i] = true;
			++sent;
		}
	}
	if (left != nullptr)
	{
		for (size_t i = 0; i < droids.size(); ++i) { if (!done[i]) { left->push_back(droids[i]); } }
	}
	return sent;
}
} // namespace

namespace
{
bool sandbagWall(const STRUCTURE *s, unsigned player)
{
	if (s == nullptr || s->died || s->pStructureType == nullptr || s->status != SS_BUILT || s->pStructureType->infantryPassable) { return false; }
	if (s->player != player && !aiCheckAlliances(s->player, player)) { return false; }
	const STRUCTURE_TYPE t = s->pStructureType->type;
	if (t != REF_WALL && t != REF_WALLCORNER && t != REF_DEFENSE) { return false; }
	return s->pStructureType->id.toUtf8().find("Sandbag") != std::string::npos;
}

/// Richtung zum Gegner von p aus: naechster sichtbarer Gegner (Einheit/Bauwerk) in 25 Feldern, sonst weg von der eigenen Basis
bool enemyDirection(unsigned player, const Vector2i &p, double &ex, double &ey)
{
	constexpr int SEE = 25 * DIST_TILE;
	int64_t best = static_cast<int64_t>(SEE) * SEE;
	bool have = false;
	for (unsigned q = 0; q < MAX_PLAYERS; ++q)
	{
		if (q == player || aiCheckAlliances(player, q)) { continue; }
		auto look = [&](const BASE_OBJECT *o) {
			if (o == nullptr || o->died || o->visible[player] < UBYTE_MAX) { return; }
			const int64_t dx = o->pos.x - p.x, dy = o->pos.y - p.y, dd = dx * dx + dy * dy;
			if (dd < best) { best = dd; ex = static_cast<double>(dx); ey = static_cast<double>(dy); have = true; }
		};
		for (const DROID *e : gameWorld.objects.droids[q]) { look(e); }
		for (const STRUCTURE *e : gameWorld.objects.structures[q]) { look(e); }
	}
	if (have) { return true; }
	int64_t hx = 0, hy = 0, n = 0;
	for (const STRUCTURE *st : gameWorld.objects.structures[player])
	{
		if (st->died || st->pStructureType == nullptr || st->status != SS_BUILT) { continue; }
		const STRUCTURE_TYPE t = st->pStructureType->type;
		if (t == REF_HQ || t == REF_FACTORY || t == REF_CYBORG_FACTORY || t == REF_POWER_GEN || t == REF_RESEARCH) { hx += st->pos.x; hy += st->pos.y; ++n; }
	}
	if (n == 0) { return false; }
	ex = static_cast<double>(p.x - hx / n);
	ey = static_cast<double>(p.y - hy / n);
	return ex != 0.0 || ey != 0.0;
}
} // namespace

/// (30.11.) steht der Infanterist dicht an einer eigenen/verbuendeten Sandsackmauer (Deckung an der Langseite)?
static bool behindSandbags(const DROID *d)
{
	if (d == nullptr) { return false; }
	const int tx = map_coord(d->pos.x), ty = map_coord(d->pos.y);
	const int64_t near2 = static_cast<int64_t>(DIST_TILE * 9 / 10) * (DIST_TILE * 9 / 10);
	for (int y = ty - 2; y <= ty + 2; ++y)
	{
		for (int x = tx - 2; x <= tx + 2; ++x)
		{
			if (!tileOnMap(gameWorld.map, x, y)) { continue; }
			const MAPTILE *t = mapTile(gameWorld.map, x, y);
			if (t == nullptr || t->psObject == nullptr || t->psObject->type != OBJ_STRUCTURE) { continue; }
			const STRUCTURE *s = static_cast<const STRUCTURE *>(t->psObject);
			if (sandbagWall(s, d->player) && dist2(s->pos.x, s->pos.y, d->pos.x, d->pos.y) <= near2) { return true; }
		}
	}
	return false;
}

bool isCoverWall(const BASE_OBJECT *obj, const DROID *dominant)
{
	if (obj == nullptr || dominant == nullptr || obj->type != OBJ_STRUCTURE || !modoil::isInfantry(dominant)) { return false; }
	return sandbagWall(static_cast<const STRUCTURE *>(obj), dominant->player);
}

bool coverAtWall(unsigned player, const STRUCTURE *wall, bool queued)
{
	if (player >= MAX_PLAYERS || !sandbagWall(wall, player)) { return false; }
	std::vector<DROID *> droids;
	for (DROID *d : gameWorld.objects.droids[player])
	{
		if (d->selected && !d->died && modoil::isInfantry(d)) { droids.push_back(d); }
	}
	if (droids.empty()) { return false; }
	// zusammenhaengende Sandsack-Abschnitte (Mittelpunkte hoechstens gut ein Feld auseinander), hoechstens 40
	std::vector<const STRUCTURE *> segs{wall};
	for (size_t i = 0; i < segs.size() && segs.size() < 40; ++i)
	{
		for (const unsigned q : {player})
		{
			for (const STRUCTURE *s : gameWorld.objects.structures[q])
			{
				if (std::find(segs.begin(), segs.end(), s) != segs.end() || !sandbagWall(s, player)) { continue; }
				if (dist2(s->pos.x, s->pos.y, segs[i]->pos.x, segs[i]->pos.y) <= static_cast<int64_t>(DIST_TILE * 3 / 2) * (DIST_TILE * 3 / 2)) { segs.push_back(s); }
			}
		}
	}
	// Laengsrichtung: aus den Nachbarabschnitten, sonst aus der Drehung der Mauer (0/180 Grad = entlang x)
	double ax = 0.0, ay = 0.0;
	for (const STRUCTURE *s : segs)
	{
		if (s == wall) { continue; }
		double dx = s->pos.x - wall->pos.x, dy = s->pos.y - wall->pos.y;
		if (std::abs(dx) >= std::abs(dy)) { if (dx < 0) { dx = -dx; dy = -dy; } } else { if (dy < 0) { dx = -dx; dy = -dy; } }
		ax += dx; ay += dy;
	}
	if (std::abs(ax) < 1.0 && std::abs(ay) < 1.0)
	{
		const bool alongX = ((wall->rot.direction + 0x2000) & 0x4000) == 0;
		ax = alongX ? 1.0 : 0.0; ay = alongX ? 0.0 : 1.0;
	}
	{
		const double L = std::sqrt(ax * ax + ay * ay);
		ax /= L; ay /= L;
	}
	// Seite: vom Gegner abgewandt; ohne Gegner und Basis die Seite, auf der die meisten Infanteristen schon stehen
	double nx = -ay, ny = ax;
	double ex = 0.0, ey = 0.0;
	if (enemyDirection(player, wall->pos.xy(), ex, ey))
	{
		if (nx * ex + ny * ey > 0.0) { nx = -nx; ny = -ny; }
	}
	else
	{
		double side = 0.0;
		for (const DROID *d : droids) { side += nx * (d->pos.x - wall->pos.x) + ny * (d->pos.y - wall->pos.y); }
		if (side < 0.0) { nx = -nx; ny = -ny; }
	}
	// Plaetze: dicht hinter jedem Abschnitt, zwei nebeneinander (Ecken einer); nur freie, begehbare Felder
	struct Place { Vector2i p; int64_t key; };
	std::vector<Place> places;
	const double back = DIST_TILE / 2.0 + 22.0;
	for (const STRUCTURE *s : segs)
	{
		const bool corner = s->pStructureType->type == REF_WALLCORNER;
		for (int k = corner ? 0 : -1; k <= (corner ? 0 : 1); k += 2)
		{
			const double along = corner ? 0.0 : k * (DIST_TILE / 4.0);
			const Vector2i p(static_cast<int>(s->pos.x + nx * back + ax * along), static_cast<int>(s->pos.y + ny * back + ay * along));
			if (!worldOnMap(gameWorld.map, p.x, p.y) || fpathBlockingTile(gameWorld.map, map_coord(p.x), map_coord(p.y), PROPULSION_TYPE_LEGGED)) { continue; }
			places.push_back({p, dist2(p.x, p.y, wall->pos.x, wall->pos.y)});
		}
	}
	if (places.empty()) { return false; }
	std::sort(places.begin(), places.end(), [](const Place &a, const Place &b) { return a.key != b.key ? a.key < b.key : (a.p.x != b.p.x ? a.p.x < b.p.x : a.p.y < b.p.y); });
	// die naechsten Plaetze an der angeklickten Stelle; jeder Infanterist (der naechste zuerst) nimmt den naechsten freien davon.
	// Mehr Infanteristen als Plaetze: die uebrigen stellen sich in einer zweiten Reihe dahinter auf.
	const size_t firstRow = std::min(places.size(), droids.size());
	std::vector<Vector2i> targets;
	for (size_t i = 0; i < firstRow; ++i) { targets.push_back(places[i].p); }
	for (size_t i = firstRow; i < droids.size(); ++i)
	{
		const Vector2i &f = places[(i - firstRow) % places.size()].p;
		const int row = static_cast<int>((i - firstRow) / places.size()) + 1;
		targets.emplace_back(static_cast<int>(f.x + nx * 40.0 * row), static_cast<int>(f.y + ny * 40.0 * row));
	}
	std::sort(droids.begin(), droids.end(), [&](const DROID *a, const DROID *b) {
		const int64_t da = dist2(a->pos.x, a->pos.y, wall->pos.x, wall->pos.y), db = dist2(b->pos.x, b->pos.y, wall->pos.x, wall->pos.y);
		return da != db ? da < db : a->id < b->id;
	});
	std::vector<bool> used(targets.size(), false);
	for (DROID *d : droids)
	{
		int best = -1;
		int64_t bestD = 0;
		for (size_t k = 0; k < targets.size(); ++k)
		{
			if (used[k]) { continue; }
			const int64_t dd = dist2(d->pos.x, d->pos.y, targets[k].x, targets[k].y);
			if (best < 0 || dd < bestD) { best = static_cast<int>(k); bestD = dd; }
		}
		if (best < 0) { break; }
		used[static_cast<size_t>(best)] = true;
		const DroidOrder o(DORDER_MOVE, targets[static_cast<size_t>(best)]);
		sendDroidInfo(d, o, queued, currentOrderSource());   // wie ein Spielerbefehl (mit Shift angehaengt)
	}
	return true;
}

bool distributeOnNetwork(unsigned player, const STRUCTURE *start)
{
	if (player >= MAX_PLAYERS || start == nullptr) { return false; }
	std::vector<DROID *> droids;
	for (DROID *d : gameWorld.objects.droids[player])
	{
		if (d->selected && !d->died && modoil::isInfantry(d)) { droids.push_back(d); }
	}
	if (droids.size() < 2) { return false; }   // ein einzelner Mann: normaler Befehl
	const int sx = map_coord(start->pos.x), sy = map_coord(start->pos.y);
	if (!ownTrenchTile(player, sx, sy)) { return false; }
	// zusammenhaengendes Grabennetz (8 Nachbarn)
	std::vector<Slot> slots;
	std::set<std::pair<int, int>> seen;
	std::queue<std::pair<int, int>> q;
	q.push({sx, sy});
	seen.insert({sx, sy});
	while (!q.empty() && static_cast<int>(slots.size()) < NETWORK_MAX_TILES)
	{
		const auto c = q.front();
		q.pop();
		slots.push_back(Slot{c.first, c.second, Kind::TRENCH, 0});
		for (int dy = -1; dy <= 1; ++dy)
		{
			for (int dx = -1; dx <= 1; ++dx)
			{
				if (dx == 0 && dy == 0) { continue; }
				const std::pair<int, int> n(c.first + dx, c.second + dy);
				if (seen.count(n) != 0 || !ownTrenchTile(player, n.first, n.second)) { continue; }
				seen.insert(n);
				q.push(n);
			}
		}
	}
	// wer am naechsten am angeklickten Graben ist, sucht sich zuerst einen Platz
	const int cx = start->pos.x, cy = start->pos.y;
	std::sort(droids.begin(), droids.end(), [&](const DROID *a, const DROID *b) {
		const int64_t da = dist2(a->pos.x, a->pos.y, cx, cy), db = dist2(b->pos.x, b->pos.y, cx, cy);
		return da != db ? da < db : a->id < b->id;
	});
	std::vector<DROID *> left;
	const int sent = assign(droids, slots, 3, INT64_MAX, &left);
	for (DROID *d : left) { sendTo(d, Vector2i(cx, cy)); }   // Netz voll: zum angeklickten Graben
	if (player == selectedPlayer)
	{
		char msg[160];
		snprintf(msg, sizeof(msg), _("Trench network: %d infantry spread over %d trench positions"), sent, static_cast<int>(slots.size()));
		addConsoleMessage(msg, DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
	}
	return true;
}

int takeCover(unsigned player)
{
	if (player >= MAX_PLAYERS) { return 0; }
	std::vector<DROID *> droids;
	bool anySelected = false;
	for (DROID *d : gameWorld.objects.droids[player])
	{
		if (d->selected && !d->died && modoil::isInfantry(d)) { anySelected = true; break; }
	}
	std::map<std::pair<int, int>, int> inCover;   // schon besetzte Felder (zaehlen als belegt)
	for (DROID *d : gameWorld.objects.droids[player])
	{
		if (d->died || !modoil::isInfantry(d) || (anySelected && !d->selected)) { continue; }
		const int tx = map_coord(d->pos.x), ty = map_coord(d->pos.y);
		const bool covered = modoil::droidInTrench(d) || modterrain::droidInCover(d);
		if (covered && (d->order.type == DORDER_NONE || d->order.type == DORDER_GUARD || d->order.type == DORDER_HOLD))
		{
			inCover[{tx, ty}]++;   // sitzt schon in Deckung - bleibt
			continue;
		}
		droids.push_back(d);
	}
	if (droids.empty())
	{
		if (player == selectedPlayer) { addConsoleMessage(_("Take cover: all infantry is already in cover"), DEFAULT_JUSTIFY, SYSTEM_MESSAGE); }
		return 0;
	}
	// Suchbereich: rund um alle Infanteristen
	int x0 = INT32_MAX, y0 = INT32_MAX, x1 = INT32_MIN, y1 = INT32_MIN;
	for (const DROID *d : droids)
	{
		x0 = std::min(x0, map_coord(d->pos.x)); y0 = std::min(y0, map_coord(d->pos.y));
		x1 = std::max(x1, map_coord(d->pos.x)); y1 = std::max(y1, map_coord(d->pos.y));
	}
	x0 = std::max(1, x0 - COVER_RANGE_TILES); y0 = std::max(1, y0 - COVER_RANGE_TILES);
	x1 = std::min(gameWorld.map.width - 2, x1 + COVER_RANGE_TILES); y1 = std::min(gameWorld.map.height - 2, y1 + COVER_RANGE_TILES);
	std::vector<Slot> slots;
	for (int y = y0; y <= y1; ++y)
	{
		for (int x = x0; x <= x1; ++x)
		{
			Kind k = Kind::TRENCH;
			if (ownTrenchTile(player, x, y)) { k = Kind::TRENCH; }
			else if (houseTile(x, y)) { k = Kind::HOUSE; }
			else if (modterrain::tileGivesCover(x, y)) { k = Kind::CRATER; }
			else { continue; }
			Slot s{x, y, k, 0};
			const auto it = inCover.find({x, y});
			if (it != inCover.end()) { s.used = it->second; }
			slots.push_back(s);
		}
	}
	// Graeben zuerst (beste Deckung), dann Haeuser, dann Krater - innerhalb gleicher Art der naechste Platz
	std::stable_sort(slots.begin(), slots.end(), [](const Slot &a, const Slot &b) { return static_cast<int>(a.kind) < static_cast<int>(b.kind); });
	std::sort(droids.begin(), droids.end(), [](const DROID *a, const DROID *b) { return a->id < b->id; });
	const int64_t range = static_cast<int64_t>(world_coord(COVER_RANGE_TILES));
	int sent = 0;
	// erst nur Graeben, dann Graeben + Haeuser, dann alles - so fuellen sich zuerst die besten Stellungen in Reichweite
	for (int stage = 0; stage < 3 && !droids.empty(); ++stage)
	{
		std::vector<Slot> pool;
		std::vector<size_t> idx;
		for (size_t k = 0; k < slots.size(); ++k)
		{
			if (static_cast<int>(slots[k].kind) <= stage) { pool.push_back(slots[k]); idx.push_back(k); }
		}
		if (pool.empty()) { continue; }
		std::vector<DROID *> left;
		sent += assign(droids, pool, 2, range * range, &left);
		for (size_t k = 0; k < pool.size(); ++k) { slots[idx[k]].used = pool[k].used; }
		droids.swap(left);
	}
	if (player == selectedPlayer)
	{
		char msg[160];
		if (sent > 0)
		{
			snprintf(msg, sizeof(msg), _("Take cover: %d infantry moving to trenches, pits and buildings"), sent);
		}
		else
		{
			snprintf(msg, sizeof(msg), "%s", _("Take cover: no free trenches, pits or buildings nearby"));
		}
		addConsoleMessage(msg, DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
	}
	return sent;
}
void tick()
{
	if (!modclock::every(1000, 0)) { return; }   // einmal je Spielsekunde
	constexpr int SEE = 9 * DIST_TILE;   // Weltmass (auch im feinen Raster gleich weit)
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		if (gameWorld.objects.droids[p].empty()) { continue; }
		int64_t hx = 0, hy = 0, n = 0;
		bool baseDone = false;
		for (DROID *d : gameWorld.objects.droids[p])
		{
			if (d->died || !modoil::isInfantry(d) || d->action != DACTION_NONE) { continue; }
			if (d->order.type != DORDER_NONE && d->order.type != DORDER_GUARD && d->order.type != DORDER_HOLD) { continue; }
			if (!(modoil::droidInTrench(d) || modterrain::droidInCover(d) || behindSandbags(d))) { continue; }
			if (!baseDone)
			{
				baseDone = true;
				for (const STRUCTURE *st : gameWorld.objects.structures[p])
				{
					if (st->died || st->pStructureType == nullptr || st->status != SS_BUILT) { continue; }
					const STRUCTURE_TYPE t = st->pStructureType->type;
					if (t == REF_HQ || t == REF_FACTORY || t == REF_CYBORG_FACTORY || t == REF_POWER_GEN || t == REF_RESEARCH) { hx += st->pos.x; hy += st->pos.y; ++n; }
				}
			}
			// Ziel: naechster sichtbarer Gegner in der Naehe, sonst weg von der Basis
			int tx = 0, ty = 0;
			bool have = false;
			int64_t best = static_cast<int64_t>(SEE) * SEE;
			for (unsigned q = 0; q < MAX_PLAYERS; ++q)
			{
				if (q == p || aiCheckAlliances(p, q)) { continue; }
				for (const DROID *e : gameWorld.objects.droids[q])
				{
					if (e->died || e->visible[p] < UBYTE_MAX) { continue; }
					const int64_t dx = e->pos.x - d->pos.x, dy = e->pos.y - d->pos.y, dd = dx * dx + dy * dy;
					if (dd < best) { best = dd; tx = static_cast<int>(dx); ty = static_cast<int>(dy); have = true; }
				}
			}
			if (!have)
			{
				if (n == 0) { continue; }
				tx = static_cast<int>(d->pos.x - hx / n); ty = static_cast<int>(d->pos.y - hy / n);
				if (tx == 0 && ty == 0) { continue; }
			}
			const uint16_t want = iAtan2(tx, ty);
			const int16_t diff = static_cast<int16_t>(want - d->rot.direction);
			const int step = std::clamp<int>(diff, -DEG(60), DEG(60));
			if (std::abs(step) < DEG(3)) { continue; }
			d->rot.direction = static_cast<uint16_t>(d->rot.direction + step);
		}
	}
}

int leaveCover(unsigned player)
{
	if (player >= MAX_PLAYERS) { return 0; }
	// Basis: Mittel aus Hauptquartier, Fabriken, Kraftwerken, Forschung (sonst aller Einheiten)
	int64_t hx = 0, hy = 0, n = 0;
	for (const STRUCTURE *st : gameWorld.objects.structures[player])
	{
		if (st->died || st->pStructureType == nullptr || st->status != SS_BUILT) { continue; }
		const STRUCTURE_TYPE t = st->pStructureType->type;
		if (t == REF_HQ || t == REF_FACTORY || t == REF_CYBORG_FACTORY || t == REF_POWER_GEN || t == REF_RESEARCH) { hx += st->pos.x; hy += st->pos.y; ++n; }
	}
	bool anySelected = false;
	for (const DROID *d : gameWorld.objects.droids[player]) { if (d->selected && !d->died && modoil::isInfantry(d)) { anySelected = true; break; } }
	std::vector<DROID *> out;
	for (DROID *d : gameWorld.objects.droids[player])
	{
		if (d->died || !modoil::isInfantry(d) || (anySelected && !d->selected)) { continue; }
		const bool inCover = modoil::droidInTrench(d) || modterrain::droidInCover(d) || modoil::isHouseOccupant(d);
		if (!inCover) { continue; }
		out.push_back(d);
	}
	int sent = 0;
	for (size_t i = 0; i < out.size(); ++i)
	{
		DROID *d = out[i];
		double dx = 0.0, dy = 1.0;
		if (n > 0)
		{
			dx = static_cast<double>(hx / n - d->pos.x); dy = static_cast<double>(hy / n - d->pos.y);
			const double L = std::sqrt(dx * dx + dy * dy);
			if (L < 1.0) { dx = 0.0; dy = 1.0; } else { dx /= L; dy /= L; }
		}
		// gut zwei Felder Richtung Basis, seitlich etwas versetzt (nicht alle auf einen Punkt)
		const double side = (static_cast<int>(i % 5) - 2) * 0.35 * TILE_UNITS;
		const int tx = d->pos.x + static_cast<int>(dx * 2.3 * DIST_TILE - dy * side);
		const int ty = d->pos.y + static_cast<int>(dy * 2.3 * DIST_TILE + dx * side);
		if (!worldOnMap(gameWorld.map, tx, ty)) { continue; }
		orderDroidLoc(d, DORDER_MOVE, static_cast<UDWORD>(tx), static_cast<UDWORD>(ty), ModeQueue);
		++sent;
	}
	if (player == selectedPlayer)
	{
		char msg[128];
		if (sent > 0) { snprintf(msg, sizeof(msg), _("Leave cover: %d infantry leave their positions"), sent); }
		else { snprintf(msg, sizeof(msg), "%s", _("Leave cover: no infantry in cover")); }
		addConsoleMessage(msg, DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
	}
	return sent;
}
} // namespace modcover
