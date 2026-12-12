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
#include "lib/framework/string_ext.h"
#include "lib/framework/physfs_ext.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <vector>

namespace modbiome
{
namespace
{
Biome s_chosen = Biome::Standard;
Biome s_active = Biome::Standard;
int s_loadedVariant = 0;

struct Info
{
	const char *dir;    ///< Verzeichnis-Stamm im Paket (texpages/<dir>-128/, texpages/<dir>.radar, tileset/tertilesc1hwGtype_<dir>.txt)
	const char *name;   ///< Anzeige
};
// Reihenfolge = Biome-Nummern (Spielstaende, Gefechtsmenue)
const Info INFO[] = {
	{ "", "W\xC3\xBCste" },
	{ "gruen", "Gr\xC3\xBCn" },
	{ "mdwueste", "Mayday-W\xC3\xBCste" },
	{ "duenen", "D\xC3\xBCnenwelt" },
	{ "strand", "Strand" },
	{ "wald", "Wald (Endor)" },
	{ "gebirge", "Gebirge" },
	{ "eis", "Eis und Schnee" },
	{ "scgruen", "SupCom-Gr\xC3\xBCn" },
	{ "scrot", "SupCom-Rot" },
	{ "scgruenk", "SupCom-Gr\xC3\xBCn kr\xC3\xA4" "ftig" },
	{ "scrotk", "SupCom-Rot kr\xC3\xA4" "ftig" },
};
static_assert(sizeof(INFO) / sizeof(INFO[0]) == static_cast<size_t>(Biome::Count), "INFO je Biom");

/// Biom gilt auf dieser Karte (Gefecht, Wuesten-Kartensatz) und sein Paket ist da (die Biome ab 3 kommen aus dem Biom-Paket)
bool applies(Biome b)
{
	if (b == Biome::Standard || !bMultiPlayer || currentMapTileset != MAP_TILESET::ARIZONA) { return false; }
	if (static_cast<int>(b) < 3) { return true; }
	return PHYSFS_exists(astringf("texpages/%s.radar", INFO[static_cast<int>(b)].dir).c_str());
}
}

Biome family(Biome b)
{
	if (b == Biome::SupComGruenKraeftig) { return Biome::SupComGruen; }
	if (b == Biome::SupComRotKraeftig) { return Biome::SupComRot; }
	return b;
}

const char *biomeName(Biome b)
{
	const int i = static_cast<int>(b);
	return (i >= 0 && i < static_cast<int>(Biome::Count)) ? INFO[i].name : INFO[0].name;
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
	return applies(s_active) ? static_cast<int>(s_active) : 0;
}

const char *tileVariantDir(int variant)
{
	return (variant > 0 && variant < static_cast<int>(Biome::Count)) ? INFO[variant].dir : "gruen";
}

bool maydayDesert()
{
	return s_active == Biome::MaydayWueste && bMultiPlayer && currentMapTileset == MAP_TILESET::ARIZONA;
}

const char *arizonaGroundTypes()
{
	// Mayday-Wueste und die Biome aus dem Biom-Paket bringen eigene Untergruende mit (Gruen benutzt die des Wuesten-Satzes)
	static std::string s_file;
	const int v = tileVariant();
	if (v >= 2)
	{
		s_file = astringf("tileset/tertilesc1hwGtype_%s.txt", INFO[v].dir);
		if (PHYSFS_exists(s_file.c_str())) { return s_file.c_str(); }
	}
	return "tileset/tertilesc1hwGtype.txt";
}

Biome fromInt(int v)
{
	return (v > 0 && v < static_cast<int>(Biome::Count)) ? static_cast<Biome>(v) : Biome::Standard;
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

const iIMDShape *biomeTree(const WzString &featureId, uint32_t variant)
{
	if (!bMultiPlayer || currentMapTileset != MAP_TILESET::ARIZONA) { return nullptr; }
	const Biome b = family(static_cast<Biome>(tileVariant()));
	if (static_cast<int>(b) < static_cast<int>(Biome::Duenen)) { return nullptr; }
	const std::string id = featureId.toStdString();
	int kind = -1;
	if (id.compare(0, 11, "arizonatree") == 0 || (id.size() == 5 && id.compare(0, 4, "Tree") == 0)) { kind = 0; }
	else if (id.compare(0, 11, "arizonabush") == 0) { kind = 1; }
	if (kind < 0) { return nullptr; }
	// Baumarten je Biom (Baeume, Buesche)
	struct Set { std::vector<const char *> trees, bushes; };
	static const Set DUENEN = { { "cp_wuestenbaum1", "cp_schirmbaum1" }, { "cp_busch2" } };
	static const Set ROT = { { "cp_rotbaum1" }, { "cp_rotbusch1" } };
	static const Set STRAND = { { "cp_palme1", "cp_laubbaum1", "cp_schirmbaum1" }, { "cp_busch1" } };
	static const Set WALD = { { "cp_konifere1", "cp_konifere2", "cp_konifere3", "cp_laubbaum1", "cp_laubbaum2" }, { "cp_busch1", "cp_konifere3" } };
	static const Set GEBIRGE = { { "cp_konifere1", "cp_konifere2", "cp_konifere3" }, { "cp_busch1", "cp_konifere3" } };
	static const Set EIS = { { "cp_schneetanne1", "cp_schneetanne2" }, { "cp_schneetanne2" } };
	static const Set SCGRUEN = { { "cp_konifere1", "cp_konifere2", "cp_laubbaum1", "cp_laubbaum2", "cp_konifere3" }, { "cp_busch1" } };
	const Set *set = nullptr;
	switch (b)
	{
	case Biome::Duenen: set = &DUENEN; break;
	case Biome::SupComRot: set = &ROT; break;
	case Biome::Strand: set = &STRAND; break;
	case Biome::Wald: set = &WALD; break;
	case Biome::Gebirge: set = &GEBIRGE; break;
	case Biome::Eis: set = &EIS; break;
	case Biome::SupComGruen: set = &SCGRUEN; break;
	default: return nullptr;
	}
	const std::vector<const char *> &list = kind == 0 ? set->trees : set->bushes;
	const char *name = list[variant % static_cast<uint32_t>(list.size())];
	struct Slot { const iIMDShape *shape = nullptr; unsigned gen = 0; };
	static std::unordered_map<std::string, Slot> s_slots;
	Slot &sl = s_slots[name];
	if (modelCacheStale(sl.gen))
	{
		const iIMDBaseShape *m = modelGet(WzString::fromUtf8(std::string(name) + ".glb"));
		sl.shape = m != nullptr ? m->displayModel() : nullptr;
	}
	return sl.shape;
}

void syncAfterLoad()
{
	if (!texTilesetTexturesLoaded() || tileVariant() == s_loadedVariant) { return; }
	debug(LOG_INFO, "MOD: Gelaende-Variante wechselt (%d) - Bodenkacheln neu laden", tileVariant());
	const bool groundChanged = (s_loadedVariant >= 2 || tileVariant() >= 2);   // Mayday-Wueste und Biom-Paket haben eigene Untergruende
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
