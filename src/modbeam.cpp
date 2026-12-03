// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: durchgehende Laserstrahlen wie in Supreme Commander / C&C3 - siehe modbeam.h
#include "modbeam.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/pielighting.h"
#include "display3d.h"
#include "game_world.h"
#include "lighting.h"
#include "modlayer.h"
#include "objmem.h"
#include "projectiledef.h"
#include "statsdef.h"

#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/glm.hpp>
#include <glm/gtx/transform.hpp>

namespace modbeam
{
namespace
{
constexpr unsigned HOLD_MS = 320;    // Strahl steht voll
constexpr unsigned FADE_MS = 180;    // dann glueht er aus
constexpr size_t MAX_BEAMS = 400;

struct Beam
{
	uint32_t srcId = 0;
	uint32_t dstId = 0;
	Vector3i srcOff;          // Muendung relativ zur Lage des Schuetzen beim Schuss
	Vector3i src;             // Muendung beim Schuss
	Vector3i dst;             // Ziel beim Schuss
	int dstHeight = 0;        // Zielhoehe ueber dem Fusspunkt des Ziels (Mitte des Ziels)
	unsigned t0 = 0;
	PIELIGHT colour;
	float radius = 4.f;
	modlayer::Layer layer;
};
std::vector<Beam> s_beams;

PIELIGHT beamColour(const WEAPON_STATS *st, float &radius)
{
	const WzString &id = st->id;
	radius = 4.f;
	if (id.contains("PULSE") || id.contains("PulseLsr")) { return pal_RGBA(70, 255, 120, 255); }    // Pulslaser gruen
	if (id.contains("HeavyLaser")) { radius = 6.5f; return pal_RGBA(255, 60, 40, 255); }             // schwerer Laser rot, dick
	if (id.contains("AAGunLaser")) { radius = 3.5f; return pal_RGBA(80, 170, 255, 255); }            // Flak-Laser blau
	if (id.contains("Collective")) { return pal_RGBA(255, 70, 200, 255); }
	return pal_RGBA(255, 120, 40, 255);                                                               // Blitzlicht/Strahl orange-rot
}

const iIMDShape *beamShape()
{
	static const iIMDShape *shape = nullptr;
	static unsigned gen = 0;
	if (modelCacheStale(gen))
	{
		const iIMDBaseShape *b = modelGet("modlaserbeam.pie");
		shape = b != nullptr ? b->displayModel() : nullptr;
	}
	return shape;
}

// Zeichenkoordinaten (x, Hoehe, -y)
glm::vec3 toRender(const Vector3i &p) { return glm::vec3(static_cast<float>(p.x), static_cast<float>(p.z), -static_cast<float>(p.y)); }

void drawSegment(const iIMDShape *shape, const glm::vec3 &a, const glm::vec3 &b, float radius, PIELIGHT colour, int alpha, const glm::mat4 &viewMatrix)
{
	const glm::vec3 d = b - a;
	const float len = glm::length(d);
	if (len < 1.f) { return; }
	const glm::vec3 y = d / len;
	// Grundmodell: Zylinder Radius 1 entlang +y (0..1) -> auf die Strecke a..b drehen
	const glm::vec3 ref = std::fabs(y.y) < 0.95f ? glm::vec3(0.f, 1.f, 0.f) : glm::vec3(1.f, 0.f, 0.f);
	const glm::vec3 x = glm::normalize(glm::cross(ref, y));
	const glm::vec3 z = glm::cross(x, y);
	const glm::mat4 basis(glm::vec4(x, 0.f), glm::vec4(y, 0.f), glm::vec4(z, 0.f), glm::vec4(a, 1.f));
	pie_Draw3DShape(shape, 0, 0, colour, pie_ADDITIVE, alpha, basis * glm::scale(glm::vec3(radius, len, radius)), viewMatrix, 0.f, true);
}
}

bool isBeamWeapon(const WEAPON_STATS *psStats)
{
	return psStats != nullptr && psStats->weaponSubClass == WSC_ENERGY;
}

void onFired(const PROJECTILE *psProj, const WEAPON_STATS *psStats, const SIMPLE_OBJECT *psAttacker, const BASE_OBJECT *psTarget)
{
	if (psProj == nullptr || !isBeamWeapon(psStats)) { return; }
	if (s_beams.size() >= MAX_BEAMS) { s_beams.erase(s_beams.begin()); }
	Beam b;
	b.src = psProj->src;
	b.dst = psProj->dst;
	if (psAttacker != nullptr)
	{
		b.srcId = psAttacker->id;
		b.srcOff = psProj->src - psAttacker->pos;
	}
	if (psTarget != nullptr && !psTarget->died)
	{
		b.dstId = psTarget->id;
		b.dstHeight = std::clamp(psProj->dst.z - psTarget->pos.z, 0, 200);
	}
	b.t0 = gameTime;
	b.colour = beamColour(psStats, b.radius);
	b.layer = psAttacker != nullptr ? modlayer::layerOf(psAttacker) : modlayer::HOME;
	s_beams.push_back(b);
}

void draw(const glm::mat4 &viewMatrix)
{
	if (s_beams.empty()) { return; }
	const iIMDShape *shape = beamShape();
	// abgelaufene Strahlen entfernen
	s_beams.erase(std::remove_if(s_beams.begin(), s_beams.end(), [](const Beam &b) {
		return static_cast<int>(graphicsTime) - static_cast<int>(b.t0) > static_cast<int>(HOLD_MS + FADE_MS);
	}), s_beams.end());
	if (s_beams.empty() || shape == nullptr) { return; }
	// Schuetzen und Ziele einmal je Bild nachschlagen (sie bewegen sich weiter)
	std::unordered_set<uint32_t> want;
	for (const Beam &b : s_beams) { if (b.srcId != 0) { want.insert(b.srcId); } if (b.dstId != 0) { want.insert(b.dstId); } }
	std::unordered_map<uint32_t, const BASE_OBJECT *> found;
	for (unsigned p = 0; p < MAX_PLAYERS && found.size() < want.size(); ++p)
	{
		for (const DROID *d : gameWorld.objects.droids[p]) { if (!d->died && want.count(d->id)) { found[d->id] = d; } }
		for (const STRUCTURE *s : gameWorld.objects.structures[p]) { if (!s->died && want.count(s->id)) { found[s->id] = s; } }
	}
	const modlayer::Layer view = modlayer::current();
	LightingData &lights = getCurrentLightingData();
	for (const Beam &b : s_beams)
	{
		if (b.layer != view) { continue; }
		const int age = std::max(0, static_cast<int>(graphicsTime) - static_cast<int>(b.t0));
		const float k = age < static_cast<int>(HOLD_MS) ? 1.f : 1.f - static_cast<float>(age - static_cast<int>(HOLD_MS)) / static_cast<float>(FADE_MS);
		if (k <= 0.f) { continue; }
		Vector3i a = b.src, z = b.dst;
		const auto s = found.find(b.srcId);
		if (s != found.end()) { a = s->second->pos + b.srcOff; }
		const auto t = found.find(b.dstId);
		if (t != found.end()) { z = t->second->pos + Vector3i(0, 0, b.dstHeight); }
		const glm::vec3 A = toRender(a), Z = toRender(z);
		// SupCom-Flimmern: der Strahl "atmet" leicht
		const float flick = 1.f + 0.12f * std::sin(static_cast<float>(graphicsTime) * 0.045f + static_cast<float>(b.t0 % 97));
		drawSegment(shape, A, Z, b.radius * 2.6f * flick * (0.6f + 0.4f * k), b.colour, static_cast<int>(120.f * k), viewMatrix);   // Schein
		drawSegment(shape, A, Z, b.radius * flick, pal_RGBA(255, 255, 255, 255), static_cast<int>(230.f * k), viewMatrix);         // heller Kern
		drawSegment(shape, A, Z, b.radius * 1.5f, b.colour, static_cast<int>(200.f * k), viewMatrix);
		// Licht an Muendung und Einschlag
		for (const Vector3i &at : { a, z })
		{
			LIGHT lt;
			lt.position = Vector3i(at.x, at.z + 20, at.y);
			lt.range = 380;
			lt.colour = b.colour;
			lt.intensity = 1.6f * k;
			lights.lights.push_back(lt);
		}
	}
}

void reset()
{
	s_beams.clear();
}
}
