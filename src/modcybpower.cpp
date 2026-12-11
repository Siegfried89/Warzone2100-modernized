// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 06.12.): Strom fuer Cyborgs - siehe modcybpower.h
#include "modcybpower.h"
#include "modapc.h"
#include "modclock.h"
#include "modcombot.h"
#include "modcontrol.h"
#include "modcable3d.h"
#include "modgrid.h"
#include "modlayer.h"

#include "lib/framework/frame.h"
#include "lib/framework/fixedpoint.h"
#include "lib/framework/math_ext.h"
#include "lib/framework/trig.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/netplay/sync_debug.h"
#include "console.h"
#include "droid.h"
#include "game_world.h"
#include "map.h"
#include "multiplay.h"
#include "objmem.h"
#include "order.h"
#include "orderdef.h"
#include "stats.h"
#include "statsdef.h"
#include "structure.h"

#include <algorithm>
#include <unordered_map>
#include <vector>

namespace modcybpower
{
namespace
{
constexpr unsigned TICK_MS = 500;
constexpr int CHARGE_RANGE = 300 * DIST_TILE;          // volle Ladung: 300 Kacheln Fussweg
constexpr int LOW_CHARGE = CHARGE_RANGE / 4;           // darunter: Blitz
constexpr int MIN_SPEED_PERCENT = 20;                  // leere Batterie: Mindesttempo
// (Nutzer 10.12. 22:26 "Recharge fuer Cyborgs dauert laenger"): Kasten/Umspannwerk voll in 22 s (vorher 8), im Transporter in 30 s (vorher 12)
constexpr int CHARGE_PER_TICK = CHARGE_RANGE / 44;     // Kasten/Umspannwerk: voll in 22 Sekunden
constexpr int CHARGE_PER_TICK_INSIDE = CHARGE_RANGE / 60;   // im Transporter: voll in 30 Sekunden
constexpr int SUB_RADIUS = 3 * DIST_TILE;              // Laden am Umspannwerk
constexpr int BOX_RADIUS = 2 * DIST_TILE;              // Laden am Stromkasten
constexpr int BOX_SUPPLY = 6 * CHARGE_RANGE;           // ein Kasten: 6 volle Ladungen
constexpr int TRANSPORT_BATTERY = 8 * CHARGE_RANGE;    // Transporter: 8 volle Ladungen
constexpr int TRANSPORT_RECHARGE = CHARGE_RANGE / 4;   // je Schritt am Umspannwerk
constexpr int TRANSPORT_HOME_RADIUS = 4 * DIST_TILE;   // dort laedt er und bekommt neue Kaesten
constexpr int BOXES_PER_TRANSPORT = 2;
constexpr unsigned TRIP_TIMEOUT_MS = 300000;

struct State
{
	int charge = CHARGE_RANGE;
	int lastX = 0, lastY = 0;
	bool havePos = false;
	bool trip = false;
	bool board = false;            // Fahrt zum Cyborgtransporter (begleiten - modapc laesst ihn einsteigen)
	int originX = 0, originY = 0, goalX = 0, goalY = 0;
	unsigned since = 0, nextAllowed = 0;
	unsigned stillSince = 0;       // (06.12.) nur Anzeige: seit wann er stillsteht (das Ladekabel liegt nur im Stand)
};

struct Transport
{
	int battery = TRANSPORT_BATTERY;
	int boxes = BOXES_PER_TRANSPORT;
};

struct Cable
{
	uint32_t droid = 0;
	unsigned player = 0;
	int sx = 0, sy = 0;
	int layer = 0;
};

std::unordered_map<uint32_t, State> s_state;          // Cyborg -> Ladung
std::unordered_map<uint32_t, Transport> s_transport;  // Cyborgtransporter -> Batterie, Kaesten
std::unordered_map<uint32_t, int> s_box;              // Stromkasten -> Vorrat (fehlt = voll)
std::vector<Cable> s_cables;                          // Anzeige: wer gerade am Kabel laedt

bool built(const STRUCTURE *s)
{
	return s != nullptr && !s->died && s->status == SS_BUILT && s->pStructureType != nullptr;
}

int boxSupply(const STRUCTURE *s)
{
	const auto it = s_box.find(s->id);
	return it == s_box.end() ? BOX_SUPPLY : it->second;
}

/// Ladestelle "daheim": Umspannwerk; KI ohne Umspannwerk: Cyborgfabrik und Hauptquartier
bool homeSource(const STRUCTURE *s, bool aiFallback)
{
	if (!built(s)) { return false; }
	if (modgrid::isSubstation(s->pStructureType)) { return true; }
	return aiFallback && (s->pStructureType->type == REF_CYBORG_FACTORY || s->pStructureType->type == REF_HQ);
}

bool hasSubstation(unsigned player)
{
	for (const STRUCTURE *s : gameWorld.objects.structures[player]) { if (built(s) && modgrid::isSubstation(s->pStructureType)) { return true; } }
	return false;
}

int64_t dist2(int ax, int ay, int bx, int by)
{
	const int64_t dx = ax - bx, dy = ay - by;
	return dx * dx + dy * dy;
}

STRUCTURE_STATS *boxStats()
{
	for (unsigned i = 0; i < numStructureStats; i++)
	{
		if (isBox(&asStructureStats[i])) { return &asStructureStats[i]; }
	}
	return nullptr;
}

bool tileFree(int tx, int ty)
{
	if (tx < 1 || ty < 1 || tx >= gameWorld.map.width - 1 || ty >= gameWorld.map.height - 1) { return false; }
	MAPTILE *t = mapTile(gameWorld.map, tx, ty);
	return t != nullptr && !TileIsOccupied(t) && terrainType(t) != TER_WATER && terrainType(t) != TER_CLIFFFACE;
}

/// Stromkasten hinter dem Transporter absetzen (freies Feld, das dem Punkt 1,5 Felder hinter ihm am naechsten ist)
bool dropBox(DROID *t)
{
	STRUCTURE_STATS *st = boxStats();
	if (st == nullptr) { return false; }
	const int bx = t->pos.x - iSinR(t->rot.direction, DIST_TILE * 3 / 2), by = t->pos.y - iCosR(t->rot.direction, DIST_TILE * 3 / 2);
	const int cx = map_coord(t->pos.x), cy = map_coord(t->pos.y);
	int bestX = -1, bestY = -1;
	int64_t bestD = INT64_MAX;
	for (int dy = -2; dy <= 2; ++dy)
	{
		for (int dx = -2; dx <= 2; ++dx)
		{
			if (!tileFree(cx + dx, cy + dy)) { continue; }
			const int wx = world_coord(cx + dx) + TILE_UNITS / 2, wy = world_coord(cy + dy) + TILE_UNITS / 2;
			if (dist2(wx, wy, t->pos.x, t->pos.y) < static_cast<int64_t>(TILE_UNITS) * TILE_UNITS / 2) { continue; }   // nicht unter dem Fahrzeug
			const int64_t d = dist2(wx, wy, bx, by);
			if (d < bestD) { bestD = d; bestX = cx + dx; bestY = cy + dy; }
		}
	}
	if (bestX < 0) { return false; }
	STRUCTURE *box = buildStructureDir(gameWorld, st, static_cast<UDWORD>(world_coord(bestX) + TILE_UNITS / 2), static_cast<UDWORD>(world_coord(bestY) + TILE_UNITS / 2),
	                                   t->rot.direction, t->player, false, generateSynchronisedObjectId(), false, true, true);
	if (box == nullptr) { return false; }
	box->status = SS_BUILT;
	buildingComplete(box, gameWorld);
	modlayer::assignLayer(box, modlayer::layerOf(t));
	s_box[box->id] = BOX_SUPPLY;
	return true;
}

bool mayAutoTrip(const DROID *d)
{
	switch (d->order.type)
	{
	case DORDER_RTR:
	case DORDER_RTB:
	case DORDER_RECYCLE:
	case DORDER_EMBARK:
	case DORDER_DISEMBARK:
		return false;
	default:
		return true;
	}
}

void say(const char *msg)
{
	addConsoleMessage(msg, DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
}
} // namespace

bool usesCharge(const DROID *d)
{
	if (d == nullptr || d->died || d->player >= MAX_PLAYERS) { return false; }
	switch (d->droidType)
	{
	case DROID_CYBORG:
	case DROID_CYBORG_SUPER:
	case DROID_CYBORG_CONSTRUCT:
	case DROID_CYBORG_REPAIR:
		break;
	default:
		return false;
	}
	if (modcombot::isModular(d)) { return false; }
	const PROPULSION_STATS *p = d->getPropulsionStats();
	return p != nullptr && p->propulsionType == PROPULSION_TYPE_LEGGED;
}

int permille(const DROID *d)
{
	if (!usesCharge(d)) { return -1; }
	const auto it = s_state.find(d->id);
	const int c = it == s_state.end() ? CHARGE_RANGE : it->second.charge;
	return std::clamp(static_cast<int>(static_cast<int64_t>(c) * 1000 / CHARGE_RANGE), 0, 1000);
}

int speedPercent(const DROID *d)
{
	if (s_state.empty()) { return 100; }
	const auto it = s_state.find(d->id);
	if (it == s_state.end() || it->second.charge > 0) { return 100; }
	return usesCharge(d) ? MIN_SPEED_PERCENT : 100;
}

bool low(const DROID *d)
{
	const auto it = s_state.find(d->id);
	return it != s_state.end() && it->second.charge < LOW_CHARGE && usesCharge(d);
}

bool isBox(const STRUCTURE_STATS *psStats)
{
	return psStats != nullptr && psStats->id.startsWith("A0CybPowerBox");
}

bool isCybTransport(const DROID *d)
{
	const BODY_STATS *b = d != nullptr ? d->getBodyStats() : nullptr;
	return b != nullptr && b->id.startsWith("CybTransport");
}

int batteryPermille(const DROID *t)
{
	if (!isCybTransport(t)) { return -1; }
	const auto it = s_transport.find(t->id);
	const int b = it == s_transport.end() ? TRANSPORT_BATTERY : it->second.battery;
	return std::clamp(static_cast<int>(static_cast<int64_t>(b) * 1000 / TRANSPORT_BATTERY), 0, 1000);
}

int boxesLeft(const DROID *t)
{
	if (!isCybTransport(t)) { return 0; }
	const auto it = s_transport.find(t->id);
	return it == s_transport.end() ? BOXES_PER_TRANSPORT : it->second.boxes;
}

int boxPermille(const STRUCTURE *s)
{
	if (s == nullptr || !isBox(s->pStructureType)) { return -1; }
	return std::clamp(static_cast<int>(static_cast<int64_t>(boxSupply(s)) * 1000 / BOX_SUPPLY), 0, 1000);
}

void tick(GameWorld &world)
{
	if (!modclock::every(TICK_MS, 230)) { return; }
	// Cyborgtransporter-Rumpf: frei, sobald der Spieler eine fertige Cyborgfabrik hat
	static const BODY_STATS *s_tbFor = nullptr;
	static int s_tbIdx = -1;
	if (s_tbFor != asBodyStats.data()) { s_tbFor = asBodyStats.data(); s_tbIdx = getCompFromName(COMP_BODY, WzString::fromUtf8("CybTransportBody")); }
	if (s_tbIdx >= 0)
	{
		for (unsigned p = 0; p < MAX_PLAYERS; p++)
		{
			UBYTE &state = apCompLists[p][COMP_BODY][s_tbIdx];
			if (state == AVAILABLE || state == REDUNDANT) { continue; }
			for (const STRUCTURE *s : world.objects.structures[p])
			{
				if (built(s) && s->pStructureType->type == REF_CYBORG_FACTORY) { state = AVAILABLE; syncDebug("modcybpower: player %u transporter body", p); break; }
			}
		}
	}
	std::unordered_map<uint32_t, bool> seenDroid, seenTransport, seenBox;
	s_cables.clear();
	for (unsigned p = 0; p < MAX_PLAYERS; p++)
	{
		const bool aiFallback = !isHumanPlayer(static_cast<int>(p)) && !hasSubstation(p);
		std::vector<const STRUCTURE *> homes, boxes;
		for (const STRUCTURE *s : world.objects.structures[p])
		{
			if (homeSource(s, aiFallback)) { homes.push_back(s); }
			else if (built(s) && isBox(s->pStructureType)) { boxes.push_back(s); seenBox[s->id] = true; }
		}
		// ---- Cyborgtransporter: daheim aufladen und neue Kaesten; Kasten absetzen (Zweitbefehl DSO_ARTILLERY, danach zurueckgesetzt)
		for (DROID *t : world.objects.droids[p])
		{
			if (t->died || !isCybTransport(t)) { continue; }
			seenTransport[t->id] = true;
			Transport &tr = s_transport[t->id];
			for (const STRUCTURE *h : homes)
			{
				if (!modlayer::canInteract(t, h) || dist2(t->pos.x, t->pos.y, h->pos.x, h->pos.y) > static_cast<int64_t>(TRANSPORT_HOME_RADIUS) * TRANSPORT_HOME_RADIUS) { continue; }
				tr.battery = std::min(TRANSPORT_BATTERY, tr.battery + TRANSPORT_RECHARGE);
				tr.boxes = BOXES_PER_TRANSPORT;
				break;
			}
			if ((t->secondaryOrder & DSS_ARTY_MASK) != 0)
			{
				t->secondaryOrder &= ~static_cast<UDWORD>(DSS_ARTY_MASK);
				t->secondaryOrderPending &= ~static_cast<uint32_t>(DSS_ARTY_MASK);
				if (tr.boxes <= 0)
				{
					if (p == selectedPlayer) { say(_("Cyborg transporter: no power boxes left - restock at a substation")); }
				}
				else if (dropBox(t))
				{
					tr.boxes--;
					if (p == selectedPlayer) { say(_("Cyborg transporter: power box set down")); }
				}
				else if (p == selectedPlayer) { say(_("Cyborg transporter: no room for a power box here")); }
			}
		}
		// ---- Cyborgs
		for (DROID *d : world.objects.droids[p])
		{
			if (!usesCharge(d)) { continue; }
			seenDroid[d->id] = true;
			State &st = s_state[d->id];
			const uint32_t carrier = modapc::carrier(d);
			// Verbrauch = gelaufener Weg (nicht, wenn er im Transporter mitfaehrt)
			if (st.havePos && carrier == 0)
			{
				const int moved = iHypot(d->pos.x - st.lastX, d->pos.y - st.lastY);
				if (moved > 0 && moved < 8 * DIST_TILE) { st.charge = std::max(0, st.charge - moved); }
				if (moved > 6) { st.stillSince = gameTime; }   // (06.12.) kleines Zurechtruecken zaehlt nicht als Losgehen
			}
			else { st.stillSince = gameTime; }
			st.lastX = d->pos.x; st.lastY = d->pos.y; st.havePos = true;

			// Laden
			if (st.charge < CHARGE_RANGE)
			{
				const int need = CHARGE_RANGE - st.charge;
				if (carrier != 0)
				{
					DROID *t = IdToDroid(world.objects, carrier, p);
					if (t != nullptr && isCybTransport(t))
					{
						Transport &tr = s_transport[t->id];
						const int got = std::min({CHARGE_PER_TICK_INSIDE, need, tr.battery});
						tr.battery -= got;
						st.charge += got;
					}
				}
				else
				{
					const STRUCTURE *src = nullptr;
					for (const STRUCTURE *h : homes)
					{
						if (modlayer::canInteract(d, h) && dist2(d->pos.x, d->pos.y, h->pos.x, h->pos.y) <= static_cast<int64_t>(SUB_RADIUS) * SUB_RADIUS) { src = h; break; }
					}
					if (src != nullptr)
					{
						st.charge += std::min(CHARGE_PER_TICK, need);
					}
					else
					{
						for (const STRUCTURE *b : boxes)
						{
							if (!modlayer::canInteract(d, b) || dist2(d->pos.x, d->pos.y, b->pos.x, b->pos.y) > static_cast<int64_t>(BOX_RADIUS) * BOX_RADIUS) { continue; }
							const int supply = boxSupply(b);
							if (supply <= 0) { continue; }
							const int got = std::min({CHARGE_PER_TICK, need, supply});
							s_box[b->id] = supply - got;
							st.charge += got;
							src = b;
							break;
						}
					}
					// (Nutzer 06.12. 22:01 "die Kabel wandern mit dem Cyborg mit, wenn er sich bewegt - sie sollen nur daliegen, wenn er stillsteht")
					if (src != nullptr && gameTime - st.stillSince >= 600)
					{
						Cable c;
						c.droid = d->id; c.player = p; c.sx = src->pos.x; c.sy = src->pos.y; c.layer = modlayer::layerOf(src).index();
						s_cables.push_back(c);
					}
				}
			}

			// Selbstversorgung: zur naechsten Ladestelle und, sobald voll, zurueck
			if (st.trip)
			{
				const bool full = st.charge >= CHARGE_RANGE;
				const bool timedOut = gameTime - st.since > TRIP_TIMEOUT_MS;
				// angekommen = WZ stellt nach dem Fahrbefehl auf "bewachen" (ohne Ziel); zum Transporter: "begleiten" (mit Ziel)
				const bool arrived = d->order.type == DORDER_GUARD && d->order.psObj == nullptr;
				const bool boarding = st.board && d->order.type == DORDER_GUARD && d->order.psObj != nullptr;
				bool taken = d->order.type != DORDER_MOVE && d->order.type != DORDER_NONE && !arrived && !boarding;
				if (!st.board && d->order.type == DORDER_MOVE && dist2(d->order.pos.x, d->order.pos.y, st.goalX, st.goalY) > static_cast<int64_t>(2 * DIST_TILE) * (2 * DIST_TILE)) { taken = true; }
				if (st.board && arrived) { taken = true; }   // Transporter weg/voll: aufgeben, spaeter neu suchen
				if (carrier != 0) { st.trip = false; }   // eingestiegen: laedt dort, der Spieler setzt ihn ab
				else if (full || timedOut || taken)
				{
					st.trip = false;
					if (taken || timedOut) { st.nextAllowed = gameTime + 30000; }
					else if (dist2(st.originX, st.originY, d->pos.x, d->pos.y) > static_cast<int64_t>(6 * DIST_TILE) * (6 * DIST_TILE))
					{
						orderDroidLoc(d, DORDER_MOVE, st.originX, st.originY, ModeImmediate);
					}
				}
			}
			else if (st.charge == 0 && carrier == 0 && gameTime >= st.nextAllowed && mayAutoTrip(d) && !modcontrol::manual(d))
			{
				// naechste Ladestelle: Umspannwerk, Kasten mit Vorrat oder Cyborgtransporter mit Batterie und freiem Platz
				int64_t bestD = INT64_MAX;
				int gx = 0, gy = 0;
				bool board = false, found = false;
				DROID *boardOn = nullptr;
				for (const STRUCTURE *h : homes)
				{
					const int64_t dd = dist2(d->pos.x, d->pos.y, h->pos.x, h->pos.y);
					if (dd < bestD) { bestD = dd; gx = h->pos.x; gy = h->pos.y; board = false; found = true; }
				}
				for (const STRUCTURE *b : boxes)
				{
					if (boxSupply(b) <= 0) { continue; }
					const int64_t dd = dist2(d->pos.x, d->pos.y, b->pos.x, b->pos.y);
					if (dd < bestD) { bestD = dd; gx = b->pos.x; gy = b->pos.y; board = false; found = true; }
				}
				for (DROID *t : world.objects.droids[p])
				{
					if (t->died || !isCybTransport(t) || batteryPermille(t) <= 0 || modapc::load(t) >= modapc::capacity(t) || !modlayer::canInteract(d, t)) { continue; }
					const int64_t dd = dist2(d->pos.x, d->pos.y, t->pos.x, t->pos.y);
					if (dd < bestD) { bestD = dd; gx = t->pos.x; gy = t->pos.y; board = true; found = true; boardOn = t; }
				}
				if (found)
				{
					const int dx = gx - d->pos.x, dy = gy - d->pos.y;
					const int len = std::max(1, iHypot(dx, dy));
					if (board)
					{
						st.goalX = gx; st.goalY = gy;   // genau zum Transporter: dort steigt er ein (modapc)
					}
					else
					{
						if (len <= DIST_TILE * 3 / 2) { continue; }   // steht schon an der Ladestelle
						st.goalX = gx - dx * DIST_TILE / len;          // ein Feld vor der Ladestelle
						st.goalY = gy - dy * DIST_TILE / len;
					}
					st.originX = d->pos.x; st.originY = d->pos.y;
					st.since = gameTime;
					st.trip = true;
					st.board = board && boardOn != nullptr;
					if (st.board) { orderDroidObj(d, DORDER_GUARD, boardOn, ModeImmediate); }   // begleiten: modapc laesst ihn einsteigen
					else { orderDroidLoc(d, DORDER_MOVE, st.goalX, st.goalY, ModeImmediate); }
				}
			}
		}
	}
	for (auto it = s_state.begin(); it != s_state.end();) { it = seenDroid.count(it->first) ? std::next(it) : s_state.erase(it); }
	for (auto it = s_transport.begin(); it != s_transport.end();) { it = seenTransport.count(it->first) ? std::next(it) : s_transport.erase(it); }
	for (auto it = s_box.begin(); it != s_box.end();) { it = seenBox.count(it->first) ? std::next(it) : s_box.erase(it); }
}

void reportCables()
{
	for (const Cable &c : s_cables)
	{
		const DROID *d = IdToDroid(gameWorld.objects, c.droid, c.player);
		if (d == nullptr || d->died || modlayer::hiddenInView(d) || !d->visibleForLocalDisplay()) { continue; }
		modcable3d::wantCyborg(c.droid, c.player, Vector3i(c.sx, c.sy, map_Height(gameWorld.map, c.sx, c.sy)), c.layer);
	}
}

void reset()
{
	s_state.clear();
	s_transport.clear();
	s_box.clear();
	s_cables.clear();
}

// Spielstand: Tripel (Art, Kennung, Wert) - 1 Cyborg-Ladung, 2 Transporter-Batterie, 3 Transporter-Kaesten, 4 Kasten-Vorrat
void saveState(std::vector<int> &out)
{
	out.clear();
	std::vector<std::pair<uint32_t, int>> a;
	for (const auto &kv : s_state) { if (kv.second.charge < CHARGE_RANGE) { a.emplace_back(kv.first, kv.second.charge); } }
	std::sort(a.begin(), a.end());
	for (const auto &e : a) { out.push_back(1); out.push_back(static_cast<int>(e.first)); out.push_back(e.second); }
	std::vector<std::pair<uint32_t, Transport>> t(s_transport.begin(), s_transport.end());
	std::sort(t.begin(), t.end(), [](const auto &x, const auto &y) { return x.first < y.first; });
	for (const auto &e : t)
	{
		out.push_back(2); out.push_back(static_cast<int>(e.first)); out.push_back(e.second.battery);
		out.push_back(3); out.push_back(static_cast<int>(e.first)); out.push_back(e.second.boxes);
	}
	std::vector<std::pair<uint32_t, int>> b(s_box.begin(), s_box.end());
	std::sort(b.begin(), b.end());
	for (const auto &e : b) { out.push_back(4); out.push_back(static_cast<int>(e.first)); out.push_back(e.second); }
}

void loadState(const std::vector<int> &in)
{
	reset();
	for (size_t i = 0; i + 3 <= in.size(); i += 3)
	{
		const uint32_t id = static_cast<uint32_t>(in[i + 1]);
		const int v = in[i + 2];
		switch (in[i])
		{
		case 1: { State &st = s_state[id]; st.charge = std::clamp(v, 0, CHARGE_RANGE); st.havePos = false; break; }
		case 2: s_transport[id].battery = std::clamp(v, 0, TRANSPORT_BATTERY); break;
		case 3: s_transport[id].boxes = std::clamp(v, 0, BOXES_PER_TRANSPORT); break;
		case 4: s_box[id] = std::clamp(v, 0, BOX_SUPPLY); break;
		default: break;
		}
	}
}
}
