// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (10.12./11.12.): Projekt-Fabrik im Supreme-Commander-Stil - siehe modfactorysc.h
#include "modfactorysc.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#include <physfs.h>

#include "lib/framework/frame.h"
#include "lib/framework/file.h"
#include "lib/framework/physfs_ext.h"
#include "lib/framework/trig.h"
#include "lib/framework/fixedpoint.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"

#include "component.h"
#include "droid.h"
#include "modbeam.h"
#include "objmem.h"
#include "structure.h"
#include "structuredef.h"

#if !defined(GLM_ENABLE_EXPERIMENTAL)
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/gtx/transform.hpp>

namespace modfactorysc
{
namespace
{
constexpr float H = 20.f;          // Plattform-Hoehe (Modell-Einheiten, wie w/ar/arfactory.py und factory_sc_gen.py)
constexpr float FACADE_Z = 46.5f;  // Hallenfront nach dem Umbau
constexpr float DECK_Z = -112.f;   // Bauplatz auf dem Deck

struct Door
{
	const iIMDShape *shape = nullptr;
	glm::vec3 lo{0.f}, hi{0.f};
};
Door s_door[3];
const iIMDShape *s_ramp = nullptr, *s_interior = nullptr, *s_emitter = nullptr;
bool s_ok = false;
unsigned s_gen = 0;
UDWORD s_checked = 0;
bool s_checkedOnce = false;

struct State
{
	float open = 0.f;          // Rolltor 0..1
	float prog = 0.f;          // angezeigter Baufortschritt 0..1
	const DROID_TEMPLATE *subj = nullptr;
	UDWORD seen = 0;
};
std::unordered_map<uint32_t, State> s_state;
UDWORD s_prune = 0;

const iIMDShape *loadOverride(int n)
{
	const std::string path = "graphics_overrides/curr/structs/blfact_door" + std::to_string(n) + ".pie";
	if (!PHYSFS_exists(path.c_str())) { return nullptr; }
	std::vector<char> buf;
	if (!loadFileToBufferVector(path.c_str(), buf, false, true) || buf.empty()) { return nullptr; }
	const std::string text(buf.data());
	iIMDBaseShape *b = modelRegisterFromText(WzString::fromUtf8("modfac_ardoor" + std::to_string(n) + ".pie"), text);
	return b != nullptr ? b->displayModel() : nullptr;
}

bool ready()
{
	const bool stale = modelCacheStale(s_gen);
	if (!stale && s_checkedOnce && graphicsTime - s_checked < 3000) { return s_ok; }
	const bool had = s_ok;
	s_checked = graphicsTime;
	// das umgebaute Tor gibt es nur mit der AR-Grafik (lokales Paket); ist sie aus (Einfg), bleibt die Fabrik wie sie ist
	const bool present = PHYSFS_exists("graphics_overrides/curr/structs/blfact_door0.pie") != 0;
	if (present && (stale || !had || !s_checkedOnce))
	{
		for (int i = 0; i < 3; ++i)
		{
			Door &d = s_door[i];
			d.shape = loadOverride(i);
			if (d.shape != nullptr)
			{
				d.lo = glm::vec3(d.shape->min.x, d.shape->min.y, d.shape->min.z);
				d.hi = glm::vec3(d.shape->max.x, d.shape->max.y, d.shape->max.z);
			}
		}
		const iIMDBaseShape *r = modelGet(WzString::fromUtf8("modfac_ramp.pie"));
		const iIMDBaseShape *in = modelGet(WzString::fromUtf8("modfac_interior.pie"));
		const iIMDBaseShape *em = modelGet(WzString::fromUtf8("modfac_emitter.pie"));
		s_ramp = r != nullptr ? r->displayModel() : nullptr;
		s_interior = in != nullptr ? in->displayModel() : nullptr;
		s_emitter = em != nullptr ? em->displayModel() : nullptr;
	}
	s_ok = present && s_door[0].shape != nullptr && s_ramp != nullptr;
	s_checkedOnce = true;
	return s_ok;
}

/// Ausbaustufe der Fabrik aus dem Modellnamen (blfact0/1/2, factory_module1/2) oder -1
int levelOf(const iIMDShape *imd)
{
	if (imd == nullptr) { return -1; }
	const std::string n = modelName(imd).toLower().toStdString();
	const size_t slash = n.find_last_of('/');
	const std::string f = slash == std::string::npos ? n : n.substr(slash + 1);
	if (f.rfind("blfact", 0) == 0 && f.size() > 6 && f[6] >= '0' && f[6] <= '2') { return f[6] - '0'; }
	if (f.rfind("factory_module", 0) == 0) { return 0; }
	return -1;
}

glm::vec3 xf(const glm::mat4 &m, const glm::vec3 &p)
{
	return glm::vec3(m * glm::vec4(p, 1.f));
}

float smooth01(float a, float b, float x)
{
	const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
	return t * t * (3.f - 2.f * t);
}
}

bool active(const STRUCTURE *psStruct, const iIMDShape *strImd)
{
	if (psStruct == nullptr || psStruct->pStructureType == nullptr || psStruct->pStructureType->type != REF_FACTORY) { return false; }
	if (levelOf(strImd) < 0) { return false; }
	return ready();
}

void drawRamp(const STRUCTURE *psStruct, int colour, PIELIGHT brightness, int pieFlag, int pieFlagData, const glm::mat4 &modelMatrix,
              const glm::mat4 &viewMatrix)
{
	(void)psStruct;
	if (s_ramp == nullptr) { return; }
	pie_Draw3DShape(s_ramp, 0, colour, brightness, pieFlag, pieFlagData, modelMatrix, viewMatrix);
}

void drawExtras(const STRUCTURE *psStruct, const iIMDShape *strImd, int colour, PIELIGHT brightness, const glm::mat4 &modelMatrix,
                const glm::mat4 &viewMatrix)
{
	const int lvl = levelOf(strImd);
	if (lvl < 0 || lvl > 2 || s_door[lvl].shape == nullptr || psStruct->pFunctionality == nullptr) { return; }
	if (graphicsTime - s_prune > 20000)
	{
		s_prune = graphicsTime;
		for (auto it = s_state.begin(); it != s_state.end();) { it = graphicsTime - it->second.seen > 20000 ? s_state.erase(it) : std::next(it); }
	}
	const Door &door = s_door[lvl];
	const FACTORY &fac = psStruct->pFunctionality->factory;
	State &st = s_state[psStruct->id];
	const float dt = st.seen == 0 ? 0.f : std::min(0.25f, static_cast<float>(graphicsTime - st.seen) / 1000.f);
	st.seen = graphicsTime;

	// Baufortschritt der Fabrik
	const DROID_TEMPLATE *subj = fac.psSubject;
	const bool building = subj != nullptr && psStruct->status == SS_BUILT;
	const bool hold = fac.timeStartHold != 0;
	float target = 0.f;
	if (building)
	{
		const float total = static_cast<float>(std::max<UDWORD>(1u, calcTemplateBuild(subj)));
		target = std::clamp(1.f - static_cast<float>(fac.buildPointsRemaining) / total, 0.f, 1.f);
	}
	if (subj != st.subj || target + 0.05f < st.prog) { st.prog = target; st.subj = subj; }   // neue Einheit: neu beginnen
	st.prog += (target - st.prog) * std::min(1.f, dt * 4.f);
	const float wantOpen = building ? 1.f : 0.f;
	st.open = std::clamp(st.open + (wantOpen > st.open ? dt / 0.9f : -dt / 1.4f), 0.f, 1.f);

	const float cx = (door.lo.x + door.hi.x) * 0.5f;
	const float dw = std::max(10.f, door.hi.x - door.lo.x), dh = std::max(10.f, door.hi.y - door.lo.y);
	const float dz = door.lo.z;

	// Halle innen hinter dem Tor (nur sichtbar, wenn offen)
	if (st.open > 0.01f && s_interior != nullptr)
	{
		const glm::mat4 m = modelMatrix * glm::translate(glm::vec3(cx, door.lo.y, dz + 0.5f)) * glm::scale(glm::vec3(dw / 70.f * 0.985f, dh / 100.f, 1.f));
		pie_Draw3DShape(s_interior, 0, colour, brightness, 0, 0, m, viewMatrix);
	}
	// Rolltor: rollt nach oben ein (von unten her gestaucht)
	if (st.open < 0.985f)
	{
		const float top = door.hi.y;
		const glm::mat4 m = modelMatrix * glm::translate(glm::vec3(0.f, top, 0.f)) * glm::scale(glm::vec3(1.f, std::max(0.015f, 1.f - st.open), 1.f))
		                    * glm::translate(glm::vec3(0.f, -top, 0.f));
		pie_Draw3DShape(door.shape, 0, colour, brightness, pie_SHADOW, 0, m, viewMatrix);
	}
	// Laserduesen ueber dem Tor (vor der Fassade)
	const glm::vec3 emitPos[2] = { glm::vec3(door.lo.x + std::min(14.f, dw * 0.2f), door.hi.y + 3.f, FACADE_Z - 9.5f),
	                               glm::vec3(door.hi.x - std::min(14.f, dw * 0.2f), door.hi.y + 3.f, FACADE_Z - 9.5f) };
	if (s_emitter != nullptr)
	{
		for (const glm::vec3 &e : emitPos)
		{
			pie_Draw3DShape(s_emitter, 0, colour, brightness, pie_SHADOW, 0, modelMatrix * glm::translate(e), viewMatrix);
		}
	}
	if (!building || subj == nullptr || subj->droidType == DROID_TRANSPORTER || subj->droidType == DROID_SUPERTRANSPORTER) { return; }

	// Einheit im Bau: faehrt aus der Halle auf das Deck und entsteht dabei von unten als leuchtendes Netz
	const float p = st.prog;
	const float drive = smooth01(0.06f, 0.55f, p) * smooth01(0.0f, 0.12f, st.open);
	const float zStart = dz + 34.f;
	const glm::vec3 localPos(cx, H, zStart + (DECK_Z - zStart) * drive);
	const glm::vec3 worldPos = xf(modelMatrix, localPos);
	const glm::mat4 rot = glm::rotate(UNDEG(-psStruct->rot.direction), glm::vec3(0.f, 1.f, 0.f));
	DROID ghost(0xF0000000u | (psStruct->id & 0x0FFFFFFFu), psStruct->player);
	droidSetBits(subj, &ghost);
	ghost.pos = Vector3i(static_cast<int>(worldPos.x), static_cast<int>(-worldPos.z), static_cast<int>(worldPos.y));
	ghost.rot = psStruct->rot;
	ghost.illumination = UBYTE_MAX;
	const BODY_STATS *bs = ghost.getBodyStats();
	if (bs == nullptr) { return; }
	const iIMDBaseShape *bodyBase = BODY_IMD(&ghost, ghost.player);
	ghost.sDisplay.imd = const_cast<iIMDBaseShape *>(bodyBase);
	float vehH = 40.f, halfW = 18.f, halfL = 26.f;
	if (bodyBase != nullptr)
	{
		vehH = std::clamp(static_cast<float>(bodyBase->max.y - std::min(0, bodyBase->min.y)) + 22.f, 26.f, 140.f);
		halfW = std::clamp(static_cast<float>(bodyBase->max.x - bodyBase->min.x) * 0.5f, 8.f, 80.f);
		halfL = std::clamp(static_cast<float>(bodyBase->max.z - bodyBase->min.z) * 0.5f, 10.f, 110.f);
	}
	const float build = smooth01(0.02f, 0.92f, p);
	const float cut = worldPos.y + vehH * build;
	const float net = 1.f - smooth01(0.9f, 1.f, p);
	const unsigned c16 = static_cast<unsigned>(std::clamp(cut * 16.f, 0.f, 65535.f));
	const PIELIGHT params = pal_RGBA(static_cast<uint8_t>(c16 >> 8), static_cast<uint8_t>(c16 & 0xFF), static_cast<uint8_t>(std::clamp(net, 0.f, 1.f) * 255.f), 255);
	pie_SetModelFx(params, 0, 255, 4);
	displayCarriedDroid(&ghost, glm::translate(worldPos) * rot, viewMatrix);
	pie_ClearModelFx();

	// Baulaser aus beiden Duesen auf die Baukante, wandern ueber das Fahrzeug
	if (hold || p >= 0.94f) { return; }
	const float t = static_cast<float>(graphicsTime % 600000u) / 1000.f;
	const glm::vec3 tipLocal(0.f, -6.3f, -16.7f);
	for (int i = 0; i < 2; ++i)
	{
		const glm::vec3 from = xf(modelMatrix, emitPos[i] + tipLocal);
		const float a = t * (1.7f + 0.4f * i) + static_cast<float>(i) * 2.1f;
		const glm::vec3 offLocal(std::sin(a) * halfW * 0.75f, 0.f, std::cos(a * 0.83f) * halfL * 0.7f);
		glm::vec3 to = worldPos + glm::vec3(rot * glm::vec4(offLocal, 0.f));
		to.y = std::max(worldPos.y + 2.f, cut - 1.f);
		const float k = 0.85f * smooth01(0.0f, 0.06f, p) * (1.f - smooth01(0.88f, 0.94f, p));
		modbeam::drawBuildLaser(from, to, k, psStruct->id * 3u + static_cast<uint32_t>(i), viewMatrix);
	}

}

void reset()
{
	s_state.clear();
	s_checkedOnce = false;
	s_ok = false;
	for (Door &d : s_door) { d = Door(); }
	s_ramp = s_interior = s_emitter = nullptr;
}
}
