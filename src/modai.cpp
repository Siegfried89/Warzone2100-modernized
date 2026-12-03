// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Computer-Spieler benutzen die Mod-Systeme - siehe modai.h
#include "modai.h"
#include "modspacemap.h"   // (02.12.) Weltraumkarten

#include "lib/framework/frame.h"
#include "lib/framework/fixedpoint.h"
#include "lib/gamelib/gtime.h"
#include "lib/netplay/netplay.h"
#include "ai.h"
#include "droid.h"
#include "game_world.h"
#include "map.h"
#include "modbuild.h"
#include "modfuel.h"
#include "modlayer.h"
#include "modlayermap.h"
#include "modrocket.h"
#include "modtunnel.h"
#include "group.h"
#include "modlayerdig.h"
#include "modapc.h"
#include "modoil.h"
#include "modrail.h"
#include "multiplay.h"
#include "objmem.h"
#include "order.h"
#include "power.h"
#include "random.h"
#include "stats.h"
#include "structure.h"
#include "template.h"

#include <algorithm>
#include <string>
#include <vector>

namespace modai
{
namespace
{
constexpr unsigned CYCLE_MS = 20000;            // jede KI denkt alle 20 s nach (gestaffelt)
constexpr unsigned FORTIFY_EVERY_MS = 240000;   // Befestigungsbau hoechstens alle 4 min
constexpr unsigned ORBIT_EVERY_MS = 45000;

unsigned s_next[MAX_PLAYERS] = {};
unsigned s_nextFortify[MAX_PLAYERS] = {};
unsigned s_nextOrbit[MAX_PLAYERS] = {};

bool isAI(unsigned p)
{
	if (p >= MAX_PLAYERS || p >= static_cast<unsigned>(game.maxPlayers)) { return false; }
	if (static_cast<int>(p) == scavengerPlayer()) { return false; }
	return !isHumanPlayer(static_cast<int>(p)) && NetPlay.players[p].ai >= 0 && !NetPlay.players[p].isSpectator;
}

STRUCTURE_STATS *available(unsigned p, const char *id)
{
	const int idx = getStructStatFromName(WzString::fromUtf8(id));
	if (idx < 0 || apStructTypeLists[p] == nullptr || apStructTypeLists[p][idx] != AVAILABLE) { return nullptr; }
	return &asStructureStats[idx];
}

STRUCTURE_STATS *availableOfType(unsigned p, STRUCTURE_TYPE t, const char *exclude = nullptr)
{
	for (unsigned i = 0; i < numStructureStats; i++)
	{
		if (asStructureStats[i].type != t || apStructTypeLists[p] == nullptr || apStructTypeLists[p][i] != AVAILABLE) { continue; }
		if (exclude != nullptr && asStructureStats[i].id.toUtf8().find(exclude) != std::string::npos) { continue; }
		return &asStructureStats[i];
	}
	return nullptr;
}

bool baseCenter(GameWorld &w, unsigned p, Vector2i &out)
{
	const STRUCTURE *best = nullptr;
	for (const STRUCTURE *s : w.objects.structures[p])
	{
		if (s->died || s->status != SS_BUILT || modlayer::layerOf(s) != modlayer::SURFACE) { continue; }
		if (s->pStructureType->type == REF_HQ) { best = s; break; }
		if (best == nullptr && (s->pStructureType->type == REF_FACTORY || s->pStructureType->type == REF_POWER_GEN)) { best = s; }
	}
	if (best == nullptr) { return false; }
	out = best->pos.xy();
	return true;
}

DROID *idleTruck(GameWorld &w, unsigned p)
{
	for (DROID *d : w.objects.droids[p])
	{
		if (d->died || !d->isConstructionDroid() || modlayer::layerOf(d) != modlayer::SURFACE) { continue; }
		if (d->order.type == DORDER_NONE && d->action == DACTION_NONE && !modbuild::isInfantryBuilder(d)) { return d; }
	}
	return nullptr;
}

/// freier Bauplatz (mit einem Feld Luft rundherum) in Spiralen um die Mitte
bool findSpot(GameWorld &w, unsigned p, STRUCTURE_STATS *st, const Vector2i &center, int minR, int maxR, Vector2i &out)
{
	const int cx = map_coord(center.x), cy = map_coord(center.y);
	const Vector2i size = st->size(0);
	for (int r = minR; r <= maxR; r++)
	{
		for (int k = 0; k < 8 * r; k++)
		{
			// Startpunkt je Ring gewuerfelt, damit nicht alle KIs gleich bauen
			const int q = (k + static_cast<int>(gameRand(static_cast<uint32_t>(8 * r)))) % (8 * r);
			int dx, dy;
			if (q < 2 * r) { dx = -r + q; dy = -r; }
			else if (q < 4 * r) { dx = r; dy = -r + (q - 2 * r); }
			else if (q < 6 * r) { dx = r - (q - 4 * r); dy = r; }
			else { dx = -r; dy = r - (q - 6 * r); }
			const int tx = cx + dx, ty = cy + dy;
			if (tx < 3 || ty < 3 || tx + size.x + 3 >= w.map.width || ty + size.y + 3 >= w.map.height) { continue; }
			bool free = true;
			for (int y = ty - 1; y <= ty + size.y && free; y++)
			{
				for (int x = tx - 1; x <= tx + size.x && free; x++) { free = !TileIsOccupied(mapTile(w.map, x, y)); }
			}
			if (!free) { continue; }
			const Vector2i wp(world_coord(tx) + world_coord(size.x) / 2, world_coord(ty) + world_coord(size.y) / 2);
			if (validLocation(w, st, wp, 0, p, true)) { out = wp; return true; }
		}
	}
	return false;
}

bool hasStructure(GameWorld &w, unsigned p, STRUCTURE_TYPE t, const char *exclude = nullptr)
{
	for (const STRUCTURE *s : w.objects.structures[p])
	{
		if (s->died || s->pStructureType->type != t) { continue; }
		if (exclude != nullptr && s->pStructureType->id.toUtf8().find(exclude) != std::string::npos) { continue; }
		return true;
	}
	return false;
}

/// (02.12.) Weltraumkarten: dort gibt es keine Panzerfabriken (modspacemap) - die KI baut Cyborgfabriken (1, ab 6 Bohrtuermen 2, ab 12 3)
bool trySpaceFactory(GameWorld &w, unsigned p, const Vector2i &base)
{
	if (!modspacemap::active()) { return false; }
	int have = 0, derricks = 0;
	for (const STRUCTURE *s : w.objects.structures[p])
	{
		if (s->died) { continue; }
		if (s->pStructureType->type == REF_CYBORG_FACTORY) { have++; }
		else if (s->pStructureType->type == REF_RESOURCE_EXTRACTOR) { derricks++; }
	}
	const int want = 1 + (derricks >= 6 ? 1 : 0) + (derricks >= 12 ? 1 : 0);
	STRUCTURE_STATS *st = nullptr;
	if (have >= want)
	{
		// (03.12.) danach eine Raumschiff-Werft (ab 4 Bohrtuermen)
		bool yard = false;
		for (const STRUCTURE *s : w.objects.structures[p]) { if (!s->died && s->pStructureType->shipyard) { yard = true; break; } }
		if (yard || derricks < 4) { return false; }
		st = available(p, "A0SpaceYard");
		if (st == nullptr) { return false; }
	}
	else
	{
		st = available(p, "A0CyborgFactory");
		if (st == nullptr) { st = availableOfType(p, REF_CYBORG_FACTORY); }
	}
	if (st == nullptr || getPower(p) < static_cast<int>(st->powerToBuild)) { return false; }
	DROID *t = idleTruck(w, p);
	// ohne Fabrik gibt es keine Einheiten: dann einen Baumeister von seiner Arbeit abziehen (am liebsten einen, der gerade nicht baut)
	if (t == nullptr && have == 0)
	{
		for (DROID *d : w.objects.droids[p])
		{
			if (d->died || !d->isConstructionDroid() || modbuild::isInfantryBuilder(d)) { continue; }
			if (t == nullptr || (t->action == DACTION_BUILD && d->action != DACTION_BUILD)) { t = d; }
		}
	}
	Vector2i at;
	if (t == nullptr || !findSpot(w, p, st, base, 3, 12, at)) { return false; }
	orderDroidStatsLocDir(t, DORDER_BUILD, st, at.x, at.y, 0, ModeImmediate);
	return true;
}

bool tryFuelStation(GameWorld &w, unsigned p, const Vector2i &base)
{
	if (hasStructure(w, p, REF_REPAIR_FACILITY, "Gantry")) { return false; }
	int vehicles = 0;
	for (const DROID *d : w.objects.droids[p]) { if (modfuel::usesFuel(d)) { vehicles++; } }
	if (vehicles < 4) { return false; }
	STRUCTURE_STATS *st = availableOfType(p, REF_REPAIR_FACILITY, "Gantry");
	if (st == nullptr || getPower(p) < static_cast<int>(st->powerToBuild / 2u)) { return false; }
	DROID *t = idleTruck(w, p);
	Vector2i at;
	if (t == nullptr || !findSpot(w, p, st, base, 4, 12, at)) { return false; }
	orderDroidStatsLocDir(t, DORDER_BUILD, st, at.x, at.y, 0, ModeImmediate);
	return true;
}

bool tryFortify(GameWorld &w, unsigned p, const Vector2i &base)
{
	if (gameTime < s_nextFortify[p] || gameTime < 4 * 60000) { return false; }
	if (getPower(p) < 400) { return false; }
	int trucks = 0;
	for (const DROID *d : w.objects.droids[p]) { if (d->isConstructionDroid() && !d->died) { trucks++; } }
	if (trucks < 3) { return false; }
	DROID *t = idleTruck(w, p);
	if (t == nullptr || !modbuild::canFortify(t)) { return false; }
	s_nextFortify[p] = gameTime + FORTIFY_EVERY_MS;
	const int tier = gameTime < 15 * 60000 ? 1 : (gameTime < 35 * 60000 ? 2 : 3);
	DroidOrder o(DORDER_FORTIFY, base);
	o.direction = static_cast<uint16_t>(tier);
	orderDroidBase(t, &o);
	return true;
}

bool tryOutpost(GameWorld &w, unsigned p, const Vector2i &base)
{
	STRUCTURE_STATS *st = available(p, "A0BaBaOutpost");
	if (st == nullptr || getPower(p) < 250) { return false; }
	for (const STRUCTURE *der : w.objects.structures[p])
	{
		if (der->died || der->status != SS_BUILT || der->pStructureType->type != REF_RESOURCE_EXTRACTOR) { continue; }
		if (iHypot(der->pos.xy() - base) < 16 * DIST_TILE) { continue; }
		bool covered = false;
		for (const STRUCTURE *s : w.objects.structures[p])
		{
			if (!s->died && s->pStructureType->id.toUtf8().rfind("A0BaBaOutpost", 0) == 0 && iHypot(s->pos.xy() - der->pos.xy()) < 8 * DIST_TILE) { covered = true; break; }
		}
		if (covered) { continue; }
		DROID *t = idleTruck(w, p);
		Vector2i at;
		if (t == nullptr || !findSpot(w, p, st, der->pos.xy(), 2, 6, at)) { return false; }
		orderDroidStatsLocDir(t, DORDER_BUILD, st, at.x, at.y, 0, ModeImmediate);
		return true;
	}
	return false;
}

// ---------------------------------------------------------------- Stufe 2 (16.11.): Konzern-Einheiten
// Jede KI gehoert einem MF-Konzern (Spieler-Nr. reihum Rimtech, Mil-Agro, Neuropa) und baut zwischendurch dessen Combot,
// Kampfpanzer und Artillerie (aus templates.json: MFP_<Konzern>, MFTank_<Konzern>, MFArty_<Konzern>). Nur in einer gerade
// untaetigen Fabrik (die Skript-KI fuellt sie sonst selbst), hoechstens ein Auftrag je Runde und KI, hoechstens 14 solche Einheiten.
constexpr unsigned MF_UNITS_MAX = 14;
unsigned s_nextMF[MAX_PLAYERS] = {};

DROID_TEMPLATE *findTemplate(unsigned p, const char *id)
{
	const WzString wid = WzString::fromUtf8(id);
	DROID_TEMPLATE *found = nullptr;
	enumerateTemplates(static_cast<int>(p), [&](DROID_TEMPLATE *t) {
		if (t->id == wid) { found = t; return false; }
		return true;
	});
	return found;
}

/// (02.12.) Weltraumkarten: untaetige Cyborgfabriken der KI bauen Baumeister (bis 4) bzw. den staerksten erforschten Kampf-Cyborg - die
/// Skript-KIs bauen Baueinheiten nur in der Panzerfabrik, und die gibt es im Weltraum nicht
bool trySpaceUnits(GameWorld &w, unsigned p)
{
	if (!modspacemap::active()) { return false; }
	int builders = 0;
	for (const DROID *d : w.objects.droids[p]) { if (!d->died && d->droidType == DROID_CYBORG_CONSTRUCT) { builders++; } }
	bool any = false;
	for (STRUCTURE *s : w.objects.structures[p])
	{
		if (s->died || s->status != SS_BUILT || !s->isIdle()) { continue; }
		const bool yard = s->pStructureType->shipyard;
		if (!yard && s->pStructureType->type != REF_CYBORG_FACTORY) { continue; }
		DROID_TEMPLATE *pick = nullptr;
		if (yard)
		{
			// Raumschiff-Werft: das staerkste baubare Raumschiff
			unsigned best = 0;
			enumerateTemplates(static_cast<int>(p), [&](DROID_TEMPLATE *t) {
				if (t->asParts[COMP_PROPULSION] && t->getPropulsionStats()->spaceDrive && researchedTemplate(t, static_cast<int>(p), true) && validTemplateForFactory(t, s, false))
				{
					const unsigned c = calcTemplatePower(t);
					if (pick == nullptr || c > best) { pick = t; best = c; }
				}
				return true;
			});
		}
		else if (builders < 4)
		{
			pick = findTemplate(p, "Cyb-ComEng");
			if (pick != nullptr && !(researchedTemplate(pick, static_cast<int>(p), true) && validTemplateForFactory(pick, s, false))) { pick = nullptr; }
		}
		if (pick == nullptr && !yard)
		{
			unsigned best = 0;
			enumerateTemplates(static_cast<int>(p), [&](DROID_TEMPLATE *t) {
				if ((t->droidType == DROID_CYBORG || t->droidType == DROID_CYBORG_SUPER) && researchedTemplate(t, static_cast<int>(p), true) && validTemplateForFactory(t, s, false))
				{
					const unsigned c = calcTemplatePower(t);
					if (pick == nullptr || c > best) { pick = t; best = c; }
				}
				return true;
			});
		}
		if (pick == nullptr || getPower(p) < static_cast<int>(calcTemplatePower(pick))) { continue; }
		if (structSetManufacture(s, pick, ModeImmediate))
		{
			any = true;
			if (pick->droidType == DROID_CYBORG_CONSTRUCT) { builders++; }
		}
	}
	return any;
}

bool tryCorpUnits(GameWorld &w, unsigned p)
{
	if (gameTime < s_nextMF[p] || gameTime < 3 * 60000) { return false; }
	static const char *corp[3] = {"Rimtech", "MilAgro", "Neuropa"};
	const std::string c = corp[p % 3];
	const std::string ids[3] = {"MFP_" + c, "MFTank_" + c, "MFArty_" + c};
	unsigned have = 0;
	for (const DROID *d : w.objects.droids[p])
	{
		if (d->died || d->getBodyStats() == nullptr) { continue; }
		const std::string b = d->getBodyStats()->id.toUtf8();
		if (b.rfind("B3MFTank", 0) == 0 || b.rfind("B3MFArty", 0) == 0 || b.rfind("MFT_", 0) == 0) { have++; }
	}
	if (have >= MF_UNITS_MAX) { return false; }
	// Mischung: 3 Combots : 2 Panzer : 1 Artillerie
	static const int pick[6] = {0, 1, 0, 2, 1, 0};
	const int want = pick[(gameTime / CYCLE_MS + p) % 6];
	for (int k = 0; k < 3; k++)
	{
		DROID_TEMPLATE *t = findTemplate(p, ids[(want + k) % 3].c_str());
		if (t == nullptr || !researchedTemplate(t, static_cast<int>(p), true)) { continue; }
		if (getPower(p) < static_cast<int>(calcTemplatePower(t))) { return false; }
		for (STRUCTURE *s : w.objects.structures[p])
		{
			if (s->died || s->status != SS_BUILT || !s->isFactory() || !s->isIdle() || modlayer::layerOf(s) != modlayer::SURFACE) { continue; }
			if (!validTemplateForFactory(t, s, false)) { continue; }
			if (structSetManufacture(s, t, ModeImmediate))
			{
				s_nextMF[p] = gameTime + 50000;
				return true;
			}
		}
	}
	return false;
}

void orbitStrike(GameWorld &w, unsigned p)
{
	if (gameTime < s_nextOrbit[p]) { return; }
	s_nextOrbit[p] = gameTime + ORBIT_EVERY_MS;
	// hat ein Gegner etwas im Orbit?
	BASE_OBJECT *target = nullptr;
	for (unsigned e = 0; e < MAX_PLAYERS && target == nullptr; e++)
	{
		if (e == p || aiCheckAlliances(p, e)) { continue; }
		for (STRUCTURE *s : w.objects.structures[e]) { if (!s->died && modlayer::layerOf(s) == modlayer::ORBIT) { target = s; break; } }
		if (target == nullptr) { for (DROID *d : w.objects.droids[e]) { if (!d->died && modlayer::layerOf(d) == modlayer::ORBIT) { target = d; break; } } }
	}
	std::vector<DROID *> up, there;
	for (DROID *d : w.objects.droids[p])
	{
		if (d->died || !modlayer::isFlier(d) || modlayer::inTransition(d) || d->isTransporter()) { continue; }   // Transporter fliegen nur auf Befehl in den Orbit
		const modlayer::Layer l = modlayer::layerOf(d);
		if (l == modlayer::ORBIT) { there.push_back(d); }
		else if (l == modlayer::SURFACE && d->order.type == DORDER_NONE && (!d->isVtol() || !vtolEmpty(d))) { up.push_back(d); }
	}
	if (target != nullptr && up.size() >= 3)
	{
		// die Haelfte der untaetigen Flieger steigt auf
		for (size_t i = 0; i < up.size() / 2; i++) { modlayer::requestLayer(up[i], modlayer::ORBIT); }
	}
	// Flieger im Orbit: untaetige greifen das naechste Ziel an, ohne Ziel kehren sie zurueck
	for (DROID *d : there)
	{
		if (d->order.type != DORDER_NONE) { continue; }
		if (target != nullptr) { orderDroidObj(d, DORDER_ATTACK, target, ModeImmediate); }
		else { modlayer::requestLayer(d, modlayer::SURFACE); }
	}
}

// ---------------------------------------------------------------- Stufe 3 (17.11. 22:57 "alles abarbeiten"; offen seit 16.11.: KI im
// Untergrund / Solar im Orbit): die KI benutzt die Ebenen und die neuen Kraftwerke.
//  - Wasserkraftwerk am Wasser (hoechstens 2), sobald erforscht
//  - Schacht bei der Basis, ein Lkw faehrt hinunter und baut im Untergrund Uranbergwerke (hoechstens 2); mit Uran ein Atomkraftwerk an der
//    Basis, spaeter den 2. Kuehlturm
//  - Raketensilo, Cyborg-Pioniere (bei Bedarf in der Cyborg-Fabrik gebaut) steigen ein; im Orbit bauen sie Solarpaneele (hoechstens 8)
//    und einen NASDA-Lasersatelliten
// Alles nur mit untaetigen Einheiten, gameRand und Spielzustand (mehrspielersicher), hoechstens ein Auftrag je Bereich und Runde.
unsigned s_nextHydro[MAX_PLAYERS] = {};
unsigned s_nextDown[MAX_PLAYERS] = {};
unsigned s_nextUp[MAX_PLAYERS] = {};

bool idIs(const STRUCTURE *s, const char *prefix)
{
	return s->pStructureType->id.toUtf8().rfind(prefix, 0) == 0;
}

int countOwn(GameWorld &w, unsigned p, const char *prefix, bool builtOnly = false, int layer = -1)
{
	int n = 0;
	for (const STRUCTURE *s : w.objects.structures[p])
	{
		if (s->died || !idIs(s, prefix) || (builtOnly && s->status != SS_BUILT)) { continue; }
		if (layer >= 0 && static_cast<int>(modlayer::layerOf(s)) != layer) { continue; }
		n++;
	}
	return n;
}

STRUCTURE *firstOwn(GameWorld &w, unsigned p, const char *prefix, bool builtOnly)
{
	for (STRUCTURE *s : w.objects.structures[p])
	{
		if (!s->died && idIs(s, prefix) && (!builtOnly || s->status == SS_BUILT)) { return s; }
	}
	return nullptr;
}

bool idleIn(const DROID *d, modlayer::Layer l)
{
	return !d->died && d->isConstructionDroid() && modlayer::layerOf(d) == l && !modlayer::inTransition(d) && !modrocket::aboard(d)
	       && d->order.type == DORDER_NONE && d->action == DACTION_NONE && !modbuild::isInfantryBuilder(d);
}

bool affordable(unsigned p, const STRUCTURE_STATS *st, int reserve = 100)
{
	return getPower(p) >= static_cast<int>(st->powerToBuild) + reserve;
}

/// Bauplatz in der Karte einer anderen Ebene suchen
bool findSpotIn(GameWorld &w, modlayer::Layer l, unsigned p, STRUCTURE_STATS *st, const Vector2i &center, int minR, int maxR, Vector2i &out)
{
	modlayermap::Scope sc(l);
	return findSpot(w, p, st, center, minR, maxR, out);
}

bool tryHydro(GameWorld &w, unsigned p, const Vector2i &base)
{
	if (gameTime < s_nextHydro[p]) { return false; }
	STRUCTURE_STATS *st = available(p, "A0HydroPlant");
	if (st == nullptr || countOwn(w, p, "A0HydroPlant") >= 2 || !affordable(p, st)) { return false; }
	DROID *t = idleTruck(w, p);
	if (t == nullptr) { return false; }
	Vector2i at;
	if (!findSpot(w, p, st, base, 3, 24, at))
	{
		s_nextHydro[p] = gameTime + 180000;   // kein Wasser in der Naehe: erst in 3 min wieder suchen
		return false;
	}
	orderDroidStatsLocDir(t, DORDER_BUILD, st, at.x, at.y, 0, ModeImmediate);
	s_nextHydro[p] = gameTime + 60000;
	return true;
}

bool tryUnderground(GameWorld &w, unsigned p, const Vector2i &base)
{
	if (gameTime < s_nextDown[p] || gameTime < 10 * 60000) { return false; }
	STRUCTURE *shaft = firstOwn(w, p, "A0LayerShaft", false);
	if (shaft == nullptr)
	{
		STRUCTURE_STATS *st = available(p, "A0LayerShaft");
		if (st == nullptr || !affordable(p, st, 300)) { return false; }
		DROID *t = idleTruck(w, p);
		Vector2i at;
		if (t == nullptr || !findSpot(w, p, st, base, 5, 12, at)) { return false; }
		orderDroidStatsLocDir(t, DORDER_BUILD, st, at.x, at.y, 0, ModeImmediate);
		s_nextDown[p] = gameTime + 60000;
		return true;
	}
	if (shaft->status != SS_BUILT || modlayer::layerOf(shaft) != modlayer::SURFACE) { return false; }
	// (19.11.) Uran kommt von Harvestern an den Lavafeldern im Untergrund (das Uranbergwerk gibt es nicht mehr): einen Harvester bauen
	// und durch den Schacht hinunterschicken; unten faehrt er von selbst zum Lavafeld (modlava).
	int harvesters = 0;
	DROID *idleUp = nullptr;
	for (DROID *d : w.objects.droids[p])
	{
		if (d->died || d->getBodyStats() == nullptr || !d->getBodyStats()->id.startsWith("HarvesterBody")) { continue; }
		harvesters++;
		if (idleUp == nullptr && modlayer::layerOf(d) == modlayer::SURFACE && d->order.type == DORDER_NONE) { idleUp = d; }
	}
	if (idleUp != nullptr && modlayer::isPortalTile(static_cast<int>(p), map_coord(shaft->pos.x), map_coord(shaft->pos.y)))
	{
		orderDroidLoc(idleUp, DORDER_MOVE, shaft->pos.x, shaft->pos.y, ModeImmediate);
		s_nextDown[p] = gameTime + 40000;
		return true;
	}
	if (harvesters >= 2) { return false; }
	DROID_TEMPLATE *t = findTemplate(p, "Harvester");
	if (t == nullptr || !researchedTemplate(t, static_cast<int>(p), true) || getPower(p) < static_cast<int>(calcTemplatePower(t)) + 150) { return false; }
	for (STRUCTURE *s : w.objects.structures[p])
	{
		if (s->died || s->status != SS_BUILT || !s->isFactory() || !s->isIdle() || modlayer::layerOf(s) != modlayer::SURFACE) { continue; }
		if (!validTemplateForFactory(t, s, false)) { continue; }
		if (structSetManufacture(s, t, ModeImmediate)) { s_nextDown[p] = gameTime + 60000; return true; }
	}
	return false;
}

bool tryNuclear(GameWorld &w, unsigned p, const Vector2i &base)
{
	// (19.11.) erst wenn ein Harvester im Untergrund Uran schuerft
	bool harvester = false;
	for (const DROID *d : w.objects.droids[p])
	{
		if (!d->died && d->getBodyStats() != nullptr && d->getBodyStats()->id.startsWith("HarvesterBody") && modlayer::layerOf(d) == modlayer::UNDERGROUND) { harvester = true; break; }
	}
	if (!harvester) { return false; }
	STRUCTURE *plant = firstOwn(w, p, "A0NuclearPlant", false);
	if (plant == nullptr)
	{
		STRUCTURE_STATS *st = available(p, "A0NuclearPlant");
		if (st == nullptr || !affordable(p, st, 200)) { return false; }
		DROID *t = idleTruck(w, p);
		Vector2i at;
		if (t == nullptr || !findSpot(w, p, st, base, 4, 14, at)) { return false; }
		orderDroidStatsLocDir(t, DORDER_BUILD, st, at.x, at.y, 0, ModeImmediate);
		return true;
	}
	// 2. Kuehlturm: Ausbau auf das fertige Kraftwerk setzen
	if (plant->status != SS_BUILT || idIs(plant, "A0NuclearPlant2")) { return false; }
	STRUCTURE_STATS *up = available(p, "A0NuclearPlant2");
	if (up == nullptr || !affordable(p, up, 300)) { return false; }
	DROID *t = idleTruck(w, p);
	if (t == nullptr || !validLocation(w, up, plant->pos.xy(), 0, p, true)) { return false; }
	orderDroidStatsLocDir(t, DORDER_BUILD, up, plant->pos.x, plant->pos.y, 0, ModeImmediate);
	return true;
}

bool tryOrbitBase(GameWorld &w, unsigned p, const Vector2i &base)
{
	if (gameTime < s_nextUp[p] || gameTime < 14 * 60000) { return false; }
	// Pioniere im Orbit: Solarpaneele, dann ein Lasersatellit
	int crewUp = 0;
	DROID *idleUp = nullptr;
	for (DROID *d : w.objects.droids[p])
	{
		if (d->died || d->droidType != DROID_CYBORG_CONSTRUCT || modlayer::layerOf(d) != modlayer::ORBIT) { continue; }
		crewUp++;
		if (idleUp == nullptr && idleIn(d, modlayer::ORBIT)) { idleUp = d; }
	}
	if (idleUp != nullptr)
	{
		STRUCTURE_STATS *solar = available(p, "A0SolarPanel");
		STRUCTURE_STATS *sat = available(p, "A0LaserSatellite");
		STRUCTURE_STATS *st = nullptr;
		if (solar != nullptr && countOwn(w, p, "A0SolarPanel", false, modlayer::ORBIT) < 8 && affordable(p, solar)) { st = solar; }
		else if (sat != nullptr && countOwn(w, p, "A0LaserSatellite") == 0 && affordable(p, sat, 400)) { st = sat; }
		Vector2i at;
		if (st != nullptr && findSpotIn(w, modlayer::ORBIT, p, st, idleUp->pos.xy(), 1, 7, at))
		{
			orderDroidStatsLocDir(idleUp, DORDER_BUILD, st, at.x, at.y, 0, ModeImmediate);
			s_nextUp[p] = gameTime + 30000;
			return true;
		}
	}
	// Raketensilo an der Basis
	STRUCTURE *silo = firstOwn(w, p, "A0RocketSilo", false);
	if (silo == nullptr)
	{
		STRUCTURE_STATS *st = available(p, "A0RocketSilo");
		if (st == nullptr || !affordable(p, st, 400)) { return false; }
		DROID *t = idleTruck(w, p);
		Vector2i at;
		if (t == nullptr || !findSpot(w, p, st, base, 5, 14, at)) { return false; }
		orderDroidStatsLocDir(t, DORDER_BUILD, st, at.x, at.y, 0, ModeImmediate);
		s_nextUp[p] = gameTime + 60000;
		return true;
	}
	if (silo->status != SS_BUILT || crewUp >= 3) { return false; }
	// untaetige Cyborg-Pioniere zum Silo schicken (sie steigen ein, sobald die Rakete bereitsteht)
	int sent = 0;
	for (DROID *d : w.objects.droids[p])
	{
		if (sent >= 2) { break; }
		if (d->died || d->droidType != DROID_CYBORG_CONSTRUCT || !idleIn(d, modlayer::SURFACE)) { continue; }
		orderDroidLoc(d, DORDER_MOVE, silo->pos.x + TILE_UNITS, silo->pos.y + TILE_UNITS, ModeImmediate);
		sent++;
	}
	if (sent > 0) { s_nextUp[p] = gameTime + 40000; return true; }
	// keine Pioniere: einen in einer untaetigen Cyborg-Fabrik bauen
	int engineers = 0;
	for (const DROID *d : w.objects.droids[p]) { if (!d->died && d->droidType == DROID_CYBORG_CONSTRUCT) { engineers++; } }
	if (engineers >= 2) { return false; }
	DROID_TEMPLATE *t = findTemplate(p, "Cyb-ComEng");
	if (t == nullptr || !researchedTemplate(t, static_cast<int>(p), true) || getPower(p) < static_cast<int>(calcTemplatePower(t)) + 200) { return false; }
	for (STRUCTURE *s : w.objects.structures[p])
	{
		if (s->died || s->status != SS_BUILT || !s->isFactory() || !s->isIdle() || modlayer::layerOf(s) != modlayer::SURFACE) { continue; }
		if (!validTemplateForFactory(t, s, false)) { continue; }
		if (structSetManufacture(s, t, ModeImmediate)) { s_nextUp[p] = gameTime + 45000; return true; }
	}
	return false;
}
}

// ---------------------------------------------------------------- (Wunsch 22.11. 18:27 "Die Computergegner nutzen Planer und Tunnel noch nicht")
// Angriffsplaner der KI (wie der Schlachtplan des Spielers): je KI ein Bereitstellungsraum zwischen eigener Basis und dem naechsten
// Gegner. Untaetige Kampfeinheiten sammeln sich dort; ab 8 (oder 4, wenn sie schon eine Minute warten) greifen sie gemeinsam an -
// durch einen eigenen Tunnel, wenn einer vom Bereitstellungsraum in Gegnernaehe fuehrt, sonst auf dem Landweg (Angriffs-Marsch).
// Tunnel: die KI haelt ein Bohrfahrzeug vor und graebt damit vom Bereitstellungsraum einen Gang bis 12 Felder vor die feindliche Basis.
constexpr unsigned PLAN_MS = 4000;
constexpr int STAGE_R = 5 * DIST_TILE;
constexpr int GROUP_MIN = 8;
constexpr int GROUP_SMALL = 4;
constexpr unsigned GROUP_WAIT_MS = 60000;
unsigned s_nextPlan[MAX_PLAYERS] = {};
unsigned s_stageSince[MAX_PLAYERS] = {};
unsigned s_nextDrill[MAX_PLAYERS] = {};

bool combatIdle(const DROID *d)
{
	if (d->died || d->numWeaps == 0 || d->isTransporter() || d->isVtol() || d->isFlying() || d->isConstructionDroid()) { return false; }
	if (d->droidType == DROID_COMMAND || d->droidType == DROID_SENSOR || d->droidType == DROID_REPAIR || d->droidType == DROID_CYBORG_REPAIR) { return false; }
	if (d->psGroup != nullptr && d->psGroup->type == GT_COMMAND) { return false; }
	if (modlayer::layerOf(d) != modlayer::SURFACE || modtunnel::inTransit(d) || modapc::aboard(d) || modrail::isTrain(d)) { return false; }
	return d->order.type == DORDER_NONE && d->action == DACTION_NONE;
}

/// naechste feindliche Basis (HQ > Fabrik > irgendein Gebaeude) vom Punkt aus
bool enemyBase(GameWorld &w, unsigned p, const Vector2i &from, Vector2i &out)
{
	int best = INT32_MAX, bestRank = 9;
	for (unsigned e = 0; e < MAX_PLAYERS; e++)
	{
		if (e == p || aiCheckAlliances(p, e)) { continue; }
		for (const STRUCTURE *s : w.objects.structures[e])
		{
			if (s->died || modlayer::layerOf(s) != modlayer::SURFACE) { continue; }
			const STRUCTURE_TYPE ty = s->pStructureType->type;
			const int rank = ty == REF_HQ ? 0 : (s->isFactory() ? 1 : 2);
			const int d = iHypot(s->pos.xy() - from);
			if (rank < bestRank || (rank == bestRank && d < best)) { best = d; bestRank = rank; out = s->pos.xy(); }
		}
	}
	return bestRank < 9;
}

Vector2i lerpW(const Vector2i &a, const Vector2i &b, int num, int den)
{
	return Vector2i(a.x + (b.x - a.x) * num / den, a.y + (b.y - a.y) * num / den);
}

/// Tunnel der KI, dessen einer Mund nahe beim Bereitstellungsraum liegt: Eingang/Ausgang
bool stageTunnel(unsigned p, const Vector2i &stage, Vector2i &in, Vector2i &out)
{
	for (const modtunnel::Info &ti : modtunnel::tunnels(p))
	{
		if (iHypot(ti.a - stage) < 9 * DIST_TILE) { in = ti.a; out = ti.b; return true; }
		if (iHypot(ti.b - stage) < 9 * DIST_TILE) { in = ti.b; out = ti.a; return true; }
	}
	return false;
}

void tryDrill(GameWorld &w, unsigned p, const Vector2i &stage, const Vector2i &target)
{
	if (gameTime < s_nextDrill[p] || gameTime < 6 * 60000) { return; }
	s_nextDrill[p] = gameTime + 30000;
	Vector2i in, out;
	if (stageTunnel(p, stage, in, out)) { return; }   // Tunnel steht schon
	DROID *drill = nullptr;
	int drills = 0;
	for (DROID *d : w.objects.droids[p])
	{
		if (d->died || !modlayerdig::isDrill(d)) { continue; }
		drills++;
		if (modtunnel::digging(d) || modtunnel::inTransit(d)) { return; }   // graebt schon
		if (drill == nullptr && d->order.type == DORDER_NONE && modlayer::layerOf(d) == modlayer::SURFACE) { drill = d; }
	}
	if (drills == 0)
	{
		// ein Bohrfahrzeug bauen (untaetige Fabrik)
		DROID_TEMPLATE *t = findTemplate(p, "DrillTruckScav");
		if (t == nullptr || !researchedTemplate(t, static_cast<int>(p), true)) { t = findTemplate(p, "DrillTruck"); }
		if (t == nullptr || !researchedTemplate(t, static_cast<int>(p), true) || getPower(p) < static_cast<int>(calcTemplatePower(t)) + 200) { return; }
		for (STRUCTURE *s : w.objects.structures[p])
		{
			if (s->died || s->status != SS_BUILT || !s->isFactory() || !s->isIdle() || modlayer::layerOf(s) != modlayer::SURFACE) { continue; }
			if (validTemplateForFactory(t, s, false) && structSetManufacture(s, t, ModeImmediate)) { return; }
		}
		return;
	}
	if (drill == nullptr) { return; }
	STRUCTURE_STATS *mouth = nullptr;
	for (unsigned i = 0; i < numStructureStats; i++)
	{
		if (modtunnel::isMouthStat(&asStructureStats[i])) { mouth = &asStructureStats[i]; break; }
	}
	if (mouth == nullptr || getPower(p) < static_cast<int>(mouth->powerToBuild) + 150) { return; }
	if (iHypot(drill->pos.xy() - stage) > 3 * DIST_TILE)
	{
		orderDroidLoc(drill, DORDER_MOVE, static_cast<UDWORD>(stage.x), static_cast<UDWORD>(stage.y), ModeImmediate);   // erst zum Eingang
		s_nextDrill[p] = gameTime + 8000;
		return;
	}
	// Ausgang 12 Felder vor der feindlichen Basis (auf der Seite der KI), auf freiem Boden
	const int dist = std::max(1, iHypot(target - stage));
	Vector2i exit = lerpW(target, stage, 12 * DIST_TILE, dist);
	Vector2i spot;
	if (findSpot(w, p, mouth, exit, 0, 4, spot)) { exit = spot; } else { return; }
	orderDroidStatsLocDir(drill, DORDER_BUILD, mouth, exit.x, exit.y, 0, ModeImmediate);
	s_nextDrill[p] = gameTime + 120000;
}

// ---------------------------------------------------------------- (Wunsch 22.11. 20:01 "KI koennen und sollten Zuege bauen")
// Eisenbahn der KI: liegt der naechste Gegner weit weg (ab 36 Feldern), legt die KI eine Gleisstrecke von Bahnhof A (5 Felder vor der eigenen
// Basis) bis Bahnhof B (14 Felder vor der feindlichen Basis) - mit hoechstens 2 untaetigen Lkw, ueber Wasser mit Eisenbahnbruecken
// (modbuild::planRailLine). Steht die Strecke, baut sie bei A einen Lokschuppen und darin einen Zug: MG-Lok, 2 Truppenwaggons, MG-Flachwagen.
// Untaetige Infanterie steigt bei A ein; voll (oder nach einer Minute mit mindestens 4 Mann) faehrt der Zug nach B, alle steigen aus und
// greifen die feindliche Basis an, der Zug kehrt nach A zurueck. Faellt die Lok aus, baut der Lokschuppen eine neue.
constexpr int RAIL_MIN_DIST = 36 * DIST_TILE;
constexpr unsigned RAIL_REPLAN_MS = 15000;
unsigned s_nextRail[MAX_PLAYERS] = {};
bool s_railOn[MAX_PLAYERS] = {};
bool s_railDone[MAX_PLAYERS] = {};
Vector2i s_railA[MAX_PLAYERS], s_railB[MAX_PLAYERS];
unsigned s_loadSince[MAX_PLAYERS] = {};
unsigned s_phaseSince[MAX_PLAYERS] = {};
enum TrainPhase : uint8_t { TP_LOAD = 0, TP_GO = 1, TP_BACK = 2 };
uint8_t s_trainPhase[MAX_PLAYERS] = {};

void planTick(GameWorld &w, unsigned p, const Vector2i &base)
{
	Vector2i target;
	if (!enemyBase(w, p, base, target)) { return; }
	const int dist = iHypot(target - base);
	if (dist < 16 * DIST_TILE) { return; }   // Gegner direkt nebenan: die Skript-KI kaempft selbst
	// Bereitstellungsraum: 9 Felder vor der eigenen Basis in Richtung Gegner
	Vector2i stage = lerpW(base, target, 9 * DIST_TILE, dist);
	stage.x = std::clamp(stage.x, world_coord(3), world_coord(w.map.width - 4));
	stage.y = std::clamp(stage.y, world_coord(3), world_coord(w.map.height - 4));
	tryDrill(w, p, stage, target);
	std::vector<DROID *> atStage;
	for (DROID *d : w.objects.droids[p])
	{
		if (!combatIdle(d)) { continue; }
		if (s_railDone[p] && iHypot(d->pos.xy() - s_railB[p]) < 10 * DIST_TILE)
		{
			// mit dem Zug angekommen: gleich angreifen statt zurueck zum Bereitstellungsraum
			orderDroidLoc(d, DORDER_SCOUT, static_cast<UDWORD>(target.x), static_cast<UDWORD>(target.y), ModeImmediate);
			continue;
		}
		const int dd = iHypot(d->pos.xy() - stage);
		if (dd <= STAGE_R) { atStage.push_back(d); continue; }
		// zum Bereitstellungsraum (leicht verteilt)
		const int jx = static_cast<int>(d->id % 7) * (DIST_TILE / 2) - 3 * (DIST_TILE / 2), jy = static_cast<int>((d->id / 7) % 7) * (DIST_TILE / 2) - 3 * (DIST_TILE / 2);
		orderDroidLoc(d, DORDER_MOVE, static_cast<UDWORD>(stage.x + jx), static_cast<UDWORD>(stage.y + jy), ModeImmediate);
	}
	if (atStage.empty()) { s_stageSince[p] = 0; return; }
	if (s_stageSince[p] == 0) { s_stageSince[p] = gameTime; }
	const bool full = static_cast<int>(atStage.size()) >= GROUP_MIN;
	const bool waited = static_cast<int>(atStage.size()) >= GROUP_SMALL && gameTime - s_stageSince[p] > GROUP_WAIT_MS;
	if (!full && !waited) { return; }
	s_stageSince[p] = 0;
	Vector2i in, out;
	const bool tunnel = stageTunnel(p, stage, in, out) && iHypot(out - target) < iHypot(stage - target) / 2;
	for (DROID *d : atStage)
	{
		if (tunnel && modtunnel::canUse(d))
		{
			orderDroidLoc(d, DORDER_MOVE, static_cast<UDWORD>(in.x), static_cast<UDWORD>(in.y), ModeImmediate);   // in den Tunnel
			orderDroidLoc(d, DORDER_SCOUT, static_cast<UDWORD>(target.x), static_cast<UDWORD>(target.y), ModeQueue);   // danach angreifen
		}
		else
		{
			orderDroidLoc(d, DORDER_SCOUT, static_cast<UDWORD>(target.x), static_cast<UDWORD>(target.y), ModeImmediate);
		}
	}
}

bool ownRailNear(GameWorld &w, unsigned p, const Vector2i &pos, int r)
{
	for (const STRUCTURE *s : w.objects.structures[p])
	{
		if (!s->died && s->status == SS_BUILT && modrail::isRail(s) && iHypot(s->pos.xy() - pos) <= r) { return true; }
	}
	return false;
}

STRUCTURE *ownDepot(GameWorld &w, unsigned p)
{
	for (STRUCTURE *s : w.objects.structures[p])
	{
		if (!s->died && s->pStructureType->trainDepot) { return s; }
	}
	return nullptr;
}

bool trainProduce(GameWorld &w, unsigned p, STRUCTURE *depot, const char *id, const char *alt = nullptr)
{
	DROID_TEMPLATE *t = findTemplate(p, id);
	if ((t == nullptr || !researchedTemplate(t, static_cast<int>(p), true)) && alt != nullptr) { t = findTemplate(p, alt); }
	if (t == nullptr || !researchedTemplate(t, static_cast<int>(p), true) || getPower(p) < static_cast<int>(calcTemplatePower(t)) + 100) { return false; }
	return validTemplateForFactory(t, depot, false) && structSetManufacture(depot, t, ModeImmediate);
}

void railTick(GameWorld &w, unsigned p, const Vector2i &base)
{
	if (gameTime < 8 * 60000) { return; }
	STRUCTURE_STATS *rail = available(p, "A0RailTrack");
	STRUCTURE_STATS *depotStats = available(p, "A0RailDepot");
	if (rail == nullptr || depotStats == nullptr) { return; }
	if (!s_railOn[p])
	{
		Vector2i target;
		if (!enemyBase(w, p, base, target)) { return; }
		const int dist = iHypot(target - base);
		if (dist < RAIL_MIN_DIST) { return; }
		auto clampMap = [&w](Vector2i v) {
			v.x = std::clamp(v.x, world_coord(3), world_coord(w.map.width - 4));
			v.y = std::clamp(v.y, world_coord(3), world_coord(w.map.height - 4));
			return v;
		};
		s_railA[p] = clampMap(lerpW(base, target, 5 * DIST_TILE, dist));
		s_railB[p] = clampMap(lerpW(target, base, 14 * DIST_TILE, dist));
		s_railOn[p] = true;
		s_railDone[p] = false;
		s_trainPhase[p] = TP_LOAD;
	}
	const Vector2i A = s_railA[p], B = s_railB[p];
	// 1. Strecke bauen (Plan enthaelt nur noch fehlende Stuecke; vorhandene eigene Gleise werden mitbenutzt)
	if (gameTime >= s_nextRail[p])
	{
		s_nextRail[p] = gameTime + RAIL_REPLAN_MS;
		const std::vector<modbuild::Placement> plan = modbuild::planRailLine(p, {A, B});
		s_railDone[p] = plan.empty() && ownRailNear(w, p, A, 2 * DIST_TILE) && ownRailNear(w, p, B, 3 * DIST_TILE);
		int busy = 0;
		for (const DROID *d : w.objects.droids[p])
		{
			if (!d->died && d->isConstructionDroid() && (d->order.type == DORDER_LINEBUILD || d->order.type == DORDER_BUILD)
			    && d->order.psStats != nullptr && modrail::isRailStats(d->order.psStats)) { busy++; }
		}
		if (!plan.empty() && busy == 0 && getPower(p) >= 150)
		{
			std::vector<DROID *> trucks;
			for (DROID *d : w.objects.droids[p])
			{
				if (trucks.size() >= 2) { break; }
				if (d->died || !d->isConstructionDroid() || modlayer::layerOf(d) != modlayer::SURFACE || modbuild::isInfantryBuilder(d)) { continue; }
				if (d->order.type == DORDER_NONE && d->action == DACTION_NONE) { trucks.push_back(d); }
			}
			if (!trucks.empty())
			{
				// jeder Lkw bekommt einen zusammenhaengenden Abschnitt; der erste beginnt an der eigenen Basis
				auto worldOf = [](const Vector2i &t) { return Vector2i(world_coord(t.x) + TILE_UNITS / 2, world_coord(t.y) + TILE_UNITS / 2); };
				const size_t n = trucks.size();
				for (size_t k = 0; k < plan.size(); ++k)
				{
					DROID *t = trucks[std::min(n - 1, k * n / plan.size())];
					const modbuild::Placement &pl = plan[k];
					const Vector2i a = worldOf(pl.tile), b = worldOf(pl.tile2);
					const bool first = k == 0 || trucks[std::min(n - 1, (k - 1) * n / plan.size())] != t;
					if (first) { orderDroidStatsTwoLocDir(t, DORDER_LINEBUILD, pl.stats, a.x, a.y, b.x, b.y, static_cast<uint16_t>(pl.direction), ModeImmediate); }
					else { orderDroidStatsTwoLocDirAdd(t, DORDER_LINEBUILD, pl.stats, a.x, a.y, b.x, b.y, static_cast<uint16_t>(pl.direction)); }
				}
			}
		}
	}
	if (!s_railDone[p]) { return; }
	// 2. Lokschuppen bei Bahnhof A
	STRUCTURE *depot = ownDepot(w, p);
	if (depot == nullptr)
	{
		if (getPower(p) < static_cast<int>(depotStats->powerToBuild) + 100) { return; }
		DROID *t = idleTruck(w, p);
		Vector2i at;
		if (t != nullptr && findSpot(w, p, depotStats, A, 1, 6, at)) { orderDroidStatsLocDir(t, DORDER_BUILD, depotStats, at.x, at.y, 0, ModeImmediate); }
		return;
	}
	if (depot->status != SS_BUILT) { return; }
	// 3. Zug: Lok, 2 Truppenwaggons, MG-Flachwagen
	DROID *loco = nullptr;
	int troop = 0, flat = 0;
	for (DROID *d : w.objects.droids[p])
	{
		if (d->died || !modrail::isTrain(d)) { continue; }
		if (modrail::isLoco(d)) { if (loco == nullptr) { loco = d; } }
		else if (modapc::isApc(d)) { troop++; }
		else { flat++; }
	}
	if (depot->isIdle())
	{
		if (loco == nullptr) { trainProduce(w, p, depot, "TrainRailBusMG", "TrainFireLocoFlamer"); }
		else if (troop < 2) { trainProduce(w, p, depot, "TrainTroopWagon"); }
		else if (flat < 1) { trainProduce(w, p, depot, "TrainMGFlatcar"); }
	}
	if (loco == nullptr || troop == 0) { return; }
	// 4. Fahrbetrieb
	std::vector<DROID *> wagons;
	int aboardN = 0;
	for (DROID *d : w.objects.droids[p])
	{
		if (!d->died && modrail::isWagon(d) && modapc::isApc(d) && modrail::locoOf(d) == loco->id) { wagons.push_back(d); aboardN += modapc::load(d); }
	}
	const bool locoIdle = loco->order.type == DORDER_NONE && loco->sMove.Status == MOVEINACTIVE;
	switch (s_trainPhase[p])
	{
	case TP_LOAD:
	{
		if (iHypot(loco->pos.xy() - A) > 6 * DIST_TILE)
		{
			if (locoIdle) { orderDroidLoc(loco, DORDER_MOVE, static_cast<UDWORD>(A.x), static_cast<UDWORD>(A.y), ModeImmediate); }
			return;
		}
		if (wagons.empty()) { return; }   // Waggons kuppeln noch an
		int seats = modrail::freeSeats(loco);
		// untaetige Infanterie aus der Basisgegend steigt ein (jeder zu einem Waggon mit freien Plaetzen)
		size_t wi = 0;
		std::vector<int> wagonFree;
		for (DROID *wg : wagons) { wagonFree.push_back(modapc::capacity(wg) - modapc::load(wg)); }
		// schon auf dem Weg zu einem Waggon: deren Plaetze sind vergeben
		for (const DROID *d : w.objects.droids[p])
		{
			if (d->died || d->order.type != DORDER_GUARD || d->order.psObj == nullptr || modapc::aboard(d)) { continue; }
			for (size_t k = 0; k < wagons.size(); ++k)
			{
				if (d->order.psObj == wagons[k]) { wagonFree[k]--; seats--; break; }
			}
		}
		for (DROID *d : w.objects.droids[p])
		{
			if (seats <= 0) { break; }
			if (!combatIdle(d) || !modoil::isInfantry(d) || iHypot(d->pos.xy() - base) > 30 * DIST_TILE) { continue; }
			while (wi < wagons.size() && wagonFree[wi] <= 0) { wi++; }
			if (wi >= wagons.size()) { break; }
			orderDroidObj(d, DORDER_GUARD, wagons[wi], ModeImmediate);
			wagonFree[wi]--;
			seats--;
		}
		if (aboardN > 0 && s_loadSince[p] == 0) { s_loadSince[p] = gameTime; }
		const bool full = modrail::freeSeats(loco) == 0 && aboardN > 0;
		const bool waited = aboardN >= 4 && s_loadSince[p] != 0 && gameTime - s_loadSince[p] > 60000;
		if (full || waited)
		{
			// wer noch auf dem Weg zum Waggon ist, bleibt hier (laeuft dem Zug nicht hinterher)
			for (DROID *d : w.objects.droids[p])
			{
				if (d->died || d->order.type != DORDER_GUARD || modapc::aboard(d)) { continue; }
				if (std::find(wagons.begin(), wagons.end(), d->order.psObj) != wagons.end()) { orderDroid(d, DORDER_STOP, ModeImmediate); }
			}
			orderDroidLoc(loco, DORDER_MOVE, static_cast<UDWORD>(B.x), static_cast<UDWORD>(B.y), ModeImmediate);
			s_trainPhase[p] = TP_GO;
			s_phaseSince[p] = gameTime;
			s_loadSince[p] = 0;
		}
		break;
	}
	case TP_GO:
	{
		const bool there = iHypot(loco->pos.xy() - B) <= 4 * DIST_TILE;
		const bool stuck = gameTime - s_phaseSince[p] > 180000;   // Strecke unterbrochen: dort aussteigen, wo der Zug steht
		if (locoIdle && !there && !stuck)
		{
			orderDroidLoc(loco, DORDER_MOVE, static_cast<UDWORD>(B.x), static_cast<UDWORD>(B.y), ModeImmediate);
			return;
		}
		if ((there && locoIdle) || stuck)
		{
			loco->secondaryOrder |= DSS_MINECLEAR_SET;   // alle aussteigen (modrail gibt es an die Truppenwaggons weiter)
			s_trainPhase[p] = TP_BACK;
			s_phaseSince[p] = gameTime;
		}
		break;
	}
	case TP_BACK:
	default:
		if (aboardN == 0 && gameTime - s_phaseSince[p] > 3000)
		{
			orderDroidLoc(loco, DORDER_MOVE, static_cast<UDWORD>(A.x), static_cast<UDWORD>(A.y), ModeImmediate);
			s_trainPhase[p] = TP_LOAD;
			s_phaseSince[p] = gameTime;
		}
		else if (aboardN > 0 && gameTime - s_phaseSince[p] > 10000)
		{
			loco->secondaryOrder |= DSS_MINECLEAR_SET;   // noch jemand drin: nochmal
			s_phaseSince[p] = gameTime;
		}
		break;
	}
}

void tick(GameWorld &world)
{
	if (&world != &gameWorld || !bMultiPlayer) { return; }   // nur Gefecht/Mehrspieler (die Kampagne hat ihre eigene Skript-KI)
	for (unsigned p = 0; p < MAX_PLAYERS; p++)
	{
		if (!isAI(p)) { continue; }
		if (s_next[p] == 0) { s_next[p] = 30000 + p * 2500; }
		if (gameTime < s_next[p]) { continue; }
		s_next[p] = gameTime + CYCLE_MS;
		Vector2i base;
		if (!baseCenter(world, p, base)) { continue; }
		if (!trySpaceFactory(world, p, base) && !tryFuelStation(world, p, base))
		{
			if (!tryFortify(world, p, base)) { tryOutpost(world, p, base); }
		}
		orbitStrike(world, p);
		trySpaceUnits(world, p);
		tryCorpUnits(world, p);
		// Stufe 3: je Runde hoechstens ein Bauauftrag fuer Kraftwerke/Ebenen
		if (!tryHydro(world, p, base) && !tryNuclear(world, p, base) && !tryUnderground(world, p, base)) { tryOrbitBase(world, p, base); }
	}
	// Angriffsplaner + Tunnel (eigener, schnellerer Takt)
	for (unsigned p = 0; p < MAX_PLAYERS; p++)
	{
		if (!isAI(p)) { continue; }
		if (s_nextPlan[p] == 0) { s_nextPlan[p] = 90000 + p * 700; }
		if (gameTime < s_nextPlan[p]) { continue; }
		s_nextPlan[p] = gameTime + PLAN_MS;
		Vector2i base;
		if (baseCenter(world, p, base))
		{
			railTick(world, p, base);
			planTick(world, p, base);
		}
	}
}

void reset()
{
	for (unsigned p = 0; p < MAX_PLAYERS; p++) { s_next[p] = s_nextFortify[p] = s_nextOrbit[p] = s_nextMF[p] = s_nextHydro[p] = s_nextDown[p] = s_nextUp[p] = 0; }
	for (unsigned p = 0; p < MAX_PLAYERS; p++) { s_nextPlan[p] = s_stageSince[p] = s_nextDrill[p] = 0; }
	for (unsigned p = 0; p < MAX_PLAYERS; p++)
	{
		s_nextRail[p] = s_loadSince[p] = s_phaseSince[p] = 0;
		s_railOn[p] = s_railDone[p] = false;
		s_trainPhase[p] = TP_LOAD;
	}
}

void saveFull(std::vector<int64_t> &out)
{
	auto put = [&out](int tag, int64_t id, int64_t v) { out.push_back(tag); out.push_back(id); out.push_back(v); };
	for (unsigned p = 0; p < MAX_PLAYERS; p++)
	{
		const int64_t vals[] = { s_next[p], s_nextFortify[p], s_nextOrbit[p], s_nextMF[p], s_nextHydro[p], s_nextDown[p], s_nextUp[p],
		                         s_nextPlan[p], s_stageSince[p], s_nextDrill[p], s_nextRail[p], s_loadSince[p], s_phaseSince[p],
		                         s_railOn[p] ? 1 : 0, s_railDone[p] ? 1 : 0, s_railA[p].x, s_railA[p].y, s_railB[p].x, s_railB[p].y, s_trainPhase[p] };
		for (size_t k = 0; k < sizeof(vals) / sizeof(vals[0]); ++k)
		{
			if (vals[k] != 0) { put(10 + static_cast<int>(k), p, vals[k]); }
		}
	}
}

void loadFull(const std::vector<int64_t> &in)
{
	for (size_t i = 0; i + 3 <= in.size(); i += 3)
	{
		const int64_t tag = in[i], v = in[i + 2];
		const int64_t p64 = in[i + 1];
		if (p64 < 0 || p64 >= MAX_PLAYERS) { continue; }
		const unsigned p = static_cast<unsigned>(p64);
		const unsigned u = static_cast<unsigned>(std::max<int64_t>(0, v));
		switch (tag)
		{
		case 10: s_next[p] = u; break;
		case 11: s_nextFortify[p] = u; break;
		case 12: s_nextOrbit[p] = u; break;
		case 13: s_nextMF[p] = u; break;
		case 14: s_nextHydro[p] = u; break;
		case 15: s_nextDown[p] = u; break;
		case 16: s_nextUp[p] = u; break;
		case 17: s_nextPlan[p] = u; break;
		case 18: s_stageSince[p] = u; break;
		case 19: s_nextDrill[p] = u; break;
		case 20: s_nextRail[p] = u; break;
		case 21: s_loadSince[p] = u; break;
		case 22: s_phaseSince[p] = u; break;
		case 23: s_railOn[p] = v != 0; break;
		case 24: s_railDone[p] = v != 0; break;
		case 25: s_railA[p].x = static_cast<int>(v); break;
		case 26: s_railA[p].y = static_cast<int>(v); break;
		case 27: s_railB[p].x = static_cast<int>(v); break;
		case 28: s_railB[p].y = static_cast<int>(v); break;
		case 29: s_trainPhase[p] = static_cast<uint8_t>(std::min<unsigned>(u, 255)); break;
		default: break;
		}
	}
}
}
