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

int modTileUndergroundRank(int tileNo);   // map.cpp (30.11.)

namespace modlayermap
{

namespace
{

constexpr int NL = 3;

/// Was zu einer Karte gehoert und beim Umschalten den Platz wechselt. Breite/Hoehe sind in allen Ebenen gleich.
struct Slot
{
	std::unique_ptr<MAPTILE[]> tiles;
	std::array<std::unique_ptr<uint8_t[]>, AUX_MAX> blockMap;
	std::array<std::unique_ptr<uint8_t[]>, MAX_PLAYERS + AUX_MAX> auxMap;
	WorldScrollLimits scroll;
};

Slot s_slot[NL];            // Zwischenspeicher; der Eintrag der aktiven Ebene ist leer
Layer s_resident = modlayer::SURFACE;
Layer s_view = modlayer::SURFACE;
bool s_built = false;
bool s_failed = false;      // Erzeugen nicht moeglich (z.B. keine Felswand-Kachel im Tileset): nicht jedes Mal neu versuchen
bool s_parked = false;      // Gefahrenkarten-Thread angehalten (solange die Oberflaeche nicht aktiv ist)
bool s_dirtyView = false;   // Gelaende der angezeigten Ebene neu aufbauen
// MOD (Nutzer 03.12. "Die Ladezeit zwischen den Ebenen muss ... instant gehen"): jede Ebene behaelt ihren aufgebauten Gelaende-Zustand
TerrainRenderStatePtr s_terrain[NL];
bool s_stale[NL] = {};                               // Karte der Ebene wurde umgebaut, waehrend sie nicht angezeigt war: neu aufbauen
std::vector<std::pair<int, int>> s_pendingDirty[NL]; // einzelne geaenderte Felder einer nicht angezeigten Ebene (beim Einsetzen nachholen)
constexpr size_t MAX_PENDING_DIRTY = 4096;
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
		debug(LOG_ERROR, "modlayermap: Gelaende der Ebene %d konnte nicht aufgebaut werden", static_cast<int>(s_resident));
	}
}

/// Gelaende der angezeigten Ebene einsetzen: der aufgehobene Zustand, sonst neu aufbauen
void showView()
{
	const int v = static_cast<int>(s_view);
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
	else { s_stale[static_cast<int>(l)] = true; s_pendingDirty[static_cast<int>(l)].clear(); }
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
	}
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
	return low ? 8 : static_cast<int32_t>(150u + (hv >> 8) % 12u);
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
			if (t->height > 64)
			{
				t->illumination = 8;
				t->ambientOcclusion = 0;
			}
			else
			{
				constexpr float f = 0.8f;   // Grundhelligkeit des Bodens fern jeder Lampe (MF-Bild: ~75 % der Helligkeit an der Einheit)
				t->illumination = static_cast<uint8_t>(std::min(255.f, t->illumination * f));
				t->ambientOcclusion = static_cast<uint8_t>(std::clamp(t->ambientOcclusion * f, 1.f, 254.f));   // die Gelaende-Lichtkarte nutzt diesen Wert
			}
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

std::vector<IslandModel> s_islandModels;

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
bool genOrbitGridMF(Grid &g, Rng &r)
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
			s_islandModels.push_back(m);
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

void genOrbitGrid(Grid &g, Rng &r)
{
	s_islandModels.clear();
	if (!genOrbitGridMF(g, r))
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
			}
			else
			{
				// Orbit wie in MF: Inseln und Leere liegen auf derselben Hoehe (eben, keine Rampen zum Boden). Unter der Leere-Kachel
				// (256) zeichnen die Terrain-Shader tief unten den Planetenboden; die Inseln selbst sind die MF-Asteroiden (display3d).
				(void)low;
				t.height = 1040;
			}
			t.texture = isOpenTile ? floorTexture(pal, x, y, hv) : rockTexture(pal, x, y, hv);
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
std::vector<uint8_t> s_floorRgb;
std::vector<uint8_t> s_floorBase;   // (17.11.) nur Gelaende - s_floorRgb = Gelaende + Basis (refreshOrbitBase)
unsigned s_floorStamp = 0;
int s_floorW = 0;
int s_floorH = 0;

