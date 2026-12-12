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
 * @file lighting.c
 * Calculates the shading values for the terrain world.
 * The terrain intensity values are calculated at map load/creation time.
 * - Alex McLean, Pumpkin Studios, EIDOS Interactive.
 */

#include "lib/framework/frame.h"
#include "lib/framework/math_ext.h"

#include "lib/ivis_opengl/piestate.h"
#include "lib/ivis_opengl/piematrix.h"
#include "lib/ivis_opengl/pielighting.h"
#include "lib/ivis_opengl/pienormalize.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/framework/fixedpoint.h"

#include "lib/gamelib/gtime.h"

#include "map.h"
#include "lighting.h"
#include "modlayer.h"
#include "modbiome.h"
#include "modspacemap.h"
#include "lib/framework/wzparallel.h"
#include "display3d.h"
#include "terrain.h"
#include "warzoneconfig.h"
#include "game_world.h"

// These magic values determine the fog
#define FOG_ALTITUDE_COEFFICIENT 1.3f

/*	The vector that holds the sun's lighting direction - planar */
static Vector3f theSun(0.f, 0.f, 0.f);
static Vector3f theSun_ForTileIllumination(0.f, 0.f, 0.f);

/*	Module function Prototypes */
static UDWORD calcDistToTile(UDWORD tileX, UDWORD tileY, Vector3i *pos);
static void calcTileIllum(UDWORD tileX, UDWORD tileY);



void setTheSun(Vector3f newSun)
{
	Vector3f oldSun = theSun;
	theSun = normalise(newSun) * float(FP12_MULTIPLIER);
	theSun_ForTileIllumination = Vector3f(-theSun.x, -theSun.y, theSun.z);
	if(oldSun != theSun)
	{
		// The sun has changed - must relcalulate lighting
		initLighting(gameWorld.map, 0, 0, gameWorld.map.width, gameWorld.map.height);
	}
}

Vector3f getTheSun()
{
	return theSun;
}

/*****************************************************************************/
/*
 * SOURCE
 */
/*****************************************************************************/

//By passing in params - it means that if the scroll limits are changed mid-mission
//we can re-do over the area that hasn't been seen
void initLighting(WorldMapState& mapState, UDWORD x1, UDWORD y1, UDWORD x2, UDWORD y2)
{
	// quick check not trying to go off the map - don't need to check for < 0 since UWORD's!!
	if (x1 > mapState.width || x2 > mapState.width || y1 > mapState.height || y2 > mapState.height)
	{
		ASSERT(false, "initLighting: coords off edge of map");
		return;
	}

	// (30.11.) Tempo: each tile's light is computed from heights only and written to that tile alone, so the rows of a
	// large area (map load: surface, underground and orbit - 64 height samples per tile) are done on several threads.
	auto lightRow = [&](unsigned j)
	{
		for (unsigned i = x1; i < x2; i++)
		{
			MAPTILE	*psTile = mapTile(mapState, i, j);

			// always make the edge tiles dark
			if (i == 0 || j == 0 || i >= mapState.width - 1 || j >= mapState.height - 1)
			{
				psTile->illumination = 16;
				psTile->ambientOcclusion = 16.0;
			}
			else
			{
				calcTileIllum(i, j);
			}
			// Basically darkens down the tiles that are outside the scroll
			// limits - thereby emphasising the cannot-go-there-ness of them
			if ((SDWORD)i < mapState.scroll.minX + 4 || (SDWORD)i > mapState.scroll.maxX - 4
			    || (SDWORD)j < mapState.scroll.minY + 4 || (SDWORD)j > mapState.scroll.maxY - 4)
			{
				psTile->illumination /= 3;
				psTile->ambientOcclusion /= 3;
			}
		}
	};
	if (static_cast<size_t>(x2 - std::min(x1, x2)) * (y2 - std::min(y1, y2)) >= 4096)
	{
		wzparallel::forRange(y1, y2, [&](size_t j) { lightRow(static_cast<unsigned>(j)); });
	}
	else
	{
		for (unsigned j = y1; j < y2; j++) { lightRow(j); }
	}
}

