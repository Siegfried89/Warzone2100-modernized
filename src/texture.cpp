// SPDX-License-Identifier: GPL-2.0-or-later

/*
	This file is part of Warzone 2100.
	Copyright (C) 1999-2004  Eidos Interactive
	Copyright (C) 2005-2026  Warzone 2100 Project (https://github.com/Warzone2100)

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
 * @file texture.c
 * This is where we do texture atlas generation.
 */

#include "lib/framework/frame.h"
#include "lib/framework/modtime.h"

#include <string.h>
#include <physfs.h>
#include <map>
#include <string>

#include "lib/framework/file.h"
#include "lib/framework/string_ext.h"
#include "lib/framework/physfs_ext.h"

#include "lib/ivis_opengl/pietypes.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/ivis_opengl/tex.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/screen.h"

#include "display3ddef.h"
#include "texture.h"
#include "modbiome.h"
#include "modconcrete.h"   // MOD (07.12.): eigene Betonkacheln
#include "radar.h"
#include "map.h"
#include "terrain.h"

#define MIPMAP_MAX			512

/* Texture page and coordinates for each tile */
TILE_TEX_INFO tileTexInfo[MAX_TILES];
int modExtTileCount = 0;
int modSmallConcreteFirst = -1;

static size_t firstPage; // the last used page before we start adding terrain textures
gfx_api::texture_array *decalTexArr = nullptr;
gfx_api::texture_array *decalNormalArr = nullptr;
gfx_api::texture_array *decalSpecularArr = nullptr;
gfx_api::texture_array *decalHeightArr = nullptr;
static int mipmap_max, mipmap_levels;
static int maxTextureSize = 2048; ///< the maximum size texture we will create

void setTextureSize(int texSize)
{
	if (texSize < 16 || texSize % 16 != 0)
	{
		debug(LOG_ERROR, "Attempted to set bad texture size %d! Ignored.", texSize);
		return;
	}
	maxTextureSize = texSize;
	debug(LOG_TEXTURE, "texture size set to %d", texSize);
}

int getTextureSize()
{
	return maxTextureSize;
}

int getCurrentTileTextureSize()
{
	return mipmap_max;
}

int getMaxTileTextureSize(std::string dir)
{
	int res = MIPMAP_MAX;
	while (res > 0 && !PHYSFS_exists(WzString::fromUtf8(dir + "-" + std::to_string(res) + "/tile-00.ktx2")) && !PHYSFS_exists(WzString::fromUtf8(dir + "-" + std::to_string(res) + "/tile-00.png")))
		res /= 2;
	return res;
}

// Set when texLoad has loaded a tileset's texture pages, cleared by map shutdown - so tileset reloads know whether there is anything to reload
static bool tilesetTexturesLoaded = false;

