// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54): Leuchtspuren und Abpraller - siehe modtracer.h
#include "modtracer.h"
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
#include "baseobject.h"
#include "display3d.h"
#include "effectlights.h"
#include "modlayer.h"
#include "objmem.h"
#include "projectile.h"
#include "projectiledef.h"
#include "statsdef.h"
#include <glm/glm.hpp>
#ifndef GLM_ENABLE_EXPERIMENTAL
#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/gtx/transform.hpp>

namespace modtracer
{
namespace
{
struct Ricochet
{
	glm::vec3 p0;       // Zeichenkoordinaten (x, Hoehe, -y)
	glm::vec3 v;        // Welt-Einheiten/s
	uint32_t t0 = 0;
	float life = 0.9f;
	modlayer::Layer layer = modlayer::SURFACE;
};
std::vector<Ricochet> s_rico;
const iIMDShape *s_streak = nullptr, *s_spark = nullptr;
unsigned s_gen = 0;
int s_snd[3] = { -2, -2, -2 };
constexpr float GRAV = 980.f;

bool ready()
{
	if (modelCacheStale(s_gen))
	{
		const iIMDBaseShape *b = modelGet(WzString::fromUtf8("modtracer_streak.pie"));
		s_streak = b != nullptr ? b->displayModel() : nullptr;
		const iIMDBaseShape *sp = modelGet(WzString::fromUtf8("modcrystal_mote.pie"));
		s_spark = sp != nullptr ? sp->displayModel() : nullptr;
	}
	return s_streak != nullptr;
}

/// Farbe je Waffenart: warm-weiss (Vorbild), Flak etwas roetlicher
PIELIGHT tracerColour(const WEAPON_STATS *st)
{
	if (st->weaponSubClass == WSC_AAGUN) { return pal_RGBA(255, 150, 80, 255); }
	if (st->weaponSubClass == WSC_GAUSS) { return pal_RGBA(150, 200, 255, 255); }
	return pal_RGBA(255, 190, 110, 255);
}

float tracerRadius(const WEAPON_STATS *st)
{
	switch (st->weaponSubClass)
	{
	case WSC_MGUN: return 1.4f;
	case WSC_AAGUN: return 2.0f;
	case WSC_CANNON: case WSC_GAUSS: return 2.6f;
	default: return 2.2f;   // Moerser, Artillerie
	}
}

/// zur Kamera gedrehtes Band von tail nach head (Modell: x quer -1..1, y 0 = Schweifende .. 1 = Kopf)
void streak(const glm::vec3 &tail, const glm::vec3 &head, float halfWidth, PIELIGHT colour, int alpha, const glm::vec3 &cam, const glm::mat4 &view)
{
	if (alpha <= 2) { return; }
	const glm::vec3 d = head - tail;
	const float len = glm::length(d);
	if (len < 0.5f) { return; }
	const glm::vec3 y = d / len;
	glm::vec3 x = glm::cross(y, cam - (tail + head) * 0.5f);
	if (glm::length(x) < 1e-3f) { x = glm::cross(y, glm::vec3(0.f, 1.f, 0.f)); }
	x = glm::normalize(x);
	const glm::vec3 z = glm::cross(x, y);
	const glm::mat4 basis(glm::vec4(x * halfWidth, 0.f), glm::vec4(y * len, 0.f), glm::vec4(z, 0.f), glm::vec4(tail, 1.f));
	pie_Draw3DShape(s_streak, 0, 0, colour, pie_ADDITIVE, std::min(alpha, 255), basis, view, 0.f, true);
}

PIELIGHT whiter(PIELIGHT c, float w)
{
	return pal_RGBA(static_cast<uint8_t>(c.byte.r + (255 - c.byte.r) * w), static_cast<uint8_t>(c.byte.g + (255 - c.byte.g) * w),
	                static_cast<uint8_t>(c.byte.b + (255 - c.byte.b) * w), 255);
}

/// Kopf und Schweifende eines fliegenden Geschosses (Zeichenkoordinaten)
bool headTail(const PROJECTILE *p, glm::vec3 &head, glm::vec3 &tail)
{
	const Spacetime st = interpolateObjectSpacetime(p, graphicsTime);
	head = glm::vec3(static_cast<float>(st.pos.x), static_cast<float>(st.pos.z), -static_cast<float>(st.pos.y));
	const uint32_t dt = p->time > p->prevSpacetime.time ? p->time - p->prevSpacetime.time : 0u;
	glm::vec3 vel(0.f);
	if (dt > 0u)
	{
		vel = glm::vec3(static_cast<float>(p->pos.x - p->prevSpacetime.pos.x), static_cast<float>(p->pos.z - p->prevSpacetime.pos.z),
		                -static_cast<float>(p->pos.y - p->prevSpacetime.pos.y)) * (1000.f / static_cast<float>(dt));
	}
	const float speed = glm::length(vel);
	if (speed < 1.f) { return false; }
	const glm::vec3 src(static_cast<float>(p->src.x), static_cast<float>(p->src.z), -static_cast<float>(p->src.y));
	// Schweif: ~70 ms Flugweg, hoechstens bis zur Muendung zurueck
	const float len = std::min({speed * 0.07f, 420.f, glm::length(head - src)});
	tail = head - vel / speed * len;
	return len > 4.f;
}
}

bool hasTracer(const WEAPON_STATS *psStats)
{
	if (psStats == nullptr) { return false; }
	switch (psStats->weaponSubClass)
	{
	case WSC_MGUN: case WSC_CANNON: case WSC_AAGUN: case WSC_GAUSS: case WSC_MORTARS: case WSC_HOWITZERS: return true;
	default: return false;
	}
}

bool isTracerRound(const PROJECTILE *psProj)
{
	if (psProj == nullptr || !hasTracer(psProj->psWStats)) { return false; }
	return psProj->psWStats->weaponSubClass != WSC_MGUN || psProj->id % 3u == 0u;
}

void emitLights(LightingData &lightData, int budget)
{
	const modlayer::Layer view = modlayer::current();
	for (const PROJECTILE *p = proj_GetFirst(); p != nullptr && budget > 0; p = proj_GetNext())
	{
		if (!isTracerRound(p) || graphicsTime < p->prevSpacetime.time || graphicsTime > p->time || !gfxVisible(p)) { continue; }
		if (cachedInFlightProjectileLight(p->psWStats->index) != nullptr) { continue; }   // leuchtet schon (Daten/Leuchtmodell)
		const Spacetime st = interpolateObjectSpacetime(p, graphicsTime);
		LIGHT l;
		l.position = Vector3i(st.pos.x, st.pos.z, st.pos.y);   // Hoehe ist die mittlere Komponente
		const bool mg = p->psWStats->weaponSubClass == WSC_MGUN;
		l.range = mg ? 300 : 460;
		l.colour = tracerColour(p->psWStats);
		l.intensity = mg ? 0.9f : 1.25f;
		lightData.lights.push_back(l);
		--budget;
	}
	for (const Ricochet &r : s_rico)
	{
		if (budget <= 0) { break; }
		if (r.layer != view || r.t0 == 0) { continue; }
		const float t = static_cast<float>(graphicsTime - std::min(graphicsTime, r.t0)) / 1000.f;
		const glm::vec3 p = r.p0 + r.v * t + glm::vec3(0.f, -0.5f * GRAV * t * t, 0.f);
		LIGHT l;
		l.position = Vector3i(static_cast<int>(p.x), static_cast<int>(p.y), static_cast<int>(-p.z));
		l.range = 380;
		l.colour = pal_RGBA(255, 190, 110, 255);
		l.intensity = 1.2f * (1.f - std::clamp(t / r.life, 0.f, 1.f));
		lightData.lights.push_back(l);
		--budget;
	}
}

void draw(const glm::mat4 &viewMatrix)
{
	for (Ricochet &r : s_rico) { if (r.t0 == 0) { r.t0 = std::max(1u, graphicsTime); } }
	s_rico.erase(std::remove_if(s_rico.begin(), s_rico.end(), [](const Ricochet &r) {
		return static_cast<float>(graphicsTime - std::min(graphicsTime, r.t0)) / 1000.f > r.life;
	}), s_rico.end());
	if (!ready()) { return; }
	const glm::vec3 cam = glm::vec3(glm::inverse(viewMatrix)[3]);
	for (const PROJECTILE *p = proj_GetFirst(); p != nullptr; p = proj_GetNext())
	{
		if (!isTracerRound(p) || graphicsTime < p->prevSpacetime.time || graphicsTime > p->time || !gfxVisible(p)) { continue; }
		glm::vec3 head, tail;
		if (!headTail(p, head, tail)) { continue; }
		const PIELIGHT c = tracerColour(p->psWStats);
		const float r = tracerRadius(p->psWStats);
		streak(tail, head, r * 3.6f, c, 120, cam, viewMatrix);                 // Schein
		streak(tail, head, r, whiter(c, 0.75f), 255, cam, viewMatrix);         // heisser Kern
	}
	const modlayer::Layer view = modlayer::current();
	const glm::mat4 bill(glm::transpose(glm::mat3(viewMatrix)));
	for (const Ricochet &rc : s_rico)
	{
		if (rc.layer != view) { continue; }
		const float t = static_cast<float>(graphicsTime - std::min(graphicsTime, rc.t0)) / 1000.f;
		const float k = 1.f - std::clamp(t / rc.life, 0.f, 1.f);
		auto at = [&rc](float tt) { return rc.p0 + rc.v * tt + glm::vec3(0.f, -0.5f * GRAV * tt * tt, 0.f); };
		const glm::vec3 head = at(t), tail = at(std::max(0.f, t - 0.07f));
		streak(tail, head, 2.6f * 3.6f, pal_RGBA(255, 170, 90, 255), static_cast<int>(130.f * k), cam, viewMatrix);
		streak(tail, head, 2.6f, pal_RGBA(255, 235, 200, 255), static_cast<int>(255.f * k), cam, viewMatrix);
		// Funkenregen am Abprallpunkt (erste 0,35 s)
		if (s_spark != nullptr && t < 0.35f)
		{
			uint32_t s = rc.t0 * 2654435761u + 7u;
			for (int i = 0; i < 14; ++i)
			{
				s ^= s << 13; s ^= s >> 17; s ^= s << 5;
				const float a = static_cast<float>(s & 1023u) / 1023.f * 6.2831853f;
				const float up = 120.f + static_cast<float>((s >> 10) & 255u);
				const float out = 60.f + static_cast<float>((s >> 18) & 127u);
				const glm::vec3 sp = rc.p0 + glm::vec3(std::cos(a) * out * t, up * t - 0.5f * GRAV * t * t, std::sin(a) * out * t);
				pie_Draw3DShape(s_spark, 0, 0, pal_RGBA(255, 200, 120, 255), pie_ADDITIVE, static_cast<int>(230.f * (1.f - t / 0.35f)),
				                glm::translate(sp) * bill * glm::scale(glm::vec3(0.12f)), viewMatrix, 0.f, true);
			}
		}
	}
}

void ricochet(const Vector3i &pos, const Vector3f &dir, float speed, uint32_t seed)
{
	if (s_rico.size() > 40) { s_rico.erase(s_rico.begin()); }
	Ricochet r;
	r.p0 = glm::vec3(static_cast<float>(pos.x), static_cast<float>(pos.z), -static_cast<float>(pos.y));
	glm::vec3 d(dir.x, dir.z, -dir.y);
	if (glm::length(d) < 1e-3f) { d = glm::vec3(0.f, 1.f, 0.f); }
	r.v = glm::normalize(d) * std::clamp(speed, 600.f, 2400.f);
	r.t0 = 0;   // Startzeit beim ersten Zeichnen
	r.life = 0.75f + static_cast<float>(seed % 40u) / 100.f;
	r.layer = modlayer::current();
	s_rico.push_back(r);
	const int which = static_cast<int>(seed % 3u);
	static const char *files[3] = { "modricochet1.ogg", "modricochet2.ogg", "modricochet3.ogg" };
	if (s_snd[which] == -2) { s_snd[which] = audio_GetTrackID(files[which]); }
	if (s_snd[which] >= 0) { audio_PlayStaticTrack(pos.x, pos.y, s_snd[which]); }
}

void reset()
{
	s_rico.clear();
}
}