void computeOrbitFloor()
{
	const WorldMapState &m = gameWorld.map;   // hier noch die Oberflaechenkarte (ensureWorlds)
	const int W = m.width, H = m.height;
	s_floorW = W; s_floorH = H;
	s_floorRgb.assign(static_cast<size_t>(W) * static_cast<size_t>(H) * 3, 0);
	auto hgt = [&](int x, int y) -> int {
		x = std::clamp(x, 0, W - 1); y = std::clamp(y, 0, H - 1);
		return m.tiles[static_cast<size_t>(x) + static_cast<size_t>(y) * W].height;
	};
	for (int y = 0; y < H; ++y)
	{
		for (int x = 0; x < W; ++x)
		{
			const MAPTILE &t = m.tiles[static_cast<size_t>(x) + static_cast<size_t>(y) * W];
			const PIELIGHT c = radarTileColour(TileNumber_tile(t.texture));
			// Licht von links oben: Hang zur Sonne heller, abgewandt dunkler (wie auf einem Satellitenbild)
			const float slope = static_cast<float>(hgt(x - 1, y - 1) - hgt(x + 1, y + 1)) / static_cast<float>(2 * TILE_UNITS);
			const float k = std::clamp(1.f + slope * 0.9f, 0.6f, 1.35f);
			uint8_t *o = &s_floorRgb[(static_cast<size_t>(x) + static_cast<size_t>(y) * W) * 3];
			o[0] = static_cast<uint8_t>(std::clamp(static_cast<float>(c.byte.r) * k, 0.f, 255.f));
			o[1] = static_cast<uint8_t>(std::clamp(static_cast<float>(c.byte.g) * k, 0.f, 255.f));
			o[2] = static_cast<uint8_t>(std::clamp(static_cast<float>(c.byte.b) * k, 0.f, 255.f));
		}
	}
	s_floorBase = s_floorRgb;
	s_floorStamp = 0;
}

// MOD (Wunsch 17.11. 15:46 Punkt 12: "Orbit: verschwommenes Bild der Basis"): im Planetenboden unter den Orbit-Inseln erscheinen die
// Gebaeude der Oberflaeche als helle Betonflecken (eigene und verbuendete, und alle, die der Spieler gesehen hat) - mit leichtem Ton der
// Spielerfarbe, Kraftwerke/Fabriken mit warmem Licht. Die Terrain-Shader zeichnen den Boden ohnehin weich; alle 4 s neu (nur Anzeige).
void refreshOrbitBase()
{
	if (s_floorBase.empty() || s_floorW <= 0) { return; }
	s_floorRgb = s_floorBase;
	const int W = s_floorW, H = s_floorH;
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		const PIELIGHT pc = pal_GetTeamColour(getPlayerColour(p));
		for (const STRUCTURE *s : gameWorld.objects.structures[p])
		{
			if (s->died || modlayer::layerOf(s) != modlayer::SURFACE || s->isMobileCore()) { continue; }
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
					uint8_t *o = &s_floorRgb[(static_cast<size_t>(x) + static_cast<size_t>(y) * W) * 3];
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
	for (uint8_t &c : s_floorRgb) { c = static_cast<uint8_t>(static_cast<float>(c) * keep); }
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (const STRUCTURE *s : gameWorld.objects.structures[p])
		{
			if (s->died || s->status != SS_BUILT || modlayer::layerOf(s) != modlayer::SURFACE || s->isMobileCore()) { continue; }
			const bool known = selectedPlayer < MAX_PLAYERS && (aiCheckAlliances(p, selectedPlayer) || s->visible[selectedPlayer] > 0);
			const STRUCTURE_TYPE ty = s->pStructureType->type;
			if (!known || ty == REF_WALL || ty == REF_WALLCORNER || ty == REF_DEFENSE) { continue; }
			const int x = map_coord(s->pos.x), y = map_coord(s->pos.y);
			if (x < 0 || y < 0 || x >= W || y >= H) { continue; }
			const bool big = ty == REF_POWER_GEN || ty == REF_FACTORY || ty == REF_CYBORG_FACTORY || ty == REF_VTOL_FACTORY || ty == REF_HQ || ty == REF_RESEARCH;
			const float a = nk * (big ? 0.95f : 0.6f);
			uint8_t *o = &s_floorRgb[(static_cast<size_t>(x) + static_cast<size_t>(y) * W) * 3];
			o[0] = static_cast<uint8_t>(o[0] * (1.f - a) + 255.f * a);
			o[1] = static_cast<uint8_t>(o[1] * (1.f - a) + 196.f * a);
			o[2] = static_cast<uint8_t>(o[2] * (1.f - a) + 80.f * a);
		}
	}
}

