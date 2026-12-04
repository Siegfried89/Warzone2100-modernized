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
 * @file atmos.c
 *
 * Handles atmospherics such as snow and rain.
*/

#include "lib/framework/frame.h"
#include "lib/ivis_opengl/piematrix.h"
#include "lib/ivis_opengl/piepalette.h"

#include "atmos.h"
#include "display3d.h"
#include "effects.h"
#include "loop.h"
#include "map.h"
#include "miscimd.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/ivis_opengl/imd.h"
#include "profiling.h"
#include "lib/gamelib/gtime.h"
#include "game_world.h"
#include "modlayer.h"
#include "modlayermap.h"
#include <cmath>

#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/gtx/transform.hpp>

// -----------------------------------------------------------------------------
// -----------------------------------------------------------------------------
// Shift all this gubbins into a .h file if it makes it into game
// -----------------------------------------------------------------------------
/* Roughly one per tile */
#define	MAX_ATMOS_PARTICLES		(512 * 512)   // MOD: fest - waechst nicht mit der groesseren Kartengrenze (Speicher)
#define	SNOW_SPEED_DRIFT		(40 - rand() % 80)
#define SNOW_SPEED_FALL			(0 - (rand() % 40 + 80))
#define	RAIN_SPEED_DRIFT		(rand() % 50)
#define	RAIN_SPEED_FALL			(0 - ((rand() % 300) + 700))

enum AP_TYPE
{
	AP_RAIN,
	AP_SNOW,
	AP_SAND     // MOD: Sandschliere
};

enum AP_STATUS
{
	APS_INACTIVE,
	APS_ACTIVE
};

static ATPART	*asAtmosParts = nullptr;
static UDWORD	freeParticle = 0;
static WT_CLASS	weather = WT_NONE;
static bool	weatherEnabled = true;
// MOD: Grundwetter (Skript/Taste/Spielstand) getrennt vom aktiven Wetter, das modweather darueberlegt
static WT_CLASS	baseWeather = WT_NONE;
static bool	modActive = false;
static AtmosStyle modStyle = AS_NORMAL;
static float	modIntensity = 1.f;
static float	modWindX = 0.f, modWindZ = 0.f;
static iIMDBaseShape *modSandImd = nullptr;
static unsigned modSandTried = 0;   // MOD (18.11.): Modell-Generation (Neuladen zwischen Spielen)   // MOD 16.11.: nur EINMAL suchen (fehlte das Modell, kostete jede Suche je Teilchen Leistung + Logzeile)

/* Setup all the particles */
void atmosInitSystem()
{
	if (!asAtmosParts && weather != WT_NONE)
	{
		// calloc sets all to APS_INACTIVE initially
		asAtmosParts = (ATPART *)calloc(MAX_ATMOS_PARTICLES, sizeof(*asAtmosParts));
		if (!asAtmosParts)
		{
			debug(LOG_ERROR, "Failed to initialize atmos system - memory allocation failed");
		}
	}
	/* Start at the beginning */
	freeParticle = 0;
}

/*	Makes a particle wrap around - if it goes off the grid, then it returns
	on the other side - provided it's still on world... Which it should be */
static void testParticleWrap(ATPART *psPart)
{
	/* Gone off left side */
	if (psPart->position.x < playerPos.p.x - world_coord(VISIBLE_TILES_NEAR) / 2)
	{
		psPart->position.x += world_coord(VISIBLE_TILES_NEAR);
	}

	/* Gone off right side */
	else if (psPart->position.x > (playerPos.p.x + world_coord(VISIBLE_TILES_NEAR) / 2))
	{
		psPart->position.x -= world_coord(VISIBLE_TILES_NEAR);
	}

	/* Gone off top */
	if (psPart->position.z < playerPos.p.z - world_coord(VISIBLE_TILES_NEAR) / 2)
	{
		psPart->position.z += world_coord(VISIBLE_TILES_NEAR);
	}

	/* Gone off bottom */
	else if (psPart->position.z > (playerPos.p.z + world_coord(VISIBLE_TILES_NEAR) / 2))
	{
		psPart->position.z -= world_coord(VISIBLE_TILES_NEAR);
	}
}

