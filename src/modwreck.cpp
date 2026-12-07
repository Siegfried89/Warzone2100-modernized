// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Wracks (siehe modwreck.h)

#include "modwreck.h"

#include "lib/framework/frame.h"
#include "lib/framework/vector.h"
#include "lib/framework/fixedpoint.h"
#include "lib/framework/trig.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/sound/audio.h"
#include "lib/sound/audio_id.h"
#include "lib/netplay/sync_debug.h"

#include "droid.h"
#include "effects.h"
#include "feature.h"
#include "fpath.h"
#include "game_world.h"
#include "map.h"
#include "mapgrid.h"
#include "modlayer.h"
#include "modlayermap.h"
#include "move.h"
#include "objmem.h"
#include "projectile.h"
#include "random.h"
#include "stats.h"
#include "template.h"   // (27.11.) calcTemplatePower - Schrottwert beim Wegraeumen

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace modwreck
{
namespace
{
enum Variant { TIP = 0, FLIP = 1, DOUBLE_FLIP = 2, LAUNCH = 3 };   // LAUNCH (23.11. 03:05): Rumpf von starker Explosion hochgeschleudert

struct Wreck
{
	uint32_t id;
	unsigned born;
	int x0, y0;        // Todespunkt
	int xe, ye;        // Endlage (= Position des Features)
	int dirMove;       // Rollrichtung (16-Bit-Winkel)
	int variant;
	unsigned dur;      // Dauer der Todesanimation in ms
	int rollTotal;     // Gesamtdrehung in Grad (mit Vorzeichen)
	int halfH, halfW;  // halbe Modellhoehe / -breite (Lage der Drehachse)
	bool blockDone = false;   // Sperre der Kachel schon geprueft/gesetzt (Wrack ist gelandet)
	bool ownBlock = false;    // diese Sperre stammt von uns und wird beim Entfernen wieder aufgehoben
	// (17.11.) Bauplan fuer das Bergen
	modwreck::WreckInfo info;
	bool hasInfo = false;
	// nur Anzeige (beeinflusst den Spielzustand nicht)
	bool startFx = false;
	bool crashPlayed = false;
	uint8_t bounceFx = 0;     // (07.12.) Abpraller mit Staub/Klang schon gezeigt (LAUNCH)
	bool endFx = false;
	// (23.11. 03:05) hochgeschleuderter Rumpf
	bool hull = false;     // zeigt das Rumpf-Modell (verkohlt)
	bool full = false;     // (29.11.) dazu Laufwerk und Tuerme (ganzes Fahrzeug verkohlt; nur mit hull und hasInfo)
	int pitchTotal = 0;    // Ueberschlag nach vorn/hinten in Grad
	int height = 0;        // Gipfelhoehe der Flugbahn ueber dem Boden
	int halfL = 12;        // halbe Laenge (Ueberschlag nach vorn)
	int h0 = 0, hE = 0;    // Bodenhoehe am Start / an der Landestelle
	// (Wunsch 27.11. 22:05) von einem Fahrzeug beiseitegeschoben: Rutschen von (px0, py0, pz0) zur neuen Lage ab pushT
	unsigned pushT = 0;
	int px0 = 0, py0 = 0, pz0 = 0;
};

// der toedliche Treffer (noteKill) - nur fuer genau dieses Fahrzeug in genau diesem Spielschritt
struct KillNote
{
	uint32_t id = 0;
	uint32_t time = 0;
	int fromX = 0, fromY = 0;
	unsigned damage = 0;
	bool strong = false;
};
KillNote s_kill;

std::deque<Wreck> s_wrecks;
std::vector<FEATURE_STATS *> s_stats[3];   // S / M / L
std::set<const FEATURE_STATS *> s_all;
std::map<std::string, FEATURE_STATS *> s_byBody;
size_t s_cachedNum = 0;
bool s_cached = false;
unsigned s_lastSec = 0;
bool s_have = false;
int s_trackRev = -2, s_trackCrash[3] = {-2, -2, -2};   // -2 = noch nicht gesucht

constexpr unsigned LIFE = 1500000;         // Wrack bleibt 25 Minuten (Wunsch: mindestens 20), kann vorher geborgen werden
constexpr unsigned SMOKE_ALL = 120000;     // die ersten 2 Minuten jede Sekunde Rauch
constexpr unsigned SMOKE_END = 240000;     // bis 4 Minuten jede zweite Sekunde
constexpr unsigned FIRE_TIME = 90000;      // Brandherd nach dem Stillstand
constexpr unsigned MAX_WRECKS = 80;
constexpr int MIN_DIST = 40;               // Mindestabstand zweier Wracks (Weltmasseinheiten)
constexpr unsigned CHANCE = 80;            // Prozent
constexpr int TILE = 128;

void loadStats()
{
	if (s_cached && s_cachedNum == asFeatureStats.size()) { return; }
	s_cached = true;
	s_cachedNum = asFeatureStats.size();
	for (auto &v : s_stats) { v.clear(); }
	s_all.clear();
	s_byBody.clear();
	for (FEATURE_STATS &fs : asFeatureStats)
	{
		const std::string id = fs.id.toStdString();
		if (id.compare(0, 8, "ModWreck") != 0) { continue; }
		s_all.insert(&fs);
		if (id.compare(0, 10, "ModWreckB_") == 0)
		{
			s_byBody[id.substr(10)] = &fs;   // Wrack fuer genau diesen Rumpf
		}
		else if (id.size() >= 10 && (id[8] == 'S' || id[8] == 'M' || id[8] == 'L'))
		{
			s_stats[id[8] == 'S' ? 0 : (id[8] == 'M' ? 1 : 2)].push_back(&fs);   // allgemeines Wrack nach Groesse
		}
	}
}

// MOD (Wunsch 14.11.): ein gelandetes Wrack sperrt seine Kachel fuer Bodeneinheiten (Panzerwrack blockiert die Fahrer dahinter)
// (27.11. 22:05) seit Fahrzeuge Wracks schieben: Zaehler je Kachel (mehrere Wracks koennen auf einer Kachel liegen); die Sperre
// faellt erst, wenn das letzte Wrack die Kachel verlaesst. Fuer Fahrzeuge sind Wrack-Kacheln befahrbar (pushableTile, fpath.cpp),
// fuer Infanterie und Cyborgs bleiben sie gesperrt.
std::vector<uint8_t> s_tileCnt;
int s_cntW = 0, s_cntH = 0;
constexpr unsigned PUSH_MS = 550;          // Rutschen beim Schieben (nur Anzeige)
constexpr unsigned PUSH_PAUSE = 600;       // dasselbe Wrack fruehestens so oft erneut schieben (nach dem Rutschen)

uint8_t *tileCount(const GameWorld &world, int tx, int ty)
{
	if (s_cntW != world.map.width || s_cntH != world.map.height)
	{
		s_cntW = world.map.width; s_cntH = world.map.height;
		s_tileCnt.assign(static_cast<size_t>(std::max(0, s_cntW)) * static_cast<size_t>(std::max(0, s_cntH)), 0);
	}
	if (tx < 0 || ty < 0 || tx >= s_cntW || ty >= s_cntH) { return nullptr; }
	return &s_tileCnt[static_cast<size_t>(tx) + static_cast<size_t>(ty) * static_cast<size_t>(s_cntW)];
}

/// Kachel des Wracks sperren (wenn sie frei ist oder schon ein anderes Wrack sie sperrt)
void claimBlock(GameWorld &world, Wreck &w)
{
	if (w.ownBlock) { return; }
	const int tx = map_coord(w.xe), ty = map_coord(w.ye);
	if (tx <= 0 || ty <= 0 || tx >= world.map.width - 1 || ty >= world.map.height - 1) { return; }
	uint8_t *c = tileCount(world, tx, ty);
	if (c == nullptr) { return; }
	if (*c > 0)
	{
		if (*c < 255) { ++*c; w.ownBlock = true; }
		return;
	}
	if (!fpathBlockingTile(world.map, tx, ty, PROPULSION_TYPE_WHEELED))
	{
		auxSetBlocking(world.map, tx, ty, FEATURE_BLOCKED);
		*c = 1;
		w.ownBlock = true;
	}
}

void releaseBlock(GameWorld &world, Wreck &w)
{
	if (!w.ownBlock) { return; }
	w.ownBlock = false;
	const int tx = map_coord(w.xe), ty = map_coord(w.ye);
	uint8_t *c = tileCount(world, tx, ty);
	if (c != nullptr && *c > 1) { --*c; return; }
	if (c != nullptr) { *c = 0; }
	auxClearBlocking(world.map, tx, ty, FEATURE_BLOCKED);
}

void playNamed(const char *file, int &cache, int x, int y)
{
	if (cache == -2) { cache = audio_GetTrackID(file); }
	if (cache >= 0) { audio_PlayStaticTrack(x, y, cache); }
}

struct Pose
{
	int x, y, z, pitch, roll;   // Winkel als 16-Bit-Werte (65536 = 360 Grad)
};

int liftFor(int halfH, int halfW, int rollAngle)
{
	// Hoehe der Drehachse ueber dem Boden, wenn das Modell um rollAngle gedreht liegt (Rechteck-Naeherung)
	const float r = UNDEG(static_cast<uint16_t>(rollAngle & 0xFFFF));
	return static_cast<int>(std::fabs(std::cos(r)) * halfH + std::fabs(std::sin(r)) * halfW) + 1;
}

Pose launchPose(const Wreck &w, unsigned t)
{
	// Drehpunkt = Modellmitte (das Rumpf-Wrack wird beim Zeichnen auf seine Mitte gesetzt)
	// MOD (07.12., C&C3 PhysicsBehavior "Bounces 2, TumbleRandomly"): Flug, dann zwei immer flachere Abpraller mit nachlassendem
	// Ueberschlag, zuletzt kurzes Nachwippen - statt eines einzigen Aufpralls
	Pose p;
	const float u = w.dur > 0 ? std::min(1.f, static_cast<float>(t) / static_cast<float>(w.dur)) : 1.f;
	constexpr float T1 = 0.60f, T2 = 0.78f, T3 = 0.89f;     // Ende Flug / 1. Abpraller / 2. Abpraller (Anteil der Dauer)
	constexpr float D1 = 0.72f, D2 = 0.92f;                  // zurueckgelegter Weg an diesen Stellen
	constexpr float R1 = 0.74f, R2 = 0.93f;                  // Anteil der Drehung
	float s, rot, air;
	if (u < T1)
	{
		const float k = u / T1;
		s = D1 * k; rot = R1 * k;
		air = static_cast<float>(w.height) * 4.f * k * (1.f - k);
	}
	else if (u < T2)
	{
		const float k = (u - T1) / (T2 - T1);
		s = D1 + (D2 - D1) * k; rot = R1 + (R2 - R1) * (1.f - (1.f - k) * (1.f - k));
		air = static_cast<float>(w.height) * 0.26f * 4.f * k * (1.f - k);
	}
	else if (u < T3)
	{
		const float k = (u - T2) / (T3 - T2);
		s = D2 + (1.f - D2) * k; rot = R2 + (1.f - R2) * (1.f - (1.f - k) * (1.f - k));
		air = static_cast<float>(w.height) * 0.07f * 4.f * k * (1.f - k);
	}
	else
	{
		s = 1.f; rot = 1.f;
		air = 0.f;
	}
	p.x = w.x0 + static_cast<int>(static_cast<float>(w.xe - w.x0) * s);
	p.y = w.y0 + static_cast<int>(static_cast<float>(w.ye - w.y0) * s);
	float rollDeg = static_cast<float>(w.rollTotal) * rot;
	float pitchDeg = static_cast<float>(w.pitchTotal) * rot;
	if (u >= T3)
	{
		const float b = (u - T3) / (1.f - T3);
		const float wob = std::sin(b * 9.4248f) * (1.f - b);
		rollDeg += 6.f * wob;
		pitchDeg -= 4.f * wob;
	}
	const float ground = std::max(static_cast<float>(map_Height(gameWorld.map, p.x, p.y)),
		static_cast<float>(w.h0) + static_cast<float>(w.hE - w.h0) * s);   // nie durch eine Kuppe auf dem Weg
	p.roll = static_cast<int>(rollDeg * 65536.f / 360.f) & 0xFFFF;
	p.pitch = static_cast<int>(pitchDeg * 65536.f / 360.f) & 0xFFFF;
	const float lift = static_cast<float>(liftFor(w.halfH, w.halfW, p.roll)) + std::fabs(std::sin(pitchDeg * 0.01745329f)) * static_cast<float>(w.halfL);
	p.z = static_cast<int>(ground + lift + air);
	return p;
}

Pose poseAt(const Wreck &w, unsigned t)   // t = Millisekunden seit dem Tod
{
	if (w.variant == LAUNCH) { return launchPose(w, t); }
	Pose p;
	const float u = w.dur > 0 ? std::min(1.f, static_cast<float>(t) / static_cast<float>(w.dur)) : 1.f;
	const float ease = 1.f - (1.f - u) * (1.f - u);   // bremst
	const float dist = std::sqrt(static_cast<float>((w.xe - w.x0) * (w.xe - w.x0) + (w.ye - w.y0) * (w.ye - w.y0)));
	const float dx = dist > 0.f ? static_cast<float>(w.xe - w.x0) / dist : 0.f;
	const float dy = dist > 0.f ? static_cast<float>(w.ye - w.y0) / dist : 0.f;
	p.x = w.x0 + static_cast<int>(dx * dist * ease);
	p.y = w.y0 + static_cast<int>(dy * dist * ease);
	float progress;
	if (w.variant == TIP)
	{
		const float v = std::max(0.f, std::min(1.f, (u - 0.08f) / 0.72f));
		progress = v * v * (3.f - 2.f * v);
		if (u > 0.8f) { progress += 0.035f * std::sin((u - 0.8f) / 0.2f * 3.14159f); }   // federt am Ende leicht nach
	}
	else
	{
		const float v = std::max(0.f, (u - 0.06f) / 0.94f);
		progress = 1.f - std::pow(1.f - v, 1.5f);
	}
	const float rollDeg = static_cast<float>(w.rollTotal) * progress;
	p.roll = static_cast<int>(rollDeg * 65536.f / 360.f) & 0xFFFF;
	// leichtes Nicken, bei Ueberschlaegen kurzer Luftsprung
	p.pitch = static_cast<int>(std::sin(u * 6.2832f * (1.f + w.variant)) * (1.f - u) * 6.f * 65536.f / 360.f) & 0xFFFF;
	const float hop = (w.variant == TIP ? 6.f : (w.variant == FLIP ? 30.f : 46.f)) * std::sin(u * 3.14159f);
	const int ground = map_Height(gameWorld.map, p.x, p.y);
	p.z = ground + liftFor(w.halfH, w.halfW, p.roll) + static_cast<int>(hop);
	return p;
}

bool visibleAt(int x, int y)
{
	MAPTILE *t = mapTile(gameWorld.map, map_coord(x), map_coord(y));
	return t != nullptr && TEST_TILE_VISIBLE_TO_SELECTEDPLAYER(t);
}
} // namespace

// (23.11. 03:05) Rumpf von einer starken Explosion hochgeschleudert: dreht sich in der Luft, faellt herab und bleibt als Wrack liegen
bool launchHull(const DROID *psDel, GameWorld &world)
{
	const BODY_STATS *body = psDel->getBodyStats();
	if (body == nullptr || body->pIMD == nullptr) { return false; }
	const iIMDShape *bm = body->pIMD->displayModel();
	if (bm == nullptr) { return false; }
	// Feature-Art (Typ/Groesse) wie bei den normalen Wracks; angezeigt wird der echte Rumpf
	FEATURE_STATS *stat = nullptr;
	{
		const auto it = s_byBody.find(body->id.toStdString());
		if (it != s_byBody.end()) { stat = it->second; }
		int cls = body->size <= SIZE_LIGHT ? 0 : (body->size == SIZE_MEDIUM ? 1 : 2);
		if (stat == nullptr && s_stats[cls].empty()) { for (int c = 0; c < 3; c++) { if (!s_stats[c].empty()) { cls = c; break; } } }
		if (stat == nullptr && !s_stats[cls].empty()) { stat = s_stats[cls][gameRand(static_cast<uint32_t>(s_stats[cls].size()))]; }
	}
	if (stat == nullptr) { return false; }
	const int x = psDel->pos.x, y = psDel->pos.y;
	const int dx = x - s_kill.fromX, dy = y - s_kill.fromY;
	uint16_t dir = (std::abs(dx) + std::abs(dy) < 8) ? static_cast<uint16_t>(gameRand(65536)) : static_cast<uint16_t>(iAtan2(dx, dy));
	dir = static_cast<uint16_t>(dir + static_cast<int>(gameRand(DEG(50))) - DEG(25));
	const int strength = static_cast<int>(std::min<unsigned>(s_kill.damage, 2000));
	const int dist = 90 + static_cast<int>(gameRand(170)) + strength / 10;
	// Landestelle: auf der Karte, kein Wasser/Steilhang, frei, nicht zu nah an einem anderen Wrack - notfalls naeher, notfalls am Todespunkt
	auto okAt = [&](int px, int py) {
		if (!worldOnMap(world.map, px, py)) { return false; }
		const int tx = map_coord(px), ty = map_coord(py);
		if (tx <= 0 || ty <= 0 || tx >= world.map.width - 1 || ty >= world.map.height - 1) { return false; }
		MAPTILE *t = mapTile(world.map, tx, ty);
		if (t == nullptr || t->psObject != nullptr) { return false; }
		const unsigned char tt = terrainType(t);
		if (tt == TER_WATER || tt == TER_CLIFFFACE || fpathBlockingTile(world.map, tx, ty, PROPULSION_TYPE_WHEELED)) { return false; }
		for (const Wreck &o : s_wrecks)
		{
			const int ex = o.xe - px, ey = o.ye - py;
			if (ex * ex + ey * ey < MIN_DIST * MIN_DIST) { return false; }
		}
		return true;
	};
	int xe = x, ye = y;
	bool found = false;
	for (int r = dist; r >= 0; r -= 24)
	{
		const int px = x + iSinR(dir, r), py = y + iCosR(dir, r);
		if (okAt(px, py)) { xe = px; ye = py; found = true; break; }
	}
	if (!found) { return false; }

	while (s_wrecks.size() >= MAX_WRECKS)
	{
		FEATURE *old = static_cast<FEATURE *>(getBaseObjFromId(world.objects.features[0], s_wrecks.front().id));
		releaseBlock(world, s_wrecks.front());
		if (old != nullptr && !old->died) { removeFeature(old, world); }
		s_wrecks.pop_front();
	}
	FEATURE *f = buildFeature(world, stat, xe, ye, false);
	if (f == nullptr) { return false; }
	f->sDisplay.imd = body->pIMD;   // der echte Rumpf liegt da (Turm und Laufwerk sind weggeflogen)
	for (int p = 0; p < MAX_PLAYERS; p++) { f->visible[p] = psDel->visible[p]; }

	Wreck w;
	w.id = f->id;
	w.born = gameTime;
	w.x0 = x; w.y0 = y; w.xe = xe; w.ye = ye;
	w.dirMove = dir;
	w.variant = LAUNCH;
	w.hull = true;
	w.halfH = std::max(2, (bm->max.y - bm->min.y) / 2);
	w.halfW = std::max(2, (bm->max.x - bm->min.x) / 2);
	w.halfL = std::max(2, (bm->max.z - bm->min.z) / 2);
	w.height = 170 + static_cast<int>(gameRand(150)) + std::min(220, strength / 5);
	w.dur = static_cast<unsigned>(1700 + static_cast<int>(gameRand(700)) + w.height * 2);
	const int sign = gameRand(2) == 0 ? 1 : -1;
	const unsigned r = gameRand(100);
	const int finalRoll = r < 50 ? 180 : (r < 75 ? 90 : 270);                    // meist auf dem Dach, sonst auf der Seite
	w.rollTotal = sign * (360 * (1 + static_cast<int>(gameRand(2))) + finalRoll);
	w.pitchTotal = gameRand(3) == 0 ? 0 : (gameRand(2) == 0 ? 360 : -360);       // ueberschlaegt sich oft auch nach vorn/hinten
	w.h0 = map_Height(world.map, x, y);
	w.hE = map_Height(world.map, xe, ye);
	const int fr = static_cast<int>((static_cast<int64_t>(w.rollTotal) * 65536 / 360) & 0xFFFF);
	featureSetWreckPose(f, psDel->rot.direction, fr, w.hE + liftFor(w.halfH, w.halfW, fr));
	w.info.droidType = static_cast<uint8_t>(psDel->droidType);
	w.info.numWeaps = static_cast<uint8_t>(std::min<unsigned>(psDel->numWeaps, MAX_WEAPONS));
	for (int c = 0; c < DROID_MAXCOMP; ++c) { w.info.parts[c] = psDel->asBits[c]; }
	for (unsigned i = 0; i < w.info.numWeaps; ++i) { w.info.weaps[i] = psDel->asWeaps[i].nStat; }
	w.info.slots = psDel->modSlots;
	w.info.stats = stat;
	w.hasInfo = true;
	s_wrecks.push_back(w);
	return true;
}

/// Anzeige beim Hochschleudern: Turm(e) und Laufwerk fliegen weg, grosse Explosion, Truemmer, Funken
void launchStartFx(const Wreck &w, int z, unsigned it)
{
	Vector3i pos(w.x0, z + 10, w.y0);
	addEffect(&pos, EFFECT_EXPLOSION, EXPLOSION_TYPE_LARGE, false, nullptr, 0, it);
	for (int k = 0; k < 3; ++k)
	{
		Vector3i ep(w.x0 + rand() % 41 - 20, z + 6 + rand() % 20, w.y0 + rand() % 41 - 20);
		addEffect(&ep, EFFECT_EXPLOSION, EXPLOSION_TYPE_MEDIUM, false, nullptr, 0, it);
	}
	addEffect(&pos, EFFECT_DESTRUCTION, DESTRUCTION_TYPE_DROID, false, nullptr, 0, it);
	audio_PlayStaticTrack(w.x0, w.y0, ID_SOUND_EXPLOSION);
	auto fling = [&](const iIMDBaseShape *base, int h) {
		if (base == nullptr) { return; }
		Vector3i p(w.x0, z + h, w.y0);
		Vector3f vel(static_cast<float>(rand() % 700 - 350), 0.f, static_cast<float>(rand() % 700 - 350));
		addEffect(&p, EFFECT_GRAVITON, GRAVITON_TYPE_TURRET, true, base->displayModel(), 0, it, nullptr, &vel);
	};
	for (unsigned i = 0; i < w.info.numWeaps && i < MAX_WEAPONS; ++i)
	{
		const unsigned st = w.info.weaps[i];
		if (st == 0 || st >= asWeaponStats.size()) { continue; }
		fling(asWeaponStats[st].pMountGraphic, 20);
		fling(asWeaponStats[st].pIMD, 22);
	}
	const unsigned prop = w.info.parts[COMP_PROPULSION];
	if (prop > 0 && prop < asPropulsionStats.size())
	{
		fling(asPropulsionStats[prop].pIMD, 6);
		fling(asPropulsionStats[prop].pIMD, 6);
	}
}

bool charredWreck(const FEATURE *f)
{
	for (const Wreck &w : s_wrecks) { if (w.id == f->id) { return w.hull; } }
	return false;
}

bool isWreckStats(const FEATURE_STATS *stats)
{
	if (stats == nullptr) { return false; }
	loadStats();
	return s_all.find(stats) != s_all.end();
}

void noteKill(const DROID *psDroid, unsigned damage, const PROJECTILE *psProjectile, int weaponSubClass, bool isDamagePerSecond)
{
	s_kill = KillNote();
	if (psDroid == nullptr || isDamagePerSecond) { return; }
	const WEAPON_STATS *ws = psProjectile != nullptr ? psProjectile->psWStats : nullptr;
	const int radius = (ws != nullptr && psProjectile->player < MAX_PLAYERS) ? static_cast<int>(ws->upgrade[psProjectile->player].radius) : 0;
	bool explosive;
	if (psProjectile == nullptr)
	{
		explosive = damage >= 250;   // Explosion ohne Geschoss (Munitionsdepot, Oellager, Fassstapel)
	}
	else
	{
		switch (weaponSubClass)
		{
		case WSC_HOWITZERS: case WSC_MORTARS: case WSC_BOMB: case WSC_MISSILE: case WSC_SLOWMISSILE: case WSC_SLOWROCKET: case WSC_LAS_SAT:
			explosive = true; break;
		case WSC_ROCKET: case WSC_CANNON: case WSC_GAUSS:
			explosive = radius >= 48; break;
		default:
			explosive = radius >= 96; break;
		}
	}
	const unsigned need = std::max<unsigned>(110, psDroid->originalBody / 4);
	if (!explosive || damage < need) { return; }
	s_kill.id = psDroid->id;
	s_kill.time = gameTime;
	s_kill.damage = damage;
	s_kill.strong = true;
	s_kill.fromX = psProjectile != nullptr ? psProjectile->pos.x : psDroid->pos.x;
	s_kill.fromY = psProjectile != nullptr ? psProjectile->pos.y : psDroid->pos.y;
}

bool charred(const FEATURE *f)
{
	return f != nullptr && charredWreck(f);
}

namespace
{
/// Laufwerk-Modelle eines Bauplans (links, rechts; Lauf-Beine; ohne "Own Legs")
void propShapes(const WreckInfo &info, const iIMDShape *&L, const iIMDShape *&R)
{
	L = R = nullptr;
	const uint32_t bi = info.parts[COMP_BODY], pi = info.parts[COMP_PROPULSION];
	if (bi >= asBodyStats.size() || pi >= asPropulsionStats.size()) { return; }
	const PROPULSION_STATS &ps = asPropulsionStats[pi];
	if (ps.ownLegs) { return; }
	auto disp = [](const iIMDBaseShape *b) { return b != nullptr ? b->displayModel() : nullptr; };
	if (ps.walkerIMD != nullptr) { L = disp(ps.walkerIMD); return; }
	const BODY_STATS &bs = asBodyStats[bi];
	const size_t kl = static_cast<size_t>(pi) * NUM_PROP_SIDES + LEFT_PROP, kr = static_cast<size_t>(pi) * NUM_PROP_SIDES + RIGHT_PROP;
	L = kl < bs.ppIMDList.size() ? disp(bs.ppIMDList[kl]) : nullptr;
	R = kr < bs.ppIMDList.size() ? disp(bs.ppIMDList[kr]) : nullptr;
	if (L == nullptr && R == nullptr) { L = disp(ps.pIMD); }
}
}

bool partsBounds(const WreckInfo &info, Vector3f &mn, Vector3f &mx)
{
	const uint32_t bi = info.parts[COMP_BODY];
	if (bi >= asBodyStats.size() || asBodyStats[bi].pIMD == nullptr || asBodyStats[bi].pIMD->displayModel() == nullptr) { return false; }
	const iIMDShape *bm = asBodyStats[bi].pIMD->displayModel();
	mn = Vector3f(bm->min.x, bm->min.y, bm->min.z);
	mx = Vector3f(bm->max.x, bm->max.y, bm->max.z);
	const iIMDShape *L = nullptr, *R = nullptr;
	propShapes(info, L, R);
	for (const iIMDShape *s : {L, R})
	{
		if (s == nullptr) { continue; }
		mn = Vector3f(std::min<float>(mn.x, s->min.x), std::min<float>(mn.y, s->min.y), std::min<float>(mn.z, s->min.z));
		mx = Vector3f(std::max<float>(mx.x, s->max.x), std::max<float>(mx.y, s->max.y), std::max<float>(mx.z, s->max.z));
	}
	return true;
}

bool fullWreck(const FEATURE *f, WreckInfo &out)
{
	if (f == nullptr) { return false; }
	for (const Wreck &w : s_wrecks)
	{
		if (w.id != f->id) { continue; }
		if (!w.full || !w.hasInfo) { return false; }
		out = w.info;
		return true;
	}
	return false;
}

void wreckPropShapes(const WreckInfo &info, const iIMDShape *&L, const iIMDShape *&R)
{
	propShapes(info, L, R);
}

bool pose(const FEATURE *f, unsigned renderTime, Placement &out)
{
	if (f == nullptr) { return false; }
	for (const Wreck &w : s_wrecks)
	{
		if (w.id != f->id) { continue; }
		const unsigned t = renderTime > w.born ? renderTime - w.born : 0;
		if (w.pushT != 0 && t >= w.dur && renderTime < w.pushT + PUSH_MS)
		{
			// (27.11. 22:05) beiseitegeschoben: rutscht in die neue Lage (die Spiellage steht schon im Feature)
			const float u = renderTime <= w.pushT ? 0.f : static_cast<float>(renderTime - w.pushT) / static_cast<float>(PUSH_MS);
			const float e = 1.f - (1.f - u) * (1.f - u);
			out.x = w.px0 + static_cast<int>(static_cast<float>(w.xe - w.px0) * e);
			out.y = w.py0 + static_cast<int>(static_cast<float>(w.ye - w.py0) * e);
			out.z = w.pz0 + static_cast<int>(static_cast<float>(f->pos.z - w.pz0) * e + 4.f * std::sin(u * 3.14159f));
			out.pitch = f->rot.pitch;
			out.roll = f->rot.roll;
			return true;
		}
		if (t >= w.dur) { return false; }
		const Pose p = poseAt(w, t);
		out.x = p.x; out.y = p.y; out.z = p.z; out.pitch = p.pitch; out.roll = p.roll;
		return true;
	}
	return false;
}

bool onDroidDestroyed(const DROID *psDel, GameWorld &world)
{
	if (psDel == nullptr || &world != &gameWorld) { return false; }
	loadStats();
	if (s_all.empty()) { return false; }
	// nur Bodenfahrzeuge: keine Personen, Cyborgs, Transporter, VTOLs
	if (psDel->droidType == DROID_PERSON || psDel->isCyborg() || psDel->isTransporter() || psDel->isVtol()) { return false; }
	if (modlayer::layerOf(psDel) != modlayer::SURFACE) { return false; }

	// (23.11. 03:05) starke Explosion: Rumpf fliegt
	if (s_kill.strong && s_kill.id == psDel->id && s_kill.time == gameTime)
	{
		s_kill = KillNote();
		if (launchHull(psDel, world)) { return true; }
	}

	const int x = psDel->pos.x;
	const int y = psDel->pos.y;
	if (!worldOnMap(world.map, x, y)) { return false; }
	MAPTILE *tile = mapTile(world.map, map_coord(x), map_coord(y));
	if (tile == nullptr || tile->psObject != nullptr) { return false; }   // Bauwerk / Feature auf der Kachel
	const unsigned char tt = terrainType(tile);
	if (tt == TER_WATER || tt == TER_CLIFFFACE) { return false; }

	for (const Wreck &w : s_wrecks)
	{
		const int dx = w.xe - x, dy = w.ye - y;
		if (dx * dx + dy * dy < MIN_DIST * MIN_DIST) { return false; }
	}

	if (gameRand(100) >= CHANCE) { return false; }   // 20 %: normale Zerstoerung

	// ---- Todesanimation festlegen (alles ganzzahlig und aus gameRand: auf allen Rechnern gleich)
	const int v0 = psDel->sMove.speed;
	const bool moving = v0 >= 60;
	const int dirMove = moving ? static_cast<int>(psDel->sMove.moveDir) : static_cast<int>(psDel->rot.direction);
	int variant = TIP;
	int tiles = 0;   // Rollweite in Kacheln
	{
		const unsigned r = gameRand(100);
		if (moving)
		{
			variant = r < 60 ? TIP : (r < 88 ? FLIP : DOUBLE_FLIP);
			if (variant == TIP) { const unsigned q = gameRand(10); tiles = q < 5 ? 1 : (q < 9 ? 2 : 3); }
			else if (variant == FLIP) { tiles = 1; }
			else { tiles = 3; }
		}
	}
	const int sign = gameRand(2) == 0 ? 1 : -1;
	int rollTotal = 90;
	if (variant == FLIP) { rollTotal = gameRand(2) == 0 ? 270 : 180; }
	else if (variant == DOUBLE_FLIP) { rollTotal = gameRand(2) == 0 ? 630 : 540; }
	rollTotal *= sign;

	// Weg pruefen: bei Hindernissen frueher stehen bleiben
	const int h0 = map_Height(world.map, x, y);
	int reach = 0;
	for (int s = 16; s <= tiles * TILE; s += 16)
	{
		const int px = x + iSinR(static_cast<uint16_t>(dirMove), s);
		const int py = y + iCosR(static_cast<uint16_t>(dirMove), s);
		if (!worldOnMap(world.map, px, py)) { break; }
		const int tx = map_coord(px), ty = map_coord(py);
		if (fpathBlockingTile(world.map, tx, ty, PROPULSION_TYPE_WHEELED)) { break; }
		MAPTILE *t = mapTile(world.map, tx, ty);
		if (t == nullptr || t->psObject != nullptr) { break; }
		const unsigned char ttt = terrainType(t);
		if (ttt == TER_WATER || ttt == TER_CLIFFFACE) { break; }
		if (std::abs(map_Height(world.map, px, py) - h0) > 90) { break; }
		reach = s;
	}
	if (reach < 24) { reach = 0; }
	if (reach == 0 && variant != TIP) { variant = TIP; rollTotal = sign * 90; }
	const int xe = x + iSinR(static_cast<uint16_t>(dirMove), reach);
	const int ye = y + iCosR(static_cast<uint16_t>(dirMove), reach);

	const BODY_STATS *body = psDel->getBodyStats();
	const BODY_SIZE size = body != nullptr ? body->size : SIZE_MEDIUM;
	FEATURE_STATS *stat = nullptr;
	if (body != nullptr)
	{
		const auto it = s_byBody.find(body->id.toStdString());
		if (it != s_byBody.end()) { stat = it->second; }
	}
	// (29.11. 18:44 "Aus einem Python, Ketten, schwere Kanone ist ein Scavenger-Wrack geworden"): Rumpf ohne eigenes Wrack-Modell -
	// das Fahrzeug selbst bleibt verkohlt liegen (Rumpf, Laufwerk, Tuerme); die Feature-Art (Lebenspunkte, Groesse) wie bisher nach Groesse
	const bool ownModel = stat == nullptr && body != nullptr && body->pIMD != nullptr && body->pIMD->displayModel() != nullptr;
	if (stat == nullptr)
	{
		int cls = size <= SIZE_LIGHT ? 0 : (size == SIZE_MEDIUM ? 1 : 2);
		if (s_stats[cls].empty())
		{
			for (int c = 0; c < 3; c++) { if (!s_stats[c].empty()) { cls = c; break; } }
		}
		if (s_stats[cls].empty()) { return false; }
		stat = s_stats[cls][gameRand(static_cast<uint32_t>(s_stats[cls].size()))];
	}

	while (s_wrecks.size() >= MAX_WRECKS)
	{
		FEATURE *old = static_cast<FEATURE *>(getBaseObjFromId(world.objects.features[0], s_wrecks.front().id));
		releaseBlock(world, s_wrecks.front());
		if (old != nullptr && !old->died) { removeFeature(old, world); }
		s_wrecks.pop_front();
	}

	FEATURE *f = buildFeature(world, stat, xe, ye, false);
	if (f == nullptr) { return false; }
	// wer das Fahrzeug sah, sieht auch das Wrack sofort (sonst wuerde die Todesanimation die ersten Zehntelsekunden fehlen)
	for (int p = 0; p < MAX_PLAYERS; p++) { f->visible[p] = psDel->visible[p]; }

	Wreck w;
	w.id = f->id;
	w.born = gameTime;
	w.x0 = x; w.y0 = y; w.xe = xe; w.ye = ye;
	w.dirMove = dirMove;
	w.variant = variant;
	const int vEff = std::max(v0, 250);
	const int ms = reach > 0 ? 2000 * reach / vEff : 0;
	w.dur = variant == TIP ? static_cast<unsigned>(std::max(800, std::min(2200, ms)))
	      : (variant == FLIP ? static_cast<unsigned>(std::max(1500, std::min(2000, ms))) : static_cast<unsigned>(std::max(2400, std::min(3200, ms))));
	w.rollTotal = rollTotal;
	const auto *imd = stat->psImd;
	w.halfH = imd != nullptr ? (imd->max.y - imd->min.y) / 2 : 12;
	w.halfW = imd != nullptr ? (imd->max.x - imd->min.x) / 2 : 12;
	if (ownModel)
	{
		WreckInfo wi;
		for (int c = 0; c < DROID_MAXCOMP; ++c) { wi.parts[c] = psDel->asBits[c]; }
		Vector3f mn, mx;
		if (partsBounds(wi, mn, mx))
		{
			w.hull = true;   // verkohlt, Drehpunkt in der Mitte (wie der hochgeschleuderte Rumpf)
			w.full = true;
			f->sDisplay.imd = body->pIMD;
			w.halfH = std::max(2, static_cast<int>(mx.y - mn.y) / 2);
			w.halfW = std::max(2, static_cast<int>(mx.x - mn.x) / 2);
			w.halfL = std::max(2, static_cast<int>(mx.z - mn.z) / 2);
		}
	}

	// Endlage ins Feature schreiben (Richtung des Fahrzeugs, gekippt wie am Ende der Animation)
	const int finalRoll = static_cast<int>((static_cast<int64_t>(rollTotal) * 65536 / 360) & 0xFFFF);
	const int ground = map_Height(world.map, xe, ye);
	const int lift = std::abs(iCosR(static_cast<uint16_t>(finalRoll), w.halfH)) + std::abs(iSinR(static_cast<uint16_t>(finalRoll), w.halfW)) + 1;
	featureSetWreckPose(f, psDel->rot.direction, finalRoll, ground + lift);
	// Bauplan merken (Bergen: Abschlepp-Lkw bringt das Wrack zur Reparaturstation)
	static_assert(DROID_MAXCOMP <= 16, "WreckInfo zu klein");
	w.info.droidType = static_cast<uint8_t>(psDel->droidType);
	w.info.numWeaps = static_cast<uint8_t>(std::min<unsigned>(psDel->numWeaps, MAX_WEAPONS));
	for (int c = 0; c < DROID_MAXCOMP; ++c) { w.info.parts[c] = psDel->asBits[c]; }
	for (unsigned i = 0; i < w.info.numWeaps; ++i) { w.info.weaps[i] = psDel->asWeaps[i].nStat; }
	w.info.slots = psDel->modSlots;
	w.info.stats = stat;
	w.hasInfo = true;
	s_wrecks.push_back(w);
	return true;
}

namespace
{
// (Wunsch 27.11. 22:05 "Alle Fahrzeuge und Panzereinheiten sollen ... Wracks beiseite schieben. Damit es bei Engpaessen keine
// Totalblockaden gibt. Nur Infanterie nicht und Cyborgs.") Ein fahrendes Bodenfahrzeug (Rad, Kette, Halbkette, Luftkissen), das auf ein
// liegendes Wrack zufaehrt, schiebt es eine Kachel zur Seite (zuerst zur Seite, auf der das Wrack liegt, dann zur anderen, dann schraeg
// nach vorn, zuletzt geradeaus). Ist ringsum kein Platz (Engpass zwischen Felsen), wird es plattgefahren. Alles im Spielschritt aus
// synchronen Werten (Lage, Fahrtrichtung) - auf allen Rechnern gleich. Die Einheiten-Schieberei (Shuffle) bleibt aus.
bool pusher(const DROID *d)
{
	if (d == nullptr || d->died || d->droidType == DROID_PERSON || d->isCyborg() || d->isVtol() || d->isTransporter()) { return false; }
	if (modlayer::layerOf(d) != modlayer::SURFACE || d->getPropulsionStats() == nullptr) { return false; }
	const PROPULSION_TYPE p = modlayer::effectivePropulsion(d, d->getPropulsionStats()->propulsionType);
	return p == PROPULSION_TYPE_WHEELED || p == PROPULSION_TYPE_TRACKED || p == PROPULSION_TYPE_HALF_TRACKED || p == PROPULSION_TYPE_HOVER;
}

/// darf ein Wrack auf diese Kachel? (frei fuer Raeder, kein anderes Wrack, kein Bauwerk/Feature, kein Wasser/Steilhang, keine Bodeneinheit)
bool freeForWreck(GameWorld &world, int tx, int ty, int fromZ)
{
	if (tx <= 1 || ty <= 1 || tx >= world.map.width - 2 || ty >= world.map.height - 2) { return false; }
	const uint8_t *c = tileCount(world, tx, ty);
	if (c == nullptr || *c > 0) { return false; }
	if (fpathBlockingTile(world.map, tx, ty, PROPULSION_TYPE_WHEELED)) { return false; }
	MAPTILE *t = mapTile(world.map, tx, ty);
	if (t == nullptr || t->psObject != nullptr) { return false; }
	const unsigned char tt = terrainType(t);
	if (tt == TER_WATER || tt == TER_CLIFFFACE) { return false; }
	const int cx = world_coord(tx) + TILE_UNITS / 2, cy = world_coord(ty) + TILE_UNITS / 2;
	if (std::abs(map_Height(world.map, cx, cy) - fromZ) > 90) { return false; }
	for (const Wreck &o : s_wrecks)
	{
		if (map_coord(o.xe) == tx && map_coord(o.ye) == ty) { return false; }
	}
	for (BASE_OBJECT *o : gridStartIterate(cx, cy, TILE_UNITS * 3 / 4))
	{
		if (o->type == OBJ_DROID && !o->died && map_coord(o->pos.x) == tx && map_coord(o->pos.y) == ty
		    && !static_cast<const DROID *>(o)->isVtol() && modlayer::layerOf(o) == modlayer::SURFACE)
		{
			return false;
		}
	}
	return true;
}

/// Richtung (Weltmass) auf einen Nachbar-Schritt (-1/0/1 je Achse) runden
void snapDir(float x, float y, int &dx, int &dy)
{
	const float l = std::sqrt(x * x + y * y);
	if (l < 0.001f) { dx = dy = 0; return; }
	x /= l; y /= l;
	dx = x > 0.38f ? 1 : (x < -0.38f ? -1 : 0);
	dy = y > 0.38f ? 1 : (y < -0.38f ? -1 : 0);
}

/// Wrack w vom Fahrzeug d wegschieben. false = kein Platz (dann plattfahren)
bool pushWreck(GameWorld &world, Wreck &w, FEATURE *f, const DROID *d)
{
	const float fx = static_cast<float>(iSinR(static_cast<uint16_t>(d->sMove.moveDir), 1024)) / 1024.f;
	const float fy = static_cast<float>(iCosR(static_cast<uint16_t>(d->sMove.moveDir), 1024)) / 1024.f;
	const float rx = static_cast<float>(w.xe - d->pos.x), ry = static_cast<float>(w.ye - d->pos.y);
	// auf welcher Seite der Fahrlinie liegt das Wrack? (genau auf der Linie: nach der Wrack-Kennung)
	const float cross = fx * ry - fy * rx;
	const float sgn = cross > 1.f ? 1.f : (cross < -1.f ? -1.f : ((w.id & 1) ? 1.f : -1.f));
	const float lx = -fy * sgn, ly = fx * sgn;   // Seitenrichtung zum Wrack hin
	const float cand[5][2] = {{lx, ly}, {lx + fx, ly + fy}, {-lx, -ly}, {-lx + fx, -ly + fy}, {fx, fy}};
	const int fromZ = map_Height(world.map, w.xe, w.ye);
	const int tx0 = map_coord(w.xe), ty0 = map_coord(w.ye);
	for (const auto &c : cand)
	{
		int sx = 0, sy = 0;
		snapDir(c[0], c[1], sx, sy);
		if (sx == 0 && sy == 0) { continue; }
		if (!freeForWreck(world, tx0 + sx, ty0 + sy, fromZ)) { continue; }
		// verschieben: Kachel-Sperre mitnehmen, Lage ins Feature schreiben
		releaseBlock(world, w);
		w.px0 = w.xe; w.py0 = w.ye; w.pz0 = f->pos.z;
		w.xe += sx * TILE_UNITS; w.ye += sy * TILE_UNITS;   // eine Kachel weiter (Viertel-Raster: 64)
		f->pos.x = w.xe; f->pos.y = w.ye;
		gridNoteFeaturesChanged();   // (30.11.) the grid keeps the features sorted until one moves
		const int lift = std::abs(iCosR(f->rot.roll, w.halfH)) + std::abs(iSinR(f->rot.roll, w.halfW)) + 1;
		f->pos.z = map_Height(world.map, w.xe, w.ye) + (w.hull ? liftFor(w.halfH, w.halfW, f->rot.roll) : lift);
		w.pushT = gameTime;
		claimBlock(world, w);
		syncDebug("wreckPush %u -> (%d,%d) by %u", w.id, w.xe, w.ye, d->id);
		if (visibleAt(w.xe, w.ye))
		{
			Vector3i dp(w.px0 + (w.xe - w.px0) / 2, map_Height(world.map, w.xe, w.ye) + 6, w.py0 + (w.ye - w.py0) / 2);
			const unsigned it = gameTime - deltaGameTime / 2 + 1;
			addEffect(&dp, EFFECT_EXPLOSION, EXPLOSION_TYPE_KICKUP, false, nullptr, 0, it);
			playNamed("wreckcrash_a.ogg", s_trackCrash[0], w.xe, w.ye);
		}
		return true;
	}
	return false;
}

void pushTick(GameWorld &world)
{
	std::vector<uint32_t> crush;
	for (Wreck &w : s_wrecks)
	{
		if (!w.blockDone || gameTime - w.born < w.dur) { continue; }   // fliegt/rollt noch
		if (w.pushT != 0 && gameTime - w.pushT < PUSH_PAUSE) { continue; }
		const DROID *by = nullptr;
		for (BASE_OBJECT *o : gridStartIterate(w.xe, w.ye, 200))
		{
			if (o->type != OBJ_DROID) { continue; }
			const DROID *d = static_cast<const DROID *>(o);
			if (!pusher(d) || d->sMove.speed < 16) { continue; }
			const int dx = w.xe - d->pos.x, dy = w.ye - d->pos.y;
			const int dist = iHypot(dx, dy);
			if (dist > moveObjRadius(d) + 44) { continue; }
			// faehrt darauf zu (hoechstens 70 Grad neben der Fahrtrichtung)?
			const int64_t dot = int64_t(dx) * iSinR(static_cast<uint16_t>(d->sMove.moveDir), 1024) + int64_t(dy) * iCosR(static_cast<uint16_t>(d->sMove.moveDir), 1024);
			if (dist > 8 && dot * 100 < int64_t(dist) * 1024 * 34) { continue; }
			by = d;
			break;
		}
		if (by == nullptr) { continue; }
		// (30.11.) das Merkmal erst suchen, wenn jemand schiebt: die Suche geht die ganze Merkmal-Liste durch (frueher je Wrack und Spielschritt)
		FEATURE *f = static_cast<FEATURE *>(getBaseObjFromId(world.objects.features[0], w.id));
		if (f == nullptr || f->died) { continue; }
		if (!pushWreck(world, w, f, by))
		{
			crush.push_back(w.id);   // kein Platz ringsum: plattgefahren
		}
	}
	for (uint32_t id : crush)
	{
		FEATURE *f = static_cast<FEATURE *>(getBaseObjFromId(world.objects.features[0], id));
		if (f == nullptr || f->died) { continue; }
		syncDebug("wreckCrush %u", id);
		if (visibleAt(f->pos.x, f->pos.y))
		{
			Vector3i dp(f->pos.x, map_Height(world.map, f->pos.x, f->pos.y) + 6, f->pos.y);
			const unsigned it = gameTime - deltaGameTime / 2 + 1;
			addEffect(&dp, EFFECT_EXPLOSION, EXPLOSION_TYPE_KICKUP, false, nullptr, 0, it);
			addEffect(&dp, EFFECT_EXPLOSION, EXPLOSION_TYPE_SMALL, false, nullptr, 0, it);
			playNamed("wreckcrash_b.ogg", s_trackCrash[1], f->pos.x, f->pos.y);
		}
		clearWreck(f, world);
	}
}
} // namespace

bool pushableTile(int tx, int ty)
{
	if (s_tileCnt.empty() || modlayermap::resident() != modlayer::SURFACE) { return false; }
	if (tx < 0 || ty < 0 || tx >= s_cntW || ty >= s_cntH) { return false; }
	return s_tileCnt[static_cast<size_t>(tx) + static_cast<size_t>(ty) * static_cast<size_t>(s_cntW)] > 0;
}

void tick(GameWorld &world)
{
	if (s_wrecks.empty()) { return; }
	pushTick(world);
	const bool newSecond = !(s_have && gameTime / 1000 == s_lastSec);
	if (newSecond) { s_have = true; s_lastSec = gameTime / 1000; }
	const unsigned it = gameTime - deltaGameTime / 2 + 1;
	for (auto w = s_wrecks.begin(); w != s_wrecks.end();)
	{
		const unsigned age = gameTime - w->born;
		if (!w->blockDone && age >= w->dur)
		{
			// gelandet: Kachel sperren, falls sie nicht ohnehin gesperrt ist (Gebaeude, Fels, Wasser)
			w->blockDone = true;
			claimBlock(world, *w);
		}
		// ---- Todesanimation: Anzeige-Effekte in jedem Spielschritt (nur lokal, aendert den Spielzustand nicht)
		if (age <= w->dur + 100)
		{
			const Pose p = poseAt(*w, std::min(age, w->dur));
			const bool seen = visibleAt(p.x, p.y);
			if (!w->startFx && w->variant == LAUNCH)
			{
				w->startFx = true;
				if (visibleAt(w->x0, w->y0)) { launchStartFx(*w, w->h0, it); }
			}
			if (!w->startFx)
			{
				// Beginn: Explosion am Todespunkt, Motorheulen
				w->startFx = true;
				if (visibleAt(w->x0, w->y0))
				{
					Vector3i pos(w->x0, p.z + 14, w->y0);
					addEffect(&pos, EFFECT_EXPLOSION, EXPLOSION_TYPE_MEDIUM, false, nullptr, 0, it);
					audio_PlayStaticTrack(w->x0, w->y0, ID_SOUND_EXPLOSION);
					if (w->xe != w->x0 || w->ye != w->y0) { playNamed("wreckrev.ogg", s_trackRev, w->x0, w->y0); }
				}
			}
			if (seen && age < w->dur)
			{
				// Rauchspur und Funken waehrend der Fahrt
				const int ox = static_cast<int>((age / 100 * 37u + w->id * 11u) % 17u) - 8;
				const int oy = static_cast<int>((age / 100 * 53u + w->id * 7u) % 17u) - 8;
				Vector3i sp(p.x + ox, p.z + 22, p.y + oy);
				addEffect(&sp, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING_HIGH, false, nullptr, 0, it);
				if ((age / 100) % 3 == 0)
				{
					Vector3i ep(p.x + oy, p.z + 12, p.y + ox);
					addEffect(&ep, EFFECT_EXPLOSION, EXPLOSION_TYPE_SMALL, false, nullptr, 0, it);
				}
			}
			// (07.12., C&C3 PhysicsBehavior) Aufschlag und erster Abpraller: Staub und Klang; der zweite (letzte) Aufschlag unten
			if (w->variant == LAUNCH && w->bounceFx < 2 && age >= (w->bounceFx == 0 ? w->dur * 60 / 100 : w->dur * 78 / 100))
			{
				const unsigned b = w->bounceFx++;
				if (seen)
				{
					Vector3i dp(p.x, map_Height(gameWorld.map, p.x, p.y) + 4, p.y);
					addEffect(&dp, EFFECT_EXPLOSION, EXPLOSION_TYPE_KICKUP, false, nullptr, 0, it);
					if (b == 0)
					{
						addEffect(&dp, EFFECT_EXPLOSION, EXPLOSION_TYPE_SMALL, false, nullptr, 0, it);
						playNamed("wreckcrash_c.ogg", s_trackCrash[2], p.x, p.y);
					}
					else { playNamed("wreckcrash_b.ogg", s_trackCrash[1], p.x, p.y); }
				}
			}
			// Aufprall-/Schleifgeraeusch (kurz nach Beginn des Kippens; laenger bei Ueberschlaegen)
			if (!w->crashPlayed && age >= (w->variant == LAUNCH ? w->dur * 89 / 100 : w->dur / 4))
			{
				w->crashPlayed = true;
				if (seen)
				{
					const int vi = (w->variant == LAUNCH) ? TIP : std::min(w->variant, 2);   // LAUNCH: zuletzt nur noch ein leichtes Aufsetzen
					const char *snd = vi == TIP ? "wreckcrash_a.ogg" : (vi == FLIP ? "wreckcrash_b.ogg" : "wreckcrash_c.ogg");
					playNamed(snd, s_trackCrash[vi], p.x, p.y);
					if (w->variant == LAUNCH)
					{
						Vector3i dp(p.x, w->hE + 4, p.y);
						addEffect(&dp, EFFECT_EXPLOSION, EXPLOSION_TYPE_KICKUP, false, nullptr, 0, it);
						addEffect(&dp, EFFECT_EXPLOSION, EXPLOSION_TYPE_SMALL, false, nullptr, 0, it);
					}
				}
			}
			if (!w->endFx && age >= w->dur)
			{
				w->endFx = true;
				if (seen)
				{
					// Endlage: Brandherd, der einige Zeit Flammen und Rauch erzeugt
					Vector3i pos(w->xe, p.z + 10, w->ye);
					addEffect(&pos, EFFECT_EXPLOSION, EXPLOSION_TYPE_SMALL, false, nullptr, 0, it);
					effectGiveAuxVar(16);
					effectGiveAuxVarSec(FIRE_TIME);
					Vector3i fp(w->xe, p.z + 8, w->ye);
					addEffect(&fp, EFFECT_FIRE, FIRE_TYPE_SMOKY, false, nullptr, 0, it);
				}
			}
		}
		if (!newSecond) { ++w; continue; }

		FEATURE *f = static_cast<FEATURE *>(getBaseObjFromId(world.objects.features[0], w->id));
		if (f == nullptr || f->died)
		{
			releaseBlock(world, *w);
			w = s_wrecks.erase(w);
			continue;
		}
		if (age >= LIFE)
		{
			releaseBlock(world, *w);
			removeFeature(f, world);
			w = s_wrecks.erase(w);
			continue;
		}
		const bool smoke = age >= w->dur && (age < SMOKE_ALL || (age < SMOKE_END && ((gameTime / 1000) & 1) == 0));
		if (smoke && f->visibleForLocalDisplay())
		{
			// Versatz nur aus der Objekt-ID (keine Spielzufallszahl: dieser Zweig haengt von der lokalen Sichtbarkeit ab)
			const int ox = static_cast<int>((w->id * 37u) % 21u) - 10;
			const int oy = static_cast<int>((w->id * 53u) % 21u) - 10;
			Vector3i sp(w->xe + ox, f->pos.z + 20, w->ye + oy);
			addEffect(&sp, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING_HIGH, false, nullptr, 0, it);
		}
		++w;
	}
}

bool wreckInfo(const FEATURE *f, WreckInfo &out)
{
	if (f == nullptr || f->died) { return false; }
	for (const Wreck &w : s_wrecks)
	{
		if (w.id != f->id) { continue; }
		if (!w.hasInfo || gameTime - w.born < w.dur) { return false; }   // noch in der Todesanimation
		out = w.info;
		return true;
	}
	return false;
}

std::vector<SavedWreck> saveState()
{
	std::vector<SavedWreck> out;
	for (const Wreck &w : s_wrecks)
	{
		SavedWreck s;
		s.featureId = w.id;
		s.age = gameTime - w.born;
		s.xe = w.xe; s.ye = w.ye;
		s.halfH = w.halfH; s.halfW = w.halfW;
		s.rollTotal = w.rollTotal;
		s.hasInfo = w.hasInfo;
		s.info = w.info;
		s.hull = w.hull;
		s.full = w.full;
		out.push_back(s);
	}
	return out;
}

void loadState(const std::vector<SavedWreck> &wrecks, GameWorld &world)
{
	loadStats();
	for (const SavedWreck &s : wrecks)
	{
		FEATURE *f = static_cast<FEATURE *>(getBaseObjFromId(world.objects.features[0], s.featureId));
		if (f == nullptr || f->died || !isWreckStats(f->psStats)) { continue; }
		Wreck w;
		w.id = f->id;
		w.born = gameTime >= s.age ? gameTime - s.age : 0;
		w.x0 = s.xe; w.y0 = s.ye; w.xe = s.xe; w.ye = s.ye;
		w.dirMove = f->rot.direction;
		w.variant = TIP;
		w.dur = 0;                       // gelandet (keine Todesanimation mehr)
		w.rollTotal = s.rollTotal;
		w.halfH = s.halfH; w.halfW = s.halfW;
		w.startFx = w.crashPlayed = w.endFx = true;
		w.info = s.info;
		w.hasInfo = s.hasInfo;
		if (s.hull && s.hasInfo && s.info.parts[COMP_BODY] < asBodyStats.size() && asBodyStats[s.info.parts[COMP_BODY]].pIMD != nullptr)
		{
			w.hull = true;   // (23.11.) hochgeschleuderter Rumpf: wieder das Rumpf-Modell zeigen
			w.full = s.full;   // (29.11.) ganzes Fahrzeug
			f->sDisplay.imd = asBodyStats[s.info.parts[COMP_BODY]].pIMD;
		}
		// Lage wie vor dem Speichern (der Spielstand kennt die Hoehe des liegenden Wracks nicht)
		const int finalRoll = static_cast<int>((static_cast<int64_t>(w.rollTotal) * 65536 / 360) & 0xFFFF);
		const int lift = std::abs(iCosR(static_cast<uint16_t>(finalRoll), w.halfH)) + std::abs(iSinR(static_cast<uint16_t>(finalRoll), w.halfW)) + 1;
		featureSetWreckPose(f, f->rot.direction, finalRoll, map_Height(world.map, w.xe, w.ye) + lift);
		s_wrecks.push_back(w);
	}
}

FEATURE *wreckAtTile(GameWorld &world, int tileX, int tileY)
{
	for (const Wreck &w : s_wrecks)
	{
		if (gameTime - w.born < w.dur || map_coord(w.xe) != tileX || map_coord(w.ye) != tileY) { continue; }
		FEATURE *f = static_cast<FEATURE *>(getBaseObjFromId(world.objects.features[0], w.id));
		if (f != nullptr && !f->died) { return f; }
	}
	return nullptr;
}

bool landed(const FEATURE *f)
{
	if (f == nullptr || f->died) { return false; }
	for (const Wreck &w : s_wrecks)
	{
		if (w.id == f->id) { return gameTime - w.born >= w.dur; }
	}
	return true;
}

int clearWreck(FEATURE *f, GameWorld &world)
{
	if (f == nullptr || f->died || !isWreckStats(f->psStats)) { return -1; }
	int scrap = 15;
	for (auto w = s_wrecks.begin(); w != s_wrecks.end(); ++w)
	{
		if (w->id != f->id) { continue; }
		if (gameTime - w->born < w->dur) { return -1; }   // fliegt/rollt noch
		if (w->hasInfo && w->info.parts[COMP_BODY] < asBodyStats.size() && w->info.parts[COMP_PROPULSION] < asPropulsionStats.size())
		{
			DROID_TEMPLATE templ;
			for (int c = 0; c < DROID_MAXCOMP; ++c) { templ.asParts[c] = static_cast<uint16_t>(w->info.parts[c]); }
			templ.numWeaps = static_cast<int8_t>(std::min<unsigned>(w->info.numWeaps, MAX_WEAPONS));
			for (int i = 0; i < templ.numWeaps; ++i) { templ.asWeaps[i] = w->info.weaps[i]; }
			templ.droidType = static_cast<DROID_TYPE>(w->info.droidType);
			templ.modSlots = w->info.slots;
			scrap = std::max(5, static_cast<int>(calcTemplatePower(&templ)) / 10);
		}
		releaseBlock(world, *w);
		s_wrecks.erase(w);
		break;
	}
	removeFeature(f, world);
	return scrap;
}

bool takeWreck(FEATURE *f, GameWorld &world, WreckInfo &out)
{
	if (f == nullptr || f->died) { return false; }
	for (auto w = s_wrecks.begin(); w != s_wrecks.end(); ++w)
	{
		if (w->id != f->id) { continue; }
		if (!w->hasInfo || gameTime - w->born < w->dur) { return false; }
		out = w->info;
		releaseBlock(world, *w);
		s_wrecks.erase(w);
		removeFeature(f, world);
		return true;
	}
	return false;
}

void reset()
{
	s_wrecks.clear();
	s_tileCnt.clear();
	s_cntW = s_cntH = 0;
	s_cached = false;
	s_cachedNum = 0;
	s_have = false;
	s_trackRev = -2;
	for (int &t : s_trackCrash) { t = -2; }
	for (auto &v : s_stats) { v.clear(); }
	s_all.clear();
	s_byBody.clear();
}
}
