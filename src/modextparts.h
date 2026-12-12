// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 01.12. 19:08 E11): Anbauteile und Kosmetik fuer die Turm-Plaetze im Designer (eigene Knoepfe "Anbauteile" und "Kosmetik"
// in der Platz-Leiste). Anbauteile wirken (Truppenabteil = Schuetzenpanzer fuer 4 Mann, Reaktivpanzerung = mehr Panzerung,
// Ersatzteiltraeger = langsame Selbstreparatur ausserhalb des Gefechts), Kosmetik ist nur Aussehen (Kriegsstandarte des Kollektivs,
// Banner des Projekts, Nexus-Statue, Fluegel, Stacheln, Antennen). Ein Teil belegt einen Turm-Platz, sitzt fest am Rumpf (dreht nicht mit).
// Modelle und Texturseite 2924: tools/collapse/extparts_gen.py (eigene Inhalte).
#pragma once

#include "lib/framework/frame.h"
#include "statsdef.h"
#include "modslots.h"

#include <string>

struct DROID;
struct iIMDShape;

namespace modextparts
{

enum Category
{
	ADDON = 0,      ///< Anbauteil (mit Wirkung)
	COSMETIC = 1,   ///< Kosmetik (nur Aussehen)
};

/// Werte fuer Gewicht/Kosten/Bauzeit/Lebenspunkte - als COMPONENT_STATS, damit die bestehenden Summen sie mitrechnen
struct PartStats final : public COMPONENT_STATS
{
	UPGRADE base;
	UPGRADE const &getBase() const override { return base; }
	UPGRADE const &getUpgrade(unsigned) const override { return base; }
};

struct Part
{
	std::string id;           ///< Kennung in Vorlagen/Spielstaenden (bleibt gleich, auch wenn sich die Reihenfolge aendert)
	const char *name;         ///< Anzeige
	const char *tip;          ///< Wirkung fuer den Tooltip
	Category cat;
	const char *model;        ///< components/weapons/<model>
	int troops = 0;           ///< Sitzplaetze fuer Infanterie (Schuetzenpanzer)
	int armour = 0;           ///< Panzerung gegen Beschuss
	int thermal = 0;          ///< Panzerung gegen Hitze
	int repairPerMinute = 0;  ///< Selbstreparatur ausserhalb des Gefechts (Lebenspunkte je Minute)
	bool front = false;       ///< (12.12.) sitzt vorn am Bug (Stossstange) statt auf einem Turm-Platz - hoechstens eins je Fahrzeug
	bool plow = false;        ///< (12.12.) Schneeschieber: auf Schnee und Eis keine Verlangsamung
	PartStats stats;
};

unsigned count();
const Part *get(unsigned index);
/// Index zur Kennung, -1 = unbekannt
int find(const std::string &id);
/// Modell des Teils (nachgeladen, nullptr = fehlt)
const iIMDShape *shape(unsigned index);

/// alle Teile einer Belegung: f(const Part &, int slot)
template <typename F>
void forEach(const ModSlots &s, F &&f)
{
	for (unsigned i = 0; i < s.numExt && i < MOD_MAX_EXT; ++i)
	{
		if (const Part *p = get(s.extPart[i])) { f(*p, static_cast<int>(s.extConn[i])); }
	}
}

/// Sitzplaetze aller Truppenabteile (0 = keins)
int troopSeats(const DROID *d);
/// Panzerung durch Anbauteile (kinetisch oder thermisch)
int armourBonus(const DROID *d, bool thermal);
/// Selbstreparatur der Ersatzteiltraeger - je Spieltakt aus droidUpdate aufrufen
void updateRepair(DROID *d);
/// (12.12.) Teil am Bug (Index im Katalog), -1 = keins
int frontPart(const ModSlots &s);
/// (12.12.) Schneeschieber am Bug: Tempo auf Schnee/Eis (Gelaendeart) nicht unter das Grundtempo fallen lassen
bool plowsSnow(const DROID *d, unsigned terrainType);

}
