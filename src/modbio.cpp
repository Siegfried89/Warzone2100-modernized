// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54): Bio-Schleimwerfer - Anzeige von Strahl, Einschlag und Pfuetzen, siehe modbio.h
#include "modbio.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <vector>
#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"
#include "game_world.h"
#include "map.h"
#include "modlayer.h"
#include "statsdef.h"
#ifndef GLM_ENABLE_EXPERIMENTAL
#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/glm.hpp>
#include <glm/gtx/transform.hpp>

namespace modbio
{
namespace
{
struct Blob { glm::vec3 p; uint32_t t0 = 0; uint32_t key = 0; float prog = 0.f; modlayer::Layer layer = modlayer::SURFACE; };
struct Puddle { glm::vec3 p; uint32_t t0 = 0; float life = 8.f; float radius = 100.f; uint32_t seed = 0; modlayer::Layer layer = modlayer::SURFACE; };
std::deque<Blob> s_blobs;
std::vector<Puddle> s_puddles;
const iIMDShape *s_mote = nullptr, *s_puff = nullptr, *s_puddle = nullptr;
unsigned s_gen = 0;

float h01(uint32_t s)
{
	s ^= s >> 16; s *= 0x7feb352du; s ^= s >> 15; s *= 0x846ca68bu; s ^= s >> 16;
	return static_cast<float>(s & 0xFFFFFF) / 16777216.f;
}

bool ready()
{
	if (modelCacheStale(s_gen))
	{
		auto get = [](const char *n) -> const iIMDShape * {
			const iIMDBaseShape *b = modelGet(WzString::fromUtf8(n));
			return b != nullptr ? b->displayModel() : nullptr;
		};
		s_mote = get("modcrystal_mote.pie");
		s_puff = get("modsplash_puff.pie");
		s_puddle = get("modbio_puddle.pie");
	}
	return s_mote != nullptr && s_puff != nullptr;
}

glm::vec3 toRender(const Vector3i &m)
{
	return glm::vec3(static_cast<float>(m.x), static_cast<float>(m.z), -static_cast<float>(m.y));
}
}

bool isBio(const WEAPON_STATS *psStats)
{
	return psStats != nullptr && psStats->id.compare("ModBioSlimer") == 0;
}

void emitStream(const Vector3i &mapPos, uint32_t time, uint32_t key, float progress)
{
	if (s_blobs.size() > 900) { s_blobs.pop_front(); }
	Blob b;
	b.p = toRender(mapPos);
	b.t0 = time;
	b.key = key;
	b.prog = std::clamp(progress, 0.f, 1.f);
	b.layer = modlayer::current();
	s_blobs.push_back(b);
}

void impact(const Vector3i &mapPos, unsigned durationMs, int radius, uint32_t seed)
{
	// gleiche Stelle (Dauerfeuer): bestehende Pfuetze verlaengern statt neue stapeln
	const glm::vec3 p = toRender(mapPos);
	for (Puddle &pd : s_puddles)
	{
		if (glm::length(glm::vec2(pd.p.x - p.x, pd.p.z - p.z)) < pd.radius * 0.5f)
		{
			if (pd.t0 != 0) { pd.life = std::max(pd.life, static_cast<float>(graphicsTime - pd.t0) / 1000.f + static_cast<float>(durationMs) / 1000.f); }
			return;
		}
	}
	if (s_puddles.size() > 120) { s_puddles.erase(s_puddles.begin()); }
	Puddle pd;
	const int tx = map_coord(mapPos.x), ty = map_coord(mapPos.y);
	float ground = static_cast<float>(mapPos.z);
	if (tx >= 0 && ty >= 0 && tx < gameWorld.map.width && ty < gameWorld.map.height) { ground = static_cast<float>(map_Height(gameWorld.map, mapPos.x, mapPos.y)); }
	pd.p = glm::vec3(p.x, ground + 1.5f, p.z);
	pd.t0 = 0;   // Start beim ersten Zeichnen (aus der Spiellogik heraus ist graphicsTime nicht die Anzeigezeit)
	pd.life = std::max(2.f, static_cast<float>(durationMs) / 1000.f);
	pd.radius = static_cast<float>(std::max(radius, 60));
	pd.seed = seed | 1u;
	pd.layer = modlayer::current();
	s_puddles.push_back(pd);
}

void draw(const glm::mat4 &viewMatrix)
{
	for (Puddle &pd : s_puddles) { if (pd.t0 == 0) { pd.t0 = std::max(1u, graphicsTime); } }
	s_puddles.erase(std::remove_if(s_puddles.begin(), s_puddles.end(), [](const Puddle &pd) {
		return static_cast<float>(graphicsTime - std::min(graphicsTime, pd.t0)) / 1000.f > pd.life;
	}), s_puddles.end());
	while (!s_blobs.empty() && graphicsTime > s_blobs.front().t0 + 1600u) { s_blobs.pop_front(); }
	if (!ready() || (s_blobs.empty() && s_puddles.empty())) { return; }
	const modlayer::Layer view = modlayer::current();
	const glm::mat4 bill(glm::transpose(glm::mat3(viewMatrix)));
	const PIELIGHT core = pal_RGBA(150, 255, 70, 255), glow = pal_RGBA(70, 230, 40, 255), mist = pal_RGBA(90, 200, 60, 255);
	// Pfuetzen: Lache (durchscheinend) + leichtes Eigenleuchten, Blasen steigen und platzen, gruener Dampf
	for (const Puddle &pd : s_puddles)
	{
		if (pd.layer != view) { continue; }
		const float t = static_cast<float>(graphicsTime - std::min(graphicsTime, pd.t0)) / 1000.f;
		const float grow = 1.f - std::pow(1.f - std::clamp(t / 0.45f, 0.f, 1.f), 3.f);
		const float fade = 1.f - std::clamp((t - (pd.life - 2.f)) / 2.f, 0.f, 1.f);
		const float r = pd.radius * 0.8f * (0.55f + 0.45f * grow) * (0.85f + 0.15f * fade);
		if (s_puddle != nullptr)
		{
			const glm::mat4 m = glm::translate(pd.p) * glm::rotate(h01(pd.seed) * 6.2831853f, glm::vec3(0.f, 1.f, 0.f)) * glm::scale(glm::vec3(r / 32.f, 1.f, r / 32.f));
			pie_Draw3DShape(s_puddle, 0, 0, WZCOL_WHITE, pie_TRANSLUCENT, static_cast<int>(175.f * fade), m, viewMatrix, 0.f, true);
			const float pulse = 0.75f + 0.25f * std::sin(t * 2.3f + h01(pd.seed * 3u) * 6.f);
			pie_Draw3DShape(s_puddle, 0, 0, glow, pie_ADDITIVE, static_cast<int>(38.f * fade * pulse), glm::translate(glm::vec3(0.f, 0.4f, 0.f)) * m, viewMatrix, 0.f, true);
		}
		for (int i = 0; i < 7; ++i)
		{
			const uint32_t k = pd.seed * 31u + static_cast<uint32_t>(i) * 977u;
			const float per = 0.9f + 1.1f * h01(k);
			const float ph = std::fmod(t / per + h01(k + 1u), 1.f);
			const float a = h01(k + 2u) * 6.2831853f, rr = r * 0.6f * std::sqrt(h01(k + 3u));
			const glm::vec3 bp = pd.p + glm::vec3(std::cos(a) * rr, 1.f + ph * 3.f, std::sin(a) * rr);
			const float sz = (0.10f + 0.12f * ph) * (ph > 0.85f ? 1.6f : 1.f);   // platzt am Ende
			pie_Draw3DShape(s_mote, 0, 0, core, pie_ADDITIVE, static_cast<int>(160.f * fade * (1.f - std::max(0.f, ph - 0.85f) / 0.15f)),
			                glm::translate(bp) * bill * glm::scale(glm::vec3(sz)), viewMatrix, 0.f, true);
		}
		for (int i = 0; i < 3; ++i)
		{
			const uint32_t k = pd.seed * 131u + static_cast<uint32_t>(i) * 4099u;
			const float per = 2.6f + 1.4f * h01(k);
			const float ph = std::fmod(t / per + h01(k + 1u), 1.f);
			const float a = h01(k + 2u) * 6.2831853f, rr = r * 0.4f * h01(k + 3u);
			const glm::vec3 mp = pd.p + glm::vec3(std::cos(a) * rr + ph * 10.f, 6.f + ph * 45.f, std::sin(a) * rr);
			pie_Draw3DShape(s_puff, 0, 0, mist, pie_TRANSLUCENT, static_cast<int>(60.f * fade * std::sin(ph * 3.14159f)),
			                glm::translate(mp) * bill * glm::scale(glm::vec3((14.f + 22.f * ph) / 32.f)), viewMatrix, 0.f, true);
		}
	}
	// Schleimstrahl: leuchtende Klumpen mit gruenem Nebelschein; zum Ende des Strahls groesser und zaeher
	for (const Blob &b : s_blobs)
	{
		if (b.layer != view || graphicsTime < b.t0) { continue; }
		const float a = static_cast<float>(graphicsTime - b.t0) / 1000.f;
		if (a > 1.5f) { continue; }
		const float k = 1.f - a / 1.5f;
		const glm::vec3 drop = b.p + glm::vec3((h01(b.key) - 0.5f) * 8.f * a, -40.f * a * a, (h01(b.key * 7u) - 0.5f) * 8.f * a);
		const float sz = (0.30f + 0.45f * b.prog) * (0.8f + 0.4f * h01(b.key * 3u));
		pie_Draw3DShape(s_mote, 0, 0, core, pie_ADDITIVE, static_cast<int>(220.f * k * k), glm::translate(drop) * bill * glm::scale(glm::vec3(sz)), viewMatrix, 0.f, true);
		pie_Draw3DShape(s_puff, 0, 0, mist, pie_TRANSLUCENT, static_cast<int>(90.f * k), glm::translate(drop + glm::vec3(0.f, 4.f * a, 0.f)) * bill
		                * glm::scale(glm::vec3((10.f + 16.f * a + 10.f * b.prog) / 32.f)), viewMatrix, 0.f, true);
	}
}

void reset()
{
	s_blobs.clear();
	s_puddles.clear();
}
}
