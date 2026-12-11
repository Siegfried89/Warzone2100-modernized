// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Eigene Karte je Ebene, siehe modlayermap.h

#include "modlayermap.h"
#include "modweather.h"   // (20:44) Nacht im Orbit
#include "lib/framework/modtime.h"
#include "modcombot.h"

#include "lib/framework/frame.h"
#include "lib/framework/vector.h"
#include "lib/ivis_opengl/pielighting.h"

#include "lib/framework/file.h"
#include "texture.h"
#include "advvis.h"
#include "ai.h"
#include "game_world.h"
#include "lighting.h"
#include "map.h"
#include "multiplay.h"
#include "radar.h"
#include "terrain.h"
#include "structure.h"
#include "component.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/piepalette.h"
#include "modspacemap.h"
#include "feature.h"
#include "featuredef.h"
#include "lib/framework/wzconfig.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <sstream>
#include <sstream>

int modTileUndergroundRank(int tileNo);   // map.cpp (30.11.)

namespace modlayermap
{

namespace
{

constexpr int NL = modlayer::MAX_LAYERS;
using modlayer::Kind;

/// Was zu einer Karte gehoert und beim Umschalten den Platz wechselt. Breite/Hoehe sind in allen Ebenen gleich.
struct Slot
{
	std::unique_ptr<MAPTILE[]> tiles;
	std::array<std::unique_ptr<uint8_t[]>, AUX_MAX> blockMap;
	std::array<std::unique_ptr<uint8_t[]>, MAX_PLAYERS + AUX_MAX> auxMap;
	WorldScrollLimits scroll;
};

Slot s_slot[NL];            // Zwischenspeicher; der Eintrag der aktiven Ebene ist leer
bool s_have[NL] = {};       // (03.12.) Ebene gibt es in dieser Partie (erzeugt); HOME immer
Layer s_resident = modlayer::HOME;
Layer s_view = modlayer::HOME;
bool s_built = false;
bool s_failed = false;      // Erzeugen nicht moeglich (z.B. keine Felswand-Kachel im Tileset): nicht jedes Mal neu versuchen
bool s_parked = false;      // Gefahrenkarten-Thread angehalten (solange die Oberflaeche nicht aktiv ist)
bool s_dirtyView = false;   // Gelaende der angezeigten Ebene neu aufbauen
// MOD (Nutzer 03.12. "Die Ladezeit zwischen den Ebenen muss ... instant gehen"): jede Ebene behaelt ihren aufgebauten Gelaende-Zustand
TerrainRenderStatePtr s_terrain[NL];
bool s_stale[NL] = {};                               // Karte der Ebene wurde umgebaut, waehrend sie nicht angezeigt war: neu aufbauen
std::vector<std::pair<int, int>> s_pendingDirty[NL]; // einzelne geaenderte Felder einer nicht angezeigten Ebene (beim Einsetzen nachholen)
constexpr size_t MAX_PENDING_DIRTY = 4096;
// (Nutzer 03.12. "so ressourcensparend wie moeglich ... nur auf das konzentrieren was gerade sichtbar ist"): aufgehobene Gelaende-Zustaende
// (Grafikspeicher) nur fuer die zuletzt gezeigten Ebenen; die Karten selbst (Kacheln, Sperrkarten) bleiben fuer die Spielschleife immer da
constexpr int MAX_CACHED_TERRAIN = 4;
uint32_t s_terrainUse[NL] = {};
uint32_t s_useClock = 0;
int s_scopeDepth = 0;
int s_w = 0;
int s_h = 0;
std::string s_mapName;
uint32_t s_seed = 0;
bool s_deferRefresh = false;   // beim Start mehrere Kammern nacheinander freilegen, Karte erst am Ende neu berechnen
bool s_pendingRefresh = false;
bool s_homesDone = false;

// ---------------------------------------------------------------------------------------------------------------------
// Karten hin- und herschieben
// ---------------------------------------------------------------------------------------------------------------------

void takeFromWorld(Slot &dst)
{
	WorldMapState &m = gameWorld.map;
	dst.tiles = std::move(m.tiles);
	for (size_t i = 0; i < dst.blockMap.size(); ++i) { dst.blockMap[i] = std::move(m.blockMap[i]); }
	for (size_t i = 0; i < dst.auxMap.size(); ++i) { dst.auxMap[i] = std::move(m.auxMap[i]); }
	dst.scroll = m.scroll;
}

void putIntoWorld(Slot &src)
{
	WorldMapState &m = gameWorld.map;
	m.tiles = std::move(src.tiles);
	for (size_t i = 0; i < src.blockMap.size(); ++i) { m.blockMap[i] = std::move(src.blockMap[i]); }
	for (size_t i = 0; i < src.auxMap.size(); ++i) { m.auxMap[i] = std::move(src.auxMap[i]); }
	m.scroll = src.scroll;
}

void rebuildDisplay()
{
	s_dirtyView = false;
	if (gameWorld.map.tiles == nullptr) { return; }
	getCurrentLightmapData().reset(static_cast<size_t>(gameWorld.map.width), static_cast<size_t>(gameWorld.map.height));
	if (!initTerrain(gameWorld.map))
	{
		debug(LOG_ERROR, "modlayermap: Gelaende der Ebene %d konnte nicht aufgebaut werden", s_resident.index());
	}
}

/// Gelaende der angezeigten Ebene einsetzen: der aufgehobene Zustand, sonst neu aufbauen
void showView()
{
	const int v = s_view.index();
	if (s_terrain[v] && !s_stale[v] && !s_dirtyView)
	{
		getCurrentLightmapData().reset(static_cast<size_t>(gameWorld.map.width), static_cast<size_t>(gameWorld.map.height));
		if (terrainPutState(std::move(s_terrain[v]), gameWorld.map))
		{
			std::vector<std::pair<int, int>> pend;
			pend.swap(s_pendingDirty[v]);
			for (const auto &t : pend) { markTileDirty(t.first, t.second); }
			return;
		}
	}
	s_terrain[v].reset();
	s_stale[v] = false;
	s_pendingDirty[v].clear();
	rebuildDisplay();
}

/// Karte einer Ebene wurde umgebaut (Untergrund: Kammern, Bohrungen)
void markLayerDirty(Layer l)
{
	if (l == s_view) { s_dirtyView = true; }
	else { s_stale[l.index()] = true; s_pendingDirty[l.index()].clear(); }
}

// ---------------------------------------------------------------------------------------------------------------------
// Zufall (nur Ganzzahlen, damit alle Rechner exakt dasselbe erzeugen)
// ---------------------------------------------------------------------------------------------------------------------

struct Rng
{
	uint32_t s;
	explicit Rng(uint32_t seed) : s(seed ? seed : 0x9E3779B9u) { next(); next(); }
	uint32_t next()
	{
		s ^= s << 13;
		s ^= s >> 17;
		s ^= s << 5;
		return s;
	}
	int range(int n) { return n <= 1 ? 0 : static_cast<int>(next() % static_cast<uint32_t>(n)); }
};

uint32_t hashStr(const std::string &str)
{
	uint32_t h = 2166136261u;
	for (const char c : str) { h ^= static_cast<uint8_t>(c); h *= 16777619u; }
	return h;
}

uint32_t hash2(int x, int y, uint32_t salt)
{
	uint32_t h = salt * 747796405u + 2891336453u;
	h ^= static_cast<uint32_t>(x) * 0x27D4EB2Du;
	h = (h << 13) | (h >> 19);
	h ^= static_cast<uint32_t>(y) * 0x165667B1u;
	h *= 0x85EBCA6Bu;
	h ^= h >> 15;
	h *= 0xC2B2AE35u;
	h ^= h >> 13;
	return h;
}

// ---------------------------------------------------------------------------------------------------------------------
// Kacheln aussuchen (Fels = Felswand-Kachel, blockiert; Boden = brauner Boden)
// ---------------------------------------------------------------------------------------------------------------------

struct Palette
{
	std::vector<uint16_t> floor;
	std::vector<uint16_t> rock;
	std::vector<uint8_t> floorRotates;   ///< je Bodenkachel aus den Mod-Daten: zufaellig gedreht/gespiegelt verlegen (gleichmaessige Koernung)
	int gridN = 0;                       ///< > 0: Boden ist ein grosses Bild aus gridN x gridN Kacheln ab gridBase (verlegt nach Feldposition)
	uint16_t gridBase = 0;
	int rockGridN = 0;                   ///< dasselbe fuer die Felswaende (Mod-Daten "wand raster N K")
	uint16_t rockGridBase = 0;
	uint16_t water = 0xFFFF;             ///< (11.12.) Wasserkachel des Kachelsatzes (Untergrund-Seen)
};

/// (Wunsch 30.11. "der Boden sollte ebener sein, wie in MF - versuch mal die Untergrund-Bodentextur von MF", 20:50 "es gibt verschiedene
/// Untergrund-Bodentexturen"): die Mod-Daten nennen in texpages/modunderground.txt je Kartensatz die Bodenkacheln des Untergrunds
/// (Zusatzkacheln ab 256). Aufbau: ein Wort waehlt den Kartensatz (arizona, urban, rockies, * = alle), danach Kachelnummern;
/// Endung "r" = die Kachel darf gedreht und gespiegelt werden (gerichtete Muster ohne "r"). "#" bis Zeilenende = Anmerkung.
/// (Wunsch 30.11. 23:11 "in MF wiederholt sich das Muster ueberhaupt nicht"): "raster N K" = der Boden ist ein grosses kachelbares Bild,
/// zerlegt in N x N Kacheln ab Nummer K (Zeile fuer Zeile); jedes Feld bekommt die Kachel seiner Position - so wiederholt sich das
/// Muster erst nach N Feldern. (Wunsch 30.11. 23:41 "die Waende auch so wie in MF"): texpages/modundergroundwand.txt im selben
/// Aufbau nennt die Felswaende (nur Zusatzkacheln, die texpages/modislandfels.txt als Fels nennt).
struct UndergroundTiles
{
	std::vector<uint16_t> ids;
	std::vector<uint8_t> rot;
	int gridN = 0, gridBase = 0;
};

static bool readUndergroundTiles(const char *file, bool wall, UndergroundTiles &out)
{
	if (!PHYSFS_exists(file)) { return false; }
	char *buf = nullptr;
	UDWORD size = 0;
	if (!loadFile(file, &buf, &size) || buf == nullptr) { return false; }
	const std::string txt(buf, size);
	free(buf);
	const char *want = (currentMapTileset == MAP_TILESET::URBAN) ? "urban" : ((currentMapTileset == MAP_TILESET::ROCKIES) ? "rockies" : "arizona");
	auto usable = [wall](int id) {
		return id > static_cast<int>(MOD_TILE_VOID) && id < static_cast<int>(MOD_TILE_VOID) + modExtTileCount && id <= TILE_NUMMASK
			&& (!wall || modExtCliff[id - MOD_TILE_VOID] != 0);
	};
	std::string section = "*";
	int gridWant = 0;   // wie viele Zahlen nach "raster" noch erwartet werden (negativ: "raster" eines anderen Kartensatzes)
	size_t pos = 0;
	while (pos < txt.size())
	{
		while (pos < txt.size() && isspace(static_cast<unsigned char>(txt[pos]))) { ++pos; }
		if (pos >= txt.size()) { break; }
		if (txt[pos] == '#')
		{
			while (pos < txt.size() && txt[pos] != '\n') { ++pos; }
			continue;
		}
		size_t end = pos;
		while (end < txt.size() && !isspace(static_cast<unsigned char>(txt[end]))) { ++end; }
		const std::string tok = txt.substr(pos, end - pos);
		pos = end;
		if (tok == "raster") { gridWant = (section == "*" || section == want) ? 2 : -2; continue; }
		if (!isdigit(static_cast<unsigned char>(tok[0]))) { section = tok; gridWant = 0; continue; }
		if (gridWant < 0) { ++gridWant; continue; }
		if (section != "*" && section != want) { continue; }
		if (gridWant == 2) { out.gridN = atoi(tok.c_str()); gridWant = 1; continue; }
		if (gridWant == 1)
		{
			out.gridBase = atoi(tok.c_str()); gridWant = 0;
			bool ok = out.gridN >= 1 && out.gridN <= 16;
			for (int k = out.gridBase; ok && k < out.gridBase + out.gridN * out.gridN; ++k) { ok = usable(k); }
			if (!ok)
			{
				debug(LOG_ERROR, "modlayermap: %s: Raster %d ab %d passt nicht zu den Zusatzkacheln (%d%s)", file, out.gridN, out.gridBase, modExtTileCount, wall ? ", als Fels markiert?" : "");
				out.gridN = 0;
			}
			continue;
		}
		const int id = atoi(tok.c_str());
		if (usable(id))
		{
			out.ids.push_back(static_cast<uint16_t>(id));
			out.rot.push_back(tok.back() == 'r' ? 1 : 0);
		}
		else
		{
			debug(LOG_ERROR, "modlayermap: %s: Kachel %d gibt es nicht%s (Zusatzkacheln %d)", file, id, wall ? " oder ist nicht als Fels markiert" : "", modExtTileCount);
		}
	}
	return out.gridN > 0 || !out.ids.empty();
}

/// (Wunsch 01.12. "Waende GENAU wie in MF") Kachelbereiche der Untergrund-Raster (Boden, Wand) des zuletzt gelesenen Kartensatzes:
/// ein durchgehendes MF-Bild - der Gelaende-Aufbau gibt ihnen untereinander keine Kachel-Uebergaenge (terrain.cpp)
static std::pair<unsigned, unsigned> s_rasterRange[2] = {{0u, 0u}, {0u, 0u}};

static bool modUndergroundFloor(Palette &p)
{
	s_rasterRange[0] = s_rasterRange[1] = {0u, 0u};
	UndergroundTiles wall;
	if (readUndergroundTiles("texpages/modundergroundwand.txt", true, wall))
	{
		if (wall.gridN > 0)
		{
			p.rockGridN = wall.gridN; p.rockGridBase = static_cast<uint16_t>(wall.gridBase); p.rock.assign(1, p.rockGridBase);
			s_rasterRange[1] = {static_cast<unsigned>(wall.gridBase), static_cast<unsigned>(wall.gridBase + wall.gridN * wall.gridN)};
		}
		else { p.rock = wall.ids; }
	}
	UndergroundTiles floor;
	if (!readUndergroundTiles("texpages/modunderground.txt", false, floor)) { return false; }
	if (floor.gridN > 0)
	{
		p.gridN = floor.gridN;
		p.gridBase = static_cast<uint16_t>(floor.gridBase);
		s_rasterRange[0] = {static_cast<unsigned>(floor.gridBase), static_cast<unsigned>(floor.gridBase + floor.gridN * floor.gridN)};
		p.floor.assign(1, p.gridBase);
		p.floorRotates.assign(1, 0);
		return true;
	}
	p.floor = std::move(floor.ids);
	p.floorRotates = std::move(floor.rot);
	return true;
}

/// Felswand-Kachel fuer ein Feld: Raster nach Position oder zufaellig aus der Liste
static uint16_t rockTexture(const Palette &pal, int x, int y, uint32_t hv)
{
	if (pal.rockGridN > 0)
	{
		const int n = pal.rockGridN;
		return static_cast<uint16_t>(pal.rockGridBase + (((y % n) + n) % n) * n + ((x % n) + n) % n);
	}
	return pal.rock[(hv >> 16) % pal.rock.size()];
}

/// Bodenkachel fuer ein Feld (x/y = Feld, hv = Feld-Zufallswert); Raster-Boden nach Position, Mod-Boden mit "r" zufaellig gedreht und gespiegelt
static uint16_t floorTexture(const Palette &pal, int x, int y, uint32_t hv)
{
	if (pal.gridN > 0)
	{
		const int n = pal.gridN;
		return static_cast<uint16_t>(pal.gridBase + (((y % n) + n) % n) * n + ((x % n) + n) % n);
	}
	const size_t k = (hv >> 16) % pal.floor.size();
	const uint16_t id = pal.floor[k];
	if (k >= pal.floorRotates.size() || !pal.floorRotates[k]) { return id; }
	const uint16_t rotBits = static_cast<uint16_t>(((hv >> 4) & 3u) << TILE_ROTSHIFT);
	const uint16_t flip = (hv & 0x100u) ? TILE_XFLIP : 0;
	return static_cast<uint16_t>(id | rotBits | flip);
}

bool pickPalette(Palette &p)
{
	const int maxId = std::min<int>(MAX_TILE_TEXTURES, 0x200);
	for (int id = 0; id < maxId; ++id)
	{
		if (terrainTypes[id] == TER_CLIFFFACE) { p.rock.push_back(static_cast<uint16_t>(id)); }
		if (terrainTypes[id] == TER_WATER && p.water == 0xFFFF) { p.water = static_cast<uint16_t>(id); }
	}
	modExtCliff[MOD_TILE_LAVA - MOD_TILE_VOID] = 1;   // (11.12.) Lava sperrt wie Fels (auch Hover)
	if (modUndergroundFloor(p))
	{
		return !p.rock.empty();
	}
	// (Wunsch 30.11. "im Untergrund gibt es anscheinend Strassen, Stromkabel und Beton - da sollte aber keine Zivilisation sein"): vorher
	// kamen ueber die Bodenart "gebackene Erde" auch Strassen-, Beton- und Mod-Betonkacheln (ab 78) in die Hoehlen. Jetzt nur ausgesuchte
	// natuerliche Kacheln je Kartensatz (rissige Erde, Geroell, steiniger Boden - kein Gras, keine Bueschel, kein Pflaster).
	auto usable = [](int id) { return id >= 0 && id < static_cast<int>(MOD_TILE_VOID) && terrainTypes[id] != TER_CLIFFFACE && terrainTypes[id] != TER_WATER && terrainTypes[id] != TER_ROAD; };
	std::vector<int> wanted;
	switch (currentMapTileset)
	{
	case MAP_TILESET::ARIZONA: wanted = { 5, 6, 7, 8, 36, 44, 76 }; break;    // rissige braune Erde, roter Boden ohne Bueschel
	case MAP_TILESET::URBAN:   wanted = { 22, 33, 34, 60, 72, 73 }; break;     // braune Steine, Geroell
	case MAP_TILESET::ROCKIES: wanted = { 4, 5, 6, 7, 53 }; break;            // steiniger grauer Boden, braune Erde
	default: break;
	}
	for (const int id : wanted) { if (usable(id)) { p.floor.push_back(static_cast<uint16_t>(id)); } }
	if (p.floor.empty())
	{
		// anderer Kartensatz: Kacheln mit natuerlichem Boden an allen vier Ecken (Erde vor Sand)
		std::vector<uint16_t> sand;
		for (int id = 0; id < static_cast<int>(MOD_TILE_VOID); ++id)
		{
			if (!usable(id)) { continue; }
			const int r = modTileUndergroundRank(id);
			if (r == 2) { p.floor.push_back(static_cast<uint16_t>(id)); }
			else if (r == 1) { sand.push_back(static_cast<uint16_t>(id)); }
		}
		if (p.floor.empty()) { p.floor = std::move(sand); }
	}
	if (p.floor.empty() || p.rock.empty())
	{
		// Notloesung: Kacheln, die die Oberflaechenkarte selbst verwendet
		const WorldMapState &m = gameWorld.map;
		const size_t n = static_cast<size_t>(m.width) * static_cast<size_t>(m.height);
		for (size_t i = 0; i < n; i += 7)
		{
			const MAPTILE &t = m.tiles[i];
			const uint16_t id = static_cast<uint16_t>(TileNumber_tile(t.texture));
			const unsigned ty = terrainType(&t);
			if (ty == TER_CLIFFFACE) { if (std::find(p.rock.begin(), p.rock.end(), id) == p.rock.end()) { p.rock.push_back(id); } }
			else if (ty != TER_WATER) { if (std::find(p.floor.begin(), p.floor.end(), id) == p.floor.end()) { p.floor.push_back(id); } }
		}
	}
	return !p.floor.empty() && !p.rock.empty();
}

// ---------------------------------------------------------------------------------------------------------------------
// Erzeugen
// ---------------------------------------------------------------------------------------------------------------------

struct Pt { int x; int y; };

struct Grid
{
	int W;
	int H;
	std::vector<uint8_t> cells;
	std::vector<int16_t> tid;   // nur Orbit mit MF-Inseln: Nummer der Inselkachel je Feld (-1 = Leere); leer = nicht benutzt
	Grid(int w, int h) : W(w), H(h), cells(static_cast<size_t>(w) * static_cast<size_t>(h), 0) {}
	bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < W && y < H; }
	bool at(int x, int y) const { return inside(x, y) && cells[static_cast<size_t>(x) + static_cast<size_t>(y) * W] != 0; }
	void set(int x, int y) { if (inside(x, y)) { cells[static_cast<size_t>(x) + static_cast<size_t>(y) * W] = 1; } }
	void clear(int x, int y) { if (inside(x, y)) { cells[static_cast<size_t>(x) + static_cast<size_t>(y) * W] = 0; } }
};

constexpr int MARGIN = 3;

/// Hoehe eines Eckpunkts im Untergrund. (Wunsch 30.11. "Der Boden sollte ebener sein (wie in MF)"): Boden ganz eben, Fels als
/// gleichmaessige Decke mit nur wenig Schwankung (vorher Boden 0..23 und Fels 330..439 - spitze Zacken)
/// (Wunsch 30.11. 20:51 "die Waende im Untergrund wie in MF weniger hoch machen, dafuer sofort oben schwarz ausblenden"): Fels nur noch
/// gut eine Feldhoehe (vorher 340..363), die Felsdecke bekommt kein Licht (shadeUnderground)
int32_t undergroundHeight(bool low, uint32_t hv)
{
	// (Wunsch 04.12. "Waende im Untergrund jetzt zu niedrig, wieder doppelt so hoch"): 300..311 (vorher 150..161, davor 340..363)
	return low ? 8 : static_cast<int32_t>(300u + (hv >> 8) % 12u);
}

/// Untergrund-Licht wie in MF: Eckpunkte oben auf dem Fels bekommen kein Licht (die Wand laeuft vom beleuchteten Boden nach oben ins
/// Schwarze, die Felsdecke ist schwarz). (Wunsch 30.11. 23:41 "echtes Punktlicht um Einheiten"): der Boden selbst ist dunkel - hell
/// wird er nur um Einheiten und Gebaeude (display3d emitUndergroundLights). Nur die Anzeige (Lichtkarte, Radar).
static void shadeUnderground(WorldMapState &m, int x1, int y1, int x2, int y2)
{
	x1 = std::max(0, x1); y1 = std::max(0, y1);
	x2 = std::min<int>(m.width, x2); y2 = std::min<int>(m.height, y2);
	for (int y = y1; y < y2; ++y)
	{
		for (int x = x1; x < x2; ++x)
		{
			MAPTILE *t = mapTile(m, x, y);
			// (10.12.) die Felsdecke ist nur im Radar dunkel (illumination); im Bild blenden die Gelaende-Shader die Wand nach ihrer Hoehe
			// ins Schwarze (modugFade) - mit gezackter Grenze statt der kachelgeraden Lichtkarte
			constexpr float f = 0.8f;   // Grundhelligkeit des Bodens fern jeder Lampe (MF-Bild: ~75 % der Helligkeit an der Einheit)
			t->illumination = t->height > 64 ? 8 : static_cast<uint8_t>(std::min(255.f, t->illumination * f));
			t->ambientOcclusion = static_cast<uint8_t>(std::clamp(t->ambientOcclusion * f, 1.f, 254.f));   // die Gelaende-Lichtkarte nutzt diesen Wert
		}
	}
}


// ---------------------------------------------------------------------------------------------------------------------
// Originale MF-Inseln (mf/islands.txt, Texturen texpages/modisland-*/): Form + Kachelnummer je Feld
// ---------------------------------------------------------------------------------------------------------------------

struct IslandShape
{
	int w = 0;
	int h = 0;
	std::vector<int16_t> t;   // w*h, -1 = Leere
	bool preferred = true;    // (16.11. 21:00) graue/blaue MF-Plattform, kompakt, ohne Loecher (mf/islandpref.txt)
	// (16.11. 22:58) echtes MF-Asteroiden-Modell unter der Insel (mf/islandmodels.txt): Modell, Drehung (x90 Grad), Massstab,
	// Lage des Modell-Ursprungs in Feldern relativ zur linken oberen Ecke der Form
	std::string model;
	int rot = 0;
	float scale = 1.f;
	float ox = 0.f;
	float oy = 0.f;
};

std::vector<IslandModel> s_islandModels[modlayer::MAX_PLANETS];   // je Planet (Orbit-Inseln)

const std::vector<IslandShape> &islandLibrary()
{
	static std::vector<IslandShape> lib;
	static bool tried = false;
	if (tried) { return lib; }
	tried = true;
	char *buf = nullptr;
	UDWORD size = 0;
	if (!loadFile("mf/islands.txt", &buf, &size, false) || buf == nullptr) { return lib; }
	const char *p = buf;
	const char *end = buf + size;
	auto readInt = [&](int &v) -> bool {
		while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) { ++p; }
		if (p >= end) { return false; }
		char *e = nullptr;
		const long x = strtol(p, &e, 10);
		if (e == p) { return false; }
		v = static_cast<int>(x);
		p = e;
		return true;
	};
	int n = 0;
	if (readInt(n) && n > 0 && n < 5000)
	{
		for (int i = 0; i < n; ++i)
		{
			IslandShape s;
			if (!readInt(s.w) || !readInt(s.h) || s.w <= 0 || s.h <= 0 || s.w > 512 || s.h > 512) { lib.clear(); break; }
			s.t.resize(static_cast<size_t>(s.w) * static_cast<size_t>(s.h));
			bool ok = true;
			for (size_t k = 0; k < s.t.size() && ok; ++k)
			{
				int v = 0;
				ok = readInt(v);
				s.t[k] = static_cast<int16_t>(v);
			}
			if (!ok) { lib.clear(); break; }
			lib.push_back(std::move(s));
		}
	}
	free(buf);
	// MOD (16.11. 22:58): MF-Asteroiden-Modelle je Form (eine Zeile je Form: Modell Drehung Massstab ox oy; "-" = keins)
	char *mbuf = nullptr;
	UDWORD msize = 0;
	if (!lib.empty() && loadFile("mf/islandmodels.txt", &mbuf, &msize, false) && mbuf != nullptr)
	{
		std::string all(mbuf, msize);
		free(mbuf);
		size_t k = 0, pos = 0;
		while (pos < all.size() && k < lib.size())
		{
			size_t eol = all.find('\n', pos);
			if (eol == std::string::npos) { eol = all.size(); }
			const std::string line = all.substr(pos, eol - pos);
			pos = eol + 1;
			if (line.empty() || line[0] == '#') { continue; }
			char name[128] = {};
			int rot = 0;
			float sc = 1.f, ox = 0.f, oy = 0.f;
			if (sscanf(line.c_str(), "%127s %d %f %f %f", name, &rot, &sc, &ox, &oy) == 5 && std::string(name) != "-")
			{
				lib[k].model = name; lib[k].rot = rot; lib[k].scale = sc; lib[k].ox = ox; lib[k].oy = oy;
			}
			++k;
		}
	}
	// MOD (Wunsch 16.11. 20:56, MF-Bilder): bevorzugt die Inseln, die wie in MF aussehen (graue/blaue Plattformen statt Erdbrocken)
	char *pbuf = nullptr;
	UDWORD psize = 0;
	if (!lib.empty() && loadFile("mf/islandpref.txt", &pbuf, &psize, false) && pbuf != nullptr)
	{
		size_t k = 0;
		for (UDWORD i = 0; i < psize && k < lib.size(); ++i)
		{
			if (pbuf[i] == '0' || pbuf[i] == '1') { lib[k++].preferred = (pbuf[i] == '1'); }
		}
		free(pbuf);
	}
	return lib;
}

