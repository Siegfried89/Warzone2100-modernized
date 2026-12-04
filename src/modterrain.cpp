// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Gelaende verformen (Krater, Schuetzenloecher, tiefe Graeben, Zuschaufeln) - siehe modterrain.h
//
// 16.11. 18:24 (Wunsch): Krater nur 1 Kachel gross, mit Kratertextur, zurueck in den Originalzustand, sobald zugeschuettet; Graeben tiefer;
// harte Kante pro Kachel statt weicher Mulde. Umsetzung: statt Eckpunkte abzusenken, bekommt jede betroffene KACHEL eine Absenkung
// ("Sink"). Die Hoehe einer Stelle = Gelaende minus Absenkung, die an den Kachelraendern nur auf einem schmalen Streifen (SINK_EDGE
// Einheiten je Seite) uebergeht - fast senkrechte Waende. Die Originalhoehen werden nie veraendert; nur die Kacheltextur wird
// fuer Krater getauscht und beim Zuschuetten wiederhergestellt.
// 17.11. (Wunsch): "ganz hart ein 1-Feld-Krater", nur so tief wie ein Schuetzenloch, verbrannte Kratertextur schwarz / schwarzbraun im Wechsel (Zusatzkacheln, mf/crater.txt). Im Klassik-Netz
// ohne Unterteilung senkt der Krater nur den Mittelpunkt SEINES Feldes ab (Trichter) - die Nachbarfelder bleiben eben.
// 01.12. 19:32 (Wunsch "Krater sollen ab sofort wieder komplett befahrbar sein. Sie sperren das komplette Gelaende zu"): Krater sperren
// keine Fahrzeuge mehr (vorher ab 8 Tiefe fuer Raeder, Ketten, Halbketten und Luftkissen unbefahrbar).
#include "lib/framework/frame.h"
#include "lib/framework/vector.h"
#include "lib/framework/fixedpoint.h"
#include "lib/framework/trig.h"
#include "lib/framework/file.h"

#include <physfs.h>
#include <cstdio>
#include <cstdint>
#include <string>

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <map>
#include <vector>

#include "modterrain.h"
#include "modcraterdecal.h"
#include "modroad.h"
#include "modclock.h"
#include "modbiome.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"

#include "modgroundfire.h"
#include "modlayer.h"
#include "modlayermap.h"
#include "map.h"
#include "terrain.h"
#include "droid.h"
#include "droiddef.h"
#include "effects.h"
#include "display3d.h"
#include "projectile.h"
#include "statsdef.h"
#include "stats.h"
#include "structure.h"
#include "mapgrid.h"
#include "lib/gamelib/gtime.h"
#include "game_world.h"