bool texLoad(const char *fileName)
{
	ModLoadTimer modTimer(std::string("Gelaendekacheln ") + (fileName ? fileName : ""), 0);   // MOD 16.11.
	char fullPath[PATH_MAX], partialPath[PATH_MAX], *buffer;
	unsigned int i, j, k, size;
	iV_Image textureAtlas;

	firstPage = pie_NumberOfPages();

	// The texpage set being loaded names the tileset - so this is where the map layer learns which tileset the loaded level uses
	currentMapTileset = mapTilesetDirToTileset(fileName);
	tilesetTexturesLoaded = true;

	// reset defaults
	const int maxTileTexSize = getMaxTileTextureSize(fileName);
	mipmap_max = maxTileTexSize;
	mipmap_levels = (int)log2(mipmap_max / 8); // 4 for 128

	int32_t max_texture_size = gfx_api::context::get().get_context_value(gfx_api::context::context_value::MAX_TEXTURE_SIZE);

	while (max_texture_size < mipmap_max * TILES_IN_PAGE_COLUMN)
	{
		mipmap_max /= 2;
		mipmap_levels--;
		debug(LOG_ERROR, "Max supported texture size %dx%d is too low - reducing texture detail to %dx%d.",
		      (int)max_texture_size, (int)max_texture_size, mipmap_max, mipmap_max);
		ASSERT(mipmap_levels > 0, "Supported texture size %d is too low to load any mipmap levels!",
		       (int)max_texture_size);
		if (mipmap_levels == 0)
		{
			debug(LOG_FATAL, "Supported texture size %d is too low to load any mipmap levels!: %s", (int)max_texture_size, fileName);
			exit(1);
		}
	}
	while (maxTextureSize < mipmap_max)
	{
		mipmap_max /= 2;
		mipmap_levels--;
		debug(LOG_TEXTURE, "Downgrading texture quality to %d due to user setting %d", mipmap_max, maxTextureSize);
	}

	/* Get and set radar colours */

	ssprintf(fullPath, "%s.radar", fileName);
	if (!loadFile(fullPath, &buffer, &size))
	{
		debug(LOG_FATAL, "texLoad: Could not find radar colours at %s", fullPath);
		abort(); // cannot recover; we could possibly generate a random palette?
	}
	i = 0; // tile
	j = 0; // place in buffer
	do
	{
		unsigned int r, g, b;
		int cnt = 0;

		k = sscanf(buffer + j, "%2x%2x%2x%n", &r, &g, &b, &cnt);
		j += cnt;
		if (k >= 3)
		{
			radarColour(i, r, g, b);
		}
		i++; // next tile
	}
	while (k >= 3 && j + 6 < size && i < MAX_TILES);
	free(buffer);

	// MOD (01.12.): Gelaende-Variante "Gruen" (nur Gefecht auf Wuestenkarten): eigene Radarfarben und Bodenkacheln
	const int modVariant = modbiome::tileVariant();
	const bool modGreen = modVariant != 0;
	const char *modVarDir = modbiome::tileVariantDir(modVariant);   // (05.12. M2) "gruen" oder "mdwueste"
	modbiome::noteLoaded(modVariant);
	const std::string modVarRadar = astringf("texpages/%s.radar", modVarDir);
	if (modGreen && PHYSFS_exists(modVarRadar.c_str()) && loadFile(modVarRadar.c_str(), &buffer, &size))
	{
		unsigned int gi = 0, gj = 0, gk = 0;
		do
		{
			unsigned int r, g, b;
			int cnt = 0;
			gk = sscanf(buffer + gj, "%2x%2x%2x%n", &r, &g, &b, &cnt);
			gj += cnt;
			if (gk >= 3) { radarColour(gi, r, g, b); }
			gi++;
		}
		while (gk >= 3 && gj + 6 < size && gi < MAX_TILES);
		free(buffer);
	}

	// MOD: Zusatzkacheln (MF-Inseln) - Anzahl + Radarfarben aus texpages/modisland.txt
	modExtTileCount = 0;
	memset(modExtCliff, 0, sizeof(modExtCliff));
	{
		char *xbuf = nullptr;
		UDWORD xsize = 0;
		if (PHYSFS_exists("texpages/modisland.txt") && loadFile("texpages/modisland.txt", &xbuf, &xsize))   // (30.11.) fehlt im Originalspiel: still ueberspringen
		{
			int cnt0 = 0, pos = 0;
			if (sscanf(xbuf, "%d%n", &cnt0, &pos) == 1 && cnt0 > 0 && 256 + cnt0 <= MAX_TILES)
			{
				int e = 0;
				for (; e < cnt0; ++e)
				{
					unsigned int r, g, b;
					int c2 = 0;
					if (sscanf(xbuf + pos, " %2x%2x%2x%n", &r, &g, &b, &c2) < 3) { break; }
					pos += c2;
					radarColour(256 + e, r, g, b);
				}
				if (e == cnt0) { modExtTileCount = cnt0; }
				debug(LOG_INFO, "MOD: Inselkacheln geladen: %d von %d", e, cnt0);
				// MOD (Nutzer 07.12. 13:55 "zwei Versionen - fuer die kleinen Scav-Gebaeude kleinere Kacheln"): zweiter Betonsatz aus base.wz
				// (47 Kacheln) hinter den Paket-Kacheln - nur wenn das Paket Beton mitbringt
				modSmallConcreteFirst = -1;
				if (modExtTileCount == cnt0 && PHYSFS_exists("mf/concrete.txt") && PHYSFS_exists("modtex/concrete_s/tile-0.png") && 256 + cnt0 + 47 <= MAX_TILES)
				{
					modSmallConcreteFirst = 256 + cnt0;
					for (int q = 0; q < 47; ++q) { radarColour(256 + cnt0 + q, 0x8a, 0x86, 0x80); }
					modExtTileCount = cnt0 + 47;
				}
			}
			free(xbuf);
		}
	}
	// MOD (Wunsch 30.11. "die Waende auch so wie in MF"): Zusatzkacheln, die Fels sind (blockieren wie eine Felswand) - Nummern oder
	// Bereiche "a-b" in texpages/modislandfels.txt
	if (modExtTileCount > 0 && PHYSFS_exists("texpages/modislandfels.txt"))
	{
		char *fbuf = nullptr;
		UDWORD fsize = 0;
		if (loadFile("texpages/modislandfels.txt", &fbuf, &fsize))
		{
			const std::string txt(fbuf, fsize);
			free(fbuf);
			size_t pos = 0;
			while (pos < txt.size())
			{
				if (!isdigit(static_cast<unsigned char>(txt[pos]))) { ++pos; continue; }
				size_t used = 0;
				const int a0 = std::stoi(txt.substr(pos), &used);
				pos += used;
				int a1 = a0;
				if (pos + 1 < txt.size() && txt[pos] == '-' && isdigit(static_cast<unsigned char>(txt[pos + 1])))
				{
					a1 = std::stoi(txt.substr(pos + 1), &used);
					pos += used + 1;
				}
				for (int id = std::max(a0, MOD_TILE_VOID + 1); id <= a1 && id < MOD_TILE_VOID + modExtTileCount; ++id) { modExtCliff[id - MOD_TILE_VOID] = 1; }
			}
		}
	}

	/* Now load the actual tiles */
	{
		int xSize = 1;
		int ySize = 1;
		const int xLimit = TILES_IN_PAGE_COLUMN * mipmap_max;
		const int yLimit = TILES_IN_PAGE_ROW * mipmap_max;

		// pad width and height into ^2 values
		while (xLimit > (xSize *= 2)) {}
		while (yLimit > (ySize *= 2)) {}

		ssprintf(partialPath, "%s-%d", fileName, maxTileTexSize);

		bool has_nm = false, has_sm = false, has_hm = false;
		bool has_auxillary_texture_info = false;
		int maxTileNo = 0;

		WZ_PHYSFS_enumerateFiles(partialPath, [&](const char *fileName) -> bool {
			size_t len = strlen(fileName);
			auto hasSuffix = [&](const char *suf) -> bool {
				size_t l = strlen(suf);
				return len >= l && strncmp(fileName + len - l, suf, l) == 0;
			};
			has_nm |= hasSuffix("_nm.png") || hasSuffix("_nm.ktx2");
			has_sm |= hasSuffix("_sm.png") || hasSuffix("_sm.ktx2");
			has_hm |= hasSuffix("_hm.png") || hasSuffix("_hm.ktx2");
			int tile = 0;
			if (sscanf(fileName, "tile-%02d.png", &tile) == 1) {
				maxTileNo = std::max(maxTileNo, tile);
			}
			return true;
		});
		has_auxillary_texture_info = has_nm | has_sm | has_hm;

		// MOD (16.11.): Kacheln, die es nur in einer ANDEREN Groesse gibt (z.B. Zusatzkacheln eines Mods nur in -128, waehrend die
		// HQ-Grafik -256 nutzt) - werden von dort geladen und beim Laden auf die Kachelgroesse skaliert (vorher: Absturz/fehlende Kacheln)
		std::map<int, std::string> modOtherSizeTiles;
		for (int s = MIPMAP_MAX; s >= 16; s /= 2)
		{
			if (s == maxTileTexSize) { continue; }
			const std::string dir = astringf("%s-%d", fileName, s);
			WZ_PHYSFS_enumerateFiles(dir.c_str(), [&](const char *fn) -> bool {
				int tile = -1;
				if (sscanf(fn, "tile-%d", &tile) != 1 || tile < 0 || tile >= 256) { return true; }
				const std::string expectPng = astringf("tile-%02d.png", tile), expectKtx = astringf("tile-%02d.ktx2", tile);
				if (expectPng != fn && expectKtx != fn) { return true; }
				if (modOtherSizeTiles.count(tile) == 0) { modOtherSizeTiles[tile] = dir + "/" + expectPng; }
				maxTileNo = std::max(maxTileNo, tile);
				return true;
			});
		}
		debug(LOG_TEXTURE, "texLoad: Found %d tiles", maxTileNo);
		delete decalTexArr; decalTexArr = nullptr;
		delete decalNormalArr; decalNormalArr = nullptr;
		delete decalSpecularArr; decalSpecularArr = nullptr;
		delete decalHeightArr; decalHeightArr = nullptr;

		WzString fullPath_nm;
		WzString fullPath_sm;
		WzString fullPath_hm;

		std::vector<WzString> tile_base_filepaths; tile_base_filepaths.reserve(maxTileNo+1);
		std::vector<WzString> tile_nm_filepaths; tile_nm_filepaths.reserve(maxTileNo+1);
		std::vector<WzString> tile_sm_filepaths; tile_sm_filepaths.reserve(maxTileNo+1);
		std::vector<WzString> tile_hm_filepaths; tile_hm_filepaths.reserve(maxTileNo+1);

		std::vector<WzString> usedFilenames_tmp;
		for (k = 0; k <= maxTileNo; ++k)
		{
			if (modGreen)
			{
				// MOD (01.12.): gruene Kachel gleicher Nummer, falls vorhanden (eigene Groesse, sonst 128er - wird beim Laden skaliert)
				std::string greenPath = astringf("texpages/%s-%d/tile-%02d.png", modVarDir, maxTileTexSize, k);
				if (!PHYSFS_exists(greenPath.c_str())) { greenPath = astringf("texpages/%s-128/tile-%02d.png", modVarDir, k); }
				// (12.12.) Biom-Paket: fuer die Gelaende-Stufen ueber Klassik eigene Kacheln mit Durchsicht (Decals liegen auf den
				// Untergruenden - deckende Klassik-Kacheln zeichneten dort Quadrate)
				if (getTerrainShaderQuality() != TerrainShaderQuality::CLASSIC)
				{
					std::string hq = astringf("texpages/%s-hq-%d/tile-%02d.png", modVarDir, maxTileTexSize, k);
					if (!PHYSFS_exists(hq.c_str())) { hq = astringf("texpages/%s-hq-128/tile-%02d.png", modVarDir, k); }
					if (PHYSFS_exists(hq.c_str())) { greenPath = hq; }
				}
				if (PHYSFS_exists(greenPath.c_str()))
				{
					tile_base_filepaths.push_back(gfx_api::imageLoadFilenameFromInputFilename(WzString::fromUtf8(greenPath)));
					if (has_nm && has_auxillary_texture_info)
					{
						// MOD (Wunsch 01.12. 17:22 "immer eine Normalmap"): Normalenkarte der gruenen Kachel, falls vorhanden
						const std::string greenNm = greenPath.substr(0, greenPath.size() - 4) + "_nm.png";
						tile_nm_filepaths.push_back(PHYSFS_exists(greenNm.c_str()) ? gfx_api::imageLoadFilenameFromInputFilename(WzString::fromUtf8(greenNm)) : WzString());
					}
					if (has_sm && has_auxillary_texture_info)
					{
						// MOD (Wunsch 01.12. 17:45, Glanzkarte wie in Warcraft 3)
						const std::string greenSm = greenPath.substr(0, greenPath.size() - 4) + "_sm.png";
						tile_sm_filepaths.push_back(PHYSFS_exists(greenSm.c_str()) ? gfx_api::imageLoadFilenameFromInputFilename(WzString::fromUtf8(greenSm)) : WzString());
					}
					if (has_hm && has_auxillary_texture_info) { tile_hm_filepaths.push_back(WzString()); }
					continue;
				}
			}
			auto fullPath_base = gfx_api::imageLoadFilenameFromInputFilename(WzString::fromUtf8(astringf("%s/tile-%02d.png", partialPath, k)));
			if (!PHYSFS_exists(fullPath_base) && modOtherSizeTiles.count(k) != 0)
			{
				// MOD: nur in anderer Groesse vorhanden - ohne Zusatzkarten (Normal/Glanz/Hoehe = Standard)
				tile_base_filepaths.push_back(gfx_api::imageLoadFilenameFromInputFilename(WzString::fromUtf8(modOtherSizeTiles[k])));
				if (has_nm) { tile_nm_filepaths.push_back(WzString()); }
				if (has_sm) { tile_sm_filepaths.push_back(WzString()); }
				if (has_hm) { tile_hm_filepaths.push_back(WzString()); }
				continue;
			}
			tile_base_filepaths.push_back(fullPath_base);
			usedFilenames_tmp.push_back(fullPath_base);

			if (has_auxillary_texture_info)
			{
				fullPath_nm = gfx_api::imageLoadFilenameFromInputFilename(WzString::fromUtf8(astringf("%s/tile-%02d_nm.png", partialPath, k)));
				fullPath_sm = gfx_api::imageLoadFilenameFromInputFilename(WzString::fromUtf8(astringf("%s/tile-%02d_sm.png", partialPath, k)));
				fullPath_hm = gfx_api::imageLoadFilenameFromInputFilename(WzString::fromUtf8(astringf("%s/tile-%02d_hm.png", partialPath, k)));

				if (has_nm)
				{
					usedFilenames_tmp.push_back(fullPath_nm);
				}
				if (has_sm)
				{
					usedFilenames_tmp.push_back(fullPath_sm);
				}
				if (has_hm)
				{
					usedFilenames_tmp.push_back(fullPath_hm);
				}

				if (!gfx_api::checkImageFilesWouldLoadFromSameParentMountPath(usedFilenames_tmp, true))
				{
					debug(LOG_INFO, "One of these images would load from a different path / package: %s, %s, %s, %s - defaulting to using base texture only", fullPath, fullPath_nm.toUtf8().c_str(), fullPath_sm.toUtf8().c_str(), fullPath_hm.toUtf8().c_str());
					fullPath_nm.clear();
					fullPath_sm.clear();
					fullPath_hm.clear();
				}
				if (has_nm)
				{
					if (!PHYSFS_exists(fullPath_nm))
					{
						fullPath_nm.clear();
					}
					tile_nm_filepaths.push_back(fullPath_nm);
				}
				if (has_sm)
				{
					if (!PHYSFS_exists(fullPath_sm))
					{
						fullPath_sm.clear();
					}
					tile_sm_filepaths.push_back(fullPath_sm);
				}
				if (has_hm)
				{
					if (!PHYSFS_exists(fullPath_hm))
					{
						fullPath_hm.clear();
					}
					tile_hm_filepaths.push_back(fullPath_hm);
				}
			}
		}

		if (modExtTileCount > 0)
		{
			// MOD: Luecke bis 255 mit Leer-Kacheln fuellen, dann die Inselkacheln ab 256 anhaengen
			const bool haveSmall = PHYSFS_exists(astringf("texpages/modisland-%d/tile-256.png", maxTileTexSize).c_str());
			const int extSize = haveSmall ? maxTileTexSize : 128;
			for (k = maxTileNo + 1; k < 256; ++k)
			{
				// MOD: Luecke mit der letzten vorhandenen Kachel fuellen (nie gezeichnet) - sonst je Kachel eine Fehlermeldung im Log
				tile_base_filepaths.push_back(WzString());   // nie gezeichnet - leere Ebene (Standardbild, wird nur einmal erzeugt)
				if (has_nm && has_auxillary_texture_info) { tile_nm_filepaths.push_back(WzString()); }
				if (has_sm && has_auxillary_texture_info) { tile_sm_filepaths.push_back(WzString()); }
				if (has_hm && has_auxillary_texture_info) { tile_hm_filepaths.push_back(WzString()); }
			}
			// MOD: Kachel 256 (Orbit-Leere) je Tileset: tile-256.png bzw. tile-256-urban/-rockies.png, falls vorhanden
			const char *voidVariant = (currentMapTileset == MAP_TILESET::URBAN) ? "urban" : ((currentMapTileset == MAP_TILESET::ROCKIES) ? "rockies" : nullptr);
			for (k = 0; k < modExtTileCount; ++k)
			{
				std::string extPath = astringf("texpages/modisland-%d/tile-%d.png", extSize, 256 + k);
				const bool smallConcrete = modSmallConcreteFirst >= 0 && static_cast<int>(256 + k) >= modSmallConcreteFirst;   // (07.12.) Scav-Beton aus base.wz
				if (k == 0 && voidVariant != nullptr)   // MOD: Orbit-Leere (256) je Tileset
				{
					const std::string altPath = astringf("texpages/modisland-%d/tile-%d-%s.png", extSize, 256 + k, voidVariant);
					if (PHYSFS_exists(altPath.c_str())) { extPath = altPath; }
				}
				// MOD (Wunsch 05.12. "der Betonboden ist bei Remastered (HQ) extrem ueberhell"): die HQ-Kacheln sind im Mittel nur gut halb so hell
				// wie die klassischen (Beton-Kachel 22: 68 statt 117), das HQ-Licht ist darauf abgestimmt - Zusatzkacheln mit eigener HQ-Fassung
				// (tile-N-hq.png, z.B. der Fundament-Beton) nehmen dort diese
				std::string basePath = extPath;
				if (has_auxillary_texture_info)
				{
					const std::string hq = extPath.substr(0, extPath.size() - 4) + "-hq.png";
					if (PHYSFS_exists(hq.c_str())) { basePath = hq; }
				}
				// MOD (07.12., Punkt 11 "Beton-Pixelraender ersetzen"): eigene glatte 256er Betonkacheln mit Normalen-/Glanzkarte aus base.wz
				// (tools/collapse/concrete_gen.py) statt der hochgerechneten 128er aus dem Paket; Randformen teilen sich die Karten des
				// vollen Betons (gleicher Inhalt im Betonbereich)
				std::string concreteNm, concreteSm;
				{
					// grosse Platten (Projekt- und andere Fraktionsgebaeude) ersetzen die Paket-Kacheln, kleine (Scav) liegen dahinter
					const int cf = smallConcrete ? modSmallConcreteFirst : modconcrete::firstTile();
					const char *dir = smallConcrete ? "modtex/concrete_s" : "modtex/concrete";
					const int ci = 256 + static_cast<int>(k) - cf;
					if (cf >= 0 && ci >= 0 && ci < 47)
					{
						const std::string own = astringf("%s/tile-%d%s.png", dir, ci, has_auxillary_texture_info ? "-hq" : "");
						if (PHYSFS_exists(own.c_str()))
						{
							basePath = own;
							const std::string nmP = std::string(dir) + "/tile-0_nm.png", smP = std::string(dir) + "/tile-0_sm.png";
							if (PHYSFS_exists(nmP.c_str())) { concreteNm = nmP; }
							if (PHYSFS_exists(smP.c_str())) { concreteSm = smP; }
						}
					}
				}
				tile_base_filepaths.push_back(gfx_api::imageLoadFilenameFromInputFilename(WzString::fromUtf8(basePath)));
				if (has_nm && has_auxillary_texture_info)
				{
					// MOD (01.12. 17:22): Normalenkarte der Insel-/Untergrundkachel, falls vorhanden
					const std::string extNm = !concreteNm.empty() ? concreteNm : extPath.substr(0, extPath.size() - 4) + "_nm.png";
					tile_nm_filepaths.push_back(PHYSFS_exists(extNm.c_str()) ? gfx_api::imageLoadFilenameFromInputFilename(WzString::fromUtf8(extNm)) : WzString());
				}
				if (has_sm && has_auxillary_texture_info)
				{
					// MOD (01.12. 17:45): Glanzkarte der Insel-/Untergrundkachel, falls vorhanden
					const std::string extSm = !concreteSm.empty() ? concreteSm : extPath.substr(0, extPath.size() - 4) + "_sm.png";
					tile_sm_filepaths.push_back(PHYSFS_exists(extSm.c_str()) ? gfx_api::imageLoadFilenameFromInputFilename(WzString::fromUtf8(extSm)) : WzString());
				}
				if (has_hm && has_auxillary_texture_info) { tile_hm_filepaths.push_back(WzString()); }
			}
		}
		decalTexArr = gfx_api::context::get().loadTextureArrayFromFilesBlocking(tile_base_filepaths, gfx_api::texture_type::game_texture, mipmap_max, mipmap_max, [](int width, int height, int channels) -> std::unique_ptr<iV_Image> {
				std::unique_ptr<iV_Image> pDefaultTexture = std::unique_ptr<iV_Image>(new iV_Image);
				pDefaultTexture->allocate(width, height, channels, true);
				return pDefaultTexture;
			}, "decalTexArr");
		if (has_auxillary_texture_info)
		{
			if (has_nm)
			{
				decalNormalArr = gfx_api::context::get().loadTextureArrayFromFilesBlocking(tile_nm_filepaths, gfx_api::texture_type::normal_map, mipmap_max, mipmap_max, [](int width, int height, int channels) -> std::unique_ptr<iV_Image> {
					std::unique_ptr<iV_Image> pDefaultNormalMap = std::make_unique<iV_Image>();
					pDefaultNormalMap->allocate(width, height, channels, true);
					// default normal map: (0,0,1)
					unsigned char* pBmpWrite = pDefaultNormalMap->bmp_w();
					memset(pBmpWrite, 0x7f, pDefaultNormalMap->data_size());
					if (channels >= 3)
					{
						size_t pixelIncrement = static_cast<size_t>(channels);
						for (size_t b = 0; b < pDefaultNormalMap->data_size(); b += pixelIncrement)
						{
							pBmpWrite[b+2] = 0xff; // blue=z
						}
					}
					return pDefaultNormalMap;
				}, "decalNormalArr");
				ASSERT(decalNormalArr != nullptr, "Failed to load tile normals");
			}
			if (has_sm)
			{
				decalSpecularArr = gfx_api::context::get().loadTextureArrayFromFilesBlocking(tile_sm_filepaths, gfx_api::texture_type::specular_map, mipmap_max, mipmap_max, [](int width, int height, int channels) -> std::unique_ptr<iV_Image> {
					std::unique_ptr<iV_Image> pDefaultSpecularMap = std::make_unique<iV_Image>();
					// default specular map: 0
					pDefaultSpecularMap->allocate(width, height, channels, true);
					return pDefaultSpecularMap;
				}, "decalSpecularArr");
				ASSERT(decalSpecularArr != nullptr, "Failed to load tile specular maps");
			}
			if (has_hm)
			{
				decalHeightArr = gfx_api::context::get().loadTextureArrayFromFilesBlocking(tile_hm_filepaths, gfx_api::texture_type::height_map, mipmap_max, mipmap_max, [](int width, int height, int channels) -> std::unique_ptr<iV_Image> {
					std::unique_ptr<iV_Image> pDefaultHeightMap = std::make_unique<iV_Image>();
					// default height map: 0
					pDefaultHeightMap->allocate(width, height, channels, true);
					return pDefaultHeightMap;
				}, "decalHeightArr");
				ASSERT(decalHeightArr != nullptr, "Failed to load terrain height maps");
			}
		}
		// flush all of the array textures
		if (decalTexArr)
		{
			decalTexArr->flush();
		}
		else
		{
			debug(LOG_FATAL, "Failed to load one or more terrain decals");
		}
		if (decalNormalArr) { decalNormalArr->flush(); }
		if (decalSpecularArr) { decalSpecularArr->flush(); }
		if (decalHeightArr) { decalHeightArr->flush(); }
	}
	return true;
}

bool reloadTileTextures()
{
	if (!tilesetTexturesLoaded)
	{
		return false;
	}
	return texLoad(tilesetDirectory(currentMapTileset));
}

bool texTilesetTexturesLoaded()
{
	return tilesetTexturesLoaded;
}

void texClearTilesetTexturesLoaded()
{
	tilesetTexturesLoaded = false;
}
