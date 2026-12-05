// SPDX-License-Identifier: GPL-2.0-or-later
//
// MOD (01.12.): Gelaende-Variante fuer Wuestenkarten. Siehe modbiome.h.

#include "lib/framework/frame.h"
#include "modbiome.h"

#include "display3d.h"
#include "lighting.h"
#include "map.h"
#include "multiplay.h"
#include "terrain.h"
#include "texture.h"
#include "lib/framework/wzstring.h"
#include "lib/framework/physfs_ext.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"

#include <algorithm>
#include <cstdlib>
#include <string>

namespace modbiome
{
namespace
{
Biome s_chosen = Biome::Standard;
Biome s_active = Biome::Standard;
int s_loadedVariant = 0;
}

Biome chosen() { return s_chosen; }
void choose(Biome b) { s_chosen = b; }

void startGame(bool fromSkirmishMenu)
{
	s_active = fromSkirmishMenu ? s_chosen : Biome::Standard;
	if (const char *t = getenv("WZ_MOD_BIOME")) { s_active = fromInt(atoi(t)); }   // Sichttest (Xvfb): Biom erzwingen
}

int tileVariant()
{
	return greenTiles() ? 1 : (maydayDesert() ? 2 : 0);
}

const char *tileVariantDir(int variant) { return variant == 2 ? "mdwueste" : "gruen"; }

bool maydayDesert()
{
	return s_active == Biome::MaydayWueste && bMultiPlayer && currentMapTileset == MAP_TILESET::ARIZONA;
}

const char *arizonaGroundTypes()
{
	static const char *const MD = "tileset/tertilesc1hwGtype_mdwueste.txt";
	return (maydayDesert() && PHYSFS_exists(MD)) ? MD : "tileset/tertilesc1hwGtype.txt";
}

Biome fromInt(int v)
{
	return v == 1 ? Biome::Gruen : (v == 2 ? Biome::MaydayWueste : Biome::Standard);
}

Biome active() { return s_active; }
void setActive(Biome b) { s_active = b; }

bool greenTiles()
{
	return s_active == Biome::Gruen && bMultiPlayer && currentMapTileset == MAP_TILESET::ARIZONA;
}

void noteLoaded(int variant) { s_loadedVariant = variant; }

bool greenTree(const WzString &featureId, uint32_t variant, GreenTree &out)
{
	if (!greenTiles()) { return false; }
	// Baeume (arizonatree1..6, Tree1..3) -> einer der 6 gruenen Baeume, Buesche (arizonabush1..4) -> einer der 4 Buesche;
	// welcher, entscheidet die Lage (gleiche Baumart auf der Karte sieht nicht ueberall gleich aus)
	const std::string id = featureId.toStdString();
	int kind = -1;
	if (id.compare(0, 11, "arizonatree") == 0 || (id.size() == 5 && id.compare(0, 4, "Tree") == 0)) { kind = 0; }
	else if (id.compare(0, 11, "arizonabush") == 0) { kind = 1; }
	if (kind < 0) { return false; }
	const int count = (kind == 0) ? 6 : 4;
	const int num = 1 + static_cast<int>(variant % static_cast<uint32_t>(count));
	struct Slot { iIMDBaseShape *sprite = nullptr, *shadow = nullptr; unsigned gen = 0; };
	static Slot slots[2][7];
	Slot &sl = slots[kind][num];
	if (modelCacheStale(sl.gen))
	{
		const std::string stem = std::string(kind == 0 ? "gruenbaum" : "gruenbusch") + std::to_string(num);
		sl.sprite = modelGet(WzString::fromUtf8(stem + ".pie"));
		sl.shadow = modelGet(WzString::fromUtf8(stem + "_s.pie"));
	}
	if (sl.sprite == nullptr) { return false; }
	out.sprite = sl.sprite->displayModel();
	out.shadow = sl.shadow ? sl.shadow->displayModel() : nullptr;
	return out.sprite != nullptr;
}

void syncAfterLoad()
{
	if (!texTilesetTexturesLoaded() || tileVariant() == s_loadedVariant) { return; }
	debug(LOG_INFO, "MOD: Gelaende-Variante wechselt (%d) - Bodenkacheln neu laden", tileVariant());
	const bool groundChanged = (s_loadedVariant == 2) != (tileVariant() == 2);   // Mayday-Wueste hat eigene Untergruende (Normal/Hoch)
	reloadTileTextures();
	if (groundChanged)
	{
		mapReloadGroundTypes();
		reloadTerrainTextures();
	}
	dirtyAllSectors();
	setDefaultFogColour();
	// Himmel: setSkyBox tauscht den Wuestenhimmel bei Gruen selbst - hier nur erneut auflegen
	if (greenTiles() && getCurrentSkyboxPage() == "texpages/page-25-sky-arizona.png")
	{
		const std::string page = getCurrentSkyboxPage();
		setSkyBox(page.c_str(), getCurrentSkyboxWindSpeed(), getCurrentSkyboxScale());
	}
}
}
