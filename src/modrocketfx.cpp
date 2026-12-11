// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54): Steilfeuer-Raketenbahn, AAA-Rauchspur, Hochricht-Klang - siehe modrocketfx.h
#include "modrocketfx.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include "lib/framework/frame.h"
#include "lib/framework/fixedpoint.h"
#include "lib/framework/trig.h"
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
#include "droid.h"
#include "modarty.h"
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

namespace modrocketfx
{
namespace
{
struct Puff
{
	glm::vec3 p;        // Zeichenkoordinaten (x, Hoehe, -y)
	uint32_t t0 = 0;
	uint32_t key = 0;
	modlayer::Layer layer = modlayer::SURFACE;
};
std::deque<Puff> s_puffs;
constexpr size_t MAX_PUFFS = 2600;
const iIMDShape *s_puff = nullptr, *s_streak = nullptr, *s_spark = nullptr;
unsigned s_gen = 0;
int s_sndElevate = -2;

bool ready()
{
	if (modelCacheStale(s_gen))
	{
		auto get = [](const char *n) -> const iIMDShape * {
			const iIMDBaseShape *b = modelGet(WzString::fromUtf8(n));
			return b != nullptr ? b->displayModel() : nullptr;
		};
		s_puff = get("modsplash_puff.pie");
		s_streak = get("modtracer_streak.pie");
		s_spark = get("modcrystal_mote.pie");
	}
	return s_puff != nullptr;
}

bool isRocket(const WEAPON_STATS *st)
{
	return st != nullptr && (st->weaponSubClass == WSC_ROCKET || st->weaponSubClass == WSC_MISSILE || st->weaponSubClass == WSC_SLOWROCKET
	                         || st->weaponSubClass == WSC_SLOWMISSILE);
}

bool steepRocket(const PROJECTILE *p)
{
	const WEAPON_STATS *st = p->psWStats;
	return isRocket(st) && st->movementModel == MM_INDIRECT && modarty::isArtyWeapon(static_cast<uint32_t>(st->index)) && p->vXY > 0;
}

float hash01(uint32_t s)
{
	s ^= s >> 16; s *= 0x7feb352du; s ^= s >> 15; s *= 0x846ca68bu; s ^= s >> 16;
	return static_cast<float>(s & 0xFFFFFF) / 16777216.f;
}

/// (Nutzer 11.12. 19:02 "Die Raketen sollen wie die raketenwerfer in supreme commander zuerst langsamer sein, dann an geschwindigkeit
/// zunehmen"; Gemini: erst traege, dann starker Schub): angezeigter Streckenanteil zum Zeitanteil f - Start mit 1/4 der mittleren
/// Geschwindigkeit, am Ende 2,5-fach (Abschuss, Einschlagpunkt und Flugzeit bleiben die der Spiellogik)
float accelOf(float f) { return 0.25f * f + 0.75f * f * f * f; }
float speedOf(float f) { return 0.25f + 2.25f * f * f; }

/// Anteil der zurueckgelegten Strecke (Spiellogik) einer Rakete, -1 bei zu kurzer Strecke
float progressOf(const PROJECTILE *p, const Spacetime &st)
{
	const float dx = static_cast<float>(p->dst.x - p->src.x), dy = static_cast<float>(p->dst.y - p->src.y);
	const float dist2 = dx * dx + dy * dy;
	if (dist2 < 64.f * 64.f) { return -1.f; }
	const float gx = static_cast<float>(st.pos.x - p->src.x), gy = static_cast<float>(st.pos.y - p->src.y);
	return std::clamp((gx * dx + gy * dy) / dist2, 0.f, 1.f);
}

/// Raketenbahn: f = Anteil der Strecke (0..1) -> Lage (Karte x, y, Hoehe)
glm::vec3 arcAt(const PROJECTILE *p, float f, float peak)
{
	f = std::clamp(f, 0.f, 1.f);
	// waagrecht am Anfang und Ende langsamer (steiler Aufstieg, steiler Sturz), in der Mitte zuegig
	const float fh = 0.45f * f + 0.55f * (0.5f - 0.5f * std::cos(3.14159265f * f));
	const glm::vec3 a(static_cast<float>(p->src.x), static_cast<float>(p->src.y), static_cast<float>(p->src.z));
	const glm::vec3 b(static_cast<float>(p->dst.x), static_cast<float>(p->dst.y), static_cast<float>(p->dst.z));
	const float bump = std::pow(std::max(0.f, std::sin(3.14159265f * f)), 0.55f);   // oben flach, an den Enden steil
	glm::vec3 r = a + (b - a) * fh;
	r.z = a.z + (b.z - a.z) * f + peak * bump;
	return r;
}
}

Spacetime displaySpacetime(const PROJECTILE *p, const Spacetime &st)
{
	if (p == nullptr || !isRocket(p->psWStats)) { return st; }
	const float f0 = progressOf(p, st);
	if (f0 < 0.f) { return st; }
	const float f = accelOf(f0);
	if (!steepRocket(p))
	{
		// gerade/gelenkte Bahn: die Strecke ab dem Abschusspunkt wird nach der Beschleunigung gestaucht
		if (f0 < 1e-3f) { Spacetime out = st; out.pos = p->src; return out; }
		const float k = f / f0;
		Spacetime out = st;
		out.pos = Position(p->src.x + static_cast<int>(static_cast<float>(st.pos.x - p->src.x) * k),
		                   p->src.y + static_cast<int>(static_cast<float>(st.pos.y - p->src.y) * k),
		                   p->src.z + static_cast<int>(static_cast<float>(st.pos.z - p->src.z) * k));
		return out;
	}
	const float vz = static_cast<float>(p->vZ);
	const float peak = std::max(200.f, vz * vz / (2.f * static_cast<float>(ACC_GRAVITY)));
	const glm::vec3 c = arcAt(p, f, peak);
	const glm::vec3 n = arcAt(p, std::min(1.f, f + 0.01f), peak);
	const glm::vec3 pr = arcAt(p, std::max(0.f, f - 0.01f), peak);
	const glm::vec3 d = f < 0.99f ? n - c : c - pr;
	Spacetime out = st;
	out.pos = Position(static_cast<int>(c.x), static_cast<int>(c.y), static_cast<int>(c.z));
	out.rot.direction = iAtan2(static_cast<int>(d.x * 64.f), static_cast<int>(d.y * 64.f));
	out.rot.pitch = iAtan2(static_cast<int>(d.z * 64.f), static_cast<int>(std::sqrt(d.x * d.x + d.y * d.y) * 64.f));
	return out;
}

bool drawProjectileModel(const PROJECTILE *p, const glm::mat4 &modelMatrix, const glm::mat4 &viewMatrix)
{
	// (Nutzer 11.12. 19:02 "Alle Raketen bekommen richtige raketenprojektile statt nur sprites"): eigenes Flugkoerper-Modell
	// (tools/collapse/rocket_gen.py) statt der flachen Flammen-Bildchen; Duesenstrahl, Licht und Rauch kommen aus draw()
	if (p == nullptr || !isRocket(p->psWStats)) { return false; }
	static const iIMDShape *s_body = nullptr;
	static unsigned s_bodyGen = 0;
	if (modelCacheStale(s_bodyGen))
	{
		const iIMDBaseShape *b = modelGet(WzString::fromUtf8("modrocket_proj.pie"));
		s_body = b != nullptr ? b->displayModel() : nullptr;
	}
	if (s_body == nullptr) { return false; }
	const WEAPON_STATS *st = p->psWStats;
	const bool missile = st->weaponSubClass == WSC_MISSILE || st->weaponSubClass == WSC_SLOWMISSILE;
	const float scale = missile ? 1.15f : 0.8f;
	// Drall um die Laengsachse (wie die Leitwerke es vorgeben)
	const float spin = static_cast<float>(graphicsTime % 100000u) * 0.0045f + hash01(p->id) * 6.2831853f;
	pie_Draw3DShape(s_body, 0, p->player, WZCOL_WHITE, 0, 0, modelMatrix * glm::rotate(spin, glm::vec3(0.f, 0.f, 1.f)) * glm::scale(glm::vec3(scale)),
	                viewMatrix, 0.f, true);
	return true;
}

void emitSmoke(const Vector3i &mapPos, uint32_t time, uint32_t key)
{
	if (s_puffs.size() >= MAX_PUFFS) { s_puffs.pop_front(); }
	Puff pf;
	pf.p = glm::vec3(static_cast<float>(mapPos.x), static_cast<float>(mapPos.z), -static_cast<float>(mapPos.y));
	pf.t0 = time;
	pf.key = key;
	pf.layer = modlayer::current();
	s_puffs.push_back(pf);
}

void draw(const glm::mat4 &viewMatrix)
{
	// alte Wolken weg (Lebensdauer je Wolke 2,6 .. 4,2 s)
	while (!s_puffs.empty() && graphicsTime > s_puffs.front().t0 + 4300u) { s_puffs.pop_front(); }
	if (!ready()) { return; }
	const modlayer::Layer view = modlayer::current();
	const glm::mat4 bill(glm::transpose(glm::mat3(viewMatrix)));
	const glm::vec3 cam = glm::vec3(glm::inverse(viewMatrix)[3]);
	// Rauch: waechst, steigt leicht, verweht; frisch am Duesenende warm angeleuchtet, dann hellgrau
	for (const Puff &pf : s_puffs)
	{
		if (pf.layer != view || graphicsTime < pf.t0) { continue; }
		const float a = static_cast<float>(graphicsTime - pf.t0) / 1000.f;
		const float life = 2.6f + 1.6f * hash01(pf.key);
		if (a > life) { continue; }
		const float k = a / life;
		const float size = 7.f + 30.f * (1.f - (1.f - k) * (1.f - k)) * (0.8f + 0.4f * hash01(pf.key * 3u + 1u));
		const glm::vec3 drift(14.f * a + 6.f * std::sin(a * 1.3f + hash01(pf.key) * 6.f), 7.f * a, -5.f * a);
		const float warm = std::clamp(1.f - a / 0.18f, 0.f, 1.f);
		const float g = 200.f + 25.f * hash01(pf.key * 7u);
		const PIELIGHT col = pal_RGBA(static_cast<uint8_t>(g + (255.f - g) * warm), static_cast<uint8_t>(g + (190.f - g) * warm),
		                              static_cast<uint8_t>(g + 5.f + (120.f - g) * warm), 255);
		const int al = static_cast<int>(150.f * std::pow(1.f - k, 1.4f) * std::min(1.f, a / 0.05f + 0.3f));
		if (al <= 2) { continue; }
		const float rot = hash01(pf.key * 13u) * 6.2831853f + a * 0.4f;
		pie_Draw3DShape(s_puff, 0, 0, col, pie_TRANSLUCENT, al,
		                glm::translate(pf.p + drift) * bill * glm::rotate(rot, glm::vec3(0.f, 0.f, 1.f)) * glm::scale(glm::vec3(size / 32.f)), viewMatrix, 0.f, true);
	}
	// Duesenstrahl jeder fliegenden Rakete: heller, kurzer Flammenkegel hinter dem Flugkoerper
	if (s_streak == nullptr) { return; }
	for (const PROJECTILE *p = proj_GetFirst(); p != nullptr; p = proj_GetNext())
	{
		if (!isRocket(p->psWStats) || graphicsTime < p->prevSpacetime.time || graphicsTime > p->time || !gfxVisible(p)) { continue; }
		const Spacetime st = displaySpacetime(p, interpolateObjectSpacetime(p, graphicsTime));
		const glm::vec3 head(static_cast<float>(st.pos.x), static_cast<float>(st.pos.z), -static_cast<float>(st.pos.y));
		const float yaw = UNDEG(st.rot.direction), pitch = UNDEG(st.rot.pitch);
		const glm::vec3 fwd(std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch));
		const float flick = 0.85f + 0.3f * hash01(p->id * 31u + graphicsTime / 30u);
		// Flamme waechst mit dem Schub (Gemini: beim Start kurz, bei vollem Schub 3-5-fach)
		const float f0 = progressOf(p, interpolateObjectSpacetime(p, graphicsTime));
		const float thrust = f0 < 0.f ? 1.f : std::clamp(0.3f + 0.35f * speedOf(f0), 0.38f, 1.15f);
		const glm::vec3 tail = head - fwd * (34.f * flick * thrust);
		const glm::vec3 d = head - tail;
		const float len = glm::length(d);
		if (len < 1.f) { continue; }
		const glm::vec3 y = d / len;
		glm::vec3 x = glm::cross(y, cam - (head + tail) * 0.5f);
		if (glm::length(x) < 1e-3f) { continue; }
		x = glm::normalize(x);
		const glm::vec3 z = glm::cross(x, y);
		auto band = [&](float hw, PIELIGHT c, int al) {
			const glm::mat4 basis(glm::vec4(x * hw, 0.f), glm::vec4(y * len, 0.f), glm::vec4(z, 0.f), glm::vec4(tail, 1.f));
			pie_Draw3DShape(s_streak, 0, 0, c, pie_ADDITIVE, al, basis, viewMatrix, 0.f, true);
		};
		band(9.f, pal_RGBA(255, 140, 60, 255), 150);
		band(3.f, pal_RGBA(255, 235, 190, 255), 255);
		if (s_spark != nullptr)
		{
			pie_Draw3DShape(s_spark, 0, 0, pal_RGBA(255, 200, 130, 255), pie_ADDITIVE, static_cast<int>(210.f * flick),
			                glm::translate(head - fwd * 4.f) * bill * glm::scale(glm::vec3(0.55f * flick)), viewMatrix, 0.f, true);
		}
	}
}