bool buildLayer(Layer layer, const Palette &pal, uint32_t seed)
{
	const int W = s_w, H = s_h;
	Rng r(seed ^ (layer == modlayer::UNDERGROUND ? 0xA5A5A5A5u : 0x5A5A5A5Au));
	// MOD (Kachel-Viertelung): Gaenge, Kammern und Inseln werden in Original-Kacheln erzeugt und dann auf das Feinraster vergroessert,
	// damit sie in der Welt so gross bleiben wie vorher
	constexpr int S = TILE_SPLIT;
	const int CW = (W + S - 1) / S, CH = (H + S - 1) / S;
	Grid g(CW, CH);
	// MF-treu: der Untergrund beginnt als massiver Fels (leeres Raster); Gaenge entstehen nur durch Bohren, eine kleine Kammer legt der
	// Schacht frei (openSite). Der fruehere Zufalls-Hoehlengenerator und die automatische Gang-Anbindung sind entfernt.
	if (layer != modlayer::UNDERGROUND) { genOrbitGrid(g, r); computeOrbitFloor(); }

	WorldMapState tmp;
	tmp.width = W;
	tmp.height = H;
	tmp.tiles = makeTiles(layer, g, pal, seed ^ (static_cast<uint32_t>(layer) * 977u));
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
	if (!mapSetupLayerWorld(tmp))
	{
		return false;
	}
	Slot &s = s_slot[layer];
	s.tiles = std::move(tmp.tiles);
	for (size_t i = 0; i < s.blockMap.size(); ++i) { s.blockMap[i] = std::move(tmp.blockMap[i]); }
	for (size_t i = 0; i < s.auxMap.size(); ++i) { s.auxMap[i] = std::move(tmp.auxMap[i]); }
	s.scroll = tmp.scroll;
	return true;
}

void freeSlots()
{
	for (int i = 0; i < NL; ++i) { s_slot[i] = Slot(); }
}

} // namespace

