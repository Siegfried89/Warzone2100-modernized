// SPDX-License-Identifier: GPL-2.0-or-later
/*
	This file is part of Warzone 2100 (Collapse Protocol mod).
	Grafikqualitaet in wenigen Stufen wie in C&C3 - siehe modgfxquality.h.
*/
#include "modgfxquality.h"

#include "lib/framework/frame.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/ivis_opengl/gfx_api.h"
#include "warzoneconfig.h"
#include "terrain.h"
#include "display.h"
#include "display3d.h"
#include "texture.h"
#include "scene_effect_surfaces.h"

#include <algorithm>

namespace modgfxquality
{

namespace
{

Levels s_current = presetLevels(PRESET_DEFAULT);
int s_terrainStyle = 0;   // (10.12.) 0 Remastered, 1 Klassisch
int s_season = 0;         // (11.12.) 0 Standard, 1 Fruehling/Sommer, 2 Herbst
bool s_grass = true;      // (11.12.) Gras an/aus
int s_lightMood = 0;      // (11.12.) Lichtstimmung

// ---------------------------------------------------------------- Stufen-Tabellen
struct TextureLevel { int size; int lodBias; };
const TextureLevel TEXTURE_LEVELS[] = {
	{ 512, 0 },
	{ 1024, WZ_LODDISTANCEPERCENTAGE_HIGH },
	{ 2048, WZ_LODDISTANCEPERCENTAGE_HIGH },
};

struct ShadowLevel { bool on; uint32_t resolution; uint32_t filter; bool terrain; };
// (06.12. "laengere und HQ-Schatten wie Supreme Commander, weicher Look"): eine Stufe schaerfer und weicher gefiltert, Gelaendeschatten
// (Huegel werfen Schatten) ab "Mittel"
const ShadowLevel SHADOW_LEVELS[] = {
	{ false, 1024, 3, false },
	{ true, 2048, 5, true },
	{ true, 4096, 7, true },
	{ true, 4096, 7, true },   // 7x7 ist der weichste Filter der Engine
	{ true, 4096, 7, true },
};

struct TerrainLevel { int shading; int mesh; };
const TerrainLevel TERRAIN_LEVELS[] = {
	{ 512, 1 },
	{ 512, 2 },
	{ 1024, 3 },
	{ 1024, 4 },
};

struct EffectLevel { BLOOM_MODE bloom; bool perPixel; bool muzzle; bool projectile; SSAO_MODE ssao; };
const EffectLevel EFFECT_LEVELS[] = {
	{ BLOOM_MODE::OFF, false, false, false, SSAO_MODE::OFF },
	// (10.12.) Mittel mit Punktlichtern je Bildpunkt: Scheinwerferkegel, Kristall- und Pilzlicht waren ueber die Lichtkarte (ein Wert je
	// Feld) nur verwaschene Flecken - der Kegel "fehlte Richtung Rumpf" (Nutzer 22:42, gespielt wird "Mittel")
	{ BLOOM_MODE::LOW, true, true, true, SSAO_MODE::OFF },
	{ BLOOM_MODE::MEDIUM, true, true, true, SSAO_MODE::LOW },
	{ BLOOM_MODE::HIGH, true, true, true, SSAO_MODE::NORMAL },
};

// MOD (07.12.): die Spiegelkarte (Supreme-Commander-Wasser) gehoert zum Grundbild - keine Stufe ohne Spiegelung mehr:
// Niedrig = halbe Aufloesung nur Gelaende, Mittel = halbe Aufloesung mit Einheiten/Gebaeuden, Hoch = volle Aufloesung
const SSR_MODE WATER_LEVELS[] = { SSR_MODE::LOW, SSR_MODE::NORMAL, SSR_MODE::HIGH };

const SMAA_MODE AA_LEVELS[] = { SMAA_MODE::OFF, SMAA_MODE::LOW, SMAA_MODE::MEDIUM, SMAA_MODE::HIGH, SMAA_MODE::ULTRA };

constexpr int UPSCALING_SHARPNESS = 25;   // FSR 1.0 "Hoch" - gilt nur unterhalb der vollen Aufloesung

// Voreinstellungen: Texturen, Schatten, Terrain, Effekte, Wasser, Kantenglaettung
const int PRESETS[PRESET_COUNT][CATEGORY_COUNT] = {
	{ 0, 0, 0, 0, 0, 0 },   // Niedrig
	{ 1, 1, 1, 1, 0, 1 },   // Mittel
	{ 2, 3, 2, 2, 1, 3 },   // Hoch
	{ 2, 4, 3, 3, 2, 4 },   // Ultra
};

template<typename T, size_t N>
constexpr int countOf(const T (&)[N]) { return static_cast<int>(N); }

int clampLevel(Category c, int level)
{
	return std::clamp(level, 0, levelCount(c) - 1);
}

TerrainShaderQuality terrainAppearance()
{
	if (s_terrainStyle == 1) { return TerrainShaderQuality::CLASSIC; }
	return isSupportedTerrainShaderQualityOption(TerrainShaderQuality::NORMAL_MAPPING) ? TerrainShaderQuality::NORMAL_MAPPING : TerrainShaderQuality::MEDIUM;
}

bool applyShadowsLive(const ShadowLevel &s)
{
	setDrawShadows(s.on);
	if (!s.on)
	{
		return true;
	}
	if (!pie_supportsShadowMapping().value_or(false))
	{
		return false;
	}
	if (pie_getShadowMapResolution() != s.resolution && !pie_setShadowMapResolution(s.resolution))
	{
		debug(LOG_ERROR, "Schattenaufloesung %u nicht moeglich", static_cast<unsigned>(s.resolution));
		return false;
	}
	war_setShadowMapResolution(s.resolution);
	auto shadowConstants = gfx_api::context::get().getShadowConstants();
	shadowConstants.shadowFilterSize = s.filter;
	if (!gfx_api::context::get().setShadowConstants(shadowConstants))
	{
		return false;
	}
	war_setShadowFilterSize(s.filter);
	setDrawTerrainShadows(s.terrain);
	return true;
}

bool applyEffectsLive(const EffectLevel &e)
{
	const bool perPixel = e.perPixel && getTerrainShaderQuality() == TerrainShaderQuality::NORMAL_MAPPING && !pie_PointLightPerPixelShaderUnavailable();
	if (war_getPointLightPerPixelLighting() != perPixel)
	{
		auto shadowConstants = gfx_api::context::get().getShadowConstants();
		shadowConstants.isPointLightPerPixelEnabled = perPixel;
		if (!gfx_api::context::get().setShadowConstants(shadowConstants))
		{
			return false;
		}
		war_setPointLightPerPixelLighting(perPixel);
	}
	war_setMuzzleFlashLighting(e.muzzle);
	war_setProjectileLighting(e.projectile);
	war_setBloomMode(e.bloom);
	war_setSsaoMode(e.ssao);
	applySceneEffectSurfaces();
	return true;
}

} // namespace

int levelCount(Category c)
{
	switch (c)
	{
	case Category::Textures: return countOf(TEXTURE_LEVELS);
	case Category::Shadows: return countOf(SHADOW_LEVELS);
	case Category::Terrain: return countOf(TERRAIN_LEVELS);
	case Category::Effects: return countOf(EFFECT_LEVELS);
	case Category::Water: return countOf(WATER_LEVELS);
	case Category::Antialiasing: return countOf(AA_LEVELS);
	case Category::Count: break;
	}
	return 1;
}

const char *levelName(Category c, int level)
{
	static const char *const LOW_TO_HIGH[] = { "Niedrig", "Mittel", "Hoch", "Ultra" };
	static const char *const OFF_TO_ULTRA[] = { "Aus", "Niedrig", "Mittel", "Hoch", "Ultra" };
	static const char *const WATER[] = { "Niedrig", "Mittel", "Hoch" };
	static const char *const TEXTURES[] = { "Niedrig", "Mittel", "Hoch" };
	level = clampLevel(c, level);
	switch (c)
	{
	case Category::Textures: return TEXTURES[level];
	case Category::Shadows:
	case Category::Antialiasing: return OFF_TO_ULTRA[level];
	case Category::Water: return WATER[level];
	case Category::Terrain:
	case Category::Effects: return LOW_TO_HIGH[level];
	case Category::Count: break;
	}
	return "";
}

const char *categoryName(Category c)
{
	switch (c)
	{
	case Category::Textures: return "Texturen";
	case Category::Shadows: return "Schatten";
	case Category::Terrain: return "Terrain";
	case Category::Effects: return "Licht und Effekte";
	case Category::Water: return "Wasser";
	case Category::Antialiasing: return "Kantenglättung";
	case Category::Count: break;
	}
	return "";
}

const char *configKey(Category c)
{
	switch (c)
	{
	case Category::Textures: return "gfxTextures";
	case Category::Shadows: return "gfxShadows";
	case Category::Terrain: return "gfxTerrain";
	case Category::Effects: return "gfxEffects";
	case Category::Water: return "gfxWater";
	case Category::Antialiasing: return "gfxAntialiasing";
	case Category::Count: break;
	}
	return "";
}

const char *presetName(int preset)
{
	static const char *const NAMES[] = { "Niedrig", "Mittel", "Hoch", "Ultra" };
	return (preset >= 0 && preset < PRESET_COUNT) ? NAMES[preset] : "Eigene";
}

Levels presetLevels(int preset)
{
	Levels l;
	preset = std::clamp(preset, 0, PRESET_COUNT - 1);
	for (int i = 0; i < CATEGORY_COUNT; ++i)
	{
		l.lv[i] = PRESETS[preset][i];
	}
	return l;
}

const Levels &current()
{
	return s_current;
}

int level(Category c)
{
	return s_current[c];
}

int currentPreset()
{
	for (int p = 0; p < PRESET_COUNT; ++p)
	{
		if (std::equal(std::begin(s_current.lv), std::end(s_current.lv), std::begin(PRESETS[p])))
		{
			return p;
		}
	}
	return PRESET_CUSTOM;
}

int season()
{
	return s_season;
}

const char *seasonName(int s)
{
	switch (s)
	{
	case 1: return "Frühling / Sommer";
	case 2: return "Herbst";
	default: return "Standard";
	}
}

void setSeason(int s)
{
	s_season = std::clamp(s, 0, SEASON_COUNT - 1);
}

bool grass()
{
	return s_grass;
}

void setGrass(bool on)
{
	s_grass = on;
}

int lightMood()
{
	return s_lightMood;
}

const char *lightMoodName(int m)
{
	switch (m)
	{
	case 1: return "Weißes Licht";
	case 2: return "Abend";
	case 3: return "Morgen";
	default: return "Karte (Standard)";
	}
}

void setLightMood(int m)
{
	s_lightMood = std::clamp(m, 0, LIGHT_MOOD_COUNT - 1);
}

int terrainStyle()
{
	return s_terrainStyle;
}

const char *terrainStyleName(int style)
{
	return style == 1 ? "Klassisch (WZ)" : "Remastered (HQ)";
}

void setTerrainStyleConfig(int style)
{
	s_terrainStyle = std::clamp(style, 0, TERRAIN_STYLE_COUNT - 1);
}

bool setTerrainStyleLive(int style)
{
	const int old = s_terrainStyle;
	s_terrainStyle = std::clamp(style, 0, TERRAIN_STYLE_COUNT - 1);
	const TerrainShaderQuality want = terrainAppearance();
	if (getTerrainShaderQuality() != want && !setTerrainShaderQuality(want))
	{
		s_terrainStyle = old;
		return false;
	}
	return true;
}

bool onlyOutsideGame(Category c)
{
	return c == Category::Textures || c == Category::Terrain || c == Category::Effects;
}

void applyConfig(const Levels &levels)
{
	for (int i = 0; i < CATEGORY_COUNT; ++i)
	{
		s_current.lv[i] = clampLevel(static_cast<Category>(i), levels.lv[i]);
	}
	const TextureLevel &t = TEXTURE_LEVELS[s_current[Category::Textures]];
	setTextureSize(t.size);
	war_setLODDistanceBiasPercentage(t.lodBias);

	const ShadowLevel &s = SHADOW_LEVELS[s_current[Category::Shadows]];
	setDrawShadows(s.on);
	war_setShadowMapResolution(s.resolution);
	war_setShadowFilterSize(s.filter);
	setDrawTerrainShadows(s.terrain);

	const TerrainLevel &tr = TERRAIN_LEVELS[s_current[Category::Terrain]];
	// vor dem Grafikstart darf die Unterstuetzung noch nicht abgefragt werden - die Engine faellt beim Start selbst zurueck
	setTerrainShaderQuality(s_terrainStyle == 1 ? TerrainShaderQuality::CLASSIC : TerrainShaderQuality::NORMAL_MAPPING);
	setTerrainMappingTexturesMaxSize(tr.shading);
	setTerrainMeshSubdivision(tr.mesh);

	const EffectLevel &e = EFFECT_LEVELS[s_current[Category::Effects]];
	war_setBloomMode(e.bloom);
	war_setPointLightPerPixelLighting(e.perPixel);
	war_setMuzzleFlashLighting(e.muzzle);
	war_setProjectileLighting(e.projectile);
	war_setSsaoMode(e.ssao);

	war_setSsrMode(WATER_LEVELS[s_current[Category::Water]]);
	war_setSmaaMode(AA_LEVELS[s_current[Category::Antialiasing]]);

	// fest eingebaut (keine Schalter mehr)
	war_setAntialiasing(0);
	war_setHdrLightingMode(HDR_LIGHTING_MODE::ON);
	war_setSceneUpscalingMode(SCENE_UPSCALING_MODE::FSR1);
	war_setUpscalingSharpness(UPSCALING_SHARPNESS);
}

bool applyLive(Category c, int level)
{
	level = clampLevel(c, level);
	bool ok = true;
	switch (c)
	{
	case Category::Textures:
	{
		const TextureLevel &t = TEXTURE_LEVELS[level];
		setTextureSize(t.size);
		war_setLODDistanceBiasPercentage(t.lodBias);   // wirkt nach dem Neustart
		break;
	}
	case Category::Shadows:
		ok = applyShadowsLive(SHADOW_LEVELS[level]);
		break;
	case Category::Terrain:
	{
		const TerrainLevel &tr = TERRAIN_LEVELS[level];
		const TerrainShaderQuality want = terrainAppearance();
		if (getTerrainShaderQuality() != want)
		{
			ok = setTerrainShaderQuality(want);
		}
		ok = ok && setTerrainMappingTexturesMaxSize(tr.shading) && setTerrainMeshSubdivision(tr.mesh);
		break;
	}
	case Category::Effects:
		ok = applyEffectsLive(EFFECT_LEVELS[level]);
		break;
	case Category::Water:
		war_setSsrMode(WATER_LEVELS[level]);
		applySceneEffectSurfaces();
		break;
	case Category::Antialiasing:
		ok = display3d_setSmaaMode(AA_LEVELS[level]);
		if (ok)
		{
			war_setSmaaMode(AA_LEVELS[level]);
		}
		break;
	case Category::Count:
		return false;
	}
	if (ok)
	{
		s_current[c] = level;
	}
	return ok;
}

bool applyPresetLive(int preset)
{
	const Levels l = presetLevels(preset);
	bool ok = true;
	for (int i = 0; i < CATEGORY_COUNT; ++i)
	{
		const Category c = static_cast<Category>(i);
		if (s_current[c] != l[c])
		{
			ok = applyLive(c, l[c]) && ok;
		}
	}
	return ok;
}

} // namespace modgfxquality
