// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 06.12.): Partikel der Hull-Forge-Effekte - siehe modfxparticles.h
#include "modfxparticles.h"
#include "modcompbody.h"
#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piematrix.h"
#include "lib/ivis_opengl/piepalette.h"
#include "effects.h"
#include "loop.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace modfxparticles
{
namespace
{
struct Particle
{
	glm::vec3 p;        ///< Welt: x, y (Karte), z (Hoehe) - Vorschau: x, y (Bildschirm), z unbenutzt
	glm::vec3 v;
	glm::vec3 col;
	float age = 0.f, life = 1.f, size = 2.f;   ///< size: Welt-Einheiten (Welt) bzw. Bildpunkte (Vorschau)
	unsigned char kind = MOTES;
};

constexpr size_t MAX_WORLD = 700;
constexpr size_t MAX_SCREEN = 300;

std::vector<Particle> s_world, s_screen;
std::minstd_rand s_rng(0x5eed5u);   // nur Anzeige - nie der Spiel-Zufall (Gleichlauf)
float s_dt = 0.f;
UDWORD s_last = 0;
float s_screenDt = 0.f;
UDWORD s_screenLast = 0;

float frand(float a, float b)
{
	return a + (b - a) * (static_cast<float>(s_rng() % 100000u) / 100000.f);
}

/// erwartete Anzahl in diesem Bild -> ganze Zahl (Rest per Zufall)
int countFor(float perSecond, float dt)
{
	const float n = std::max(perSecond * dt, 0.f);
	int k = static_cast<int>(n);
	if (frand(0.f, 1.f) < n - static_cast<float>(k)) { ++k; }
	return k;
}

glm::vec3 sparkColour(const glm::vec3 &c)
{
	return glm::mix(glm::vec3(1.f, 0.97f, 0.85f), c, 0.45f);
}

/// Deckkraft nach Alter: Glimmen blendet weich ein und aus, Funken verloeschen schnell
float alphaOf(const Particle &q)
{
	const float t = std::clamp(q.age / q.life, 0.f, 1.f);
	if (q.kind == SPARKS) { return (1.f - t) * (1.f - t); }
	const float in = std::min(t / 0.18f, 1.f);
	const float out = std::min((1.f - t) / 0.45f, 1.f);
	return in * out;
}

void step(std::vector<Particle> &ps, float dt, bool world)
{
	if (dt <= 0.f) { return; }
	const float grav = world ? 260.f : -260.f;   // Vorschau: Bildschirm-y waechst nach unten
	for (Particle &q : ps)
	{
		q.age += dt;
		if (q.kind == SPARKS)
		{
			if (world) { q.v.z -= grav * dt; } else { q.v.y -= grav * dt; }
			q.v *= std::max(0.f, 1.f - 1.8f * dt);
		}
		else
		{
			// Glimmen: sanftes Schlingern, steigt leicht beschleunigt
			const float wob = std::sin((q.age * 2.3f + q.size * 7.f)) * 6.f;
			if (world) { q.v.x += wob * dt; q.v.z += 6.f * dt; } else { q.v.x += wob * dt; q.v.y -= 6.f * dt; }
		}
		q.p += q.v * dt;
	}
	ps.erase(std::remove_if(ps.begin(), ps.end(), [](const Particle &q) { return q.age >= q.life; }), ps.end());
}

/// ein Teilchen als weicher Lichtpunkt: Lichthof in der Farbe, heller Kern
void dot(float x, float y, float r, const glm::vec3 &c, float a)
{
	if (a <= 0.01f || r <= 0.2f) { return; }
	auto ch = [](float v) { return static_cast<UBYTE>(std::clamp(v, 0.f, 1.f) * 255.f); };
	const float h = r * 2.8f;
	pie_DrawSoftRoundedBox(x - h, y - h, x + h, y + h, pal_RGBA(ch(c.r), ch(c.g), ch(c.b), ch(a * 0.32f)), h, h);
	const glm::vec3 core = glm::mix(c, glm::vec3(1.f), 0.55f);
	pie_DrawSoftRoundedBox(x - r, y - r, x + r, y + r, pal_RGBA(ch(core.r), ch(core.g), ch(core.b), ch(a)), r, std::max(0.8f, r * 0.6f));
}

/// Vorschau-Teilchen einmal je Bild weiterbewegen (Echtzeit: die Hull Forge laeuft auch im Hauptmenue)
void screenTick()
{
	const UDWORD now = realTime;
	if (now == s_screenLast) { return; }
	s_screenDt = (now > s_screenLast && s_screenLast != 0) ? std::min(static_cast<float>(now - s_screenLast) / 1000.f, 0.1f) : 0.f;
	s_screenLast = now;
	step(s_screen, s_screenDt, false);
}

void spawn(std::vector<Particle> &ps, size_t cap, const Particle &q)
{
	if (ps.size() >= cap) { return; }
	ps.push_back(q);
}
} // namespace

const char *kindName(int kind)
{
	switch (kind)
	{
	case MOTES: return "Motes";
	case SPARKS: return "Sparks";
	case SMOKE: return "Smoke";
	default: return "None";
	}
}

void beginFrame()
{
	const UDWORD now = graphicsTime;
	s_dt = (now > s_last && s_last != 0) ? std::min(static_cast<float>(now - s_last) / 1000.f, 0.1f) : 0.f;
	s_last = now;
	if (gamePaused()) { s_dt = 0.f; }
	step(s_world, s_dt, true);
}

void emitWorld(const modcompbody::Fx &fx, const Vector3i &pos, float radius)
{
	if (fx.particles <= NONE || s_dt <= 0.f) { return; }
	const float rate = std::clamp(fx.prate, 0.25f, 4.f);
	radius = std::clamp(radius, 6.f, 160.f);
	if (fx.particles == MOTES)
	{
		for (int n = countFor(7.f * rate, s_dt); n > 0; --n)
		{
			const float ang = frand(0.f, 6.2831853f), r = radius * 0.75f * std::sqrt(frand(0.f, 1.f));
			Particle q;
			q.kind = MOTES;
			q.p = glm::vec3(static_cast<float>(pos.x) + r * std::cos(ang), static_cast<float>(pos.y) + r * std::sin(ang), static_cast<float>(pos.z) + frand(-0.3f, 0.5f) * radius);
			q.v = glm::vec3(frand(-6.f, 6.f), frand(-6.f, 6.f), frand(16.f, 34.f));
			q.col = fx.color;
			q.life = frand(1.3f, 2.3f);
			q.size = frand(1.4f, 2.4f);
			spawn(s_world, MAX_WORLD, q);
		}
	}
	else if (fx.particles == SPARKS)
	{
		for (int b = countFor(2.5f * rate, s_dt); b > 0; --b)
		{
			const float ang = frand(0.f, 6.2831853f), r = radius * 0.7f * std::sqrt(frand(0.f, 1.f));
			const glm::vec3 at(static_cast<float>(pos.x) + r * std::cos(ang), static_cast<float>(pos.y) + r * std::sin(ang), static_cast<float>(pos.z) + frand(-0.2f, 0.4f) * radius);
			for (int n = static_cast<int>(frand(3.f, 7.f)); n > 0; --n)
			{
				const float a2 = frand(0.f, 6.2831853f), sp = frand(50.f, 130.f);
				Particle q;
				q.kind = SPARKS;
				q.p = at;
				q.v = glm::vec3(std::cos(a2) * sp, std::sin(a2) * sp, frand(40.f, 120.f));
				q.col = sparkColour(fx.color);
				q.life = frand(0.35f, 0.65f);
				q.size = frand(1.3f, 1.9f);
				spawn(s_world, MAX_WORLD, q);
			}
		}
	}
	else if (fx.particles == SMOKE)
	{
		for (int n = countFor(1.4f * rate, s_dt); n > 0; --n)
		{
			const float ang = frand(0.f, 6.2831853f), r = radius * 0.6f * std::sqrt(frand(0.f, 1.f));
			Vector3i p(static_cast<int>(static_cast<float>(pos.x) + r * std::cos(ang)), pos.z + static_cast<int>(radius * 0.3f),
			           static_cast<int>(static_cast<float>(pos.y) + r * std::sin(ang)));
			addEffect(&p, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING_SMALL, false, nullptr, 0, graphicsTime);
		}
	}
}

void drawWorld(const glm::mat4 &m)
{
	for (const Particle &q : s_world)
	{
		const Vector3i a(static_cast<int>(q.p.x), static_cast<int>(q.p.z), -static_cast<int>(q.p.y));
		const Vector3i b(static_cast<int>(q.p.x), static_cast<int>(q.p.z + q.size * 4.f), -static_cast<int>(q.p.y));
		Vector2i sa(0, 0), sb(0, 0);
		if (pie_RotateProjectWithPerspective(&a, m, &sa) <= 0 || pie_RotateProjectWithPerspective(&b, m, &sb) <= 0) { continue; }
		const float px = std::hypot(static_cast<float>(sb.x - sa.x), static_cast<float>(sb.y - sa.y)) / 4.f;   // Bildpunkte je Einheit*size
		const float r = std::clamp(px, q.kind == SPARKS ? 1.3f : 0.7f, 9.f);
		const float al = alphaOf(q);
		if (q.kind == SPARKS)
		{
			// kurzer Schweif: drei schwaecher werdende Punkte entlang der Flugbahn zurueck
			for (int k = 1; k <= 3; ++k)
			{
				const float back = 0.018f * static_cast<float>(k);
				const Vector3i t(static_cast<int>(q.p.x - q.v.x * back), static_cast<int>(q.p.z - q.v.z * back), -static_cast<int>(q.p.y - q.v.y * back));
				Vector2i st(0, 0);
				if (pie_RotateProjectWithPerspective(&t, m, &st) > 0) { dot(static_cast<float>(st.x), static_cast<float>(st.y), r * (1.f - 0.2f * static_cast<float>(k)), q.col, al * (0.7f - 0.18f * static_cast<float>(k))); }
			}
		}
		dot(static_cast<float>(sa.x), static_cast<float>(sa.y), r, q.col, al);
	}
}

void emitScreen(const modcompbody::Fx &fx, int x0, int y0, int x1, int y1, float pxPerUnit)
{
	screenTick();
	if (fx.particles <= NONE || fx.particles == SMOKE) { return; }   // Rauch nur im Spiel (WZ-Rauch braucht die Welt)
	const float rate = std::clamp(fx.prate, 0.25f, 4.f);
	const float w = static_cast<float>(std::max(x1 - x0, 2)), h = static_cast<float>(std::max(y1 - y0, 2));
	const float u = std::clamp(pxPerUnit, 0.3f, 8.f);
	if (fx.particles == MOTES)
	{
		for (int n = countFor(9.f * rate, s_screenDt); n > 0; --n)
		{
			Particle q;
			q.kind = MOTES;
			q.p = glm::vec3(static_cast<float>(x0) + frand(0.1f, 0.9f) * w, static_cast<float>(y0) + frand(0.2f, 0.9f) * h, 0.f);
			q.v = glm::vec3(frand(-6.f, 6.f) * u, -frand(16.f, 34.f) * u, 0.f);
			q.col = fx.color;
			q.life = frand(1.3f, 2.3f);
			q.size = frand(1.4f, 2.4f) * u;
			spawn(s_screen, MAX_SCREEN, q);
		}
	}
	else if (fx.particles == SPARKS)
	{
		for (int b = countFor(3.f * rate, s_screenDt); b > 0; --b)
		{
			const glm::vec3 at(static_cast<float>(x0) + frand(0.15f, 0.85f) * w, static_cast<float>(y0) + frand(0.2f, 0.8f) * h, 0.f);
			for (int n = static_cast<int>(frand(3.f, 7.f)); n > 0; --n)
			{
				const float a2 = frand(0.f, 6.2831853f), sp = frand(50.f, 130.f) * u;
				Particle q;
				q.kind = SPARKS;
				q.p = at;
				q.v = glm::vec3(std::cos(a2) * sp, std::sin(a2) * sp * 0.5f - frand(40.f, 120.f) * u, 0.f);
				q.col = sparkColour(fx.color);
				q.life = frand(0.35f, 0.65f);
				q.size = frand(1.3f, 1.9f) * u;
				spawn(s_screen, MAX_SCREEN, q);
			}
		}
	}
}

void drawScreen(int clipX0, int clipY0, int clipX1, int clipY1)
{
	screenTick();
	for (const Particle &q : s_screen)
	{
		if (q.p.x < static_cast<float>(clipX0) || q.p.x > static_cast<float>(clipX1) || q.p.y < static_cast<float>(clipY0) || q.p.y > static_cast<float>(clipY1)) { continue; }
		const float al = alphaOf(q);
		const float r = std::clamp(q.size, q.kind == SPARKS ? 1.3f : 0.7f, 9.f);
		if (q.kind == SPARKS)
		{
			for (int k = 1; k <= 3; ++k)
			{
				const float back = 0.018f * static_cast<float>(k);
				dot(q.p.x - q.v.x * back, q.p.y - q.v.y * back, r * (1.f - 0.2f * static_cast<float>(k)), q.col, al * (0.7f - 0.18f * static_cast<float>(k)));
			}
		}
		dot(q.p.x, q.p.y, r, q.col, al);
	}
}

void reset()
{
	s_world.clear();
	s_screen.clear();
	s_last = 0;
	s_screenLast = 0;
}
}
