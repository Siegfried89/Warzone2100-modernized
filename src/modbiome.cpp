// SPDX-License-Identifier: GPL-2.0-or-later
//
// MOD (01.12.): Gelaende-Variante fuer Wuestenkarten. Siehe modbiome.h.

#include "lib/framework/frame.h"
#include "modbiome.h"

#include "map.h"
#include "multiplay.h"
#include "terrain.h"
#include "texture.h"

namespace modbiome
{
namespace
{
Biome s_chosen = Biome::Standard;
Biome s_active = Biome::Standard;
bool s_loadedGreen = false;
}

Biome chosen() { return s_chosen; }
void choose(Biome b) { s_chosen = b; }

void startGame(bool fromSkirmishMenu)
{
	s_active = fromSkirmishMenu ? s_chosen : Biome::Standard;
}

Biome active() { return s_active; }
void setActive(Biome b) { s_active = b; }

bool greenTiles()
{
	return s_active == Biome::Gruen && bMultiPlayer && currentMapTileset == MAP_TILESET::ARIZONA;
}

void noteLoaded(bool green) { s_loadedGreen = green; }

void syncAfterLoad()
{
	if (!texTilesetTexturesLoaded() || greenTiles() == s_loadedGreen) { return; }
	debug(LOG_INFO, "MOD: Gelaende-Variante wechselt (%s) - Bodenkacheln neu laden", greenTiles() ? "gruen" : "standard");
	reloadTileTextures();
	dirtyAllSectors();
}
}