// For display purposes only (*NOT* for use in game state calculations)
static void normalsOnTile(unsigned int tileX, unsigned int tileY, unsigned int quadrant, unsigned int *numNormals, Vector3f normals[])
{
	Vector2i tiles[2][2];
	MAPTILE *psTiles[2][2];
	Vector3f corners[2][2];

	for (unsigned j = 0; j < 2; ++j)
		for (unsigned i = 0; i < 2; ++i)
		{
			tiles[i][j] = Vector2i(tileX + i, tileY + j);
			/* Get a pointer to our tile */
			/* And to the ones to the east, south and southeast of it */
			psTiles[i][j] = mapTile(gameWorld.map, tiles[i][j]);
			corners[i][j] = Vector3f(world_coord(tiles[i][j]), psTiles[i][j]->height);
		}

	int flipped = TRI_FLIPPED(psTiles[0][0]) ? 10 : 0;

	switch (quadrant + flipped)
	{
	// Not flipped.
	case 0:
	case 2:
		/* Otherwise, it's not flipped and so two triangles*/
		normals[(*numNormals)++] = pie_SurfaceNormal3fv(corners[0][0], corners[1][0], corners[1][1]);
		normals[(*numNormals)++] = pie_SurfaceNormal3fv(corners[0][0], corners[1][1], corners[0][1]);
		break;
	case 1:
		normals[(*numNormals)++] = pie_SurfaceNormal3fv(corners[0][0], corners[1][1], corners[0][1]);
		break;
	case 3:
		normals[(*numNormals)++] = pie_SurfaceNormal3fv(corners[0][0], corners[1][0], corners[1][1]);
		break;
	// Flipped.
	case 10:
		/* Is it flipped? In this case one triangle  */
		normals[(*numNormals)++] = pie_SurfaceNormal3fv(corners[1][0], corners[1][1], corners[0][1]);
		break;
	case 12:
		normals[(*numNormals)++] = pie_SurfaceNormal3fv(corners[0][0], corners[1][0], corners[0][1]);
		break;
	case 11:
	case 13:
		/* Is it flipped? In this case two triangles  */
		normals[(*numNormals)++] = pie_SurfaceNormal3fv(corners[0][0], corners[1][0], corners[0][1]);
		normals[(*numNormals)++] = pie_SurfaceNormal3fv(corners[1][0], corners[1][1], corners[0][1]);
		break;
	default:
		ASSERT(false, "Invalid quadrant in lighting code");
	} // end switch
}

