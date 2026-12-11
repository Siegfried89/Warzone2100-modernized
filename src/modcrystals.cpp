// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (07.12. 15:38): Kristallhoehlen im Untergrund - siehe modcrystals.h
#include "modcrystals.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/pielighting.h"
#include "lib/sound/audio.h"
#include "lib/sound/mixer.h"
#include "lib/sound/track.h"
#include "display3d.h"
#include "game_world.h"
#include "map.h"
#include "modlayer.h"
#include "modlayermap.h"
#include "modheathaze.h"

#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/glm.hpp>
#include <glm/gtx/transform.hpp>

namespace modcrystals
{
namespace
{
// (10.12. 22:26 "wie in Blackreach blau leuchtende Pilze hinzufuegen"): die Pilze gehoeren mit zur Hoehlen-Ausstattung (SHROOM_*)
// (10.12. 22:26 "an den Raendern immer Felsbrocken unterschiedlicher Groesse und in Gruppen ... auf dem Boden ab und zu") BOULDER_*
enum Kind : uint8_t { CLUSTER1 = 0, CLUSTER2, CLUSTER3, PILLAR1, PILLAR2, WALL1, WALL2, SINGLE1, SINGLE2, SHROOM_SMALL, SHROOM_MEDIUM, SHROOM_GIANT,
                      BOULDER_S1, BOULDER_S2, BOULDER_S3, BOULDER_G1, BOULDER_G2, BOULDER_G3, KIND_COUNT };
const char *const MODELS[KIND_COUNT] = { "modcrystal_cluster1.pie", "modcrystal_cluster2.pie", "modcrystal_cluster3.pie",
                                         "modcrystal_pillar1.pie", "modcrystal_pillar2.pie", "modcrystal_wall1.pie", "modcrystal_wall2.pie",
                                         "modcrystal_single1.pie", "modcrystal_single2.pie",
                                         "modshroom_small.pie", "modshroom_medium.pie", "modshroom_giant.pie",
                                         "modboulder_s1.pie", "modboulder_s2.pie", "modboulder_s3.pie", "modboulder_g1.pie", "modboulder_g2.pie",
                                         "modboulder_g3.pie" };
bool isShroom(Kind k) { return k >= SHROOM_SMALL && k <= SHROOM_GIANT; }
bool isBoulder(Kind k) { return k >= BOULDER_S1; }
constexpr int ROCK_HEIGHT = 64;           // Untergrund: Felsfelder liegen bei 300, Boden bei 8 (modlayermap)
constexpr float VIEW_RADIUS = 16.f * 128.f;

struct Item
{
	float x, y, h;          // Weltlage (x, Karten-y, Hoehe)
	float yaw, tilt, scale;
	Kind kind;
	bool light;             // wirft (10.12.) gruenes Licht
	float phase;
};

std::vector<Item> s_items;
const MAPTILE *s_key = nullptr;
int s_w = 0, s_h = 0;

uint32_t hash3(int x, int y, int k)
{
	uint32_t h = static_cast<uint32_t>(x) * 73856093u ^ static_cast<uint32_t>(y) * 19349663u ^ static_cast<uint32_t>(k) * 83492791u;
	h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
	return h;
}
float r01(uint32_t &s) { s = s * 1664525u + 1013904223u; return static_cast<float>(s >> 8) / 16777216.f; }

[[maybe_unused]] float vnoise(float u, float v, int seed)
{
	const int x = static_cast<int>(std::floor(u)), y = static_cast<int>(std::floor(v));
	float tx = u - static_cast<float>(x), ty = v - static_cast<float>(y);
	tx = tx * tx * (3.f - 2.f * tx);
	ty = ty * ty * (3.f - 2.f * ty);
	auto hv = [&](int a, int b) { return static_cast<float>(hash3(a, b, seed) & 0xffffu) / 65535.f; };
	return (hv(x, y) * (1.f - tx) + hv(x + 1, y) * tx) * (1.f - ty) + (hv(x, y + 1) * (1.f - tx) + hv(x + 1, y + 1) * tx) * ty;
}

bool rock(const WorldMapState &m, int x, int y)
{
	if (x < 0 || y < 0 || x >= m.width || y >= m.height) { return true; }
	return mapTile(m, x, y)->height > ROCK_HEIGHT;
}

/// Verteilung je Karte (fest nach Lage): Hoehlen-Gebiete aus zwei Rauschlagen (grob + fein = wild verzahnter Rand)
void place(const WorldMapState &m)
{
	s_items.clear();
	const int seed = static_cast<int>((m.width * 7919) ^ (m.height * 104729));
	const int planet = modlayermap::resident().planet();
	// (10.12.) unabhaengig von der Feldgroesse (Kachel-Viertelung: Feinfelder halb so breit): Lagen in Feldbruchteilen, Dichten je Flaeche
	const float U = static_cast<float>(TILE_UNITS) / 128.f;
	const int kSplit = std::max(1, 128 / static_cast<int>(TILE_UNITS));
	const float areaP = 1.f / static_cast<float>(kSplit * kSplit);
	const float edgeP = 1.f / static_cast<float>(kSplit);
	for (int ty = 2; ty < m.height - 2; ++ty)
	{
		for (int tx = 2; tx < m.width - 2; ++tx)
		{
			if (rock(m, tx, ty)) { continue; }
			uint32_t s = hash3(tx, ty, seed);
			// Kristallhoehlen = die verborgenen Hoehlen im Fels (modlayermap::crystalZone), sichtbar sobald angebohrt; am Rand duenner
			const float zone = modlayermap::crystalZone(planet, tx, ty);
			const float inside = std::clamp((zone - modlayermap::CRYSTAL_POCKET + 0.03f) / 0.09f, 0.f, 1.f);   // 0 aussen .. 1 tief innen
			// Nachbar-Fels (fuer Wandkristalle und Saeulen): Richtung zur Wand
			int wdx = 0, wdy = 0, nRock = 0;
			const int dirs[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
			for (const auto &d : dirs)
			{
				if (rock(m, tx + d[0], ty + d[1])) { wdx += d[0]; wdy += d[1]; ++nRock; }
			}
			const float cx = static_cast<float>(world_coord(tx)), cy = static_cast<float>(world_coord(ty));
			if (inside > 0.f)
			{
				// Boden: Kristallgruppen, innen dicht (bis 3 je Feld), am Rand vereinzelt und kleiner
				// (Nutzer 11.12. 03:54 "Weniger und kleinere Kristallfelder"): weniger je Feld (vorher inside*1,8 + 1)
				const int n = static_cast<int>(inside * 1.2f + r01(s) * 0.8f);
				for (int k = 0; k < n; ++k)
				{
					if (r01(s) > areaP) { continue; }
					Item it;
					it.x = cx + (10.f + r01(s) * 108.f) * U;
					it.y = cy + (10.f + r01(s) * 108.f) * U;
					it.h = 4.f;
					it.yaw = r01(s) * 6.2831853f;
					it.tilt = 0.f;
					it.scale = (0.8f + 0.7f * r01(s)) * (0.6f + 0.4f * inside);
					const float pick = r01(s);
					it.kind = pick < 0.45f ? CLUSTER1 : (pick < 0.8f ? CLUSTER2 : CLUSTER3);
					it.light = inside > 0.6f && r01(s) < 0.12f;
					it.phase = r01(s) * 6.28f;
					s_items.push_back(it);
				}
				// Saeule an der Hoehlenwand (bleibt immer stehen - nur Anzeige)
				if (nRock > 0 && inside > 0.4f && r01(s) < 0.10f * edgeP)
				{
					Item it;
					it.x = cx + (64.f + static_cast<float>(wdx) * 24.f) * U;
					it.y = cy + (64.f + static_cast<float>(wdy) * 24.f) * U;
					it.h = 0.f;
					it.yaw = r01(s) * 6.2831853f;
					it.tilt = 0.f;
					it.scale = 0.8f + 0.45f * r01(s);
					it.kind = r01(s) < 0.5f ? PILLAR1 : PILLAR2;
					it.light = true;
					it.phase = r01(s) * 6.28f;
					s_items.push_back(it);
				}
			}
			// Felsbrocken: an jedem Wandfuss (eins bis zwei, verschiedene Groessen, oft Gruppen), auf freiem Boden selten kleine Gruppen
			{
				auto addBoulder = [&](Kind k, float ox, float oy, float scale) {
					Item it;
					it.x = cx + ox; it.y = cy + oy; it.h = 4.f;
					it.yaw = r01(s) * 6.2831853f; it.tilt = 0.f; it.scale = scale;
					it.kind = k; it.light = false; it.phase = 0.f;
					s_items.push_back(it);
				};
				if (nRock > 0 && (wdx != 0 || wdy != 0) && r01(s) < edgeP)
				{
					const int nb = 1 + (r01(s) < 0.45f ? 1 : 0);
					for (int k = 0; k < nb; ++k)
					{
						const float pk = r01(s);
						const Kind kind = pk < 0.18f ? BOULDER_S1 : (pk < 0.34f ? BOULDER_S2 : (pk < 0.46f ? BOULDER_S3 : (pk < 0.68f ? BOULDER_G1 : (pk < 0.86f ? BOULDER_G2 : BOULDER_G3))));
						const float along = (r01(s) - 0.5f) * 100.f;
						const float len = std::sqrt(static_cast<float>(wdx * wdx + wdy * wdy));
						const float ux = static_cast<float>(wdx) / len, uy = static_cast<float>(wdy) / len;
						const float into = 22.f + r01(s) * 24.f;   // am Wandfuss, ganz auf dem Boden (die Wand beginnt am Feldrand bei 64)
						addBoulder(kind, (64.f + ux * into - uy * along) * U, (64.f + uy * into + ux * along) * U, 0.9f + 0.7f * r01(s));
					}
				}
				else if (nRock == 0 && r01(s) < 0.025f * areaP)
				{
					addBoulder(r01(s) < 0.5f ? BOULDER_G1 : BOULDER_S1, (20.f + r01(s) * 88.f) * U, (20.f + r01(s) * 88.f) * U, 0.6f + 0.4f * r01(s));
				}
			}
			// Pilze (Blackreach): kleine Gruppen am Wandfuss in allen Gaengen, mittlere seltener, Riesenpilze nur auf freien Flaechen (kein Fels
			// in zwei Feldern Umkreis), in den Kristallhoehlen etwas haeufiger
			{
				const float pS = r01(s), pM = r01(s), pG = r01(s);
				auto addShroom = [&](Kind k, float ox, float oy, float scale, bool light) {
					Item it;
					it.x = cx + ox; it.y = cy + oy; it.h = 4.f;
					it.yaw = r01(s) * 6.2831853f; it.tilt = 0.f; it.scale = scale;
					it.kind = k; it.light = light; it.phase = r01(s) * 6.28f;
					s_items.push_back(it);
				};
				// (Nutzer 11.12. 03:54 "Die Pilze im Untergrund sollen etwas weniger sein ... viel groesser"): seltener (x0,6), deutlich groesser
				if (nRock > 0 && pS < (inside > 0.f ? 0.06f : 0.033f) * edgeP)
				{
					addShroom(SHROOM_SMALL, (64.f + static_cast<float>(wdx) * 30.f) * U, (64.f + static_cast<float>(wdy) * 30.f) * U, 1.3f + 0.7f * r01(s), r01(s) < 0.45f);
				}
				else if (nRock > 0 && pM < (inside > 0.f ? 0.022f : 0.010f) * edgeP)
				{
					addShroom(SHROOM_MEDIUM, (64.f + static_cast<float>(wdx) * 22.f) * U, (64.f + static_cast<float>(wdy) * 22.f) * U, 1.45f + 0.6f * r01(s), true);
				}
				else if (nRock == 0 && pG < (inside > 0.f ? 0.008f : 0.0026f) * areaP)
				{
					bool open = true;
					const int R2 = 2 * kSplit;
					for (int oy = -R2; oy <= R2 && open; ++oy) { for (int ox = -R2; ox <= R2 && open; ++ox) { open = !rock(m, tx + ox, ty + oy); } }
					if (open) { addShroom(SHROOM_GIANT, 64.f * U, 64.f * U, 0.95f + 0.12f * r01(s), true); }   // (11.12.) groesser, bleibt unter der Felsdecke (262)
				}
			}
			// Wandkristalle: in der Hoehle oft, sonst ab und zu ("ab und zu kristallen in den Waenden"); (10.12. 22:26 "Ausserdem fehlen immer
			// noch einzelne Kristalle in den Waenden") ausserhalb der Hoehlen haeufiger, meist einzelne dicke Kristalle
			if (nRock > 0 && (wdx != 0 || wdy != 0) && r01(s) < (inside > 0.f ? 0.45f * inside + 0.05f : 0.07f) * edgeP)
			{
				// die Wand steigt ueber das Felsfeld an: auf gut einem Drittel der Hoehe sitzt die Gruppe schraeg in der Wand
				const float len = std::sqrt(static_cast<float>(wdx * wdx + wdy * wdy));
				const float ux = static_cast<float>(wdx) / len, uy = static_cast<float>(wdy) / len;
				const float f = 0.25f + 0.25f * r01(s);
				Item it;
				// (10.12.) ein Stueck aus der Wand heraus - die unregelmaessige Wand (terrain_surface wallOffset) verschluckte sonst viele
				it.x = cx + (64.f + ux * (64.f + f * 128.f - 12.f) + (-uy) * (r01(s) - 0.5f) * 80.f) * U;
				it.y = cy + (64.f + uy * (64.f + f * 128.f - 12.f) + ux * (r01(s) - 0.5f) * 80.f) * U;
				it.h = 8.f + f * 292.f - 8.f;
				it.yaw = std::atan2(-ux, -uy);          // Modell-vorn (-z) zeigt aus der Wand heraus (zum Boden)
				it.tilt = 0.41f;                        // die Wand steigt ueber ein Feld um ~290: Gruppe ~24 Grad mit der Wand zurueckgelehnt
				it.scale = 0.7f + 0.6f * r01(s);
				const float pickW = r01(s);
				if (inside > 0.f) { it.kind = pickW < 0.4f ? WALL1 : (pickW < 0.8f ? WALL2 : SINGLE1); }
				else { it.kind = pickW < 0.45f ? SINGLE1 : (pickW < 0.8f ? SINGLE2 : (pickW < 0.9f ? WALL1 : WALL2)); }
				it.light = inside > 0.f ? r01(s) < 0.15f : r01(s) < 0.5f;
				it.phase = r01(s) * 6.28f;
				s_items.push_back(it);
			}
		}
	}
	debug(LOG_INFO, "MOD Kristallhoehlen: %zu Kristalle", s_items.size());
}

bool active()
{
	return modlayermap::worldsExist() && modlayer::current() == modlayer::UNDERGROUND && gameWorld.map.tiles != nullptr;
}

uint32_t s_sum = 0;
unsigned s_lastCheck = 0;

/// Pruefsumme Boden/Fels (aendert sich beim Bohren)
uint32_t floorSum(const WorldMapState &m)
{
	uint32_t h = 2166136261u;
	for (int i = 0; i < m.width * m.height; ++i) { h = (h ^ (m.tiles[static_cast<size_t>(i)].height > ROCK_HEIGHT ? 1u : 0u)) * 16777619u; }
	return h;
}

void ensurePlaced()
{
	const WorldMapState &m = gameWorld.map;
	const bool newMap = s_key != m.tiles.get() || s_w != m.width || s_h != m.height;
	if (newMap || realTime - s_lastCheck > 1000u)
	{
		s_lastCheck = realTime;
		const uint32_t sum = floorSum(m);
		if (newMap || sum != s_sum)
		{
			s_key = m.tiles.get();
			s_w = m.width;
			s_h = m.height;
			s_sum = sum;
			place(m);
		}
	}
}

float pulse(const Item &it)
{
	const float t = static_cast<float>(graphicsTime % 600000u) / 1000.f;
	return 0.75f + 0.25f * std::sin(t * 0.9f + it.phase);
}
}

void emitLights(LightingData &lightData)
{
	if (!active()) { return; }
	ensurePlaced();
	const float px = static_cast<float>(playerPos.p.x), py = static_cast<float>(playerPos.p.z);
	// (Nutzer 11.12. 03:54 "Bei manchen Stellen wird der Boden von den Kristallen eingefaerbt. Bei manchen anderen Stellen nicht - warum?"):
	// die Lichter wurden in Platzierungsreihenfolge vergeben - waren 64 vergeben, bekamen naehere Kristalle keines mehr. Jetzt die naechsten
	// zuerst (der Boden um die sichtbaren Kristalle ist immer gefaerbt).
	std::vector<std::pair<float, const Item *>> cand;
	cand.reserve(256);
	for (const Item &it : s_items)
	{
		if (!it.light) { continue; }
		const float dx = it.x - px, dy = it.y - py;
		const float d2 = dx * dx + dy * dy;
		if (d2 > VIEW_RADIUS * VIEW_RADIUS) { continue; }
		cand.emplace_back(d2, &it);
	}
	const size_t budget = std::min<size_t>(cand.size(), 64);
	std::partial_sort(cand.begin(), cand.begin() + static_cast<std::ptrdiff_t>(budget), cand.end(),
	                  [](const auto &a, const auto &b) { return a.first < b.first; });
	for (size_t ci = 0; ci < budget; ++ci)
	{
		const Item &it = *cand[ci].second;
		const bool pillar = it.kind == PILLAR1 || it.kind == PILLAR2;
		LIGHT l;
		if (isShroom(it.kind))
		{
			// blaues Licht der Pilze, unter dem Hut
			const float hh = it.kind == SHROOM_GIANT ? 190.f : (it.kind == SHROOM_MEDIUM ? 55.f : 16.f);
			l.position = Vector3i(static_cast<int>(it.x), static_cast<int>(it.h + hh * it.scale), static_cast<int>(it.y));
			l.range = it.kind == SHROOM_GIANT ? 780 : (it.kind == SHROOM_MEDIUM ? 420 : 240);
			l.colour = pal_RGBA(80, 150, 240, 255);
			l.intensity = (it.kind == SHROOM_GIANT ? 1.7f : 1.0f) * (0.85f + 0.15f * pulse(it));
			lightData.lights.push_back(l);
			continue;
		}
		l.position = Vector3i(static_cast<int>(it.x), static_cast<int>(it.h + (pillar ? 180.f : 50.f) * it.scale), static_cast<int>(it.y));
		l.range = pillar ? 640 : 380;
		// (Nutzer 11.12. 03:54 "Das gruen weniger kraeftig machen (Saettigung)"): vorher 70, 255, 110
		l.colour = pal_RGBA(112, 232, 140, 255);
		l.intensity = (pillar ? 1.7f : 1.1f) * pulse(it);
		lightData.lights.push_back(l);
	}
}

namespace
{
// (Nutzer 10.12. 22:26 "Wenn die Kamera in der Naehe von einer groesseren Kristallansammlung ist (nicht bei mittleren oder kleinen) dann soll
// es so eine Kristall-Ambience als Sound abspielen. Wie in Skyrim in der Blackreach"): Klangfeld nach der Kristallmenge um die Kamera-Mitte
// (Saeulen zaehlen viel, einzelne Splitter wenig) - erst ab einer grossen Ansammlung, weich ein- und ausgeblendet, als Schleife
AUDIO_STREAM *s_ambStream = nullptr;
float s_ambVol = 0.f;
unsigned s_ambLast = 0;

void tickSound(bool on)
{
	float weight = 0.f;
	if (on)
	{
		const float px = static_cast<float>(playerPos.p.x), py = static_cast<float>(playerPos.p.z);
		constexpr float R = 6.5f * 128.f;
		for (const Item &it : s_items)
		{
			const float dx = it.x - px, dy = it.y - py;
			if (dx * dx + dy * dy > R * R) { continue; }
			switch (it.kind)
			{
			case PILLAR1: case PILLAR2: weight += 4.f; break;
			case CLUSTER3: weight += 2.f; break;
			case CLUSTER1: case CLUSTER2: weight += 1.f; break;
			case SHROOM_SMALL: case SHROOM_MEDIUM: case SHROOM_GIANT: break;
			case BOULDER_S1: case BOULDER_S2: case BOULDER_S3: case BOULDER_G1: case BOULDER_G2: case BOULDER_G3: break;
			default: weight += 0.4f; break;
			}
		}
	}
	const float target = std::clamp((weight - 30.f) / 35.f, 0.f, 1.f) * 0.85f * sound_GetEffectsVolume();
	const unsigned now = realTime;
	const float dt = std::min(0.25f, static_cast<float>(now - s_ambLast) / 1000.f);
	s_ambLast = now;
	const float step = dt / 1.8f;   // ~2 s ein-/ausblenden
	s_ambVol = s_ambVol < target ? std::min(target, s_ambVol + step) : std::max(target, s_ambVol - step);
	if (s_ambVol > 0.005f)
	{
		if (s_ambStream == nullptr)
		{
			s_ambStream = audio_PlayStream("audio/mod/modcrystal_cave.ogg", s_ambVol,
			                               [](const AUDIO_STREAM *st, const void *) { if (s_ambStream == st) { s_ambStream = nullptr; } }, nullptr);
		}
		else
		{
			sound_SetStreamVolume(s_ambStream, s_ambVol);
		}
	}
	else if (s_ambStream != nullptr)
	{
		AUDIO_STREAM *st = s_ambStream;
		s_ambStream = nullptr;
		sound_StopStream(st);
	}
}
}

void draw(const glm::mat4 &viewMatrix)
{
	if (!active() || selectedPlayer >= MAX_PLAYERS) { tickSound(false); return; }
	ensurePlaced();
	tickSound(true);
	static const iIMDShape *shapes[KIND_COUNT] = {};
	static unsigned gen = 0;
	if (modelCacheStale(gen))
	{
		for (int k = 0; k < KIND_COUNT; ++k)
		{
			const iIMDBaseShape *b = modelGet(WzString::fromUtf8(MODELS[k]));
			shapes[k] = b != nullptr ? b->displayModel() : nullptr;
		}
	}
	if (shapes[CLUSTER1] == nullptr) { return; }
	// (Nutzer 10.12. 22:26 "Mit scharfen AAA Partikeleffekten ... Sie sollen im Untergrund wunderschoen funkeln!"): je Modell Funkelpunkte an
	// Ecken/Kanten (obere Punkte des Modells), kurzes scharfes Aufblitzen als Lichtstern; an Saeulen und grossen Gruppen steigen kleine
	// Leuchtteilchen auf
	static const iIMDShape *glintShape = nullptr, *moteShape = nullptr;
	static std::vector<glm::vec3> anchors[KIND_COUNT];
	static unsigned fxGen = 0;
	if (modelCacheStale(fxGen))
	{
		const iIMDBaseShape *g = modelGet(WzString::fromUtf8("modcrystal_glint.pie"));
		const iIMDBaseShape *mo = modelGet(WzString::fromUtf8("modcrystal_mote.pie"));
		glintShape = g != nullptr ? g->displayModel() : nullptr;
		moteShape = mo != nullptr ? mo->displayModel() : nullptr;
		for (int k = 0; k < KIND_COUNT; ++k)
		{
			anchors[k].clear();
			if (shapes[k] == nullptr || shapes[k]->points.empty() || isShroom(static_cast<Kind>(k)) || isBoulder(static_cast<Kind>(k))) { continue; }
			std::vector<Vector3f> pts = shapes[k]->points;
			std::sort(pts.begin(), pts.end(), [](const Vector3f &a, const Vector3f &b) { return a.y > b.y; });
			const size_t top = std::max<size_t>(1, pts.size() * 6 / 10);
			const size_t want = std::min<size_t>(14, top);
			for (size_t i = 0; i < want; ++i) { const Vector3f &q = pts[(i * 7919u) % top]; anchors[k].push_back(glm::vec3(q.x, q.y, q.z)); }
		}
	}
	struct Fx { glm::vec3 pos; float scale; int alpha; bool star; bool blue = false; };
	static std::vector<Fx> fx;
	fx.clear();
	const float tNow = static_cast<float>(graphicsTime % 3600000u) / 1000.f;
	int hazeBudget = 6;   // (11.12.) Hitzeflimmern: hoechstens 6 Stellen je Bild (modheathaze hat 16 Plaetze)
	constexpr float FX_RADIUS = 11.f * 128.f;
	const float px = static_cast<float>(playerPos.p.x), py = static_cast<float>(playerPos.p.z);
	WorldMapState &m = gameWorld.map;
	for (const Item &it : s_items)
	{
		const float dx = it.x - px, dy = it.y - py;
		if (dx * dx + dy * dy > VIEW_RADIUS * VIEW_RADIUS) { continue; }
		const iIMDShape *sh = shapes[it.kind];
		if (sh == nullptr) { continue; }
		const int tx = std::clamp(map_coord(static_cast<int>(it.x)), 0, m.width - 1), ty = std::clamp(map_coord(static_cast<int>(it.y)), 0, m.height - 1);
		MAPTILE *tile = mapTile(m, tx, ty);
		// (10.12.) nicht durch Gebaeude stechen: die Rock-Raiders-Gebaeude (modrrstyle) sind groesser als ihre Grundflaeche - auch die
		// Nachbarfelder eines Gebaeudes bleiben frei
		bool built = false;
		for (int oy = -1; oy <= 1 && !built; ++oy)
		{
			for (int ox = -1; ox <= 1 && !built; ++ox)
			{
				const int nx = tx + ox, ny = ty + oy;
				built = nx >= 0 && ny >= 0 && nx < m.width && ny < m.height && TileHasStructure(mapTile(m, nx, ny));
			}
		}
		if (built) { continue; }
		PIELIGHT tint = WZCOL_WHITE;
		if (!hasSensorOnTile(tile, selectedPlayer)) { tint.byte.r /= 2; tint.byte.g /= 2; tint.byte.b /= 2; }
		const glm::mat4 mm = glm::translate(glm::vec3(it.x, it.h, -it.y)) * glm::rotate(it.yaw, glm::vec3(0.f, 1.f, 0.f))
		                     * glm::rotate(it.tilt, glm::vec3(1.f, 0.f, 0.f)) * glm::scale(glm::vec3(it.scale));
		pie_Draw3DShape(sh, 0, 0, tint, 0, 0, mm, viewMatrix);
		if (dx * dx + dy * dy > FX_RADIUS * FX_RADIUS || fx.size() > 700) { continue; }
		const uint32_t base = hash3(static_cast<int>(it.x), static_cast<int>(it.y), it.kind);
		// Funkeln: jeder Punkt blitzt selten und kurz auf (scharfe Spitze der Sinuswelle)
		const auto &an = anchors[it.kind];
		for (size_t i = 0; i < an.size(); ++i)
		{
			uint32_t hs = base ^ static_cast<uint32_t>(i * 2654435761u);
			const float rate = 0.35f + 0.9f * r01(hs), phase = r01(hs) * 6.2831853f;
			const float v = std::sin(tNow * rate * 6.2831853f / 3.f + phase);
			if (v < 0.965f) { continue; }
			const float k = (v - 0.965f) / 0.035f;
			const glm::vec3 wp = glm::vec3(mm * glm::vec4(an[i], 1.f));
			fx.push_back(Fx{wp, (0.45f + 0.4f * r01(hs)) * std::max(0.7f, it.scale), static_cast<int>(255.f * k * k), true});
		}
		// aufsteigende Leuchtteilchen an Saeulen und grossen Gruppen
		const bool spores = it.kind == SHROOM_GIANT || it.kind == SHROOM_MEDIUM;   // blaue Sporen der Pilze (Blackreach)
		// (Nutzer 11.12. 03:54 "Hitzeflimmern bei grossen Kristallansammlungen"): ueber Saeulen und grossen Gruppen flimmert die Luft
		if ((it.kind == PILLAR1 || it.kind == PILLAR2 || it.kind == CLUSTER3) && graphicsTime % 400u < 40u && hazeBudget-- > 0)
		{
			modheathaze::note(Vector3i(static_cast<int>(it.x), static_cast<int>(it.h + 60.f * it.scale), static_cast<int>(it.y)),
			                  (it.kind == CLUSTER3 ? 120.f : 190.f) * it.scale, 0.22f, 500);
		}
		const bool big = spores || it.kind == PILLAR1 || it.kind == PILLAR2 || it.kind == CLUSTER3 || (it.kind == CLUSTER1 && (base & 3u) == 0u);
		if (big)
		{
			// (Nutzer 11.12. 03:54 Pilze "einen haufen partikeleffekte"): Riesenpilze 18 Sporen, mittlere 8
			const int nMotes = it.kind == SHROOM_GIANT ? 18 : (it.kind == SHROOM_MEDIUM ? 8 : ((it.kind == PILLAR1 || it.kind == PILLAR2) ? 7 : 3));
			const float rise = (it.kind == PILLAR1 || it.kind == PILLAR2 || it.kind == SHROOM_GIANT) ? 230.f : 90.f;
			for (int i = 0; i < nMotes; ++i)
			{
				uint32_t hs = base ^ static_cast<uint32_t>((i + 31) * 40503u);
				const float speed = 9.f + 10.f * r01(hs), ph = r01(hs);
				const float f = std::fmod(tNow * speed / rise + ph, 1.f);
				const float ang = r01(hs) * 6.2831853f, rad = (10.f + 28.f * r01(hs)) * it.scale;
				const float sway = std::sin(tNow * 0.8f + ph * 9.f) * 6.f;
				const glm::vec3 wp(it.x + std::cos(ang) * rad + sway, it.h + 6.f + f * rise * it.scale, -(it.y + std::sin(ang) * rad));
				const float fade = std::sin(f * 3.14159265f);
				fx.push_back(Fx{wp, 0.16f + 0.08f * r01(hs), static_cast<int>(200.f * fade), false, spores});
			}
		}
	}
	if (fx.empty() || glintShape == nullptr || moteShape == nullptr) { return; }
	const glm::mat4 bill(glm::transpose(glm::mat3(viewMatrix)));
	const PIELIGHT fxTint = pal_RGBA(200, 255, 210, 255), sporeTint = pal_RGBA(120, 190, 255, 255);
	for (const Fx &f : fx)
	{
		if (f.alpha <= 2) { continue; }
		const glm::mat4 bb = glm::translate(f.pos) * bill * glm::scale(glm::vec3(f.scale));
		pie_Draw3DShape(f.star ? glintShape : moteShape, 0, 0, f.blue ? sporeTint : fxTint, pie_ADDITIVE, std::min(255, f.alpha), bb, viewMatrix, 0.f, true);
	}
}

void reset()
{
	if (s_ambStream != nullptr) { AUDIO_STREAM *st = s_ambStream; s_ambStream = nullptr; sound_StopStream(st); }
	s_ambVol = 0.f;
	s_items.clear();
	s_key = nullptr;
	s_w = s_h = 0;
}
}