// Setzt zufaellig ausgewaehlte Original-Inseln auf die Karte (ohne Ueberlappung, mit Abstand). false = Bibliothek fehlt/passt nicht.
bool genOrbitGridMF(Grid &g, Rng &r, int planet)
{
	const std::vector<IslandShape> &lib = islandLibrary();
	if (lib.empty() || modExtTileCount < 2) { return false; }
	const int W = g.W, H = g.H;
	const int maxW = W - 2 * MARGIN - 2, maxH = H - 2 * MARGIN - 2;
	const long mapArea = static_cast<long>(W) * H;
	std::vector<int> fit;
	for (int pass = 0; pass < 2 && fit.size() < 4; ++pass)
	{
		fit.clear();
		for (size_t i = 0; i < lib.size(); ++i)
		{
			if (pass == 0 && !lib[i].preferred) { continue; }   // erst nur die MF-Plattformen; reicht das nicht, alle
			if (lib[i].w <= maxW && lib[i].h <= maxH && static_cast<long>(lib[i].w) * lib[i].h * 4 <= mapArea * 3) { fit.push_back(static_cast<int>(i)); }
		}
	}
	if (fit.empty()) { return false; }
	g.tid.assign(static_cast<size_t>(W) * static_cast<size_t>(H), -1);
	std::vector<uint8_t> occ(static_cast<size_t>(W) * static_cast<size_t>(H), 0);
	// (Wunsch 18.11. 01:14) "viel weniger Inseln - im niedrigen einstelligen Bereich": 3 bis 5 Inseln, bevorzugt die grossen Formen
	const int wantedCount = 3 + r.range(3);
	std::stable_sort(fit.begin(), fit.end(), [&](int a, int b) { return lib[static_cast<size_t>(a)].w * lib[static_cast<size_t>(a)].h > lib[static_cast<size_t>(b)].w * lib[static_cast<size_t>(b)].h; });
	const int bigPool = std::max(1, static_cast<int>(fit.size()) / 3);   // aus dem groessten Drittel waehlen
	int count = 0;
	// (Wunsch 18.11. 12:51 "Orbit-Inseln sind sehr eng zusammen und sollten weit voneinander entfernt sein"): je Insel viele
	// moegliche Plaetze pruefen und den nehmen, der am weitesten von den schon gesetzten Inseln weg ist (mindestens 6 Felder Luft)
	struct Rect { int x0, y0, x1, y1; };
	std::vector<Rect> placed;
	auto gapTo = [&](int x0, int y0, int w, int h) {
		int best = INT32_MAX;
		for (const Rect &q : placed)
		{
			const int dx = std::max({0, q.x0 - (x0 + w), x0 - q.x1});
			const int dy = std::max({0, q.y0 - (y0 + h), y0 - q.y1});
			best = std::min(best, static_cast<int>(std::lround(std::hypot(static_cast<double>(dx), static_cast<double>(dy)))));
		}
		return best;
	};
	for (int tries = 0; tries < 600 && count < wantedCount; ++tries)
	{
		const IslandShape &s = lib[static_cast<size_t>(fit[static_cast<size_t>(r.range(tries < 300 ? bigPool : static_cast<int>(fit.size())))])];
		int x0 = -1, y0 = -1, bestGap = -1;
		for (int c = 0; c < 120; ++c)
		{
			const int cx = MARGIN + 1 + r.range(std::max(1, maxW - s.w + 1));
			const int cy = MARGIN + 1 + r.range(std::max(1, maxH - s.h + 1));
			const int gap = gapTo(cx, cy, s.w, s.h);
			if (gap > bestGap) { bestGap = gap; x0 = cx; y0 = cy; }
		}
		if (x0 < 0 || bestGap < 6) { continue; }
		placed.push_back({x0, y0, x0 + s.w, y0 + s.h});
		if (!s.model.empty())
		{
			IslandModel m;
			m.model = s.model;
			m.rot = s.rot;
			m.scale = s.scale;
			m.worldX = static_cast<int>((static_cast<float>(x0) + s.ox) * static_cast<float>(TILE_UNITS * TILE_SPLIT));   // (Kachel-Viertelung: Inselraster in Original-Kacheln)
			m.worldY = static_cast<int>((static_cast<float>(y0) + s.oy) * static_cast<float>(TILE_UNITS * TILE_SPLIT));
			s_islandModels[planet].push_back(m);
		}
		for (int y = 0; y < s.h; ++y)
		{
			for (int x = 0; x < s.w; ++x)
			{
				occ[static_cast<size_t>(x0 + x) + static_cast<size_t>(y0 + y) * W] = 1;
				const int16_t v = s.t[static_cast<size_t>(x) + static_cast<size_t>(y) * s.w];
				if (v < 0) { continue; }
				g.set(x0 + x, y0 + y);
				g.tid[static_cast<size_t>(x0 + x) + static_cast<size_t>(y0 + y) * W] = v;
			}
		}
		++count;
	}
	return count > 0;
}