// For display purposes only (*NOT* for use in game state calculations)
static void calcTileIllum(UDWORD tileX, UDWORD tileY)
{
	unsigned int numNormals = 0; // How many normals have we got?
	Vector3f normals[8]; // Maximum 8 possible normals

	/* Quadrants look like:-

				  *
				  *
			0	  *    1
				  *
				  *
		**********V**********
				  *
				  *
			3	  *	   2
				  *
				  *
	*/

	/* Do quadrant 0 - tile that's above and left*/
	normalsOnTile(tileX - 1, tileY - 1, 0, &numNormals, normals);

	/* Do quadrant 1 - tile that's above and right*/
	normalsOnTile(tileX, tileY - 1, 1, &numNormals, normals);

	/* Do quadrant 2 - tile that's down and right*/
	normalsOnTile(tileX, tileY, 2, &numNormals, normals);

	/* Do quadrant 3 - tile that's down and left*/
	normalsOnTile(tileX - 1, tileY, 3, &numNormals, normals);

	// The number or normals that we got is in numNormals
	Vector3f finalVector(0.0f, 0.0f, 0.0f);
	for (unsigned i = 0; i < numNormals; i++)
	{
		finalVector += normals[i];
	}

	float dotProduct = glm::dot(normalise(finalVector), theSun_ForTileIllumination)/16;

	// Primitive ambient occlusion calculation.
	float ao = 0;
	const int cx = world_coord(tileX), cy = world_coord(tileY), maxX = world_coord(gameWorld.map.width), maxY = world_coord(gameWorld.map.height);
	float height = map_Height(gameWorld.map, clip<int>(cx, 0, maxX), clip<int>(cy, 0, maxY));
	constexpr float I = 100;
	constexpr float H = I*0.70710678118654752440f;  // √½
	constexpr int Dirs = 8;
	constexpr float dx[Dirs] = {0, H, I,  H,  0, -H, -I, -H};  // I sin(2π dir/Dirs)
	constexpr float dy[Dirs] = {I, H, 0, -H, -I, -H,  0,  H};  // I cos(2π dir/Dirs)

	for (int dir = 0; dir < Dirs; ++dir) {
		float maxTangent = 0;
		for (int dist = 1; dist < 9; ++dist) {
			float tangent = (map_Height(gameWorld.map, clip<int>(static_cast<int>(cx + dx[dir]*dist), 0, maxX), clip<int>(static_cast<int>(cy + dy[dir]*dist), 0, maxY)) - height)/(I*dist);
			maxTangent = std::max(maxTangent, tangent);
		}
		// Ambient light in this direction is proportional to the integral from tan(φ) = tangent to tan(φ) = ∞ of dφ cos(φ).
		// Indefinite integral is sin(φ), so definite integral is 1 - sin(atan(tangent)) = 1 - tangent/√(tangent² + 1).
		ao += 1 - maxTangent/sqrtf(maxTangent*maxTangent + 1);
	}
	ao *= 1.f/Dirs;
	ao = clip<float>(ao, 0.25f, 1.f);

	MAPTILE *tile = mapTile(gameWorld.map, tileX, tileY);
	tile->illumination = static_cast<uint8_t>(clip<int>(static_cast<int>(abs(dotProduct*ao)), 24, 254));
	tile->ambientOcclusion = static_cast<uint8_t>(clip<float>(254.f*ao, 60.f, 254.f));
}

static void colourTile(LightMap& lightmap, SDWORD xIndex, SDWORD yIndex, PIELIGHT light_colour, double fraction)
{
	PIELIGHT colour = lightmap(xIndex, yIndex);
	colour.byte.r = static_cast<uint8_t>(MIN(255, colour.byte.r + light_colour.byte.r * fraction));
	colour.byte.g = static_cast<uint8_t>(MIN(255, colour.byte.g + light_colour.byte.g * fraction));
	colour.byte.b = static_cast<uint8_t>(MIN(255, colour.byte.b + light_colour.byte.b * fraction));
	lightmap(xIndex, yIndex) = colour;
}

void rendering1999::LightingManager::ComputeFrameData(const LightingData& data, LightMap& lightmap, const glm::mat4& worldViewProjectionMatrix, const LightingSceneInfo&)
{
	for (const auto& light : data.lights)
	{
		const auto* psLight = &light;
		/* Firstly - there's no point processing lights that are off the grid */
		if (clipXY(psLight->position.x, psLight->position.z) == false)
		{
			continue;
		}

		const int tileX = psLight->position.x / TILE_UNITS;
		const int tileY = psLight->position.z / TILE_UNITS;
		const int rangeSkip = static_cast<int>(sqrtf(psLight->range * psLight->range * 2) / TILE_UNITS + 1);

		/* Rough guess? */
		int startX = tileX - rangeSkip;
		int endX = tileX + rangeSkip;
		int startY = tileY - rangeSkip;
		int endY = tileY + rangeSkip;

		/* Clip to grid limits */
		startX = MAX(startX, 0);
		endX = MAX(endX, 0);
		endX = MIN(endX, gameWorld.map.width - 1);
		startX = MIN(startX, endX);
		startY = MAX(startY, 0);
		endY = MAX(endY, 0);
		endY = MIN(endY, gameWorld.map.height - 1);
		startY = MIN(startY, endY);

		for (int i = startX; i <= endX; i++)
		{
			for (int j = startY; j <= endY; j++)
			{
				auto position = psLight->position;
				int distToCorner = calcDistToTile(i, j, &position);

				/* If we're inside the range of the light */
				if (distToCorner < (SDWORD)psLight->range)
				{
					/* Find how close we are to it */
					double ratio = (100.0 - PERCENT(distToCorner, psLight->range)) / 100.0;
					colourTile(lightmap, i, j, psLight->colour, ratio);
				}
			}
		}
	}
}