/* Moves one of the particles */
static void processParticle(WorldMapState& mapState, ATPART *psPart)
{
	SDWORD	groundHeight;
	Vector3i pos;
	UDWORD	x, y;
	MAPTILE	*psTile;

	/* Only move if the game isn't paused */
	if (!gamePaused())
	{
		/* Move the particle - frame rate controlled */
		psPart->position.x += graphicsTimeAdjustedIncrement(psPart->velocity.x);
		psPart->position.y += graphicsTimeAdjustedIncrement(psPart->velocity.y);
		psPart->position.z += graphicsTimeAdjustedIncrement(psPart->velocity.z);

		/* Wrap it around if it's gone off grid... */
		testParticleWrap(psPart);

		/* If it's gone off the WORLD... */
		if (psPart->position.x < 0 || psPart->position.z < 0 ||
		    psPart->position.x > ((mapState.width - 1)*TILE_UNITS) ||
		    psPart->position.z > ((mapState.height - 1)*TILE_UNITS))
		{
			/* The kill it */
			psPart->status = APS_INACTIVE;
			return;
		}

		/* What height is the ground under it? Only do if low enough...*/
		if (psPart->position.y < TILE_MAX_HEIGHT)
		{
			/* Get ground height */
			groundHeight = map_Height(mapState, static_cast<int>(psPart->position.x), static_cast<int>(psPart->position.z));

			/* Are we below ground? */
			if ((int)psPart->position.y < groundHeight
			    || psPart->position.y < 0.f)
			{
				/* Kill it and return */
				psPart->status = APS_INACTIVE;
				if (psPart->type == AP_RAIN)
				{
					x = map_coord(static_cast<int32_t>(psPart->position.x));
					y = map_coord(static_cast<int32_t>(psPart->position.z));
					psTile = mapTile(mapState, x, y);
					if (terrainType(psTile) == TER_WATER && TEST_TILE_VISIBLE_TO_SELECTEDPLAYER(psTile)) // display-only check for adding effect
					{
						pos.x = static_cast<int>(psPart->position.x);
						pos.z = static_cast<int>(psPart->position.z);
						pos.y = groundHeight;
						effectSetSize(60);
						addEffect(&pos, EFFECT_EXPLOSION, EXPLOSION_TYPE_SPECIFIED, true, getDisplayImdFromIndex(MI_SPLASH), 0);
					}
				}
				return;
			}
		}
		if (psPart->type == AP_SNOW && modStyle != AS_BLIZZARD)
		{
			if (rand() % 30 == 1)
			{
				psPart->velocity.z = (float)SNOW_SPEED_DRIFT;
			}
			if (rand() % 30 == 1)
			{
				psPart->velocity.x = (float)SNOW_SPEED_DRIFT;
			}
		}
	}
}

/* Adds a particle to the system if it can */
static void atmosAddParticle(const Vector3f &pos, AP_TYPE type)
{
	UDWORD	activeCount;
	UDWORD	i;

	for (i = freeParticle, activeCount = 0; asAtmosParts[i].status == APS_ACTIVE && activeCount < MAX_ATMOS_PARTICLES; i++)
	{
		activeCount++;
		/* Check for wrap around */
		if (i >= (MAX_ATMOS_PARTICLES - 1))
		{
			/* Go back to the first one */
			i = 0;
		}
	}

	/* Check the list isn't just full of essential effects */
	if (activeCount >= MAX_ATMOS_PARTICLES - 1)
	{
		/* All of the particles active!?!? */
		return;
	}
	else
	{
		freeParticle = i;
	}

	/* Record it's type */
	asAtmosParts[freeParticle].type = (UBYTE)type;

	/* Make it active */
	asAtmosParts[freeParticle].status = APS_ACTIVE;

	/* Setup the imd */
	switch (type)
	{
	case AP_SNOW:
		asAtmosParts[freeParticle].imd = getImdFromIndex(MI_SNOW);
		asAtmosParts[freeParticle].size = 80;
		break;
	case AP_RAIN:
		asAtmosParts[freeParticle].imd = getImdFromIndex(MI_RAIN);
		// MOD (01.12. 14:22): Regen = weiche graue Schlieren (effects/mirain.pie im Mod, 2,6 x 78) in voller Groesse statt des blauen Strichs
		asAtmosParts[freeParticle].size = (modStyle == AS_STORM_RAIN) ? 112 : 100;
		break;
	case AP_SAND:
		if (modelCacheStale(modSandTried)) { modSandImd = modelGet(WzString("misand.pie")); }
		asAtmosParts[freeParticle].imd = (modSandImd != nullptr) ? modSandImd : getImdFromIndex(MI_SNOW);
		asAtmosParts[freeParticle].size = 90 + rand() % 70;
		break;
	default:
		break;
	}
	if (type == AP_SNOW && modStyle == AS_BLIZZARD)
	{
		asAtmosParts[freeParticle].size = 100 + rand() % 50;
	}

	/* Setup position */
	asAtmosParts[freeParticle].position = pos;

	/* Setup its velocity */
	if (type == AP_RAIN)
	{
		const float k = (modStyle == AS_STORM_RAIN) ? 1.3f : 1.f;
		asAtmosParts[freeParticle].velocity = Vector3f(RAIN_SPEED_DRIFT + modWindX * 0.45f, RAIN_SPEED_FALL * k, RAIN_SPEED_DRIFT + modWindZ * 0.45f);
	}
	else if (type == AP_SAND)
	{
		const float k = 0.7f + 0.6f * (rand() % 100) / 100.f;
		asAtmosParts[freeParticle].velocity = Vector3f(modWindX * k, -static_cast<float>(rand() % 30), modWindZ * k);
	}
	else if (modStyle == AS_BLIZZARD)
	{
		const float k = 0.6f + 0.8f * (rand() % 100) / 100.f;
		asAtmosParts[freeParticle].velocity = Vector3f(modWindX * k + SNOW_SPEED_DRIFT, SNOW_SPEED_FALL * 2.4f, modWindZ * k + SNOW_SPEED_DRIFT);
	}
	else
	{
		asAtmosParts[freeParticle].velocity = Vector3f(SNOW_SPEED_DRIFT, SNOW_SPEED_FALL, SNOW_SPEED_DRIFT);
	}
}

