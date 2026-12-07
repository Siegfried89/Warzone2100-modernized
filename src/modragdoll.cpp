// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Punkt 8 "Ragdoll Infanterie/Cyborgs"): umgeworfene und weggeschleuderte Koerper (siehe modragdoll.h)
#include "modragdoll.h"

#include "lib/framework/frame.h"
#include "lib/framework/fixedpoint.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/pieclip.h"

#include "component.h"
#include "droid.h"
#include "effects.h"
#include "game_world.h"
#include "map.h"
#include "projectiledef.h"
#include "stats.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>

namespace modragdoll
{

namespace
{

constexpr size_t MAX = 80;                 // gleichzeitig liegende Koerper (der aelteste macht Platz)
constexpr unsigned REST_MS = 25000;        // so lange bleibt der Koerper liegen
constexpr unsigned SINK_MS = 3000;         // dann versinkt er
constexpr float GRAVITY = 620.f;           // Weltmass je s^2 (wie die Truemmer-Effekte, nicht echte 9,8 m/s^2 - wirkt im RTS-Massstab richtig)
constexpr float HALF_PI = 1.5707963f;

enum Mode { TOPPLE, FLIGHT, SETTLE, REST };

struct Body
{
	const iIMDShape *body = nullptr, *legs = nullptr, *weapon = nullptr;
	glm::vec3 weaponAt = glm::vec3(0.f);
	UDWORD colour = 0;
	uint32_t born = 0, restSince = 0, last = 0;
	Mode mode = TOPPLE;
	glm::vec3 feet = glm::vec3(0.f);       // Welt (x, y, Hoehe) - beim Umkippen bleiben die Fuesse stehen
	glm::vec3 cm = glm::vec3(0.f);         // Schwerpunkt (Welt)
	glm::vec3 vel = glm::vec3(0.f);
	float yaw = 0.f;                       // Blickrichtung (Anzeige, um y)
	float fallDir = 0.f;                   // Fallrichtung im Koerper (0 = nach vorn)
	float tilt = 0.05f, tiltVel = 0.f;     // 0 = steht, pi/2 = liegt
	float spin = 0.f, spinVel = 0.f;       // Drehung um die eigene Laengsachse (Ueberschlag seitlich)
	float hip = 0.f;                       // Cyborg: Huefte (Beine knicken ein)
	float cmH = 10.f, halfThick = 3.f, hipY = 10.f;
	float settleFrom = 0.f, settleTo = HALF_PI;
	uint32_t settleStart = 0;
	bool dust = false;
};

struct Note { float dx, dy, strength; uint32_t time; };

std::vector<Body> s_bodies;
std::unordered_map<uint32_t, Note> s_notes;

float groundAt(float x, float y)
{
	const int mx = std::clamp(static_cast<int>(x), 0, world_coord(gameWorld.map.width) - 1);
	const int my = std::clamp(static_cast<int>(y), 0, world_coord(gameWorld.map.height) - 1);
	return static_cast<float>(map_Height(gameWorld.map, mx, my));
}

/// unterster Punkt des gekippten Koerpers unter dem Schwerpunkt
float lowest(const Body &b)
{
	return b.cmH * std::abs(std::cos(b.tilt)) + b.halfThick * std::abs(std::sin(b.tilt));
}

void puff(const glm::vec3 &w, int n)
{
	for (int k = 0; k < n; ++k)
	{
		Vector3i p(static_cast<int>(w.x) + (rand() % 13) - 6, static_cast<int>(w.z) + 2, static_cast<int>(w.y) + (rand() % 13) - 6);
		addEffect(&p, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING_SMALL, false, nullptr, 0, graphicsTime);
	}
}

void step(Body &b, float dt)
{
	const float fx = -std::sin(b.yaw + b.fallDir), fy = -std::cos(b.yaw + b.fallDir);   // Fallrichtung in der Welt (vorn = -z Anzeige)
	switch (b.mode)
	{
	case TOPPLE:
	{
		// umkippender Stab um die Fuesse: schneller werdend, bis er liegt
		b.tiltVel += 11.f * std::sin(std::max(b.tilt, 0.04f)) * dt;
		b.tilt += b.tiltVel * dt;
		b.feet.x += b.vel.x * dt; b.feet.y += b.vel.y * dt;
		b.vel *= std::max(0.f, 1.f - 3.f * dt);
		if (b.tilt >= HALF_PI)
		{
			b.tilt = HALF_PI;
			b.mode = SETTLE; b.settleFrom = b.tilt; b.settleTo = HALF_PI; b.settleStart = b.last;
			b.dust = true;
		}
		const float g = groundAt(b.feet.x, b.feet.y);
		b.cm = glm::vec3(b.feet.x + fx * b.cmH * std::sin(b.tilt), b.feet.y + fy * b.cmH * std::sin(b.tilt), g + lowest(b));
		b.hip += (0.25f - b.hip) * std::min(1.f, dt * 5.f);
		break;
	}
	case FLIGHT:
	{
		b.vel.z -= GRAVITY * dt;
		b.cm += b.vel * dt;
		b.tilt += b.tiltVel * dt;
		b.spin += b.spinVel * dt;
		b.hip += (std::clamp(-b.tiltVel * 0.12f, -1.1f, 1.1f) - b.hip) * std::min(1.f, dt * 6.f);
		const float g = groundAt(b.cm.x, b.cm.y);
		if (b.cm.z - lowest(b) <= g && b.vel.z < 0.f)
		{
			b.cm.z = g + lowest(b);
			b.vel.z = -b.vel.z * 0.32f;
			b.vel.x *= 0.55f; b.vel.y *= 0.55f;
			b.tiltVel *= 0.5f; b.spinVel *= 0.45f;
			b.dust = true;
			if (b.vel.z < 70.f)
			{
				// liegen bleiben: auf Bauch oder Ruecken, je nachdem was naeher liegt
				b.mode = SETTLE;
				b.settleFrom = b.tilt;
				b.settleTo = std::round((b.tilt - HALF_PI) / 3.1415927f) * 3.1415927f + HALF_PI;
				b.settleStart = b.last;
				b.vel.z = 0.f;
			}
		}
		break;
	}
	case SETTLE:
	{
		const float k = std::min(1.f, static_cast<float>(b.last - b.settleStart) / 280.f);
		const float e = k * k * (3.f - 2.f * k);
		b.tilt = b.settleFrom + (b.settleTo - b.settleFrom) * e;
		b.spin += b.spinVel * dt; b.spinVel *= std::max(0.f, 1.f - 6.f * dt);
		b.spin += (std::round(b.spin / 3.1415927f) * 3.1415927f - b.spin) * std::min(1.f, dt * 6.f);   // nicht auf der Kante liegen
		b.cm.x += b.vel.x * dt; b.cm.y += b.vel.y * dt;   // Ausrutschen
		b.vel *= std::max(0.f, 1.f - 5.f * dt);
		b.cm.z = groundAt(b.cm.x, b.cm.y) + lowest(b);
		b.hip += (0.35f - b.hip) * std::min(1.f, dt * 5.f);
		if (k >= 1.f && glm::length(glm::vec2(b.vel.x, b.vel.y)) < 6.f)
		{
			b.mode = REST;
			b.restSince = b.last;
		}
		break;
	}
	case REST:
		b.cm.z = groundAt(b.cm.x, b.cm.y) + lowest(b);
		if (b.last - b.restSince > REST_MS)
		{
			b.cm.z -= 7.f * std::min(1.f, static_cast<float>(b.last - b.restSince - REST_MS) / static_cast<float>(SINK_MS));
		}
		break;
	}
	if (b.dust)
	{
		b.dust = false;
		puff(b.cm, b.mode == SETTLE || b.mode == REST ? 2 : 1);
	}
}

glm::mat4 modelOf(const Body &b)
{
	// Anzeige: (x, Hoehe, -y); Kippen um die waagrechte Achse quer zur Fallrichtung (im Koerper), Drehen um die eigene Laengsachse
	const glm::vec3 c(b.cm.x, b.cm.z, -b.cm.y);
	const glm::vec3 axis(std::cos(b.fallDir), 0.f, -std::sin(b.fallDir));
	glm::mat4 m = glm::translate(glm::mat4(1.f), c);
	m = glm::rotate(m, b.yaw, glm::vec3(0.f, 1.f, 0.f));
	m = glm::rotate(m, -b.tilt, axis);
	m = glm::rotate(m, b.spin, glm::vec3(0.f, 1.f, 0.f));
	return glm::translate(m, glm::vec3(0.f, -b.cmH, 0.f));
}

} // namespace

void noteKill(const DROID *psDroid, unsigned damage, const PROJECTILE *psProjectile, int weaponSubClass, int weaponClass)
{
	if (psDroid == nullptr || !(psDroid->droidType == DROID_PERSON || psDroid->isCyborg())) { return; }
	float dx = 0.f, dy = 0.f;
	if (psProjectile != nullptr)
	{
		dx = static_cast<float>(psDroid->pos.x - psProjectile->pos.x);
		dy = static_cast<float>(psDroid->pos.y - psProjectile->pos.y);
		if (dx * dx + dy * dy < 16.f * 16.f)   // Volltreffer: in Flugrichtung des Geschosses
		{
			dx = static_cast<float>(psProjectile->dst.x - psProjectile->src.x);
			dy = static_cast<float>(psProjectile->dst.y - psProjectile->src.y);
		}
	}
	const float l = std::sqrt(dx * dx + dy * dy);
	if (l > 1e-3f) { dx /= l; dy /= l; }
	float strength = 0.15f;   // Gewehr/MG: umfallen
	switch (weaponSubClass)
	{
	case WSC_CANNON: case WSC_GAUSS: case WSC_ENERGY: strength = 0.55f; break;
	case WSC_ROCKET: case WSC_MISSILE: case WSC_SLOWROCKET: case WSC_SLOWMISSILE: strength = 0.85f; break;
	case WSC_MORTARS: case WSC_HOWITZERS: case WSC_BOMB: case WSC_LAS_SAT: strength = 1.f; break;
	default: break;
	}
	if (psProjectile == nullptr) { strength = std::min(strength, 0.3f); }
	strength = std::min(1.2f, strength * (0.8f + 0.4f * std::min(1.f, static_cast<float>(damage) / 200.f)));
	(void)weaponClass;
	if (s_notes.size() > 512) { s_notes.clear(); }
	s_notes[psDroid->id] = Note{dx, dy, strength, gameTime};
}

bool wants(const DROID *psDroid, int weaponClass)
{
	return psDroid != nullptr && (psDroid->droidType == DROID_PERSON || psDroid->isCyborg()) && weaponClass != WC_HEAT && !psDroid->isTransporter();
}

bool spawn(const DROID *psDroid, const Vector3f &moveVelocity)
{
	if (psDroid == nullptr || !(psDroid->droidType == DROID_PERSON || psDroid->isCyborg())) { return false; }
	const iIMDBaseShape *bodyBase = BODY_IMD(psDroid, psDroid->player);
	if (bodyBase == nullptr) { return false; }
	Body b;
	b.body = bodyBase->displayModel();
	if (b.body == nullptr) { return false; }
	if (psDroid->isCyborg())
	{
		const BODY_STATS &bs = asBodyStats[psDroid->asBits[COMP_BODY]];
		const size_t idx = static_cast<size_t>(psDroid->asBits[COMP_PROPULSION]) * NUM_PROP_SIDES + LEFT_PROP;
		if (idx < bs.ppIMDList.size() && bs.ppIMDList[idx] != nullptr) { b.legs = bs.ppIMDList[idx]->displayModel(); }
		if (psDroid->numWeaps > 0 && psDroid->asWeaps[0].nStat > 0 && WEAPON_IMD(psDroid, 0) != nullptr && !b.body->connectors.empty())
		{
			b.weapon = WEAPON_IMD(psDroid, 0)->displayModel();
			b.weaponAt = glm::vec3(b.body->connectors[0].xzy());
		}
	}
	const float top = static_cast<float>(std::max(b.body->max.y, b.legs ? b.legs->max.y : 0));
	b.cmH = std::max(6.f, top * 0.45f);
	b.halfThick = std::max(2.f, static_cast<float>(b.body->max.x - b.body->min.x) * 0.22f);
	b.hipY = b.legs ? static_cast<float>(b.legs->max.y) * 0.9f : b.cmH;
	b.colour = getPlayerColour(psDroid->player);
	b.born = b.last = graphicsTime;
	b.yaw = -static_cast<float>(psDroid->rot.direction) * (6.2831853f / 65536.f);
	b.feet = glm::vec3(static_cast<float>(psDroid->pos.x), static_cast<float>(psDroid->pos.y), static_cast<float>(psDroid->pos.z));
	b.cm = b.feet + glm::vec3(0.f, 0.f, b.cmH);

	Note n{0.f, 0.f, 0.15f, 0};
	auto it = s_notes.find(psDroid->id);
	if (it != s_notes.end()) { n = it->second; s_notes.erase(it); }
	if (n.dx == 0.f && n.dy == 0.f)
	{
		const float a = static_cast<float>(rand() % 6283) / 1000.f;
		n.dx = std::cos(a); n.dy = std::sin(a);
	}
	// Fallrichtung im Koerper: Weltrichtung des Stosses relativ zur Blickrichtung
	const float worldAng = std::atan2(-n.dx, -n.dy);   // passend zu fx/fy in step()
	b.fallDir = worldAng - b.yaw;
	const float jitter = static_cast<float>(rand() % 1000) / 1000.f;
	if (n.strength < 0.35f)
	{
		b.mode = TOPPLE;
		b.tilt = 0.06f + 0.05f * jitter;
		b.tiltVel = 0.8f + 0.6f * jitter;
		b.vel = glm::vec3(n.dx, n.dy, 0.f) * (25.f + 35.f * n.strength) + glm::vec3(moveVelocity.x, moveVelocity.z, 0.f) * 0.3f;
	}
	else
	{
		b.mode = FLIGHT;
		const float push = 120.f + 260.f * n.strength;
		b.vel = glm::vec3(n.dx * push, n.dy * push, 160.f + 330.f * n.strength * (0.7f + 0.6f * jitter));
		b.tiltVel = (5.f + 9.f * n.strength) * (jitter > 0.5f ? 1.f : 0.7f);
		b.spinVel = (jitter - 0.5f) * 8.f * n.strength;
		b.tilt = 0.2f;
	}
	if (s_bodies.size() >= MAX)
	{
		s_bodies.erase(std::min_element(s_bodies.begin(), s_bodies.end(), [](const Body &x, const Body &y) { return x.born < y.born; }));
	}
	s_bodies.push_back(b);
	return true;
}

void draw(const glm::mat4 &viewMatrix)
{
	if (s_bodies.empty()) { return; }
	const PIELIGHT brightness = pal_SetBrightness(200);
	for (size_t i = 0; i < s_bodies.size();)
	{
		Body &b = s_bodies[i];
		const uint32_t now = graphicsTime;
		if (now < b.last) { b.last = now; }   // Grafikzeit zurueckgesetzt (Laden)
		float dt = static_cast<float>(now - b.last) / 1000.f;
		b.last = now;
		// in kleinen Schritten (stabil auch bei Rucklern), Pause = keine Bewegung
		while (dt > 0.f && b.mode != REST)
		{
			const float h = std::min(dt, 1.f / 60.f);
			step(b, h);
			dt -= h;
		}
		if (b.mode == REST) { step(b, 0.f); }
		if (b.mode == REST && now - b.restSince > REST_MS + SINK_MS)
		{
			s_bodies[i] = s_bodies.back();
			s_bodies.pop_back();
			continue;
		}
		const glm::mat4 m = modelOf(b);
		pie_Draw3DShape(b.body, 0, b.colour, brightness, pie_SHADOW, 0, m, viewMatrix);
		if (b.weapon) { pie_Draw3DShape(b.weapon, 0, b.colour, brightness, pie_SHADOW, 0, glm::translate(m, b.weaponAt), viewMatrix); }
		if (b.legs)
		{
			const glm::mat4 lm = glm::translate(glm::rotate(glm::translate(m, glm::vec3(0.f, b.hipY, 0.f)), b.hip, glm::vec3(1.f, 0.f, 0.f)), glm::vec3(0.f, -b.hipY, 0.f));
			pie_Draw3DShape(b.legs, 0, b.colour, brightness, pie_SHADOW, 0, lm, viewMatrix);
		}
		++i;
	}
}

void reset()
{
	s_bodies.clear();
	s_notes.clear();
}

}