void genOrbitGrid(Grid &g, Rng &r, int planet)
{
	s_islandModels[planet].clear();
	if (!genOrbitGridMF(g, r, planet))
	{
		// ohne die MF-Asteroiden-Daten (mf/islands.txt) gibt es keine Inseln - der Orbit ist dann nur Leere
		debug(LOG_ERROR, "modlayermap: MF-Asteroiden fehlen (Bibliothek %d Formen, Zusatzkacheln %d) - Orbit ohne Inseln", static_cast<int>(islandLibrary().size()), modExtTileCount);
		g.tid.assign(static_cast<size_t>(g.W) * static_cast<size_t>(g.H), -1);
	}
	else
	{
		debug(LOG_INFO, "modlayermap: MF-Inseln verwendet (Bibliothek %d Formen, Zusatzkacheln %d)", static_cast<int>(islandLibrary().size()), modExtTileCount);
	}
}

// Kacheln fuer die Ebene fuellen
/// (11.12.) Tiefe des Seegrunds an einem Eckpunkt
int32_t lakeBed(uint32_t hv)
{
	return -58 - static_cast<int32_t>((hv >> 12) % 26u);
}
/// Fluessigkeit an einem Eckpunkt: alle vier angrenzenden Felder offen und dieselbe Fluessigkeit
Liquid liquidCorner(int planet, const Grid &g, int cx, int cy)
{
	const Liquid a = g.at(cx, cy) ? liquidAt(planet, cx, cy) : LIQ_NONE;
	if (a == LIQ_NONE) { return LIQ_NONE; }
	for (const auto &o : { std::pair<int, int>{-1, 0}, {0, -1}, {-1, -1} })
	{
		if (!g.at(cx + o.first, cy + o.second) || liquidAt(planet, cx + o.first, cy + o.second) != a) { return LIQ_NONE; }
	}
	return a;
}

std::unique_ptr<MAPTILE[]> makeTiles(Layer layer, const Grid &g, const Palette &pal, uint32_t salt)
{
	const int W = g.W, H = g.H;
	auto tiles = std::make_unique<MAPTILE[]>(static_cast<size_t>(W) * static_cast<size_t>(H));
	for (int y = 0; y < H; ++y)
	{
		for (int x = 0; x < W; ++x)
		{
			MAPTILE &t = tiles[static_cast<size_t>(x) + static_cast<size_t>(y) * W];
			bool isOpenTile = g.at(x, y);
			if (!isOpenTile && layer == modlayer::UNDERGROUND && x >= MARGIN && y >= MARGIN && x < W - MARGIN && y < H - MARGIN)
			{
				// (Wunsch 30.11. "Dieser Durchgang ist anscheinend zu klein und kann nicht durchquert werden"): ein Felsfeld, dessen vier
				// Eckpunkte alle auf Bodenhoehe liegen (z. B. eine nur ein Feld dicke Wand zwischen zwei Gaengen), sah wie Boden aus, blieb
				// aber gesperrt. Es wird jetzt wirklich Boden. (Die Eckpunkte aendern sich dadurch nicht - keine Kettenreaktion.)
				auto cornerLow = [&g](int cx, int cy) { return g.at(cx, cy) || g.at(cx - 1, cy) || g.at(cx, cy - 1) || g.at(cx - 1, cy - 1); };
				isOpenTile = cornerLow(x, y) && cornerLow(x + 1, y) && cornerLow(x, y + 1) && cornerLow(x + 1, y + 1);
			}
			// Eckpunkt liegt auf Bodenhoehe, wenn irgendeines der vier angrenzenden Felder offen ist; so bleiben offene Felder eben
			// und die Neigung liegt ganz auf den Felswand-Kacheln.
			const bool low = g.at(x, y) || g.at(x - 1, y) || g.at(x, y - 1) || g.at(x - 1, y - 1);
			const uint32_t hv = hash2(x, y, salt);
			if (layer == modlayer::UNDERGROUND)
			{
				t.height = undergroundHeight(low, hv);
				// (11.12.) Seegrund: Eckpunkt ganz im Wasser liegt tief (die Wasserflaeche setzt fixLiquids)
				if (low && liquidCorner(layer.planet(), g, x, y) == LIQ_LAKE) { t.height = lakeBed(hv); }
			}
			else
			{
				// Orbit wie in MF: Inseln und Leere liegen auf derselben Hoehe (eben, keine Rampen zum Boden). Unter der Leere-Kachel
				// (256) zeichnen die Terrain-Shader tief unten den Planetenboden; die Inseln selbst sind die MF-Asteroiden (display3d).
				(void)low;
				t.height = 1040;
			}
			t.texture = isOpenTile ? floorTexture(pal, x, y, hv) : rockTexture(pal, x, y, hv);
			if (isOpenTile && layer == modlayer::UNDERGROUND)   // (11.12.) offene Felder in einem See/Lavastrom
			{
				const Liquid lq = liquidAt(layer.planet(), x, y);
				if (lq == LIQ_LAKE && pal.water != 0xFFFF) { t.texture = pal.water; }
				else if (lq == LIQ_LAVA) { t.texture = MOD_TILE_LAVA; }
			}
			if (layer == modlayer::ORBIT && !g.tid.empty())
			{
				const int16_t v = g.tid[static_cast<size_t>(x) + static_cast<size_t>(y) * W];
				t.texture = static_cast<uint16_t>(v >= 0 ? MOD_TILE_ISLAND0 + v : MOD_TILE_VOID);
			}
			t.psObject = nullptr;
			if (layer == modlayer::ORBIT)
			{
				t.tileExploredBits = static_cast<PlayerMask>(~static_cast<PlayerMask>(0));   // kein Nebel im Orbit
				t.sensorBits = static_cast<PlayerMask>(~static_cast<PlayerMask>(0));
			}
		}
	}
	return tiles;
}

// MOD (17.11.): Orbit-Planetenboden wie in MF - die echte Oberflaeche tief unten, verschwommen und durchgehend (keine Kacheln).
// Je Feld die mittlere Farbe der Oberflaechen-Kachel mit etwas Relief-Schattierung; terrain.cpp schreibt sie im Orbit in die
// Lichtkarte (rgb), die Terrain-Shader lesen sie unter der Leere am Bodenpunkt weich (bilinear + Weichzeichnung) aus.
// (03.12.) je Planet: der Boden unter dem Orbit ist die Oberflaeche DIESES Planeten
std::vector<uint8_t> s_floorRgb[modlayer::MAX_PLANETS];
std::vector<uint8_t> s_floorBase[modlayer::MAX_PLANETS];   // (17.11.) nur Gelaende - s_floorRgb = Gelaende + Basis (refreshOrbitBase)
unsigned s_floorStamp[modlayer::MAX_PLANETS] = {};
int s_floorW = 0;
int s_floorH = 0;

/// Kacheln der Oberflaeche eines Planeten (in gameWorld.map oder im Zwischenspeicher); nullptr = noch nicht erzeugt
const MAPTILE *surfaceTiles(int planet)
{
	const Layer sl = Layer::of(planet, modlayer::SURFACE);
	if (s_resident == sl) { return gameWorld.map.tiles.get(); }
	return s_slot[sl.index()].tiles.get();
}

void computeOrbitFloor(int planet)
{
	const MAPTILE *tiles = surfaceTiles(planet);
	const int W = s_w, H = s_h;
	s_floorW = W; s_floorH = H;
	std::vector<uint8_t> &rgb = s_floorRgb[planet];
	rgb.assign(static_cast<size_t>(W) * static_cast<size_t>(H) * 3, 0);
	if (tiles == nullptr) { s_floorBase[planet] = rgb; return; }
	auto hgt = [&](int x, int y) -> int {
		x = std::clamp(x, 0, W - 1); y = std::clamp(y, 0, H - 1);
		return tiles[static_cast<size_t>(x) + static_cast<size_t>(y) * W].height;
	};
	for (int y = 0; y < H; ++y)
	{
		for (int x = 0; x < W; ++x)
		{
			const MAPTILE &t = tiles[static_cast<size_t>(x) + static_cast<size_t>(y) * W];
			const PIELIGHT c = radarTileColour(TileNumber_tile(t.texture));
			// Licht von links oben: Hang zur Sonne heller, abgewandt dunkler (wie auf einem Satellitenbild)
			const float slope = static_cast<float>(hgt(x - 1, y - 1) - hgt(x + 1, y + 1)) / static_cast<float>(2 * TILE_UNITS);
			const float k = std::clamp(1.f + slope * 0.9f, 0.6f, 1.35f);
			uint8_t *o = &rgb[(static_cast<size_t>(x) + static_cast<size_t>(y) * W) * 3];
			o[0] = static_cast<uint8_t>(std::clamp(static_cast<float>(c.byte.r) * k, 0.f, 255.f));
			o[1] = static_cast<uint8_t>(std::clamp(static_cast<float>(c.byte.g) * k, 0.f, 255.f));
			o[2] = static_cast<uint8_t>(std::clamp(static_cast<float>(c.byte.b) * k, 0.f, 255.f));
		}
	}
	s_floorBase[planet] = rgb;
	s_floorStamp[planet] = 0;
}

// MOD (Wunsch 17.11. 15:46 Punkt 12: "Orbit: verschwommenes Bild der Basis"): im Planetenboden unter den Orbit-Inseln erscheinen die
// Gebaeude der Oberflaeche als helle Betonflecken (eigene und verbuendete, und alle, die der Spieler gesehen hat) - mit leichtem Ton der
// Spielerfarbe, Kraftwerke/Fabriken mit warmem Licht. Die Terrain-Shader zeichnen den Boden ohnehin weich; alle 4 s neu (nur Anzeige).
void refreshOrbitBase(int planet)
{
	if (s_floorBase[planet].empty() || s_floorW <= 0) { return; }
	std::vector<uint8_t> &s_floorRgbP = s_floorRgb[planet];
	s_floorRgbP = s_floorBase[planet];
	const Layer surf = Layer::of(planet, modlayer::SURFACE);
	const int W = s_floorW, H = s_floorH;
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		const PIELIGHT pc = pal_GetTeamColour(getPlayerColour(p));
		for (const STRUCTURE *s : gameWorld.objects.structures[p])
		{
			if (s->died || modlayer::layerOf(s) != surf || s->isMobileCore()) { continue; }
			const bool known = selectedPlayer < MAX_PLAYERS && (aiCheckAlliances(p, selectedPlayer) || s->visible[selectedPlayer] > 0);
			if (!known) { continue; }
			const StructureBounds b = getStructureBounds(s);
			const bool lit = s->pStructureType->type == REF_POWER_GEN || s->pStructureType->type == REF_FACTORY
			                 || s->pStructureType->type == REF_CYBORG_FACTORY || s->pStructureType->type == REF_HQ;
			const bool small = s->pStructureType->type == REF_WALL || s->pStructureType->type == REF_WALLCORNER || s->pStructureType->type == REF_DEFENSE;
			for (int y = b.map.y; y < b.map.y + b.size.y; ++y)
			{
				for (int x = b.map.x; x < b.map.x + b.size.x; ++x)
				{
					if (x < 0 || y < 0 || x >= W || y >= H) { continue; }
					uint8_t *o = &s_floorRgbP[(static_cast<size_t>(x) + static_cast<size_t>(y) * W) * 3];
					const float a = small ? 0.45f : 0.8f;
					float r = 168.f * 0.8f + pc.byte.r * 0.2f, g = 166.f * 0.8f + pc.byte.g * 0.2f, bl = 158.f * 0.8f + pc.byte.b * 0.2f;
					if (lit) { r = std::min(255.f, r + 50.f); g = std::min(255.f, g + 30.f); }
					o[0] = static_cast<uint8_t>(o[0] * (1.f - a) + r * a);
					o[1] = static_cast<uint8_t>(o[1] * (1.f - a) + g * a);
					o[2] = static_cast<uint8_t>(o[2] * (1.f - a) + bl * a);
				}
			}
		}
	}
	// (Wunsch 17.11. 20:44) Nacht: der Planet unten wird sehr, sehr dunkel - nur ein paar gelbe Lichter der Basen leuchten
	const float nk = modweather::nightFactor(graphicsTime);
	if (nk <= 0.01f) { return; }
	const float keep = 1.f - 0.94f * nk;
	for (uint8_t &c : s_floorRgbP) { c = static_cast<uint8_t>(static_cast<float>(c) * keep); }
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (const STRUCTURE *s : gameWorld.objects.structures[p])
		{
			if (s->died || s->status != SS_BUILT || modlayer::layerOf(s) != surf || s->isMobileCore()) { continue; }
			const bool known = selectedPlayer < MAX_PLAYERS && (aiCheckAlliances(p, selectedPlayer) || s->visible[selectedPlayer] > 0);
			const STRUCTURE_TYPE ty = s->pStructureType->type;
			if (!known || ty == REF_WALL || ty == REF_WALLCORNER || ty == REF_DEFENSE) { continue; }
			const int x = map_coord(s->pos.x), y = map_coord(s->pos.y);
			if (x < 0 || y < 0 || x >= W || y >= H) { continue; }
			const bool big = ty == REF_POWER_GEN || ty == REF_FACTORY || ty == REF_CYBORG_FACTORY || ty == REF_VTOL_FACTORY || ty == REF_HQ || ty == REF_RESEARCH;
			const float a = nk * (big ? 0.95f : 0.6f);
			uint8_t *o = &s_floorRgbP[(static_cast<size_t>(x) + static_cast<size_t>(y) * W) * 3];
			o[0] = static_cast<uint8_t>(o[0] * (1.f - a) + 255.f * a);
			o[1] = static_cast<uint8_t>(o[1] * (1.f - a) + 196.f * a);
			o[2] = static_cast<uint8_t>(o[2] * (1.f - a) + 80.f * a);
		}
	}
}

