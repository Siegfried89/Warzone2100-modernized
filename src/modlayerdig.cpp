// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Bohrfahrzeug (siehe modlayerdig.h)

#include "modlayerdig.h"
#include "modbeam.h"
#include "modrubble.h"
#include "modweapvar.h"

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/sound/audio.h"

#include "action.h"
#include "droid.h"
#include "display3d.h"
#include "effects.h"
#include "fpath.h"
#include "lighting.h"
#include "terrain.h"
#include "game_world.h"
#include "map.h"
#include "modlayer.h"
#include "modlayermap.h"
#include "modclock.h"
#include "modcontrol.h"
#include "multiplay.h"
#include "order.h"
#include "orderdef.h"
#include "stats.h"

#include <cstdlib>
#include <deque>
#include <map>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>

namespace modlayerdig
{
namespace
{
constexpr unsigned DIG_MS = 2000 / TILE_SPLIT;   // Bohrzeit je Feld (Kachel-Viertelung: je Feinfeld anteilig)
// (Nutzer 10.12. 22:26 "Bohrer: ... Die sollen tatsaechlich alle zum Bohren sein"): neben dem Bohrfahrzeug (DrillRig) bohren auch die
// Rock-Raiders-Fahrzeuge mit Bohrern (Granite Grinder, Chrome Crusher, Doppelbohrer) und alles mit einem Minenlaser
enum DrillKind { DK_NONE = 0, DK_RIG, DK_PARTS, DK_LASER };

int miningLaserSlot(const DROID *d)
{
	for (unsigned i = 0; i < d->numWeaps; ++i)
	{
		if (d->asWeaps[i].nStat == 0) { continue; }
		if (asWeaponStats[d->asWeaps[i].nStat].id.startsWith("ModRRMiningLaser")) { return static_cast<int>(i); }
		// Waffen-Variante aus der Hull Forge (Wirkung = Strahl-Laser, Modell = Minenlaser)
		const unsigned sk = modweapvar::skin(d, static_cast<int>(i));
		const int mi = sk != 0 ? modweapvar::modelIndex(sk) : -1;
		if (mi > 0 && static_cast<size_t>(mi) < asWeaponStats.size() && asWeaponStats[static_cast<size_t>(mi)].id.startsWith("ModRRMiningLaser")) { return static_cast<int>(i); }
	}
	return -1;
}

DrillKind drillKind(const DROID *d)
{
	if (d == nullptr || d->died) { return DK_NONE; }
	const CONSTRUCT_STATS *cs = d->getConstructStats();
	if (cs != nullptr && cs->id.toStdString() == "DrillRig") { return DK_RIG; }
	const BODY_STATS *b = d->getBodyStats();
	if (b != nullptr && (b->id.contains("RRGraniteGrinder") || b->id.contains("RRChromeCrusher") || b->id.contains("RRTwinDrill"))) { return DK_PARTS; }
	return miningLaserSlot(d) >= 0 ? DK_LASER : DK_NONE;
}

/// Bohrzeit je Feld: Doppelbohrer am schnellsten, der kleine rote Minenlaser am langsamsten
unsigned digMs(const DROID *d)
{
	const BODY_STATS *b = d->getBodyStats();
	switch (drillKind(d))
	{
	case DK_PARTS:
		if (b != nullptr && b->id.contains("RRTwinDrill")) { return 1300 / TILE_SPLIT; }   // Kachel-Viertelung: je Feinfeld anteilig
		if (b != nullptr && b->id.contains("RRChromeCrusher")) { return 1500 / TILE_SPLIT; }
		return 1700 / TILE_SPLIT;
	case DK_LASER:
	{
		const int slot = miningLaserSlot(d);
		return ((slot >= 0 && asWeaponStats[d->asWeaps[slot].nStat].id.contains("Heavy")) ? 1600 : 2400) / TILE_SPLIT;
	}
	default: return DIG_MS;
	}
}
constexpr int REVEAL_RAD = 4 * TILE_SPLIT;   // Original-Kacheln -> Raster
constexpr int PLUNGE_DEPTH = 3 * TILE_SPLIT;   // ab so vielen Klippenfeldern am Stueck bohrt sich das Fahrzeug in den Untergrund

struct Goal
{
	unsigned player = 0;
	Vector2i tile{0, 0};
	bool digging = false;
	Vector2i digTile{0, 0};
	unsigned digUntil = 0;
	std::deque<Vector2i> route;   // weitere Ziele (Shift+Rechtsklick), nacheinander angebohrt
	bool surface = false;         // Oberflaeche: das Fahrzeug bohrt sich durch Klippen zu einem sonst unerreichbaren Ziel
	int depth = 0;                // Klippenfelder am Stueck, die schon durchbohrt wurden
	std::vector<Vector2i> bored;  // schon durchbohrte Felder dieser Fahrt (zaehlen weiter als "am Stueck")
	Vector2i lastTile{-1, -1};    // Standfeld beim letzten Fahrversuch
	int stuck = 0;                // Fahrversuche ohne Fortschritt (unerreichbares Zwischenfeld): nach einigen gibt das Fahrzeug auf
};

std::map<uint32_t, Goal> s_goals;

// (Wunsch 30.11. 18:31 "Button fuer selbstaendiges Bohren. Der Bohrer graebt nun selbst Wege und verbindet sie, macht daraus groessere
// Lichtungen, graebt dann tiefere Wege"): Zweitbefehl DSO_FULLAUTO an einem Bohrfahrzeug = selbstaendig bohren. Hat es nichts zu tun, plant
// es im Untergrund selbst den naechsten Abschnitt: 1. andere Hoehlen in der Naehe anbinden, 2. abwechselnd weiter hinaus graben (die Gaenge
// werden mit jeder Runde laenger, weg vom Startpunkt) und an ihrem Ende eine Lichtung (3x3, jede zweite 5x5) freilegen.
// Nur aus Spielzustand, feste Reihenfolge (auf allen Rechnern gleich); Stand im Spielstand (saveFull 40-42).
struct AutoState
{
	int step = 0;
	Vector2i anchor{-1, -1};   // Startfeld des selbstaendigen Bohrens (weiter hinaus = weg von hier)
};
std::map<uint32_t, AutoState> s_auto;

/// (Wunsch 30.11. "waehrend des Bohrens sollte man Broeckel wegspringen sehen ... Bohrgeraeusch lauter, wie crumbling rock, mitteltief
/// und wohlklingend"): nur Anzeige/Klang (lokal, kein Spielzustand) - Erdbrocken und etwas Staub an der Bohrstelle, etwa jede Sekunde
/// ein Broeckel-Klang (audio/mf/crumble_0..3.ogg). Nur, wenn das Fahrzeug in der angezeigten Ebene ist.
void digEffects(const DROID *d, const Vector2i &tile)
{
	if (d == nullptr || modlayer::layerOf(d) != modlayer::current() || d->visibleForLocalDisplay() == 0) { return; }
	const int cx = world_coord(tile.x) + TILE_UNITS / 2, cy = world_coord(tile.y) + TILE_UNITS / 2;
	// Bohrstelle: zwischen Fahrzeug und Feldmitte, an der Felswand
	const int fx = d->pos.x + (cx - d->pos.x) * 6 / 10, fy = d->pos.y + (cy - d->pos.y) * 6 / 10;
	static std::map<uint32_t, unsigned> s_lastSound;
	unsigned &last = s_lastSound[d->id];
	if (realTime - last > 1100u || last == 0)
	{
		last = std::max(1u, realTime);
		static int s_tracks[4] = { -2, -2, -2, -2 };
		const int k = rand() % 4;
		if (s_tracks[k] == -2)
		{
			char name[32];
			snprintf(name, sizeof(name), "crumble_%d.ogg", k);
			s_tracks[k] = audio_GetTrackID(name);
		}
		if (s_tracks[k] >= 0) { audio_PlayStaticTrack(fx, fy, s_tracks[k]); }
	}
	if (!clipXY(fx, fy)) { return; }
	// (Nutzer 10.12. 22:26 Minenlaser "eher schnell zucken und nicht lange draufbleiben ... pulsen"): beim Bohren mit dem Laser alle
	// ~0,35 s ein Puls aus drei schnell verblassenden Zuckungen auf die Felswand, mit Funken an Muendung und Einschlag (modbeam)
	const int laserSlot = miningLaserSlot(d);
	if (laserSlot >= 0)
	{
		static std::map<uint32_t, unsigned> s_lastPulse;
		unsigned &lp = s_lastPulse[d->id];
		if (realTime - lp > 340u || lp == 0)
		{
			lp = std::max(1u, realTime);
			const Vector3i hit(fx + rand() % 21 - 10, fy + rand() % 21 - 10, d->pos.z + 22 + rand() % 26);
			modbeam::miningPulse(d, laserSlot, hit);
		}
	}
	static iIMDBaseShape *s_clod = nullptr;
	static unsigned s_clodTried = 0;
	if (modelCacheStale(s_clodTried)) { s_clod = modelGet("moddirtclod.pie"); }
	// Richtung von der Wand zurueck zum Fahrzeug (die Brocken springen aus der Wand heraus)
	float bx = static_cast<float>(d->pos.x - cx), by = static_cast<float>(d->pos.y - cy);
	const float bl = std::sqrt(bx * bx + by * by);
	if (bl > 1.f) { bx /= bl; by /= bl; } else { bx = 0.f; by = 1.f; }
	if (s_clod != nullptr && s_clod->displayModel() != nullptr)
	{
		const int clods = 2 + rand() % 3;
		for (int i = 0; i < clods; ++i)
		{
			Vector3i p(fx + rand() % 25 - 12, d->pos.z + 18 + rand() % 22, fy + rand() % 25 - 12);
			const float side = static_cast<float>(rand() % 200 - 100);
			const float out = 90.f + static_cast<float>(rand() % 140);
			Vector3f vel(bx * out - by * side, static_cast<float>(180 + rand() % 220), by * out + bx * side);
			addEffect(&p, EFFECT_GRAVITON, GRAVITON_TYPE_DIRT, true, s_clod->displayModel(), 0, graphicsTime, nullptr, &vel);
		}
	}
	if (rand() % 3 == 0)
	{
		Vector3i p(fx + rand() % 31 - 15, d->pos.z + 14, fy + rand() % 31 - 15);
		addEffect(&p, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING, false, nullptr, 0, gameTime);
	}
}

/// Oberflaeche: ein Klippenfeld wird zum Durchgang (Boden wie die Nachbarn, Ecken auf die Hoehe des Einstiegs, Blockierung weg)
void boreSurfaceTile(int x, int y, int groundHeight, int fallbackX, int fallbackY)
{
	WorldMapState &m = gameWorld.map;
	if (!tileOnMap(m, x, y)) { return; }
	MAPTILE *t = mapTile(m, x, y);
	const MAPTILE *ref = nullptr;
	for (int dy = -1; dy <= 1 && ref == nullptr; ++dy)
	{
		for (int dx = -1; dx <= 1; ++dx)
		{
			if ((dx == 0 && dy == 0) || !tileOnMap(m, x + dx, y + dy)) { continue; }
			const MAPTILE *n = mapTile(m, x + dx, y + dy);
			if (terrainType(n) != TER_CLIFFFACE && terrainType(n) != TER_WATER) { ref = n; break; }
		}
	}
	if (ref == nullptr && tileOnMap(m, fallbackX, fallbackY)) { ref = mapTile(m, fallbackX, fallbackY); }   // kein offenes Nachbarfeld: Boden des Fahrzeugs
	if (ref != nullptr)
	{
		t->texture = ref->texture;
		t->ground = ref->ground;
		if (TILE_HAS_DECAL(ref)) { SET_TILE_DECAL(t); } else { CLEAR_TILE_DECAL(t); }
	}
	for (int cy = y; cy <= y + 1; ++cy)
	{
		for (int cx = x; cx <= x + 1; ++cx)
		{
			if (tileOnMap(m, cx, cy)) { setTileHeight(m, cx, cy, groundHeight); }
		}
	}
	auxClearBlocking(m, x, y, FEATURE_BLOCKED);
	markTileDirty(x, y);
	if (terrainType(t) == TER_CLIFFFACE) { return; }   // auch das Standfeld war Fels: bleibt unveraendert (die Fahrt wird abgebrochen)
	mapFloodFillContinents(m);
	initLighting(m, static_cast<UDWORD>(std::max(0, x - 3)), static_cast<UDWORD>(std::max(0, y - 3)),
	             static_cast<UDWORD>(std::min<int>(m.width, x + 5)), static_cast<UDWORD>(std::min<int>(m.height, y + 5)));
}
}

bool isDrill(const DROID *d)
{
	return drillKind(d) != DK_NONE;
}

bool onOrder(DROID *psDroid, const DroidOrder *psOrder)
{
	if (psDroid == nullptr) { return false; }
	// (10.12.) Kampffahrzeuge mit Bohrern/Minenlaser bekommen im Leerlauf automatisch "Bewachen" (Halte-Art Bewachen) - das darf die
	// laufende Bohrfahrt nicht abbrechen (das Bohrziel haelt den Befehl auf NONE)
	if (psOrder != nullptr && psOrder->type == DORDER_GUARD && psOrder->psObj == nullptr && s_goals.count(psDroid->id) != 0) { return true; }
	const bool had = s_goals.erase(psDroid->id) > 0;
	(void)had;
	if (psOrder == nullptr || psOrder->type != DORDER_MOVE) { return false; }
	if (!isDrill(psDroid) || !modlayermap::worldsExist()) { return false; }
	if (!worldOnMap(gameWorld.map, psOrder->pos.x, psOrder->pos.y)) { return false; }
	bool surface = false;
	if (modlayer::layerOf(psDroid) == modlayer::SURFACE)
	{
		// Oberflaeche: erreicht das Fahrzeug das Ziel auf normalem Weg, gilt der gewoehnliche Marschbefehl; liegt das Ziel hinter
		// Klippen (oder in der Klippe), bohrt es sich geradeaus hindurch
		Position dest(psOrder->pos.x, psOrder->pos.y, 0);
		if (fpathCheck(gameWorld.map, psDroid->pos, dest, psDroid->getPropulsionStats()->propulsionType)) { return false; }
		surface = true;
	}
	else if (modlayer::layerOf(psDroid) != modlayer::UNDERGROUND)
	{
		return false;
	}
	Goal g;
	g.surface = surface;
	g.player = psDroid->player;
	g.tile = Vector2i(map_coord(psOrder->pos.x), map_coord(psOrder->pos.y));
	s_goals[psDroid->id] = g;
	actionDroid(psDroid, DACTION_NONE);
	psDroid->order = DroidOrder(DORDER_NONE);
	return true;
}

bool onQueue(DROID *psDroid, const DroidOrder *psOrder)
{
	if (psDroid == nullptr || psOrder == nullptr || psOrder->type != DORDER_MOVE) { return false; }
	if (!isDrill(psDroid) || modlayer::layerOf(psDroid) != modlayer::UNDERGROUND || !modlayermap::worldsExist()) { return false; }
	if (!worldOnMap(gameWorld.map, psOrder->pos.x, psOrder->pos.y)) { return false; }
	const Vector2i target(map_coord(psOrder->pos.x), map_coord(psOrder->pos.y));
	auto it = s_goals.find(psDroid->id);
	if (it == s_goals.end())
	{
		// noch kein Ziel: das erste Shift-Ziel wird wie ein normaler Befehl gestartet
		return onOrder(psDroid, psOrder);
	}
	it->second.route.push_back(target);
	return true;
}

bool autoOn(const DROID *d)
{
	return d != nullptr && (d->secondaryOrder & DSS_FULLAUTO_MASK) != 0 && isDrill(d);
}

namespace
{
constexpr int AUTO_MARGIN = 4;

/// naechsten Abschnitt fuer ein selbstaendig bohrendes Fahrzeug planen (im Untergrund); true = Ziel gesetzt
bool planAuto(DROID *d, AutoState &st)
{
	modlayermap::Scope sc(modlayer::layerOf(d).with(modlayer::UNDERGROUND));   // (03.12.) Untergrund des Planeten der Einheit
	const WorldMapState &m = gameWorld.map;
	const int W = m.width, H = m.height;
	auto inside = [&](int x, int y) { return x >= AUTO_MARGIN && y >= AUTO_MARGIN && x < W - AUTO_MARGIN && y < H - AUTO_MARGIN; };
	auto open = [&](int x, int y) { return tileOnMap(m, x, y) && terrainType(mapTile(m, x, y)) != TER_CLIFFFACE; };
	const Vector2i cur(map_coord(d->pos.x), map_coord(d->pos.y));
	if (!tileOnMap(m, cur.x, cur.y)) { return false; }
	if (st.anchor.x < 0) { st.anchor = cur; }
	// eigene Hoehle (Felder, die das Fahrzeug ohne Bohren erreicht)
	std::vector<char> region(static_cast<size_t>(W) * static_cast<size_t>(H), 0);
	{
		std::deque<Vector2i> q{cur};
		region[static_cast<size_t>(cur.x) + static_cast<size_t>(cur.y) * W] = 1;
		size_t n = 0;
		while (!q.empty() && n < 6000)
		{
			const Vector2i c = q.front(); q.pop_front(); ++n;
			const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
			for (int k = 0; k < 4; ++k)
			{
				const int x = c.x + dx[k], y = c.y + dy[k];
				if (!tileOnMap(m, x, y) || !open(x, y)) { continue; }
				char &r = region[static_cast<size_t>(x) + static_cast<size_t>(y) * W];
				if (r) { continue; }
				r = 1;
				q.emplace_back(x, y);
			}
		}
	}
	auto inRegion = [&](int x, int y) { return tileOnMap(m, x, y) && region[static_cast<size_t>(x) + static_cast<size_t>(y) * W] != 0; };
	Goal g;
	g.player = d->player;
	// 1. Anbinden: naechste fremde offene Stelle (andere Hoehle, Schacht-Kammer, Gang eines anderen Bohrers) in 22 Feldern
	{
		int best = -1, bx = 0, by = 0;
		for (int r = 2; r <= 22 && best < 0; ++r)
		{
			for (int y = cur.y - r; y <= cur.y + r; ++y)
			{
				for (int x = cur.x - r; x <= cur.x + r; ++x)
				{
					if (std::max(std::abs(x - cur.x), std::abs(y - cur.y)) != r || !inside(x, y) || !open(x, y) || inRegion(x, y)) { continue; }
					const int dist = std::abs(x - cur.x) + std::abs(y - cur.y);
					if (best < 0 || dist < best) { best = dist; bx = x; by = y; }
				}
			}
		}
		if (best >= 0)
		{
			g.tile = Vector2i(bx, by);
			s_goals[d->id] = g;
			++st.step;
			return true;
		}
	}
	// 2. Lichtung (ungerade Schritte) am aktuellen Ort: alle Felsfelder im Quadrat, von innen nach aussen
	if ((st.step & 1) != 0)
	{
		const int R = ((st.step / 2) % 2 == 0) ? 1 : 2;
		std::vector<Vector2i> rock;
		for (int ring = 1; ring <= R; ++ring)
		{
			for (int y = cur.y - ring; y <= cur.y + ring; ++y)
			{
				for (int x = cur.x - ring; x <= cur.x + ring; ++x)
				{
					if (std::max(std::abs(x - cur.x), std::abs(y - cur.y)) != ring || !inside(x, y) || open(x, y)) { continue; }
					rock.emplace_back(x, y);
				}
			}
		}
		++st.step;
		if (!rock.empty())
		{
			g.tile = rock.front();
			for (size_t i = 1; i < rock.size(); ++i) { g.route.push_back(rock[i]); }
			g.route.push_back(cur);   // zurueck in die Mitte
			s_goals[d->id] = g;
			return true;
		}
	}
	// 3. weiter hinaus: von acht Richtungen die mit dem meisten unberuehrten Fels, bevorzugt weg vom Startpunkt; jede Runde laenger
	{
		const int len = 8 + 3 * ((st.step / 2) % 4);   // 8, 11, 14, 17 Felder
		static const int dirs[8][2] = { {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1} };
		int bestScore = -1000000, bestK = -1;
		Vector2i bestT;
		const int rot = static_cast<int>((d->id + static_cast<uint32_t>(st.step)) % 8u);
		for (int kk = 0; kk < 8; ++kk)
		{
			const int k = (kk + rot) % 8;
			Vector2i t(cur.x + dirs[k][0] * len, cur.y + dirs[k][1] * len);
			t.x = std::clamp(t.x, AUTO_MARGIN, W - AUTO_MARGIN - 1);
			t.y = std::clamp(t.y, AUTO_MARGIN, H - AUTO_MARGIN - 1);
			if (t == cur) { continue; }
			int rockCount = 0, steps = 0;
			for (int i = 1; i <= len; ++i)
			{
				const int x = cur.x + dirs[k][0] * i, y = cur.y + dirs[k][1] * i;
				if (!inside(x, y)) { break; }
				++steps;
				if (!open(x, y)) { ++rockCount; }
			}
			if (steps < 3) { continue; }
			const int away = dirs[k][0] * (cur.x - st.anchor.x) + dirs[k][1] * (cur.y - st.anchor.y);
			const int score = rockCount * 4 + std::clamp(away, -20, 20) * 2 + steps;
			if (score > bestScore) { bestScore = score; bestK = k; bestT = t; }
		}
		++st.step;
		if (bestK >= 0)
		{
			g.tile = bestT;
			s_goals[d->id] = g;
			return true;
		}
	}
	return false;
}

/// selbstaendig bohrende Fahrzeuge ohne Auftrag bekommen den naechsten Abschnitt (einmal je Sekunde)
void autoTick(GameWorld &world)
{
	if (!modclock::every(1000, 350)) { return; }
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (DROID *d : world.objects.droids[p])
		{
			if (d == nullptr || d->died || !autoOn(d)) { if (d != nullptr) { s_auto.erase(d->id); } continue; }
			if (modlayer::layerOf(d) != modlayer::UNDERGROUND || modcontrol::manual(d)) { continue; }
			if (s_goals.count(d->id) != 0 || d->order.type != DORDER_NONE || d->action != DACTION_NONE) { continue; }
			planAuto(d, s_auto[d->id]);
		}
	}
}
} // namespace

