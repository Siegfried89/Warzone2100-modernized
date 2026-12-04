// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Nachbau des Supreme-Commander-Partikelsystems (siehe modscfx.h)

#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include "modscfx.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <unordered_map>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/transform.hpp>
#include <nlohmann/json.hpp>

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/png_util.h"

#include "display3d.h"
#include "game_world.h"
#include "map.h"
#include "wzjsonhelpers.h"

namespace modscfx
{
namespace
{
// Massstab: eine SupCom-Einheit in Weltpunkten. Die SupCom-Atombombe zerstoert im Umkreis von etwa 40 Einheiten, unsere Atomrakete im
// Umkreis von 896 Punkten (7 Felder) - so passt die Druckwelle zum Schaden. Zeit in SupCom-Ticks (10 je Sekunde).
constexpr float SU = 24.f;
constexpr float TICK_MS = 100.f;
constexpr size_t MAX_PARTICLES = 9000;
constexpr float DENSITY = 0.6f;
constexpr float VERT = 0.6f;      // Steigen der Effekt-Traeger (WZ-Kamera ist viel flacher als SupCom - der Pilzkopf bleibt im Bild)   // Anteil der SupCom-Ausstossrate (SupCom zeigt aus groesserer Hoehe; spart Zeichenaufwand)

enum CurveId { C_EMITRATE, C_LIFETIME, C_XDIR, C_YDIR, C_ZDIR, C_VELOCITY, C_XACC, C_YACC, C_ZACC, C_RESIST, C_STARTSIZE, C_ENDSIZE,
	C_XPOS, C_YPOS, C_ZPOS, C_INITROT, C_ROTRATE, C_RAMPSEL, C_TEXSEL, C_FRAMERATE, C_COUNT };
const char *const CURVE_NAMES[C_COUNT] = { "EmitRateCurve", "LifetimeCurve", "XDirectionCurve", "YDirectionCurve", "ZDirectionCurve",
	"VelocityCurve", "XAccelCurve", "YAccelCurve", "ZAccelCurve", "ResistanceCurve", "StartSizeCurve", "EndSizeCurve", "XPosCurve",
	"YPosCurve", "ZPosCurve", "InitialRotationCurve", "RotationRateCurve", "RampSelectionCurve", "TextureSelectionCurve", "FrameRateCurve" };

struct Curve
{
	float range = 1.f;
	std::vector<glm::vec3> keys;   // x = Zeit (0..range), y = Wert, z = Zufallsbreite (gesamt, um y herum)
	bool valid() const { return !keys.empty(); }
};

struct Ramp
{
	unsigned w = 0, h = 0;
	std::vector<uint8_t> rgba;
};

/// Lage im Raum: die drei SupCom-Achsen (X, Y = oben, Z = vorn) als Richtungen im Zeichenraum
struct Axes
{
	glm::vec3 x = glm::vec3(1.f, 0.f, 0.f), y = glm::vec3(0.f, 1.f, 0.f), z = glm::vec3(0.f, 0.f, -1.f);
	glm::vec3 apply(const glm::vec3 &l) const { return x * l.x + y * l.y + z * l.z; }
};

struct Emitter
{
	float lifetime = 1.f;   // Ticks; <= 0: endlos (solange der Traeger lebt)
	float repeat = 0.f;     // Ticks je Durchlauf bei angehaengten Emittern
	int frames = 1, strips = 1;
	bool additive = false, flat = false, localVel = false, localAcc = false;
	std::string tex, ramp;
	Curve c[C_COUNT];
	iIMDBaseShape *quad = nullptr;
	const Ramp *rampImg = nullptr;
	unsigned gen = 0;
	bool resolved = false;
};

struct Particle
{
	glm::vec3 p0, v, a;      // Weltpunkte, je Tick
	float t0 = 0.f;          // Grafikzeit (ms)
	float life = 1.f;        // Ticks
	float size0 = 1.f, size1 = 1.f;   // halbe Breite in Weltpunkten
	float rot0 = 0.f, rotV = 0.f;     // Grad, Grad je Tick
	float drag = 0.f;
	float rampV = 0.f;
	float frameRate = 0.f;
	int frame0 = 0, frames = 1;
	iIMDBaseShape *quad = nullptr;
	const Ramp *ramp = nullptr;
	bool additive = false, flat = false;
	bool bright = false;     // (05.12.) Laser-Effekte (templateFor): additiv ohne Daempfung
};

struct Carrier
{
	glm::vec3 pos, vel, acc;   // Weltpunkte, je Sekunde
	Axes axes;
	bool noReverse = false;    // Bremsen laengs der Flugrichtung haelt am Stillstand an (SupCom SetAcceleration)
	float t0 = 0.f, end = 0.f, lastMs = 0.f;
	struct Change { float at; bool setVel, setAcc, setAxes, noReverse; glm::vec3 vel, acc; Axes axes; };
	std::vector<Change> changes;
	bool alive(float now) const { return now < end; }
};

struct Instance
{
	const Emitter *em = nullptr;
	int carrier = -1;         // -1: feste Stelle (ein Durchlauf)
	glm::vec3 pos;
	Axes axes;
	float scale = 1.f;
	float t0 = 0.f;           // Grafikzeit (ms) des Starts
	float acc = 0.f;          // aufgelaufene Partikel
	float lastTick = 0.f;
	int lastCycle = -1;
	uint32_t rng = 1;
	float rateMul = 1.f;      // (05.12.) templateFor: kurze Dauer -> mehr Ausstoss
	bool done = false;
};

struct Pending
{
	float at;                 // Grafikzeit (ms)
	std::string what;         // Emitter- oder Listenname
	int carrier = -1;
	glm::vec3 pos;
	float scale = 1.f;
};

struct Light
{
	glm::vec3 pos;
	float t0, life, size;     // ms, Ticks, halbe Breite (Weltpunkte)
	std::string tex, ramp;
};

struct Dome
{
	glm::vec3 pos;
	float t0;
};

bool s_loaded = false, s_ok = false;
std::unordered_map<std::string, Emitter> s_emitters;
std::unordered_map<std::string, std::vector<std::string>> s_templates;
std::unordered_map<std::string, std::unique_ptr<Ramp>> s_ramps;
std::vector<Particle> s_particles;
std::vector<Carrier> s_carriers;
std::vector<Instance> s_instances;
std::vector<Pending> s_pending;
std::vector<Light> s_lights;
std::vector<Dome> s_domes;
unsigned s_modelGen = 0;
iIMDBaseShape *s_sphere = nullptr;
uint32_t s_rng = 0x9e3779b9u;

float frand(uint32_t &r)
{
	r ^= r << 13; r ^= r >> 17; r ^= r << 5;
	return static_cast<float>(r & 0xffffffu) / 16777216.f;
}

float evalCurve(const Curve &c, float x, uint32_t &r)
{
	if (c.keys.empty()) { return 0.f; }
	const glm::vec3 *k = c.keys.data();
	const size_t n = c.keys.size();
	glm::vec3 v = k[0];
	if (x >= k[n - 1].x) { v = k[n - 1]; }
	else if (x > k[0].x)
	{
		for (size_t i = 1; i < n; ++i)
		{
			if (x <= k[i].x)
			{
				const float span = std::max(1e-6f, k[i].x - k[i - 1].x);
				v = glm::mix(k[i - 1], k[i], (x - k[i - 1].x) / span);
				break;
			}
		}
	}
	return v.y + (frand(r) - 0.5f) * v.z;
}

float num(const nlohmann::json &j, const char *key, float def)
{
	auto it = j.find(key);
	if (it == j.end()) { return def; }
	if (it->is_number()) { return it->get<float>(); }
	if (it->is_boolean()) { return it->get<bool>() ? 1.f : 0.f; }
	return def;
}

bool flag(const nlohmann::json &j, const char *key)
{
	return num(j, key, 0.f) != 0.f;
}

std::string str(const nlohmann::json &j, const char *key)
{
	auto it = j.find(key);
	return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

const Ramp *loadRamp(const std::string &name)
{
	if (name.empty()) { return nullptr; }
	auto it = s_ramps.find(name);
	if (it != s_ramps.end()) { return it->second.get(); }
	auto ramp = std::make_unique<Ramp>();
	iV_Image img;
	const std::string path = "texpages/scfx-" + name + ".png";
	if (iV_loadImage_PNG2(path.c_str(), img, true, true) && img.width() > 0 && img.height() > 0 && img.channels() == 4)
	{
		ramp->w = img.width(); ramp->h = img.height();
		ramp->rgba.assign(img.bmp(), img.bmp() + static_cast<size_t>(ramp->w) * ramp->h * 4);
	}
	const Ramp *res = ramp->w ? ramp.get() : nullptr;
	s_ramps[name] = std::move(ramp);
	return res;
}

PIELIGHT sampleRamp(const Ramp *r, float u, float v, float &alpha)
{
	PIELIGHT c = WZCOL_WHITE;
	if (r == nullptr) { alpha = std::clamp(1.f - u, 0.f, 1.f); return c; }
	const unsigned x = std::min(r->w - 1, static_cast<unsigned>(std::clamp(u, 0.f, 1.f) * static_cast<float>(r->w - 1) + 0.5f));
	const unsigned y = std::min(r->h - 1, static_cast<unsigned>(std::clamp(v, 0.f, 1.f) * static_cast<float>(r->h - 1) + 0.5f));
	const uint8_t *p = &r->rgba[(static_cast<size_t>(y) * r->w + x) * 4];
	c.byte.r = p[0]; c.byte.g = p[1]; c.byte.b = p[2]; c.byte.a = 255;
	alpha = static_cast<float>(p[3]) / 255.f;
	return c;
}

void load()
{
	if (s_loaded) { return; }
	s_loaded = true;
	auto em = wzLoadJsonObjectFromFile("scfx/emitters.json", true);
	auto tp = wzLoadJsonObjectFromFile("scfx/templates.json", true);
	if (!em.has_value() || !tp.has_value() || !em->is_object() || !tp->is_object()) { debug(LOG_INFO, "modscfx: keine SupCom-Effekte im Paket"); return; }
	for (auto it = em->begin(); it != em->end(); ++it)
	{
		const nlohmann::json &j = it.value();
		if (!j.is_object()) { continue; }
		Emitter e;
		e.lifetime = num(j, "Lifetime", 1.f);
		e.repeat = num(j, "Repeattime", 0.f);
		e.frames = std::max(1, static_cast<int>(num(j, "TextureFramecount", 1.f)));
		e.strips = std::max(1, static_cast<int>(num(j, "TextureStripcount", 1.f)));
		e.additive = static_cast<int>(num(j, "Blendmode", 0.f)) == 3;   // 0 Alpha, 1/2 Modulate (inverse), 3 Add, 4 vormultipliert
		e.flat = flag(j, "Flat");
		e.localVel = flag(j, "LocalVelocity");
		e.localAcc = flag(j, "LocalAcceleration");
		e.tex = str(j, "tex");
		e.ramp = str(j, "ramp");
		for (int k = 0; k < C_COUNT; ++k)
		{
			auto c = j.find(CURVE_NAMES[k]);
			if (c == j.end() || !c->is_object()) { continue; }
			e.c[k].range = std::max(1e-3f, num(*c, "r", 1.f));
			auto keys = c->find("k");
			if (keys == c->end() || !keys->is_array()) { continue; }
			for (const auto &key : *keys)
			{
				if (key.is_array() && key.size() >= 3 && key[0].is_number() && key[1].is_number() && key[2].is_number())
				{
					e.c[k].keys.emplace_back(key[0].get<float>(), key[1].get<float>(), key[2].get<float>());
				}
			}
		}
		s_emitters.emplace(it.key(), std::move(e));
	}
	for (auto it = tp->begin(); it != tp->end(); ++it)
	{
		if (!it.value().is_array()) { continue; }
		std::vector<std::string> names;
		for (const auto &n : it.value()) { if (n.is_string()) { names.push_back(n.get<std::string>()); } }
		s_templates.emplace(it.key(), std::move(names));
	}
	s_ok = !s_emitters.empty();
	debug(LOG_INFO, "modscfx: %zu SupCom-Emitter, %zu Effekt-Listen", s_emitters.size(), s_templates.size());
}

/// Viereck mit der Partikeltextur; mehrere Bilder (Spalten) und Streifen (Zeilen) als Textur-Animation
iIMDBaseShape *quadFor(const std::string &tex, int frames, int strips)
{
	if (tex.empty()) { return nullptr; }
	return modelGet(WzString::fromUtf8("scfx_q_" + tex + "_" + std::to_string(frames) + "x" + std::to_string(strips) + ".pie"));
}

void resolve(Emitter &e)
{
	if (e.resolved && e.gen == s_modelGen) { return; }
	e.resolved = true;
	e.gen = s_modelGen;
	e.quad = quadFor(e.tex, e.frames, e.strips);
	e.rampImg = loadRamp(e.ramp);
}

float nowMs() { return static_cast<float>(graphicsTime); }

glm::vec3 renderPos(const Vector3i &mapPos)
{
	return glm::vec3(static_cast<float>(mapPos.x), static_cast<float>(mapPos.z), -static_cast<float>(mapPos.y));
}

/// SupCom-Vektor (links-haendig, Z nach Sueden) in den Zeichenraum
glm::vec3 sc(float x, float y, float z) { return glm::vec3(x, y, -z); }

/// Lage wie SupCom OrientFromDir: vorn (Z) = d, oben moeglichst Y; d in SupCom-Koordinaten
Axes axesFromDir(const glm::vec3 &dSC)
{
	Axes a;
	const float l = glm::length(dSC);
	if (l < 1e-5f) { return a; }
	const glm::vec3 fz = dSC / l;
	glm::vec3 fx = glm::cross(glm::vec3(0.f, 1.f, 0.f), fz);   // SupCom: X = Y x Z
	if (glm::length(fx) < 1e-4f) { fx = glm::vec3(1.f, 0.f, 0.f); }
	fx = glm::normalize(fx);
	const glm::vec3 fy = glm::cross(fz, fx);
	a.x = sc(fx.x, fx.y, fx.z); a.y = sc(fy.x, fy.y, fy.z); a.z = sc(fz.x, fz.y, fz.z);
	return a;
}

void startEmitter(const std::string &name, int carrier, const glm::vec3 &pos, float scale)
{
	auto it = s_emitters.find(name);
	if (it == s_emitters.end()) { return; }
	resolve(it->second);
	Instance in;
	in.em = &it->second;
	in.carrier = carrier;
	in.pos = pos;
	in.scale = scale;
	in.t0 = nowMs();
	in.rng = s_rng = s_rng * 1664525u + 1013904223u;
	if (carrier >= 0 && carrier < static_cast<int>(s_carriers.size())) { in.axes = s_carriers[static_cast<size_t>(carrier)].axes; }
	s_instances.push_back(in);
}

void startTemplate(const std::string &tmpl, int carrier, const glm::vec3 &pos, float scale)
{
	auto it = s_templates.find(tmpl);
	if (it == s_templates.end()) { startEmitter(tmpl, carrier, pos, scale); return; }
	for (const std::string &n : it->second) { startEmitter(n, carrier, pos, scale); }
}

void schedule(float delayS, const std::string &what, int carrier, const glm::vec3 &pos, float scale = 1.f)
{
	Pending p;
	p.at = nowMs() + delayS * 1000.f;
	p.what = what;
	p.carrier = carrier;
	p.pos = pos;
	p.scale = scale;
	s_pending.push_back(p);
}

/// Effekt-Traeger (wie ein SupCom-Effektprojektil); Geschwindigkeit/Beschleunigung in SupCom-Einheiten je Sekunde (SupCom-Koordinaten)
int addCarrier(const glm::vec3 &pos, const glm::vec3 &velSC, const glm::vec3 &accSC, float lifeS, const Axes &axes = Axes(), bool noReverse = false)
{
	Carrier c;
	c.pos = pos;
	c.vel = sc(velSC.x, velSC.y * VERT, velSC.z) * SU;
	c.acc = sc(accSC.x, accSC.y * VERT, accSC.z) * SU;
	c.axes = axes;
	c.noReverse = noReverse;
	c.t0 = c.lastMs = nowMs();
	c.end = c.t0 + lifeS * 1000.f;
	s_carriers.push_back(c);
	return static_cast<int>(s_carriers.size()) - 1;
}

void carrierChange(int id, float atS, bool setVel, const glm::vec3 &velSC, bool setAcc, const glm::vec3 &accSC, bool setAxes = false,
                   const Axes &axes = Axes(), bool noReverse = false)
{
	if (id < 0 || id >= static_cast<int>(s_carriers.size())) { return; }
	Carrier &c = s_carriers[static_cast<size_t>(id)];
	c.changes.push_back({c.t0 + atS * 1000.f, setVel, setAcc, setAxes, noReverse, sc(velSC.x, velSC.y * VERT, velSC.z) * SU,
	                     sc(accSC.x, accSC.y * VERT, accSC.z) * SU, axes});
}

void addLight(float delayS, const glm::vec3 &pos, float sizeSU, float lifeTicks, const char *tex, const char *ramp)
{
	Light l;
	l.pos = pos;
	l.t0 = nowMs() + delayS * 1000.f;
	l.life = std::max(1.f, lifeTicks);
	l.size = sizeSU * SU * 0.5f;
	l.tex = tex;
	l.ramp = ramp;
	s_lights.push_back(l);
}

void emit(Instance &in, const glm::vec3 &origin, const Axes &axes, float x01, uint32_t &r)
{
	const Emitter &e = *in.em;
	if (s_particles.size() >= MAX_PARTICLES || e.quad == nullptr) { return; }
	auto C = [&](int id, float def) { return e.c[id].valid() ? evalCurve(e.c[id], x01 * e.c[id].range, r) : def; };
	static const Axes world;
	Particle p;
	const float s = in.scale * SU;
	p.p0 = origin + axes.apply(glm::vec3(C(C_XPOS, 0.f), C(C_YPOS, 0.f), C(C_ZPOS, 0.f))) * s;
	// SupCom: Richtung x Geschwindigkeit (Einheiten je Tick); die Richtung wird nicht normiert
	const glm::vec3 dir(C(C_XDIR, 0.f), C(C_YDIR, 0.f), C(C_ZDIR, 0.f));
	p.v = (e.localVel ? axes : world).apply(dir * C(C_VELOCITY, 0.f)) * s;
	p.a = (e.localAcc ? axes : world).apply(glm::vec3(C(C_XACC, 0.f), C(C_YACC, 0.f), C(C_ZACC, 0.f))) * s;
	p.drag = std::max(0.f, C(C_RESIST, 0.f));
	p.life = std::max(1.f, C(C_LIFETIME, 10.f));
	p.size0 = std::max(0.f, C(C_STARTSIZE, 1.f)) * s * 0.5f;
	p.size1 = std::max(0.f, C(C_ENDSIZE, 1.f)) * s * 0.5f;
	p.rot0 = C(C_INITROT, 0.f);
	p.rotV = C(C_ROTRATE, 0.f);
	p.rampV = std::clamp(C(C_RAMPSEL, 0.f), 0.f, 1.f);
	const int strip = e.strips > 1 ? std::clamp(static_cast<int>(C(C_TEXSEL, frand(r) * static_cast<float>(e.strips))), 0, e.strips - 1) : 0;
	p.frames = e.frames;
	p.frameRate = e.frames > 1 ? C(C_FRAMERATE, 0.f) : 0.f;
	const int f0 = e.frames > 1 && p.frameRate <= 0.f ? static_cast<int>(frand(r) * static_cast<float>(e.frames)) % e.frames : 0;
	p.frame0 = strip * e.frames + f0;
	p.quad = e.quad;
	p.ramp = e.rampImg;
	p.additive = e.additive;
	p.flat = e.flat;
	p.bright = in.rateMul > 1.f;
	p.t0 = nowMs();
	s_particles.push_back(p);
}

void updateCarriers(float now)
{
	for (Carrier &c : s_carriers)
	{
		if (!c.alive(now)) { continue; }
		for (auto &ch : c.changes)
		{
			if (ch.at > 0.f && now >= ch.at)
			{
				if (ch.setVel) { c.vel = ch.vel; }
				if (ch.setAcc) { c.acc = ch.acc; c.noReverse = ch.noReverse; }
				if (ch.setAxes) { c.axes = ch.axes; }
				ch.at = -1.f;
			}
		}
		const float dt = std::max(0.f, now - c.lastMs) / 1000.f;
		c.lastMs = now;
		const glm::vec3 before = c.vel;
		c.vel += c.acc * dt;
		if (c.noReverse && glm::dot(before, c.vel) <= 0.f) { c.vel = glm::vec3(0.f); c.acc = glm::vec3(0.f); }
		c.pos += c.vel * dt;
	}
}

void updateEmitters(float now)
{
	for (Instance &in : s_instances)
	{
		if (in.done) { continue; }
		const Emitter &e = *in.em;
		glm::vec3 origin = in.pos;
		Axes axes = in.axes;
		bool attached = false;
		if (in.carrier >= 0 && in.carrier < static_cast<int>(s_carriers.size()))
		{
			const Carrier &c = s_carriers[static_cast<size_t>(in.carrier)];
			if (!c.alive(now)) { in.done = true; continue; }
			origin = c.pos;
			axes = c.axes;
			attached = true;
		}
		const float tick = (now - in.t0) / TICK_MS;
		const bool endless = e.lifetime <= 0.f;
		const float cycleLen = endless ? (e.repeat > 0.f ? e.repeat : 10.f) : std::max(e.lifetime, attached ? e.repeat : 0.f);
		if (!attached && tick > (endless ? 100.f : e.lifetime)) { in.done = true; continue; }
		const int cycle = attached ? static_cast<int>(tick / std::max(cycleLen, 0.1f)) : 0;
		const float inCycle = tick - static_cast<float>(cycle) * cycleLen;
		const bool active = endless || inCycle <= e.lifetime;
		const float x01 = endless ? inCycle / cycleLen : std::clamp(inCycle / e.lifetime, 0.f, 1.f);
		const float rate = active && e.c[C_EMITRATE].valid() ? std::max(0.f, evalCurve(e.c[C_EMITRATE], x01 * e.c[C_EMITRATE].range, in.rng)) : 0.f;
		const float dTick = std::max(0.f, tick - in.lastTick);
		in.lastTick = tick;
		if (cycle != in.lastCycle)
		{
			in.lastCycle = cycle;
			// Einzel-Ausstoss zu Beginn (Rate nur fuer einen Augenblick, z. B. die Druckwellen-Ringe)
			if (!endless && e.lifetime <= 2.f && rate > 0.f) { in.acc += std::max(1.f, std::round(rate)); }
		}
		in.acc += rate * dTick * DENSITY * in.rateMul;
		int n = static_cast<int>(in.acc);
		in.acc -= static_cast<float>(n);
		n = std::min(n, 48);
		for (int k = 0; k < n; ++k) { emit(in, origin, axes, x01, in.rng); }
	}
	s_instances.erase(std::remove_if(s_instances.begin(), s_instances.end(), [](const Instance &i) { return i.done; }), s_instances.end());
}

void update()
{
	const float now = nowMs();
	for (size_t i = 0; i < s_pending.size();)
	{
		if (now >= s_pending[i].at)
		{
			const Pending p = s_pending[i];
			s_pending.erase(s_pending.begin() + static_cast<std::ptrdiff_t>(i));
			startTemplate(p.what, p.carrier, p.pos, p.scale);
			continue;
		}
		++i;
	}
	updateCarriers(now);
	updateEmitters(now);
	s_particles.erase(std::remove_if(s_particles.begin(), s_particles.end(), [now](const Particle &p) { return (now - p.t0) / TICK_MS >= p.life; }), s_particles.end());
	s_lights.erase(std::remove_if(s_lights.begin(), s_lights.end(), [now](const Light &l) { return now > l.t0 && (now - l.t0) / TICK_MS >= l.life; }), s_lights.end());
	s_domes.erase(std::remove_if(s_domes.begin(), s_domes.end(), [now](const Dome &d) { return now - d.t0 > 31000.f; }), s_domes.end());
	if (s_instances.empty() && s_particles.empty() && s_pending.empty() && s_lights.empty() && s_domes.empty()) { s_carriers.clear(); }
}

void drawQuad(iIMDBaseShape *quad, int frame, const glm::vec3 &pos, float halfSize, float rotDeg, bool flat, PIELIGHT colour, float alpha,
              bool additive, const glm::mat4 &bill, const glm::mat4 &viewMatrix)
{
	if (quad == nullptr || halfSize <= 0.5f) { return; }
	const int a = std::clamp(static_cast<int>(alpha * 255.f), 0, 255);
	if (a <= 1) { return; }
	glm::mat4 m = glm::translate(pos);
	m = flat ? m * glm::rotate(glm::radians(-90.f), glm::vec3(1.f, 0.f, 0.f)) : m * bill;
	m = m * glm::rotate(glm::radians(rotDeg), glm::vec3(0.f, 0.f, 1.f)) * glm::scale(glm::vec3(halfSize / 64.f));
	pie_Draw3DShape(quad->displayModel(), frame, 0, colour, (additive ? pie_ADDITIVE : pie_TRANSLUCENT) | pie_NODEPTHWRITE, a, m, viewMatrix);
}

/// Feuerball-Kuppel wie UEFNukeEffect01: Kugel (Radius 0,5) mit Massstab 17, waechst 4 s, wird flacher und steigt, schrumpft ab 9 s
bool domeShape(float t, glm::vec3 &scale, float &y)
{
	const float s0 = 17.f, grow = 0.30f * s0, s4 = s0 + grow * 4.f;
	if (t <= 4.f) { scale = glm::vec3(s0 + grow * t); y = -5.f + 0.25f * t; return true; }
	const float y4 = -5.f + 1.f;
	const float t2 = std::min(t, 9.f) - 4.f;
	scale = glm::vec3(s4 - 0.17f * t2, s4 - 12.f * 0.17f * t2, s4 - 0.17f * t2);
	y = y4 + 3.f * t2 - 0.25f * t2 * t2;
	if (t > 9.f)
	{
		const float t3 = t - 9.f;
		scale -= glm::vec3(0.1f * s0 * t3);
		y += 0.5f * t3 - 0.25f * t3 * t3;
	}
	return scale.x > 0.05f && scale.y > 0.05f;
}
} // namespace

bool available()
{
	load();
	return s_ok;
}

void templateAt(const std::string &tmpl, const Vector3i &mapPos, float scale)
{
	if (!available()) { return; }
	startTemplate(tmpl, -1, renderPos(mapPos), scale);
}

void templateFor(const std::string &tmpl, const Vector3i &mapPos, float seconds, float scale)
{
	if (!available()) { return; }
	const glm::vec3 p = renderPos(mapPos);
	const int c = addCarrier(p, glm::vec3(0.f), glm::vec3(0.f), std::max(0.05f, seconds));
	const size_t before = s_instances.size();
	startTemplate(tmpl, c, p, scale);
	// kurze Strahlen (Laser ~0,4 s): die SupCom-Raten sind fuer Strahlen ueber Sekunden gedacht - sofort ein Partikel je Emitter,
	// danach doppelte Rate, sonst kaeme oft gar nichts
	for (size_t i = before; i < s_instances.size(); ++i)
	{
		s_instances[i].acc = 1.f;
		s_instances[i].rateMul = 2.f;
	}
}

// Ablauf wie UEFNukeEffectController01 (SupCom): Lichtblitze, Feuerball-Kuppel, Pilz-Saeule, Druckwellen-Ringe, Rauchwalze am Boden
// (12 + 32 Traeger), Feuer-/Rauch-Spinner im Kopf, Rauchfahnen, nach 9 s Bodennebel und Bodenwolken
void nukeAt(const Vector3i &mapPos)
{
	if (!available()) { return; }
	const glm::vec3 p = renderPos(mapPos);
	const auto at = [&](float x, float y, float z) { return p + sc(x, y, z) * SU; };
	const float TWO_PI = 6.2831853f;
	addLight(0.f, p, 35.f, 4.f, "glow_02", "ramp_red_02");
	addLight(0.25f, p, 80.f, 20.f, "glow_03", "ramp_fire_06");
	addLight(0.55f, p, 300.f, 250.f, "glow_03", "ramp_nuke_04");
	s_domes.push_back({p, nowMs()});
	// Pilz-Saeule (UEFNukeEffect02): nach 4 s Kopf-Emitter, steigt mit 3 Einheiten/s
	const int plume = addCarrier(at(0.f, 1.f, 0.f), glm::vec3(0.f), glm::vec3(0.f), 20.f);
	carrierChange(plume, 4.f, true, glm::vec3(0.f, 3.f, 0.f), false, glm::vec3(0.f));
	schedule(4.f, "TNukeHeadEffects01", plume, p);
	startTemplate("TNukeRings01", -1, at(0.f, 0.f, 0.f), 1.f);
	// Feuerball-Rauchring (UEFNukeShockwave01, 12 Stueck) und aeussere Rauchwelle (UEFNukeShockwave02, 32 Stueck, halbe Groesse)
	for (int i = 0; i < 12; ++i)
	{
		const float ang = TWO_PI * static_cast<float>(i) / 12.f, x = std::sin(ang), z = std::cos(ang);
		const glm::vec3 d(x, 0.f, z);
		const int c = addCarrier(at(x * 8.f, 1.5f, z * 8.f), d * 5.f, d * -0.5f, 30.f, axesFromDir(d), true);
		startEmitter("nuke_blanket_smoke_02_emit", c, p, 1.f);
	}
	for (int i = 0; i < 32; ++i)
	{
		const float ang = TWO_PI * static_cast<float>(i) / 32.f, x = std::sin(ang), z = std::cos(ang);
		const glm::vec3 d(x, 0.f, z);
		const int c = addCarrier(at(x * 8.f, 2.5f, z * 8.f), d * 7.f, glm::vec3(0.f), 30.f, axesFromDir(d));
		carrierChange(c, 3.f, false, glm::vec3(0.f), true, d * -0.45f, false, Axes(), true);
		startEmitter("nuke_blanket_smoke_01_emit", c, p, 0.5f);
	}
	// Kopf-Spinner (UEFNukeEffect03, 10 Stueck): 1 s nach aussen, dann nach oben; lokale X-Achse zeigt nach aussen (Feuer zieht nach innen)
	for (int i = 0; i < 10; ++i)
	{
		const float ang = TWO_PI * static_cast<float>(i) / 10.f, x = std::sin(ang), z = std::cos(ang);
		const Axes spin = axesFromDir(glm::cross(glm::vec3(x, 0.f, z), glm::vec3(0.f, 1.f, 0.f)));
		const int c = addCarrier(at(x * 10.f, -5.f, z * 10.f), glm::vec3(x, 0.f, z), glm::vec3(0.f), 33.f, spin);
		carrierChange(c, 1.f, true, glm::vec3(0.f, 3.f, 0.f), true, glm::vec3(0.f, -0.05f, 0.f));
		startTemplate("TNukeHeadEffects03", c, p, 1.f);
		schedule(6.f, "TNukeHeadEffects02", c, p);
	}
	// Rauchfahnen (UEFNukeFlavorPlume01, 8 Stueck) in halbzufaellige Richtungen, nach 3 s langsamer und fallend
	const float step = TWO_PI / 8.f, ang0 = frand(s_rng) * step, var = step * 0.75f;
	for (int i = 0; i < 8; ++i)
	{
		const float a1 = ang0 + static_cast<float>(i) * step + (frand(s_rng) * 2.f - 1.f) * var;
		const float a2 = ang0 + static_cast<float>(i) * step + (frand(s_rng) * 2.f - 1.f) * var;
		const float y = 0.2f + 0.8f * frand(s_rng);
		const glm::vec3 d = glm::normalize(glm::vec3(std::sin(a1), y, std::cos(a2)));
		const float v = 3.4f + y * (2.f + 3.f * frand(s_rng));
		const int c = addCarrier(p, d * v, glm::vec3(0.f), 30.f, axesFromDir(d));
		carrierChange(c, 3.f, true, d * 2.f, true, glm::vec3(0.f, -0.15f, 0.f));
		startTemplate("TNukeFlavorPlume01", c, p, 1.f);
	}
	// nach 9 s: Bodennebel und 8 Bodenwolken (UEFNukeEffect05) nach aussen
	schedule(9.f, "TNukeGroundConvectionEffects01", -1, p);
	for (int i = 0; i < 8; ++i)
	{
		const float a = step * static_cast<float>(i) + (frand(s_rng) * 0.75f - 0.5f) * step;
		const float x = std::sin(a) * 2.f, z = std::cos(a) * 2.f, v = (1.f + 2.f * frand(s_rng)) * 3.f;
		const int c = addCarrier(at(x, 2.f + frand(s_rng), z), glm::vec3(0.f), glm::vec3(0.f), 9.f + 125.f, axesFromDir(glm::vec3(x, 0.f, z)));
		carrierChange(c, 9.f, true, glm::vec3(x * v, 0.f, z * v), false, glm::vec3(0.f));
		schedule(9.f, "TNukeBaseEffects02", c, p);
	}
}

void draw3D(const glm::mat4 &viewMatrix)
{
	// Sichttest (nur mit Umgebungsvariable WZ_MOD_NUKETEST): 4 s nach Spielbeginn eine Atomexplosion an der Blickmitte
	static const bool nukeTest = std::getenv("WZ_MOD_NUKETEST") != nullptr;
	static unsigned testDone = 0;
	if (nukeTest && gameTime > 4000 && gameTime < 6000 && testDone != 1)
	{
		testDone = 1;
		const Vector2i at(playerPos.p.x, playerPos.p.z);
		nukeAt(Vector3i(at.x, at.y, map_Height(gameWorld.map, at.x, at.y)));
	}
	if (!s_loaded || !s_ok) { return; }
	if (modelCacheStale(s_modelGen))
	{
		s_sphere = modelGet(WzString::fromUtf8("scfx_sphere_nuke.pie"));
		// Modelle wurden (neu) geladen: gemerkte Zeiger neu holen
		for (auto &e : s_emitters) { if (e.second.resolved) { e.second.resolved = false; resolve(e.second); } }
		for (Particle &p : s_particles) { p.quad = nullptr; }
	}
	update();
	if (s_particles.empty() && s_lights.empty() && s_domes.empty()) { return; }
	const glm::mat4 bill(glm::transpose(glm::mat3(viewMatrix)));
	const float now = nowMs();
	for (const Dome &d : s_domes)
	{
		if (s_sphere == nullptr) { break; }
		const float t = (now - d.t0) / 1000.f;
		glm::vec3 s;
		float y = 0.f;
		if (!domeShape(t, s, y)) { continue; }
		// gluehend, nach 4 s langsam erloeschend
		const float glow = 0.7f * (t < 4.f ? 1.f : std::max(0.f, 1.f - (t - 4.f) / 10.f));
		const glm::mat4 m = glm::translate(d.pos + glm::vec3(0.f, y * SU * VERT, 0.f)) * glm::rotate(0.05f * t, glm::vec3(0.f, 1.f, 0.f))
		                    * glm::scale(s * (0.5f * SU / 64.f));
		const int ia = std::clamp(static_cast<int>(glow * 255.f), 0, 255);
		PIELIGHT c = WZCOL_WHITE;
		c.byte.g = static_cast<UBYTE>(200 + static_cast<int>(55.f * glow));
		c.byte.b = static_cast<UBYTE>(120 + static_cast<int>(100.f * glow * glow));
		if (ia > 1) { pie_Draw3DShape(s_sphere->displayModel(), 0, 0, c, pie_ADDITIVE | pie_NODEPTHWRITE, ia, m, viewMatrix); }
	}
	for (const Light &l : s_lights)
	{
		if (now < l.t0) { continue; }
		const float u = (now - l.t0) / TICK_MS / l.life;
		float alpha = 1.f;
		const PIELIGHT c = sampleRamp(loadRamp(l.ramp), u, 0.f, alpha);
		drawQuad(quadFor(l.tex, 1, 1), 0, l.pos, l.size, 0.f, false, c, alpha * 0.5f, true, bill, viewMatrix);
	}
	for (Particle &p : s_particles)
	{
		if (p.quad == nullptr) { continue; }
		const float t = (now - p.t0) / TICK_MS;
		const float u = t / p.life;
		glm::vec3 pos;
		if (p.drag > 1e-4f) { pos = p.p0 + p.v * ((1.f - std::exp(-p.drag * t)) / p.drag) + 0.5f * p.a * t * t; }
		else { pos = p.p0 + p.v * t + 0.5f * p.a * t * t; }
		float alpha = 1.f;
		const PIELIGHT c = sampleRamp(p.ramp, u, p.rampV, alpha);
		int frame = p.frame0;
		if (p.frames > 1 && p.frameRate > 0.f) { frame = (p.frame0 / p.frames) * p.frames + static_cast<int>(t * p.frameRate) % p.frames; }
		// additive Partikel ueberlagern sich bei der WZ-Kamera (naeher dran) viel staerker als in SupCom -> gedaempft, sonst reines Weiss
		drawQuad(p.quad, frame, pos, p.size0 + (p.size1 - p.size0) * u, p.rot0 + p.rotV * t, p.flat, c, p.additive ? alpha * (p.bright ? 1.f : 0.45f) : alpha, p.additive, bill, viewMatrix);
	}
}

void reset()
{
	s_particles.clear();
	s_carriers.clear();
	s_instances.clear();
	s_pending.clear();
	s_lights.clear();
	s_domes.clear();
	for (auto &e : s_emitters) { e.second.resolved = false; }
}
}
