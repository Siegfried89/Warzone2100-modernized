// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 01.12. 19:08 E11): Anbauteile und Kosmetik fuer die Turm-Plaetze - Katalog und Wirkungen (siehe modextparts.h)
#include "modextparts.h"

#include "lib/framework/frame.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/gamelib/gtime.h"

#include "droid.h"
#include "droiddef.h"
#include <wzmaplib/terrain_type.h>

#include <array>
#include <vector>

namespace modextparts
{

namespace
{

struct Def
{
	const char *id, *name, *tip;
	Category cat;
	const char *model;
	int troops, armour, thermal, repair;
	unsigned weight, power, points, hitpoints;
	bool front = false;   ///< (12.12.) am Bug statt auf einem Turm-Platz
	bool plow = false;    ///< (12.12.) Schneeschieber
};

// Reihenfolge = Anzeige im Designer; Kennungen nie aendern (Vorlagen und Spielstaende speichern sie)
const Def DEFS[] = {
	{ "ModExtTroop", "Truppenabteil", "Offener Aufbau mit schr\xC3\xA4gen Seitenplatten: 4 Infanteristen fahren mit (wie im Sch\xC3\xBCtzenpanzer)",
	  ADDON, "modexttroop.pie", 4, 0, 0, 0, 600, 30, 150, 60 },
	{ "ModExtEra", "Reaktivpanzerung", "Reaktivpanzer-Kacheln: +6 Panzerung gegen Beschuss, +2 gegen Hitze",
	  ADDON, "modextera.pie", 0, 6, 2, 0, 900, 45, 200, 40 },
	{ "ModExtSpare", "Ersatzteiltr\xC3\xA4ger", "Ersatzrolle, Kettenglieder, Werkzeugkiste: repariert sich au\xC3\x9F" "erhalb des Gefechts langsam selbst",
	  ADDON, "modextspare.pie", 0, 0, 0, 30, 300, 25, 120, 20 },
	// (Wunsch 12.12. 14:08 "Sto\xC3\x9Fstangen schneeschieber / Panzerdeko, Spikes") - sitzen vorn am Bug, belegen keinen Turm-Platz
	{ "ModFrontPlow", "Schneeschieber", "Bug: gew\xC3\xB6lbtes R\xC3\xA4umschild mit Hydraulik - keine Verlangsamung auf Schnee und Eis, +2 Panzerung",
	  ADDON, "modfrontplow.glb", 0, 2, 0, 0, 700, 35, 160, 50, true, true },
	{ "ModCosStandard", "Kriegsstandarte des Kollektivs", "Kosmetik: Standarte mit Zahnrad-Emblem (keine Wirkung)",
	  COSMETIC, "modcosstandard.pie", 0, 0, 0, 0, 40, 4, 20, 0 },
	{ "ModCosBanner", "Banner des Projekts", "Kosmetik: Fahne des Projekts (keine Wirkung)",
	  COSMETIC, "modcosbanner.pie", 0, 0, 0, 0, 30, 3, 15, 0 },
	{ "ModCosStatue", "Nexus-Statue", "Kosmetik: Basalt-Statue mit leuchtenden Nexus-Gravuren (keine Wirkung)",
	  COSMETIC, "modcosstatue.pie", 0, 0, 0, 0, 80, 6, 30, 0 },
	{ "ModCosWings", "Fl\xC3\xBCgel", "Kosmetik: gepfeilte Zierfl\xC3\xBCgel in Spielerfarbe (keine Wirkung)",
	  COSMETIC, "modcoswings.pie", 0, 0, 0, 0, 50, 4, 20, 0 },
	{ "ModCosSpikes", "Stacheln", "Kosmetik: Stachelkranz (keine Wirkung)",
	  COSMETIC, "modcosspikes.pie", 0, 0, 0, 0, 60, 3, 15, 0 },
	{ "ModCosAntenna", "Antennen", "Kosmetik: Funkger\xC3\xA4t mit Peitschenantennen (keine Wirkung)",
	  COSMETIC, "modcosantenna.pie", 0, 0, 0, 0, 20, 2, 10, 0 },
	{ "ModFrontDeco", "Panzerdeko", "Kosmetik am Bug: geschichtete Zierpanzerung mit Scheinwerfern und Leuchtband (keine Wirkung)",
	  COSMETIC, "modfrontdeco.glb", 0, 0, 0, 0, 120, 6, 30, 0, true },
	{ "ModFrontSpikes", "Spikes", "Kosmetik am Bug: Rammb\xC3\xBCgel mit geschliffenen Dornen (keine Wirkung)",
	  COSMETIC, "modfrontspikes.glb", 0, 0, 0, 0, 90, 5, 25, 0, true },
};
constexpr unsigned NUM = sizeof(DEFS) / sizeof(DEFS[0]);
static_assert(NUM <= 0xFFFF, "extPart is uint16_t");

std::vector<Part> &catalog()
{
	static std::vector<Part> parts = [] {
		std::vector<Part> v;
		v.reserve(NUM);
		for (const Def &d : DEFS)
		{
			Part p;
			p.id = d.id;
			p.name = d.name;
			p.tip = d.tip;
			p.cat = d.cat;
			p.model = d.model;
			p.troops = d.troops;
			p.armour = d.armour;
			p.thermal = d.thermal;
			p.repairPerMinute = d.repair;
			p.front = d.front;
			p.plow = d.plow;
			p.stats.id = WzString::fromUtf8(d.id);
			p.stats.name = WzString::fromUtf8(d.name);
			p.stats.weight = d.weight;
			p.stats.buildPower = d.power;
			p.stats.buildPoints = d.points;
			p.stats.base.hitpoints = d.hitpoints;
			v.push_back(std::move(p));
		}
		return v;
	}();
	return parts;
}

unsigned s_modelGen = 0;
std::array<const iIMDShape *, NUM> s_shapes = {};

} // namespace

unsigned count()
{
	return NUM;
}

const Part *get(unsigned index)
{
	return index < NUM ? &catalog()[index] : nullptr;
}

int find(const std::string &id)
{
	for (unsigned i = 0; i < NUM; ++i)
	{
		if (id == DEFS[i].id) { return static_cast<int>(i); }
	}
	return -1;
}

const iIMDShape *shape(unsigned index)
{
	if (index >= NUM) { return nullptr; }
	if (modelCacheStale(s_modelGen)) { s_shapes.fill(nullptr); }
	if (s_shapes[index] == nullptr)
	{
		iIMDBaseShape *b = modelGet(WzString::fromUtf8(DEFS[index].model));
		s_shapes[index] = b ? b->displayModel() : nullptr;
	}
	return s_shapes[index];
}

int troopSeats(const DROID *d)
{
	if (d == nullptr) { return 0; }
	int n = 0;
	forEach(d->modSlots, [&](const Part &p, int) { n += p.troops; });
	return n;
}

int armourBonus(const DROID *d, bool thermal)
{
	if (d == nullptr) { return 0; }
	int n = 0;
	forEach(d->modSlots, [&](const Part &p, int) { n += thermal ? p.thermal : p.armour; });
	return n;
}

void updateRepair(DROID *d)
{
	if (d == nullptr || d->modSlots.numExt == 0 || d->body >= d->originalBody || d->body == 0) { return; }
	int perMinute = 0;
	forEach(d->modSlots, [&](const Part &p, int) { perMinute += p.repairPerMinute; });
	if (perMinute <= 0) { return; }
	// erst 10 s nach dem letzten Treffer; alle 2 s ein Schub (ganzzahlig, auf allen Rechnern gleich)
	if (gameTime - d->timeLastHit < 10 * GAME_TICKS_PER_SEC) { return; }
	const unsigned period = 2 * GAME_TICKS_PER_SEC;
	if (gameTime / period == (gameTime - deltaGameTime) / period) { return; }
	const unsigned add = std::max(1u, static_cast<unsigned>(perMinute) / 30u);
	d->body = std::min(d->originalBody, d->body + add);
}

int frontPart(const ModSlots &s)
{
	for (unsigned i = 0; i < s.numExt && i < MOD_MAX_EXT; ++i)
	{
		if (s.extConn[i] == MOD_CONN_FRONT && s.extPart[i] < NUM) { return static_cast<int>(s.extPart[i]); }
	}
	return -1;
}

bool plowsSnow(const DROID *d, unsigned terrainType)
{
	if (d == nullptr || (terrainType != TER_SHEETICE && terrainType != TER_SLUSH)) { return false; }
	const int f = frontPart(d->modSlots);
	return f >= 0 && DEFS[f].plow;
}

}