void emitLights(LightingData &lightData, int budget)
{
	for (const PROJECTILE *p = proj_GetFirst(); p != nullptr && budget > 0; p = proj_GetNext())
	{
		if (!isRocket(p->psWStats) || graphicsTime < p->prevSpacetime.time || graphicsTime > p->time || !gfxVisible(p)) { continue; }
		if (cachedInFlightProjectileLight(p->psWStats->index) != nullptr) { continue; }   // leuchtet schon (Leuchtmodell/Daten)
		const Spacetime st = displaySpacetime(p, interpolateObjectSpacetime(p, graphicsTime));
		LIGHT l;
		l.position = Vector3i(st.pos.x, st.pos.z, st.pos.y);   // Hoehe ist die mittlere Komponente
		l.range = 420;
		l.colour = pal_RGBA(255, 160, 80, 255);
		l.intensity = 1.1f;
		lightData.lights.push_back(l);
		--budget;
	}
}

void onElevate(const DROID *psDroid)
{
	if (psDroid == nullptr || !psDroid->visibleForLocalDisplay()) { return; }
	if (s_sndElevate == -2) { s_sndElevate = audio_GetTrackID("modarty_elevate.ogg"); }
	if (s_sndElevate >= 0) { audio_PlayStaticTrack(psDroid->pos.x, psDroid->pos.y, s_sndElevate); }
}

void reset()
{
	s_puffs.clear();
}
}
