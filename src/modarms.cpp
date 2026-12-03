// MOD (Nutzer 03.12.): Cyborgs mit Armen - siehe modarms.h. Rechnet wie das Werkzeug w/cyarms.py (Vorschau cyarmview.py).
#include "lib/framework/frame.h"
#include "lib/ivis_opengl/piematrix.h"
#include "modarms.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>

#ifndef GLM_ENABLE_EXPERIMENTAL
#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/gtx/transform.hpp>

#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "action.h"
#include "droid.h"
#include "statsdef.h"
#include "wzjsonhelpers.h"

namespace modarms
{
namespace
{
struct Hold
{
	glm::vec3 pos{0.f};
	glm::vec3 rot{0.f};   // Gieren, Nicken, Rollen (Grad)
};
struct Rig
{
	std::string model[6];               // Oberarm R, Unterarm R, Oberarm L, Unterarm L, Hand R, Hand L
	const iIMDShape *shape[6] = {};
	glm::vec3 wrist[2] = {glm::vec3(0.f, -0.6f, 1.2f), glm::vec3(0.f, -0.6f, 1.2f)};   // Handgelenk relativ zu Griff/Handschutz (Waffenraum)
	unsigned downMs = 450, upMs = 700;  // Gewehr herunternehmen / heraufziehen
	glm::vec3 shoulder[2] = {glm::vec3(-6.f, 4.6f, 0.f), glm::vec3(6.f, 4.6f, 0.f)};
	float upper = 5.f, lower = 6.5f;
	glm::vec3 poleR{-0.55f, -0.35f, 0.75f};
	float elbowDown = 0.f;              // 0 = Ellbogen nach poleR, 1 = Ellbogen so tief wie moeglich (Oberarm haengt senkrecht, Nutzer 03.12. 21:15)
	Hold aim, parade, holdLower, holdRaise;   // Zwischenhaltung beim Herunternehmen / Heraufziehen (Bezier-Stuetzpunkt)
	bool hasLower = false, hasRaise = false;
};
std::unordered_map<std::string, Rig> s_rigs;
bool s_loaded = false;
unsigned s_gen = 0;

struct State
{
	int target = 0;           // 0 = Parade, 1 = Huefte
	float t = 0.f;            // Fortschritt 0 (Parade) .. 1 (Huefte) auf dem Weg der laufenden Richtung
	uint32_t seen = 0;
	uint32_t active = 0;      // zuletzt gegangen/gezielt/geschossen
	int32_t px = 0, py = 0;   // letzte Lage: jede Bewegung zaehlt als Gehen, egal welche Wegfindung/Formation die Einheit bewegt
};
std::unordered_map<uint64_t, State> s_state;
uint32_t s_prune = 0;

glm::vec3 vec3Of(const nlohmann::json &a, glm::vec3 def)
{
	if (a.is_array() && a.size() == 3 && a[0].is_number() && a[1].is_number() && a[2].is_number())
	{
		return glm::vec3(a[0].get<float>(), a[1].get<float>(), a[2].get<float>());
	}
	return def;
}

void load()
{
	if (s_loaded) { return; }
	s_loaded = true;
	optional<nlohmann::json> j = wzLoadJsonObjectFromFile("stats/modarms.json", true);
	if (!j || !j->is_object()) { return; }
	for (auto it = j->begin(); it != j->end(); ++it)
	{
		const nlohmann::json &v = it.value();
		if (!v.is_object()) { continue; }
		try
		{
		Rig r;
		const char *keys[6] = {"upperR", "lowerR", "upperL", "lowerL", "handR", "handL"};
		for (int k = 0; k < 6; ++k) { r.model[k] = v.value(keys[k], std::string()); }
		r.wrist[0] = vec3Of(v.value("wristR", nlohmann::json()), r.wrist[0]);
		r.wrist[1] = vec3Of(v.value("wristL", nlohmann::json()), r.wrist[1]);
		r.downMs = static_cast<unsigned>(std::clamp(v.value("downMs", 450), 50, 5000));
		r.upMs = static_cast<unsigned>(std::clamp(v.value("upMs", 700), 50, 5000));
		r.shoulder[0] = vec3Of(v.value("shoulderR", nlohmann::json()), r.shoulder[0]);
		r.shoulder[1] = vec3Of(v.value("shoulderL", nlohmann::json()), r.shoulder[1]);
		r.upper = v.value("upper", r.upper);
		r.lower = v.value("lower", r.lower);
		r.poleR = vec3Of(v.value("poleR", nlohmann::json()), r.poleR);
		r.elbowDown = std::clamp(v.value("elbowDown", 0.f), 0.f, 1.f);
		r.hasLower = v.contains("poseLower") && v["poseLower"].is_object();
		r.hasRaise = v.contains("poseRaise") && v["poseRaise"].is_object();
		for (auto &h : { std::make_pair("aim", &r.aim), std::make_pair("parade", &r.parade), std::make_pair("poseLower", &r.holdLower), std::make_pair("poseRaise", &r.holdRaise) })
		{
			const nlohmann::json p = v.value(h.first, nlohmann::json());
			if (!p.is_object()) { continue; }
			h.second->pos = vec3Of(p.value("pos", nlohmann::json()), h.second->pos);
			h.second->rot = vec3Of(p.value("rot", nlohmann::json()), h.second->rot);
		}
		s_rigs[it.key()] = r;
		}
		catch (const std::exception &e)   // falscher Typ in modarms.json: Gestell auslassen statt abzustuerzen
		{
			debug(LOG_ERROR, "modarms.json: Gestell %s fehlerhaft (%s)", it.key().c_str(), e.what());
		}
	}
}

const Rig *rigOf(const WzString &name)
{
	load();
	const auto it = s_rigs.find(name.toStdString());
	if (it == s_rigs.end()) { return nullptr; }
	Rig &r = it->second;
	if (modelCacheStale(s_gen))
	{
		for (auto &kv : s_rigs)
		{
			for (int k = 0; k < 6; ++k)
			{
				const iIMDBaseShape *b = kv.second.model[k].empty() ? nullptr : modelGet(WzString::fromUtf8(kv.second.model[k]));
				kv.second.shape[k] = b != nullptr ? b->displayModel() : nullptr;
			}
		}
	}
	return &r;
}

glm::mat4 euler(const glm::vec3 &rot)
{
	return glm::rotate(glm::radians(rot.x), glm::vec3(0.f, 1.f, 0.f)) * glm::rotate(glm::radians(rot.y), glm::vec3(1.f, 0.f, 0.f))
	     * glm::rotate(glm::radians(rot.z), glm::vec3(0.f, 0.f, 1.f));
}

/// Knochen-Rahmen: Modell -y -> Knochenrichtung, Modell x -> Gelenkachse (Ellbogen knickt um x)
glm::mat4 bone(const glm::vec3 &from, const glm::vec3 &dir, const glm::vec3 &hinge)
{
	const glm::vec3 Y = -glm::normalize(dir);
	glm::vec3 X = hinge - Y * glm::dot(hinge, Y);
	X = glm::length(X) > 1e-5f ? glm::normalize(X) : glm::vec3(1.f, 0.f, 0.f);
	const glm::vec3 Z = glm::cross(X, Y);
	return glm::mat4(glm::vec4(X, 0.f), glm::vec4(Y, 0.f), glm::vec4(Z, 0.f), glm::vec4(from, 1.f));
}

bool isActive(const DROID *d, int slot)
{
	if (d->sMove.Status != MOVEINACTIVE && d->sMove.Status != MOVEHOVER) { return true; }   // geht/faehrt
	switch (d->action)
	{
	case DACTION_ATTACK:
	case DACTION_MOVETOATTACK:
	case DACTION_ROTATETOATTACK:
	case DACTION_MOVEFIRE:
		return true;
	default:
		break;
	}
	return d->asWeaps[slot].lastFired != 0 && gameTime - d->asWeaps[slot].lastFired < 2500;
}
}

bool solve(const DROID *psDroid, int slot, const WEAPON_STATS &st, float pitchDeg, int recoil, bool button, Pose &out)
{
	if (st.armsRig.isEmpty()) { return false; }
	const Rig *r = rigOf(st.armsRig);
	if (r == nullptr) { return false; }
	// Haltung: im Stand Parade, sonst Huefte. (Nutzer 03.12. 20:32) als Ablauf: Gewehr herunternehmen und an die Huefte (lower), wieder
	// in den Paradeanschlag heraufziehen - der linke Arm zieht es herauf (raise); beide Wege als Bezier ueber ihre Zwischenhaltung
	float t = 0.f;
	int dirUp = 0;
	if (!button && psDroid != nullptr)
	{
		State &s = s_state[(static_cast<uint64_t>(psDroid->id) << 3) | static_cast<uint64_t>(slot & 7)];
		// (Nutzer 03.12. 22:11 "beim Gehen zeigt das Gewehr nicht nach vorne, es geht NUR beim Schiessen nach vorne"): Gehen an der
		// tatsaechlichen Bewegung erkennen (wie die Beine im Gang-System), nicht nur am Bewegungs-Status
		const bool moved = s.seen != 0 && (psDroid->pos.x != s.px || psDroid->pos.y != s.py);
		s.px = psDroid->pos.x; s.py = psDroid->pos.y;
		if (moved || isActive(psDroid, slot)) { s.active = graphicsTime; }
		const int target = (s.active != 0 && graphicsTime - s.active < 1500) ? 1 : 0;
		if (s.seen == 0) { s.t = static_cast<float>(target); s.target = target; }
		else
		{
			s.target = target;
			const float dt = static_cast<float>(std::min<uint32_t>(500, graphicsTime - s.seen));
			if (target == 1) { s.t = std::min(1.f, s.t + dt / static_cast<float>(r->downMs)); }
			else { s.t = std::max(0.f, s.t - dt / static_cast<float>(r->upMs)); }
		}
		s.seen = graphicsTime;
		t = s.t;
		dirUp = s.target == 0 ? 1 : 0;
		if (graphicsTime - s_prune > 10000)
		{
			s_prune = graphicsTime;
			for (auto it = s_state.begin(); it != s_state.end();) { if (graphicsTime - it->second.seen > 10000) { it = s_state.erase(it); } else { ++it; } }
		}
	}
	const float w = t * t * (3.f - 2.f * t);   // weich anfahren und abbremsen
	const float k = st.recoilValue > 0 ? std::clamp(std::abs(static_cast<float>(recoil)) / std::max(1.f, st.recoilValue / 10.f), 0.f, 1.f) : 0.f;
	const Hold &mid = dirUp ? (r->hasRaise ? r->holdRaise : r->parade) : (r->hasLower ? r->holdLower : r->aim);
	const float a0 = (1.f - w) * (1.f - w), a1 = 2.f * (1.f - w) * w, a2 = w * w;
	const glm::vec3 pos = r->parade.pos * a0 + mid.pos * a1 + r->aim.pos * a2;
	glm::vec3 rot = r->parade.rot * a0 + mid.rot * a1 + r->aim.rot * a2;
	rot.y += pitchDeg * w + k * 3.f;   // Mini-Rueckstoss: Muendung zuckt leicht hoch
	const glm::mat4 G = glm::translate(pos) * euler(rot) * glm::translate(glm::vec3(0.f, 0.f, k * 0.9f));
	out.gun = G * glm::translate(-glm::vec3(st.armGrip[0], st.armGrip[1], st.armGrip[2]));
	const glm::vec3 grip = glm::vec3(G[3]);
	const glm::vec3 fore = glm::vec3(out.gun * glm::vec4(st.armFore[0], st.armFore[1], st.armFore[2], 1.f));
	out.nArms = 0;
	const glm::mat3 gunRot(out.gun);
	for (int side = 0; side < 2; ++side)
	{
		const glm::vec3 S = r->shoulder[side];
		const glm::vec3 H = side == 0 ? grip : fore;                 // Hand (Griffpunkt)
		const glm::vec3 T = H + gunRot * r->wrist[side];             // Handgelenk: von dort greift die Hand nach vorn um die Waffe
		const glm::vec3 pole = side == 0 ? r->poleR : glm::vec3(-r->poleR.x, r->poleR.y, r->poleR.z);
		const glm::vec3 d = T - S;
		const float dist = std::max(1e-4f, glm::length(d));
		const float dc = std::min(dist, (r->upper + r->lower) * 0.999f);
		const glm::vec3 dn = d / dist;
		const float cg = (r->upper * r->upper + dc * dc - r->lower * r->lower) / (2.f * r->upper * dc);
		const float g = std::acos(std::clamp(cg, -1.f, 1.f));
		glm::vec3 p = pole - dn * glm::dot(pole, dn);
		p = glm::length(p) > 1e-5f ? glm::normalize(p) : glm::vec3(0.f, 0.f, 1.f);
		if (r->elbowDown > 0.f)
		{
			// Ellbogen zum tiefsten Punkt seines Kreises: der Oberarm haengt so senkrecht wie die Haltung erlaubt
			glm::vec3 pd = glm::vec3(0.f, -1.f, 0.f) - dn * (-dn.y);
			if (glm::length(pd) > 1e-5f)
			{
				const glm::vec3 m = p * (1.f - r->elbowDown) + glm::normalize(pd) * r->elbowDown;
				if (glm::length(m) > 1e-5f) { p = glm::normalize(m); }
			}
		}
		const glm::vec3 E = S + r->upper * (std::cos(g) * dn + std::sin(g) * p);
		const glm::vec3 Tc = S + dn * dc;
		glm::vec3 h = glm::cross(E - S, Tc - E);
		if (glm::length(h) < 1e-5f) { h = glm::vec3(1.f, 0.f, 0.f); }
		out.arms[out.nArms++] = {r->shape[side * 2], bone(S, E - S, h)};
		out.arms[out.nArms++] = {r->shape[side * 2 + 1], bone(E, Tc - E, h)};
		if (r->shape[4 + side] != nullptr)
		{
			// Hand: dreht mit der Waffe (Handgelenk knickt), sitzt am Handgelenk
			glm::mat4 hm(gunRot);
			hm[3] = glm::vec4(Tc, 1.f);
			out.arms[out.nArms++] = {r->shape[4 + side], hm};
		}
	}
	return true;
}

void reset()
{
	s_state.clear();
	s_loaded = false;
	s_rigs.clear();
	s_gen = 0;
}
}