void tick(GameWorld &world)
{
	autoTick(world);
	if (s_goals.empty()) { return; }
	for (auto it = s_goals.begin(); it != s_goals.end();)
	{
		Goal &g = it->second;
		DROID *d = IdToDroid(world.objects, it->first, g.player);
		if (d == nullptr || d->died || modlayer::layerOf(d) != (g.surface ? modlayer::SURFACE : modlayer::UNDERGROUND) || d->order.type != DORDER_NONE)
		{
			it = s_goals.erase(it);
			continue;
		}
		if (g.digging)
		{
			if (gameTime < g.digUntil) { digEffects(d, g.digTile); ++it; continue; }
			g.digging = false;
			if (g.surface)
			{
				// Klippenfeld durchbohrt; Ecken auf die Hoehe des Einstiegs (Gelaende unter dem Fahrzeug)
				boreSurfaceTile(g.digTile.x, g.digTile.y, static_cast<int>(map_Height(gameWorld.map, d->pos.x, d->pos.y)), map_coord(d->pos.x), map_coord(d->pos.y));
				if (terrainType(mapTile(gameWorld.map, g.digTile.x, g.digTile.y)) == TER_CLIFFFACE) { it = s_goals.erase(it); continue; }
				g.bored.push_back(g.digTile);
				++g.depth;
				if (g.depth >= PLUNGE_DEPTH)
				{
					// tief genug: das Fahrzeug bohrt sich nach unten und landet im Untergrund, dort werden vier Felder frei
					modlayer::moveToLayer(d, modlayer::UNDERGROUND);
					const int px = std::clamp(static_cast<int>(map_coord(d->pos.x)), 1, static_cast<int>(gameWorld.map.width) - 3);
					const int py = std::clamp(static_cast<int>(map_coord(d->pos.y)), 1, static_cast<int>(gameWorld.map.height) - 3);
					for (int oy = 0; oy < 2; ++oy)
					{
						for (int ox = 0; ox < 2; ++ox)
						{
							modlayermap::drillTile(modlayer::layerOf(d).with(modlayer::UNDERGROUND), px + ox, py + oy, static_cast<int>(g.player), REVEAL_RAD);
						}
					}
					actionDroid(d, DACTION_NONE);
					it = s_goals.erase(it);
					continue;
				}
			}
			else
			{
				modlayermap::drillTile(modlayer::layerOf(d).with(modlayer::UNDERGROUND), g.digTile.x, g.digTile.y, static_cast<int>(g.player), REVEAL_RAD);
				modrubble::spawnFromWall(modlayer::layerOf(d).planet(), g.digTile.x, g.digTile.y, d->pos.xy());   // (10.12.) Brocken fallen heraus
			}
		}
		if (d->action != DACTION_NONE) { ++it; continue; }   // faehrt noch
		const Vector2i cur(map_coord(d->pos.x), map_coord(d->pos.y));
		if (cur == g.tile)
		{
			if (g.route.empty()) { it = s_goals.erase(it); continue; }
			g.tile = g.route.front();   // naechstes Ziel der Route
			g.route.pop_front();
			if (cur == g.tile) { continue; }
		}
		const int dx = g.tile.x - cur.x, dy = g.tile.y - cur.y;
		Vector2i next = cur;
		if (std::abs(dx) >= std::abs(dy)) { next.x += (dx > 0 ? 1 : -1); } else { next.y += (dy > 0 ? 1 : -1); }
		const bool solid = g.surface ? (tileOnMap(gameWorld.map, next.x, next.y) && terrainType(mapTile(gameWorld.map, next.x, next.y)) == TER_CLIFFFACE)
		                             : modlayermap::isSolid(modlayer::layerOf(d).with(modlayer::UNDERGROUND), next.x, next.y);
		if (!solid && std::find(g.bored.begin(), g.bored.end(), next) == g.bored.end()) { g.depth = 0; }
		if (g.surface)
		{
			if (cur == g.lastTile) { if (++g.stuck > 12) { it = s_goals.erase(it); continue; } } else { g.stuck = 0; g.lastTile = cur; }
		}
		if (solid)
		{
			g.digging = true;
			g.digTile = next;
			g.digUntil = gameTime + digMs(d);   // (10.12.) je Bohrer
		}
		else
		{
			actionDroid(d, DACTION_MOVE, static_cast<UDWORD>(world_coord(next.x) + TILE_UNITS / 2), static_cast<UDWORD>(world_coord(next.y) + TILE_UNITS / 2));
		}
		++it;
	}
}

