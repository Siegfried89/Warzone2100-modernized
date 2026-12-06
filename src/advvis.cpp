/*
	This file is part of Warzone 2100.
	Copyright (C) 1999-2004  Eidos Interactive
	Copyright (C) 2005-2020  Warzone 2100 Project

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
/**
 * @file advvis.c
 *
 * Makes smooth transitions for terrain visibility.
 */

#include "lib/framework/frame.h"

#include "advvis.h"
#include "profiling.h"
#include "map.h"
#include "game_world.h"

// ------------------------------------------------------------------------------------
#define FADE_IN_TIME	(GAME_TICKS_PER_SEC/10)
#define	START_DIVIDE	(8)

// MOD (Nutzer 06.12. 22:43 "Fog of war nicht wie in WZ, sehr dunkel und schwarz, sondern wie in C&C3: sehr hell, die Karte ist
// ueberall zu sehen, nur nicht die Einheiten und Gebaeude"): jede Kachel ist von Anfang an aufgedeckt; ausserhalb der eigenen Sicht
// nur leicht gedaempft (MOD_FOG_DIM). Verborgen bleiben fremde Einheiten und noch nie gesehene Gebaeude (Spielzustand unveraendert).

// For display only (*NOT* for use in game state calculations)
inline float getTileIllumination(const MAPTILE *psTile)
{
	return psTile->ambientOcclusion; // sunlight is handled by shaders so only AO needed for lightmap
}

static inline float fogTarget(const MAPTILE *psTile, PlayerMask playerAllianceBits)
{
	const float full = getTileIllumination(psTile);
	return (godMode || (playerAllianceBits & (satuplinkbits | psTile->sensorBits))) ? full : full * MOD_FOG_DIM;
}

// ------------------------------------------------------------------------------------
void	avUpdateTiles(WorldMapState& mapState)
{
	WZ_PROFILE_SCOPE(avUpdateTiles);
	const int len = mapState.height * mapState.width;
	const float increment = graphicsTimeAdjustedIncrement(FADE_IN_TIME);	// call once per frame
	const PlayerMask playerAllianceBits = (selectedPlayer < MAX_PLAYER_SLOTS) ? alliancebits[selectedPlayer] : 0;

	for (int i = 0; i < len; i++)
	{
		MAPTILE *psTile = &mapState.tiles[i];
		const float maxLevel = fogTarget(psTile, playerAllianceBits);
		if (psTile->level > maxLevel)
		{
			psTile->level = MAX(psTile->level - increment, maxLevel);
		}
		else if (psTile->level < maxLevel)
		{
			psTile->level = MIN(psTile->level + increment, maxLevel);
		}
	}
}

// ------------------------------------------------------------------------------------
UDWORD	avGetObjLightLevel(BASE_OBJECT const *psObj, UDWORD origLevel)
{
	float div = (float)psObj->visibleForLocalDisplay() / 255.f;
	unsigned int lowest = origLevel / START_DIVIDE;
	unsigned int newLevel = static_cast<unsigned int>(div * origLevel);

	if (newLevel < lowest)
	{
		newLevel = lowest;
	}

	return newLevel;
}

// ------------------------------------------------------------------------------------
// MOD (06.12.): die Karte ist immer aufgedeckt (Nebel wie C&C3) - Skripte (setRevealStatus(false) in Kampagnen-Regeln) und die
// Taste "Aufdecken" aendern daran nichts mehr
bool	getRevealStatus()
{
	return true;
}

// ------------------------------------------------------------------------------------
void	setRevealStatus(bool val)
{
	debug(LOG_FOG, "setRevealStatus(%s) ignoriert: Karte immer aufgedeckt", val ? "true" : "false");
}

// ------------------------------------------------------------------------------------
void	preProcessVisibility(WorldMapState& mapState)
{
	const PlayerMask playerAllianceBits = (selectedPlayer < MAX_PLAYER_SLOTS) ? alliancebits[selectedPlayer] : 0;
	for (int i = 0; i < mapState.width * mapState.height; i++)
	{
		mapState.tiles[i].level = fogTarget(&mapState.tiles[i], playerAllianceBits);
	}
}
// ------------------------------------------------------------------------------------