bool isRasterTile(unsigned tile)
{
	for (const auto &r : s_rasterRange)
	{
		if (tile >= r.first && tile < r.second) { return true; }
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
	if (!s_built || l == s_resident) { return; }
	if (s_resident == modlayer::SURFACE)
	{
		// Der Gefahrenkarten-Thread liest gameWorld.map.auxMap: vor dem Wegschalten der Oberflaeche anhalten
		s_parked = mapDangerSerializeBegin();
	}
	Slot tmp;
	takeFromWorld(tmp);
	putIntoWorld(s_slot[l]);
	s_slot[s_resident] = std::move(tmp);
	s_resident = l;
	if (l == modlayer::SURFACE && s_parked)
	{
		mapDangerSerializeEnd(true);
		s_parked = false;
	}
}

Scope::Scope(Layer l) : prev_(s_resident), active_(false)
{
	if (!s_built || l == s_resident) { return; }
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
	if (s_resident != modlayer::SURFACE) { return false; }
	if (modspacemap::active())
	{
		// (02.12.) Weltraumkarten sind selbst der Weltraum: kein Untergrund, kein Wolken-Orbit
		debug(LOG_INFO, "modlayermap: Weltraumkarte - keine Untergrund-/Orbit-Ebene");
		s_failed = true;
		return false;
	}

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

	if (!buildLayer(modlayer::UNDERGROUND, pal, seed) || !buildLayer(modlayer::ORBIT, pal, seed))
	{
		debug(LOG_ERROR, "modlayermap: Zusatzkarten konnten nicht erzeugt werden");
		freeSlots();
		s_failed = true;
		return false;
	}
	s_built = true;

	// Beleuchtung der neuen Karten (liest die aktive Karte, darum kurz hineinschalten)
	for (const Layer l : { modlayer::UNDERGROUND, modlayer::ORBIT })
	{
		Scope sc(l);
		initLighting(gameWorld.map, 0, 0, gameWorld.map.width, gameWorld.map.height);
		if (l == modlayer::UNDERGROUND) { shadeUnderground(gameWorld.map, 0, 0, gameWorld.map.width, gameWorld.map.height); }
		preProcessVisibility(gameWorld.map);
	}
	debug(LOG_INFO, "modlayermap: Untergrund- und Orbit-Karte erzeugt (%d x %d, Startwert %08X)", s_w, s_h, seed);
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
	if (s_pendingRefresh)
	{
		s_pendingRefresh = false;
		Scope sc(modlayer::UNDERGROUND);
		mapSetupLayerWorld(gameWorld.map);
		initLighting(gameWorld.map, 0, 0, gameWorld.map.width, gameWorld.map.height);
		shadeUnderground(gameWorld.map, 0, 0, gameWorld.map.width, gameWorld.map.height);
	}
}

void setView(Layer l)
{
	if (!s_built)
	{
		s_view = modlayer::SURFACE;
		return;
	}
	if (s_scopeDepth > 0) { return; }   // nicht innerhalb der Spielschleife umbauen
	if (l == s_view && l == s_resident) { return; }
	// (03.12.) Gelaende der bisher angezeigten Ebene aufheben (statt beim Zurueckwechseln neu aufzubauen)
	if (s_resident == s_view)
	{
		TerrainRenderStatePtr st = terrainTakeState(gameWorld.map);
		if (st && !s_dirtyView) { s_terrain[static_cast<int>(s_view)] = std::move(st); }
	}
	s_view = l;
	bring(l);
	showView();
}

bool interceptTileDirty(int tileX, int tileY)
{
	if (!s_built || s_resident == s_view) { return false; }
	const int r = static_cast<int>(s_resident);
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
	s_stale[static_cast<int>(s_resident)] = true;
	s_pendingDirty[static_cast<int>(s_resident)].clear();
	return true;
}

void tick()
{
	if (s_built && s_dirtyView && s_scopeDepth == 0) { rebuildDisplay(); }
	if (s_built && s_view == modlayer::ORBIT && (s_floorStamp == 0 || realTime - s_floorStamp > 4000))   // (17.11.) Basis im Planetenboden
	{
		s_floorStamp = std::max(1u, realTime);
		refreshOrbitBase();
	}
}

int32_t heightAt(Layer l, int worldX, int worldY)
{
	if (!s_built || l == s_resident) { return map_Height(gameWorld.map, worldX, worldY); }
	// fremde Karte kurz hineinschalten
	Scope sc(l);
	return map_Height(gameWorld.map, worldX, worldY);
}

bool isSolid(Layer l, int tileX, int tileY)
{
	if (!s_built) { return false; }
	Scope sc(l);
	if (!tileOnMap(gameWorld.map, tileX, tileY)) { return true; }
	return terrainType(mapTile(gameWorld.map, tileX, tileY)) == TER_CLIFFFACE;
}

void openSite(int tileX, int tileY, int player, int rad, int revealRad)
{
	if (!s_built) { return; }
	Scope sc(modlayer::UNDERGROUND);
	WorldMapState &m = gameWorld.map;
	const int W = m.width, H = m.height;
	if (tileX < MARGIN + 2 || tileY < MARGIN + 2 || tileX >= W - MARGIN - 2 || tileY >= H - MARGIN - 2) { return; }

	Palette pal;
	if (!pickPalette(pal)) { return; }

	auto isOpen = [&](int x, int y) {
		return tileOnMap(m, x, y) && terrainType(mapTile(m, x, y)) != TER_CLIFFFACE;
	};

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
	const uint32_t salt = s_seed ^ (static_cast<uint32_t>(modlayer::UNDERGROUND) * 977u);
	auto fresh = makeTiles(modlayer::UNDERGROUND, g, pal, salt);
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
	if (!s_deferRefresh) { mapSetupLayerWorld(m); } else { s_pendingRefresh = true; }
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
	markLayerDirty(modlayer::UNDERGROUND);
}

std::vector<int> s_drillLog;   // MOD (17.11.): gebohrte Untergrund-Felder in Reihenfolge (x, y, Spieler, Aufdeckradius) - Spielstand

static bool drillOne(int tileX, int tileY, int player, int revealRad, bool refresh)
{
	if (!s_built) { return false; }
	Scope sc(modlayer::UNDERGROUND);
	WorldMapState &m = gameWorld.map;
	const int W = m.width, H = m.height;
	if (tileX < MARGIN || tileY < MARGIN || tileX >= W - MARGIN || tileY >= H - MARGIN) { return false; }
	auto isOpen = [&](int x, int y) {
		return tileOnMap(m, x, y) && terrainType(mapTile(m, x, y)) != TER_CLIFFFACE;
	};
	if (isOpen(tileX, tileY)) { return false; }
	Palette pal;
	if (!pickPalette(pal)) { return false; }
	const uint32_t salt = s_seed ^ (static_cast<uint32_t>(modlayer::UNDERGROUND) * 977u);
	// das Feld selbst wird Boden
	{
		MAPTILE &t = m.tiles[static_cast<size_t>(tileX) + static_cast<size_t>(tileY) * W];
		const uint32_t hv = hash2(tileX / TILE_SPLIT, tileY / TILE_SPLIT, salt);   // (Kachel-Viertelung: eine Textur je Original-Kachel)
		t.texture = floorTexture(pal, tileX / TILE_SPLIT, tileY / TILE_SPLIT, hv);
	}
	// Eckpunkte: tief, wenn irgendeines der vier angrenzenden Felder offen ist (gleiche Regel wie makeTiles)
	for (int cy = tileY; cy <= tileY + 1; ++cy)
	{
		for (int cx = tileX; cx <= tileX + 1; ++cx)
		{
			if (!tileOnMap(m, cx, cy)) { continue; }
			const bool low = isOpen(cx, cy) || isOpen(cx - 1, cy) || isOpen(cx, cy - 1) || isOpen(cx - 1, cy - 1);
			const uint32_t hv = hash2(cx, cy, salt);
			setTileHeight(m, cx, cy, undergroundHeight(low, hv));   // (30.11.) meldet die Aenderung (Sicht)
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
				t.texture = floorTexture(pal, nx / TILE_SPLIT, ny / TILE_SPLIT, hash2(nx / TILE_SPLIT, ny / TILE_SPLIT, salt));   // (Kachel-Viertelung: Original-Kachel)
			}
		}
	}
	if (refresh) { mapSetupLayerWorld(m); }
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
	initLighting(m, static_cast<UDWORD>(std::max(0, tileX - 3)), static_cast<UDWORD>(std::max(0, tileY - 3)),
	             static_cast<UDWORD>(std::min(W, tileX + 5)), static_cast<UDWORD>(std::min(H, tileY + 5)));
	shadeUnderground(m, tileX - 3, tileY - 3, tileX + 5, tileY + 5);
	markLayerDirty(modlayer::UNDERGROUND);
	s_drillLog.insert(s_drillLog.end(), {tileX, tileY, player, revealRad});   // MOD (17.11.): fuer den Spielstand
	return true;
}