void reset()
{
	s_goals.clear();
	s_auto.clear();
}

void saveFull(std::vector<int64_t> &out)
{
	auto put = [&out](int tag, int64_t id, int64_t v) { out.push_back(tag); out.push_back(id); out.push_back(v); };
	for (const auto &kv : s_goals)
	{
		const Goal &g = kv.second;
		put(10, kv.first, g.player); put(11, kv.first, g.tile.x); put(12, kv.first, g.tile.y); put(13, kv.first, g.digging ? 1 : 0);
		put(14, kv.first, g.digTile.x); put(15, kv.first, g.digTile.y); put(16, kv.first, g.digUntil); put(17, kv.first, g.surface ? 1 : 0);
		put(18, kv.first, g.depth); put(19, kv.first, g.lastTile.x); put(20, kv.first, g.lastTile.y); put(21, kv.first, g.stuck);
		for (const Vector2i &t : g.route) { put(30, kv.first, t.x); put(31, kv.first, t.y); }   // in Reihenfolge
		for (const Vector2i &t : g.bored) { put(32, kv.first, t.x); put(33, kv.first, t.y); }
	}
	for (const auto &kv : s_auto)   // (30.11.) selbstaendiges Bohren
	{
		put(40, kv.first, kv.second.step); put(41, kv.first, kv.second.anchor.x); put(42, kv.first, kv.second.anchor.y);
	}
}

