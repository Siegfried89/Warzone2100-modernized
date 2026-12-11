// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Schuetzenpanzer (siehe modapc.h)
#include "modapc.h"
#include "modcybpower.h"

#include <algorithm>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "lib/framework/frame.h"
#include "lib/framework/trig.h"
#include "lib/gamelib/gtime.h"

#include "console.h"
#include "droid.h"
#include "game_world.h"
#include "map.h"
#include "modlayer.h"
#include "modoil.h"
#include "modrail.h"
#include "modfactech.h"
#include "multiplay.h"
#include "objmem.h"
#include "template.h"
#include "lib/netplay/netplay.h"
#include "lib/netplay/sync_debug.h"
#include "order.h"
#include "orderdef.h"
#include "stats.h"
#include "modextparts.h"

namespace modapc
{
namespace
{
constexpr int BOARD_R = DIST_TILE * 13 / 10;
std::map<uint32_t, std::vector<uint32_t>> s_load;    // Transporter -> Insassen (Einstiegsreihenfolge = Sitzplatz)
std::unordered_map<uint32_t, uint32_t> s_seat;       // Insasse -> Transporter
std::unordered_map<uint32_t, uint32_t> s_wantBoat;   // (11.12.) Infanterie -> Landungsboot, zu dem sie geschickt wurde (bis zum Einsteigen)

DROID *findDroid(uint32_t id)
{
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (DROID *d : gameWorld.objects.droids[p]) { if (d->id == id && !d->died) { return d; } }
	}
	return nullptr;
}

bool isWagon(const DROID *d)
{
	const BODY_STATS *b = d != nullptr ? d->getBodyStats() : nullptr;
	return b != nullptr && b->id.startsWith("TrainWagonTroop");
}

/// (Nutzer 11.12. 03:54 "Neue Einheit: Higgins Boot-like Landungsboote (aber in scifi). Platz fuer 30 sehr eng aneinanderstehende
/// Infanteristen oder wieviel? Cyborgs."): Landungsboot (Rumpf "ModLandingCraft", landingcraft_gen.py) - 30 Plaetze, Infanterie UND Cyborgs
bool isBoat(const DROID *d)
{
	const BODY_STATS *b = d != nullptr ? d->getBodyStats() : nullptr;
	return b != nullptr && b->id.startsWith("ModLandingCraft");
}

/// Sitzplatz k im offenen Laderaum (hinten): zwei Reihen zu vier, quer leicht versetzt; Weltkoordinaten
Vector3i seatPos(const DROID *apc, int k)
{
	if (isBoat(apc))
	{
		// Truppenraum: 3 nebeneinander (x -9/0/+9), 10 hintereinander von der Bugrampe bis zum Heckaufbau (z -49 .. +32), dicht an dicht
		const int right = ((k % 3) - 1) * 9;
		const int along = 49 - (k / 3) * 9;                 // vorwaerts gemessen (Modell vorn = -z)
		const int fx = iSinR(apc->rot.direction, 1024), fy = iCosR(apc->rot.direction, 1024);
		const int rx = fy, ry = -fx;
		return Vector3i(apc->pos.x + (rx * right + fx * along) / 1024, apc->pos.y + (ry * right + fy * along) / 1024, apc->pos.z + 4);
	}
	if (modcybpower::isCybTransport(apc))
	{
		// (06.12.) Cyborgtransporter: geschlossene Transportbox - die Cyborgs sitzen unsichtbar im Kasten (zwei Reihen zu vier, eng)
		const int side = (k % 2 == 0) ? -1 : 1;
		const int row = k / 2;
		const int right = side * 6;
		const int back = -6 + row * 6;
		const int fx = iSinR(apc->rot.direction, 1024), fy = iCosR(apc->rot.direction, 1024);
		const int rx = fy, ry = -fx;
		return Vector3i(apc->pos.x + (rx * right - fx * back) / 1024, apc->pos.y + (ry * right - fy * back) / 1024, apc->pos.z + 3);
	}
	if (isWagon(apc))
	{
		// (21.11.) Truppenwaggon: zwei Reihen zu fuenf entlang des Wagens auf den Laengsbaenken; (15:48) Wagen x1,8 und auf dem hoeheren
		// Gleisdamm (trains.py: Bankoberkante 27 ueber dem Boden)
		const int side = (k % 2 == 0) ? -1 : 1;
		const int row = k / 2;
		const int right = side * 10;
		const int along = 32 - row * 16;                    // vorn -> hinten
		const int fx = iSinR(apc->rot.direction, 1024), fy = iCosR(apc->rot.direction, 1024);
		const int rx = fy, ry = -fx;
		return Vector3i(apc->pos.x + (rx * right + fx * along) / 1024, apc->pos.y + (ry * right + fy * along) / 1024, apc->pos.z + 25);
	}
	const int side = (k % 2 == 0) ? -1 : 1;
	const int row = k / 2;                                  // 0 = vorn im Laderaum
	const int right = side * 9;
	const int back = 4 + row * 9;                           // hinter der Rumpfmitte (das Fahrerhaus ist vorn)
	const int fx = iSinR(apc->rot.direction, 1024), fy = iCosR(apc->rot.direction, 1024);   // vorwaerts
	const int rx = fy, ry = -fx;                                                             // seitwaerts
	return Vector3i(apc->pos.x + (rx * right - fx * back) / 1024, apc->pos.y + (ry * right - fy * back) / 1024, apc->pos.z + 9);
}

// (Wunsch 06.12. "Mannschaftstransporter (gelbe Trucks mit Box, 8 Infanterie) starten voll beladen"): ein neuer Mannschafts-Lkw
// (Rumpf ScavAPCNexus - aus der Fabrik, vom Skript oder aus der Test-Leiste) kommt gleich mit voller Besatzung: Infanterie der Fraktion
// seines Spielers (sonst irgendeine), sitzt sofort im Laderaum. Nur in den ersten Sekunden nach dem Bau (nach dem Laden eines Spielstands
// sind alle Lkw aelter - keine doppelte Besatzung).
bool isCrewTruck(const DROID *d)
{
	const BODY_STATS *b = d != nullptr ? d->getBodyStats() : nullptr;
	return b != nullptr && b->id.startsWith("ScavAPCNexus");
}

std::unordered_set<uint32_t> s_crewed;   // schon besetzte neue Lkw (nur fuer die ersten Sekunden)

const DROID_TEMPLATE *crewTemplate(unsigned player)
{
	const int fac = static_cast<int>(NetPlay.players[player].faction);
	DROID_TEMPLATE *any = nullptr, *own = nullptr;
	enumerateTemplates(static_cast<int>(player), [&](DROID_TEMPLATE *t) {
		if (t == nullptr || t->droidType != DROID_PERSON) { return true; }
		if (any == nullptr) { any = t; }
		if (modfactech::templateFaction(t) == fac) { own = t; return false; }
		return true;
	});
	return own != nullptr ? own : any;
}

void dismount(DROID *d, const DROID *apc, int k)
{
	s_seat.erase(d->id);
	s_wantBoat.erase(d->id);
	d->flags.set(OBJECT_FLAG_UNSELECTABLE, false);
	int wx = d->pos.x, wy = d->pos.y;
	if (apc != nullptr)
	{
		// hinter dem Fahrzeug absitzen, Reihe neben Reihe
		const int fx = iSinR(apc->rot.direction, 1024), fy = iCosR(apc->rot.direction, 1024);
		int back = 70 + (k / 4) * 28, right = ((k % 4) - 1) * 26 - 13;
		if (isWagon(apc))
		{
			// (21.11.) Waggon: hinter ihm haengt der naechste Wagen - neben dem Damm absitzen, links und rechts entlang des Wagens
			right = ((k % 2 == 0) ? -1 : 1) * (56 + (k / 10) * 22);
			back = -36 + ((k / 2) % 5) * 18;
		}
		wx = apc->pos.x + (fy * right - fx * back) / 1024;
		wy = apc->pos.y + (-fx * right - fy * back) / 1024;
	}
	if (apc != nullptr && isBoat(apc))
	{
		// Landungsboot: ueber die Bugrampe an Land - erstes Landfeld voraus (bis 4 Kacheln), dort in Reihen zu fuenf aufgefaechert
		const int fx = iSinR(apc->rot.direction, 1024), fy = iCosR(apc->rot.direction, 1024);
		const int rx = fy, ry = -fx;
		int land = -1;
		for (int step = 0; step <= 4 * 4 && land < 0; ++step)
		{
			const int along = 64 + step * (DIST_TILE / 4);
			const int tx = map_coord(apc->pos.x + fx * along / 1024), ty = map_coord(apc->pos.y + fy * along / 1024);
			if (tx < 1 || ty < 1 || tx >= gameWorld.map.width - 1 || ty >= gameWorld.map.height - 1) { break; }
			if (terrainType(mapTile(gameWorld.map, tx, ty)) != TER_WATER && terrainType(mapTile(gameWorld.map, tx, ty)) != TER_CLIFFFACE) { land = along; }
		}
		if (land < 0) { land = 64; }   // kein Ufer in Sicht: am Bug absitzen (wie bisher)
		const int along = land + 20 + (k / 5) * 22;
		const int right = ((k % 5) - 2) * 22;
		wx = apc->pos.x + (rx * right + fx * along) / 1024;
		wy = apc->pos.y + (ry * right + fy * along) / 1024;
	}
	wx = std::clamp(wx, TILE_UNITS, world_coord(gameWorld.map.width - 1) - 1);
	wy = std::clamp(wy, TILE_UNITS, world_coord(gameWorld.map.height - 1) - 1);
	droidSetPosition(d, gameWorld.map, wx, wy);
}
} // namespace

