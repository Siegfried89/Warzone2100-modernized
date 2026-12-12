// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54): Grabepanzer - siehe modburrow.h
#include "modburrow.h"

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/sound/audio.h"
#include "lib/netplay/sync_debug.h"
#include "action.h"
#include "display3d.h"
#include "droid.h"
#include "effects.h"
#include "fpath.h"
#include "game_world.h"
#include "map.h"
#include "modarty.h"
#include "modlayer.h"
#include "modceiling.h"
#include "modlayermap.h"
#include "modvoxel.h"
#include "objmem.h"
#include "order.h"
#include "orderdef.h"
#include "stats.h"

#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/gtx/transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <map>
#include <string>

namespace modburrow
{
namespace
{
constexpr int SINK_FULL = 1000;        // eingegraben (Rumpf im Boden, Turm frei)
constexpr int SINK_TUNNEL = 1700;      // ganz unter der Erde (beim Tunnel)
constexpr int SINK_MS = 2600;          // Eingraben/Ausgraben
constexpr int TUNNEL_MS = 3200;        // senkrecht hinab/hinauf bohren
constexpr int TUNNEL_PERMS = (SINK_TUNNEL * 1000) / TUNNEL_MS;   // Absinken je Sekunde im Tunnel
constexpr int SINK_PERMS = (SINK_FULL * 1000) / SINK_MS;

constexpr int SPLIT = DIST_TILE / TILE_UNITS;   // Viertel-Raster: Felder je grosser Kachel (sonst 1)

enum Phase : int { PH_NONE = 0, PH_DOWN = 1, PH_UP = 2 };   // Tunnel: hinab/hinauf bohren, danach auftauchen (sink laeuft auf 0)

struct St
{
	int sink = 0;              // 0 .. SINK_TUNNEL (Promille der Rumpfhoehe)
	int phase = PH_NONE;       // Tunnel unterwegs
	bool arrived = false;      // Tunnel: schon in der anderen Ebene, taucht auf
	int target = -1;           // (11.12.) Ziel-Ebene des Tunnels (Nummer)
	unsigned last = 0;         // letzter Spielschritt
	// (Nutzer 11.12. 19:02) freies Graben im Blockvolumen
	bool d3 = false;
	float x = 0.f, y = 0.f, z = 0.f;   // Lage (Welt), z = Hoehe der Unterkante
	float yaw = 0.f, pitch = 0.f;      // Richtung (Bogenmass, WZ-Richtung), Neigung (+ = Bug hoch)
	float speed = 0.f;                 // aktuelle Fahrt (Welt-Einheiten/s, weich)
	// (Nutzer 11.12. 21:41 "buchstaeblich durch die Decke bricht"): im Fels ueber der Hoehle / faellt durch das Loch
	bool below = false, falling = false;
	// (12.12., Rueckweg nach oben) aus der Hoehle in den Fels (Wand oder Decke) und durch ihn hinauf in die Ebene darueber
	bool up = false;
	float vz = 0.f;
	std::deque<glm::vec3> trail;       // letzte Lagen (fuer den Schacht ueber der Hoehle)
	float rubAcc = 0.f;
	uint32_t rubN = 0;
	unsigned breakAt = 0;              // Durchbruch (Spielzeit), fuer Brocken und Staub
	bool breakFx = false;
};
std::map<uint32_t, St> s_st;
int s_propIdx = -2;

// freies Graben: Untergrund-Tiefe (unter der Oberflaeche an der Stelle), Groesse der Bohrung, Fahrt
constexpr float DIG_ROOF = 380.f;        // so viel Fels liegt zwischen Oberflaeche und dem Bereich ueber der Hoehle
constexpr float DIG_ABOVE = 150.f;       // dort beginnt er ueber der Hoehlendecke (bohrt weiter, bis er durchbricht)
constexpr float DIG_R_NOSE = 71.f;       // Bohrkopf
constexpr float DIG_R_BODY = 64.f;       // Rumpf
constexpr float DIG_FLOOR = 8.f;         // Boden der Roehre knapp unter der Unterkante
constexpr float DIG_SPEED = 95.f;        // volle Fahrt im Fels
constexpr float DIG_TURN = 1.0f;         // rad/s
constexpr float DIG_PITCH_RATE = 0.6f;   // rad/s
constexpr float DIG_PITCH_MIN = -0.72f, DIG_PITCH_MAX = 0.6f;

struct Input { float throttle = 0.f, turn = 0.f, pitch = 0.f; unsigned at = 0; };
std::map<uint32_t, Input> s_in;
bool freshInput(uint32_t id, Input &out)
{
	const auto it = s_in.find(id);
	// frisch nach Spielzeit (nicht Echtzeit: bei sehr niedriger Bildrate vergingen zwischen Bild und Spielschritt Sekunden)
	if (it == s_in.end() || gameTime - std::min(gameTime, it->second.at) > 600u) { return false; }
	out = it->second;
	return true;
}

int propIndex()
{
	if (s_propIdx == -2)
	{
		s_propIdx = -1;
		for (size_t i = 0; i < asPropulsionStats.size(); ++i)
		{
			if (asPropulsionStats[i].id == "ModBurrowTracks") { s_propIdx = static_cast<int>(i); break; }
		}
	}
	return s_propIdx;
}

bool wantsBuried(const DROID *d) { return (d->secondaryOrder & DSS_ARTY_SET) != 0; }

/// Anzeige: Erdbrocken und Staub rund um das Fahrzeug (nur Bild, kein Spielzustand)
void dirt(const DROID *d, int strength)
{
	if (d == nullptr || modlayer::layerOf(d) != modlayer::current() || d->visibleForLocalDisplay() == 0) { return; }
	static iIMDBaseShape *s_clod = nullptr;
	static unsigned s_gen = 0;
	if (modelCacheStale(s_gen)) { s_clod = modelGet("moddirtclod.pie"); }
	static std::map<uint32_t, unsigned> s_lastFx;
	unsigned &lf = s_lastFx[d->id];
	if (realTime - lf < 160u && lf != 0) { return; }
	lf = std::max(1u, realTime);
	if (!clipXY(d->pos.x, d->pos.y)) { return; }
	if (s_clod != nullptr && s_clod->displayModel() != nullptr)
	{
		for (int i = 0; i < strength; ++i)
		{
			const float a = static_cast<float>(rand() % 628) / 100.f;
			const float r = 20.f + static_cast<float>(rand() % 30);
			Vector3i p(d->pos.x + static_cast<int>(std::cos(a) * r), d->pos.z + 4, d->pos.y + static_cast<int>(std::sin(a) * r));
			Vector3f vel(std::cos(a) * (60.f + static_cast<float>(rand() % 90)), static_cast<float>(160 + rand() % 200), std::sin(a) * (60.f + static_cast<float>(rand() % 90)));
			addEffect(&p, EFFECT_GRAVITON, GRAVITON_TYPE_DIRT, true, s_clod->displayModel(), 0, graphicsTime, nullptr, &vel);
		}
	}
	if (rand() % 2 == 0)
	{
		Vector3i p(d->pos.x + rand() % 61 - 30, d->pos.z + 6, d->pos.y + rand() % 61 - 30);
		addEffect(&p, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING, false, nullptr, 0, gameTime);
	}
	static std::map<uint32_t, unsigned> s_lastSnd;
	unsigned &ls = s_lastSnd[d->id];
	if (realTime - ls > 1000u || ls == 0)
	{
		ls = std::max(1u, realTime);
		static int s_tracks[4] = { -2, -2, -2, -2 };
		const int k = rand() % 4;
		if (s_tracks[k] == -2)
		{
			char name[32];
			snprintf(name, sizeof(name), "crumble_%d.ogg", k);
			s_tracks[k] = audio_GetTrackID(name);
		}
		if (s_tracks[k] >= 0) { audio_PlayStaticTrack(d->pos.x, d->pos.y, s_tracks[k]); }
	}
}

/// naechstes freies, befahrbares Feld um (tx,ty) in der Karte, die gerade in gameWorld.map liegt
Vector2i freeTileNear(const DROID *d, int tx, int ty)
{
	const WorldMapState &m = gameWorld.map;
	const PROPULSION_TYPE pt = d->getPropulsionStats()->propulsionType;
	for (int r = 0; r <= 8 * SPLIT; ++r)
	{
		for (int dy = -r; dy <= r; ++dy)
		{
			for (int dx = -r; dx <= r; ++dx)
			{
				if (std::max(std::abs(dx), std::abs(dy)) != r) { continue; }   // nur der Ring
				const int x = tx + dx, y = ty + dy;
				if (x < 1 || y < 1 || x >= static_cast<int>(m.width) - 1 || y >= static_cast<int>(m.height) - 1) { continue; }
				if (TileHasStructure(mapTile(m, x, y))) { continue; }
				if (fpathBlockingTile(m, x, y, pt)) { continue; }
				return Vector2i(x, y);
			}
		}
	}
	return Vector2i(tx, ty);
}

/// Ebene unter / ueber dieser (Oberflaeche -> Untergrund -> Tief-Untergrund); ungueltig: dieselbe Ebene
modlayer::Layer layerBelow(modlayer::Layer l)
{
	switch (l.kind())
	{
	case modlayer::SURFACE: return l.with(modlayer::UNDERGROUND);
	case modlayer::UNDERGROUND: return l.with(modlayer::DEEP);
	default: return l;
	}
}
modlayer::Layer layerAbove(modlayer::Layer l)
{
	switch (l.kind())
	{
	case modlayer::DEEP: return l.with(modlayer::UNDERGROUND);
	case modlayer::UNDERGROUND: return l.with(modlayer::SURFACE);
	default: return l;
	}
}

/// Tunnel zu Ende gebohrt: in die Ziel-Ebene, unten Kammer freilegen; an Gebaeuden vorbei am naechsten freien Feld auftauchen
void arrive(DROID *d, modlayer::Layer to)
{
	if (!modlayer::exists(to)) { return; }
	const int tx = map_coord(d->pos.x), ty = map_coord(d->pos.y);
	if (to.kind() == modlayer::UNDERGROUND || to.kind() == modlayer::DEEP)
	{
		modlayermap::openSite(to, tx, ty, static_cast<int>(d->player), 2 * SPLIT, 6 * SPLIT);   // Kammer, an das Gangnetz angebunden, aufgedeckt
	}
	modlayer::moveToLayer(d, to);
	{
		modlayermap::Scope sc(to);
		const Vector2i t = freeTileNear(d, tx, ty);
		if (t.x != tx || t.y != ty)
		{
			droidSetPosition(d, gameWorld.map, world_coord(t.x) + TILE_UNITS / 2, world_coord(t.y) + TILE_UNITS / 2);
		}
		else
		{
			d->pos.z = map_Height(gameWorld.map, d->pos.x, d->pos.y);
		}
	}
	syncDebug("modburrow: droid %u -> layer %d", d->id, to.index());
}
}

bool isBurrower(const DROID *d)
{
	const int pi = propIndex();
	return d != nullptr && pi >= 0 && static_cast<int>(d->asBits[COMP_PROPULSION]) == pi;
}

void tick(GameWorld &world)
{
	if (propIndex() < 0) { return; }
	for (unsigned pl = 0; pl < MAX_PLAYERS; ++pl)
	{
		for (DROID *d : world.objects.droids[pl])
		{
			if (d == nullptr || d->died || !isBurrower(d)) { continue; }
			auto found = s_st.find(d->id);
			const bool tunnelReq = (d->secondaryOrder & DSS_MINECLEAR_SET) != 0;
			Input in;
			const bool piloted = freshInput(d->id, in);
			if (found == s_st.end() && !wantsBuried(d) && !tunnelReq && !(piloted && in.pitch != 0.f)) { continue; }
			St &s = s_st[d->id];
			const int dt = s.last == 0 ? 0 : static_cast<int>(std::min<unsigned>(1000u, gameTime - s.last));
			s.last = gameTime;
			// (Nutzer 11.12. 19:02) freies Graben: Q an der Oberflaeche beginnt, danach steuern W/S/A/D/Q/E den Bohrer durch den Fels
			if (!s.d3 && piloted && in.pitch < 0.f && s.phase == PH_NONE && s.sink == 0 && modlayer::layerOf(d).kind() == modlayer::SURFACE)
			{
				s.d3 = true;
				s.x = static_cast<float>(d->pos.x); s.y = static_cast<float>(d->pos.y); s.z = static_cast<float>(d->pos.z);
				s.yaw = static_cast<float>(d->rot.direction) * 6.2831853f / 65536.f;
				s.pitch = 0.f; s.speed = 0.f;
				orderDroid(d, DORDER_STOP, ModeImmediate);
				// (Nutzer 11.12. 23:12 Lochrand; Gemini: "Ring aus aufgeworfener Erde ... nah am Rand grosse, unregelmaessige Brocken, nach aussen
				// feiner"): Auswurf rund um die Einstiegsstelle - grosse Brocken am Lochrand, kleinere weiter aussen, nach hinten und zu den
				// Seiten geworfen (der Bohrer schiebt nach vorn hinein)
				{
					const modlayer::Layer el = modlayer::layerOf(d);
					const glm::vec2 fh(std::sin(s.yaw), std::cos(s.yaw));
					const glm::vec2 c = glm::vec2(s.x, s.y) + fh * 70.f;
					for (int k = 0; k < 26; ++k)
					{
						uint32_t h = (d->id * 2654435761u) ^ (static_cast<uint32_t>(k + 101) * 2246822519u);
						h ^= h >> 13; h *= 0x5BD1E995u; h ^= h >> 15;
						const float u1 = static_cast<float>(h & 1023u) / 1023.f, u2 = static_cast<float>((h >> 10) & 1023u) / 1023.f;
						const float a = s.yaw + 3.1415927f * (0.35f + 1.3f * u1) * ((k & 1) ? 1.f : -1.f);   // eher seitlich und nach hinten
						// (12.12., Gemini-Groessen; Brocken-Halbmesser ~20 bei Massstab 1): 3 Leitbrocken direkt am Rand, 8 mittlere, Rest
						// Kleinschutt weiter aussen
						const bool lead = k < 3, mid = !lead && k < 11;
						const float r = lead ? 88.f + 18.f * u2 : (mid ? 100.f + 50.f * u2 : 135.f + 120.f * u2);
						const glm::vec2 q = c + glm::vec2(std::sin(a), std::cos(a)) * glm::vec2(r * 0.8f, r * 1.1f);
						const float qz = static_cast<float>(modlayermap::heightAt(el, static_cast<int>(q.x), static_cast<int>(q.y)));
						const float sc = lead ? 1.5f + 0.6f * u2 : (mid ? 0.9f + 0.6f * u2 : 0.35f + 0.4f * u2);
						modvoxel::addRubble(el, glm::vec3(q.x, q.y, qz - 3.f * sc), sc, h);
					}
				}
				syncDebug("modburrow: droid %u beginnt freies Graben", d->id);
			}
			// (12.12., WUENSCHE "Rueckweg nach oben durch die Decke"): unter der Erde beginnt E (Bug hoch) den Weg hinauf - auf dem
			// Hoehlenboden faehrt er zur Wand (oder steht unter einem Felsvorsprung), bohrt sich schraeg hinein und durch den Fels ueber der
			// Decke in die Ebene darueber; dort geht es wie beim Abstieg weiter bis an die Oberflaeche
			if (!s.d3 && piloted && in.pitch > 0.f && s.phase == PH_NONE && s.sink == 0
			    && (modlayer::layerOf(d).kind() == modlayer::UNDERGROUND || modlayer::layerOf(d).kind() == modlayer::DEEP))
			{
				s.d3 = true; s.up = true; s.below = false; s.falling = false; s.trail.clear();
				s.x = static_cast<float>(d->pos.x); s.y = static_cast<float>(d->pos.y); s.z = static_cast<float>(d->pos.z);
				s.yaw = static_cast<float>(d->rot.direction) * 6.2831853f / 65536.f;
				s.pitch = 0.f; s.speed = 0.f;
				orderDroid(d, DORDER_STOP, ModeImmediate);
				syncDebug("modburrow: droid %u beginnt den Weg nach oben", d->id);
			}
			if (s.d3)
			{
				const modlayer::Layer l = modlayer::layerOf(d);
				const float dts = static_cast<float>(dt) / 1000.f;
				if (!piloted) { in = Input(); }
				glm::vec3 p(s.x, s.y, s.z);
				const glm::vec3 up(0.f, 0.f, 1.f);
				auto place = [&]() {
					s.x = p.x; s.y = p.y; s.z = p.z;
					d->pos.x = static_cast<int>(p.x); d->pos.y = static_cast<int>(p.y); d->pos.z = static_cast<int>(p.z);
					d->rot.direction = static_cast<uint16_t>(static_cast<int32_t>(std::lround(s.yaw * 65536.f / 6.2831853f)));
					d->rot.pitch = static_cast<uint16_t>(static_cast<int32_t>(std::lround(s.pitch * 65536.f / 6.2831853f)));
					d->rot.roll = 0;
					d->sMove.Status = MOVEINACTIVE;
					d->sMove.speed = static_cast<int>(std::abs(s.speed));
				};
				if (s.falling)
				{
					// durch die Decke gebrochen: er kippt aus dem Loch und faellt auf den Hoehlenboden
					s.vz += 900.f * dts;
					p += glm::vec3(std::sin(s.yaw), std::cos(s.yaw), 0.f) * (std::max(30.f, s.speed) * 0.6f * dts);
					p.z -= s.vz * dts;
					s.pitch += (0.f - s.pitch) * std::min(1.f, dts * 2.5f);
					const float floorH = static_cast<float>(modlayermap::heightAt(l, static_cast<int>(p.x), static_cast<int>(p.y)));
					if (p.z > floorH) { place(); continue; }
					// gelandet: ab hier wieder ein gewoehnliches Fahrzeug (steht er im Fels, am naechsten freien Feld)
					p.z = floorH; s.pitch = 0.f; s.speed = 0.f;
					place();
					s.d3 = false; s.falling = false; s.below = false; s.vz = 0.f; s.trail.clear();
					{
						modlayermap::Scope sc(l);
						const int tx = map_coord(d->pos.x), ty = map_coord(d->pos.y);
						if (fpathBlockingTile(gameWorld.map, tx, ty, d->getPropulsionStats()->propulsionType))
						{
							const Vector2i t = freeTileNear(d, tx, ty);
							droidSetPosition(d, gameWorld.map, world_coord(t.x) + TILE_UNITS / 2, world_coord(t.y) + TILE_UNITS / 2);
						}
						d->pos.z = map_Height(gameWorld.map, d->pos.x, d->pos.y);
					}
					syncDebug("modburrow: droid %u im Untergrund gelandet", d->id);
					continue;
				}
				s.yaw = std::remainder(s.yaw + in.turn * DIG_TURN * dts, 6.2831853f);
				s.pitch = std::clamp(s.pitch + in.pitch * DIG_PITCH_RATE * dts, DIG_PITCH_MIN, DIG_PITCH_MAX);
				const float want = DIG_SPEED * std::clamp(in.throttle, -0.6f, 1.f);
				s.speed += (want - s.speed) * std::min(1.f, dts * 3.f);
				const float cp = std::cos(s.pitch);
				const glm::vec3 fwd(std::sin(s.yaw) * cp, std::cos(s.yaw) * cp, std::sin(s.pitch));
				const glm::vec3 fh(std::sin(s.yaw), std::cos(s.yaw), 0.f), right(std::cos(s.yaw), -std::sin(s.yaw), 0.f);
				p += fwd * (s.speed * dts);
				const float lo = static_cast<float>(TILE_UNITS * 2);
				p.x = std::clamp(p.x, lo, static_cast<float>(world_coord(world.map.width)) - lo);
				p.y = std::clamp(p.y, lo, static_cast<float>(world_coord(world.map.height)) - lo);
				// Geroell: beim Bohren bleiben Brocken liegen - grosse an den Wandfuessen, kleine dazwischen
				s.rubAcc += std::abs(s.speed) * dts;
				while (s.rubAcc > 20.f)
				{
					s.rubAcc -= 20.f;
					for (int k = 0; k < 2; ++k)
					{
						uint32_t h = (d->id * 2654435761u) ^ (++s.rubN * 40503u);
						h ^= h >> 13; h *= 0x5BD1E995u; h ^= h >> 15;
						const float u1 = static_cast<float>(h & 1023u) / 1023.f, u2 = static_cast<float>((h >> 10) & 1023u) / 1023.f, u3 = static_cast<float>((h >> 20) & 1023u) / 1023.f;
						const float lat = (u1 < 0.5f ? -1.f : 1.f) * DIG_R_BODY * (0.30f + 0.62f * u2);
						const float along = -55.f + 50.f * u3;
						const float zf = -DIG_FLOOR + DIG_R_BODY - std::sqrt(std::max(1.f, DIG_R_BODY * DIG_R_BODY - lat * lat));
						const bool edge = std::abs(lat) > DIG_R_BODY * 0.62f;
						const float sc = edge ? 0.22f + 0.36f * u3 : 0.10f + 0.12f * u3;
						modvoxel::addRubble(l, p + right * lat + fwd * along + up * (zf - 2.f), sc, h);
					}
				}
				if (s.trail.empty() || glm::length(s.trail.front() - p) > 24.f)
				{
					s.trail.push_front(p);
					if (s.trail.size() > 16) { s.trail.pop_back(); }
				}
				if (s.up)
				{
					// Hoehlenboden (Felsfelder reichen bis unter die Decke) und Decke an der Stelle
					const float floorH = static_cast<float>(modlayermap::heightAt(l, static_cast<int>(p.x), static_cast<int>(p.y)));
					const float ceil = modceiling::heightAt(p.x, p.y);
					// im Fels: in einer Wand (Gelaende hoeher als die Unterkante) oder schon ueber der Decke - dort traegt ihn die Roehre
					const glm::vec3 nose = p + fwd * 52.f + up * (DIG_R_NOSE - DIG_FLOOR);
					const float noseFloor = static_cast<float>(modlayermap::heightAt(l, static_cast<int>(nose.x), static_cast<int>(nose.y)));
					// Bohrkopf beruehrt den Fels (zum Graben) / steckt mit der Mitte schon darin (dann traegt ihn die Roehre: er bohrt sich
					// schraeg in die Wand, statt am Hang hochzufahren - in der freien Hoehle schwebt er nicht zur Decke)
					const bool noseInRock = noseFloor > nose.z - DIG_R_NOSE || nose.z + DIG_R_NOSE > modceiling::heightAt(nose.x, nose.y);
					const bool noseDeep = noseFloor > nose.z + 10.f || nose.z > modceiling::heightAt(nose.x, nose.y) - 10.f;
					const bool inRock = floorH > p.z + 10.f || p.z > ceil - 30.f || (noseDeep && s.pitch > 0.05f);
					float shownPitch = s.pitch;
					if (!inRock)
					{
						// in der Hoehle: auf dem Boden fahren (der Bug bleibt nur angezeigt waagerecht, die Richtung gilt fuer die Wand)
						p.z = std::max(floorH, p.z - 420.f * dts);
						shownPitch = 0.f;
					}
					if ((inRock || noseInRock) && (std::abs(s.speed) > 1.f || dts == 0.f))
					{
						modvoxel::dig(l, p + up * (DIG_R_BODY - DIG_FLOOR), DIG_R_BODY);
						modvoxel::dig(l, nose, DIG_R_NOSE);
					}
					p.z = std::max(p.z, 0.f);
					const modlayer::Layer to = layerAbove(l);
					if (inRock && p.z > ceil + DIG_ABOVE && !(to == l) && modlayer::exists(to))
					{
						// hoch genug im Fels ueber der Decke: weiter in der Ebene darueber, gleich tief unter ihrer Oberflaeche wie beim Abstieg
						const float groundTo = static_cast<float>(modlayermap::heightAt(to, static_cast<int>(p.x), static_cast<int>(p.y)));
						const float zNew = groundTo - DIG_ROOF + 25.f;
						const float zoff = zNew - p.z;
						for (const glm::vec3 &q : s.trail) { modvoxel::dig(to, q + up * (zoff + DIG_R_BODY - DIG_FLOOR), DIG_R_BODY); }
						for (glm::vec3 &q : s.trail) { q.z += zoff; }
						modvoxel::dig(to, glm::vec3(p.x, p.y, zNew) + up * (DIG_R_BODY - DIG_FLOOR), DIG_R_BODY);
						modlayer::moveToLayer(d, to);
						p.z = zNew;
						s.up = false;
						if (static_cast<unsigned>(d->player) == selectedPlayer && d->selected) { modlayer::requestInstant(to); }
						place();
						syncDebug("modburrow: droid %u im Fels unter der Ebene darueber", d->id);
						continue;
					}
					if (!inRock && s.pitch <= 0.02f && std::abs(s.speed) < 2.f && in.throttle == 0.f && in.pitch <= 0.f)
					{
						// wieder waagerecht und stehend auf dem Hoehlenboden: gewoehnliches Fahrzeug
						place();
						s.d3 = false; s.up = false; s.trail.clear();
						d->rot.pitch = 0;
						d->pos.z = static_cast<int>(floorH);
						syncDebug("modburrow: droid %u bleibt in der Hoehle", d->id);
						continue;
					}
					place();
					d->rot.pitch = static_cast<uint16_t>(static_cast<int32_t>(std::lround(shownPitch * 65536.f / 6.2831853f)));
					continue;
				}
				if (!s.below)
				{
					const float ground = static_cast<float>(modlayermap::heightAt(l, static_cast<int>(p.x), static_cast<int>(p.y)));
					// Bohren: Roehre um den Rumpf und vor dem Bug
					if (std::abs(s.speed) > 1.f || dts == 0.f || s.z > ground - 4.f)
					{
						modvoxel::dig(l, p + up * (DIG_R_BODY - DIG_FLOOR), DIG_R_BODY);
						modvoxel::dig(l, p + fwd * 52.f + up * (DIG_R_NOSE - DIG_FLOOR), DIG_R_NOSE);
					}
					if (p.z >= ground - 2.f && s.pitch >= -0.02f && s.speed >= 0.f)
					{
						// wieder an der Oberflaeche: normal weiterfahren
						s.d3 = false; s.trail.clear();
						d->pos.x = static_cast<int>(p.x); d->pos.y = static_cast<int>(p.y); d->pos.z = static_cast<int>(ground);
						d->rot.pitch = 0;
						syncDebug("modburrow: droid %u wieder an der Oberflaeche", d->id);
						continue;
					}
					p.z = std::min(p.z, ground);
					if (ground - p.z >= DIG_ROOF)
					{
						// (Nutzer 11.12. 21:41 "Ich hoffe doch dass man einfach buchstaeblich durch die Decke bricht. (und nicht ueber
						// layerbutton ploetzlich da unten landet!)"): tief genug - ab hier liegt der Bohrer im Fels ueber der Hoehle der
						// naechsten Ebene. Kein Sprung auf den Boden: er bohrt mit derselben Richtung weiter, bis er durch die Decke bricht.
						const modlayer::Layer to = layerBelow(l);
						if (to == l || !modlayer::exists(to))
						{
							p.z = ground - DIG_ROOF;   // darunter gibt es nichts
						}
						else
						{
							const float slope = std::tan(std::max(0.15f, -s.pitch));
							const glm::vec3 bx = p + fh * std::min(420.f, DIG_ABOVE / slope);
							modlayermap::openSite(to, map_coord(static_cast<int>(bx.x)), map_coord(static_cast<int>(bx.y)), static_cast<int>(d->player), 2 * SPLIT, 6 * SPLIT);
							const float zoff = modceiling::heightAt(p.x, p.y) + DIG_ABOVE - p.z;
							for (const glm::vec3 &q : s.trail) { modvoxel::dig(to, q + up * (zoff + DIG_R_BODY - DIG_FLOOR), DIG_R_BODY); }
							for (glm::vec3 &q : s.trail) { q.z += zoff; }
							// (Nutzer 11.12. 23:12 "man soll quasi durch das Loch theoretisch durchsehen koennen"): die Roehre oben fuehrt
							// weiter in die Tiefe (ins Dunkel) statt an der Ebenengrenze als Sackgasse zu enden
							for (float t = 40.f; t <= 360.f; t += 40.f)
							{
								const glm::vec3 fwdD(fh.x * std::cos(s.pitch), fh.y * std::cos(s.pitch), std::sin(std::min(s.pitch, -0.35f)));
								modvoxel::dig(l, p + fwdD * t + up * (DIG_R_BODY - DIG_FLOOR), DIG_R_BODY);
							}
							modlayer::moveToLayer(d, to);
							p.z += zoff;
							s.below = true;
							if (static_cast<unsigned>(d->player) == selectedPlayer && d->selected) { modlayer::requestInstant(to); }
							syncDebug("modburrow: droid %u im Fels ueber der Hoehle", d->id);
						}
					}
					place();
					continue;
				}
				// im Fels ueber der Hoehle: weiter bohren, bis der Boden der Roehre die Decke erreicht
				const float ceil = modceiling::heightAt(p.x, p.y);
				p.z = std::min(p.z, ceil + DIG_ABOVE + 60.f);
				modvoxel::dig(l, p + up * (DIG_R_BODY - DIG_FLOOR), DIG_R_BODY);
				modvoxel::dig(l, p + fwd * 52.f + up * (DIG_R_NOSE - DIG_FLOOR), DIG_R_NOSE);
				if (p.z - DIG_FLOOR <= ceil + 6.f)
				{
					// Durchbruch: Loch in der Decke, Brocken fallen, er kippt hinaus
					modvoxel::dig(l, p + fwd * 30.f + up * (-20.f), DIG_R_NOSE);
					s.falling = true;
					s.vz = std::max(0.f, -s.speed * std::sin(s.pitch));
					s.breakAt = gameTime; s.breakFx = false;
					const float floorH = static_cast<float>(modlayermap::heightAt(l, static_cast<int>(p.x), static_cast<int>(p.y)));
					for (int k = 0; k < 16; ++k)
					{
						uint32_t h = (d->id * 2246822519u) ^ (static_cast<uint32_t>(k + 1) * 3266489917u);
						h ^= h >> 13; h *= 0x5BD1E995u; h ^= h >> 15;
						const float a = static_cast<float>(h & 1023u) / 1023.f * 6.2831853f, rr = 20.f + 110.f * static_cast<float>((h >> 10) & 1023u) / 1023.f;
						const glm::vec3 q(p.x + fh.x * 60.f + std::cos(a) * rr, p.y + fh.y * 60.f + std::sin(a) * rr, 0.f);
						const float fq = static_cast<float>(modlayermap::heightAt(l, static_cast<int>(q.x), static_cast<int>(q.y)));
						if (fq > floorH + 60.f) { continue; }   // nicht auf Felsfeldern
						modvoxel::addRubble(l, glm::vec3(q.x, q.y, fq - 2.f), 0.3f + 0.6f * static_cast<float>((h >> 20) & 1023u) / 1023.f, h);
					}
					syncDebug("modburrow: droid %u bricht durch die Decke", d->id);
				}
				place();
				continue;
			}
			// Tunnel-Befehl (einmalig, das Bit wird gleich wieder geloescht): tiefer (Oberflaeche -> Untergrund -> Tief-Untergrund; ganz unten
			// wieder hinauf). (11.12.) Unter der Erde ist "Eingraben" der Weg nach oben (dort gibt es nichts einzugraben).
			const modlayer::Layer l = modlayer::layerOf(d);
			const bool below = l.kind() == modlayer::UNDERGROUND || l.kind() == modlayer::DEEP;
			const bool upReq = below && wantsBuried(d);
			if (tunnelReq || upReq)
			{
				if (tunnelReq) { d->secondaryOrder &= ~DSS_MINECLEAR_SET; }
				if (upReq) { d->secondaryOrder &= ~DSS_ARTY_SET; }
				modlayer::Layer to = upReq ? layerAbove(l) : layerBelow(l);
				if (!upReq && (to == l || !modlayer::exists(to))) { to = layerAbove(l); }   // ganz unten: wieder hinauf
				if (s.phase == PH_NONE && !(to == l) && modlayer::exists(to))
				{
					s.phase = (to.kind() == modlayer::SURFACE || (l.kind() == modlayer::DEEP && to.kind() == modlayer::UNDERGROUND)) ? PH_UP : PH_DOWN;
					s.target = to.index();
					s.arrived = false;
					orderDroid(d, DORDER_STOP, ModeImmediate);
				}
			}
			if (s.phase != PH_NONE)
			{
				if (!s.arrived)
				{
					s.sink = std::min(SINK_TUNNEL, s.sink + TUNNEL_PERMS * dt / 1000);
					if (s.sink >= SINK_TUNNEL)
					{
						arrive(d, modlayer::Layer::fromIndex(s.target));
						s.arrived = true;
						d->secondaryOrder &= ~DSS_ARTY_SET;   // oben/unten nicht eingegraben ankommen
					}
				}
				else
				{
					s.sink = std::max(0, s.sink - TUNNEL_PERMS * dt / 1000);
					if (s.sink <= 0) { s.phase = PH_NONE; s.arrived = false; }
				}
				continue;
			}
			// Eingraben / Ausgraben
			bool want = wantsBuried(d);
			if (want && modarty::isMoveOrder(d->order.type))
			{
				// Fahrbefehl an einen eingegrabenen Panzer: er graebt sich aus und faehrt dann
				d->secondaryOrder &= ~DSS_ARTY_SET;
				want = false;
			}
			const int target = want ? SINK_FULL : 0;
			if (s.sink < target) { s.sink = std::min(target, s.sink + SINK_PERMS * dt / 1000); }
			else if (s.sink > target) { s.sink = std::max(target, s.sink - SINK_PERMS * dt / 1000); }
			if (s.sink == 0 && !want) { s_st.erase(d->id); }
		}
	}
	// Eintraege verschwundener Fahrzeuge
	for (auto it = s_st.begin(); it != s_st.end();)
	{
		if (gameTime - it->second.last > 5000u) { it = s_st.erase(it); } else { ++it; }
	}
}

bool frozen(const DROID *d)
{
	if (d == nullptr) { return false; }
	const auto it = s_st.find(d->id);
	return it != s_st.end() && (it->second.sink > 0 || it->second.phase != PH_NONE || it->second.d3);
}

void pilotInput(const DROID *d, float throttle, float turn, float pitch)
{
	if (d == nullptr || !isBurrower(d)) { return; }
	Input &in = s_in[d->id];
	in.throttle = std::clamp(throttle, -1.f, 1.f); in.turn = std::clamp(turn, -1.f, 1.f); in.pitch = std::clamp(pitch, -1.f, 1.f);
	in.at = std::max(1u, gameTime);
}

bool digging3d(const DROID *d)
{
	if (d == nullptr) { return false; }
	const auto it = s_st.find(d->id);
	return it != s_st.end() && it->second.d3;
}

bool tunnelDrive(DROID *d)
{
	return digging3d(d);
}

bool tunnelCamera(const DROID *d, Vector3i &pivot, int &yaw, int &pitch, float &dist)
{
	if (d == nullptr) { return false; }
	const auto it = s_st.find(d->id);
	if (it == s_st.end() || !it->second.d3) { return false; }
	const St &s = it->second;
	// Lage zwischen den Spielschritten weich (wie beim Zeichnen der Einheit)
	const Spacetime st = interpolateObjectSpacetime(d, graphicsTime);
	// Drehpunkt knapp ueber dem Rumpf; die Kamera schaut von hinten etwas von oben die Roehre entlang
	pivot = Vector3i(st.pos.x, st.pos.z + 46, st.pos.y);
	yaw = static_cast<int>(st.rot.direction) + DEG(180);
	pitch = -DEG(14) + static_cast<int>(std::lround(s.pitch * 65536.f / 6.2831853f));
	dist = 190.f;
	return true;
}

unsigned scaleDamage(const DROID *d, unsigned damage)
{
	if (d == nullptr) { return damage; }
	const auto it = s_st.find(d->id);
	if (it == s_st.end() || it->second.phase != PH_NONE || it->second.sink < SINK_FULL * 3 / 4) { return damage; }
	return std::max(1u, damage * 35 / 100);
}

bool sink(const DROID *d, glm::mat4 &out)
{
	if (d == nullptr) { return false; }
	const auto it = s_st.find(d->id);
	if (it == s_st.end()) { return false; }
	const St &s = it->second;
	// Anzeige-Takt: zwischen den Spielschritten weich weiterlaufen
	const int moving = s.phase != PH_NONE ? (s.arrived ? -TUNNEL_PERMS : TUNNEL_PERMS)
	                   : (wantsBuried(d) ? (s.sink < SINK_FULL ? SINK_PERMS : 0) : (s.sink > 0 ? -SINK_PERMS : 0));
	const int extra = static_cast<int>(std::min<unsigned>(200u, graphicsTime - std::min(graphicsTime, s.last))) * moving / 1000;
	const int sk = std::clamp(s.sink + extra, 0, SINK_TUNNEL);
	if (sk <= 0) { return false; }
	const BODY_STATS *b = d->getBodyStats();
	const iIMDShape *bs = (b != nullptr && b->pIMD != nullptr) ? b->pIMD->displayModel() : nullptr;
	const float h = bs != nullptr ? static_cast<float>(std::max(8, bs->max.y)) : 20.f;
	// eingegraben: bis knapp unter die Oberkante des Rumpfes (Turm frei); im Tunnel ganz hinab; leichtes Ruetteln beim Graben
	const float depth = h * 0.82f * static_cast<float>(sk) / static_cast<float>(SINK_FULL);
	const bool digging = moving != 0;
	const float shake = digging ? 0.6f * std::sin(static_cast<float>(graphicsTime) * 0.09f) : 0.f;
	const float tilt = digging ? 0.025f * std::sin(static_cast<float>(graphicsTime) * 0.013f) : 0.f;
	out = glm::translate(glm::vec3(shake, -depth, 0.f)) * glm::rotate(tilt, glm::vec3(1.f, 0.f, 0.f));
	if (digging) { dirt(d, s.phase != PH_NONE ? 4 : 2); }
	return true;
}

bool drawDrill(const DROID *d, bool bButton, const iIMDShape *body, const glm::mat4 &bodyMatrix, const glm::mat4 &viewMatrix, int colour,
               PIELIGHT brightness, int pieFlag, int pieFlagData, float stretchDepth)
{
	if (d == nullptr || body == nullptr || !isBurrower(d)) { return false; }
	static iIMDBaseShape *s_drill = nullptr;
	static unsigned s_gen = 0;
	if (modelCacheStale(s_gen)) { s_drill = modelGet("modburrowdrill.pie"); }
	if (s_drill == nullptr || s_drill->displayModel() == nullptr) { return false; }
	if (!bButton)
	{
		const auto dg = s_st.find(d->id);
		if (dg != s_st.end() && dg->second.d3)
		{
			if (std::abs(dg->second.speed) > 5.f && !dg->second.falling) { dirt(d, 3); }
			if (dg->second.falling && !dg->second.breakFx)
			{
				dg->second.breakFx = true;
				static iIMDBaseShape *s_clod2 = nullptr;
				static unsigned s_gen2 = 0;
				if (modelCacheStale(s_gen2)) { s_clod2 = modelGet("moddirtclod.pie"); }
				for (int i = 0; i < 26 && s_clod2 != nullptr && s_clod2->displayModel() != nullptr; ++i)
				{
					const float a = static_cast<float>(rand() % 628) / 100.f, r = static_cast<float>(rand() % 70);
					Vector3i q(d->pos.x + static_cast<int>(std::cos(a) * r), d->pos.z + 10 + rand() % 40, d->pos.y + static_cast<int>(std::sin(a) * r));
					Vector3f vel(std::cos(a) * static_cast<float>(40 + rand() % 120), static_cast<float>(-60 - rand() % 160), std::sin(a) * static_cast<float>(40 + rand() % 120));
					addEffect(&q, EFFECT_GRAVITON, GRAVITON_TYPE_DIRT, true, s_clod2->displayModel(), 0, graphicsTime, nullptr, &vel);
				}
				for (int i = 0; i < 6; ++i)
				{
					Vector3i q(d->pos.x + rand() % 121 - 60, d->pos.z + 10 + rand() % 50, d->pos.y + rand() % 121 - 60);
					addEffect(&q, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING, false, nullptr, 0, gameTime);
				}
			}
		}
	}
	const float outer = static_cast<float>(std::max(std::abs(body->min.x), std::abs(body->max.x)));
	const float k = std::clamp(outer / 14.f, 0.45f, 2.2f);
	const float y = static_cast<float>(body->min.y) + 0.45f * static_cast<float>(body->max.y - body->min.y);
	// Drehung: beim Graben schnell, beim Fahren langsam
	float spin = 0.f;
	if (!bButton)
	{
		const auto it = s_st.find(d->id);
		const bool digging = it != s_st.end() && (it->second.phase != PH_NONE || (it->second.sink > 0 && it->second.sink < SINK_FULL));
		const float rate = digging ? 0.02f : (d->sMove.Status != MOVEINACTIVE ? 0.006f : 0.f);
		spin = std::fmod(static_cast<float>(graphicsTime) * rate, 6.2831853f);
	}
	const glm::mat4 m = bodyMatrix * glm::translate(glm::vec3(0.f, y, static_cast<float>(body->min.z) + 2.f * k)) * glm::scale(glm::vec3(k))
	                    * glm::rotate(spin, glm::vec3(0.f, 0.f, 1.f));
	return pie_Draw3DShape(s_drill->displayModel(), 0, colour, brightness, pieFlag, pieFlagData, m, viewMatrix, stretchDepth);
}

void reset()
{
	s_st.clear();
	s_in.clear();
	s_propIdx = -2;
	modvoxel::reset();
}

void saveFull(std::vector<int64_t> &out)
{
	auto put = [&out](int tag, int64_t id, int64_t v) { out.push_back(tag); out.push_back(id); out.push_back(v); };
	for (const auto &kv : s_st)
	{
		put(10, kv.first, kv.second.sink); put(11, kv.first, kv.second.phase); put(12, kv.first, kv.second.arrived ? 1 : 0);
		put(13, kv.first, kv.second.last); put(14, kv.first, kv.second.target);
	}
}

void loadFull(const std::vector<int64_t> &in)
{
	s_st.clear();
	for (size_t i = 0; i + 3 <= in.size(); i += 3)
	{
		const int tag = static_cast<int>(in[i]);
		St &s = s_st[static_cast<uint32_t>(in[i + 1])];
		const int64_t v = in[i + 2];
		switch (tag)
		{
		case 10: s.sink = std::clamp(static_cast<int>(v), 0, SINK_TUNNEL); break;
		case 11: s.phase = std::clamp(static_cast<int>(v), 0, 2); break;
		case 12: s.arrived = v != 0; break;
		case 13: s.last = static_cast<unsigned>(std::max<int64_t>(0, v)); break;
		case 14: s.target = static_cast<int>(v); break;
		default: break;
		}
	}
}
}