namespace modterrain
{
namespace
{
constexpr int SINK_EDGE = 14;          // Uebergangsbreite je Kachelseite (Weltmasseinheiten; Kachel = 128) -> fast senkrechte Kante
constexpr int MAX_CRATER_SINK = 64;    // tiefer werden Krater auch bei vielen Treffern nicht
constexpr int COVER_DEPTH = 10;        // ab dieser Tiefe gibt die Mulde Deckung
constexpr int CRATER_DEPTH = 26;       // (17.11.) ein Krater = ein Schuetzenloch tief

struct Cell
{
	int16_t dyn = 0;            // Krater / Schuetzenloch (zuschuettbar)
	int16_t fixed = 0;          // tiefer Graben (Bauwerk) - verschwindet mit dem Bauwerk
	uint16_t origTexture = 0;   // Kacheltextur vor dem Krater
	bool texSwapped = false;
	bool origDecal = false;
	uint32_t born = 0;          // (18.11.) Entstehungszeit des Kraters (Einblenden des Kraterflecks)
	int8_t offX = 0, offY = 0;  // (20:50) Fleck/Wulst in der Kachel zur Einschlagstelle hin verschoben (nur Anzeige, im Spielstand)
	bool hasOff = false;        // false: aeltere Krater ohne gespeicherten Versatz (Versatz dann aus der Lage)
	int depth() const { return std::max<int>(dyn, fixed); }
};

std::unordered_map<uint64_t, Cell> s_cells;

// MOD (24.11.): Graben-Absenkungen als Rinnen/Becken (siehe TrenchSink in modterrain.h)
std::vector<TrenchSink> s_trench;
int s_trenchLayer = -1;
std::unordered_map<uint64_t, std::vector<uint16_t>> s_trenchTiles;   // Feld -> Graben, deren Feld (128 x 128) es beruehrt
constexpr int TRENCH_HALF = DIST_TILE / 2;   // halbe Feldbreite (Original-Kachel, auch im Feinraster)
constexpr int TRENCH_RIM = 22;               // halbe Breite der Rinne in voller Tiefe (Graben 40 breit)
constexpr int PIT_RIM = 40;                  // Becken der Grube (lichte Weite 76)
constexpr int RAMP_LEN = 30;                 // Anstieg zur Feldkante, wo kein absenkender Nachbar ist

/// Anteil der vollen Tiefe (0..1024) im Abstand perp von der Rinnenmitte: bis rim voll, bis zur Feldkante linear auf 0
int rimShareI(int perp, int rim)
{
	if (perp <= rim) { return 1024; }
	if (perp >= TRENCH_HALF) { return 0; }
	return (TRENCH_HALF - perp) * 1024 / (TRENCH_HALF - rim);
}
float rimShareF(float perp, float rim)
{
	if (perp <= rim) { return 1.f; }
	if (perp >= static_cast<float>(TRENCH_HALF)) { return 0.f; }
	return (static_cast<float>(TRENCH_HALF) - perp) / (static_cast<float>(TRENCH_HALF) - rim);
}

const int ARM_DX[4] = {0, 1, 0, -1};
const int ARM_DY[4] = {-1, 0, 1, 0};

/// Anteil (0..1024) eines Grabens am Weltpunkt (ganzzahlig, deterministisch)
int trenchShareI(const TrenchSink &t, int px, int py)
{
	const int dx = px - t.x, dy = py - t.y;
	if (std::abs(dx) > TRENCH_HALF || std::abs(dy) > TRENCH_HALF) { return 0; }
	const int rim = t.pit ? PIT_RIM : TRENCH_RIM;
	int best = rimShareI(t.pit ? std::max(std::abs(dx), std::abs(dy)) : iHypot(dx, dy), rim);
	for (int k = 0; k < 4; ++k)
	{
		if ((t.arms & (1 << k)) == 0) { continue; }
		const int along = dx * ARM_DX[k] + dy * ARM_DY[k];
		if (along <= 0) { continue; }
		const int perp = std::abs(dx * ARM_DY[k] - dy * ARM_DX[k]);
		int v = rimShareI(perp, TRENCH_RIM);
		if ((t.ramps & (1 << k)) != 0) { v = v * std::clamp(TRENCH_HALF - along, 0, RAMP_LEN) / RAMP_LEN; }
		best = std::max(best, v);
	}
	return best;
}
float trenchShareF(const TrenchSink &t, float px, float py)
{
	const float dx = px - static_cast<float>(t.x), dy = py - static_cast<float>(t.y);
	const float H = static_cast<float>(TRENCH_HALF);
	if (std::fabs(dx) > H || std::fabs(dy) > H) { return 0.f; }
	const float rim = static_cast<float>(t.pit ? PIT_RIM : TRENCH_RIM);
	float best = rimShareF(t.pit ? std::max(std::fabs(dx), std::fabs(dy)) : std::sqrt(dx * dx + dy * dy), rim);
	for (int k = 0; k < 4; ++k)
	{
		if ((t.arms & (1 << k)) == 0) { continue; }
		const float along = dx * static_cast<float>(ARM_DX[k]) + dy * static_cast<float>(ARM_DY[k]);
		if (along <= 0.f) { continue; }
		const float perp = std::fabs(dx * static_cast<float>(ARM_DY[k]) - dy * static_cast<float>(ARM_DX[k]));
		float v = rimShareF(perp, static_cast<float>(TRENCH_RIM));
		if ((t.ramps & (1 << k)) != 0) { v *= std::clamp((H - along) / static_cast<float>(RAMP_LEN), 0.f, 1.f); }
		best = std::max(best, v);
	}
	return best;
}

const std::vector<uint16_t> *trenchesAt(int layer, int tileX, int tileY)
{
	if (s_trench.empty() || layer != s_trenchLayer) { return nullptr; }
	const auto it = s_trenchTiles.find((static_cast<uint64_t>(static_cast<uint32_t>(tileX)) << 32) | static_cast<uint32_t>(tileY));
	return it == s_trenchTiles.end() ? nullptr : &it->second;
}

/// Standhoehe (Spiellogik): in der Rinne die Sohle, zum Rand hin flacher
int trenchStandI(int layer, int px, int py)
{
	const std::vector<uint16_t> *l = trenchesAt(layer, px >> TILE_SHIFT, py >> TILE_SHIFT);
	if (l == nullptr) { return 0; }
	int best = 0;
	for (uint16_t i : *l)
	{
		const TrenchSink &t = s_trench[i];
		const int sh = trenchShareI(t, px, py);
		if (sh > 0) { best = std::max(best, std::min(t.floor, (t.vis * sh + 512) / 1024)); }
	}
	return best;
}
float trenchDepthF(int layer, float px, float py, bool stand)
{
	const std::vector<uint16_t> *l = trenchesAt(layer, static_cast<int>(std::floor(px / TILE_UNITS)), static_cast<int>(std::floor(py / TILE_UNITS)));
	if (l == nullptr) { return 0.f; }
	float best = 0.f;
	for (uint16_t i : *l)
	{
		const TrenchSink &t = s_trench[i];
		const float sh = trenchShareF(t, px, py);
		if (sh <= 0.f) { continue; }
		const float d = static_cast<float>(t.vis) * sh;
		best = std::max(best, stand ? std::min(static_cast<float>(t.floor), d) : d);
	}
	return best;
}
int trenchVisI(int layer, int px, int py)
{
	const std::vector<uint16_t> *l = trenchesAt(layer, px >> TILE_SHIFT, py >> TILE_SHIFT);
	if (l == nullptr) { return 0; }
	int best = 0;
	for (uint16_t i : *l) { best = std::max(best, (s_trench[i].vis * trenchShareI(s_trench[i], px, py) + 512) / 1024); }
	return best;
}

int layerTag()
{
	return modlayermap::worldsExist() ? modlayermap::resident().index() : static_cast<int>(modlayer::SURFACE);
}

uint64_t keyOf(int layer, int x, int y)
{
	return (static_cast<uint64_t>(layer) << 48) | (static_cast<uint64_t>(static_cast<uint32_t>(x) & 0xffffff) << 24) | static_cast<uint64_t>(static_cast<uint32_t>(y) & 0xffffff);
}


int cellDyn(int layer, int x, int y);
int cellFixed(int layer, int x, int y);
int visFixed(int fixed);

int cellDepth(int layer, int x, int y)
{
	const auto it = s_cells.find(keyOf(layer, x, y));
	return it == s_cells.end() ? 0 : it->second.depth();
}

int cellDyn(int layer, int x, int y)
{
	const auto it = s_cells.find(keyOf(layer, x, y));
	return it == s_cells.end() ? 0 : std::max<int>(0, it->second.dyn);
}

int cellFixed(int layer, int x, int y)
{
	const auto it = s_cells.find(keyOf(layer, x, y));
	return it == s_cells.end() ? 0 : std::max<int>(0, it->second.fixed);
}

/// (17.11. 14:14) Gelaendenetz unter tiefen Stellungen: tiefer als die Sohle des Modells (Faktor 5/2), damit das grobe Netz nirgends
/// durch den Grabenboden stoesst; Spiellogik und Standhoehe der Einheiten bleiben bei der Sohlentiefe (fixed)
int visFixed(int fixed)
{
	return fixed * 5 / 2;
}

int cellVisDepth(int layer, int x, int y)
{
	const auto it = s_cells.find(keyOf(layer, x, y));
	return it == s_cells.end() ? 0 : std::max<int>({0, it->second.dyn, visFixed(it->second.fixed)});
}

bool tileOk(const WorldMapState &m, int x, int y)
{
	if (x < 2 || y < 2 || x >= m.width - 2 || y >= m.height - 2)
	{
		return false;
	}
	const MAPTILE *t = &m.tiles[x + y * m.width];
	if (TileHasStructure(t) || TileHasFeature(t))
	{
		return false;
	}
	const uint8_t tt = terrainType(t);
	return tt != TER_WATER && tt != TER_CLIFFFACE;
}

void dirtyAround(int x, int y)
{
	for (int dy = -1; dy <= 1; ++dy)
	{
		for (int dx = -1; dx <= 1; ++dx)
		{
			if (tileOnMap(gameWorld.map, x + dx, y + dy))
			{
				markTileDirty(x + dx, y + dy);
				// (30.11.) die Hoehe (map_Height mit Absenkung) aendert sich: die Sichtabdeckung der Einheiten in der Naehe neu
				// berechnen lassen (sonst sahen sie weiter mit der alten Augenhoehe - Abdeckungs-Pruefung des Mod-Tests)
				mapNoteHeightChange(gameWorld.map, x + dx, y + dy);
			}
		}
	}
}

/// Kachel-Textur aus aelteren Spielstaenden zurueck (frueher bekamen Krater eine eigene Kratertextur - gibt es seit 04.12. nicht mehr)
void restoreTexture(Cell &c, int x, int y)
{
	if (!c.texSwapped) { return; }
	MAPTILE *t = mapTile(gameWorld.map, x, y);
	t->texture = c.origTexture;
	if (c.origDecal) { SET_TILE_DECAL(t); } else { CLEAR_TILE_DECAL(t); }
	c.texSwapped = false;
}

/// Kachel loeschen, wenn nichts mehr abgesenkt ist (Textur zurueck)
void tidy(uint64_t k, int x, int y)
{
	const auto it = s_cells.find(k);
	if (it == s_cells.end()) { return; }
	if (it->second.dyn <= 0) { restoreTexture(it->second, x, y); }
	if (it->second.dyn <= 0 && it->second.fixed <= 0) { s_cells.erase(it); }
}

} // namespace

const char *craterSetSuffix()
{
	if (currentMapTileset == MAP_TILESET::URBAN) { return "_urban"; }
	if (currentMapTileset == MAP_TILESET::ROCKIES) { return "_rockies"; }
	if (modbiome::chosen() == modbiome::Biome::Gruen) { return "_green"; }
	return "";
}

namespace
{
void dust(int wx, int wy, int size)
{
	if (!clipXY(wx, wy))
	{
		return;
	}
	Vector3i pos(wx, map_Height(gameWorld.map, wx, wy) + 12, wy);
	// (18.11. 13:04 "etwas weniger Rauch, damit man es auch sehen kann") kleine Staubwolke ueber der Kachelmitte - verdeckt das kurze
	// Einblenden des Kraterflecks; dazu fliegt Erde senkrecht nach oben und faellt zurueck
	// (Wunsch 01.12. 20:50 "mehr schwarzen Russ und Rauch und ueberall kleine und kleinste Partikel"): Wolke an der Einschlagstelle,
	// etwas mehr Rauch (einer davon hoch steigend), dazu viele Russ- und Erdkruemel (schwarz und braun, Erde nach Biom)
	const int n = 2 + size;
	const int cxw = wx, cyw = wy;
	for (int i = 0; i < n; i++)
	{
		Vector3i p(cxw, pos.y, cyw);
		p.x += ((i * 53) % 41 - 20) * size / 2;
		p.z += ((i * 37) % 39 - 19) * size / 2;
		p.y += (i % 2) * 8;
		addEffect(&p, EFFECT_SMOKE, i == 0 ? SMOKE_TYPE_DRIFTING_HIGH : SMOKE_TYPE_DRIFTING, false, nullptr, 0, gameTime);
	}
	static iIMDBaseShape *s_clod = nullptr, *s_specks[2] = { nullptr, nullptr };
	static unsigned s_clodTried = 0;   // MOD (18.11.): Modell-Generation (Neuladen zwischen Spielen)
	static const char *s_speckSet = nullptr;
	const char *set = craterSetSuffix();
	if (modelCacheStale(s_clodTried) || s_speckSet != set)
	{
		s_speckSet = set;
		s_clod = modelGet("moddirtclod.pie");
		for (int k = 0; k < 2; ++k)
		{
			const std::string base = k == 0 ? "moddirtspeck" : "moddirtspeck2";
			s_specks[k] = modelGet(WzString::fromUtf8(base + set + ".pie"));
			if (s_specks[k] == nullptr && set[0] != '\0') { s_specks[k] = modelGet(WzString::fromUtf8(base + ".pie")); }
		}
	}
	for (int k = 0; k < 2; ++k)
	{
		if (s_specks[k] == nullptr || s_specks[k]->displayModel() == nullptr) { continue; }
		const int cnt = (k == 0 ? 14 : 10) + size * 8;
		for (int i = 0; i < cnt; ++i)
		{
			Vector3i p(cxw + rand() % 31 - 15, pos.y - 6, cyw + rand() % 31 - 15);
			Vector3f vel(static_cast<float>(rand() % 160 - 80), static_cast<float>(240 + rand() % 360 + size * 40), static_cast<float>(rand() % 160 - 80));
			addEffect(&p, EFFECT_GRAVITON, GRAVITON_TYPE_DIRT, true, s_specks[k]->displayModel(), 0, graphicsTime, nullptr, &vel);
		}
	}
	if (s_clod != nullptr && s_clod->displayModel() != nullptr)
	{
		const int clods = 5 + size * 4;
		for (int i = 0; i < clods; ++i)
		{
			Vector3i p(cxw + rand() % 21 - 10, pos.y - 4, cyw + rand() % 21 - 10);
			Vector3f vel(static_cast<float>(rand() % 90 - 45), static_cast<float>(420 + rand() % 260 + size * 60), static_cast<float>(rand() % 90 - 45));
			addEffect(&p, EFFECT_GRAVITON, GRAVITON_TYPE_DIRT, true, s_clod->displayModel(), 0, graphicsTime, nullptr, &vel);
		}
	}
}

bool isLegged(const DROID *d)
{
	if (d == nullptr)
	{
		return false;
	}
	const PROPULSION_STATS *p = d->getPropulsionStats();
	return p != nullptr && p->propulsionType == PROPULSION_TYPE_LEGGED;
}

/// Anteil (in 1/(2E)) der Strecke [c-E, c+E] in der Kachel lo..lo+TILE_UNITS (ganzzahlig)
inline int overlapI(int c, int lo)
{
	const int a = std::max(c - SINK_EDGE, lo), b = std::min(c + SINK_EDGE, lo + TILE_UNITS);
	return std::max(0, b - a);
}
inline float overlapF(float c, float lo)
{
	const float e = static_cast<float>(SINK_EDGE);
	const float a = std::max(c - e, lo), b = std::min(c + e, lo + static_cast<float>(TILE_UNITS));
	return std::max(0.f, b - a);
}
} // namespace

int sinkAt(const WorldMapState &mapState, int worldX, int worldY)
{
	if ((s_cells.empty() && s_trench.empty()) || &mapState != &gameWorld.map)
	{
		return 0;
	}
	const int layer = layerTag();
	const int trench = trenchStandI(layer, worldX, worldY);   // (24.11.) Graben-Rinne: Sohle
	const int tx = worldX >> TILE_SHIFT, ty = worldY >> TILE_SHIFT;
	int sum = 0;
	for (int dy = -1; dy <= 1; ++dy)
	{
		const int wy = overlapI(worldY, (ty + dy) << TILE_SHIFT);
		if (wy == 0) { continue; }
		for (int dx = -1; dx <= 1; ++dx)
		{
			const int wx = overlapI(worldX, (tx + dx) << TILE_SHIFT);
			if (wx == 0) { continue; }
			const int d = cellDepth(layer, tx + dx, ty + dy);
			if (d != 0) { sum += d * wx * wy; }
		}
	}
	constexpr int norm = 4 * SINK_EDGE * SINK_EDGE;
	return std::max(trench, (sum + norm / 2) / norm);
}

namespace
{
float sinkWeighted(float worldX, float worldY, bool visual)
{
	const int layer = layerTag();
	const int tx = static_cast<int>(std::floor(worldX / TILE_UNITS)), ty = static_cast<int>(std::floor(worldY / TILE_UNITS));
	float sum = 0.f;
	for (int dy = -1; dy <= 1; ++dy)
	{
		const float wy = overlapF(worldY, static_cast<float>((ty + dy) * TILE_UNITS));
		if (wy <= 0.f) { continue; }
		for (int dx = -1; dx <= 1; ++dx)
		{
			const float wx = overlapF(worldX, static_cast<float>((tx + dx) * TILE_UNITS));
			if (wx <= 0.f) { continue; }
			const int d = visual ? cellVisDepth(layer, tx + dx, ty + dy) : cellDepth(layer, tx + dx, ty + dy);
			if (d != 0) { sum += static_cast<float>(d) * wx * wy; }
		}
	}
	return std::max(trenchDepthF(layer, worldX, worldY, !visual), sum / static_cast<float>(4 * SINK_EDGE * SINK_EDGE));
}
} // namespace

float sinkAtF(const WorldMapState &mapState, float worldX, float worldY)
{
	if ((s_cells.empty() && s_trench.empty()) || &mapState != &gameWorld.map)
	{
		return 0.f;
	}
	return sinkWeighted(worldX, worldY, true);
}

float sinkStandF(const WorldMapState &mapState, float worldX, float worldY)
{
	if ((s_cells.empty() && s_trench.empty()) || &mapState != &gameWorld.map)
	{
		return 0.f;
	}
	// (Wunsch 26.11. "Infanterie in Kratern ... sinkt durch den Boden"): das Gelaendenetz (Unterteilung 2-4 je Feld) zeigt einen Krater als
	// Gerade zwischen seinen Netzpunkten - die Standhoehe folgte aber der exakten, fast senkrechten Kraterkante und lag am Kraterrand bis zu
	// einem Drittel der Kratertiefe UNTER dem sichtbaren Boden. In reinen Krater-Mulden (kein Graben, keine Stellung) steht die Einheit
	// jetzt genau auf dem gezeichneten Netz (gleiche Netzpunkte, bilinear).
	const int sub = getTerrainMeshSubdivision();
	if (sub > 1)
	{
		const int layer = layerTag();
		const int tx = static_cast<int>(std::floor(worldX / TILE_UNITS)), ty = static_cast<int>(std::floor(worldY / TILE_UNITS));
		bool crater = false, fixedNear = false;
		for (int dy = -1; dy <= 1 && !fixedNear; ++dy)
		{
			for (int dx = -1; dx <= 1; ++dx)
			{
				if (cellFixed(layer, tx + dx, ty + dy) > 0) { fixedNear = true; break; }
				if (cellDyn(layer, tx + dx, ty + dy) > 0) { crater = true; }
			}
		}
		if (crater && !fixedNear && trenchDepthF(layer, worldX, worldY, false) <= 0.f)
		{
			const float step = static_cast<float>(TILE_UNITS) / static_cast<float>(sub);
			const float gx = std::floor(worldX / step) * step, gy = std::floor(worldY / step) * step;
			const float fx = (worldX - gx) / step, fy = (worldY - gy) / step;
			const float s00 = sinkWeighted(gx, gy, true), s10 = sinkWeighted(gx + step, gy, true);
			const float s01 = sinkWeighted(gx, gy + step, true), s11 = sinkWeighted(gx + step, gy + step, true);
			return (s00 * (1.f - fx) + s10 * fx) * (1.f - fy) + (s01 * (1.f - fx) + s11 * fx) * fy;
		}
	}
	return sinkWeighted(worldX, worldY, false);
}

namespace
{
/// (Wunsch 23.11. 04:23 "Man kann oft unter die Krater schauen. Kann das Terrain nicht eher wie die Krater geformt nach unten gehen? Und
/// in derselben Groesse?") Feinraster (Zweig viertel): ein Krater belegt 2 x 2 Feinfelder. Statt vier kleiner Trichter (je Feinfeld der
/// Mittelpunkt) senkt er den gemeinsamen Mittel-Eckpunkt um die volle Tiefe und die vier Feld-Mittelpunkte um die halbe: genau die
/// Trichterform des Kraterflecks ueber 128 x 128 (wie ein Krater im Klassik-Netz). Liegt die Ecke zwischen vier Kraterfeldern, ist sie
/// Mulde - so verbinden sich mehrere Einschlaege zu einer groesseren Mulde.
int craterCorner(int layer, int x, int y)
{
	constexpr int NB = DIST_TILE / TILE_UNITS;
	if (NB <= 1) { return 0; }
	int m = INT32_MAX;
	const int tx[4] = {x - 1, x, x - 1, x}, ty[4] = {y - 1, y - 1, y, y};
	for (int k = 0; k < 4; ++k)
	{
		const int d = cellDyn(layer, tx[k], ty[k]);
		if (d <= 0) { return 0; }
		m = std::min(m, d);
	}
	return m;
}

int cornerTotal(int layer, int x, int y)
{
	const int fixedPart = visFixed(std::max({cellFixed(layer, x - 1, y - 1), cellFixed(layer, x, y - 1), cellFixed(layer, x - 1, y), cellFixed(layer, x, y)}));
	return std::max(fixedPart, craterCorner(layer, x, y));
}
} // namespace

int sinkAtCorner(const WorldMapState &mapState, int x, int y)
{
	if ((s_cells.empty() && s_trench.empty()) || &mapState != &gameWorld.map)
	{
		return 0;
	}
	// (17.11.) tiefe Graeben (Bauwerke) senken die Ecken; Krater/Schuetzenloecher den Feldmittelpunkt (centerSink) - (23.11.) im
	// Feinraster zusaetzlich den gemeinsamen Mittel-Eckpunkt eines 2 x 2-Kraters
	const int layer = layerTag();
	return std::max(cornerTotal(layer, x, y), trenchVisI(layer, world_coord(x), world_coord(y)));   // (24.11.) Graben-Rinne
}

Vector2i craterCenter(int tileX, int tileY)
{
	const Vector2i mid(world_coord(tileX) + TILE_UNITS / 2, world_coord(tileY) + TILE_UNITS / 2);
	constexpr int NB = DIST_TILE / TILE_UNITS;
	if (NB <= 1) { return mid; }
	// Feinraster: ein Krater belegt 2 x 2 Feinfelder, seine Mitte ist die gemeinsame Ecke
	const int layer = layerTag();
	for (int cy = tileY; cy <= tileY + 1; ++cy)
	{
		for (int cx = tileX; cx <= tileX + 1; ++cx)
		{
			if (craterCorner(layer, cx, cy) > 0) { return Vector2i(world_coord(cx), world_coord(cy)); }
		}
	}
	return mid;
}

int centerSink(const WorldMapState &mapState, int x, int y)
{
	if ((s_cells.empty() && s_trench.empty()) || &mapState != &gameWorld.map)
	{
		return 0;
	}
	const int layer = layerTag();
	const int d = cellDyn(layer, x, y), f = visFixed(cellFixed(layer, x, y));
	constexpr int NB = DIST_TILE / TILE_UNITS;
	if (NB > 1 && d > 0)
	{
		const int c0 = craterCorner(layer, x, y), c1 = craterCorner(layer, x + 1, y), c2 = craterCorner(layer, x, y + 1), c3 = craterCorner(layer, x + 1, y + 1);
		if (c0 + c1 + c2 + c3 > 0)
		{
			// Mittelpunkt = Mittel der (abgesenkten) Ecken minus diese Zusatz-Absenkung: Ziel halbe Tiefe (Trichterflanke) bzw. so tief
			// wie die Ecken, wenn mehrere Krater ineinander liegen
			const int avg = (cornerTotal(layer, x, y) + cornerTotal(layer, x + 1, y) + cornerTotal(layer, x, y + 1) + cornerTotal(layer, x + 1, y + 1) + 2) / 4;
			const int want = std::max(avg, d / 2);
			return std::max(0, want - avg);
		}
	}
	// (24.11.) Graben-Rinne/Becken: Mittelpunkt so tief wie die Rinne dort, abzueglich der schon abgesenkten Ecken
	const int tr = trenchVisI(layer, world_coord(x) + TILE_UNITS / 2, world_coord(y) + TILE_UNITS / 2);
	if (tr > 0)
	{
		const int avg = (sinkAtCorner(mapState, x, y) + sinkAtCorner(mapState, x + 1, y) + sinkAtCorner(mapState, x, y + 1) + sinkAtCorner(mapState, x + 1, y + 1) + 2) / 4;
		return std::max({0, std::max(d, tr) - avg, d > f ? d - f : 0});
	}
	return d > f ? d - f : 0;   // die Ecken sind um die Grabentiefe schon abgesenkt
}

void onProjectileImpact(const PROJECTILE *psProj)
{
	if (psProj == nullptr || psProj->psWStats == nullptr)
	{
		return;
	}
	// nur Treffer auf freien Boden (Fehlschuss, Bodenziel); Treffer auf Einheiten und Bauwerke graben nicht
	if (psProj->psDest != nullptr && !modgroundfire::isMarker(psProj->psDest))
	{
		return;
	}
	const WEAPON_STATS *ws = psProj->psWStats;
	const unsigned dmg = ws->upgrade[psProj->player].damage;
	const unsigned rad = ws->upgrade[psProj->player].radius;
	int size = 0;
	switch (ws->weaponSubClass)
	{
	case WSC_CANNON:
		if (dmg < 20) { return; }
		size = (dmg >= 70 || rad >= 192) ? 3 : (dmg >= 35 || rad >= 96) ? 2 : 1;
		break;
	case WSC_MORTARS:
		if (dmg < 12) { return; }
		size = (dmg >= 70 || rad >= 192) ? 3 : 2;
		break;
	case WSC_HOWITZERS:
	case WSC_BOMB:
		size = 3;
		break;
	default:
		return;
	}
	if (size == 1)
	{
		// leichte Kanonen graben nur jeden dritten Schuss (deterministisch aus Ort und Zeit)
		const unsigned h = static_cast<unsigned>((psProj->pos.x >> 7) * 31 + (psProj->pos.y >> 7) * 17) + gameTime / 97;
		if (h % 3 != 0)
		{
			return;
		}
	}
	// Staubwolke, darunter blendet der Krater ein (kein sichtbares "Aufploppen"). (Wunsch 04.12.) Krater nur noch als Bodenbild im Stil
	// der Mars-Krater (modcraterdecal) - das Gelaende bleibt unveraendert
	dust(psProj->pos.x, psProj->pos.y, size);
	modcraterdecal::add(psProj->pos.x, psProj->pos.y, size, rad);
}

int craterSpeedPercent(const DROID *psDroid)
{
	if (s_cells.empty() || psDroid == nullptr) { return 100; }
	const int d = cellDyn(layerTag(), map_coord(psDroid->pos.x), map_coord(psDroid->pos.y));
	if (d <= 0) { return 100; }
	const PROPULSION_STATS *ps = psDroid->getPropulsionStats();
	if (ps == nullptr) { return 100; }
	int pct = 100;
	switch (ps->propulsionType)
	{
	case PROPULSION_TYPE_WHEELED: pct = 45; break;        // Raeder: stark gebremst
	case PROPULSION_TYPE_HALF_TRACKED: pct = 70; break;
	case PROPULSION_TYPE_HOVER: pct = 65; break;
	case PROPULSION_TYPE_TRACKED: pct = 90; break;        // Ketten: kaum
	case PROPULSION_TYPE_LEGGED: pct = 85; break;         // Infanterie klettert durch
	default: return 100;                                   // Flieger, Propeller usw.
	}
	// tiefere Krater bremsen mehr, flache (verblassende) weniger
	const int deep = std::clamp(d * 100 / CRATER_DEPTH, 30, 140);
	return std::clamp(100 - (100 - pct) * deep / 100, 25, 100);
}

int depthAtTile(int tileX, int tileY)
{
	if (s_cells.empty())
	{
		return 0;
	}
	return cellDepth(layerTag(), tileX, tileY);
}

bool tileGivesCover(int tileX, int tileY)
{
	return depthAtTile(tileX, tileY) >= COVER_DEPTH;
}

bool droidInCover(const DROID *psDroid)
{
	if (s_cells.empty() || !isLegged(psDroid))
	{
		return false;
	}
	return tileGivesCover(map_coord(psDroid->pos.x), map_coord(psDroid->pos.y));
}

int fillTile(int tileX, int tileY, int amount)
{
	if (s_cells.empty() || amount <= 0)
	{
		return 0;
	}
	const uint64_t k = keyOf(layerTag(), tileX, tileY);
	const auto it = s_cells.find(k);
	if (it == s_cells.end() || it->second.dyn <= 0)
	{
		return depthAtTile(tileX, tileY);
	}
	// Zuschuetten geht schneller als das Graben dauerte: je Aufruf mindestens 2 Einheiten
	int left = it->second.dyn - std::max(2, amount * 2);
	if (left <= 6) { left = 0; }   // Rest sofort eben (die Bagger suchen erst ab 6 Tiefe) -> Originalzustand
	it->second.dyn = static_cast<int16_t>(left);
	dirtyAround(tileX, tileY);
	tidy(k, tileX, tileY);   // ganz zu -> Originaltextur zurueck
	return depthAtTile(tileX, tileY);
}

int craterDepthAt(int tileX, int tileY)
{
	if (s_cells.empty()) { return 0; }
	return cellDyn(layerTag(), tileX, tileY);
}

bool findDent(const Vector2i &worldCenter, int radiusTiles, int minDepth, Vector2i &outTile)
{
	if (s_cells.empty())
	{
		return false;
	}
	const int layer = layerTag();
	const int cx = map_coord(worldCenter.x), cy = map_coord(worldCenter.y);
	int best = minDepth - 1;
	for (int ty = cy - radiusTiles; ty <= cy + radiusTiles; ty++)
	{
		for (int tx = cx - radiusTiles; tx <= cx + radiusTiles; tx++)
		{
			const auto it = s_cells.find(keyOf(layer, tx, ty));
			if (it == s_cells.end()) { continue; }
			const int d = it->second.dyn;   // nur Krater/Loecher, keine Graben-Bauwerke
			if (d > best)
			{
				best = d;
				outTile = Vector2i(tx, ty);
			}
		}
	}
	return best >= minDepth;
}

bool dig(int tileX, int tileY, int depth, int bermHeight, unsigned dirAngle)
{
	(void)bermHeight; (void)dirAngle;   // 16.11.: kein Erdwall mehr - harte Kante, das Loch ist einfach tiefer
	WorldMapState &m = gameWorld.map;
	if (!tileOk(m, tileX, tileY))
	{
		return false;
	}
	Cell &c = s_cells[keyOf(layerTag(), tileX, tileY)];
	const int want = std::clamp(depth * 2, 0, MAX_CRATER_SINK);   // Schuetzenloch: doppelt so tief wie frueher
	if (c.dyn >= want)
	{
		return false;
	}
	c.dyn = static_cast<int16_t>(want);
	dirtyAround(tileX, tileY);
	return true;
}

void craterDecals(std::vector<CraterDecal> &out)
{
	out.clear();
	if (s_cells.empty()) { return; }
	const uint64_t layer = static_cast<uint64_t>(layerTag());
	for (const auto &kv : s_cells)
	{
		if ((kv.first >> 48) != layer || kv.second.dyn <= 0) { continue; }
		const int x = static_cast<int>((kv.first >> 24) & 0xffffff), y = static_cast<int>(kv.first & 0xffffff);
		constexpr int NB = DIST_TILE / TILE_UNITS;   // Feinraster: ein Krater = NB x NB Felder
		if (NB > 1 && (cellDyn(static_cast<int>(layer), x - 1, y) > 0 || cellDyn(static_cast<int>(layer), x, y - 1) > 0)) { continue; }
		const unsigned h = static_cast<unsigned>(x) * 2654435761u ^ static_cast<unsigned>(y) * 40503u;
		CraterDecal d;
		d.tileX = x; d.tileY = y;
		// (Wunsch 01.12. 20:46 "Krater sollen nicht immer in der Mitte des Tiles spawnen"): Fleck und Wulst je Krater etwas versetzt
		// (bis 14 Einheiten - so weit passen sie noch auf die Mulde; der Wulst ist unten tief genug eingegraben)
		const int ox = kv.second.hasOff ? kv.second.offX : static_cast<int>((h >> 4) % 29u) - 14;
		const int oy = kv.second.hasOff ? kv.second.offY : static_cast<int>((h >> 13) % 29u) - 14;
		d.worldX = world_coord(x) + NB * TILE_UNITS / 2 + ox;
		d.worldY = world_coord(y) + NB * TILE_UNITS / 2 + oy;
		d.depth = static_cast<float>(kv.second.dyn) / static_cast<float>(CRATER_DEPTH);
		d.rotDeg = static_cast<int>(h % 360u);
		d.scale = 0.88f + 0.2f * static_cast<float>((h >> 9) % 100u) / 100.f;
		// (18.11.) nicht aufploppen, aber auch nicht langsam: in 0,2 s unter der Staubwolke einblenden
		const uint32_t age = kv.second.born != 0 && graphicsTime >= kv.second.born ? graphicsTime - kv.second.born : 100000u;
		d.alpha = std::clamp(static_cast<float>(age) / 200.f, 0.f, 1.f);
		if (kv.second.dyn < CRATER_DEPTH) { d.alpha *= std::clamp(static_cast<float>(kv.second.dyn) / static_cast<float>(CRATER_DEPTH), 0.25f, 1.f); }   // verblassend
		out.push_back(d);
	}
}

void setTrenchSinks(std::vector<TrenchSink> list)
{
	const int layer = layerTag();
	auto same = [](const TrenchSink &a, const TrenchSink &b) {
		return a.x == b.x && a.y == b.y && a.floor == b.floor && a.vis == b.vis && a.arms == b.arms && a.ramps == b.ramps && a.pit == b.pit;
	};
	std::sort(list.begin(), list.end(), [](const TrenchSink &a, const TrenchSink &b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
	if (layer == s_trenchLayer && list.size() == s_trench.size() && std::equal(list.begin(), list.end(), s_trench.begin(), same)) { return; }
	// geaenderte Felder neu zeichnen (alte und neue Lage)
	auto touch = [](const TrenchSink &t) {
		const int x0 = (t.x - TRENCH_HALF) >> TILE_SHIFT, y0 = (t.y - TRENCH_HALF) >> TILE_SHIFT;
		const int x1 = (t.x + TRENCH_HALF) >> TILE_SHIFT, y1 = (t.y + TRENCH_HALF) >> TILE_SHIFT;
		for (int ty = y0; ty <= y1; ++ty) { for (int tx = x0; tx <= x1; ++tx) { if (tileOnMap(gameWorld.map, tx, ty)) { dirtyAround(tx, ty); } } }
	};
	if (layer == s_trenchLayer)
	{
		// nur die Unterschiede (beide Listen sortiert)
		size_t i = 0, j = 0;
		auto before = [](const TrenchSink &a, const TrenchSink &b) { return a.y != b.y ? a.y < b.y : a.x < b.x; };
		while (i < s_trench.size() || j < list.size())
		{
			if (j >= list.size() || (i < s_trench.size() && before(s_trench[i], list[j]))) { touch(s_trench[i++]); }
			else if (i >= s_trench.size() || before(list[j], s_trench[i])) { touch(list[j++]); }
			else { if (!same(s_trench[i], list[j])) { touch(s_trench[i]); touch(list[j]); } ++i; ++j; }
		}
	}
	else
	{
		for (const TrenchSink &t : s_trench) { touch(t); }
		for (const TrenchSink &t : list) { touch(t); }
	}
	s_trench.swap(list);
	s_trenchLayer = layer;
	s_trenchTiles.clear();
	for (size_t n = 0; n < s_trench.size() && n < 65535; ++n)
	{
		const TrenchSink &t = s_trench[n];
		const int x0 = (t.x - TRENCH_HALF) >> TILE_SHIFT, y0 = (t.y - TRENCH_HALF) >> TILE_SHIFT;
		const int x1 = (t.x + TRENCH_HALF) >> TILE_SHIFT, y1 = (t.y + TRENCH_HALF) >> TILE_SHIFT;
		for (int ty = y0; ty <= y1; ++ty)
		{
			for (int tx = x0; tx <= x1; ++tx)
			{
				s_trenchTiles[(static_cast<uint64_t>(static_cast<uint32_t>(tx)) << 32) | static_cast<uint32_t>(ty)].push_back(static_cast<uint16_t>(n));
			}
		}
	}
}

void reset()
{
	s_trench.clear();
	s_trenchTiles.clear();
	s_trenchLayer = -1;
	s_cells.clear();
	modcraterdecal::reset();
}

void saveState(std::vector<int> &out)
{
	out.clear();
	const int surface = static_cast<int>(modlayer::SURFACE);
	std::vector<std::pair<uint64_t, Cell>> list;
	for (const auto &kv : s_cells)
	{
		if (static_cast<int>(kv.first >> 48) != surface || kv.second.dyn <= 0) { continue; }
		list.emplace_back(kv.first, kv.second);
	}
	std::sort(list.begin(), list.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	for (const auto &e : list)
	{
		out.push_back(static_cast<int>((e.first >> 24) & 0xffffff));
		out.push_back(static_cast<int>(e.first & 0xffffff));
		out.push_back(e.second.dyn);
		out.push_back(e.second.origTexture);
		out.push_back(e.second.texSwapped ? 1 : 0);
		out.push_back(e.second.origDecal ? 1 : 0);
	}
}

void loadState(const std::vector<int> &in)
{
	const int surface = static_cast<int>(modlayer::SURFACE);
	for (size_t i = 0; i + 6 <= in.size(); i += 6)
	{
		const int x = in[i], y = in[i + 1];
		if (!tileOnMap(gameWorld.map, x, y)) { continue; }
		Cell &c = s_cells[keyOf(surface, x, y)];
		c.dyn = static_cast<int16_t>(std::clamp(in[i + 2], 0, static_cast<int>(MAX_CRATER_SINK)));
		c.origTexture = static_cast<uint16_t>(in[i + 3]);
		c.texSwapped = in[i + 4] != 0;
		c.origDecal = in[i + 5] != 0;
		restoreTexture(c, x, y);   // (18.11.) alte ganze Krater-Kacheln zurueck
		dirtyAround(x, y);
	}
}

void saveFull(std::vector<int64_t> &out)
{
	modcraterdecal::saveFull(out);   // (04.12.) Mars-Krater (Bodenbilder), Marken 30-33
	const int surface = static_cast<int>(modlayer::SURFACE);
	std::vector<std::pair<uint64_t, uint32_t>> born;
	for (const auto &kv : s_cells)
	{
		if (static_cast<int>(kv.first >> 48) != surface || kv.second.dyn <= 0 || kv.second.born == 0) { continue; }
		born.emplace_back(kv.first, kv.second.born);
	}
	std::sort(born.begin(), born.end());
	for (const auto &b : born)
	{
		const int64_t x = static_cast<int64_t>((b.first >> 24) & 0xffffff), y = static_cast<int64_t>(b.first & 0xffffff);
		out.push_back(10); out.push_back(x * 65536 + y); out.push_back(b.second);
	}
	// (20:50) Versatz der Krater in ihrer Kachel
	std::vector<std::pair<uint64_t, int64_t>> offs;
	for (const auto &kv : s_cells)
	{
		if (static_cast<int>(kv.first >> 48) != surface || kv.second.dyn <= 0 || !kv.second.hasOff) { continue; }
		offs.emplace_back(kv.first, (static_cast<int64_t>(kv.second.offX) + 128) * 256 + (static_cast<int64_t>(kv.second.offY) + 128));
	}
	std::sort(offs.begin(), offs.end());
	for (const auto &o : offs)
	{
		const int64_t x = static_cast<int64_t>((o.first >> 24) & 0xffffff), y = static_cast<int64_t>(o.first & 0xffffff);
		out.push_back(11); out.push_back(x * 65536 + y); out.push_back(o.second);
	}
}

void loadFull(const std::vector<int64_t> &in)
{
	modcraterdecal::loadFull(in);   // (04.12.) Marken 30-33; alte Marken 20-23 (noch nicht eingesunkene 3D-Krater) gibt es nicht mehr
	const int surface = static_cast<int>(modlayer::SURFACE);
	for (size_t i = 0; i + 3 <= in.size(); i += 3)
	{
		const int64_t tag = in[i], id = in[i + 1], v = in[i + 2];
		if (tag >= 20 && tag <= 23) { continue; }
		else if (tag == 10 && id >= 0)
		{
			const int x = static_cast<int>(id / 65536), y = static_cast<int>(id % 65536);
			const auto it = s_cells.find(keyOf(surface, x, y));
			if (it != s_cells.end()) { it->second.born = static_cast<uint32_t>(std::max<int64_t>(0, v)); }
		}
		else if (tag == 11 && id >= 0)
		{
			const int x = static_cast<int>(id / 65536), y = static_cast<int>(id % 65536);
			const auto it = s_cells.find(keyOf(surface, x, y));
			if (it != s_cells.end())
			{
				it->second.offX = static_cast<int8_t>(std::clamp<int64_t>(v / 256 - 128, -14, 14));
				it->second.offY = static_cast<int8_t>(std::clamp<int64_t>(v % 256 - 128, -14, 14));
				it->second.hasOff = true;
			}
		}
	}
}
} // namespace modterrain
