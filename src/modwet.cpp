// SPDX-License-Identifier: GPL-2.0-or-later
//
// MOD (Wunsch 01.12. 14:22): Naesse und Pfuetzen bei Regen. Siehe modwet.h.

#include "lib/framework/frame.h"
#include "modwet.h"

#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/gfx_api.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/ivis_opengl/pietypes.h"
#include "lib/ivis_opengl/piedraw.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "atmos.h"
#include "map.h"
#include "game_world.h"
#include "modconcrete.h"
#include "modclouds.h"
#include "modlayer.h"
#include "modspacemap.h"
#include "modterrain.h"
#include "scene_effect_surfaces.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

namespace modwet
{
namespace
{
gfx_api::texture *s_tex = nullptr;
std::unique_ptr<iV_Image> s_img;
size_t s_texW = 0, s_texH = 0;
bool s_dirty = true;
uint32_t s_lastBuild = 0;
float s_wet = 0.f;        // 0..1 Boden nass
float s_puddle = 0.f;     // 0..1 Pfuetzen gefuellt
float s_rain = 0.f;       // aktuelle Regenstaerke
uint32_t s_lastTick = 0;
int s_layer = -1;         // Ebene, fuer die die Karte gerechnet wurde
bool s_reflWanted = false;   // Spiegelungen gewuenscht (mit Hysterese)
bool s_reflActive = false;   // Spiegelungen eingeschaltet (Szenen-Durchgaenge)

/// Tiefe der Senke je Kachel (Weltmass): Mittel der Umgebung (5 x 5 Kacheln) minus Kachelmitte, dazu Krater/Graben-Absenkung
void build(const WorldMapState &mapState)
{
	if (!s_tex || !s_img) { return; }
	const int W = mapState.width, H = mapState.height;
	if (W <= 0 || H <= 0) { return; }
	std::vector<float> hc(static_cast<size_t>(W) * H, 0.f);
	for (int y = 0; y < H; ++y)
	{
		for (int x = 0; x < W; ++x)
		{
			const int x1 = std::min(x + 1, W - 1), y1 = std::min(y + 1, H - 1);
			hc[static_cast<size_t>(y) * W + x] = 0.25f * static_cast<float>(map_TileHeight(mapState, x, y) + map_TileHeight(mapState, x1, y)
				+ map_TileHeight(mapState, x, y1) + map_TileHeight(mapState, x1, y1));
		}
	}
	// Kastenmittel 5 x 5 ueber Summentabelle
	std::vector<double> sum(static_cast<size_t>(W + 1) * (H + 1), 0.0);
	for (int y = 0; y < H; ++y)
	{
		double row = 0.0;
		for (int x = 0; x < W; ++x)
		{
			row += hc[static_cast<size_t>(y) * W + x];
			sum[static_cast<size_t>(y + 1) * (W + 1) + (x + 1)] = sum[static_cast<size_t>(y) * (W + 1) + (x + 1)] + row;
		}
	}
	auto boxAvg = [&](int x, int y, int r) {
		const int x0 = std::max(0, x - r), y0 = std::max(0, y - r), x1 = std::min(W, x + r + 1), y1 = std::min(H, y + r + 1);
		const double s = sum[static_cast<size_t>(y1) * (W + 1) + x1] - sum[static_cast<size_t>(y0) * (W + 1) + x1]
			- sum[static_cast<size_t>(y1) * (W + 1) + x0] + sum[static_cast<size_t>(y0) * (W + 1) + x0];
		return static_cast<float>(s / std::max(1, (x1 - x0) * (y1 - y0)));
	};
	const bool urban = currentMapTileset == MAP_TILESET::URBAN;
	unsigned char *px = s_img->bmp_w();
	const size_t stride = s_texW * 4;
	std::fill(px, px + stride * s_texH, 0);
	for (int y = 0; y < H && y < static_cast<int>(s_texH); ++y)
	{
		for (int x = 0; x < W && x < static_cast<int>(s_texW); ++x)
		{
			const MAPTILE *t = mapTile(mapState, x, y);
			const auto tt = terrainType(t);
			const float conc = boxAvg(x, y, 2) - hc[static_cast<size_t>(y) * W + x];
			const int cx = world_coord(x) + TILE_UNITS / 2, cy = world_coord(y) + TILE_UNITS / 2;
			const int sink = modterrain::sinkAt(mapState, cx, cy);
			const bool crater = modterrain::craterDepthAt(x, y) > 0;
			const bool trench = sink > 0 && !crater;
			const float depth = std::max(0.f, conc) + static_cast<float>(sink) * (trench ? 0.6f : 1.0f);
			float r = std::clamp((depth - 3.f) / 55.f, 0.f, 1.f);
			float g = 1.f;
			// (Wunsch 01.12. 16:20 "auf Beton und Strassen soll die Flaeche auch spiegeln"): harte, glatte Flaechen - Strassen und der
			// Beton unter den Gebaeuden - werden bei Naesse zum Spiegel
			// In der Stadt (Urban) sind die "Baked earth"-Kacheln Pflaster und Beton - in Wueste und Gebirge dagegen trockene Erde.
			const bool hard = tt == TER_ROAD || tt == TER_SHEETICE || (urban && tt == TER_BAKEDEARTH)
				|| modconcrete::overrideTexture(const_cast<WorldMapState &>(mapState), x, y, true) >= 0;
			if (tt == TER_WATER) { r = 0.f; g = 0.f; }
			else if (tt == TER_CLIFFFACE) { r *= 0.3f; g = 0.75f; }
			else if (tt == TER_ROAD) { g = 0.85f; }
			unsigned char *p = px + static_cast<size_t>(y) * stride + static_cast<size_t>(x) * 4;
			p[0] = static_cast<unsigned char>(r * 255.f + 0.5f);
			p[1] = static_cast<unsigned char>(g * 255.f + 0.5f);
			p[2] = trench ? 255 : 0;
			p[3] = hard ? 255 : 0;
		}
	}
	s_tex->upload(0, *s_img);
	s_dirty = false;
}
}

void init(const WorldMapState &mapState, size_t texW, size_t texH)
{
	shutdown();
	s_texW = std::max<size_t>(1, texW);
	s_texH = std::max<size_t>(1, texH);
	s_img = std::make_unique<iV_Image>();
	if (!s_img->allocate(static_cast<unsigned int>(s_texW), static_cast<unsigned int>(s_texH), 4, true))
	{
		s_img.reset();
		return;
	}
	s_tex = gfx_api::context::get().create_texture(1, s_texW, s_texH, s_img->pixel_format(), "mem::modwet");
	s_dirty = true;
	build(mapState);
}

void shutdown()
{
	pie_SetModelWetness(0.f);
	delete s_tex;
	s_tex = nullptr;
	s_img.reset();
}

void markDirty()
{
	s_dirty = true;
}

float reflectAt(int worldX, int worldY)
{
	if (!s_img || (s_wet <= 0.003f && s_puddle <= 0.003f) || modlayer::current() == modlayer::UNDERGROUND)
	{
		return 0.f;
	}
	const int tx = map_coord(worldX), ty = map_coord(worldY);
	if (tx < 0 || ty < 0 || tx >= static_cast<int>(s_texW) || ty >= static_cast<int>(s_texH))
	{
		return 0.f;
	}
	const unsigned char *p = s_img->bmp_w() + (static_cast<size_t>(ty) * s_texW + static_cast<size_t>(tx)) * 4;
	const float depth = p[0] / 255.f, g = p[1] / 255.f;
	// wie im Shader (modwet.glsl modwPuddle), nur ohne das feine Rauschen
	const float edge = 1.04f - s_puddle * 0.84f;
	const float x = std::clamp((depth - (edge - 0.12f)) / 0.24f, 0.f, 1.f);
	const float puddle = x * x * (3.f - 2.f * x) * g * std::min(1.f, s_puddle / 0.08f) * (p[2] > 127 ? 0.5f : 1.f);
	const float hard = p[3] > 127 ? 0.85f : 0.5f;   // Strassen und Beton spiegeln die Lampen fast wie eine Pfuetze
	return std::max(puddle, hard * s_wet * g);
}

/// MOD (Wunsch 01.12. 14:22 "Wenn die Scheinwerfer nachts an die Pfuetzen oder auch nur die nasse Erde fahren, soll das spektakulaer gut
/// aussehen"): Spiegelbild einer Lampe im nassen Boden. Es liegt so tief unter dem Boden, wie die Lampe darueber haengt, und ist dort zu
/// sehen, wo der Blick zu diesem Spiegelpunkt den Boden trifft. Dort liegt flach ein Lichtfleck, zum Betrachter hin langgezogen (Wasser
/// und Regen verwischen Spiegelbilder in Blickrichtung) - in der Pfuetze hell, auf nasser Erde schwach. Ein Viereck je Lampe.
void drawLampReflection(const iIMDShape *shape, const glm::vec3 &lamp, const glm::vec3 &cam, float scale, int alpha, const glm::mat4 &viewMatrix)
{
	if (shape == nullptr || alpha <= 0)
	{
		return;
	}
	const float ground = static_cast<float>(map_Height(gameWorld.map, static_cast<int>(lamp.x), static_cast<int>(-lamp.z)));
	const float h = lamp.y - ground;
	if (h < 1.f)
	{
		return;
	}
	const glm::vec3 mirror(lamp.x, ground - h, lamp.z);
	const glm::vec3 d = mirror - cam;
	if (d.y > -1.f)
	{
		return;
	}
	const float t = (ground + 1.5f - cam.y) / d.y;
	const glm::vec3 pg = cam + d * t;
	const float refl = reflectAt(static_cast<int>(pg.x), static_cast<int>(-pg.z));
	const int a = std::clamp(static_cast<int>(static_cast<float>(alpha) * refl * 1.1f), 0, 255);
	if (a < 4)
	{
		return;
	}
	glm::vec3 fwd(cam.x - pg.x, 0.f, cam.z - pg.z);
	const float fl = glm::length(fwd);
	fwd = (fl > 0.01f) ? fwd / fl : glm::vec3(0.f, 0.f, 1.f);
	const glm::vec3 up(0.f, 1.f, 0.f);
	const glm::vec3 right = glm::normalize(glm::cross(fwd, up));
	const glm::mat4 flat(glm::vec4(right, 0.f), glm::vec4(fwd, 0.f), glm::vec4(up, 0.f), glm::vec4(0.f, 0.f, 0.f, 1.f));
	const float rain = uniform().w;
	// Laenge wie bei echten Lichtern auf nasser Strasse: je hoeher die Lampe, desto laenger der Streifen; Regen verwischt ihn weiter
	const float sx = std::max(0.55f, scale * 1.8f);
	const float sy = (h * 1.3f + 60.f) / 32.f * (0.8f + 0.5f * std::min(rain, 1.f));
	const glm::mat4 m = glm::translate(glm::mat4(1.f), pg) * flat * glm::scale(glm::mat4(1.f), glm::vec3(sx, sy, 1.f));
	pie_Draw3DShape(shape, 0, 0, WZCOL_WHITE, pie_ADDITIVE, a, m, viewMatrix, 0.f, true);
}
bool reflectionsActive()
{
	return s_reflActive;
}

void applyPending()
{
	if (s_tex == nullptr)
	{
		return;   // ohne Gelaende-Anzeige (z. B. ohne Bildschirm) nichts umschalten
	}
	if (s_reflWanted != s_reflActive)
	{
		s_reflActive = s_reflWanted;
		applySceneEffectSurfaces();
	}
}

void reset()
{
	s_reflWanted = false;
	s_wet = 0.f;
	s_puddle = 0.f;
	s_rain = 0.f;
	s_lastTick = 0;
	s_dirty = true;
}

void tick(const WorldMapState &mapState)
{
	// Spielzeit (steht bei Pause), Schrittweite begrenzt (Laden/Spulen)
	const uint32_t now = gameTime;
	if (s_lastTick == 0 || now < s_lastTick) { s_lastTick = now; }
	const float dt = std::min(5.f, static_cast<float>(now - s_lastTick) / 1000.f);
	s_lastTick = now;
	const float rain = atmosRainIntensity();
	s_rain += (rain - s_rain) * std::min(1.f, dt * 0.8f);
	if (rain > 0.01f)
	{
		// nass nach ~40 s, Pfuetzen voll nach ~2 min (Starkregen schneller)
		s_wet = std::min(1.f, s_wet + dt * rain / 40.f);
		s_puddle = std::min(1.f, s_puddle + dt * rain / 120.f);
	}
	else
	{
		// trocknet ab: Boden ~3 min, Pfuetzen ~6 min
		s_wet = std::max(s_puddle * 0.6f, s_wet - dt / 180.f);
		s_puddle = std::max(0.f, s_puddle - dt / 360.f);
	}
	pie_SetModelWetness(modlayer::current() == modlayer::UNDERGROUND ? 0.f : s_wet);   // Rumpfe, Metall, Gebaeude glaenzen nass
	// (07.12.) Wolkenschatten auch auf Modellen - gleiche Zeit wie im Gelaende (uniform().z), nur an der Oberflaeche
	// (07.12. 14:47) Wind- und Entstehungszeit der Wolken nach den Einstellungen (modclouds)
	modclouds::update(s_rain, modlayer::current() == modlayer::SURFACE);
	pie_SetModelCloud(modclouds::windTime(), modlayer::current() == modlayer::SURFACE ? s_rain : -1.f, modclouds::evolveTime(), modclouds::coverThreshold());
	// echte Spiegelungen (Spiegelkarte) nur, solange es wirklich nass ist (Hysterese, damit nicht hin und her geschaltet wird)
	const bool under = modlayer::current() == modlayer::UNDERGROUND;
	if (!s_reflWanted && !under && (s_puddle > 0.06f || s_wet > 0.4f)) { s_reflWanted = true; }
	else if (s_reflWanted && (under || (s_puddle < 0.02f && s_wet < 0.2f))) { s_reflWanted = false; }
	const int layer = modlayer::current().index();
	if (layer != s_layer)
	{
		s_layer = layer;
		s_dirty = true;
	}
	// Karte nur neu rechnen, wenn ueberhaupt etwas nass ist (Krater/Graben aendern sich laufend - hoechstens alle 3 s)
	if (s_tex && (s_wet > 0.f || s_puddle > 0.f) && (s_dirty || realTime - s_lastBuild > 3000))
	{
		s_lastBuild = realTime;
		build(mapState);
	}
}

glm::vec4 uniform()
{
	const float t = static_cast<float>(graphicsTime % 3600000u) / 1000.f;
	// unter der Erde regnet es nicht; (11.12.) im Orbit und im Weltraum auch nicht - vorher legte der Bodennebel bei Regen (mod_clouds.glsl)
	// dort einen weissen Schleier ueber die tief haengenden Asteroiden
	if (modlayer::current() != modlayer::SURFACE || modspacemap::active())
	{
		return glm::vec4(0.f, 0.f, t, 0.f);
	}
	return glm::vec4(s_wet, s_puddle, t, s_rain);
}

glm::vec4 sky()
{
	const PIELIGHT f = pie_GetFogColour();
	return glm::vec4(f.byte.r / 255.f, f.byte.g / 255.f, f.byte.b / 255.f, 1.f);
}

gfx_api::abstract_texture *texture()
{
	return s_tex;
}
}