static UDWORD calcDistToTile(UDWORD tileX, UDWORD tileY, Vector3i *pos)
{
	int x1, y1, z1;

	/* The coordinates of the tile corner */
	x1 = tileX * TILE_UNITS;
	y1 = map_TileHeight(gameWorld.map, tileX, tileY);
	z1 = tileY * TILE_UNITS;

	return iHypot3(x1 - pos->x, y1 - pos->y, z1 - pos->z);
}

/// Sets the begin and end distance for the distance fog (mist)
/// It should provide maximum visibility and minimum
/// "popping" tiles
void updateFogDistance(float distance)
{
	// MOD (17.11., "Sichtweite massiv erweitern"): der gezeichnete Bereich reicht jetzt ~96 Felder weit (display3ddef.h). Der Nebel
	// beginnt deutlich spaeter, wird beim Heranzoomen nicht mehr naeher gezogen und ist genau am Rand des gezeichneten Bereichs dicht
	// (kein sichtbarer Abbruch). Rein optisch; die gespeicherte Einstellung bleibt unveraendert.
	const float edge = static_cast<float>(world_coord(VISIBLE_XTILES / 2));
	const float alt = std::max(0.f, distance - static_cast<float>(war_GetMapZoom())) * FOG_ALTITUDE_COEFFICIENT;
	const float fogEnd = std::min(edge * 0.95f, static_cast<float>(war_getFogEnd()) * 1.5f + alt);
	const float fogStart = std::min(fogEnd * 0.62f, static_cast<float>(war_getFogStart()) * 2.0f + alt);
	pie_UpdateFogDistance(fogStart, fogEnd);
}

void setDefaultFogColour()
{
	// MOD (01.12. 18:53): tiefer Weltraum - dunkler, leicht blauer Dunst (die Himmelskugel liegt dahinter)
	if (modspacemap::active())
	{
		pie_SetFogColour(pal_RGBA(4, 6, 14, 255));
		return;
	}
	switch (currentMapTileset)
	{
		case MAP_TILESET::ARIZONA:
			// Arizona, and default. = b08f5f (or, 0x78684f)
			// MOD (01.12.): Gelaende "Gruen" - blaugrauer Dunst statt Wuestenbraun
			pie_SetFogColour(modbiome::greenTiles() ? pal_RGBA(140, 160, 172, 255) : WZCOL_FOG_ARIZONA);
			// MOD (12.12.): Dunst der Biome aus dem Biom-Paket
			switch (modbiome::family(static_cast<modbiome::Biome>(modbiome::tileVariant())))
			{
			case modbiome::Biome::Duenen: pie_SetFogColour(pal_RGBA(196, 160, 112, 255)); break;
			case modbiome::Biome::Strand: pie_SetFogColour(pal_RGBA(150, 182, 198, 255)); break;
			case modbiome::Biome::Wald: pie_SetFogColour(pal_RGBA(96, 112, 104, 255)); break;
			case modbiome::Biome::Gebirge: pie_SetFogColour(pal_RGBA(138, 150, 164, 255)); break;
			case modbiome::Biome::Eis: pie_SetFogColour(pal_RGBA(176, 192, 208, 255)); break;
			case modbiome::Biome::SupComGruen: pie_SetFogColour(pal_RGBA(150, 176, 196, 255)); break;
			case modbiome::Biome::SupComRot: pie_SetFogColour(pal_RGBA(196, 110, 84, 255)); break;
			default: break;
			}
			// MOD (05.12. 19:03): Farbvarianten des Wuestenhimmels (display3d setSkyBox) - Dunst im selben Farbton (skyvariants.py)
			{
				const std::string &sky = getCurrentSkyboxPage();
				if (sky.find("-arizona-gift") != std::string::npos) { pie_SetFogColour(pal_RGBA(103, 208, 88, 255)); }
				else if (sky.find("-arizona-lila") != std::string::npos) { pie_SetFogColour(pal_RGBA(153, 84, 162, 255)); }
				else if (sky.find("-arizona-uv") != std::string::npos) { pie_SetFogColour(pal_RGBA(70, 51, 109, 255)); }
			}
			break;
		case MAP_TILESET::URBAN:
			// Urban = 0x101040 (or, 0xc9920f)
			pie_SetFogColour(WZCOL_FOG_URBAN);
			break;
		case MAP_TILESET::ROCKIES:
			// Rockies = 0xb6e1ec
			pie_SetFogColour(WZCOL_FOG_ROCKIE);
			break;
	}
}