/* Move the particles */
void atmosUpdateSystem(WorldMapState& mapState)
{
	WZ_PROFILE_SCOPE(atmosUpdateSystem);
	UDWORD	i;
	UDWORD	numberToAdd;
	Vector3f pos;

	if (!asAtmosParts || !weatherEnabled)
	{
		return;
	}

	// we don't want to do any of this while paused.
	if (!gamePaused() && weather != WT_NONE)
	{
		for (i = 0; i < MAX_ATMOS_PARTICLES; i++)
		{
			/* See if it's active */
			if (asAtmosParts[i].status == APS_ACTIVE)
			{
				processParticle(mapState, &asAtmosParts[i]);
			}
		}

		// The original code added a fixed number of particles per tick. To take into account game speed
		// we have to accumulate a fractional number of particles to add them at a slower or faster rate.
		static double accumulatedParticlesToAdd = 0.0;

		double gameTimeModVal = gameTimeGetMod().asDouble();
		if (!std::isnan(gameTimeModVal))
		{
			double rate = (weather == WT_SNOWING) ? 2.0 : 9.0;   // MOD (01.12.): Regen dichter, dafuer jede Schliere zart
			if (modActive)
			{
				rate *= modIntensity;
				if (modStyle == AS_STORM_RAIN) { rate *= 1.8; }
				else if (modStyle == AS_BLIZZARD) { rate *= 3.5; }
				else if (modStyle == AS_SAND) { rate = 7.0 * modIntensity; }
			}
			accumulatedParticlesToAdd += rate * gameTimeModVal;
		}

		numberToAdd = static_cast<UDWORD>(accumulatedParticlesToAdd);
		accumulatedParticlesToAdd -= numberToAdd;

		/* Temporary stuff - just adds a few particles! */
		for (i = 0; i < numberToAdd; i++)
		{
			pos.x = playerPos.p.x;
			pos.z = playerPos.p.z;
			pos.x += world_coord(rand() % VISIBLE_TILES_NEAR - VISIBLE_TILES_NEAR / 2);
			pos.z += world_coord(rand() % VISIBLE_TILES_NEAR - VISIBLE_TILES_NEAR / 2);
			pos.y = 1000;
			if (modActive && modStyle == AS_SAND) { pos.y = 90 + rand() % 420; }

			/* If we've got one on the grid */
			if (pos.x > 0 && pos.z > 0 &&
			    pos.x < (SDWORD)world_coord(mapState.width - 1) &&
			    pos.z < (SDWORD)world_coord(mapState.height - 1))
			{
				/* On grid, so which particle shall we add? */
				switch (weather)
				{
				case WT_SNOWING:
					atmosAddParticle(pos, (modActive && modStyle == AS_SAND) ? AP_SAND : AP_SNOW);
					break;
				case WT_RAINING:
					atmosAddParticle(pos, AP_RAIN);
					break;
				case WT_NONE:
					break;
				}
			}
		}
	}
}

static inline void renderParticleInternal(ATPART *psPart, const glm::mat4 &viewMatrix, const glm::mat4& rotateScaleMatrix)
{
	glm::vec3 dv;

	/* Transform it */
	dv.x = psPart->position.x;
	dv.y = psPart->position.y;
	dv.z = -(psPart->position.z);
	/* Make it face camera */
	/* Scale it... */
	const glm::mat4 modelMatrix = glm::translate(dv) * rotateScaleMatrix;
	// MOD (16.11. 21:25): Teilchen im durchsichtigen Durchgang zeichnen - als undurchsichtiges Modell kamen sie in den Tiefen-Vorlauf und
	// der Nebel (FogApply) faerbte das ganze Quadrat ein ("Staubteilchen sind quadratisch mit Nebel an")
	pie_Draw3DShape(psPart->imd->displayModel(), 0, 0, WZCOL_WHITE, pie_TRANSLUCENT | pie_NODEPTHWRITE, 255, modelMatrix, viewMatrix);
	/* Draw it... */
}