/// Startwert eines Planeten (Planet 0 = wie bisher, damit alte Spielstaende dieselben Hoehlen und Inseln bekommen)
uint32_t planetSeed(int planet)
{
	return s_seed ^ (static_cast<uint32_t>(planet) * 0x9E3779B1u);
}

/// (10.12.) verborgene Kristallhoehlen: zwei Rauschlagen (Hoehlenform + wild verzahnter Rand), nicht am Kartenrand
float crystalZoneImpl(int planet, int tileX, int tileY)
{
	const int W = s_w, H = s_h;
	if (tileX < MARGIN + 2 || tileY < MARGIN + 2 || tileX >= W - MARGIN - 2 || tileY >= H - MARGIN - 2) { return 0.f; }
	const uint32_t seed = planetSeed(planet) ^ 0xC4157A1u;
	auto vn = [seed](float u, float v, uint32_t k) {
		const int x = static_cast<int>(std::floor(u)), y = static_cast<int>(std::floor(v));
		float tx = u - static_cast<float>(x), ty = v - static_cast<float>(y);
		tx = tx * tx * (3.f - 2.f * tx);
		ty = ty * ty * (3.f - 2.f * ty);
		auto hv = [&](int a, int b) { return static_cast<float>(hash2(a, b, seed ^ k) & 0xffffu) / 65535.f; };
		return (hv(x, y) * (1.f - tx) + hv(x + 1, y) * tx) * (1.f - ty) + (hv(x, y + 1) * (1.f - tx) + hv(x + 1, y + 1) * tx) * ty;
	};
	return vn(static_cast<float>(tileX) / 8.5f, static_cast<float>(tileY) / 8.5f, 1u) * 0.72f
	     + vn(static_cast<float>(tileX) / 3.2f, static_cast<float>(tileY) / 3.2f, 2u) * 0.28f;
}

// (11.12.) Seen, Fluesse, Lava - Wertrauschen wie die Kristallhoehlen (nur Ganzzahl-Zufall + Grundrechenarten: auf allen Rechnern gleich)
float zoneVn(uint32_t seed, float u, float v)
{
	const int x = static_cast<int>(std::floor(u)), y = static_cast<int>(std::floor(v));
	float tx = u - static_cast<float>(x), ty = v - static_cast<float>(y);
	tx = tx * tx * (3.f - 2.f * tx);
	ty = ty * ty * (3.f - 2.f * ty);
	auto hv = [&](int a, int b) { return static_cast<float>(hash2(a, b, seed) & 0xffffu) / 65535.f; };
	return (hv(x, y) * (1.f - tx) + hv(x + 1, y) * tx) * (1.f - ty) + (hv(x, y + 1) * (1.f - tx) + hv(x + 1, y + 1) * tx) * ty;
}
float lakeZone(int planet, int x, int y)
{
	const uint32_t s = planetSeed(planet) ^ 0x1A4E5B1u;
	const float fx = static_cast<float>(x) / TILE_SPLIT, fy = static_cast<float>(y) / TILE_SPLIT;   // (Kachel-Viertelung: Seen so gross wie vorher)
	return zoneVn(s, fx / 10.5f, fy / 10.5f) * 0.75f + zoneVn(s ^ 7u, fx / 3.7f, fy / 3.7f) * 0.25f;
}
float lavaZone(int planet, int x, int y)
{
	const uint32_t s = planetSeed(planet) ^ 0x1A7A5E3u;
	const float fx = static_cast<float>(x) / TILE_SPLIT, fy = static_cast<float>(y) / TILE_SPLIT;
	return zoneVn(s, fx / 9.5f, fy / 9.5f) * 0.75f + zoneVn(s ^ 11u, fx / 3.4f, fy / 3.4f) * 0.25f;
}
/// Flusslinie: 1 auf der Hoehenlinie 0,5 eines Rauschens (gewundene Linien)
float riverLine(int planet, int x, int y, uint32_t k)
{
	const uint32_t s = planetSeed(planet) ^ k;
	const float fx = static_cast<float>(x) / TILE_SPLIT, fy = static_cast<float>(y) / TILE_SPLIT;
	const float v = zoneVn(s, fx / 12.f, fy / 12.f) * 0.7f + zoneVn(s ^ 5u, fx / 5.f, fy / 5.f) * 0.3f;
	return 1.f - std::abs(v - 0.5f) * 2.f;
}
constexpr float LAKE_IN = 0.79f, LAKE_SHORE = 0.73f, LAVA_IN = 0.81f, LAVA_SHORE = 0.76f, RIVER_IN = 0.955f, RIVER_BANK = 0.93f;
bool liquidMargin(int x, int y)
{
	return x < MARGIN + 3 || y < MARGIN + 3 || x >= s_w - MARGIN - 3 || y >= s_h - MARGIN - 3;
}
/// Feld gehoert zu einer verborgenen Grotte (Wasser/Lava samt Ufer) - oeffnet sich beim Heranbohren als Ganzes
bool liquidPocket(int planet, int x, int y)
{
	if (liquidMargin(x, y)) { return false; }
	const float lz = lakeZone(planet, x, y), vz = lavaZone(planet, x, y);
	return lz >= LAKE_SHORE || vz >= LAVA_SHORE || (lz >= 0.5f && riverLine(planet, x, y, 0x51A3u) >= RIVER_BANK)
	       || (vz >= 0.55f && lz < 0.6f && riverLine(planet, x, y, 0x7A3Cu) >= RIVER_BANK);
}

/// offenes Feld (auch Lava: gesperrt wie Fels, aber kein Fels - wird nicht gebohrt und bildet keine Wand)
bool openTileM(const WorldMapState &m, int x, int y)
{
	if (!tileOnMap(m, x, y)) { return false; }
	const MAPTILE *t = mapTile(m, x, y);
	return terrainType(t) != TER_CLIFFFACE || TileNumber_tile(t->texture) == MOD_TILE_LAVA;
}
/// Kachel eines (neu) offenen Untergrund-Felds: Boden, See oder Lava
uint16_t openTexture(const Palette &pal, int planet, int x, int y, uint32_t hv)
{
	const Liquid lq = liquidAt(planet, x, y);
	if (lq == LIQ_LAKE && pal.water != 0xFFFF) { return pal.water; }
	if (lq == LIQ_LAVA) { return MOD_TILE_LAVA; }
	return floorTexture(pal, x / TILE_SPLIT, y / TILE_SPLIT, hv);   // (Kachel-Viertelung: Textur je Original-Kachel)
}
/// Hoehe eines Eckpunkts im Untergrund nach offenen Nachbarfeldern (wie makeTiles), Seegrund tief
int32_t cornerHeightM(const WorldMapState &m, int planet, int cx, int cy, uint32_t hv)
{
	const bool o00 = openTileM(m, cx, cy), o10 = openTileM(m, cx - 1, cy), o01 = openTileM(m, cx, cy - 1), o11 = openTileM(m, cx - 1, cy - 1);
	const bool low = o00 || o10 || o01 || o11;
	if (low && o00 && o10 && o01 && o11 && liquidAt(planet, cx, cy) == LIQ_LAKE && liquidAt(planet, cx - 1, cy) == LIQ_LAKE
	    && liquidAt(planet, cx, cy - 1) == LIQ_LAKE && liquidAt(planet, cx - 1, cy - 1) == LIQ_LAKE)
	{
		return lakeBed(hv);
	}
	return undergroundHeight(low, hv);
}
/// (11.12.) Wasserspiegel der Untergrund-Seen: flach knapp unter dem Boden (WZ setzt ihn sonst 42 unter jede Eckhoehe - am tiefen Seegrund
/// laege er unter dem Grund)
constexpr int32_t UG_WATER_LEVEL = -16;
void fixLiquids(WorldMapState &m)
{
	for (int y = 0; y < m.height; ++y)
	{
		for (int x = 0; x < m.width; ++x)
		{
			bool wet = false;
			for (int dy = -1; dy <= 0 && !wet; ++dy)
			{
				for (int dx = -1; dx <= 0 && !wet; ++dx)
				{
					wet = tileOnMap(m, x + dx, y + dy) && terrainType(mapTile(m, x + dx, y + dy)) == TER_WATER;
				}
			}
			if (wet) { mapTile(m, x, y)->waterLevel = UG_WATER_LEVEL; }
		}
	}
}
bool setupLayerWorld(WorldMapState &m, bool underground)
{
	const bool ok = mapSetupLayerWorld(m);
	if (ok && underground) { fixLiquids(m); }
	return ok;
}

/// fraktales Wertrauschen 0..1 an Feld x,y (nur Ganzzahl-Zufall + Gleitkomma-Grundrechenarten: auf allen Rechnern gleich)
float valueNoise(float x, float y, uint32_t salt)
{
	const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
	float fx = x - static_cast<float>(ix), fy = y - static_cast<float>(iy);
	fx = fx * fx * (3.f - 2.f * fx);
	fy = fy * fy * (3.f - 2.f * fy);
	auto v = [salt](int a, int b) { return static_cast<float>(hash2(a, b, salt) >> 8) / 16777216.f; };
	const float a = v(ix, iy), b = v(ix + 1, iy), c = v(ix, iy + 1), d = v(ix + 1, iy + 1);
	return (a + (b - a) * fx) * (1.f - fy) + (c + (d - c) * fx) * fy;
}

float fbm(float x, float y, uint32_t salt)
{
	float sum = 0.f, amp = 1.f, tot = 0.f, f = 1.f / 24.f;
	for (int o = 0; o < 5; ++o)
	{
		sum += amp * valueNoise(x * f, y * f, salt + static_cast<uint32_t>(o) * 1013u);
		tot += amp; amp *= 0.5f; f *= 2.f;
	}
	return sum / tot;
}

/// (Nutzer 03.12. "Mehrere Planeten eines Sonnensystems"): Oberflaeche eines weiteren Planeten. Hoehen aus fraktalem Rauschen, Bodenarten
/// in denselben Flaechenanteilen wie auf der Heimatkarte (tiefste Bodenart in den Senken, hoechste auf den Bergen), je Bodenart die
/// haeufigsten Kacheln der Heimatkarte (zufaellig gedreht); sehr steile Stellen werden Klippen. Kein Wasser.
// (Nutzer 03.12. 18:51 "Mars und Mond hinzufuegen als Planeten"): Felsplaneten mit eigenem Boden (planettiles.py: texpages/modplanets.txt,
// "<art> boden raster N K" / "<art> wand raster N K" - Zusatzkacheln als grosses nahtloses Bild). Planet 2 = Mars, Planet 3 = Mond.
struct RockPlanet { int floorN = 0, floorBase = 0, wallN = 0, wallBase = 0; };
static bool s_rockRead = false;
static RockPlanet s_rock[modlayer::PK_COUNT];

static void readRockPlanets()
{
	if (s_rockRead) { return; }
	s_rockRead = true;
	if (!PHYSFS_exists("texpages/modplanets.txt")) { return; }
	char *buf = nullptr;
	UDWORD size = 0;
	if (!loadFile("texpages/modplanets.txt", &buf, &size) || buf == nullptr) { return; }
	std::istringstream in(std::string(buf, size));
	free(buf);
	std::string line;
	while (std::getline(in, line))
	{
		if (line.empty() || line[0] == '#') { continue; }
		std::istringstream ls(line);
		std::string kind, part, word;
		int n = 0, base = 0;
		if (!(ls >> kind >> part >> word >> n >> base) || word != "raster") { continue; }
		const int pk = kind == "mars" ? modlayer::PK_MARS : (kind == "mond" ? modlayer::PK_MOON : -1);
		const bool ok = pk >= 0 && n >= 1 && n <= 16 && base > static_cast<int>(MOD_TILE_VOID) && base + n * n <= static_cast<int>(MOD_TILE_VOID) + modExtTileCount;
		if (!ok) { continue; }
		if (part == "boden") { s_rock[pk].floorN = n; s_rock[pk].floorBase = base; }
		else if (part == "wand") { s_rock[pk].wallN = n; s_rock[pk].wallBase = base; }
	}
}

static const RockPlanet *rockPlanet(int planet)
{
	readRockPlanets();
	const int pk = modlayer::planetKind(planet);
	if (pk != modlayer::PK_MARS && pk != modlayer::PK_MOON) { return nullptr; }
	const RockPlanet &r = s_rock[pk];
	return (r.floorN > 0 && r.wallN > 0) ? &r : nullptr;
}

