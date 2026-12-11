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
#include "modlayermap.h"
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
};
std::map<uint32_t, St> s_st;
int s_propIdx = -2;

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
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (DROID *d : world.objects.droids[p])
		{
			if (d == nullptr || d->died || !isBurrower(d)) { continue; }
			auto found = s_st.find(d->id);
			const bool tunnelReq = (d->secondaryOrder & DSS_MINECLEAR_SET) != 0;
			if (found == s_st.end() && !wantsBuried(d) && !tunnelReq) { continue; }
			St &s = s_st[d->id];
			const int dt = s.last == 0 ? 0 : static_cast<int>(std::min<unsigned>(1000u, gameTime - s.last));
			s.last = gameTime;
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
	return it != s_st.end() && (it->second.sink > 0 || it->second.phase != PH_NONE);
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
	s_propIdx = -2;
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
