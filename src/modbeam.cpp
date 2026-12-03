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
#include "droid.h"
#include "orderdef.h"

#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/glm.hpp>
#include <glm/gtx/transform.hpp>

namespace modbeam
{
namespace
{
constexpr unsigned HOLD_MS = 420;    // Strahl steht voll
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

// (Nutzer 03.12. 18:10 "In allen Farben erstellen. Gruen, rot, blau (staerkstes) usw.") - je Laser eine Farbe, der staerkste blau
PIELIGHT beamColour(const WEAPON_STATS *st, float &radius)
{
	const WzString &id = st->id;
	radius = 4.f;
	if (id.contains("HeavyLaser")) { radius = 6.5f; return pal_RGBA(70, 140, 255, 255); }           // schwerer Laser: blau, dick (staerkster)
	if (id.contains("PULSE") || id.contains("PulseLsr")) { radius = 4.5f; return pal_RGBA(60, 255, 90, 255); }   // Pulslaser gruen
	if (id.contains("AAGunLaser")) { radius = 3.5f; return pal_RGBA(70, 240, 255, 255); }           // Flak-Laser tuerkis
	if (id.contains("Collective")) { return pal_RGBA(220, 70, 255, 255); }                          // Kollektiv violett
	if (id.contains("AMS")) { radius = 3.f; return pal_RGBA(255, 220, 60, 255); }                   // Raketenabwehr gelb
	return pal_RGBA(255, 50, 40, 255);                                                               // Blitzlicht / Strahl rot
}

/// Zufall nur fuer die Anzeige (Funkeln): Wert 0..1 aus Zahlen
float twinkle(uint32_t a, uint32_t b)
{
	uint32_t h = a * 2654435761u ^ (b + 0x9E3779B9u + (a << 6) + (a >> 2));
	h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
	return static_cast<float>(h & 0xFFFFFF) / 16777216.f;
}

const iIMDShape *s_spark = nullptr;

const iIMDShape *beamShape()
{
	static const iIMDShape *shape = nullptr;
	static unsigned gen = 0;
	if (modelCacheStale(gen))
	{
		// (03.12.) eigene weisse Strahl-Vorlage (beamfx.py); aeltere Pakete: der Satelliten-Strahl
		const iIMDBaseShape *b = modelGet("modbeamx.pie");
		if (b == nullptr) { b = modelGet("modlaserbeam.pie"); }
		shape = b != nullptr ? b->displayModel() : nullptr;
		const iIMDBaseShape *sp = modelGet("modbeamspark.pie");
		s_spark = sp != nullptr ? sp->displayModel() : nullptr;
	}
	return shape;
}

void drawSpark(const glm::vec3 &c, float size, PIELIGHT colour, int alpha, const glm::mat4 &viewMatrix)
{
	if (s_spark == nullptr || alpha <= 0) { return; }
	pie_Draw3DShape(s_spark, 0, 0, colour, pie_ADDITIVE, alpha, glm::translate(c) * glm::scale(glm::vec3(size)), viewMatrix, 0.f, true);
}

// Zeichenkoordinaten (x, Hoehe, -y)
glm::vec3 toRender(const Vector3i &p) { return glm::vec3(static_cast<float>(p.x), static_cast<float>(p.z), -static_cast<float>(p.y)); }

void drawSegment(const iIMDShape *shape, const glm::vec3 &a, const glm::vec3 &b, float radius, PIELIGHT colour, int alpha, const glm::mat4 &viewMatrix,
                 int flag = pie_ADDITIVE);

PIELIGHT mixWhite(PIELIGHT c, float w)
{
	return pal_RGBA(static_cast<uint8_t>(c.byte.r + (255 - c.byte.r) * w), static_cast<uint8_t>(c.byte.g + (255 - c.byte.g) * w),
	                static_cast<uint8_t>(c.byte.b + (255 - c.byte.b) * w), 255);
}

/// (Nutzer 03.12. 18:10, Bild MechWarrior-5-Strahl: "so flimmerig") - flimmernder Strahl: flackernder heller Kern, farbiger Schein,
/// viele winzige funkelnde Punkte entlang des Strahls (jedes Bild neu verteilt) und ein Funkenball an der Muendung. key: fester Wert je Strahl.
void drawFlickerBeam(const iIMDShape *shape, const glm::vec3 &A, const glm::vec3 &Z, float radius, PIELIGHT colour, float k, uint32_t key,
                     const glm::mat4 &viewMatrix, bool muzzleBall)
{
	const glm::vec3 d = Z - A;
	const float len = glm::length(d);
	if (len < 1.f) { return; }
	const glm::vec3 dir = d / len;
	const glm::vec3 ref = std::fabs(dir.y) < 0.95f ? glm::vec3(0.f, 1.f, 0.f) : glm::vec3(1.f, 0.f, 0.f);
	const glm::vec3 s1 = glm::normalize(glm::cross(ref, dir)), s2 = glm::cross(dir, s1);
	const uint32_t frame = graphicsTime / 35;   // etwa 30 neue Funkel-Lagen je Sekunde
	const float fl = 0.75f + 0.5f * twinkle(key, frame);   // ganzer Strahl flackert
	drawSegment(shape, A, Z, radius * 3.4f * (0.85f + 0.3f * fl), colour, static_cast<int>(115.f * k * fl), viewMatrix);        // weiter Schein
	// Farbstrahl deckend gemischt (auf hellem Boden bleibt die Farbe sichtbar - additiv allein wird dort nur weiss)
	drawSegment(shape, A, Z, radius * 1.25f, colour, static_cast<int>(150.f * k * fl), viewMatrix, pie_TRANSLUCENT);
	drawSegment(shape, A, Z, radius * 1.6f, colour, static_cast<int>(200.f * k * fl), viewMatrix);
	drawSegment(shape, A, Z, radius * 0.55f, mixWhite(colour, 0.85f), static_cast<int>(255.f * k), viewMatrix);                 // heller Kern
	// Funkeln entlang des Strahls
	const int n = std::clamp(static_cast<int>(len / 9.f), 6, 160);
	for (int i = 0; i < n; ++i)
	{
		const float t = twinkle(key + static_cast<uint32_t>(i) * 7919u, frame);
		const float r = radius * (0.6f + 2.4f * twinkle(key ^ static_cast<uint32_t>(i), frame + 1000u));
		const float ang = 6.2831853f * twinkle(static_cast<uint32_t>(i) * 31u + key, frame + 2000u);
		const glm::vec3 c = A + d * t + (s1 * std::cos(ang) + s2 * std::sin(ang)) * r;
		const float b = twinkle(static_cast<uint32_t>(i) + key * 13u, frame + 3000u);
		if (b < 0.25f) { continue; }   // nicht jeder Punkt leuchtet in jedem Bild
		if (s_spark != nullptr) { drawSpark(c, 2.f + 3.5f * b, mixWhite(colour, 0.3f + 0.7f * b), static_cast<int>(255.f * k * b), viewMatrix); continue; }
		const glm::vec3 jit = (s1 * (twinkle(i, frame + 4000u) - 0.5f) + s2 * (twinkle(i, frame + 5000u) - 0.5f) + dir * (twinkle(i, frame + 6000u) - 0.5f)) * 7.f;
		drawSegment(shape, c - jit * 0.5f, c + jit * 0.5f + dir * 2.f, 1.3f + 1.6f * b, mixWhite(colour, 0.4f + 0.6f * b), static_cast<int>(255.f * k * b), viewMatrix);
	}
	if (!muzzleBall) { return; }
	// Funkenball an der Muendung (wie die leuchtenden Kugeln mit Funkenkranz im Bild)
	drawSpark(A, radius * 4.f * fl, mixWhite(colour, 0.5f), static_cast<int>(230.f * k), viewMatrix);
	drawSpark(A, radius * 7.f, colour, static_cast<int>(110.f * k * fl), viewMatrix);
	for (int i = 0; i < 18; ++i)
	{
		const float a1 = 6.2831853f * twinkle(key + 101u * i, frame + 7000u), a2 = 3.1415927f * (twinkle(key + 37u * i, frame + 8000u) - 0.5f);
		const glm::vec3 o = (s1 * std::cos(a1) * std::cos(a2) + s2 * std::sin(a1) * std::cos(a2) + dir * std::sin(a2)) * (radius * (3.f + 4.f * twinkle(i, frame + 9000u)));
		if (s_spark != nullptr) { drawSpark(A + o, 1.6f + 1.6f * twinkle(i, frame + 9700u), mixWhite(colour, 0.6f), static_cast<int>(240.f * k * twinkle(i, frame + 9500u)), viewMatrix); }
		else { drawSegment(shape, A + o, A + o * 1.15f, 1.f, mixWhite(colour, 0.6f), static_cast<int>(230.f * k * twinkle(i, frame + 9500u)), viewMatrix); }
	}
}

void drawSegment(const iIMDShape *shape, const glm::vec3 &a, const glm::vec3 &b, float radius, PIELIGHT colour, int alpha, const glm::mat4 &viewMatrix,
                 int flag)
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
	pie_Draw3DShape(shape, 0, 0, colour, flag, alpha, basis * glm::scale(glm::vec3(radius, len, radius)), viewMatrix, 0.f, true);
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

void drawDesignators(const glm::mat4 &viewMatrix);

void draw(const glm::mat4 &viewMatrix)
{
	drawDesignators(viewMatrix);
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
		drawFlickerBeam(shape, A, Z, b.radius, b.colour, k, b.t0 * 31u + b.srcId, viewMatrix, true);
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

void drawDesignators(const glm::mat4 &viewMatrix)
{
	// (Nutzer 03.12. 18:10 "der Commander soll so einen Ziellaser bekommen, der so flimmerig aussieht") - Kommandanten zeigen ihr Ziel
	// mit einem duennen flimmernden gruenen Ziellaser (nur Anzeige)
	const iIMDShape *shape = beamShape();
	if (shape == nullptr) { return; }
	const modlayer::Layer view = modlayer::current();
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (const DROID *d : gameWorld.objects.droids[p])
		{
			if (d->died || d->droidType != DROID_COMMAND || !d->visibleForLocalDisplay() || modlayer::layerOf(d) != view) { continue; }
			const BASE_OBJECT *t = d->psActionTarget[0];
			if (t == nullptr && (d->order.type == DORDER_ATTACK || d->order.type == DORDER_ATTACKTARGET)) { t = d->order.psObj; }
			if (t == nullptr || t->died || modlayer::layerOf(t) != view) { continue; }
			const Vector3i a = d->pos + Vector3i(0, 0, 34), z = t->pos + Vector3i(0, 0, 20);
			drawFlickerBeam(shape, toRender(a), toRender(z), 1.2f, pal_RGBA(70, 255, 80, 255), 0.85f, d->id * 7u, viewMatrix, false);
			LIGHT lt;
			lt.position = Vector3i(z.x, z.z + 10, z.y);
			lt.range = 160;
			lt.colour = pal_RGBA(70, 255, 80, 255);
			lt.intensity = 1.4f;
			getCurrentLightingData().lights.push_back(lt);
		}
	}
}

void reset()
{
	s_beams.clear();
}
}