/// Felsplanet: Hoehen aus Rauschen + Kratern (Mond: viele, Mars: weniger, dafuer Taeler), Boden-Raster nach Feldposition, steile Felder
/// werden Felswand (blockiert). Deterministisch.
static std::unique_ptr<MAPTILE[]> genRockPlanet(int planet, const RockPlanet &rp, uint32_t pseed)
{
	const int W = s_w, H = s_h;
	const size_t N = static_cast<size_t>(W) * static_cast<size_t>(H);
	auto tiles = std::make_unique<MAPTILE[]>(N);
	const bool moon = modlayer::planetKind(planet) == modlayer::PK_MOON;
	const uint32_t salt = pseed ^ (moon ? 0x4D4F4F4Eu : 0x4D415253u);
	std::vector<float> h(N);
	for (int y = 0; y < H; ++y)
	{
		for (int x = 0; x < W; ++x)
		{
			float v = fbm(static_cast<float>(x), static_cast<float>(y), salt);
			v = std::clamp((v - 0.22f) / 0.56f, 0.f, 1.f);
			h[static_cast<size_t>(x) + static_cast<size_t>(y) * W] = moon ? 0.25f + v * 0.35f : v * 0.75f;
		}
	}
	// Krater (Mulde + Wall)
	Rng r(salt ^ 0xC4A7E4u);
	const int count = std::max(3, W * H / (moon ? 160 : 420));
	for (int c = 0; c < count; ++c)
	{
		const float cx = static_cast<float>(r.next() % static_cast<uint32_t>(W)), cy = static_cast<float>(r.next() % static_cast<uint32_t>(H));
		const float u = static_cast<float>(r.next() % 10000u) / 10000.f;
		const float rad = 1.5f + u * u * u * (moon ? 14.f : 10.f);
		const float depth = (0.10f + 0.20f * static_cast<float>(r.next() % 1000u) / 1000.f) * std::min(1.f, rad / 6.f);
		const int R = static_cast<int>(rad * 1.8f) + 1;
		for (int dy = -R; dy <= R; ++dy)
		{
			for (int dx = -R; dx <= R; ++dx)
			{
				const int x = static_cast<int>(cx) + dx, y = static_cast<int>(cy) + dy;
				if (x < 0 || y < 0 || x >= W || y >= H) { continue; }
				const float d = std::sqrt(static_cast<float>(dx * dx + dy * dy)) / rad;
				const float bowl = d < 1.f ? -(1.f - d * d) : 0.f;
				const float rim = std::exp(-((d - 1.f) / 0.22f) * ((d - 1.f) / 0.22f)) * 0.5f;
				h[static_cast<size_t>(x) + static_cast<size_t>(y) * W] += (bowl + rim) * depth;
			}
		}
	}
	const int hLo = 40, hHi = moon ? 360 : 440;
	for (int y = 0; y < H; ++y)
	{
		for (int x = 0; x < W; ++x)
		{
			const size_t i = static_cast<size_t>(x) + static_cast<size_t>(y) * W;
			MAPTILE &t = tiles[i];
			t.height = static_cast<decltype(t.height)>(hLo + static_cast<int>(std::clamp(h[i], 0.f, 1.f) * static_cast<float>(hHi - hLo)));
			const int n = rp.floorN;
			t.texture = static_cast<uint16_t>(rp.floorBase + (y % n) * n + (x % n));
			t.psObject = nullptr;
		}
	}
	for (int y = 0; y < H - 1; ++y)
	{
		for (int x = 0; x < W - 1; ++x)
		{
			const int a = tiles[static_cast<size_t>(x) + static_cast<size_t>(y) * W].height, b = tiles[static_cast<size_t>(x + 1) + static_cast<size_t>(y) * W].height;
			const int c = tiles[static_cast<size_t>(x) + static_cast<size_t>(y + 1) * W].height, d = tiles[static_cast<size_t>(x + 1) + static_cast<size_t>(y + 1) * W].height;
			if (std::max({a, b, c, d}) - std::min({a, b, c, d}) > 150)
			{
				const int n = rp.wallN;
				tiles[static_cast<size_t>(x) + static_cast<size_t>(y) * W].texture = static_cast<uint16_t>(rp.wallBase + (y % n) * n + (x % n));
			}
		}
	}
	debug(LOG_INFO, "modlayermap: Oberflaeche Planet %d (%s) erzeugt", planet + 1, moon ? "Mond" : "Mars");
	return tiles;
}