bool drillTile(int tileX, int tileY, int player, int revealRad)
{
	// MOD (Kachel-Viertelung): Gaenge so breit wie vorher - es wird immer die ganze Original-Kachel (TILE_SPLIT x TILE_SPLIT Feinfelder) frei
	if (TILE_SPLIT <= 1) { return drillOne(tileX, tileY, player, revealRad, true); }
	const int x0 = tileX - tileX % TILE_SPLIT, y0 = tileY - tileY % TILE_SPLIT;
	bool any = false;
	for (int y = y0; y < y0 + TILE_SPLIT; ++y)
	{
		for (int x = x0; x < x0 + TILE_SPLIT; ++x) { any = drillOne(x, y, player, revealRad, false) || any; }
	}
	if (any && s_built)
	{
		Scope sc(modlayer::UNDERGROUND);
		mapSetupLayerWorld(gameWorld.map);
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
	return s_islandModels;
}

bool orbitFloorColour(int x, int y, uint8_t rgb[3])
{
	if (resident() != modlayer::ORBIT || s_floorRgb.empty()) { return false; }
	x = std::clamp(x, 0, s_floorW - 1);
	y = std::clamp(y, 0, s_floorH - 1);
	const uint8_t *c = &s_floorRgb[(static_cast<size_t>(x) + static_cast<size_t>(y) * s_floorW) * 3];
	rgb[0] = c[0]; rgb[1] = c[1]; rgb[2] = c[2];
	return true;
}

void reset()
{
	if (s_built && s_resident != modlayer::SURFACE)
	{
		s_scopeDepth = 0;
		bring(modlayer::SURFACE);
	}
	if (s_parked)
	{
		mapDangerSerializeEnd(true);
		s_parked = false;
	}
	s_drillLog.clear();      // MOD 17.11. (Spielstand)
	s_floorRgb.clear();      // MOD 17.11.
	s_floorBase.clear();
	s_floorStamp = 0;
	s_islandModels.clear();  // MOD 16.11. 22:58
	s_floorW = s_floorH = 0;
	freeSlots();
	s_built = false;
	s_failed = false;
	s_resident = modlayer::SURFACE;
	s_view = modlayer::SURFACE;
	s_dirtyView = false;
	for (int i = 0; i < NL; ++i) { s_terrain[i].reset(); s_stale[i] = false; s_pendingDirty[i].clear(); }
	s_scopeDepth = 0;
	s_w = s_h = 0;
	s_mapName.clear();
	s_seed = 0;
	s_deferRefresh = false;
	s_pendingRefresh = false;
	s_homesDone = false;
}

}