bool isApc(const DROID *d)
{
	if (d == nullptr) { return false; }
	const BODY_STATS *b = d->getBodyStats();
	if (b != nullptr && (b->id.startsWith("ScavAPC") || b->id.startsWith("TrainWagonTroop") || b->id.startsWith("CybTransport")
	                     || b->id.startsWith("ModLandingCraft"))) { return true; }
	return modextparts::troopSeats(d) > 0;   // (07.12. E11) Truppenabteil als Anbauteil
}

int capacity(const DROID *d)
{
	if (isWagon(d)) { return 10; }
	if (isBoat(d)) { return 30; }   // (11.12.) Landungsboot
	const BODY_STATS *b = d != nullptr ? d->getBodyStats() : nullptr;
	if (b != nullptr && (b->id.startsWith("ScavAPC") || b->id.startsWith("CybTransport"))) { return CAPACITY; }   // (06.12.) Cyborgtransporter: 8 wie der Schuetzenpanzer
	return std::min(CAPACITY, modextparts::troopSeats(d));   // (07.12. E11) je Truppenabteil 4 Mann, hoechstens 8
}

bool aboard(const SIMPLE_OBJECT *o)
{
	return o != nullptr && !s_seat.empty() && s_seat.count(o->id) != 0;
}

uint32_t carrier(const SIMPLE_OBJECT *o)
{
	if (o == nullptr || s_seat.empty()) { return 0; }
	const auto it = s_seat.find(o->id);
	return it == s_seat.end() ? 0 : it->second;
}