void atmosDrawParticles(const glm::mat4 &viewMatrix, const glm::mat4 &perspectiveViewMatrix)
{
	WZ_PROFILE_SCOPE(atmosDrawParticles);
	UDWORD	i;
	// MOD (04.12.): Regen/Schnee nur an der Oberflaeche - nicht im Untergrund, Orbit oder Hochorbit
	if (!(modlayermap::viewLayer() == modlayer::SURFACE)) { return; }

	if (weather == WT_NONE || !asAtmosParts || !weatherEnabled)
	{
		return;
	}

	const glm::mat4 rotateMatrix = glm::rotate(UNDEG(-playerPos.r.y), glm::vec3(0.f, 1.f, 0.f)) *
		glm::rotate(UNDEG(-playerPos.r.x), glm::vec3(0.f, 1.f, 0.f));
	glm::mat4 rotateScaleMatrix = rotateMatrix;
	UDWORD last_particle_size = 0;

	/* Traverse the list */
	for (i = 0; i < MAX_ATMOS_PARTICLES; i++)
	{
		/* Don't bother unless it's active */
		if (asAtmosParts[i].status == APS_ACTIVE)
		{
			/* Is it visible on the screen? */
			if (clipXYZ(static_cast<int>(asAtmosParts[i].position.x), static_cast<int>(asAtmosParts[i].position.z), static_cast<int>(asAtmosParts[i].position.y), perspectiveViewMatrix))
			{
				if (last_particle_size != asAtmosParts[i].size)
				{
					rotateScaleMatrix = rotateMatrix * glm::scale(glm::vec3(asAtmosParts[i].size / 100.f));
					last_particle_size = asAtmosParts[i].size;
				}
				renderParticleInternal(&asAtmosParts[i], viewMatrix, rotateScaleMatrix);
			}
		}
	}
}

void renderParticle(ATPART *psPart, const glm::mat4 &viewMatrix)
{
	const glm::mat4 rotateScaleMatrix = glm::rotate(UNDEG(-playerPos.r.y), glm::vec3(0.f, 1.f, 0.f)) *
		glm::rotate(UNDEG(-playerPos.r.x), glm::vec3(0.f, 1.f, 0.f)) *
		glm::scale(glm::vec3(psPart->size / 100.f));
	renderParticleInternal(psPart, viewMatrix, rotateScaleMatrix);
}

static void atmosApplyType(WT_CLASS type)
{
	if (type != weather)
	{
		weather = type;
		atmosInitSystem();
	}
	if (type == WT_NONE && asAtmosParts)
	{
		free(asAtmosParts);
		asAtmosParts = nullptr;
	}
}

void atmosSetWeatherType(WT_CLASS type)
{
	baseWeather = type;
	modActive = false;
	modStyle = AS_NORMAL;
	modIntensity = 1.f;
	modWindX = modWindZ = 0.f;
	atmosApplyType(type);
}

// MOD (01.12.): Regenstaerke fuer Naesse/Pfuetzen (modwet) - 0 ohne Regen, sonst die Dichte der aktiven Erscheinung
float atmosRainIntensity()
{
	if (weather != WT_RAINING || !weatherEnabled)
	{
		return 0.f;
	}
	return modActive ? modIntensity : 1.f;
}

WT_CLASS atmosGetBaseWeatherType()
{
	return baseWeather;
}

bool atmosModActive()
{
	return modActive;
}

void atmosModSet(WT_CLASS type, AtmosStyle style, float intensity, float windX, float windZ)
{
	modActive = true;
	modStyle = style;
	modIntensity = intensity;
	modWindX = windX;
	modWindZ = windZ;
	atmosApplyType(type);
}

WT_CLASS atmosGetWeatherType()
{
	return weather;
}

void atmosSetWeatherEnabled(bool enabled)
{
	if (weatherEnabled == enabled)
	{
		return;
	}
	weatherEnabled = enabled;
	if (!enabled && asAtmosParts)
	{
		// drop any live particles so re-enabling starts clean
		memset(asAtmosParts, 0, MAX_ATMOS_PARTICLES * sizeof(*asAtmosParts));
		freeParticle = 0;
	}
}

bool atmosGetWeatherEnabled()
{
	return weatherEnabled;
}