std::unique_ptr<MAPTILE[]> genPlanetSurface(int planet, uint32_t pseed)
{
	if (const RockPlanet *rp = rockPlanet(planet)) { return genRockPlanet(planet, *rp, pseed); }
	const int W = s_w, H = s_h;
	const size_t N = static_cast<size_t>(W) * static_cast<size_t>(H);
	const MAPTILE *home = surfaceTiles(0);
	auto tiles = std::make_unique<MAPTILE[]>(N);
	if (home == nullptr) { return tiles; }
	// Statistik der Heimatkarte
	struct TypeStat { int type = 0; size_t count = 0; double hsum = 0; std::vector<std::pair<size_t, uint16_t>> top; };
	std::array<TypeStat, TER_MAX> st;
	std::array<std::vector<size_t>, TER_MAX> freq;   // je Bodenart: Haeufigkeit je Kachelnummer
	for (auto &f : freq) { f.assign(MAX_TILE_TEXTURES, 0); }
	std::vector<int> hs;
	hs.reserve(N);
	uint16_t cliffTile = 0xFFFF;
	size_t cliffBest = 0;
	std::vector<size_t> cliffFreq(MAX_TILE_TEXTURES, 0);
	for (size_t i = 0; i < N; ++i)
	{
		const MAPTILE &t = home[i];
		const unsigned id = TileNumber_tile(t.texture);
		if (id >= static_cast<unsigned>(MAX_TILE_TEXTURES) || id >= MOD_TILE_VOID) { continue; }
		const unsigned ty = terrainType(&t);
		hs.push_back(static_cast<int>(t.height));
		if (ty == TER_CLIFFFACE) { if (++cliffFreq[id] > cliffBest) { cliffBest = cliffFreq[id]; cliffTile = static_cast<uint16_t>(id); } continue; }
		if (ty == TER_WATER || ty == TER_ROAD || ty >= TER_MAX) { continue; }
		st[ty].type = static_cast<int>(ty);
		st[ty].count++;
		st[ty].hsum += t.height;
		freq[ty][id]++;
	}
	std::vector<TypeStat *> types;
	for (unsigned ty = 0; ty < TER_MAX; ++ty)
	{
		TypeStat &x = st[ty];
		if (x.count < N / 200 + 1) { continue; }   // seltene Bodenarten (Strassenreste, Einzelkacheln) weglassen
		for (int id = 0; id < MAX_TILE_TEXTURES; ++id) { if (freq[ty][static_cast<size_t>(id)] > 0) { x.top.emplace_back(freq[ty][static_cast<size_t>(id)], static_cast<uint16_t>(id)); } }
		std::sort(x.top.begin(), x.top.end(), [](const std::pair<size_t, uint16_t> &a, const std::pair<size_t, uint16_t> &b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
		if (x.top.size() > 3) { x.top.resize(3); }
		types.push_back(&x);
	}
	if (types.empty() || hs.empty()) { return tiles; }
	std::sort(types.begin(), types.end(), [](const TypeStat *a, const TypeStat *b) { return a->hsum / static_cast<double>(a->count) < b->hsum / static_cast<double>(b->count); });
	size_t total = 0;
	for (const TypeStat *x : types) { total += x->count; }
	std::sort(hs.begin(), hs.end());
	const int hLo = hs[hs.size() / 20], hHi = std::max(hLo + 64, hs[hs.size() * 19 / 20]);
	// Hoehen an den Eckpunkten (Feld x,y = linke obere Ecke)
	const uint32_t salt = pseed ^ 0x51ED270Bu;
	std::vector<float> h01(N);
	for (int y = 0; y < H; ++y)
	{
		for (int x = 0; x < W; ++x)
		{
			float v = fbm(static_cast<float>(x) / TILE_SPLIT, static_cast<float>(y) / TILE_SPLIT, salt);   // (Kachel-Viertelung: Landschaft so gross wie vorher)
			v = std::clamp((v - 0.22f) / 0.56f, 0.f, 1.f);   // Rauschen liegt meist zwischen 0,2 und 0,8
			h01[static_cast<size_t>(x) + static_cast<size_t>(y) * W] = v;
		}
	}
	// Rang je Feld -> Bodenart in den Anteilen der Heimatkarte
	std::vector<size_t> order(N);
	for (size_t i = 0; i < N; ++i) { order[i] = i; }
	std::stable_sort(order.begin(), order.end(), [&h01](size_t a, size_t b) { return h01[a] < h01[b]; });
	std::vector<uint8_t> cls(N, 0);
	{
		size_t k = 0, acc = 0;
		for (size_t r = 0; r < N; ++r)
		{
			while (k + 1 < types.size() && static_cast<double>(r) >= static_cast<double>(acc + types[k]->count) * static_cast<double>(N) / static_cast<double>(total)) { acc += types[k]->count; ++k; }
			cls[order[r]] = static_cast<uint8_t>(k);
		}
	}
	for (int y = 0; y < H; ++y)
	{
		for (int x = 0; x < W; ++x)
		{
			const size_t i = static_cast<size_t>(x) + static_cast<size_t>(y) * W;
			MAPTILE &t = tiles[i];
			t.height = static_cast<decltype(t.height)>(hLo + static_cast<int>(h01[i] * static_cast<float>(hHi - hLo)));
			const uint32_t hv = hash2(x, y, salt ^ 0x77u);
			const TypeStat &ts = *types[cls[i]];
			// staerker gewichtet: haeufigste Kachel
			const size_t pick = ts.top.size() == 1 ? 0 : (((hv >> 12) % 10u) < 6u ? 0 : 1 + ((hv >> 20) % static_cast<uint32_t>(ts.top.size() - 1)));
			const uint16_t id = ts.top[std::min(pick, ts.top.size() - 1)].second;
			t.texture = static_cast<uint16_t>(id | static_cast<uint16_t>(((hv >> 4) & 3u) << TILE_ROTSHIFT));
			t.psObject = nullptr;
		}
	}
	// sehr steile Felder werden Klippen (wenn die Heimatkarte Klippen hat)
	if (cliffTile != 0xFFFF)
	{
		for (int y = 0; y < H - 1; ++y)
		{
			for (int x = 0; x < W - 1; ++x)
			{
				const int a = tiles[static_cast<size_t>(x) + static_cast<size_t>(y) * W].height, b = tiles[static_cast<size_t>(x + 1) + static_cast<size_t>(y) * W].height;
				const int c = tiles[static_cast<size_t>(x) + static_cast<size_t>(y + 1) * W].height, d = tiles[static_cast<size_t>(x + 1) + static_cast<size_t>(y + 1) * W].height;
				if (std::max({a, b, c, d}) - std::min({a, b, c, d}) > 150 / TILE_SPLIT) { tiles[static_cast<size_t>(x) + static_cast<size_t>(y) * W].texture = cliffTile; }
			}
		}
	}
	debug(LOG_INFO, "modlayermap: Oberflaeche Planet %d erzeugt (%zu Bodenarten, Hoehe %d..%d)", planet + 1, types.size(), hLo, hHi);
	return tiles;
}

// Hochorbit: Plattform-Mittelpunkte je Planet (fuer die Rohstoffe)
std::vector<Pt> s_highCenters[modlayer::MAX_PLANETS];

int spacePlatformTile()
{
	static int tile = -2;
	if (tile != -2) { return tile; }
	tile = -1;
	char *buf = nullptr;
	UDWORD size = 0;
	if (loadFile("mf/spacetile.txt", &buf, &size, false) && buf != nullptr)
	{
		const int v = atoi(std::string(buf, size).c_str());
		if (v > 0 && v < MOD_TILE_MAX) { tile = v; }
		free(buf);
	}
	return tile;
}

/// (Nutzer 03.12. "Hochorbit ... Die Planeten haben die Verbindung ueber die Hochorbit-Ebene"; frueher eigene Weltraumkarten spacemaps.py):
/// frei schwebende MF-Asteroiden-Plattformen (doppelt grosse MF-Formen) in der Weltraum-Leere, verbunden durch Gitter-Stege
/// (Spannbaum + Querverbindungen, keine Sackgassen). Darunter haengt modspacemap die passenden MF-Asteroiden, dahinter die Himmelskugel.
std::unique_ptr<MAPTILE[]> genHighOrbit(int planet, uint32_t pseed)
{
	const int W = s_w, H = s_h;
	const size_t N = static_cast<size_t>(W) * static_cast<size_t>(H);
	std::vector<uint8_t> plat(N, 0), bridge(N, 0);
	Rng r(pseed ^ 0x3C3C3C3Cu);
	const std::vector<IslandShape> &lib = islandLibrary();
	// doppelt grosse MF-Formen; passen auf kleinen Karten nicht genug davon, auch einfach grosse
	std::vector<int> fitBy[3];
	for (int sc = 1; sc <= 2; ++sc)
	{
		for (size_t i = 0; i < lib.size(); ++i)
		{
			if (lib[i].preferred && lib[i].w * sc * TILE_SPLIT <= W - 2 * MARGIN - 8 * TILE_SPLIT && lib[i].h * sc * TILE_SPLIT <= H - 2 * MARGIN - 8 * TILE_SPLIT) { fitBy[sc].push_back(static_cast<int>(i)); }
		}
		std::stable_sort(fitBy[sc].begin(), fitBy[sc].end(), [&](int a, int b) { return lib[static_cast<size_t>(a)].w * lib[static_cast<size_t>(a)].h > lib[static_cast<size_t>(b)].w * lib[static_cast<size_t>(b)].h; });
	}
	std::vector<Pt> &centers = s_highCenters[planet];
	centers.clear();
	struct Rect { int x0, y0, x1, y1; };
	std::vector<Rect> placed;
	auto gapTo = [&](int x0, int y0, int w, int h) {
		int best = INT32_MAX;
		for (const Rect &q : placed)
		{
			const int dx = std::max({0, q.x0 - (x0 + w), x0 - q.x1});
			const int dy = std::max({0, q.y0 - (y0 + h), y0 - q.y1});
			best = std::min(best, std::max(dx, dy));
		}
		return best;
	};
	// (Nutzer 11.12. 03:54 "Space battles koennen im komplett leeren Raum stattfinden"): leerer Raum - nur zwei, drei kleine
	// Andock-Plattformen (fuer Lufttransporter), weit auseinander und ohne Stege; dazwischen kaempfen Flieger und Raumschiffe
	const bool empty = modlayer::config().emptySpace;
	const int bigTiles = (W / TILE_SPLIT) * (H / TILE_SPLIT);
	const int wanted = empty ? std::clamp(bigTiles / 6000, 2, 3) : std::clamp(bigTiles / 1800, 4, 9);
	for (int tries = 0; tries < 600 && static_cast<int>(centers.size()) < wanted; ++tries)
	{
		const int SCF = (!empty && tries < 250 && !fitBy[2].empty()) ? 2 : 1;
		const std::vector<int> &fit = fitBy[SCF];
		const int SC = SCF * TILE_SPLIT;   // (Kachel-Viertelung) Feinfelder je Formfeld
		if (fit.empty()) { break; }
		const int bigPool = std::max(1, static_cast<int>(fit.size()) / 3);
		const int pool = static_cast<int>(centers.size()) < 2 ? bigPool : static_cast<int>(fit.size());
		// leerer Raum: aus dem kleinsten Drittel der Formen (die Liste ist nach Flaeche absteigend sortiert)
		const size_t pick = empty ? fit.size() - 1 - static_cast<size_t>(r.range(bigPool)) : static_cast<size_t>(r.range(pool));
		const IslandShape &sh = lib[static_cast<size_t>(fit[pick])];
		const int sw = sh.w * SC, shh = sh.h * SC;
		int bx = -1, by = -1, bestGap = -1;
		for (int c = 0; c < 80; ++c)
		{
			const int cx = MARGIN + 2 + r.range(std::max(1, W - 2 * MARGIN - 4 - sw));
			const int cy = MARGIN + 2 + r.range(std::max(1, H - 2 * MARGIN - 4 - shh));
			const int gap = gapTo(cx, cy, sw, shh);
			if (gap > bestGap) { bestGap = gap; bx = cx; by = cy; }
		}
		if (bx < 0 || bestGap < (empty && tries < 300 ? 24 : 6) * TILE_SPLIT) { continue; }
		placed.push_back({bx, by, bx + sw, by + shh});
		for (int y = 0; y < shh; ++y)
		{
			for (int x = 0; x < sw; ++x)
			{
				if (sh.t[static_cast<size_t>(x / SC) + static_cast<size_t>(y / SC) * static_cast<size_t>(sh.w)] < 0) { continue; }
				plat[static_cast<size_t>(bx + x) + static_cast<size_t>(by + y) * W] = 1;
			}
		}
		// Mittelpunkt: das Plattformfeld, das der Rechteckmitte am naechsten liegt
		Pt best{bx + sw / 2, by + shh / 2};
		int bd = INT32_MAX;
		for (int y = by; y < by + shh; ++y)
		{
			for (int x = bx; x < bx + sw; ++x)
			{
				if (!plat[static_cast<size_t>(x) + static_cast<size_t>(y) * W]) { continue; }
				const int d = (x - (bx + sw / 2)) * (x - (bx + sw / 2)) + (y - (by + shh / 2)) * (y - (by + shh / 2));
				if (d < bd) { bd = d; best = {x, y}; }
			}
		}
		centers.push_back(best);
	}
	// Gitter-Stege: Spannbaum (Prim) + Querverbindungen, damit jede Plattform mindestens zwei Stege hat
	const size_t n = centers.size();
	std::vector<std::pair<size_t, size_t>> edges;
	if (n > 1 && !empty)
	{
		std::vector<bool> inn(n, false);
		std::vector<long> dist(n, LONG_MAX);
		std::vector<int> frm(n, -1);
		dist[0] = 0;
		auto d2 = [&](size_t a, size_t b) { const long dx = centers[a].x - centers[b].x, dy = centers[a].y - centers[b].y; return dx * dx + dy * dy; };
		for (size_t it = 0; it < n; ++it)
		{
			size_t u = n;
			for (size_t i = 0; i < n; ++i) { if (!inn[i] && (u == n || dist[i] < dist[u])) { u = i; } }
			inn[u] = true;
			if (frm[u] >= 0) { edges.emplace_back(static_cast<size_t>(frm[u]), u); }
			for (size_t i = 0; i < n; ++i) { if (!inn[i] && d2(i, u) < dist[i]) { dist[i] = d2(i, u); frm[i] = static_cast<int>(u); } }
		}
		auto deg = [&](size_t i) { size_t k = 0; for (const auto &e : edges) { k += (e.first == i || e.second == i) ? 1 : 0; } return k; };
		auto has = [&](size_t a, size_t b) { for (const auto &e : edges) { if ((e.first == a && e.second == b) || (e.first == b && e.second == a)) { return true; } } return false; };
		for (size_t i = 0; i < n; ++i)
		{
			std::vector<size_t> opts;
			for (size_t j = 0; j < n; ++j) { if (j != i) { opts.push_back(j); } }
			std::stable_sort(opts.begin(), opts.end(), [&](size_t a, size_t b) { return d2(i, a) < d2(i, b); });
			for (const size_t j : opts) { if (deg(i) >= 2) { break; } if (!has(i, j)) { edges.emplace_back(i, j); } }
		}
		for (const auto &e : edges)
		{
			const Pt a = centers[e.first], b = centers[e.second];
			const int steps = std::max(std::abs(b.x - a.x), std::abs(b.y - a.y)) * 2 + 1;
			for (int k = 0; k <= steps; ++k)
			{
				const int x = a.x + (b.x - a.x) * k / steps, y = a.y + (b.y - a.y) * k / steps;
				for (int oy = -TILE_SPLIT; oy <= TILE_SPLIT; ++oy)
				{
					for (int ox = -TILE_SPLIT; ox <= TILE_SPLIT; ++ox)
					{
						const int xi = x + ox, yi = y + oy;
						if (xi >= 2 && yi >= 2 && xi < W - 2 && yi < H - 2) { bridge[static_cast<size_t>(xi) + static_cast<size_t>(yi) * W] = 1; }
					}
				}
			}
		}
	}
	auto tiles = std::make_unique<MAPTILE[]>(N);
	const int platTile = spacePlatformTile();
	for (int y = 0; y < H; ++y)
	{
		for (int x = 0; x < W; ++x)
		{
			const size_t i = static_cast<size_t>(x) + static_cast<size_t>(y) * W;
			MAPTILE &t = tiles[i];
			t.height = 80;   // wie die frueheren Weltraumkarten: alles eben
			if (plat[i]) { const int pt = platformTile(x / TILE_SPLIT, y / TILE_SPLIT); t.texture = static_cast<uint16_t>(platTile > 0 ? platTile : MOD_TILE_ISLAND0 + std::max(0, pt)); }
			else if (bridge[i]) { t.texture = MOD_TILE_SPACEBRIDGE; }
			else { t.texture = MOD_TILE_SPACEVOID; }
			t.psObject = nullptr;
		}
	}
	debug(LOG_INFO, "modlayermap: Hochorbit Planet %d erzeugt (%zu Plattformen, %zu Stege)", planet + 1, n, edges.size());
	return tiles;
}

bool buildLayer(Layer layer, const Palette &pal)
{
	const int W = s_w, H = s_h;
	const int planet = layer.planet();
	const uint32_t pseed = planetSeed(planet);
	Rng r(pseed ^ (layer.kind() == modlayer::DEEP ? 0xDEE9A5A5u : (layer == modlayer::UNDERGROUND ? 0xA5A5A5A5u : 0x5A5A5A5Au)));
	WorldMapState tmp;
	tmp.width = W;
	tmp.height = H;
	switch (layer.kind())
	{
	case modlayer::UNDERGROUND:
	case modlayer::DEEP:   // (11.12.) Tief-Untergrund: wie der Untergrund massiver Fels, Gaenge nur durch Bohren/Schaechte
	case modlayer::ORBIT:
	{
		// MOD (Kachel-Viertelung): Gaenge, Kammern und Inseln werden in Original-Kacheln erzeugt und dann auf das Feinraster vergroessert,
		// damit sie in der Welt so gross bleiben wie vorher
		constexpr int S = TILE_SPLIT;
		const int CW = (W + S - 1) / S, CH = (H + S - 1) / S;
		Grid g(CW, CH);
		// MF-treu: der Untergrund beginnt als massiver Fels (leeres Raster); Gaenge entstehen nur durch Bohren, eine kleine Kammer legt der
		// Schacht frei (openSite). Der fruehere Zufalls-Hoehlengenerator und die automatische Gang-Anbindung sind entfernt.
		if (layer == modlayer::ORBIT) { genOrbitGrid(g, r, planet); computeOrbitFloor(planet); }
		tmp.tiles = makeTiles(layer, g, pal, pseed ^ (static_cast<uint32_t>(layer.kind()) * 977u));
		if (S > 1)
		{
			std::unique_ptr<MAPTILE[]> coarse = std::move(tmp.tiles);
			tmp.tiles = std::make_unique<MAPTILE[]>(static_cast<size_t>(W) * static_cast<size_t>(H));
			auto ch = [&](int cx, int cy) -> int32_t {
				cx = std::min(cx, CW - 1); cy = std::min(cy, CH - 1);
				return coarse[static_cast<size_t>(cx) + static_cast<size_t>(cy) * CW].height;
			};
			for (int fy = 0; fy < H; ++fy)
			{
				for (int fx = 0; fx < W; ++fx)
				{
					const int cx = fx / S, cy = fy / S;
					MAPTILE &t = tmp.tiles[static_cast<size_t>(fx) + static_cast<size_t>(fy) * W];
					t = coarse[static_cast<size_t>(cx) + static_cast<size_t>(cy) * CW];
					// Eckhoehe zwischen den Original-Ecken (linear), damit die Felswaende genauso verlaufen
					const int ax = fx % S, ay = fy % S;
					const int32_t h0 = ch(cx, cy) * (S - ax) + ch(cx + 1, cy) * ax;
					const int32_t h1 = ch(cx, cy + 1) * (S - ax) + ch(cx + 1, cy + 1) * ax;
					t.height = (h0 * (S - ay) + h1 * ay) / (S * S);
				}
			}
		}
		break;
	}
	case modlayer::SURFACE: tmp.tiles = genPlanetSurface(planet, pseed); break;
	case modlayer::HIGHORBIT: tmp.tiles = genHighOrbit(planet, pseed); break;
	}
	if (!setupLayerWorld(tmp, layer == modlayer::UNDERGROUND))
	{
		return false;
	}
	Slot &s = s_slot[layer.index()];
	s.tiles = std::move(tmp.tiles);
	for (size_t i = 0; i < s.blockMap.size(); ++i) { s.blockMap[i] = std::move(tmp.blockMap[i]); }
	for (size_t i = 0; i < s.auxMap.size(); ++i) { s.auxMap[i] = std::move(tmp.auxMap[i]); }
	s.scroll = tmp.scroll;
	return true;
}

void freeSlots()
{
	for (int i = 0; i < NL; ++i) { s_slot[i] = Slot(); s_have[i] = false; }
	for (auto &c : s_highCenters) { c.clear(); }
	s_rockRead = false;
	for (auto &p : s_rock) { p = RockPlanet(); }
}

} // namespace

bool isRasterTile(unsigned tile)
{
	for (const auto &r : s_rasterRange)
	{
		if (tile >= r.first && tile < r.second) { return true; }
	}
	// (03.12.) Felsplaneten-Boden und -Waende: je ein durchgehendes Bild
	readRockPlanets();
	for (const RockPlanet &p : s_rock)
	{
		if (p.floorN > 0 && tile >= static_cast<unsigned>(p.floorBase) && tile < static_cast<unsigned>(p.floorBase + p.floorN * p.floorN)) { return true; }
		if (p.wallN > 0 && tile >= static_cast<unsigned>(p.wallBase) && tile < static_cast<unsigned>(p.wallBase + p.wallN * p.wallN)) { return true; }
	}
	return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// Oeffentliche Schnittstelle
// ---------------------------------------------------------------------------------------------------------------------

bool worldsExist()
{
	return s_built;
}

Layer resident()
{
	return s_resident;
}

Layer viewLayer()
{
	return s_view;
}

void bring(Layer l)
{
	if (!s_built || l == s_resident || !s_have[l.index()]) { return; }
	if (s_resident == modlayer::HOME)
	{
		// Der Gefahrenkarten-Thread liest gameWorld.map.auxMap: vor dem Wegschalten der Oberflaeche anhalten
		s_parked = mapDangerSerializeBegin();
	}
	Slot tmp;
	takeFromWorld(tmp);
	putIntoWorld(s_slot[l.index()]);
	s_slot[s_resident.index()] = std::move(tmp);
	s_resident = l;
	if (l == modlayer::HOME && s_parked)
	{
		mapDangerSerializeEnd(true);
		s_parked = false;
	}
}

Scope::Scope(Layer l) : prev_(s_resident), active_(false)
{
	if (!s_built || l == s_resident || !s_have[l.index()]) { return; }
	bring(l);
	active_ = true;
	++s_scopeDepth;
}

Scope::~Scope()
{
	if (!active_) { return; }
	--s_scopeDepth;
	bring(prev_);
}


void placeHomes();

/// (03.12.) Rohstoffe auf den weiteren Planeten und im Hochorbit - nur in einer neuen Partie (im Spielstand stehen sie schon als Objekte)
void placeExtras()
{
	if (modlayer::extrasPlaced()) { return; }
	modlayer::setExtrasPlaced(true);
	FEATURE_STATS *oil = nullptr;
	for (FEATURE_STATS &fs : asFeatureStats) { if (fs.subType == FEAT_OIL_RESOURCE) { oil = &fs; break; } }
	if (oil == nullptr) { return; }
	size_t count = 0;
	auto put = [&](Layer l, int x, int y) {
		FEATURE *f = buildFeature(gameWorld, oil, static_cast<UDWORD>(world_coord(x) + TILE_UNITS / 2), static_cast<UDWORD>(world_coord(y) + TILE_UNITS / 2), false);
		if (f != nullptr) { modlayer::assignLayer(f, l); ++count; }
	};
	for (int planet = 0; planet < modlayer::config().planets; ++planet)
	{
		const Layer surf = Layer::of(planet, modlayer::SURFACE);
		if (planet > 0 && s_have[surf.index()])
		{
			Scope sc(surf);
			WorldMapState &m = gameWorld.map;
			Rng r(planetSeed(planet) ^ 0x0111u);
			const int want = std::clamp(8 + 2 * static_cast<int>(game.maxPlayers), 8, 28);
			constexpr int FS = TILE_SPLIT;   // (Kachel-Viertelung) Abstaende in Original-Kacheln
			std::vector<Pt> got;
			for (int tries = 0; tries < want * 40 && static_cast<int>(got.size()) < want; ++tries)
			{
				const int x = 6 * FS + r.range(std::max(1, m.width - 12 * FS)), y = 6 * FS + r.range(std::max(1, m.height - 12 * FS));
				const MAPTILE *t = mapTile(m, x, y);
				if (t->psObject != nullptr || terrainType(t) == TER_CLIFFFACE || terrainType(t) == TER_WATER) { continue; }
				bool tooClose = false;
				for (const Pt &p : got) { if ((p.x - x) * (p.x - x) + (p.y - y) * (p.y - y) < 64 * FS * FS) { tooClose = true; break; } }
				if (tooClose) { continue; }
				got.push_back({x, y});
				put(surf, x, y);
			}
		}
		const Layer high = Layer::of(planet, modlayer::HIGHORBIT);
		if (s_have[high.index()])
		{
			Scope sc(high);
			WorldMapState &m = gameWorld.map;
			for (const Pt &c : s_highCenters[planet])
			{
				for (const int dx : { -2 * TILE_SPLIT, 2 * TILE_SPLIT })
				{
					const int x = c.x + dx, y = c.y;
					if (!tileOnMap(m, x, y)) { continue; }
					const MAPTILE *t = mapTile(m, x, y);
					const unsigned tn = TileNumber_tile(t->texture);
					if (t->psObject != nullptr || tn == MOD_TILE_SPACEVOID || tn == MOD_TILE_SPACEBRIDGE) { continue; }
					put(high, x, y);
				}
			}
		}
	}
	debug(LOG_INFO, "modlayermap: %zu Oelquellen auf weiteren Planeten / im Hochorbit", count);
}

bool ensureWorlds()
{
	ModLoadTimer modTimer("Ebenen-Karten (Untergrund/Orbit)", 50);   // MOD 16.11.
	if (s_built)
	{
		if (!s_homesDone) { placeHomes(); }
		return true;
	}
	if (s_failed || !modcombot::ready()) { return false; }
	if (gameWorld.map.tiles == nullptr || gameWorld.map.width < 24 || gameWorld.map.height < 24) { return false; }
	if (s_resident != modlayer::HOME) { return false; }

	s_w = gameWorld.map.width;
	s_h = gameWorld.map.height;
	s_mapName = game.map;

	Palette pal;
	if (!pickPalette(pal))
	{
		debug(LOG_ERROR, "modlayermap: keine Kacheln fuer Fels/Boden im Tileset gefunden, Ebenen ohne eigene Karte");
		s_failed = true;
		return false;
	}
	// gleicher Kartenname + Groesse -> gleiche Hoehlen auf jedem Rechner und bei jedem Laden
	const uint32_t seed = hashStr(s_mapName) ^ (static_cast<uint32_t>(s_w) * 7919u) ^ (static_cast<uint32_t>(s_h) * 104729u);
	s_seed = seed;

	// (Nutzer 03.12.) alle Ebenen der Partie (Gefechtsmenue: Planeten, Ebenen an/aus) - je Planet zuerst die Oberflaeche (der Orbit-Boden
	// und die Hochorbit-Lage haengen an ihr), dann Untergrund, Orbit, Hochorbit. Alles einmal beim Start (Spielzustand, auf jedem Rechner gleich)
	s_have[modlayer::HOME.index()] = true;
	std::vector<Layer> made;
	for (int planet = 0; planet < modlayer::config().planets; ++planet)
	{
		for (const Kind k : { modlayer::SURFACE, modlayer::UNDERGROUND, modlayer::DEEP, modlayer::ORBIT, modlayer::HIGHORBIT })
		{
			const Layer l = Layer::of(planet, k);
			if (l == modlayer::HOME || !modlayer::exists(l)) { continue; }
			if (!buildLayer(l, pal))
			{
				debug(LOG_ERROR, "modlayermap: Ebene %s konnte nicht erzeugt werden", modlayer::displayName(l).c_str());
				freeSlots();
				s_failed = true;
				return false;
			}
			s_have[l.index()] = true;
			made.push_back(l);
		}
	}
	s_built = true;

	// Beleuchtung der neuen Karten (liest die aktive Karte, darum kurz hineinschalten)
	for (const Layer l : made)
	{
		Scope sc(l);
		initLighting(gameWorld.map, 0, 0, gameWorld.map.width, gameWorld.map.height);
		if (l == modlayer::UNDERGROUND) { shadeUnderground(gameWorld.map, 0, 0, gameWorld.map.width, gameWorld.map.height); }
		preProcessVisibility(gameWorld.map);
	}
	debug(LOG_INFO, "modlayermap: %zu Zusatzebenen erzeugt (%d Planeten, %d x %d, Startwert %08X)", made.size(), modlayer::config().planets, s_w, s_h, seed);
	return true;
}

// Unter der Basis jedes Spielers liegt eine Kammer (erkundet), damit die Untergrund-Ansicht nicht schwarz beginnt.
// Erst wenn die Startbauwerke stehen (Skripte setzen sie in den ersten Spielschritten).
void placeHomes()
{
	if (s_homesDone || gameTime < 600) { return; }
	s_homesDone = true;
	s_deferRefresh = true;
	s_pendingRefresh = false;
	for (int p = 0; p < MAX_PLAYERS; ++p)
	{
		Vector2i at(-1, -1);
		if (!gameWorld.objects.structures[p].empty()) { at = Vector2i(map_coord(gameWorld.objects.structures[p].front()->pos.x), map_coord(gameWorld.objects.structures[p].front()->pos.y)); }
		else if (!gameWorld.objects.droids[p].empty()) { at = Vector2i(map_coord(gameWorld.objects.droids[p].front()->pos.x), map_coord(gameWorld.objects.droids[p].front()->pos.y)); }
		(void)at;   // MF: unter der Basis gibt es keine Kammer; nur der Schacht legt eine frei
	}
	s_deferRefresh = false;
	placeExtras();
	if (s_pendingRefresh)
	{
		s_pendingRefresh = false;
		Scope sc(modlayer::UNDERGROUND);
		setupLayerWorld(gameWorld.map, modlayermap::resident() == modlayer::UNDERGROUND);
		initLighting(gameWorld.map, 0, 0, gameWorld.map.width, gameWorld.map.height);
		shadeUnderground(gameWorld.map, 0, 0, gameWorld.map.width, gameWorld.map.height);
	}
}

void setView(Layer l)
{
	if (!s_built)
	{
		s_view = modlayer::HOME;
		return;
	}
	if (s_scopeDepth > 0 || !s_have[l.index()]) { return; }   // nicht innerhalb der Spielschleife umbauen; Ebene gibt es nicht
	if (l == s_view && l == s_resident) { return; }
	// (03.12.) Gelaende der bisher angezeigten Ebene aufheben (statt beim Zurueckwechseln neu aufzubauen) - hoechstens MAX_CACHED_TERRAIN
	// Ebenen, die am laengsten nicht gezeigte faellt heraus (Grafikspeicher)
	if (s_resident == s_view)
	{
		TerrainRenderStatePtr st = terrainTakeState(gameWorld.map);
		if (st && !s_dirtyView)
		{
			s_terrain[s_view.index()] = std::move(st);
			s_terrainUse[s_view.index()] = ++s_useClock;
			int cached = 0;
			for (int i = 0; i < NL; ++i) { cached += s_terrain[i] ? 1 : 0; }
			while (cached > MAX_CACHED_TERRAIN)
			{
				int oldest = -1;
				for (int i = 0; i < NL; ++i)
				{
					if (s_terrain[i] && i != l.index() && (oldest < 0 || s_terrainUse[i] < s_terrainUse[oldest])) { oldest = i; }
				}
				if (oldest < 0) { break; }
				s_terrain[oldest].reset();
				s_pendingDirty[oldest].clear();
				--cached;
			}
		}
	}
	s_view = l;
	bring(l);
	showView();
}

bool interceptTileDirty(int tileX, int tileY)
{
	if (!s_built || s_resident == s_view) { return false; }
	const int r = s_resident.index();
	if (!s_stale[r])
	{
		if (s_pendingDirty[r].size() >= MAX_PENDING_DIRTY) { s_stale[r] = true; s_pendingDirty[r].clear(); }
		else { s_pendingDirty[r].emplace_back(tileX, tileY); }
	}
	return true;
}

bool interceptAllDirty()
{
	if (!s_built || s_resident == s_view) { return false; }
	s_stale[s_resident.index()] = true;
	s_pendingDirty[s_resident.index()].clear();
	return true;
}

void tick()
{
	// (11.12.) auch ohne Zusatzkarten: durchbrochene Kacheln des Blockvolumens (modvoxel) brauchen den Neuaufbau
	if (s_dirtyView && s_scopeDepth == 0) { rebuildDisplay(); }
	const int vp = s_view.planet();
	if (s_built && s_view == modlayer::ORBIT && (s_floorStamp[vp] == 0 || realTime - s_floorStamp[vp] > 4000))   // (17.11.) Basis im Planetenboden
	{
		s_floorStamp[vp] = std::max(1u, realTime);
		refreshOrbitBase(vp);
	}
}

void rebuildLayerTerrain(Layer l)
{
	markLayerDirty(l);
}

int32_t heightAt(Layer l, int worldX, int worldY)
{
	if (!s_built || l == s_resident) { return map_Height(gameWorld.map, worldX, worldY); }
	// fremde Karte kurz hineinschalten
	Scope sc(l);
	return map_Height(gameWorld.map, worldX, worldY);
}

bool caveWallBetween(Layer l, const Vector2i &a, const Vector2i &b)
{
	if (!s_built || !(l == modlayer::UNDERGROUND)) { return false; }
	Scope sc(l);
	const int dx = b.x - a.x, dy = b.y - a.y;
	const int len = std::max(std::abs(dx), std::abs(dy));
	const int steps = len / (TILE_UNITS / 2);
	const int ta = map_coord(a.x) + map_coord(a.y) * 65536, tb = map_coord(b.x) + map_coord(b.y) * 65536;
	for (int i = 1; i < steps; ++i)
	{
		const int x = a.x + static_cast<int>(static_cast<int64_t>(dx) * i / steps), y = a.y + static_cast<int>(static_cast<int64_t>(dy) * i / steps);
		const int tx = map_coord(x), ty = map_coord(y);
		const int key = tx + ty * 65536;
		if (key == ta || key == tb || !tileOnMap(gameWorld.map, tx, ty)) { continue; }   // Start-/Zielfeld zaehlt nicht (Rand eines Gangs)
		if (mapTile(gameWorld.map, tx, ty)->height > 64) { return true; }   // Fels (wie shadeUnderground)
	}
	return false;
}

bool isSolid(Layer l, int tileX, int tileY)
{
	if (!s_built) { return false; }
	Scope sc(l);
	if (!tileOnMap(gameWorld.map, tileX, tileY)) { return true; }
	return !openTileM(gameWorld.map, tileX, tileY);   // (11.12.) Lava ist kein Fels
}

void openSite(Layer under, int tileX, int tileY, int player, int rad, int revealRad)
{
	if (!s_built || under != modlayer::UNDERGROUND || !s_have[under.index()]) { return; }
	Scope sc(under);
	WorldMapState &m = gameWorld.map;
	const int W = m.width, H = m.height;
	if (tileX < MARGIN + 2 || tileY < MARGIN + 2 || tileX >= W - MARGIN - 2 || tileY >= H - MARGIN - 2) { return; }

	Palette pal;
	if (!pickPalette(pal)) { return; }

	auto isOpen = [&](int x, int y) { return openTileM(m, x, y); };   // (11.12.) Lava zaehlt als offen

	// Kammer rund um den Punkt
	std::vector<Pt> carved;
	for (int dy = -rad; dy <= rad; ++dy)
	{
		for (int dx = -rad; dx <= rad; ++dx)
		{
			// MF: die Aufzugskammer ist quadratisch (5x5 Bloecke zu je 2x2 Whixel um den Aufzug); kleine Kammern daher als volles Quadrat
			if (rad > 1 && dx * dx + dy * dy > rad * rad + rad / 2) { continue; }
			carved.push_back({ tileX + dx, tileY + dy });
		}
	}
	Grid g(W, H);
	for (int y = 0; y < H; ++y) { for (int x = 0; x < W; ++x) { if (isOpen(x, y)) { g.set(x, y); } } }
	for (const Pt &p : carved) { if (p.x >= MARGIN && p.y >= MARGIN && p.x < W - MARGIN && p.y < H - MARGIN) { g.set(p.x, p.y); } }
	// MF-treu: Gaenge entstehen nur durch Bohren (Bohrfahrzeug), nie von selbst.

	// Kacheln neu setzen (Hoehen nach der Eckpunkt-Regel)
	const uint32_t salt = planetSeed(under.planet()) ^ (static_cast<uint32_t>(under.kind()) * 977u);   // (11.12.) Tief-Untergrund eigenes Muster
	auto fresh = makeTiles(under, g, pal, salt);
	// nur die geaenderten Bereiche uebernehmen (Erkundungsstand u.a. bleibt)
	for (int y = 0; y < H; ++y)
	{
		for (int x = 0; x < W; ++x)
		{
			MAPTILE &dst = m.tiles[static_cast<size_t>(x) + static_cast<size_t>(y) * W];
			const MAPTILE &src = fresh[static_cast<size_t>(x) + static_cast<size_t>(y) * W];
			if (dst.texture != src.texture || dst.height != src.height)
			{
				dst.texture = src.texture;
				dst.height = src.height;
				mapNoteHeightChange(m, x, y);   // (30.11.) Sicht der Objekte im Untergrund nachziehen (frueher blieb sie beim Stand vor dem Freilegen)
			}
		}
	}
	// Bodentypen, Sperrkarten und Kontinente neu berechnen (Wegfindung braucht die Kontinente). Der Gefahrenkarten-Thread ist angehalten.
	if (!s_deferRefresh) { setupLayerWorld(m, true); } else { s_pendingRefresh = true; }
	// Schleier lichten: das Gelaende rund um den Punkt gilt fuer den Spieler (und Verbuendete) als erkundet
	if (player >= 0 && player < MAX_PLAYER_SLOTS && revealRad > 0)
	{
		for (int dy = -revealRad; dy <= revealRad; ++dy)
		{
			for (int dx = -revealRad; dx <= revealRad; ++dx)
			{
				if (dx * dx + dy * dy > revealRad * revealRad) { continue; }
				const int x = tileX + dx, y = tileY + dy;
				if (!tileOnMap(m, x, y)) { continue; }
				SET_TILE_VISIBLE(player, mapTile(m, x, y));
			}
		}
	}
	if (!s_deferRefresh)
	{
		initLighting(m, 0, 0, static_cast<UDWORD>(W), static_cast<UDWORD>(H));
		shadeUnderground(m, 0, 0, W, H);
	}
	markLayerDirty(under);
}

std::vector<int> s_drillLog;   // MOD (17.11.): gebohrte Untergrund-Felder in Reihenfolge (x, y, Spieler + 1000 x Planet, Aufdeckradius) - Spielstand

static bool drillOne(Layer under, int tileX, int tileY, int player, int revealRad, bool refresh)
{
	if (!s_built || under != modlayer::UNDERGROUND || !s_have[under.index()]) { return false; }
	Scope sc(under);
	WorldMapState &m = gameWorld.map;
	const int W = m.width, H = m.height;
	if (tileX < MARGIN || tileY < MARGIN || tileX >= W - MARGIN || tileY >= H - MARGIN) { return false; }
	auto isOpen = [&](int x, int y) { return openTileM(m, x, y); };   // (11.12.) Lava zaehlt als offen
	if (isOpen(tileX, tileY)) { return false; }
	Palette pal;
	if (!pickPalette(pal)) { return false; }
	const uint32_t salt = planetSeed(under.planet()) ^ (static_cast<uint32_t>(under.kind()) * 977u);   // (11.12.) Tief-Untergrund eigenes Muster
	const int planetD = under.planet();
	// das Feld selbst wird Boden (oder See/Lava, wenn es in einer Grotte liegt)
	{
		MAPTILE &t = m.tiles[static_cast<size_t>(tileX) + static_cast<size_t>(tileY) * W];
		const uint32_t hv = hash2(tileX / TILE_SPLIT, tileY / TILE_SPLIT, salt);   // (Kachel-Viertelung: eine Textur je Original-Kachel)
		t.texture = openTexture(pal, planetD, tileX, tileY, hv);
	}
	// Eckpunkte: tief, wenn irgendeines der vier angrenzenden Felder offen ist (gleiche Regel wie makeTiles)
	for (int cy = tileY; cy <= tileY + 1; ++cy)
	{
		for (int cx = tileX; cx <= tileX + 1; ++cx)
		{
			if (!tileOnMap(m, cx, cy)) { continue; }
			setTileHeight(m, cx, cy, cornerHeightM(m, planetD, cx, cy, hash2(cx, cy, salt)));   // (30.11.) meldet die Aenderung (Sicht)
		}
	}
	// (Wunsch 30.11.) Felsfelder ringsum, deren vier Eckpunkte jetzt alle auf Bodenhoehe liegen, sehen wie Boden aus - sie werden
	// auch Boden (gleiche Regel wie makeTiles), sonst bleibt ein scheinbarer Durchgang gesperrt
	for (int ny = tileY - 1; ny <= tileY + 1; ++ny)
	{
		for (int nx = tileX - 1; nx <= tileX + 1; ++nx)
		{
			if ((nx == tileX && ny == tileY) || nx < MARGIN || ny < MARGIN || nx >= W - MARGIN || ny >= H - MARGIN || isOpen(nx, ny)) { continue; }
			auto cornerLow = [&isOpen](int cx, int cy) { return isOpen(cx, cy) || isOpen(cx - 1, cy) || isOpen(cx, cy - 1) || isOpen(cx - 1, cy - 1); };
			if (cornerLow(nx, ny) && cornerLow(nx + 1, ny) && cornerLow(nx, ny + 1) && cornerLow(nx + 1, ny + 1))
			{
				MAPTILE &t = m.tiles[static_cast<size_t>(nx) + static_cast<size_t>(ny) * W];
				t.texture = openTexture(pal, planetD, nx, ny, hash2(nx / TILE_SPLIT, ny / TILE_SPLIT, salt));   // (Kachel-Viertelung: Original-Kachel)
			}
		}
	}
	if (refresh) { setupLayerWorld(m, true); }   // (11.12.) mit Wasserspiegel der Seen
	if (player >= 0 && player < MAX_PLAYER_SLOTS && revealRad > 0)
	{
		for (int dy = -revealRad; dy <= revealRad; ++dy)
		{
			for (int dx = -revealRad; dx <= revealRad; ++dx)
			{
				if (dx * dx + dy * dy > revealRad * revealRad) { continue; }
				const int x = tileX + dx, y = tileY + dy;
				if (tileOnMap(m, x, y)) { SET_TILE_VISIBLE(player, mapTile(m, x, y)); }
			}
		}
	}
	// (10.12.) an eine verborgene Kristallhoehle herangebohrt: die ganze Hoehle oeffnet sich und ist sofort erkundet
	int ox0 = tileX - 3, oy0 = tileY - 3, ox1 = tileX + 5, oy1 = tileY + 5;
	{
		const int planet = under.planet();
		std::vector<Pt> pocket, stack;
		std::vector<uint8_t> seen(static_cast<size_t>(W) * H, 0);
		for (int dy = -1; dy <= 1; ++dy)
		{
			for (int dx = -1; dx <= 1; ++dx)
			{
				const int x = tileX + dx, y = tileY + dy;
				if (!tileOnMap(m, x, y) || isOpen(x, y) || (crystalZone(planet, x, y) < CRYSTAL_POCKET && !liquidPocket(planet, x, y))) { continue; }
				stack.push_back({x, y});
				seen[static_cast<size_t>(x) + static_cast<size_t>(y) * W] = 1;
			}
		}
		while (!stack.empty() && pocket.size() < 600)
		{
			const Pt p = stack.back();
			stack.pop_back();
			pocket.push_back(p);
			const int nd[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
			for (const auto &d : nd)
			{
				const int x = p.x + d[0], y = p.y + d[1];
				if (!tileOnMap(m, x, y) || seen[static_cast<size_t>(x) + static_cast<size_t>(y) * W]) { continue; }
				seen[static_cast<size_t>(x) + static_cast<size_t>(y) * W] = 1;
				if (!isOpen(x, y) && (crystalZone(planet, x, y) >= CRYSTAL_POCKET || liquidPocket(planet, x, y))) { stack.push_back({x, y}); }
			}
		}
		if (!pocket.empty())
		{
			for (const Pt &p : pocket)
			{
				MAPTILE &t = m.tiles[static_cast<size_t>(p.x) + static_cast<size_t>(p.y) * W];
				t.texture = openTexture(pal, planet, p.x, p.y, hash2(p.x, p.y, salt));
			}
			for (const Pt &p : pocket)
			{
				for (int cy = p.y; cy <= p.y + 1; ++cy)
				{
					for (int cx = p.x; cx <= p.x + 1; ++cx)
					{
						if (!tileOnMap(m, cx, cy)) { continue; }
						setTileHeight(m, cx, cy, cornerHeightM(m, planet, cx, cy, hash2(cx, cy, salt)));
					}
				}
				if (player >= 0 && player < MAX_PLAYER_SLOTS)
				{
					for (int dy = -2; dy <= 2; ++dy) { for (int dx = -2; dx <= 2; ++dx) { if (tileOnMap(m, p.x + dx, p.y + dy)) { SET_TILE_VISIBLE(player, mapTile(m, p.x + dx, p.y + dy)); } } }
				}
				ox0 = std::min(ox0, p.x - 3); oy0 = std::min(oy0, p.y - 3); ox1 = std::max(ox1, p.x + 5); oy1 = std::max(oy1, p.y + 5);
			}
			setupLayerWorld(m, true);
			debug(LOG_INFO, "MOD Grotte (Kristall/See/Lava) geoeffnet: %zu Felder bei %d,%d", pocket.size(), tileX, tileY);
		}
	}
	initLighting(m, static_cast<UDWORD>(std::max(0, ox0)), static_cast<UDWORD>(std::max(0, oy0)),
	             static_cast<UDWORD>(std::min(W, ox1)), static_cast<UDWORD>(std::min(H, oy1)));
	shadeUnderground(m, ox0, oy0, ox1, oy1);
	markLayerDirty(under);
	s_drillLog.insert(s_drillLog.end(), {tileX, tileY, player + 1000 * under.planet() + (under.deep() ? 100000 : 0), revealRad});   // MOD (17.11.): fuer den Spielstand; (11.12.) + Tief-Untergrund
	return true;
}

bool drillTile(Layer under, int tileX, int tileY, int player, int revealRad)
{
	// MOD (Kachel-Viertelung): Gaenge so breit wie vorher - es wird immer die ganze Original-Kachel (TILE_SPLIT x TILE_SPLIT Feinfelder) frei
	if (TILE_SPLIT <= 1) { return drillOne(under, tileX, tileY, player, revealRad, true); }
	const int x0 = tileX - tileX % TILE_SPLIT, y0 = tileY - tileY % TILE_SPLIT;
	bool any = false;
	for (int y = y0; y < y0 + TILE_SPLIT; ++y)
	{
		for (int x = x0; x < x0 + TILE_SPLIT; ++x) { any = drillOne(under, x, y, player, revealRad, false) || any; }
	}
	if (any && s_built)
	{
		Scope sc(under);
		setupLayerWorld(gameWorld.map, true);   // (11.12.) mit Wasserspiegel der Seen
	}
	return any;
}

const std::vector<int> &drillLog()
{
	return s_drillLog;
}

bool asteroidFor(int x0, int y0, int w, int h, IslandModel &out)
{
	const std::vector<IslandShape> &lib = islandLibrary();
	int best = -1;
	float bestScore = 1e9f;
	for (size_t i = 0; i < lib.size(); ++i)
	{
		const IslandShape &s = lib[i];
		if (s.model.empty() || s.w <= 0 || s.h <= 0) { continue; }
		// aehnliches Seitenverhaeltnis, bevorzugt die MF-Plattformen
		const float a = static_cast<float>(w) / static_cast<float>(std::max(1, h)), b = static_cast<float>(s.w) / static_cast<float>(s.h);
		const float score = std::abs(std::log(a / b)) + (s.preferred ? 0.f : 0.4f);
		if (score < bestScore) { bestScore = score; best = static_cast<int>(i); }
	}
	if (best < 0) { return false; }
	const IslandShape &s = lib[static_cast<size_t>(best)];
	// eher etwas kleiner als die Plattform (die MF-Asteroiden ragen ueber ihre Plattform hinaus), Mitte auf die Mitte der Plattform
	const float f = 0.8f * std::min(static_cast<float>(w) / static_cast<float>(s.w), static_cast<float>(h) / static_cast<float>(s.h));
	const float cx = static_cast<float>(x0) + 0.5f * static_cast<float>(w), cy = static_cast<float>(y0) + 0.5f * static_cast<float>(h);
	out.model = s.model;
	out.rot = s.rot;
	out.scale = s.scale * f * static_cast<float>(TILE_UNITS) / static_cast<float>(DIST_TILE);   // Massstab gilt je Original-Kachel
	out.worldX = static_cast<int>((cx - (0.5f * static_cast<float>(s.w) - s.ox) * f) * static_cast<float>(TILE_UNITS));
	out.worldY = static_cast<int>((cy - (0.5f * static_cast<float>(s.h) - s.oy) * f) * static_cast<float>(TILE_UNITS));
	return true;
}

bool asteroidForCells(int x0, int y0, int w, int h, const std::vector<uint8_t> &cells, IslandModel &out)
{
	const std::vector<IslandShape> &lib = islandLibrary();
	if (cells.size() == static_cast<size_t>(w) * static_cast<size_t>(h))
	{
		for (const IslandShape &s : lib)
		{
			if (s.model.empty() || s.w <= 0 || s.h <= 0) { continue; }
			// Felder der Form ohne leeren Rand (die Formen in mf/islands.txt haben einen Rand aus Leere)
			int sx0 = s.w, sy0 = s.h, sx1 = -1, sy1 = -1;
			for (int y = 0; y < s.h; ++y)
			{
				for (int x = 0; x < s.w; ++x)
				{
					if (s.t[static_cast<size_t>(x) + static_cast<size_t>(y) * static_cast<size_t>(s.w)] < 0) { continue; }
					sx0 = std::min(sx0, x); sy0 = std::min(sy0, y); sx1 = std::max(sx1, x); sy1 = std::max(sy1, y);
				}
			}
			if (sx1 < 0) { continue; }
			const int tw = sx1 - sx0 + 1, th = sy1 - sy0 + 1;
			if (w % tw != 0 || h % th != 0 || w / tw != h / th) { continue; }
			const int k = w / tw;
			if (k < 1 || k > 8) { continue; }
			bool same = true;
			for (int y = 0; y < h && same; ++y)
			{
				for (int x = 0; x < w && same; ++x)
				{
					const bool want = s.t[static_cast<size_t>(sx0 + x / k) + static_cast<size_t>(sy0 + y / k) * static_cast<size_t>(s.w)] >= 0;
					same = (cells[static_cast<size_t>(x) + static_cast<size_t>(y) * static_cast<size_t>(w)] != 0) == want;
				}
			}
			if (!same) { continue; }
			// wie im Orbit (Modell, Drehung, Lage zur Form), nur k-fach gross
			out.model = s.model;
			out.rot = s.rot;
			out.scale = s.scale * static_cast<float>(k) * static_cast<float>(TILE_UNITS) / static_cast<float>(DIST_TILE);   // Massstab gilt je Original-Kachel
			out.worldX = static_cast<int>((static_cast<float>(x0) + (s.ox - static_cast<float>(sx0)) * static_cast<float>(k)) * static_cast<float>(TILE_UNITS));
			out.worldY = static_cast<int>((static_cast<float>(y0) + (s.oy - static_cast<float>(sy0)) * static_cast<float>(k)) * static_cast<float>(TILE_UNITS));
			return true;
		}
	}
	debug(LOG_INFO, "MOD Weltraum: Plattform %d,%d %dx%d ohne passende MF-Form", x0, y0, w, h);
	return asteroidFor(x0, y0, w, h, out);
}

int platformTile(int x, int y)
{
	static int shapeIdx = -2;
	const std::vector<IslandShape> &lib = islandLibrary();
	if (shapeIdx == -2)
	{
		shapeIdx = -1;
		size_t area = 0;
		for (size_t i = 0; i < lib.size(); ++i)
		{
			if (!lib[i].preferred) { continue; }
			const size_t a = static_cast<size_t>(lib[i].w) * static_cast<size_t>(lib[i].h);
			if (a > area) { area = a; shapeIdx = static_cast<int>(i); }
		}
	}
	if (shapeIdx < 0 || static_cast<size_t>(shapeIdx) >= lib.size()) { return -1; }
	const IslandShape &s = lib[static_cast<size_t>(shapeIdx)];
	auto usable = [&](int v) { return v >= 0 && MOD_TILE_ISLAND0 + v < MOD_TILE_MAX && !modExtCliff[MOD_TILE_ISLAND0 + v - MOD_TILE_VOID]; };
	// Muster aus dem Inneren der Plattform (Rand-Kacheln haben Kanten): Ausschnitt um die Mitte, gespiegelt fortgesetzt
	const int iw = std::max(1, s.w / 2), ih = std::max(1, s.h / 2);
	const int bx = s.w / 4, by = s.h / 4;
	auto mirror = [](int v, int n) { const int p = v % (2 * n); return p < n ? p : 2 * n - 1 - p; };
	const int sx = bx + mirror(std::abs(x), iw), sy = by + mirror(std::abs(y), ih);
	const int v = s.t[static_cast<size_t>(std::min(sx, s.w - 1)) + static_cast<size_t>(std::min(sy, s.h - 1)) * static_cast<size_t>(s.w)];
	if (usable(v)) { return v; }
	const int c = s.t[static_cast<size_t>(s.w / 2) + static_cast<size_t>(s.h / 2) * static_cast<size_t>(s.w)];
	return usable(c) ? c : -1;
}

const std::vector<IslandModel> &orbitIslandModels()
{
	return s_islandModels[s_view.planet()];
}

bool orbitFloorColour(int x, int y, uint8_t rgb[3])
{
	if (resident() != modlayer::ORBIT || s_floorRgb[s_resident.planet()].empty()) { return false; }
	x = std::clamp(x, 0, s_floorW - 1);
	y = std::clamp(y, 0, s_floorH - 1);
	const uint8_t *c = &s_floorRgb[s_resident.planet()][(static_cast<size_t>(x) + static_cast<size_t>(y) * s_floorW) * 3];
	rgb[0] = c[0]; rgb[1] = c[1]; rgb[2] = c[2];
	return true;
}

void reset()
{
	if (s_built && s_resident != modlayer::HOME)
	{
		s_scopeDepth = 0;
		bring(modlayer::HOME);
	}
	if (s_parked)
	{
		mapDangerSerializeEnd(true);
		s_parked = false;
	}
	s_drillLog.clear();      // MOD 17.11. (Spielstand)
	for (int p = 0; p < modlayer::MAX_PLANETS; ++p)
	{
		s_floorRgb[p].clear();      // MOD 17.11.
		s_floorBase[p].clear();
		s_floorStamp[p] = 0;
		s_islandModels[p].clear();  // MOD 16.11. 22:58
	}
	s_floorW = s_floorH = 0;
	freeSlots();
	s_built = false;
	s_failed = false;
	s_resident = modlayer::HOME;
	s_view = modlayer::HOME;
	s_dirtyView = false;
	for (int i = 0; i < NL; ++i) { s_terrain[i].reset(); s_stale[i] = false; s_pendingDirty[i].clear(); s_terrainUse[i] = 0; }
	s_useClock = 0;
	s_scopeDepth = 0;
	s_w = s_h = 0;
	s_mapName.clear();
	s_seed = 0;
	s_deferRefresh = false;
	s_pendingRefresh = false;
	s_homesDone = false;
}

/// (10.12.) Kristallhoehlen im Fels - siehe modlayermap.h
float crystalZone(int planet, int tileX, int tileY)
{
	return crystalZoneImpl(planet, tileX, tileY);
}

/// (11.12.) Seen, Fluesse, Lava - siehe modlayermap.h. Seen haben Vorrang; Lava nie neben einem See.
Liquid liquidAt(int planet, int tileX, int tileY)
{
	if (s_w <= 0 || liquidMargin(tileX, tileY)) { return LIQ_NONE; }
	const float lz = lakeZone(planet, tileX, tileY);
	if (lz >= LAKE_IN) { return LIQ_LAKE; }
	if (lz >= 0.5f && riverLine(planet, tileX, tileY, 0x51A3u) >= RIVER_IN) { return LIQ_LAKE; }   // Fluss: nur in Seenaehe, muendet in ihn
	if (lz >= 0.6f) { return LIQ_NONE; }
	const float vz = lavaZone(planet, tileX, tileY);
	if (vz >= LAVA_IN) { return LIQ_LAVA; }
	if (vz >= 0.55f && riverLine(planet, tileX, tileY, 0x7A3Cu) >= RIVER_IN + 0.005f) { return LIQ_LAVA; }
	return LIQ_NONE;
}

bool isLavaTile(int tileX, int tileY)
{
	const WorldMapState &m = gameWorld.map;
	return tileOnMap(m, tileX, tileY) && TileNumber_tile(mapTile(m, tileX, tileY)->texture) == MOD_TILE_LAVA;
}

}
