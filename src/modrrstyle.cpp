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
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/gamelib/gtime.h"
#include "game_world.h"
#include "objmem.h"
#include "map.h"
#include "modlava.h"
#include "modlayer.h"
#include "structure.h"
#include "structuredef.h"
#include "stats.h"

#include <algorithm>
#include <array>
#include <string>
#include <unordered_map>

#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/glm.hpp>
#include <glm/gtx/transform.hpp>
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

void ambientLight(const STRUCTURE *psStructure, PIELIGHT &colour, unsigned &rangeTiles)
{
	if (displayModel(psStructure) == nullptr) { return; }
	const STRUCTURE_STATS *st = psStructure->pStructureType;
	struct L { uint8_t r, g, b; unsigned range; };
	L l = { 36, 28, 16, 7 };   // warm (Wohncontainer, sonstige)
	if (modlava::isUraniumStore(st)) { l = std::max(st->baseWidth, st->baseBreadth) <= 1 ? L{ 14, 42, 12, 5 } : L{ 36, 30, 18, 6 }; }
	else
	{
		switch (st->type)
		{
		case REF_POWER_GEN: l = { 18, 48, 8, 8 }; break;          // gruener Kristallwuerfel
		case REF_HQ: l = { 44, 26, 8, 8 }; break;                 // orange Rundumleuchte
		case REF_RESEARCH: l = { 14, 36, 22, 7 }; break;
		case REF_FACTORY: l = { 40, 28, 12, 10 }; break;
		case REF_CYBORG_FACTORY: l = { 16, 44, 10, 6 }; break;    // Teleport-Scheibe
		case REF_VTOL_FACTORY: l = { 44, 18, 8, 9 }; break;       // rote Landeplattform
		case REF_COMMAND_CONTROL: l = { 12, 40, 8, 6 }; break;    // gruene Laser-Schuessel
		case REF_REPAIR_FACILITY: l = { 36, 22, 8, 5 }; break;
		case REF_REARM_PAD: l = { 36, 18, 6, 4 }; break;
		case REF_RESOURCE_EXTRACTOR: l = { 14, 42, 12, 5 }; break;
		case REF_DEFENSE: l = { 34, 22, 8, 5 }; break;
		default: break;
		}
	}
	// staerker als das warmweisse Grundlicht (31, 29, 26): die Farbe soll den Boden sichtbar toenen
	colour = pal_RGBA(static_cast<uint8_t>(std::min(255, l.r * 17 / 10)), static_cast<uint8_t>(std::min(255, l.g * 17 / 10)), static_cast<uint8_t>(std::min(255, l.b * 17 / 10)), 255);
	rangeTiles = l.range;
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

bool isMineLamp(const STRUCTURE_STATS *st)
{
	return st != nullptr && st->id == "A0ModMineLamp";
}

void ensureLampAvailable()
{
	static int s_idx = -2;
	static const STRUCTURE_STATS *s_base = nullptr;
	if (s_idx == -2 || s_base != asStructureStats)
	{
		s_base = asStructureStats;
		s_idx = -1;
		for (unsigned i = 0; i < numStructureStats; ++i) { if (asStructureStats[i].id == "A0ModMineLamp") { s_idx = static_cast<int>(i); break; } }
	}
	if (s_idx < 0) { return; }
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		if (apStructTypeLists[p] != nullptr && apStructTypeLists[p][s_idx] != AVAILABLE) { apStructTypeLists[p][s_idx] = AVAILABLE; }
	}
}

