// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 01.12. 19:08): kurzes Gras - siehe modgrass.h
#include "modgrass.h"
#include "modgfxquality.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"
#include "display3d.h"
#include "game_world.h"
#include "map.h"
#include "radar.h"
#include "modlayer.h"
#include "modlayermap.h"
#include "modterrain.h"
#include "modspacemap.h"
#include "modbiome.h"
#include "lighting.h"
#include "terrain.h"
#include "terrain_surface.h"
#include "lib/framework/fixedpoint.h"

#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/glm.hpp>
#include <glm/gtx/transform.hpp>

namespace modgrass
{
namespace
{
constexpr int RADIUS = 14 * 128;            // Gras bis gut 14 Original-Kacheln um den Blickpunkt
constexpr float FADE = 0.28f;               // die aeusseren 28 % wachsen weich aus dem Boden (kein harter Rand)
constexpr float MAX_VIEW_DISTANCE = 5200.f; // weiter weg ist ein Halm kaum ein Bildpunkt - dann gar nicht erst zeichnen
constexpr int VARIANTS = 3;

/// Gras-Flecken je 128 x 128 Einheiten (x 100) fuer diese Bodenart und dieses Biom
int densityOf(unsigned char terrain, int biome)
{
	switch (terrain)
	{
	case TER_GREENMUD: case TER_SANDYBRUSH: return biome == 3 ? 160 : 300;   // Stadt: nur Unkraut
	case TER_REDBRUSH: return 200;
	case TER_SAND: return biome == 1 ? 60 : 0;      // Wueste: vereinzelte trockene Buesche im Sand
	case TER_SLUSH: return biome == 2 ? 80 : 0;     // Winter: bereifte Halme im Matsch
	case TER_BAKEDEARTH: return biome == 1 ? 40 : 0;
	default: return 0;
	}
}

/// 0 gruen, 1 Wueste, 2 Winter, 3 Stadt (wie die Kratersaetze: Kartensatz + Biom)
int biomeIndex(const char *&name)
{
	// (12.12.) Biome aus dem Biom-Paket: Wald, Gebirge und SupCom-Gruen mit gruenem Gras, Eis mit bereiften Halmen (vorher ueberall
	// gelbes Wuestengras, auch im Schnee)
	switch (modbiome::family(static_cast<modbiome::Biome>(modbiome::tileVariant())))
	{
	case modbiome::Biome::Wald: case modbiome::Biome::Gebirge: case modbiome::Biome::SupComGruen: name = "green"; return 0;
	case modbiome::Biome::Eis: name = "winter"; return 2;
	default: break;
	}
	const char *s = modterrain::craterSetSuffix();
	if (std::strcmp(s, "_green") == 0) { name = "green"; return 0; }
	if (std::strcmp(s, "_rockies") == 0) { name = "winter"; return 2; }
	if (std::strcmp(s, "_urban") == 0) { name = "urban"; return 3; }
	name = "desert";
	return 1;
}

inline uint32_t hash3(int x, int y, int k)
{
	uint32_t h = static_cast<uint32_t>(x) * 73856093u ^ static_cast<uint32_t>(y) * 19349663u ^ static_cast<uint32_t>(k) * 83492791u;
	h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
	return h;
}
}

/// (Wunsch 04.12. 14:15 "Deko-Pflanzen auf gruenen Karten - ja"): auf gruenen Karten stehen zwischen dem Gras vereinzelt kleine
/// Buesche und junge Baeume (die gruenen Mayday-Aufsteller der Baeume, verkleinert), mit flachem Schatten. Reine Anzeige, fest nach der
/// Lage gestreut (ueberall gleich, kein Einfluss auf das Spiel).
// (Bug 06.12. "manchmal ist schwebendes / in der Luft haengendes Gras zu sehen"): Gras und Pflanzen standen auf der Spiel-Hoehe
// (map_Height, eckige Kachel-Facetten), gezeichnet wird aber die geglaettete Oberflaeche (terrain_surface, Unterteilung > 1) mit
// gerundeten Klippen- und Uferkanten - in Mulden und an Kanten hingen Halme in der Luft. Jetzt: Hoehe der gezeichneten Oberflaeche.
float drawnGround(WorldMapState &m, int px, int py)
{
	const int z = map_Height(m, px, py);
	return static_cast<float>(z) + getTerrainVisualObjectHeightDelta(m, px, py, z);
}

/// an gerundeten Klippen-/Uferkanten (dort zieht die Zeichnung die Kante ueber die Kachel) kein Gras
bool nearRoundedOutline(const WorldMapState &m, int px, int py)
{
	if (getTerrainMeshSubdivision() <= 1) { return false; }
	const Vector2f o = terrainSurface::outlineOffsetAt(m, static_cast<float>(px), static_cast<float>(py));
	return o.x * o.x + o.y * o.y > 4.f * 4.f;
}

void drawPlants(const glm::mat4 &viewMatrix, int cx, int cy)
{
	constexpr int PRADIUS = 20 * 128;
	WorldMapState &m = gameWorld.map;
	const int tx0 = std::max(1, map_coord(cx - PRADIUS)), tx1 = std::min(m.width - 2, map_coord(cx + PRADIUS));
	const int ty0 = std::max(1, map_coord(cy - PRADIUS)), ty1 = std::min(m.height - 2, map_coord(cy + PRADIUS));
	const int areaScale = (TILE_UNITS * TILE_UNITS * 100) / (128 * 128);
	const Vector3f sun = getTheSun();
	const float sdx = -sun.x, sdz = -sun.z;
	const float shadowAng = (sdx * sdx + sdz * sdz > 1e-6f) ? std::atan2(-sdz, sdx) : 0.f;
	// nur um die Hochachse zur Kamera drehen (stehen senkrecht - nach hinten gekippt verschwaenden kleine Aufsteller im Boden)
	const glm::mat4 face = glm::rotate(UNDEG(-playerPos.r.y), glm::vec3(0.f, 1.f, 0.f));
	for (int ty = ty0; ty <= ty1; ++ty)
	{
		for (int tx = tx0; tx <= tx1; ++tx)
		{
			MAPTILE *tile = mapTile(m, tx, ty);
			if (tile == nullptr || TileHasStructure(tile) || TileHasFeature(tile)) { continue; }
			const unsigned char ter = terrainType(tile);
			// je 128er-Flaeche in Promille: Gras-/Buschboden 100, roter Busch 60, Lehm 20 (Sand, Fels, Strasse, Wasser: keine)
			const int perMille = (ter == TER_GREENMUD || ter == TER_SANDYBRUSH) ? 100 : (ter == TER_REDBRUSH ? 60 : (ter == TER_BAKEDEARTH ? 20 : 0));
			if (perMille <= 0) { continue; }
			const uint32_t h = hash3(tx, ty, 777);
			if (static_cast<int>(h % 1000u) >= perMille * areaScale / 100) { continue; }
			if (modterrain::centerSink(m, tx, ty) > 0) { continue; }
			const int px = world_coord(tx) + TILE_UNITS / 4 + static_cast<int>((h >> 10) % static_cast<uint32_t>(TILE_UNITS / 2));
			const int py = world_coord(ty) + TILE_UNITS / 4 + static_cast<int>((h >> 18) % static_cast<uint32_t>(TILE_UNITS / 2));
			const float dx = static_cast<float>(px - cx), dy = static_cast<float>(py - cy);
			const float dist = std::sqrt(dx * dx + dy * dy);
			if (dist >= static_cast<float>(PRADIUS)) { continue; }
			const float edge = std::clamp((static_cast<float>(PRADIUS) - dist) / (static_cast<float>(PRADIUS) * 0.2f), 0.f, 1.f);
			// vier von fuenf: Busch (100-140 %), sonst junger Baum (60-80 % - kleiner als die Kartenbaeume)
			const bool sapling = (h >> 5) % 5u == 0;
			modbiome::GreenTree g;
			if (!modbiome::greenTree(WzString::fromUtf8(sapling ? "arizonatree1" : "arizonabush1"), h >> 3, g) || g.sprite == nullptr) { continue; }
			const float sc = (sapling ? 0.60f + 0.20f * static_cast<float>((h >> 24) % 100u) / 100.f
			                          : 1.00f + 0.40f * static_cast<float>((h >> 24) % 100u) / 100.f) * edge;
			if (sc < 0.06f) { continue; }
			if (nearRoundedOutline(m, px, py)) { continue; }
			const float y = drawnGround(m, px, py);
			const glm::mat4 base = glm::translate(glm::vec3(static_cast<float>(px), y, -static_cast<float>(py)));
			if (g.shadow != nullptr)
			{
				pie_Draw3DShape(g.shadow, 0, 0, WZCOL_WHITE, pie_PREMULTIPLIED | pie_NODEPTHWRITE, 0,
				                base * glm::rotate(shadowAng, glm::vec3(0.f, 1.f, 0.f)) * glm::scale(glm::vec3(sc)), viewMatrix);
			}
			PIELIGHT tint = WZCOL_WHITE;
			if (!hasSensorOnTile(tile, selectedPlayer)) { tint.byte.r /= 2; tint.byte.g /= 2; tint.byte.b /= 2; }   // wie die Baeume im Nebel
			pie_Draw3DShape(g.sprite, 0, 0, tint, 0, 0, base * face * glm::scale(glm::vec3(sc)), viewMatrix);
		}
	}
}

void draw(const glm::mat4 &viewMatrix)
{
	if (!modgfxquality::grass()) { return; }   // (11.12.) in den Grafik-Optionen abschaltbar
	if (selectedPlayer >= MAX_PLAYERS || getViewDistance() > MAX_VIEW_DISTANCE) { return; }
	if (modlayermap::worldsExist() && modlayermap::viewLayer() != modlayer::SURFACE) { return; }   // kein Gras im Untergrund/Orbit
	if (modspacemap::active()) { return; }   // und keins im tiefen Weltraum
	const char *bname = "desert";
	const int biome = biomeIndex(bname);
	static const iIMDShape *shapes[4][VARIANTS] = {};
	static unsigned gen = 0;
	static int loadedBiome = -1;
	if (modelCacheStale(gen) || loadedBiome != biome)
	{
		loadedBiome = biome;
		for (int v = 0; v < VARIANTS; ++v)
		{
			char nm[64];
			std::snprintf(nm, sizeof(nm), "modgrass_%s%d.pie", bname, v + 1);
			const iIMDBaseShape *b = modelGet(WzString::fromUtf8(nm));
			shapes[biome][v] = b != nullptr ? b->displayModel() : nullptr;
		}
	}
	if (biome == 0 && modbiome::greenTiles()) { drawPlants(viewMatrix, playerPos.p.x, playerPos.p.z); }   // (04.12.) Deko-Pflanzen
	if (shapes[biome][0] == nullptr) { return; }   // altes Mod-Paket ohne Gras

	WorldMapState &m = gameWorld.map;
	const int cx = playerPos.p.x, cy = playerPos.p.z;
	const int r = RADIUS;
	const int tx0 = std::max(1, map_coord(cx - r)), tx1 = std::min(m.width - 2, map_coord(cx + r));
	const int ty0 = std::max(1, map_coord(cy - r)), ty1 = std::min(m.height - 2, map_coord(cy + r));
	// Flecken je Kachel: Dichte gilt je 128er-Flaeche (Feinraster: kleinere Kacheln, entsprechend weniger je Kachel)
	const int areaScale = (TILE_UNITS * TILE_UNITS * 100) / (128 * 128);
	const float t = static_cast<float>(graphicsTime % 600000u) / 1000.f;
	// Wind: gemeinsame Richtung, Boeen wandern ueber die Karte
	const glm::vec3 windAxis = glm::normalize(glm::vec3(0.6f, 0.f, 0.8f));
	for (int ty = ty0; ty <= ty1; ++ty)
	{
		for (int tx = tx0; tx <= tx1; ++tx)
		{
			MAPTILE *tile = mapTile(m, tx, ty);
			if (tile == nullptr || TileHasStructure(tile) || TileHasFeature(tile)) { continue; }
			const int dens = densityOf(terrainType(tile), biome) * areaScale / 100;   // x 100
			if (dens <= 0) { continue; }
			if (modterrain::centerSink(m, tx, ty) > 0) { continue; }   // Krater/Graben: kein Gras in der Mulde
			const int whole = dens / 100;
			const int n = whole + ((hash3(tx, ty, 99) % 100u) < static_cast<uint32_t>(dens % 100) ? 1 : 0);
			if (n <= 0) { continue; }
			const float h00 = static_cast<float>(map_TileHeight(m, tx, ty));
			const float h10 = static_cast<float>(map_TileHeight(m, tx + 1, ty));
			const float h01 = static_cast<float>(map_TileHeight(m, tx, ty + 1));
			const float h11 = static_cast<float>(map_TileHeight(m, tx + 1, ty + 1));
			const float gx = ((h10 + h11) - (h00 + h01)) / (2.f * TILE_UNITS);
			const float gy = ((h01 + h11) - (h00 + h10)) / (2.f * TILE_UNITS);
			if (std::abs(gx) > 1.2f || std::abs(gy) > 1.2f) { continue; }   // Steilhang
			// Farbstich der Kachel (wie auf der Minikarte), zu gut einem Fuenftel - das Gras passt zum Boden, bleibt aber Gras
			const PIELIGHT tc = radarTileColour(TileNumber_tile(tile->texture));
			const float lum = std::max(1.f, 0.3f * tc.byte.r + 0.59f * tc.byte.g + 0.11f * tc.byte.b);
			const float mx = std::max({ static_cast<float>(tc.byte.r), static_cast<float>(tc.byte.g), static_cast<float>(tc.byte.b), 1.f });
			const float bright = std::clamp(lum / 100.f, 0.8f, 1.f);
			auto ch = [&](uint8_t v) { return static_cast<uint8_t>(std::clamp(255.f * bright * (0.78f + 0.22f * static_cast<float>(v) / mx), 0.f, 255.f)); };
			PIELIGHT tint;
			tint.byte.r = ch(tc.byte.r); tint.byte.g = ch(tc.byte.g); tint.byte.b = ch(tc.byte.b); tint.byte.a = 255;
			for (int k = 0; k < n; ++k)
			{
				const uint32_t h = hash3(tx, ty, k);
				const int px = world_coord(tx) + static_cast<int>(h % static_cast<uint32_t>(TILE_UNITS));
				const int py = world_coord(ty) + static_cast<int>((h >> 8) % static_cast<uint32_t>(TILE_UNITS));
				const float dx = static_cast<float>(px - cx), dy = static_cast<float>(py - cy);
				const float dist = std::sqrt(dx * dx + dy * dy);
				if (dist >= static_cast<float>(r)) { continue; }
				const float edge = std::clamp((static_cast<float>(r) - dist) / (static_cast<float>(r) * FADE), 0.f, 1.f);
				const float s = (0.8f + 0.4f * static_cast<float>((h >> 16) % 100u) / 100.f) * edge;
				if (s < 0.08f) { continue; }
				if (nearRoundedOutline(m, px, py)) { continue; }
				const float y = drawnGround(m, px, py);
				const float phase = static_cast<float>(px) * 0.0021f + static_cast<float>(py) * 0.0017f;
				const float sway = 0.07f * std::sin(t * 1.9f + phase * 6.f + static_cast<float>(h % 7u)) + 0.04f * std::sin(t * 0.63f + phase * 2.f);
				glm::mat4 shear(1.f);
				shear[0][1] = gx;     // Hoehe nimmt mit x zu
				shear[2][1] = -gy;    // Modell-z = -Karten-y
				const glm::mat4 modelMatrix = glm::translate(glm::vec3(static_cast<float>(px), y, -static_cast<float>(py))) * shear
					* glm::rotate(sway, windAxis) * glm::rotate(static_cast<float>((h >> 4) % 628u) / 100.f, glm::vec3(0.f, 1.f, 0.f))
					* glm::scale(glm::vec3(s, s * (0.85f + 0.3f * static_cast<float>((h >> 24) % 100u) / 100.f), s));
				pie_Draw3DShape(shapes[biome][(h >> 12) % VARIANTS], 0, 0, tint, 0, 0, modelMatrix, viewMatrix);
			}
		}
	}
}
}
