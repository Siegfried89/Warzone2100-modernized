// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Scheinwerfer an Fahrzeugen bei Nacht (siehe modheadlights.h)
#include "modheadlights.h"

#include "lib/framework/frame.h"
#include "lib/framework/fixedpoint.h"
#include "lib/framework/trig.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/pielighting.h"
#include "lib/ivis_opengl/piepalette.h"

#include "baseobject.h"
#include "display3d.h"
#include "droid.h"
#include "game_world.h"
#include "map.h"
#include "modlayer.h"
#include "modburrow.h"
#include "modweather.h"
#include "modwet.h"
#include "stats.h"
#include "structure.h"
#include "terrain.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>

#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/transform.hpp>

namespace modheadlights
{
namespace
{
constexpr size_t DOUBLE_LIT = 40;    // so viele Fahrzeuge (die naechsten zur Kamera) werfen zwei Lichtkegel
constexpr size_t SINGLE_LIT = 60;    // die naechsten danach einen gemeinsamen
constexpr float TILT = 0.16f;        // Kegel leicht nach unten (ca. 9 Grad)
constexpr float BEAM_TILT = 0.0f;    // sichtbarer Lichtkegel waagerecht: (10.12.) vorher 2 Grad nach unten - das Ende schnitt sich in den Boden
                                     // (Gitterstreifen, fehlende Stuecke "Richtung Rumpf" bei Fahrzeugen mit tiefen Lampen)

/// MOD (03.12. 20:32): Cyborgs mit Armen tragen zwei Mini-Scheinwerfer auf der Brust (wie die Space Marines)
bool armsCyborg(const DROID *d)
{
	if (!d->isCyborg() || d->numWeaps == 0 || d->asWeaps[0].nStat == 0) { return false; }
	return !asWeaponStats[d->asWeaps[0].nStat].armsRig.isEmpty();
}

constexpr float ARMS_LAMP[3] = {2.6f, 5.95f, -4.8f};   // rechte Lampe im Oberkoerper (cyarm_torso.pie: Glas der Kegellampe vorn)

bool eligible(const DROID *d)
{
	if (d == nullptr || d->died || d->visibleForLocalDisplay() != UBYTE_MAX)   // nur ganz sichtbare (keine Radar-Punkte)
	{
		return false;
	}
	if (d->droidType == DROID_PERSON || (d->isCyborg() && !armsCyborg(d)) || d->isTransporter())
	{
		return false;
	}
	const PROPULSION_STATS *prop = d->getPropulsionStats();
	if (prop == nullptr || prop->propulsionType == PROPULSION_TYPE_LIFT || prop->propulsionType == PROPULSION_TYPE_LEGGED)
	{
		return false;   // Flieger und Laeufer (Combots) sind keine Fahrzeuge
	}
	return d->sDisplay.frameNumber == frameGetFrameNumber();   // in diesem Bild gezeichnet (auf dem Schirm)
}

/// wie displayComponentObject(): Lage des Fahrzeugs im Bild (ohne Wackeln bei E-Treffern)
glm::mat4 droidMatrix(const DROID *d)
{
	const Spacetime st = interpolateObjectSpacetime(d, graphicsTime);
	glm::vec3 position(static_cast<float>(st.pos.x), static_cast<float>(st.pos.z), static_cast<float>(-st.pos.y));
	position.y += getTerrainVisualObjectHeightDelta(gameWorld.map, st.pos.x, st.pos.y, st.pos.z);
	position.y += modlayer::transitionOffset(d, graphicsTime);
	return glm::translate(position) *
		glm::rotate(UNDEG(-st.rot.direction), glm::vec3(0.f, 1.f, 0.f)) *
		glm::rotate(UNDEG(st.rot.pitch), glm::vec3(1.f, 0.f, 0.f)) *
		glm::rotate(UNDEG(st.rot.roll), glm::vec3(0.f, 0.f, 1.f));
}

/// (Nutzer 10.12. 22:42 "den Ausgangspunkt an die Scheinwerfer anpassen, dass es immer passt"): Vorderflaeche des gezeichneten Modells an
/// (x, y) - kleinstes z (vorn = -z) aller Dreiecke, die ein Strahl entlang +z trifft; false = kein Treffer
bool frontZ(const iIMDShape *imd, float x, float y, float &zOut)
{
	bool hit = false;
	float best = 1e9f;
	for (const iIMDShape *lv = imd; lv != nullptr; lv = lv->next.get())
	{
		const size_t np = lv->points.size();
		for (const iIMDPoly &p : lv->polys)
		{
			if (p.pindex[0] >= np || p.pindex[1] >= np || p.pindex[2] >= np) { continue; }
			const Vector3f &a = lv->points[p.pindex[0]], &b = lv->points[p.pindex[1]], &c = lv->points[p.pindex[2]];
			const float den = (b.y - c.y) * (a.x - c.x) + (c.x - b.x) * (a.y - c.y);
			if (std::fabs(den) < 1e-5f) { continue; }
			const float w0 = ((b.y - c.y) * (x - c.x) + (c.x - b.x) * (y - c.y)) / den;
			const float w1 = ((c.y - a.y) * (x - c.x) + (a.x - c.x) * (y - c.y)) / den;
			const float w2 = 1.f - w0 - w1;
			if (w0 < -1e-4f || w1 < -1e-4f || w2 < -1e-4f) { continue; }
			const float z = w0 * a.z + w1 * b.z + w2 * c.z;
			if (z < best) { best = z; hit = true; }
		}
	}
	if (hit) { zOut = best; }
	return hit;
}

/// Lampe auf die Vorderflaeche des gezeichneten Modells setzen (Varianten, Grafikpakete und andere Modelle als beim Ablesen der Lage):
/// liegt (x, y) neben dem Umriss, rueckt sie nach innen/unten, bis die Front getroffen wird. Je Modell und Lage einmal gerechnet.
glm::vec3 fitToModel(const iIMDShape *imd, glm::vec3 L)
{
	if (imd == nullptr || imd->points.empty()) { return L; }
	struct Key { const iIMDShape *m; int x, y, z; bool operator==(const Key &o) const { return m == o.m && x == o.x && y == o.y && z == o.z; } };
	struct KeyHash { size_t operator()(const Key &k) const { return std::hash<const void *>()(k.m) ^ (static_cast<size_t>(k.x * 73856093) ^ static_cast<size_t>(k.y * 19349663) ^ static_cast<size_t>(k.z * 83492791)); } };
	static std::unordered_map<Key, glm::vec3, KeyHash> s_cache;
	static unsigned s_gen = 0;
	if (modelCacheStale(s_gen)) { s_cache.clear(); }
	const Key key{imd, static_cast<int>(std::lround(L.x * 4.f)), static_cast<int>(std::lround(L.y * 4.f)), static_cast<int>(std::lround(L.z * 4.f))};
	const auto it = s_cache.find(key);
	if (it != s_cache.end()) { return it->second; }
	glm::vec3 out = L;
	float z = 0.f;
	bool ok = frontZ(imd, L.x, L.y, z);
	// neben dem Umriss: schrittweise zur Mitte und nach unten (Lampen sitzen eher unten an der Front)
	for (int k = 1; k <= 12 && !ok; ++k)
	{
		const float f = static_cast<float>(k) / 12.f;
		const float x = L.x * (1.f - 0.6f * f);
		const float y = L.y - (L.y - static_cast<float>(imd->min.y)) * 0.5f * f;
		if (frontZ(imd, x, y, z)) { out.x = x; out.y = y; ok = true; }
	}
	// die Front gehoert zum vorderen Teil des Modells (sonst traf der Strahl einen Aufbau weiter hinten - dann die gelesene Tiefe behalten)
	if (ok && z <= static_cast<float>(imd->min.z) + 0.45f * static_cast<float>(imd->max.z - imd->min.z)) { out.z = z; }
	s_cache.emplace(key, out);
	return out;
}

/// rechte Lampe im Modell (die linke ist gespiegelt): aus body.json, sonst aus den Abmessungen des Rumpfs (vorn = -z); immer auf die
/// Vorderflaeche des tatsaechlich gezeichneten Modells gesetzt
glm::vec3 lampLocal(const DROID *d, float &halfWidth)
{
	const BODY_STATS *b = d->getBodyStats();
	const iIMDBaseShape *picked = (b != nullptr) ? b->pickIMD(d->id) : nullptr;
	const iIMDShape *imd = picked != nullptr ? picked->displayModel() : ((b != nullptr && b->pIMD != nullptr) ? b->pIMD->displayModel() : nullptr);
	halfWidth = 12.f;
	if (armsCyborg(d))
	{
		halfWidth = 3.f;   // klein: Glanzpunkt und kurzer Kegel
		const glm::vec3 c = (imd != nullptr && !imd->connectors.empty()) ? glm::vec3(imd->connectors[0].xzy()) : glm::vec3(0.f, 18.f, 0.f);
		return c + glm::vec3(ARMS_LAMP[0], ARMS_LAMP[1], ARMS_LAMP[2] + 1.5f);   // +1,5: der Aufrufer setzt die Lampe 1,5 nach vorn
	}
	if (imd != nullptr)
	{
		halfWidth = std::max(4.f, static_cast<float>(std::max(-imd->min.x, imd->max.x)));
	}
	if (b != nullptr && b->hasHeadlight)
	{
		return fitToModel(imd, glm::vec3(std::abs(b->headlight[0]), b->headlight[1], b->headlight[2]));
	}
	if (imd == nullptr)
	{
		return glm::vec3(6.f, 10.f, -20.f);
	}
	// wie beim Ausfahren aus dem Tunnel im WZ-Intro: halbe Rumpfbreite, oberer Teil der Frontplatte
	const float y = static_cast<float>(imd->min.y) + 0.66f * static_cast<float>(imd->max.y - imd->min.y);
	return fitToModel(imd, glm::vec3(0.5f * halfWidth, y, static_cast<float>(imd->min.z) + 1.f));
}

/// Ruecklicht rechts im Modell (hinten = +z): aussen, halbe Hoehe
glm::vec3 tailLocal(const DROID *d, float halfWidth)
{
	const BODY_STATS *b = d->getBodyStats();
	const iIMDShape *imd = (b != nullptr && b->pIMD != nullptr) ? b->pIMD->displayModel() : nullptr;
	if (imd == nullptr)
	{
		return glm::vec3(0.6f * halfWidth, 10.f, 20.f);
	}
	const float y = static_cast<float>(imd->min.y) + 0.5f * static_cast<float>(imd->max.y - imd->min.y);
	return glm::vec3(0.62f * halfWidth, y, static_cast<float>(imd->max.z) - 0.5f);
}

struct Cand
{
	glm::vec3 lamp[2];      // Bild-Koordinaten
	glm::vec3 dir;          // Bild-Koordinaten, normiert
	int64_t d2;
	float scale;
};

Vector3i toGame(const glm::vec3 &r)
{
	return Vector3i(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(-r.z));
}

} // namespace

void draw3D(const glm::mat4 &viewMatrix)
{
	// (10.12., Wunsch 07.12. 17:47 "schoene Ambiencebeleuchtung (auch scheinwerfer benutzen)"): im Untergrund ist immer Nacht
	const float kWorld = modlayer::current() == modlayer::UNDERGROUND ? 1.f : modweather::visualNight();
	// (Nutzer 11.12. 21:32 "und scheinwerfer soll der graber natuerlich auch haben in dem moment wo er unter Tage ist"): am Tag leuchten
	// nur die Scheinwerfer der Grabepanzer, die gerade im Fels stecken
	const bool onlyDiggers = kWorld < 0.05f;
	if (onlyDiggers)
	{
		bool any = false;
		for (unsigned p = 0; p < MAX_PLAYERS && !any; ++p)
		{
			for (const DROID *d : gameWorld.objects.droids[p]) { if (modburrow::digging3d(d)) { any = true; break; } }
		}
		if (!any) { return; }
	}
	const float k = onlyDiggers ? 1.f : kWorld;
	static const iIMDBaseShape *s_shape = nullptr, *s_tail = nullptr, *s_beam = nullptr;
	static unsigned s_gen = 0;
	if (modelCacheStale(s_gen))
	{
		s_shape = modelGet(WzString::fromUtf8("modheadlamp.pie"));
		s_tail = modelGet(WzString::fromUtf8("modtaillamp.pie"));
		s_beam = modelGet(WzString::fromUtf8("modheadbeam_soft.pie"));   // (10.12.) weicher Kegel ohne Staubrauschen (headbeam_gen.py)
	}
	const iIMDShape *shape = s_shape != nullptr ? s_shape->displayModel() : nullptr;
	const iIMDShape *tail = s_tail != nullptr ? s_tail->displayModel() : nullptr;
	const iIMDShape *beam = s_beam != nullptr ? s_beam->displayModel() : nullptr;
	const int beamAlpha = std::clamp(static_cast<int>(170.f * k), 0, 255);   // sichtbarer Lichtkegel in der Luft (WZ-Intro)
	const int tailAlpha = std::clamp(static_cast<int>(210.f * k), 0, 255);
	const glm::mat4 bill(glm::transpose(glm::mat3(viewMatrix)));
	const int alpha = std::clamp(static_cast<int>(255.f * k), 0, 255);
	const glm::vec3 cam(glm::inverse(viewMatrix)[3]);   // Kamera in Bild-Koordinaten (fuer die Spiegelbilder im nassen Boden)
	const modlayer::Layer view = modlayer::current();
	std::vector<Cand> cands;
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (const DROID *d : gameWorld.objects.droids[p])
		{
			if (!eligible(d) || modlayer::layerOf(d) != view)
			{
				continue;
			}
			if (onlyDiggers && !modburrow::digging3d(d)) { continue; }
			float halfW = 12.f;
			const glm::vec3 L = lampLocal(d, halfW);
			glm::mat4 M = droidMatrix(d);
			const bool cyb = armsCyborg(d);
			if (cyb)
			{
				// Oberkoerper dreht mit der Waffe: um die Huefte (Anschluss des Rumpfs) drehen
				const BODY_STATS *b = d->getBodyStats();
				const iIMDShape *imd = (b != nullptr && b->pIMD != nullptr) ? b->pIMD->displayModel() : nullptr;
				const glm::vec3 c = (imd != nullptr && !imd->connectors.empty()) ? glm::vec3(imd->connectors[0].xzy()) : glm::vec3(0.f, 18.f, 0.f);
				const Rotation wr = getInterpolatedWeaponRotation(d, 0, graphicsTime);
				M = M * glm::translate(c) * glm::rotate(UNDEG(wr.direction), glm::vec3(0.f, 1.f, 0.f)) * glm::translate(-c);
			}
			Cand c;
			for (int s = 0; s < 2; ++s)
			{
				const float sx = s == 0 ? L.x : -L.x;
				c.lamp[s] = glm::vec3(M * glm::vec4(sx, L.y, L.z - 1.5f, 1.f));   // knapp vor der Panzerung (von hinten verdeckt)
			}
			c.dir = glm::normalize(glm::mat3(M) * glm::vec3(0.f, -TILT, -1.f));
			c.scale = std::clamp(halfW * 0.028f, 0.15f, 0.6f);
			const int64_t dx = static_cast<int64_t>(c.lamp[0].x) - playerPos.p.x, dz = static_cast<int64_t>(-c.lamp[0].z) - playerPos.p.z;
			c.d2 = dx * dx + dz * dz;
			if (shape != nullptr)
			{
				for (int s = 0; s < 2; ++s)
				{
					const glm::mat4 bb = glm::translate(glm::mat4(1.f), c.lamp[s]) * glm::mat4(bill) * glm::scale(glm::mat4(1.f), glm::vec3(c.scale));
					pie_Draw3DShape(shape, 0, 0, WZCOL_WHITE, pie_ADDITIVE, alpha, bb, viewMatrix, 0.f, true);
					modwet::drawLampReflection(shape, c.lamp[s], cam, c.scale, alpha, viewMatrix);   // MOD (01.12.): Spiegelbild im nassen Boden
				}
			}
			// sichtbarer Lichtkegel vor jeder Lampe (wie im WZ-Intro): leicht nach unten, verblasst nach vorn, versinkt im Boden
			if (beam != nullptr)
			{
				const float len = std::clamp(halfW * 7.f + 60.f, 90.f, 400.f);
				// (Nutzer 06.12. 16:26 "Scheinwerfer ist manchmal nicht komplett") der flache Faecher dreht sich um die Kegelachse zur Kamera:
				// nie mehr von der Kante gesehen (vorher zwei feste, gekreuzte Faecher - je nach Blickwinkel war nur ein schmaler Streifen da)
				const glm::vec3 axis = glm::normalize(glm::mat3(M) * glm::vec3(0.f, -std::sin(BEAM_TILT), -std::cos(BEAM_TILT)));
				for (int s = 0; s < 2; ++s)
				{
					const float sx = s == 0 ? L.x : -L.x;
					const glm::vec3 origin = glm::vec3(M * glm::vec4(sx, L.y, L.z - 1.f, 1.f));
					const glm::vec3 toCam = cam - (origin + axis * (0.5f * len));
					glm::vec3 side = glm::cross(axis, toCam);
					if (glm::dot(side, side) < 1e-6f) { side = glm::mat3(M) * glm::vec3(1.f, 0.f, 0.f); }
					side = glm::normalize(side);
					const glm::vec3 up = glm::cross(side, axis);   // Faecher-Normale (zur Kamera)
					// (10.12.) von steil oben liegt der Faecher flach ueber dem Boden und verdoppelt nur die Lichtflaeche - dort schwaecher (wie im
					// Dune-2000-3D-Remake: von oben vor allem das Licht am Boden), von schraeg/flach (KKND) der volle Kegel in der Luft
					const float flatView = std::fabs(glm::normalize(up).y);
					const int viewAlpha = static_cast<int>(static_cast<float>(beamAlpha) * (1.f - 0.6f * std::clamp((flatView - 0.55f) / 0.4f, 0.f, 1.f)));
					const glm::mat4 bm = glm::translate(origin) * glm::mat4(glm::mat3(side, up * 0.05f, -axis)) * glm::scale(glm::vec3(len, len, len));
					// (Nutzer 10.12. 22:42 "wie eine Mischung aus dem KKND 3D Remake und dem Dune 2000 3D Remake, wo sie softer sind ... weich an
					// den Kanten"): ein schmaler Kern und ein breiter, schwacher Schein (Volumen), dazu ein dritter noch breiterer Hauch - die
					// Kanten laufen dadurch weich aus statt an einer Faecherkante zu enden
					pie_Draw3DShape(beam, 0, 0, WZCOL_WHITE, pie_ADDITIVE, viewAlpha * 6 / 10, bm, viewMatrix, 0.f, true);
					const glm::mat4 bmHalo = glm::translate(origin) * glm::mat4(glm::mat3(side, up * 0.05f, -axis)) * glm::scale(glm::vec3(len * 1.8f, len, len * 0.9f));
					pie_Draw3DShape(beam, 0, 0, WZCOL_WHITE, pie_ADDITIVE, viewAlpha * 3 / 10, bmHalo, viewMatrix, 0.f, true);
				}
			}
			// zwei rote Ruecklichter hinten (wie am Lkw im Intro), kleiner, ohne Lichtwurf
			if (tail != nullptr && !cyb)
			{
				const glm::vec3 T = tailLocal(d, halfW);
				for (int s = 0; s < 2; ++s)
				{
					const glm::vec3 tp = glm::vec3(M * glm::vec4(s == 0 ? T.x : -T.x, T.y, T.z + 1.f, 1.f));
					const glm::mat4 bb = glm::translate(glm::mat4(1.f), tp) * glm::mat4(bill) * glm::scale(glm::mat4(1.f), glm::vec3(c.scale * 0.55f));
					pie_Draw3DShape(tail, 0, 0, WZCOL_WHITE, pie_ADDITIVE, tailAlpha, bb, viewMatrix, 0.f, true);
					modwet::drawLampReflection(tail, tp, cam, c.scale * 0.55f, tailAlpha, viewMatrix);   // MOD (01.12.): rot im nassen Boden
				}
			}
			cands.push_back(c);
		}
	}
	// (Wunsch 26.11.) Scheinwerfertuerme: der Scheinwerfer (Sensor-Turm, dreht sich wie ein Sensor) wirft einen langen Lichtkegel schraeg
	// nach unten und echtes Licht auf den Boden - in seiner aktuellen Drehrichtung
	{
		auto &lightsS = getCurrentLightingData().lights;
		int nLit = 0;
		for (unsigned p = 0; p < MAX_PLAYERS; ++p)
		{
			for (const STRUCTURE *st : gameWorld.objects.structures[p])
			{
				if (onlyDiggers) { break; }   // (11.12.) am Tag nur die Grabepanzer im Fels
				if (st == nullptr || st->died || st->status != SS_BUILT || st->pStructureType == nullptr || st->pStructureType->id != "A0BaBaSearchlight") { continue; }
				if (st->visibleForLocalDisplay() != UBYTE_MAX || modlayer::layerOf(st) != view) { continue; }
				const iIMDShape *imd = st->sDisplay.imd != nullptr ? st->sDisplay.imd->displayModel() : nullptr;
				const Vector3i conn = (imd != nullptr && !imd->connectors.empty()) ? imd->connectors[0] : Vector3i(0, 0, 131);
				const Rotation tr = structureGetInterpolatedWeaponRotation(st, 0, graphicsTime);
				glm::vec3 position(static_cast<float>(st->pos.x), static_cast<float>(st->pos.z), static_cast<float>(-st->pos.y));
				const glm::mat4 M = glm::translate(position) * glm::rotate(UNDEG(-st->rot.direction), glm::vec3(0.f, 1.f, 0.f))
				                    * glm::translate(glm::vec3(static_cast<float>(conn.x), static_cast<float>(conn.z), static_cast<float>(conn.y)))
				                    * glm::rotate(UNDEG(tr.direction), glm::vec3(0.f, 1.f, 0.f));
				const glm::vec3 lamp = glm::vec3(M * glm::vec4(0.f, 10.f, -7.f, 1.f));   // Glasscheibe (modsearchlamp.pie)
				if (shape != nullptr)
				{
					const glm::mat4 bb = glm::translate(glm::mat4(1.f), lamp) * glm::mat4(bill) * glm::scale(glm::mat4(1.f), glm::vec3(0.9f));
					pie_Draw3DShape(shape, 0, 0, WZCOL_WHITE, pie_ADDITIVE, alpha, bb, viewMatrix, 0.f, true);
					modwet::drawLampReflection(shape, lamp, cam, 0.9f, alpha, viewMatrix);   // MOD (01.12.): Spiegelbild im nassen Boden
				}
				constexpr float SL_TILT = 0.42f;   // ca. 24 Grad nach unten: der Kegel trifft etwa 5-6 Felder vor dem Turm den Boden
				if (beam != nullptr)
				{
					const glm::mat4 bm = M * glm::translate(glm::vec3(0.f, 10.f, -7.f)) * glm::rotate(-SL_TILT, glm::vec3(1.f, 0.f, 0.f))
					                     * glm::scale(glm::vec3(260.f, 260.f, 900.f));
					pie_Draw3DShape(beam, 0, 0, WZCOL_WHITE, pie_ADDITIVE, std::min(255, beamAlpha + 40), bm, viewMatrix, 0.f, true);
				}
				if (nLit < 24)
				{
					const glm::vec3 dir = glm::normalize(glm::mat3(M) * glm::vec3(0.f, -std::sin(SL_TILT), -std::cos(SL_TILT)));
					LIGHT l;
					l.position = toGame(lamp);
					l.range = 1500;
					l.colour = pal_Colour(255, 250, 235);
					l.intensity = 2.4f * k;
					l.direction = Vector3f(dir.x, dir.y, -dir.z);
					l.cosOuter = 0.94f;   // enger Kegel (ca. 20 Grad)
					lightsS.push_back(l);
					++nLit;
				}
			}
		}
	}
	if (cands.empty())
	{
		return;
	}
	// Lichtkegel: die naechsten zur Kamera mit zwei Kegeln, die folgenden mit einem gemeinsamen
	const size_t n = std::min(cands.size(), DOUBLE_LIT + SINGLE_LIT);
	std::partial_sort(cands.begin(), cands.begin() + static_cast<std::ptrdiff_t>(n), cands.end(), [](const Cand &a, const Cand &b) { return a.d2 < b.d2; });
	auto &lights = getCurrentLightingData().lights;
	for (size_t i = 0; i < n; ++i)
	{
		const Cand &c = cands[i];
		const glm::vec3 dg(c.dir.x, c.dir.y, -c.dir.z);
		// (Nutzer 10.12. 22:42 "diesmal komplett (kein Teil vom Lichtkegel fehlt Richtung Rumpf)"): der Kegel beginnt an der Lampe in
		// Lampenhoehe - der Boden direkt vor der Front lag ausserhalb (bei ~40 Grad unterer Kante erst nach gut 1,2 x Lampenhoehe). Die
		// Lichtquelle sitzt deshalb so weit hinter der Lampe (im Rumpf, dort beleuchtet sie nur Flaechen, die nach hinten zeigen - keine),
		// dass die untere Kegelkante den Boden genau unter der Lampe trifft; der Kegel ist dort so breit wie das Fahrzeug
		const glm::vec3 flat = glm::normalize(glm::vec3(c.dir.x, 0.f, c.dir.z) + glm::vec3(1e-6f, 0.f, 0.f));
		auto pulledBack = [&](const glm::vec3 &lamp) {
			const float ground = static_cast<float>(map_Height(gameWorld.map, std::clamp(static_cast<int>(lamp.x), 0, gameWorld.map.width * TILE_UNITS - 1),
			                                                     std::clamp(static_cast<int>(-lamp.z), 0, gameWorld.map.height * TILE_UNITS - 1)));
			const float h = std::clamp(lamp.y - ground, 4.f, 80.f);
			constexpr float LOWER_EDGE_TAN = 0.95f;   // tan(Neigung 9 Grad + halber Kegel 31 Grad + weicher Rand) ~ tan(43,5 Grad)
			return lamp - flat * (h / LOWER_EDGE_TAN);
		};
		auto spot = [&](const glm::vec3 &pos, float intensity, unsigned range)
		{
			LIGHT l;
			l.position = toGame(pulledBack(pos));
			l.range = range;
			l.colour = pal_Colour(255, 248, 236);   // (10.12. "die Farbe bleibt gleich (weiss wie bisher)") fast weiss, vorher 255/238/205
			l.intensity = intensity * k;
			l.direction = Vector3f(dg.x, dg.y, dg.z);
			l.cosOuter = 0.86f;                       // halber Oeffnungswinkel ca. 31 Grad (Intro: breiter Lichtkegel)
			lights.push_back(l);
		};
		const unsigned range = static_cast<unsigned>(std::clamp(460.f * (0.8f + c.scale), 380.f, 760.f)) + 60u;   // +60: die Quelle sitzt weiter hinten
		if (i < DOUBLE_LIT)
		{
			spot(c.lamp[0], 2.0f, range);   // (10.12.) kraeftigere Lichtflaeche am Boden (Dune-2000-3D-Remake), vorher 1,35
			spot(c.lamp[1], 2.0f, range);
		}
		else
		{
			spot((c.lamp[0] + c.lamp[1]) * 0.5f, 2.8f, range);
		}
	}
}
}