void drawGlows(const glm::mat4 &viewMatrix)
{
	if (modlayer::current() != modlayer::UNDERGROUND) { return; }
	// Minenlampen: warmer Schein am Lampenkopf und eine schwache warme Lichtlache am Boden
	{
		static const iIMDBaseShape *s_halo = nullptr, *s_pool = nullptr;
		static unsigned s_lgen = 0;
		if (modelCacheStale(s_lgen))
		{
			s_halo = modelGet(WzString::fromUtf8("modcrystal_mote.pie"));
			s_pool = modelGet(WzString::fromUtf8("modrr_glowpool.pie"));
		}
		const glm::mat4 bill(glm::transpose(glm::mat3(viewMatrix)));
		for (unsigned p = 0; p < MAX_PLAYERS; ++p)
		{
			for (const STRUCTURE *s : gameWorld.objects.structures[p])
			{
				if (s->died || s->status != SS_BUILT || !isMineLamp(s->pStructureType) || s->visibleForLocalDisplay() != UBYTE_MAX) { continue; }
				const glm::vec3 head(static_cast<float>(s->pos.x), static_cast<float>(s->pos.z) + 72.f, -static_cast<float>(s->pos.y));
				if (s_halo != nullptr && s_halo->displayModel() != nullptr)
				{
					pie_Draw3DShape(s_halo->displayModel(), 0, 0, pal_RGBA(255, 226, 170, 255), pie_ADDITIVE, 200, glm::translate(head) * bill * glm::scale(glm::vec3(0.9f)), viewMatrix, 0.f, true);
					pie_Draw3DShape(s_halo->displayModel(), 0, 0, pal_RGBA(255, 190, 110, 255), pie_ADDITIVE, 70, glm::translate(head) * bill * glm::scale(glm::vec3(2.6f)), viewMatrix, 0.f, true);
				}
				if (s_pool != nullptr && s_pool->displayModel() != nullptr)
				{
					const glm::mat4 m = glm::translate(glm::vec3(head.x, static_cast<float>(s->pos.z) + 3.f, head.z)) * glm::scale(glm::vec3(5.0f, 1.f, 5.0f));
					pie_Draw3DShape(s_pool->displayModel(), 0, 0, pal_RGBA(255, 214, 150, 255), pie_ADDITIVE, 70, m, viewMatrix, 0.f, true);
				}
			}
		}
	}
	static const iIMDBaseShape *s_glow = nullptr;
	static unsigned s_gen = 0;
	if (modelCacheStale(s_gen)) { s_glow = modelGet(WzString::fromUtf8("modrr_glowpool.pie")); }
	if (s_glow == nullptr) { return; }
	const iIMDShape *shape = s_glow->displayModel();
	const float t = static_cast<float>(graphicsTime % 600000u) / 1000.f;
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (const STRUCTURE *s : gameWorld.objects.structures[p])
		{
			if (s->died || s->status != SS_BUILT || s->visibleForLocalDisplay() != UBYTE_MAX || displayModel(s) == nullptr) { continue; }
			PIELIGHT c = WZCOL_WHITE;
			unsigned tiles = 6;
			ambientLight(s, c, tiles);
			// Farbe auf volle Helligkeit strecken (die Lichtfarben sind fuer die Lichtkarte klein gehalten)
			const int mx = std::max({ static_cast<int>(c.byte.r), static_cast<int>(c.byte.g), static_cast<int>(c.byte.b), 1 });
			PIELIGHT tint = pal_RGBA(static_cast<uint8_t>(c.byte.r * 255 / mx), static_cast<uint8_t>(c.byte.g * 255 / mx), static_cast<uint8_t>(c.byte.b * 255 / mx), 255);
			// Kristalle pulsieren langsam, Rundumleuchten ruhig
			const bool crystal = c.byte.g > c.byte.r * 2;
			const float pulse = crystal ? 0.82f + 0.18f * std::sin(t * 1.3f + static_cast<float>(s->id % 97)) : 1.f;
			const int alpha = std::clamp(static_cast<int>(150.f * pulse), 0, 255);
			const float scale = static_cast<float>(tiles) * static_cast<float>(TILE_UNITS) / 64.f * 0.42f * displayScale(s, displayModel(s));
			const glm::mat4 m = glm::translate(glm::vec3(static_cast<float>(s->pos.x), static_cast<float>(s->pos.z) + 3.f, -static_cast<float>(s->pos.y)))
			                    * glm::scale(glm::vec3(scale, 1.f, scale));
			pie_Draw3DShape(shape, 0, 0, tint, pie_ADDITIVE, alpha, m, viewMatrix, 0.f, true);
		}
	}
}
}

// (Nutzer 10.12. 22:26 "Bitte um eine Bezeichnung der neuen Untergrund-Minengebaeude"): im Untergrund der Rock-Raiders-Name des Aussehens,
// dahinter in Klammern der gewohnte Name (Werte und Rolle bleiben die des Gebaeudes)
const char *modLocalizedStatsName(const BASE_STATS *psStats)
{
	if (psStats == nullptr || psStats->name.isEmpty()) { return ""; }
	const char *base = gettext(psStats->name.toUtf8().c_str());
	const STRUCTURE_STATS *st = castStructureStats(psStats);
	if (st == nullptr || modlayer::current() != modlayer::UNDERGROUND || modlayer::isShaftStats(st)) { return base; }
	const char *rr = nullptr;
	if (modrrstyle::isMineLamp(st)) { return base; }
	if (modlava::isUraniumStore(st)) { rr = std::max(st->baseWidth, st->baseBreadth) <= 1 ? "Kristall-Ladestation" : "Wohncontainer"; }
	else
	{
		switch (st->type)
		{
		case REF_HQ: rr = "Werkzeuglager"; break;
		case REF_POWER_GEN: rr = "Kristall-Kraftwerk"; break;
		case REF_RESEARCH: rr = "Ausbau-Station"; break;
		case REF_FACTORY: rr = "Fahrzeug-Werkstatt"; break;
		case REF_CYBORG_FACTORY: rr = "Teleport-Plattform"; break;
		case REF_VTOL_FACTORY: rr = "Landeplattform"; break;
		case REF_COMMAND_CONTROL: rr = "Funkstation"; break;
		case REF_REPAIR_FACILITY: rr = "Versorgungsstation"; break;
		case REF_REARM_PAD: rr = "Auftankplatz"; break;
		case REF_RESOURCE_EXTRACTOR: rr = "Kristall-Foerderturm"; break;
		case REF_DEFENSE:
		{
			const WzString &id = st->id;
			if (st->baseWidth == 1 && st->baseBreadth == 1 && id.contains("Tower") && !id.contains("WallTower") && !id.contains("Cooling") && !id.contains("LookOut")) { rr = "Gitter-Wachturm"; }
			break;
		}
		default: break;
		}
	}
	if (rr == nullptr) { return base; }
	static std::unordered_map<const BASE_STATS *, std::string> s_names;
	std::string &out = s_names[psStats];
	const std::string want = std::string(rr) + " (" + base + ")";
	if (out != want) { out = want; }
	return out.c_str();
}
