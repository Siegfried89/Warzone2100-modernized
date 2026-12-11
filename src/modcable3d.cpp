// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (06.12.): Stromkabel als 3D-Modelle mit Seilphysik - siehe modcable3d.h
#include "modcable3d.h"
#include "modarmorhit.h"
#include "modbeam.h"
#include "modlayer.h"

#include "lib/framework/frame.h"
#include "lib/framework/trig.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/sound/audio.h"
#include "droid.h"
#include "game_world.h"
#include "map.h"
#include "multiplay.h"
#include "objmem.h"
#include "terrain.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

bool quickClipXYToMaximumTilesFromCurrentPosition(SDWORD x, SDWORD y);   // display3d.cpp

namespace modcable3d
{
namespace
{
constexpr float SEG = 5.f;            // Laenge eines Wellrohr-Segments im Modell (modcableseg.pie, Achse +z, 3 Rippen)
constexpr float RAD = 1.8f;           // Kabelradius im Modell
constexpr float PLUG_LEN = 2.6f;      // Metallring am Ende: Kabeleinlauf z=0 .. Stirnseite z=2,6 (modcableplug.pie)
constexpr float RING_RAD = 2.6f;      // Aussenradius des Rings (liegt am Boden etwas hoeher als das Kabel)
constexpr float PLUG_DEPTH = 0.3f;    // so weit sitzt die Stirnseite im Ruecken
constexpr float BACK_H = 19.f;        // Buchse: Hoehe ueber dem Boden (Ruecken unter der Waffe)
constexpr float BACK_OFF = 5.f;       // Buchse: hinter der Koerpermitte
constexpr float BEHIND = 16.f;        // Kabelende liegt so weit hinter dem Cyborg am Boden
constexpr float BOX_OUT = 9.f;        // Kabelausgang am Kasten: Abstand zur Mitte (Seite zum Cyborg)
constexpr float GRAVITY = 420.f;      // Welteinheiten / s^2 (etwa doppelte Erdbeschleunigung - wirkt im Massstab richtig)
// (Nutzer 10.12. 22:26 "animation etwas traeger und schwerfaelliger/massiger ... Traktorstrahl (vom supreme commander starlifter) mit dem
// sich das Rohr an den Ruecken saugt"): das Ende wird langsam vom Strahl angehoben und herangesaugt, schweres Anklappen und Einrasten
constexpr float LIFT_S = 1.55f;       // das Ende hebt sich und wird an den Ruecken gesaugt
constexpr float INSERT_S = 0.42f;     // Anklappen (Servo)
constexpr float CLICK_S = 0.75f;      // Einrasten: schweres Rueckfedern
constexpr float FLASH_S = 0.32f;      // Entladungsblitz beim Anschliessen
constexpr float DROP_S = 0.55f;       // abgesprungen: faellt und bleibt kurz liegen, dann zieht der Kasten ihn ein
constexpr float REEL_SPEED = 260.f;   // Einziehen: Welteinheiten / s
constexpr int MAX_NODES = 220;

enum class St { Lay, Lift, Insert, Click, Connected, Release };

struct Rope
{
	std::vector<glm::vec3> p, q;   // Welt (x, y, Hoehe): jetzige und vorige Lage
	std::vector<float> ground;     // Bodenhoehe unter dem Knoten (je Schritt einmal)
	float rest = SEG;              // Sollabstand der Knoten
	size_t pinned = 0;             // Knoten 0..pinned haengen im Kasten (Einziehen)
};

struct CybLink
{
	uint32_t droid = 0;
	unsigned player = 0;
	int layer = 0;
	glm::vec3 boxPos {0.f};
	St st = St::Lay;
	float t = 0.f;                 // Sekunden im Zustand
	unsigned seen = 0;             // Bildnummer der letzten Meldung
	unsigned lastWant = 0;         // graphicsTime der letzten Meldung (kurze Luecken loesen nicht)
	glm::vec2 anchor {0.f};        // dort stand der Cyborg beim Auslegen
	Rope rope;
	std::vector<glm::vec3> lay;    // Lage am Boden (geschlaengelt vom Kasten bis hinter den Cyborg)
	std::vector<float> layDist;    // Weglaenge bis zum Knoten
	float layS = 0.5f;
	glm::vec3 tail {0.f}, dir {1.f, 0.f, 0.f};   // Ring: Kabeleinlauf und Richtung zur Stirnseite
	glm::vec3 liftFrom {0.f}, liftDir {1.f, 0.f, 0.f};
	bool led = false;              // eingerastet: Leuchtring pulsiert
	float beam = 0.f;              // Staerke des Haltestrahls beim Anheben 0..1
	float flash = 0.f;             // Entladungsblitz beim Einrasten (Sekunden seit dem Kontakt, < 0 = keiner)
	bool flashOn = false;
	float reel = 0.f;              // eingezogene Weglaenge
};

struct GroundLink
{
	unsigned seen = 0;
	int layer = 0;
	glm::vec3 a {0.f}, b {0.f};
	std::vector<glm::vec3> pts;
};

std::unordered_map<uint32_t, CybLink> s_cyb;
std::unordered_map<uint64_t, GroundLink> s_ground;
unsigned s_frame = 1;
unsigned s_lastGraphicsTime = 0;
unsigned s_modelGen = 0;
const iIMDShape *s_seg = nullptr, *s_plug = nullptr, *s_glow = nullptr;
int s_sndBeam = -2, s_sndClamp = -2, s_sndRelease = -2, s_sndServo = -2;

/// eigene Klaenge (data/base/audio/mod, audio.wrf): Traktorstrahl, Anklappen mit Funken, Auswerfen
void play(int &id, const char *file, const glm::vec3 &w)
{
	if (id == -2) { id = audio_GetTrackID(file); }
	if (id >= 0) { audio_PlayStaticTrack(static_cast<int>(w.x), static_cast<int>(w.y), id); }
}

float groundAt(float x, float y)
{
	const int ix = std::clamp(static_cast<int>(x), 0, world_coord(gameWorld.map.width) - 1);
	const int iy = std::clamp(static_cast<int>(y), 0, world_coord(gameWorld.map.height) - 1);
	const int z = map_Height(gameWorld.map, ix, iy);
	return static_cast<float>(z) + getTerrainVisualObjectHeightDelta(gameWorld.map, ix, iy, z);
}

glm::vec3 toDisplay(const glm::vec3 &w) { return glm::vec3(w.x, w.z, -w.y); }

float smooth01(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }

/// Modellmatrix: Modellachse +z zeigt von a in Richtung dirW (Welt), Laengsstreckung stretch
glm::mat4 alongAxis(const glm::vec3 &aW, const glm::vec3 &dirW, float stretch)
{
	const glm::vec3 f = glm::normalize(toDisplay(dirW) - toDisplay(glm::vec3(0.f)));
	const glm::vec3 up0 = std::abs(f.y) > 0.95f ? glm::vec3(1.f, 0.f, 0.f) : glm::vec3(0.f, 1.f, 0.f);
	const glm::vec3 s = glm::normalize(glm::cross(up0, f));
	const glm::vec3 u = glm::cross(f, s);
	glm::mat4 m(1.f);
	m[0] = glm::vec4(s, 0.f);
	m[1] = glm::vec4(u, 0.f);
	m[2] = glm::vec4(f * stretch, 0.f);
	m[3] = glm::vec4(toDisplay(aW), 1.f);
	return m;
}

bool loadModels()
{
	if (modelCacheStale(s_modelGen))
	{
		auto get = [](const char *n) -> const iIMDShape * { iIMDBaseShape *b = modelGet(WzString::fromUtf8(n)); return b ? b->displayModel() : nullptr; };
		s_seg = get("modcableseg.pie");
		s_plug = get("modcableplug.pie");
		s_glow = get("modcableglow.pie");
	}
	return s_seg != nullptr && s_plug != nullptr;
}

/// Buchse am Ruecken und Einsteckrichtung (nach vorn und leicht nach unten - der Stecker kommt schraeg von hinten oben)
void socketOf(const DROID *d, glm::vec3 &socket, glm::vec3 &dir)
{
	const float a = static_cast<float>(d->rot.direction) * (2.f * static_cast<float>(M_PI) / 65536.f);
	const glm::vec2 fwd(std::sin(a), std::cos(a));
	socket = glm::vec3(static_cast<float>(d->pos.x) - fwd.x * BACK_OFF, static_cast<float>(d->pos.y) - fwd.y * BACK_OFF, static_cast<float>(d->pos.z) + BACK_H);
	dir = glm::normalize(glm::vec3(fwd.x, fwd.y, -0.35f));
}

/// Kabelausgang unten am Kasten, auf der Seite zum Ziel
glm::vec3 boxExit(const glm::vec3 &box, const glm::vec3 &towards)
{
	glm::vec2 d(towards.x - box.x, towards.y - box.y);
	const float l = glm::length(d);
	d = l > 0.01f ? d / l : glm::vec2(1.f, 0.f);
	const float x = box.x + d.x * BOX_OUT, y = box.y + d.y * BOX_OUT;
	return glm::vec3(x, y, groundAt(x, y) + RAD + 0.4f);
}

/// geschlaengelter Verlauf am Boden von a nach b (Saat = feste Form), Knoten im Abstand SEG
void snake(std::vector<glm::vec3> &out, const glm::vec2 &a, const glm::vec2 &b, unsigned seed, float lift)
{
	out.clear();
	const glm::vec2 d = b - a;
	const float len = glm::length(d);
	if (len < 1.f) { out.push_back(glm::vec3(a, groundAt(a.x, a.y) + lift)); out.push_back(glm::vec3(b, groundAt(b.x, b.y) + lift)); return; }
	const glm::vec2 side(-d.y / len, d.x / len);
	const float slack = std::min(len * 0.22f, 52.f);
	const float o1 = (static_cast<float>(seed % 1000u) / 500.f - 1.f) * slack;
	const float o2 = (static_cast<float>((seed / 1000u) % 1000u) / 500.f - 1.f) * slack;
	const float o3 = (static_cast<float>((seed / 7u) % 1000u) / 500.f - 1.f) * slack * 0.4f;
	auto at = [&](float t) {
		// zwei Bogen gegeneinander + eine kleine Welle: schlaengelt wie ein hingeworfener Schlauch, Enden laufen gerade aus
		const float bend = o1 * std::sin(t * static_cast<float>(M_PI)) + o2 * std::sin(t * 2.f * static_cast<float>(M_PI)) * 0.6f
		                 + o3 * std::sin(t * 5.f * static_cast<float>(M_PI)) * std::sin(t * static_cast<float>(M_PI));
		return a + d * t + side * bend;
	};
	const int steps = std::clamp(static_cast<int>(len / 1.5f), 16, 4000);
	glm::vec2 prev = at(0.f);
	out.push_back(glm::vec3(prev, groundAt(prev.x, prev.y) + lift));
	float acc = 0.f;
	for (int i = 1; i <= steps; i++)
	{
		const glm::vec2 q = at(static_cast<float>(i) / static_cast<float>(steps));
		acc += glm::length(q - prev);
		prev = q;
		if (acc >= SEG || i == steps)
		{
			out.push_back(glm::vec3(q, groundAt(q.x, q.y) + lift));
			acc = 0.f;
		}
		if (out.size() >= static_cast<size_t>(MAX_NODES)) { break; }
	}
}

glm::vec3 bezier(const glm::vec3 &a, const glm::vec3 &b, const glm::vec3 &c, const glm::vec3 &d, float t)
{
	const float u = 1.f - t;
	return a * (u * u * u) + b * (3.f * u * u * t) + c * (3.f * u * t * t) + d * (t * t * t);
}

/// Verlet-Seil: Knoten 0 haengt am Kasten, der letzte am Stecker (pinEnd) oder frei
void simulate(Rope &r, const glm::vec3 &start, const glm::vec3 *end, float dt)
{
	const size_t n = r.p.size();
	if (n < 2) { return; }
	for (size_t i = 0; i < n; i++) { r.ground[i] = groundAt(r.p[i].x, r.p[i].y) + RAD; }
	const glm::vec3 g(0.f, 0.f, -GRAVITY * dt * dt);
	for (size_t i = r.pinned + 1; i < n; i++)
	{
		if (i == n - 1 && end != nullptr) { continue; }
		const glm::vec3 v = (r.p[i] - r.q[i]) * 0.985f;
		r.q[i] = r.p[i];
		r.p[i] += v + g;
	}
	for (size_t i = 0; i <= std::min(r.pinned, n - 1); i++) { r.p[i] = r.q[i] = start; }
	if (end != nullptr) { r.p[n - 1] = r.q[n - 1] = *end; }
	for (int it = 0; it < 24; it++)
	{
		for (size_t i = 0; i + 1 < n; i++)
		{
			const glm::vec3 d = r.p[i + 1] - r.p[i];
			const float l = glm::length(d);
			if (l <= r.rest || l < 1e-4f) { continue; }   // nur Zug - ein Seil laesst sich stauchen
			const bool pa = i <= r.pinned, pb = (i + 1 == n - 1) && end != nullptr;
			if (i + 1 <= r.pinned) { continue; }
			if (pa && pb) { continue; }
			const glm::vec3 corr = d * ((l - r.rest) / l);
			if (pa) { r.p[i + 1] -= corr; }
			else if (pb) { r.p[i] += corr; }
			else { r.p[i] += corr * 0.5f; r.p[i + 1] -= corr * 0.5f; }
		}
		for (size_t i = r.pinned + 1; i < n; i++)
		{
			if (r.p[i].z < r.ground[i]) { r.p[i].z = r.ground[i]; }
		}
	}
	// Reibung am Boden: liegende Stuecke bleiben liegen
	for (size_t i = 1; i < n; i++)
	{
		if (r.p[i].z <= r.ground[i] + 0.4f)
		{
			r.q[i].x = r.q[i].x + (r.p[i].x - r.q[i].x) * 0.6f;
			r.q[i].y = r.q[i].y + (r.p[i].y - r.q[i].y) * 0.6f;
		}
	}
}

void drawRope(const std::vector<glm::vec3> &pts, const glm::mat4 &viewMatrix, PIELIGHT colour)
{
	for (size_t i = 0; i + 1 < pts.size(); i++)
	{
		const glm::vec3 d = pts[i + 1] - pts[i];
		const float l = glm::length(d);
		if (l < 0.05f) { continue; }
		const glm::vec3 f = d / l;
		// leicht ueberlappend (0,5 auf jeder Seite), damit sich an Knicken keine Spalte oeffnen; Stoss liegt in der Rille
		const glm::mat4 m = alongAxis(pts[i] - f * 0.25f, f, (l + 0.5f) / SEG);
		pie_Draw3DShape(s_seg, 0, 0, colour, pie_SHADOW, 0, m, viewMatrix);   // (Nutzer 07.12. 00:04 "alles, auch noch so Kleine, soll einen Schatten werfen")
	}
}

bool visibleSpot(const glm::vec3 &w)
{
	return quickClipXYToMaximumTilesFromCurrentPosition(static_cast<int>(w.x), static_cast<int>(w.y));
}

/// Punkt und Richtung auf der Bodenlage nach Weglaenge
void layAt(const CybLink &c, float dist, glm::vec3 &pos, glm::vec3 &dir)
{
	const size_t n = c.lay.size();
	size_t i = 1;
	while (i < n - 1 && c.layDist[i] < dist) { i++; }
	const float seg = std::max(1e-3f, c.layDist[i] - c.layDist[i - 1]);
	const float k = std::clamp((dist - c.layDist[i - 1]) / seg, 0.f, 1.f);
	pos = c.lay[i - 1] + (c.lay[i] - c.lay[i - 1]) * k;
	const glm::vec3 d = c.lay[i] - c.lay[i - 1];
	dir = glm::length(d) > 1e-3f ? glm::normalize(d) : glm::vec3(1.f, 0.f, 0.f);
}

void stepCyb(CybLink &c, float dt)
{
	const DROID *d = IdToDroid(gameWorld.objects, c.droid, c.player);
	// gewollt, solange gemeldet (kurze Luecken von bis zu 0,7 s ueberbrueckt) und der Cyborg nicht losgegangen ist
	const bool moved = d != nullptr && glm::length(glm::vec2(static_cast<float>(d->pos.x), static_cast<float>(d->pos.y)) - c.anchor) > 24.f;
	const bool wanted = d != nullptr && !d->died && !moved && (c.seen == s_frame || graphicsTime - c.lastWant <= 700);
	Rope &r = c.rope;
	const glm::vec3 start = c.lay.front();
	if (!wanted && c.st != St::Release)
	{
		const bool attached = c.st == St::Click || c.st == St::Connected;
		const bool lying = c.st == St::Lay;
		c.st = St::Release;
		c.t = lying ? DROP_S : 0.f;   // lag noch am Boden: gleich einziehen
		c.led = false;
		r.q = r.p;
		if (attached || c.st == St::Lift)
		{
			// Abspringen: der Ring springt nach hinten oben vom Ruecken ab (das Seilende wird frei)
			r.q.back() = r.p.back() - (-c.dir * 70.f + glm::vec3(0.f, 0.f, 55.f)) * dt;
		}
		if (attached) { play(s_sndRelease, "modcable_release.ogg", c.tail + c.dir * PLUG_LEN); }
	}
	c.t += dt;
	if (c.flashOn) { c.flash += dt; if (c.flash > FLASH_S) { c.flashOn = false; } }
	glm::vec3 socket(0.f), sdir(1.f, 0.f, 0.f);
	if (d != nullptr) { socketOf(d, socket, sdir); }
	const glm::vec3 attachTail = socket - sdir * (PLUG_LEN - PLUG_DEPTH);
	const glm::vec3 approach = attachTail - sdir * 4.f + glm::vec3(0.f, 0.f, 2.f);
	switch (c.st)
	{
	case St::Lay:
	{
		// der Schlauch schlaengelt sich aus dem Kasten bis hinter den Cyborg und bleibt liegen
		const float total = c.layDist.back();
		const float front = total * smooth01(c.t / c.layS);
		glm::vec3 fp(0.f), fd(1.f, 0.f, 0.f);
		layAt(c, front, fp, fd);
		for (size_t i = 0; i < c.lay.size(); i++) { r.p[i] = r.q[i] = c.layDist[i] <= front ? c.lay[i] : fp; }
		c.tail = fp + glm::vec3(0.f, 0.f, RING_RAD - RAD);
		r.p.back() = r.q.back() = c.tail;
		c.dir = fd;
		if (c.t >= c.layS + 0.12f)
		{
			c.st = St::Lift;
			c.t = 0.f;
			c.liftFrom = c.tail;
			c.liftDir = c.dir;
			play(s_sndBeam, "modcable_beam.ogg", c.tail);
		}
		break;
	}
	case St::Lift:
	{
		// nur das Ende hebt sich, schwenkt herum und fliegt an den Ruecken (vom Haltestrahl gezogen)
		const float k = std::clamp(c.t / LIFT_S, 0.f, 1.f);
		// schwer: erst zaeh vom Boden losreissen (langsamer Anlauf), dann gleichmaessig gesaugt, kurz vor dem Ruecken abgebremst
		const float e = smooth01(smooth01(k));
		const glm::vec3 c1 = c.liftFrom + glm::vec3(0.f, 0.f, 16.f) + c.liftDir * 3.f;
		const glm::vec3 c2 = approach - sdir * 11.f + glm::vec3(0.f, 0.f, 6.f);
		c.tail = bezier(c.liftFrom, c1, c2, approach, e);
		// das schwere Ende pendelt im Strahl leicht nach
		const float sway = std::sin(k * 3.f * static_cast<float>(M_PI)) * (1.f - k) * 1.6f;
		c.tail += glm::vec3(-sdir.y, sdir.x, 0.f) * sway + glm::vec3(0.f, 0.f, -std::sin(k * static_cast<float>(M_PI)) * 1.2f);
		const float turn = smooth01(k * 1.15f);
		c.dir = glm::normalize(c.liftDir * (1.f - turn) + sdir * turn + glm::vec3(0.f, 0.f, 0.5f * std::sin(k * static_cast<float>(M_PI))));
		c.beam = smooth01(k / 0.18f);
		if (k >= 1.f) { c.st = St::Insert; c.t = 0.f; play(s_sndServo, "modcable_servo.ogg", c.tail); }
		break;
	}
	case St::Insert:
	{
		const float k = std::clamp(c.t / INSERT_S, 0.f, 1.f);
		c.tail = approach + (attachTail - approach) * (k * k * k);
		c.dir = glm::normalize(c.dir + (sdir - c.dir) * std::min(1.f, 0.5f + k));
		c.beam = 1.f;
		if (k >= 1.f)
		{
			c.st = St::Click;
			c.t = 0.f;
			c.led = true;
			c.dir = sdir;
			// Kontakt: kurzes Funken und der Klang des Anklappens
			modarmorhit::sparks(Vector3i(static_cast<int>(socket.x), static_cast<int>(socket.z), static_cast<int>(socket.y)), 26, 190.f);
			play(s_sndClamp, "modcable_clamp.ogg", socket);
			c.flash = 0.f;   // Entladungsblitz
			c.flashOn = true;
		}
		break;
	}
	case St::Click:
	{
		// eingerastet: ein Stueck zu tief, dann gedaempft zurueckfedern; der Strahl erlischt
		const float off = 1.7f * std::exp(-c.t / 0.17f) * std::cos(c.t * 2.f * static_cast<float>(M_PI) / 0.3f);
		c.dir = sdir;
		c.tail = attachTail + sdir * off;
		c.beam = std::max(0.f, 1.f - c.t / 0.4f);
		if (c.t >= CLICK_S) { c.st = St::Connected; c.t = 0.f; c.beam = 0.f; }
		break;
	}
	case St::Connected:
		c.dir = sdir;
		c.tail = attachTail;
		break;
	case St::Release:
		c.beam = std::max(0.f, c.beam - dt * 6.f);
		break;
	}
	if (c.st == St::Lay) { return; }   // liegt still (Knoten oben gesetzt)
	if (c.st == St::Release)
	{
		// erst fallen und kurz liegen, dann zieht der Kasten den Schlauch Stueck fuer Stueck ein
		if (c.t > DROP_S) { c.reel += REEL_SPEED * dt; }
		r.pinned = std::min(r.p.size() - 1, static_cast<size_t>(c.reel / SEG));
		simulate(r, start, nullptr, dt);
		const glm::vec3 dd = r.p.back() - r.p[r.p.size() - 2];
		if (glm::length(dd) > 0.05f) { c.dir = glm::normalize(dd); }
		c.tail = r.p.back();
	}
	else
	{
		r.rest = SEG;
		// der Kasten gibt Schlauch nach, wenn das Ende weiter weg will, als der Schlauch reicht (nie straff gespannt)
		const float need = glm::length(c.tail - start) * 1.12f + 6.f;
		while (static_cast<float>(r.p.size() - 1) * SEG < need && r.p.size() < static_cast<size_t>(MAX_NODES))
		{
			r.p.insert(r.p.begin() + 1, start);
			r.q.insert(r.q.begin() + 1, start);
			r.ground.insert(r.ground.begin() + 1, start.z - RAD);
		}
		simulate(r, start, &c.tail, dt);
	}
}

void drawCyb(const CybLink &c, const glm::mat4 &viewMatrix);
void drawFlash(const CybLink &c, const glm::mat4 &viewMatrix)
{
	// (Nutzer 10.12. 22:26 "blitzen soll es auch beim anschliessen"): heller blauweisser Blitz an der Buchse und zuckende Entladungsboegen
	if (!c.flashOn || s_glow == nullptr) { return; }
	const DROID *d = IdToDroid(gameWorld.objects, c.droid, c.player);
	if (d == nullptr) { return; }
	glm::vec3 socket(0.f), sdir(0.f);
	socketOf(d, socket, sdir);
	const float k = 1.f - std::clamp(c.flash / FLASH_S, 0.f, 1.f);
	const float fl = 0.7f + 0.3f * std::sin(static_cast<float>(graphicsTime) * 0.09f);
	const glm::mat4 m = alongAxis(socket - sdir * 1.f, sdir, 1.f + 2.6f * (1.f - k));
	pie_Draw3DShape(s_glow, 0, 0, pal_RGBA(200, 235, 255, 255), pie_ADDITIVE, static_cast<int>(255.f * k * fl), m, viewMatrix);
	const glm::vec3 S = toDisplay(socket);
	for (int i = 0; i < 4; ++i)
	{
		const uint32_t seed = c.droid * 131u + static_cast<uint32_t>(i) * 977u + graphicsTime / 45u;
		auto rnd = [&](uint32_t s2) { return static_cast<float>((seed * 2654435761u + s2 * 40503u) % 1000u) / 1000.f - 0.5f; };
		const glm::vec3 to = S + glm::vec3(rnd(1) * 22.f, rnd(2) * 16.f + 4.f, rnd(3) * 22.f) * (0.5f + 0.5f * k);
		const glm::vec3 mid = (S + to) * 0.5f + glm::vec3(rnd(4) * 6.f, rnd(5) * 6.f, rnd(6) * 6.f);
		modbeam::drawBuildLaser(S, mid, k, seed, viewMatrix);
		modbeam::drawBuildLaser(mid, to, k * 0.8f, seed + 1u, viewMatrix);
	}
}

void drawCyb(const CybLink &c, const glm::mat4 &viewMatrix)
{
	if (c.layer != modlayer::current().index()) { return; }
	if (!visibleSpot(c.boxPos) && !visibleSpot(c.tail)) { return; }
	const PIELIGHT colour = pal_SetBrightness(200);
	drawRope(c.rope.p, viewMatrix, colour);
	// ganz eingezogen: kein Ring mehr
	if (c.st == St::Release && c.rope.pinned + 1 >= c.rope.p.size()) { return; }
	const glm::mat4 m = alongAxis(c.tail, c.dir, 1.f);
	pie_Draw3DShape(s_plug, 0, 0, colour, pie_SHADOW, 0, m, viewMatrix);
	const glm::vec3 face = c.tail + c.dir * PLUG_LEN;
	if (s_glow != nullptr && (c.led || c.beam > 0.f))
	{
		// Leuchtring: beim Anheben hell, eingerastet ruhig pulsierend (laedt)
		const float pulse = 0.6f + 0.4f * std::sin(static_cast<float>(graphicsTime) * 0.006f + static_cast<float>(c.droid % 7u));
		const float k = std::max(c.beam, c.led ? pulse : 0.f);
		pie_Draw3DShape(s_glow, 0, 0, pal_RGBA(120, 225, 255, 255), pie_ADDITIVE, static_cast<int>(230.f * k), m, viewMatrix);
	}
	if (c.beam > 0.01f)
	{
		glm::vec3 socket(0.f), sdir(0.f);
		const DROID *d = IdToDroid(gameWorld.objects, c.droid, c.player);
		if (d != nullptr)
		{
			socketOf(d, socket, sdir);
			modbeam::drawTractor(toDisplay(socket), toDisplay(face), 3.4f, c.beam, c.droid * 7919u, viewMatrix);
			modbeam::drawTractorParticles(toDisplay(socket), toDisplay(face), 3.4f, c.beam, c.droid * 7919u, viewMatrix);
		}
	}
}

}

void wantCyborg(uint32_t droidId, unsigned player, const Vector3i &boxPos, int layer)
{
	auto it = s_cyb.find(droidId);
	if (it != s_cyb.end())
	{
		if (it->second.st != St::Release) { it->second.seen = s_frame; it->second.lastWant = graphicsTime; }
		return;   // wird gerade eingezogen: erst danach neu auslegen
	}
	const DROID *d = IdToDroid(gameWorld.objects, droidId, player);
	if (d == nullptr || d->died) { return; }
	CybLink c;
	c.droid = droidId;
	c.player = player;
	c.layer = layer;
	c.seen = s_frame;
	c.lastWant = graphicsTime;
	c.anchor = glm::vec2(static_cast<float>(d->pos.x), static_cast<float>(d->pos.y));
	c.boxPos = glm::vec3(static_cast<float>(boxPos.x), static_cast<float>(boxPos.y), static_cast<float>(boxPos.z));
	glm::vec3 socket(0.f), sdir(0.f);
	socketOf(d, socket, sdir);
	glm::vec2 fwd(sdir.x, sdir.y);
	fwd = glm::length(fwd) > 1e-3f ? glm::normalize(fwd) : glm::vec2(1.f, 0.f);
	const glm::vec2 end = glm::vec2(socket.x, socket.y) - fwd * BEHIND;
	const glm::vec3 start = boxExit(c.boxPos, glm::vec3(end, 0.f));
	snake(c.lay, glm::vec2(start.x, start.y), end, droidId * 2654435761u, RAD);
	if (c.lay.size() < 2) { return; }
	c.lay.front() = start;
	c.layDist.assign(c.lay.size(), 0.f);
	for (size_t i = 1; i < c.lay.size(); i++) { c.layDist[i] = c.layDist[i - 1] + glm::length(c.lay[i] - c.lay[i - 1]); }
	c.layS = std::clamp(0.2f + c.layDist.back() / 650.f, 0.3f, 1.1f);
	c.rope.p.assign(c.lay.size(), start);
	c.rope.q = c.rope.p;
	c.rope.ground.assign(c.lay.size(), 0.f);
	c.tail = start;
	s_cyb.emplace(droidId, std::move(c));
}

void wantGround(uint64_t key, const Vector3i &a, const Vector3i &b, unsigned seed, int layer)
{
	GroundLink &g = s_ground[key];
	const glm::vec3 fa(static_cast<float>(a.x), static_cast<float>(a.y), 0.f), fb(static_cast<float>(b.x), static_cast<float>(b.y), 0.f);
	if (g.pts.empty() || g.a != fa || g.b != fb)
	{
		g.a = fa;
		g.b = fb;
		snake(g.pts, glm::vec2(fa.x, fa.y), glm::vec2(fb.x, fb.y), seed, RAD);
	}
	g.layer = layer;
	g.seen = s_frame;
}

void draw(const glm::mat4 &viewMatrix)
{
	const unsigned now = graphicsTime;
	float dt = s_lastGraphicsTime == 0 ? 0.f : static_cast<float>(now - s_lastGraphicsTime) / 1000.f;
	s_lastGraphicsTime = now;
	dt = std::clamp(dt, 0.f, 1.f);   // langsame Bilder: Ablauf bleibt in Echtzeit (bis 1 s je Bild, in Teilschritten)
	const bool models = loadModels();
	// liegende Kabel: nicht mehr gemeldete fallen weg
	for (auto it = s_ground.begin(); it != s_ground.end();)
	{
		if (it->second.seen != s_frame) { it = s_ground.erase(it); continue; }
		const GroundLink &g = it->second;
		if (models && g.layer == modlayer::current().index() && (visibleSpot(g.a) || visibleSpot(g.b) || visibleSpot((g.a + g.b) * 0.5f)))
		{
			drawRope(g.pts, viewMatrix, pal_SetBrightness(200));
		}
		++it;
	}
	for (auto it = s_cyb.begin(); it != s_cyb.end();)
	{
		CybLink &c = it->second;
		if (dt > 0.f)
		{
			// in Teilschritten bis 1/60 s - steif genug, ohne dass das Seil zittert
			const int sub = std::clamp(static_cast<int>(std::ceil(dt * 60.f)), 1, 60);
			for (int s = 0; s < sub; s++) { stepCyb(c, dt / static_cast<float>(sub)); }
		}
		if (c.st == St::Release && (c.rope.pinned + 1 >= c.rope.p.size() || c.t > 8.f))
		{
			it = s_cyb.erase(it);
			continue;
		}
		if (models) { drawCyb(c, viewMatrix); drawFlash(c, viewMatrix); }
		++it;
	}
	s_frame++;
}

void reset()
{
	s_cyb.clear();
	s_ground.clear();
	s_lastGraphicsTime = 0;
}
}
