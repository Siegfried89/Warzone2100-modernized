// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Betonboden unter Gebaeuden (siehe modconcrete.h)
#include "modconcrete.h"

#include "lib/framework/frame.h"
#include "lib/framework/file.h"

#include "game_world.h"
#include "map.h"
#include "structure.h"
#include "structuredef.h"
#include "terrain.h"
#include "texture.h"
#include "multiplay.h"   // scavengerSlot

#include <physfs.h>

#include <cstdio>
#include <string>

namespace modconcrete
{
namespace
{
int s_first = -2;            // -2 = noch nicht gelesen, -1 = keine Betonkacheln im Mod
int s_maskIndex[256];

// Kanten: N=1, O=2, S=4, W=8; Ecken (nur wenn beide angrenzenden Kanten frei sind): NO=16, SO=32, SW=64, NW=128
int canonical(int m)
{
	const int e = m & 15;
	int c = 0;
	if ((m & 16) && !(e & (1 | 2))) { c |= 16; }
	if ((m & 32) && !(e & (4 | 2))) { c |= 32; }
	if ((m & 64) && !(e & (4 | 8))) { c |= 64; }
	if ((m & 128) && !(e & (1 | 8))) { c |= 128; }
	return e | c;
}

void load()
{
	if (s_first != -2) { return; }
	s_first = -1;
	for (int &v : s_maskIndex) { v = -1; }
	if (!PHYSFS_exists("mf/concrete.txt")) { return; }
	char *buf = nullptr;
	UDWORD size = 0;
	if (!loadFile("mf/concrete.txt", &buf, &size) || buf == nullptr) { return; }
	const std::string txt(buf, size);
	free(buf);
	int first = 0, count = 0;
	if (sscanf(txt.c_str(), "%d %d", &first, &count) != 2) { return; }
	int idx = 1;   // 0 = voller Beton
	for (int m = 1; m < 256; ++m)
	{
		if (canonical(m) == m) { s_maskIndex[m] = idx++; }
	}
	if (count != idx || first < 256 || first + count > 256 + modExtTileCount || first + count - 1 > TILE_NUMMASK)
	{
		debug(LOG_ERROR, "MOD Beton: Kachelliste passt nicht (erste %d, Anzahl %d, erwartet %d, Zusatzkacheln %d)", first, count, idx, modExtTileCount);
		for (int &v : s_maskIndex) { v = -1; }
		return;
	}
	s_first = first;
	debug(LOG_INFO, "MOD Beton: %d Kacheln ab Nr. %d", count, first);
}

/// (Nutzer 07.12. 13:55 "zwei Versionen"): kleine Scav-Gebaeude bekommen Beton mit kleinen Platten (modtex/concrete_s), die klobigen
/// Projekt- und anderen Fraktionsgebaeude die grossen Platten
bool smallStyle(const STRUCTURE *psStruct)
{
	if (psStruct == nullptr || psStruct->pStructureType == nullptr) { return false; }
	if (psStruct->player == scavengerSlot()) { return true; }
	const WzString &id = psStruct->pStructureType->id;
	return id.startsWith("A0BaBa") || id.startsWith("A0Old") || id.startsWith("A0OilTowerV") || id.contains("Scav") || id.contains("scav");
}

/// 0 = kein Gebaeude-Beton, 1 = grosse Platten, 2 = kleine (Scav)
int kindAt(WorldMapState &m, int x, int y)
{
	if (x < 0 || y < 0 || x >= m.width || y >= m.height) { return 0; }
	const MAPTILE *t = mapTile(m, x, y);
	if (!TileHasStructure(t)) { return 0; }
	const STRUCTURE *ps = castStructure(t->psObject);
	if (!wants(ps)) { return 0; }
	return (modSmallConcreteFirst >= 0 && smallStyle(ps)) ? 2 : 1;
}

bool concreteAt(WorldMapState &m, int x, int y)
{
	return kindAt(m, x, y) != 0;
}

// (Wunsch 21.11. 15:40/16:47 "da liegt noch ein Stueck von der Betontextur auf dem Boden, ueber der Strasse"): die Strassenkacheln mit
// Erdrand (Arizona 37 und 47: Asphalt, weisse Randlinie, schmaler Erdstreifen) zaehlen im Kachelsatz als "gebackene Erde", nicht als
// Strasse - der weiche Betonrand eines Gebaeudes (oder des Karten-Betons) daneben lief deshalb ueber Randlinie und Asphalt. Alle
// Strassenkacheln (auch Kreuzung 57 und gerade Strasse 59) haben Vorrang vor dem Beton.
bool roadTile(const MAPTILE *t)
{
	if (terrainType(t) == TER_ROAD) { return true; }
	if (currentMapTileset != MAP_TILESET::ARIZONA) { return false; }
	const unsigned n = TileNumber_tile(t->texture);
	return n == 37 || n == 47 || n == 57 || n == 59;
}
}

bool wants(const STRUCTURE *psStruct)
{
	if (psStruct == nullptr || psStruct->pStructureType == nullptr) { return false; }
	switch (psStruct->pStructureType->type)
	{
	case REF_FACTORY:
	case REF_CYBORG_FACTORY:
	case REF_VTOL_FACTORY:
	case REF_POWER_GEN:
	case REF_HQ:                 // (Wunsch 17.11. 22:13) "grundsaetzlich alles, was auf Beton steht" - die grossen Basisgebaeude
	case REF_RESEARCH:
	case REF_REPAIR_FACILITY:
	case REF_COMMAND_CONTROL:
	case REF_SAT_UPLINK:
	case REF_LASSAT:
	case REF_REARM_PAD:           // (Wunsch 06.12. 02:56 "die hellen Scav-Fabriken ... jetzt haben sie eine schoene Praesenz - mit den
	case REF_RESOURCE_EXTRACTOR:  //  anderen bitte auch"): auch Landeplaetze, Bohrtuerme und die uebrigen Basis-Gebaeude (unten)
		return true;
	default:
		break;
	}
	const WzString &id = psStruct->pStructureType->id;
	if (psStruct->pStructureType->type == REF_GENERIC)
	{
		// Basis-Gebaeude aller Fraktionen (Lager, Labore, Energie, Metal-Fatigue-Anlagen); nicht: Siedlungen/Ruinen, Masten, Zaunkasten, Schacht
		static const char *const kBase[] = {"A0BaBaHut", "A0BaBaOilStore", "A0BaBaWarehouse", "A0OldFactory", "A0OilTowerV", "A0Lab", "A0EnergyBank",
		                                    "A0UraniumStore", "A0SatelliteModule", "A0LaserSatellite", "A0MaydaySolar", "A0SolarPanel", "MFS_"};
		for (const char *pre : kBase)
		{
			if (id.startsWith(pre)) { return true; }
		}
	}
	return id.compare("A0BaBaATC") == 0 || id.compare("A0BaBaCrane") == 0 || id.compare("A0BaBaRefinery") == 0
	       || id.startsWith("A0NuclearPlant") || id.startsWith("A0RocketSilo") || id.startsWith("A0Substation");   // (Wunsch 17.11. 21:34) Atomkraftwerk auf Beton mit weich auslaufendem Rand
}

int firstTile()
{
	load();
	return s_first;
}

int overrideTexture(WorldMapState &m, int x, int y, bool classic)
{
	load();
	if (s_first < 0) { return -1; }
	if (const int kind = kindAt(m, x, y))
	{
		constexpr int split = DIST_TILE / TILE_UNITS;   // (Kachel-Viertelung: eine Drehung je Original-Kachel)
		const unsigned rot = static_cast<unsigned>((x / split) * 7 + (y / split) * 13) & 3u;
		const int first = kind == 2 ? modSmallConcreteFirst : s_first;
		return static_cast<int>((static_cast<unsigned>(first) & TILE_NUMMASK) | (rot << TILE_ROTSHIFT));
	}
	if (classic) { return -1; }
	const MAPTILE *t = mapTile(m, x, y);
	// (Bug 06.12. "bei der Remastered HQ Grafik gibt es noch keine Betonboden-Transitions - zu sehen an den Scav-Fabriken und vielen
	// anderen Gebaeuden"): in Remastered (HQ) sind 57 der 78 Arizona-Kacheln Decals (Gestruepp, Geroell ...) - rund um die Gebaeude
	// bekam darum fast kein Feld den weichen Betonrand. Jetzt ersetzt der Rand das Decal einer Original-Kachel; nur Mod-Zusatzkacheln
	// (Krater, Landfills, Inseln) behalten ihr eigenes Bild, Strassen/Wasser/Klippen wie bisher.
	if (TILE_HAS_DECAL(t) && (modBaseTileCount <= 0 || static_cast<int>(TileNumber_tile(t->texture)) >= modBaseTileCount)) { return -1; }
	const unsigned char tt = terrainType(t);
	if (tt == TER_WATER || tt == TER_CLIFFFACE || roadTile(t)) { return -1; }
	int mask = 0;
	bool anyBig = false;
	static const int NX[8] = {0, 1, 0, -1, 1, 1, -1, -1};
	static const int NY[8] = {-1, 0, 1, 0, -1, 1, 1, -1};
	for (int k = 0; k < 8; ++k)
	{
		const int kind = kindAt(m, x + NX[k], y + NY[k]);
		if (kind != 0) { mask |= 1 << k; anyBig = anyBig || kind == 1; }
	}
	mask = canonical(mask);
	if (mask == 0 || s_maskIndex[mask] < 0) { return -1; }
	// Rand wie der Nachbar-Beton; grenzen beide Sorten an, gewinnen die grossen Platten
	return ((anyBig || modSmallConcreteFirst < 0 ? s_first : modSmallConcreteFirst) + s_maskIndex[mask]) & TILE_NUMMASK;
}

namespace
{
// Karten-Beton (voll graue Kacheln): Arizona 22 und 77 ("a_concrete" an allen vier Ecken)
bool mapConcrete(WorldMapState &m, int x, int y)
{
	if (x < 0 || y < 0 || x >= m.width || y >= m.height || currentMapTileset != MAP_TILESET::ARIZONA) { return false; }
	const unsigned t = TileNumber_tile(mapTile(m, x, y)->texture);
	return t == 22 || t == 77;
}
}

int classicDecal(WorldMapState &m, int x, int y, int decalNo, bool waterOnly)
{
	constexpr int BASE = 1048576;
	if (waterOnly)
	{
		return BASE + 17;   // Wasser-Kachel 17 (alle mitgelieferten Kachelsaetze)
	}
	load();
	if (x < 0 || y < 0 || x >= m.width || y >= m.height || decalNo >= 4095) { return decalNo; }
	const MAPTILE *t = mapTile(m, x, y);
	// (18.11.) auch Felder mit Gestruepp-/Decal-Kachel bekommen den weichen Rand - in der Klassik ist jede Kachel ein Decal, und rund um die
	// Gebaeude liegen fast nur solche Felder (deshalb endete der Beton dort hart an der Kachelkante, an der LZ aber weich)
	if (TileNumber_tile(t->texture) == MOD_TILE_VOID || TileNumber_tile(t->texture) == MOD_TILE_SPACEVOID) { return decalNo; }
	const unsigned char tt = terrainType(t);
	// (18.11. 12:19 "der Beton soll nicht in Strassen hineinbluten - da sollte die Strasse Vorrang haben"): kein Betonrand auf Strassenfeldern
	if (tt == TER_WATER || tt == TER_CLIFFFACE || roadTile(t)) { return decalNo; }
	const bool structOk = s_first >= 0;
	if ((structOk && concreteAt(m, x, y)) || mapConcrete(m, x, y)) { return decalNo; }
	static const int DX[8] = {0, 1, 0, -1, 1, 1, -1, -1};
	static const int DY[8] = {-1, 0, 1, 0, -1, 1, 1, -1};
	int mask = 0;
	bool anyStruct = false, anyBig = false;
	for (int k = 0; k < 8; ++k)
	{
		const int kind = structOk ? kindAt(m, x + DX[k], y + DY[k]) : 0;
		if (kind != 0 || mapConcrete(m, x + DX[k], y + DY[k]))
		{
			mask |= 1 << k;
			anyStruct = anyStruct || kind != 0;
			anyBig = anyBig || kind == 1;
		}
	}
	mask = canonical(mask);
	if (mask == 0) { return decalNo; }
	const int layer = anyStruct ? ((anyBig || modSmallConcreteFirst < 0) ? s_first : modSmallConcreteFirst) : 22;
	if (layer < 0 || layer > 511) { return decalNo; }
#if defined(WZ_MOD_FINE_GRID)
	constexpr int fine = 1;
#else
	constexpr int fine = 0;
#endif
	return BASE * (2 + fine + 2 * layer) + 4096 * mask + (decalNo >= 0 ? decalNo : 4095);
}

bool isEdgeTile(int tex)
{
	const int n = tex >= 0 ? static_cast<int>(TileNumber_tile(static_cast<unsigned short>(tex))) : -1;
	return s_first >= 0 && tex >= 0 && n != s_first && n != modSmallConcreteFirst;
}

void footprintChanged(const STRUCTURE *psStruct, int tileX, int tileY, int sizeX, int sizeY)
{
	if (!wants(psStruct)) { return; }
	for (int y = tileY - 1; y <= tileY + sizeY; ++y)
	{
		for (int x = tileX - 1; x <= tileX + sizeX; ++x)
		{
			if (x >= 0 && y >= 0 && x < gameWorld.map.width && y < gameWorld.map.height) { markTileDirty(x, y); }
		}
	}
}

bool replacesBasePlate(const STRUCTURE *psStruct)
{
	if (psStruct == nullptr || psStruct->isBlueprint()) { return false; }
	load();
	return s_first >= 0 && wants(psStruct);
}

void reset()
{
	s_first = -2;
}
}
