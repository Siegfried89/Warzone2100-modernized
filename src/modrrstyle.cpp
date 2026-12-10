/*
	This file is part of Warzone 2100 / Collapse Protocol.
	Copyright (C) 2026  Warzone 2100 Project

	Warzone 2100 is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 2 of the License, or
	(at your option) any later version.

	Warzone 2100 is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with Warzone 2100; if not, write to the Free Software
	Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA
*/
#include "modrrstyle.h"

#include "lib/framework/frame.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "map.h"
#include "modlava.h"
#include "modlayer.h"
#include "structure.h"
#include "structuredef.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace modrrstyle
{
namespace
{
enum Model { RR_HQ, RR_POWER, RR_RESEARCH, RR_FACTORY, RR_TELEPORT, RR_LANDING, RR_RELAY, RR_REPAIR, RR_REARM, RR_TOWER, RR_CHARGER, RR_HABITAT, RR_COUNT };
const char *const FILES[RR_COUNT] = {
	"modrr_hq.pie", "modrr_power.pie", "modrr_research.pie", "modrr_factory.pie", "modrr_teleport.pie", "modrr_landing.pie", "modrr_relay.pie",
	"modrr_repair.pie", "modrr_rearm.pie", "modrr_tower.pie", "modrr_charger.pie", "modrr_habitat.pie",
};

const iIMDShape *model(Model m)
{
	static std::array<const iIMDShape *, RR_COUNT> cache {};
	static std::array<bool, RR_COUNT> tried {};
	if (!tried[m])
	{
		tried[m] = true;
		const iIMDBaseShape *b = modelGet(WzString::fromUtf8(FILES[m]));
		cache[m] = b != nullptr ? b->displayModel() : nullptr;
		if (cache[m] == nullptr) { debug(LOG_WARNING, "MOD Rock-Raiders-Modell %s fehlt", FILES[m]); }
	}
	return cache[m];
}

bool sized(const STRUCTURE_STATS *st, unsigned w, unsigned b)
{
	return (st->baseWidth == w && st->baseBreadth == b) || (st->baseWidth == b && st->baseBreadth == w);
}

/// echte Wachtuerme (Waffe hoch oben wie bei den WZ-Tuermen 113-122) - Grubenstellungen und Wandtuerme behalten ihr Modell
bool isTower(const STRUCTURE *s)
{
	const STRUCTURE_STATS *st = s->pStructureType;
	if (!sized(st, 1, 1) || s->sDisplay.imd == nullptr) { return false; }
	const WzString &id = st->id;
	if (!id.contains("Tower") || id.contains("WallTower") || id.contains("Cooling") || id.contains("LookOut")) { return false; }
	const iIMDShape *orig = s->sDisplay.imd->displayModel();
	return orig != nullptr && !orig->connectors.empty() && orig->connectors[0].z >= 90;
}
}

const iIMDShape *displayModel(const STRUCTURE *psStructure)
{
	if (psStructure == nullptr || psStructure->pStructureType == nullptr || modlayer::layerOf(psStructure) != modlayer::UNDERGROUND)
	{
		return nullptr;
	}
	const STRUCTURE_STATS *st = psStructure->pStructureType;
	if (modlayer::isShaftStats(st)) { return nullptr; }   // der Schacht hat unten seinen eigenen Aufzug
	if (modlava::isUraniumStore(st))
	{
		return model(std::max(st->baseWidth, st->baseBreadth) <= 1 ? RR_CHARGER : RR_HABITAT);
	}
	switch (st->type)
	{
	case REF_HQ: return model(RR_HQ);
	case REF_POWER_GEN: return model(RR_POWER);
	case REF_RESEARCH: return model(RR_RESEARCH);
	case REF_FACTORY: return model(RR_FACTORY);
	case REF_CYBORG_FACTORY: return model(RR_TELEPORT);
	case REF_VTOL_FACTORY: return model(RR_LANDING);
	case REF_COMMAND_CONTROL: return model(RR_RELAY);
	case REF_REPAIR_FACILITY: return model(RR_REPAIR);
	case REF_REARM_PAD: return model(RR_REARM);
	case REF_RESOURCE_EXTRACTOR: return model(RR_CHARGER);
	case REF_DEFENSE: return isTower(psStructure) ? model(RR_TOWER) : nullptr;
	default: return nullptr;
	}
}

float displayScale(const STRUCTURE *psStructure, const iIMDShape *rrModel)
{
	const STRUCTURE_STATS *st = psStructure->pStructureType;
	// wie die Original-Modelle (Wunsch 06.12. 18:54: WZ-Hauptgebaeude 75 %), sonst nach der Grundflaeche: die Modelle sind fuer die
	// WZ-Grundflaeche gebaut (Fabrik 3 x 3, Kraftwerk 2 x 2 ...) - kleinere Grundflaechen (Scav-Bauten) bekommen sie kleiner
	if (st->modDisplayScale != 1.f) { return st->modDisplayScale; }
	if (rrModel == nullptr) { return 1.f; }
	const float nominal = static_cast<float>(std::max(rrModel->max.x - rrModel->min.x, rrModel->max.z - rrModel->min.z)) / static_cast<float>(TILE_UNITS);
	const float actual = static_cast<float>(std::max(st->baseWidth, st->baseBreadth));
	return std::clamp(actual / std::max(1.f, std::round(nominal)), 0.5f, 1.f);
}
}