#define MIN_DROID_LIGHT_LEVEL	96
#define	DROID_SEEK_LIGHT_SPEED	2

void calcDroidIllumination(DROID *psDroid)
{
	int lightVal, presVal, retVal;
	float adjust;
	const int tileX = map_coord(psDroid->pos.x);
	const int tileY = map_coord(psDroid->pos.y);

	/* Are we at the edge, or even on the map */
	if (!tileOnMap(gameWorld.map, tileX, tileY))
	{
		psDroid->illumination = UBYTE_MAX;
		return;
	}
	else if (tileX <= 1 || tileX >= gameWorld.map.width - 2 || tileY <= 1 || tileY >= gameWorld.map.height - 2)
	{
		lightVal = mapTile(gameWorld.map, tileX, tileY)->illumination;
		lightVal += MIN_DROID_LIGHT_LEVEL;
	}
	else
	{
		lightVal = mapTile(gameWorld.map, tileX, tileY)->illumination +		 //
		           mapTile(gameWorld.map, tileX - 1, tileY)->illumination +	 //		 *
		           mapTile(gameWorld.map, tileX, tileY - 1)->illumination +	 //		***		pattern
		           mapTile(gameWorld.map, tileX + 1, tileY)->illumination +	 //		 *
		           mapTile(gameWorld.map, tileX + 1, tileY + 1)->illumination;	 //
		lightVal /= 5;
		lightVal += MIN_DROID_LIGHT_LEVEL;
	}

	// MOD (10.12.): im Untergrund nicht nach der Felsboden-Helligkeit (dort schwankt sie mit Bohrungen und Waenden - ein Fahrzeug war
	// fast schwarz); das Licht machen dort die Lampen der Einheiten, Gebaeude und Kristalle
	if (modlayer::layerOf(psDroid) == modlayer::UNDERGROUND)
	{
		// (10.12. 23:30) sofort, ohne das langsame Angleichen: neu gebaute/eingefahrene Fahrzeuge starteten bei 0 und waren unten
		// einige Sekunden lang schwarz
		psDroid->illumination = 235;
		return;
	}
	/* Saturation */
	if (lightVal > 255)
	{
		lightVal = 255;
	}
	presVal = psDroid->illumination;
	adjust = (float)lightVal - (float)presVal;
	adjust *= graphicsTimeAdjustedIncrement(DROID_SEEK_LIGHT_SPEED);
	retVal = static_cast<int>(presVal + adjust);
	if (retVal > 255)
	{
		retVal = 255;
	}
	psDroid->illumination = retVal;
}

#if 0
/* Experimental moving shadows code */
void findSunVector()
{
	Vector3f val(
	    4096 - getModularScaledGraphicsTime(16384, 8192),
	    0 - getModularScaledGraphicsTime(16384, 4096),
	    4096 - getModularScaledGraphicsTime(49152, 8192)
	);

	setTheSun(val);
}
#endif
