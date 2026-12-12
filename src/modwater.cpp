// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (07.12.): Wassersorte - siehe modwater.h
#include "modwater.h"
#include "modbiome.h"

#include "modlayer.h"
#include "modlayermap.h"

#include "lib/framework/frame.h"
#include "game_world.h"
#include "map.h"

#include <cstdlib>

namespace modwater
{
namespace
{
int s_forced = -1;
}

int style()
{
	if (modlayermap::worldsExist() && modlayer::current() == modlayer::UNDERGROUND) { return UNDERGROUND_LAKE; }   // (11.12.)
	if (s_forced >= 0) { return s_forced; }
	static int env = -2;
	if (env == -2)
	{
		const char *e = std::getenv("WZ_WATER_STYLE");
		env = (e != nullptr && *e >= '0' && *e <= '9') ? std::atoi(e) % UNDERGROUND_LAKE : -1;
	}
	if (env >= 0) { return env; }
	// je Karte fest: kleine Pruefsumme aus Groesse und einigen Hoehen, damit dieselbe Karte immer dasselbe Wasser hat
	const WorldMapState &m = gameWorld.map;
	unsigned h = static_cast<unsigned>(m.width) * 73856093u ^ static_cast<unsigned>(m.height) * 19349663u;
	if (m.width > 0 && m.height > 0 && m.tiles != nullptr)
	{
		for (int i = 0; i < 16; i++)
		{
			const int x = (i * 7 + 3) % m.width, y = (i * 11 + 5) % m.height;
			h = h * 31u + static_cast<unsigned>(m.tiles[static_cast<size_t>(y) * m.width + x].height);
		}
	}
	// MOD (12.12.): Wasser passend zum Biom (Strand/SupCom-Gruen: tuerkise Lagune wie die SupCom-Inselkarten)
	switch (modbiome::family(static_cast<modbiome::Biome>(modbiome::tileVariant())))
	{
	case modbiome::Biome::Strand: case modbiome::Biome::SupComGruen: return TROPICAL;
	case modbiome::Biome::Wald: return NORTHSEA;
	case modbiome::Biome::Gebirge: return MOUNTAINLAKE;
	case modbiome::Biome::Eis: return ARCTIC;
	case modbiome::Biome::Duenen: case modbiome::Biome::SupComRot: return OCEAN;
	default: break;
	}
	switch (currentMapTileset)
	{
	case MAP_TILESET::ARIZONA: return (h % 3u == 0u) ? TROPICAL : OCEAN;   // Wueste: meist Ozeanblau, manchmal Lagune
	case MAP_TILESET::URBAN: return (h % 2u == 0u) ? NORTHSEA : OCEAN;
	case MAP_TILESET::ROCKIES: return (h % 2u == 0u) ? ARCTIC : MOUNTAINLAKE;
	}
	return OCEAN;
}

void setStyle(int s)
{
	s_forced = (s >= 0 && s < STYLE_COUNT) ? s : -1;
}
}