void loadFull(const std::vector<int64_t> &in)
{
	std::map<uint32_t, int> px;
	for (size_t i = 0; i + 3 <= in.size(); i += 3)
	{
		const int64_t tag = in[i], id64 = in[i + 1], v = in[i + 2];
		const uint32_t id = static_cast<uint32_t>(id64);
		const unsigned u = static_cast<unsigned>(std::max<int64_t>(0, v));
		const int iv = static_cast<int>(v);
		(void)id; (void)u; (void)iv;
		if (tag < 10) { continue; }
		if (tag >= 40 && tag <= 42)
		{
			AutoState &a = s_auto[id];
			if (tag == 40) { a.step = iv; } else if (tag == 41) { a.anchor.x = iv; } else { a.anchor.y = iv; }
			continue;
		}
		Goal &g = s_goals[id];
		switch (tag)
		{
		case 10: g.player = std::min<unsigned>(u, MAX_PLAYERS - 1); break;
		case 11: g.tile.x = iv; break;
		case 12: g.tile.y = iv; break;
		case 13: g.digging = v != 0; break;
		case 14: g.digTile.x = iv; break;
		case 15: g.digTile.y = iv; break;
		case 16: g.digUntil = u; break;
		case 17: g.surface = v != 0; break;
		case 18: g.depth = iv; break;
		case 19: g.lastTile.x = iv; break;
		case 20: g.lastTile.y = iv; break;
		case 21: g.stuck = iv; break;
		case 30: case 32: px[id] = iv; break;
		case 31: { const auto p = px.find(id); if (p != px.end()) { g.route.emplace_back(p->second, iv); px.erase(p); } break; }
		case 33: { const auto p = px.find(id); if (p != px.end()) { g.bored.emplace_back(p->second, iv); px.erase(p); } break; }
		default: break;
		}
	}
}
}