int load(const DROID *apc)
{
	if (apc == nullptr) { return 0; }
	const auto it = s_load.find(apc->id);
	return it == s_load.end() ? 0 : static_cast<int>(it->second.size());
}

void tick()
{
	// (06.12.) neue Mannschafts-Lkw besetzen (erst sammeln, dann bauen: nicht in die Liste schreiben, waehrend sie durchlaufen wird)
	std::vector<DROID *> newTrucks;
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (DROID *apc : gameWorld.objects.droids[p])
		{
			if (apc->died || !isCrewTruck(apc) || gameTime - apc->born > 1500 || s_crewed.count(apc->id) != 0) { continue; }
			newTrucks.push_back(apc);
		}
	}
	for (DROID *apc : newTrucks)
	{
		s_crewed.insert(apc->id);
		const DROID_TEMPLATE *t = crewTemplate(apc->player);
		if (t == nullptr) { continue; }
		std::vector<uint32_t> &crew = s_load[apc->id];
		const bool oldMulti = bMultiMessages;
		bMultiMessages = false;
		for (int k = static_cast<int>(crew.size()); k < capacity(apc); ++k)
		{
			const Vector3i sp = seatPos(apc, k);
			DROID *d = buildDroid(gameWorld, const_cast<DROID_TEMPLATE *>(t), static_cast<UDWORD>(sp.x), static_cast<UDWORD>(sp.y), apc->player, false, nullptr, apc->rot);
			if (d == nullptr) { break; }
			addDroid(d, gameWorld.objects.droids);
			d->selected = false;
			d->flags.set(OBJECT_FLAG_UNSELECTABLE, true);
			modlayer::assignLayer(d, modlayer::layerOf(apc));
			s_seat[d->id] = apc->id;
			crew.push_back(d->id);
		}
		bMultiMessages = oldMulti;
		syncDebug("modapc: crew truck %u filled (%zu)", apc->id, crew.size());
	}
	if (s_crewed.size() > 256) { s_crewed.clear(); }
	// Transporter suchen: Absitz-Wunsch (Zweitbefehl-Bit), Einsteigen, Insassen mitfuehren
	std::vector<uint32_t> liveApcs;
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (DROID *apc : gameWorld.objects.droids[p])
		{
			if (apc->died || !isApc(apc)) { continue; }
			liveApcs.push_back(apc->id);
			std::vector<uint32_t> &crew = s_load[apc->id];
			// Absitzen (Knopf in der Rosette: Zweitbefehl DSO_MINECLEAR auf dem Transporter, danach hier zurueckgesetzt)
			if ((apc->secondaryOrder & DSS_MINECLEAR_MASK) != 0)
			{
				apc->secondaryOrder &= ~static_cast<UDWORD>(DSS_MINECLEAR_MASK);
				apc->secondaryOrderPending &= ~static_cast<uint32_t>(DSS_MINECLEAR_MASK);
				for (size_t k = 0; k < crew.size(); ++k)
				{
					DROID *d = findDroid(crew[k]);
					if (d != nullptr) { dismount(d, apc, static_cast<int>(k)); }
					else { s_seat.erase(crew[k]); }
				}
				if (p == selectedPlayer && !crew.empty()) { addConsoleMessage(_("APC: infantry dismounted"), DEFAULT_JUSTIFY, SYSTEM_MESSAGE); }
				crew.clear();
			}
			// Einsteigen: eigene Infanterie, die zum Transporter will (begleiten oder hingeschickt) und angekommen ist
			const size_t cap = static_cast<size_t>(capacity(apc));
			if (crew.size() < cap)
			{
				for (DROID *d : gameWorld.objects.droids[p])
				{
					if (crew.size() >= cap) { break; }
					if (d->died || aboard(d) || !modoil::isInfantry(d) || !modlayer::canInteract(d, apc)) { continue; }
					if (!isBoat(apc) && modcybpower::isCybTransport(apc) != (d->droidType != DROID_PERSON)) { continue; }   // (06.12.) Cyborgtransporter: nur Cyborgs; (11.12.) Boot: beide
					if (isBoat(apc) && d->order.type == DORDER_GUARD && d->order.psObj == apc) { s_wantBoat[d->id] = apc->id; }   // zum Boot geschickt
					const int boardR = isBoat(apc) ? BOARD_R * 3 : BOARD_R;   // (11.12.) Boot liegt im Wasser, die Truppen stehen am Ufer
					if (iHypot(d->pos.xy() - apc->pos.xy()) > boardR) { continue; }
					// (21.11.) Zug: Infanterie auf die Lok geklickt -> steigt in einen Truppenwaggon dieses Zuges
					const bool follow = d->order.type == DORDER_GUARD && (d->order.psObj == apc
					                    || (d->order.psObj != nullptr && d->order.psObj->type == OBJ_DROID && modrail::isLoco(static_cast<const DROID *>(d->order.psObj))
					                        && modrail::locoOf(apc) == d->order.psObj->id));
					const bool sent = (d->order.type == DORDER_MOVE || d->order.type == DORDER_SCOUT) && iHypot(d->order.pos - apc->pos.xy()) <= boardR;
					// (11.12.) Boot im Wasser: das Begleiten endet am Ufer (das Ziel ist unerreichbar, die Engine loescht es) - wer dann am Ufer
					// beim Boot wartet, steigt ein
					// (nur wer zum Boot geschickt wurde - untaetige Infanterie bewacht sonst auch ihren Platz am Ufer und stiege nach dem Absitzen gleich wieder ein)
					const auto want = s_wantBoat.find(d->id);
					const bool shore = isBoat(apc) && want != s_wantBoat.end() && want->second == apc->id && d->order.type == DORDER_GUARD && d->order.psObj == nullptr
					                   && iHypot(d->order.pos - apc->pos.xy()) <= boardR;
					if (!follow && !sent && !shore) { continue; }
					orderDroid(d, DORDER_STOP, ModeImmediate);
					d->selected = false;
					d->flags.set(OBJECT_FLAG_UNSELECTABLE, true);
					s_seat[d->id] = apc->id;
					s_wantBoat.erase(d->id);
					crew.push_back(d->id);
				}
			}
			// Insassen stehen im Laderaum und fahren mit; wer einen neuen Befehl bekommt, steigt aus
			for (size_t k = 0; k < crew.size();)
			{
				DROID *d = findDroid(crew[k]);
				if (d == nullptr) { s_seat.erase(crew[k]); crew.erase(crew.begin() + static_cast<std::ptrdiff_t>(k)); continue; }
				if (d->order.type != DORDER_NONE && d->order.type != DORDER_STOP && d->order.type != DORDER_HOLD && !isHumanPlayer(static_cast<int>(p)))
				{
					// (22.11.) Computer-Spieler: ihre Skript-KI gibt "untaetigen" Einheiten laufend Befehle - deren Insassen steigen nur auf den
					// Absitz-Befehl aus (modai: Zug am Ziel), der fremde Befehl wird verworfen
					orderDroid(d, DORDER_STOP, ModeImmediate);
				}
				else if (isBoat(apc) && d->order.type == DORDER_GUARD && d->order.psObj == nullptr)
				{
					// (11.12.) im Landungsboot (auf dem Wasser) setzt die Engine untaetiger Infanterie "Platz bewachen" - das ist kein neuer Befehl
					// (sonst stiegen alle sofort wieder aus); still stehen lassen
					orderDroid(d, DORDER_STOP, ModeImmediate);
				}
				else if (d->order.type != DORDER_NONE && d->order.type != DORDER_STOP && d->order.type != DORDER_HOLD)
				{
					// neuer Befehl: absitzen (der Befehl selbst bleibt und wird danach ausgefuehrt)
					DroidOrder keep = d->order;
					dismount(d, apc, static_cast<int>(k));
					crew.erase(crew.begin() + static_cast<std::ptrdiff_t>(k));
					orderDroidBase(d, &keep);
					continue;
				}
				const Vector3i sp = seatPos(apc, static_cast<int>(k));
				d->pos = sp;
				d->rot = apc->rot;
				d->sMove.speed = 0;
				++k;
			}
		}
	}
	// zerstoerte Transporter: alle springen ab (stehen dort, wo der Laderaum war)
	for (auto it = s_load.begin(); it != s_load.end();)
	{
		if (std::find(liveApcs.begin(), liveApcs.end(), it->first) != liveApcs.end()) { ++it; continue; }
		for (size_t k = 0; k < it->second.size(); ++k)
		{
			DROID *d = findDroid(it->second[k]);
			if (d != nullptr) { dismount(d, nullptr, static_cast<int>(k)); }
			else { s_seat.erase(it->second[k]); }
		}
		it = s_load.erase(it);
	}
}

void reset()
{
	s_wantBoat.clear();
	s_load.clear();
	s_seat.clear();
	s_crewed.clear();
}

void saveFull(std::vector<int64_t> &out)
{
	for (const auto &kv : s_load)
	{
		for (const uint32_t occ : kv.second) { out.push_back(10); out.push_back(kv.first); out.push_back(occ); }   // Reihenfolge = Sitzplatz
	}
}

void loadFull(const std::vector<int64_t> &in)
{
	for (size_t i = 0; i + 3 <= in.size(); i += 3)
	{
		if (in[i] != 10) { continue; }
		const uint32_t apc = static_cast<uint32_t>(in[i + 1]), occ = static_cast<uint32_t>(in[i + 2]);
		DROID *d = findDroid(occ);
		if (d == nullptr || s_seat.count(occ) != 0) { continue; }   // Insasse gibt es nicht mehr: weglassen
		s_load[apc].push_back(occ);
		s_seat[occ] = apc;
		d->selected = false;
		d->flags.set(OBJECT_FLAG_UNSELECTABLE, true);
	}
}
}
