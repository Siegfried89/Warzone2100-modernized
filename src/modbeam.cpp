// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: durchgehende Laserstrahlen wie in Supreme Commander / C&C3 - siehe modbeam.h
#include "modbeam.h"
#include "modscfx.h"

#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <string>

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/pielighting.h"
#include "lib/sound/audio.h"
#include "display3d.h"
#include "game_world.h"
#include "lighting.h"
#include "modlayer.h"
#include "objmem.h"
#include "map.h"
#include "projectiledef.h"
#include "statsdef.h"
#include "droid.h"
#include "orderdef.h"
#include "ai.h"
#include "group.h"
#include "modweapvar.h"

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
	int style = -1;           // (05.12.) SupCom-Strahl (Index in SC_STYLES), -1 = eigener Flimmerstrahl
	modlayer::Layer layer;
	int pulse = 0;            // (10.12.) Minenlaser: 1 rot (klein), 2 gruen (stark) - drei schnell verblassende Zuckungen statt Dauerstrahl
};
std::vector<Beam> s_beams;

// (Nutzer 10.12. 22:26 "Partikeleffekte des Lasers an der Auftreffstelle und der Muendung ... absolut AAA hochwertige Partikeleffekte und
// auch scharfe. Nicht zu gross und verschwommen"): kleine, scharfe Funken (duenne helle Striche in Flugrichtung, mit Schwerkraft)
struct Spark
{
	glm::vec3 pos, vel;       // Zeichenkoordinaten
	unsigned t0 = 0;          // graphicsTime
	float life = 0.3f;        // s
	PIELIGHT colour;
	modlayer::Layer layer;
};
std::vector<Spark> s_sparks;

/// drei Zuckungen im Abstand von 85 ms: kurzer Anstieg (12 ms), dann schnelles weiches Abklingen (Zeitkonstante 26 ms)
float pulseEnvelope(int ageMs)
{
	float k = 0.f;
	for (int i = 0; i < 3; ++i)
	{
		const int t = ageMs - i * 85;
		if (t < 0) { continue; }
		const float a = t < 12 ? static_cast<float>(t) / 12.f : std::exp(-static_cast<float>(t - 12) / 26.f);
		k = std::max(k, a * (i == 0 ? 1.f : 0.85f));
	}
	return k;
}

void addSparks(const glm::vec3 &at, const glm::vec3 &away, int n, PIELIGHT colour, float speed, modlayer::Layer layer)
{
	for (int i = 0; i < n; ++i)
	{
		if (s_sparks.size() > 1500) { s_sparks.erase(s_sparks.begin()); }
		Spark sp;
		sp.pos = at;
		glm::vec3 r(static_cast<float>(rand() % 2001 - 1000), static_cast<float>(rand() % 1001), static_cast<float>(rand() % 2001 - 1000));
		r = glm::normalize(r + 0.001f) ;
		glm::vec3 dir = glm::normalize(r + away * 1.2f);
		sp.vel = dir * (speed * (0.45f + static_cast<float>(rand() % 1000) / 1000.f));
		sp.t0 = graphicsTime;
		sp.life = 0.16f + static_cast<float>(rand() % 1000) / 1000.f * 0.28f;
		sp.colour = colour;
		sp.layer = layer;
		s_sparks.push_back(sp);
	}
}

// (Nutzer 03.12. 18:10 "In allen Farben erstellen. Gruen, rot, blau (staerkstes) usw.") - je Laser eine Farbe, der staerkste blau;
// (04.12. 03:34 "die Farben passend zu den Staerken verteilen"): rot (Blitzlicht, Marine) < orange (Mech) < gruen (Puls) < blau (schwer)
PIELIGHT beamColour(const WEAPON_STATS *st, float &radius)
{
	const WzString &id = st->id;
	radius = 4.f;
	if (id.startsWith("ModRRMiningLaser"))   // (10.12.) Minenlaser: klein rot, stark gruen, beide duenn
	{
		if (id.contains("Heavy")) { radius = 3.2f; return pal_RGBA(70, 255, 100, 255); }
		radius = 2.4f; return pal_RGBA(255, 45, 30, 255);
	}
	if (id.contains("HeavyLaser")) { radius = 6.5f; return pal_RGBA(70, 140, 255, 255); }           // schwerer Laser: blau, dick (staerkster)
	if (id.contains("PULSE") || id.contains("Pulse")) { radius = 4.5f; return pal_RGBA(60, 255, 90, 255); }    // Pulslaser gruen (auch Cyborg-/NEXUS-Puls)
	if (id.contains("MechLaser")) { radius = 4.5f; return pal_RGBA(255, 140, 30, 255); }           // (04.12.) Mech-Laser orange (zwischen Blitzlicht und Puls)
	if (id.contains("ParticleGun")) { radius = 5.f; return pal_RGBA(225, 215, 255, 255); }         // (04.12.) Teilchenkanone weiss-violett (kein Laser)
	if (id.contains("AAGunLaser")) { radius = 3.5f; return pal_RGBA(70, 240, 255, 255); }           // Flak-Laser tuerkis
	if (id.contains("Collective")) { return pal_RGBA(220, 70, 255, 255); }                          // Kollektiv violett
	if (id.contains("AMS")) { radius = 3.f; return pal_RGBA(255, 220, 60, 255); }                   // Raketenabwehr gelb
	return pal_RGBA(255, 50, 40, 255);                                                               // Blitzlicht / Strahl rot
}

// (Nutzer 04.12. 21:25 "Grafiken/Sounds 1:1 aus SupCom als professionelle Platzhalter (z. B. Laser)"): Strahlen aus den SupCom-
// BeamBlueprints (Texturen beam_*, quantum_beam, phason ... - lokales Mod-Paket, w/scfx.py) mit Muendungsfeuer und Einschlag aus den
// SupCom-Effektlisten (modscfx); die Farben je Staerke (Nutzer 04.12. 03:34) bleiben: rote Texturen fuer Rot, sonst passende/getoente.
struct ScStyle
{
	const char *outer, *core;          // Strahl-Texturen (effects/scfx_beam_<tex>.pie)
	PIELIGHT outerTint, coreTint;
	float outerW, coreW;               // halbe Breite = radius x Faktor
	float outerSeg, coreSeg;           // Weltpunkte je Texturlaenge
	const char *muzzle, *hit;          // SupCom-Effektlisten
	float fxScale;                     // Groesse der Effekte (SupCom-Einheit = 24 Weltpunkte, Panzer ~ 5 Einheiten)
};
const ScStyle SC_STYLES[] = {
	// 0 rot (Blitzlicht, Strahl, Marine): Mikrowellenlaser des Monkeylord
	{"beam_red_06", "beam_red_02", {{255, 255, 255, 255}}, {{255, 255, 255, 255}}, 4.0f, 0.9f, 700.f, 180.f, "CMicrowaveLaserMuzzle01", "CMicrowaveLaserEndPoint01", 3.0f},
	// 1 orange (Mech)
	{"beam_red_06", "beam_disruptor", {{255, 170, 70, 255}}, {{255, 200, 110, 255}}, 4.0f, 1.0f, 700.f, 240.f, "CMicrowaveLaserMuzzle01", "CMicrowaveLaserEndPoint01", 3.0f},
	// 2 gruen (Puls): Aeon-Laser-Einschlag
	{"beam_disruptor", "beam_zapper_01", {{70, 255, 100, 255}}, {{190, 255, 200, 255}}, 2.4f, 1.0f, 300.f, 420.f, "AHighIntensityLaserFlash01", "ALightLaserHit02", 3.0f},
	// 3 blau (schwer, staerkster): Aeon-Quantenstrahl
	{"quantum_beam_01", "beam_blue_01", {{255, 255, 255, 255}}, {{255, 255, 255, 255}}, 2.8f, 1.1f, 700.f, 200.f, "APhasonLaserMuzzle01", "TLaserHit02", 3.5f},
	// 4 tuerkis (Flak-Laser)
	{"quantum_beam_01", "beam_zapper_01", {{90, 240, 255, 255}}, {{200, 250, 255, 255}}, 2.2f, 0.9f, 700.f, 420.f, "APhasonLaserMuzzle01", "TLaserHit02", 2.5f},
	// 5 violett (Kollektiv): Phason-Laser
	{"beam_phason_01", "beam_disruptor", {{255, 255, 255, 255}}, {{230, 140, 255, 255}}, 2.6f, 1.0f, 500.f, 240.f, "APhasonLaserMuzzle01", "APhasonLaserImpact01", 3.0f},
	// 6 gelb (Raketenabwehr)
	{"beam_disruptor", "beam_zapper_01", {{255, 220, 70, 255}}, {{255, 245, 190, 255}}, 2.0f, 0.9f, 300.f, 420.f, "CLaserMuzzleFlash02", "ABeamHit01", 2.4f},
	// 7 weiss-violett (Teilchenkanone)
	{"beam_phason_01", "beam_zapper_01", {{255, 255, 255, 255}}, {{240, 230, 255, 255}}, 2.4f, 1.0f, 500.f, 420.f, "APhasonLaserMuzzle01", "APhasonLaserImpact01", 3.0f},
};

int scStyleFor(const WEAPON_STATS *st)
{
	const WzString &id = st->id;
	if (id.contains("HeavyLaser")) { return 3; }
	if (id.contains("PULSE") || id.contains("Pulse")) { return 2; }
	if (id.contains("MechLaser")) { return 1; }
	if (id.contains("ParticleGun")) { return 7; }
	if (id.contains("AAGunLaser")) { return 4; }
	if (id.contains("Collective")) { return 5; }
	if (id.contains("AMS")) { return 6; }
	return 0;
}

std::unordered_map<std::string, const iIMDShape *> s_scBeams;
unsigned s_scGen = 0;

const iIMDShape *scBeam(const char *tex)
{
	if (modelCacheStale(s_scGen)) { s_scBeams.clear(); }
	auto it = s_scBeams.find(tex);
	if (it != s_scBeams.end()) { return it->second; }
	const iIMDBaseShape *b = modelGet(WzString::fromUtf8(std::string("scfx_beam_") + tex + ".pie"));
	const iIMDShape *sh = b != nullptr ? b->displayModel() : nullptr;
	s_scBeams[tex] = sh;
	return sh;
}

bool scReady()
{
	return modscfx::available() && scBeam("beam_red_02") != nullptr;
}

/// Zufall nur fuer die Anzeige (Funkeln): Wert 0..1 aus Zahlen
float twinkle(uint32_t a, uint32_t b)
{
	uint32_t h = a * 2654435761u ^ (b + 0x9E3779B9u + (a << 6) + (a >> 2));
	h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
	return static_cast<float>(h & 0xFFFFFF) / 16777216.f;
}

const iIMDShape *s_spark = nullptr;
const iIMDShape *s_grain[4] = {};   // (03.12. 18:22) Koernchen-Baender (beamfx.py)
const iIMDShape *s_glow = nullptr;
const iIMDShape *s_core = nullptr;

/// Strahl-Grafik (beamfx.py) geladen?
bool beamReady()
{
	static unsigned gen = 0;
	if (modelCacheStale(gen))
	{
		const iIMDBaseShape *sp = modelGet("modbeamspark.pie");
		s_spark = sp != nullptr ? sp->displayModel() : nullptr;
		for (int k = 0; k < 4; ++k)
		{
			const iIMDBaseShape *g = modelGet(WzString::fromUtf8("modbeamr" + std::to_string(k) + ".pie"));
			s_grain[k] = g != nullptr ? g->displayModel() : nullptr;
		}
		const iIMDBaseShape *gl = modelGet("modbeamglow.pie");
		s_glow = gl != nullptr ? gl->displayModel() : nullptr;
		const iIMDBaseShape *co = modelGet("modbeamcore.pie");
		s_core = co != nullptr ? co->displayModel() : nullptr;
	}
	return s_grain[0] != nullptr && s_grain[1] != nullptr && s_grain[2] != nullptr && s_grain[3] != nullptr && s_glow != nullptr && s_core != nullptr;
}

void drawSpark(const glm::vec3 &c, float size, PIELIGHT colour, int alpha, const glm::mat4 &viewMatrix)
{
	if (s_spark == nullptr || alpha <= 0) { return; }
	pie_Draw3DShape(s_spark, 0, 0, colour, pie_ADDITIVE, alpha, glm::translate(c) * glm::scale(glm::vec3(size)), viewMatrix, 0.f, true);
}

// Zeichenkoordinaten (x, Hoehe, -y)
glm::vec3 toRender(const Vector3i &p) { return glm::vec3(static_cast<float>(p.x), static_cast<float>(p.z), -static_cast<float>(p.y)); }

PIELIGHT mixWhite(PIELIGHT c, float w)
{
	return pal_RGBA(static_cast<uint8_t>(c.byte.r + (255 - c.byte.r) * w), static_cast<uint8_t>(c.byte.g + (255 - c.byte.g) * w),
	                static_cast<uint8_t>(c.byte.b + (255 - c.byte.b) * w), 255);
}

glm::vec3 s_camPos(0.f);

/// flaches Band von a nach b, Breite 2*halfWidth, immer zur Kamera gedreht (Modell: x quer -1..1, y laengs 0..1). lift: Lage Richtung
/// Kamera, damit uebereinanderliegende Baender sich nicht streifig gegenseitig verdecken (Tiefenpuffer)
void drawRibbon(const iIMDShape *shape, const glm::vec3 &a, const glm::vec3 &b, float halfWidth, PIELIGHT colour, int alpha, const glm::mat4 &viewMatrix,
                float lift)
{
	if (shape == nullptr || alpha <= 0) { return; }
	const glm::vec3 d = b - a;
	const float len = glm::length(d);
	if (len < 0.5f) { return; }
	const glm::vec3 y = d / len;
	glm::vec3 toCam = s_camPos - (a + b) * 0.5f;
	glm::vec3 x = glm::cross(y, toCam);
	if (glm::length(x) < 1e-3f) { x = glm::cross(y, glm::vec3(0.f, 1.f, 0.f)); }
	x = glm::normalize(x);
	const glm::vec3 z = glm::cross(x, y);
	const glm::mat4 basis(glm::vec4(x * halfWidth, 0.f), glm::vec4(y * len, 0.f), glm::vec4(z, 0.f), glm::vec4(a + z * lift, 1.f));
	pie_Draw3DShape(shape, 0, 0, colour, pie_ADDITIVE, alpha, basis, viewMatrix, 0.f, true);
}

/// (05.12.) SupCom-Strahl: Band aus Abschnitten (je segLen eine Texturlaenge), Textur fliesst (8 Bilder Textur-Animation)
void drawScRibbon(const iIMDShape *shape, const glm::vec3 &A, const glm::vec3 &Z, float halfWidth, float segLen, PIELIGHT tint, int alpha,
                  uint32_t key, const glm::mat4 &viewMatrix, float lift)
{
	if (shape == nullptr || alpha <= 0) { return; }
	const glm::vec3 d = Z - A;
	const float len = glm::length(d);
	if (len < 1.f) { return; }
	const glm::vec3 y = d / len;
	glm::vec3 x = glm::cross(y, s_camPos - (A + Z) * 0.5f);
	if (glm::length(x) < 1e-3f) { x = glm::cross(y, glm::vec3(0.f, 1.f, 0.f)); }
	x = glm::normalize(x);
	const glm::vec3 z = glm::cross(x, y);
	const int frame = static_cast<int>((graphicsTime / 45u + key) % 8u);
	const int n = std::max(1, static_cast<int>(std::ceil(len / std::max(40.f, segLen))));
	const float sl = len / static_cast<float>(n);
	for (int i = 0; i < n; ++i)
	{
		const glm::vec3 a = A + y * (sl * static_cast<float>(i));
		const glm::mat4 basis(glm::vec4(x * halfWidth, 0.f), glm::vec4(y * sl, 0.f), glm::vec4(z, 0.f), glm::vec4(a + z * lift, 1.f));
		pie_Draw3DShape(shape, frame, 0, tint, pie_ADDITIVE, alpha, basis, viewMatrix, 0.f, true);
	}
}

void drawScBeam(const ScStyle &st, const glm::vec3 &A, const glm::vec3 &Z, float radius, float k, uint32_t key, const glm::mat4 &viewMatrix)
{
	const float fl = 0.85f + 0.3f * twinkle(key, graphicsTime / 40);
	drawScRibbon(scBeam(st.outer), A, Z, radius * st.outerW, st.outerSeg, st.outerTint, static_cast<int>(255.f * k * fl), key, viewMatrix, 0.f);
	drawScRibbon(scBeam(st.core), A, Z, radius * st.coreW, st.coreSeg, st.coreTint, static_cast<int>(255.f * k), key * 7u + 3u, viewMatrix, 1.f);
}

/// (Nutzer 03.12. 18:22 Bilder MechWarrior 5, 18:42 "Die strahlen sollen eigentlich duenn sein ... das Flimmermuster viel schaerfer und
/// weniger verschwommen"): duenner Strahl aus harten, pixelgenauen Funkel-Koernchen (Textur etwa 1:1 im Bild), schmaler Schein, harter
/// heller Kern. Das Muster wechselt jedes Bild je Abschnitt (Flimmern).
void drawGrainBeam(const glm::vec3 &A, const glm::vec3 &Z, float radius, PIELIGHT colour, float k, uint32_t key, const glm::mat4 &viewMatrix)
{
	const glm::vec3 d = Z - A;
	const float len = glm::length(d);
	if (len < 1.f) { return; }
	const uint32_t frame = graphicsTime / 33;
	const float fl = 0.8f + 0.4f * twinkle(key, frame);
	const float w = radius * 0.8f;                                                                              // halbe Breite: duenn
	drawRibbon(s_glow, A, Z, w * 2.5f, colour, static_cast<int>(95.f * k * fl), viewMatrix, 0.f);              // schmaler Schein
	const float segLen = 200.f;                                                                                 // 128 Bildpunkte je Abschnitt: etwa 1:1
	const int n = std::max(1, static_cast<int>(std::ceil(len / segLen)));
	for (int i = 0; i < n; ++i)
	{
		const glm::vec3 a = A + d * (static_cast<float>(i) / n), b = A + d * (static_cast<float>(i + 1) / n);
		const int v = static_cast<int>(twinkle(key + static_cast<uint32_t>(i) * 977u, frame) * 4.f) & 3;
		const int v2 = (v + 1 + static_cast<int>(twinkle(key ^ static_cast<uint32_t>(i), frame + 50u) * 3.f)) & 3;
		drawRibbon(s_grain[v], a, b, w, mixWhite(colour, 0.1f), static_cast<int>(255.f * k), viewMatrix, 0.5f);            // Funkel-Koernchen
		drawRibbon(s_grain[v2], a, b, w * 0.6f, mixWhite(colour, 0.5f), static_cast<int>(255.f * k * fl), viewMatrix, 1.f);  // hellere Mitte
	}
	drawRibbon(s_core, A, Z, w * 0.3f, mixWhite(colour, 0.75f), static_cast<int>(255.f * k), viewMatrix, 1.5f);  // harter Kern
}

/// (Nutzer 03.12. 18:10/18:22, Bilder MechWarrior 5: "so flimmerig", "Die sollen SO aussehen") - Koernchen-Strahl plus leuchtende
/// Muendung und Einschlag. key: fester Wert je Strahl.
void drawFlickerBeam(const glm::vec3 &A, const glm::vec3 &Z, float radius, PIELIGHT colour, float k, uint32_t key, const glm::mat4 &viewMatrix,
                     bool muzzleBall)
{
	drawGrainBeam(A, Z, radius, colour, k, key, viewMatrix);
	if (!muzzleBall) { return; }
	const float fl = 0.75f + 0.5f * twinkle(key, graphicsTime / 35);
	drawSpark(A, radius * 2.5f * fl, mixWhite(colour, 0.6f), static_cast<int>(255.f * k), viewMatrix);   // leuchtende Muendung
	drawSpark(A, radius * 5.f, colour, static_cast<int>(110.f * k * fl), viewMatrix);
	drawSpark(Z, radius * 2.5f * fl, mixWhite(colour, 0.5f), static_cast<int>(230.f * k), viewMatrix);   // Einschlag
	drawSpark(Z, radius * 4.5f, colour, static_cast<int>(90.f * k * fl), viewMatrix);
}
}

bool isBeamWeapon(const WEAPON_STATS *psStats)
{
	return psStats != nullptr && psStats->weaponSubClass == WSC_ENERGY;
}

void onFired(const PROJECTILE *psProj, const WEAPON_STATS *psStats, const SIMPLE_OBJECT *psAttacker, const BASE_OBJECT *psTarget, int weaponSlot)
{
	if (psProj == nullptr || !isBeamWeapon(psStats)) { return; }
	// MOD (Wunsch 07.12. 13:56 "die anzahl der laserstrahlen einstellen"): Waffen-Variante (modweapvar) - mehrere Strahlen je Schuss,
	// aus den Muendungen ihres Modells (z. B. Laser aus einer Raketenbatterie); hat das Modell weniger Muendungen, nebeneinander versetzt.
	// Nur Anzeige: Treffer und Schaden bleiben der eine Schuss der Waffe.
	const DROID *psDroid = (psAttacker != nullptr && psAttacker->type == OBJ_DROID) ? static_cast<const DROID *>(psAttacker) : nullptr;
	const bool skinned = psDroid != nullptr && modweapvar::skin(psDroid, weaponSlot) != 0;
	const int nBeams = skinned ? modweapvar::beams(psDroid, weaponSlot) : 1;
	const int nMuzzles = skinned ? modDroidMuzzleCount(psDroid, weaponSlot) : 0;
	int firstConn = 0;
	if (skinned && nMuzzles > 1 && psDroid->asWeaps[weaponSlot].shotsFired > 0)
	{
		firstConn = static_cast<int>((psDroid->asWeaps[weaponSlot].shotsFired - 1) % static_cast<unsigned>(nMuzzles));
	}
	const glm::vec2 dir2 = glm::vec2(static_cast<float>(psProj->dst.x - psProj->src.x), static_cast<float>(psProj->dst.y - psProj->src.y));
	const float dirLen = glm::length(dir2);
	const glm::vec2 side = dirLen > 1.f ? glm::vec2(-dir2.y, dir2.x) / dirLen : glm::vec2(1.f, 0.f);
	const float spacing = nBeams > 1 ? std::min(6.f, 30.f / static_cast<float>(nBeams - 1)) : 0.f;
	for (int k = 0; k < nBeams; ++k)
	{
		if (s_beams.size() >= MAX_BEAMS) { s_beams.erase(s_beams.begin()); }
		Beam b;
		b.src = psProj->src;
		b.dst = psProj->dst;
		if (skinned)
		{
			Vector3i m;
			if (nMuzzles > 0 && modCalcDroidMuzzleVisual(psDroid, &m, weaponSlot, (firstConn + k) % std::max(1, nMuzzles))) { b.src = m; }
			if (nMuzzles < nBeams && nMuzzles <= 1)   // eine Muendung: Strahlen nebeneinander
			{
				const float o = (static_cast<float>(k) - static_cast<float>(nBeams - 1) * 0.5f) * spacing;
				b.src.x += static_cast<int>(std::lround(side.x * o));
				b.src.y += static_cast<int>(std::lround(side.y * o));
			}
			// am Ziel fast zusammen (leicht gefaechert, damit sich die Strahlen nicht decken)
			const float t = (static_cast<float>(k) - static_cast<float>(nBeams - 1) * 0.5f) * 1.5f;
			b.dst.x += static_cast<int>(std::lround(side.x * t));
			b.dst.y += static_cast<int>(std::lround(side.y * t));
		}
		if (psAttacker != nullptr)
		{
			b.srcId = psAttacker->id;
			b.srcOff = b.src - psAttacker->pos;
		}
		if (psTarget != nullptr && !psTarget->died)
		{
			b.dstId = psTarget->id;
			b.dstHeight = std::clamp(psProj->dst.z - psTarget->pos.z, 0, 200);
		}
		b.t0 = gameTime;
		b.colour = beamColour(psStats, b.radius);
		if (nBeams > 1) { b.radius *= std::max(0.55f, 1.f - 0.08f * static_cast<float>(nBeams)); }
		const WEAPON_STATS *mining = psStats->id.startsWith("ModRRMiningLaser") ? psStats : nullptr;
		if (mining == nullptr && skinned)
		{
			const int mi = modweapvar::modelIndex(modweapvar::skin(psDroid, weaponSlot));
			if (mi > 0 && static_cast<size_t>(mi) < asWeaponStats.size() && asWeaponStats[static_cast<size_t>(mi)].id.startsWith("ModRRMiningLaser")) { mining = &asWeaponStats[static_cast<size_t>(mi)]; }
		}
		if (mining != nullptr)
		{
			b.colour = beamColour(mining, b.radius);
			// (10.12.) auch im Kampf der zuckende Puls mit Funken (kein Dauerstrahl, kein SupCom-Strahl)
			b.pulse = mining->id.contains("Heavy") ? 2 : 1;
			b.layer = psAttacker != nullptr ? modlayer::layerOf(psAttacker) : modlayer::HOME;
			const glm::vec3 A = glm::vec3(static_cast<float>(b.src.x), static_cast<float>(b.src.z), -static_cast<float>(b.src.y));
			const glm::vec3 Z = glm::vec3(static_cast<float>(b.dst.x), static_cast<float>(b.dst.z), -static_cast<float>(b.dst.y));
			const glm::vec3 back = glm::length(A - Z) > 1.f ? glm::normalize(A - Z) : glm::vec3(0.f, 1.f, 0.f);
			addSparks(Z, back, b.pulse == 2 ? 14 : 9, mixWhite(b.colour, 0.45f), b.pulse == 2 ? 330.f : 260.f, b.layer);
			addSparks(A, -back, 3, mixWhite(b.colour, 0.6f), 120.f, b.layer);
			s_beams.push_back(b);
			continue;
		}
		if (scReady())
		{
			b.style = scStyleFor(psStats);
			const ScStyle &st = SC_STYLES[b.style];
			const float holdS = static_cast<float>(HOLD_MS) / 1000.f;
			if (st.muzzle != nullptr) { modscfx::templateFor(st.muzzle, b.src, holdS, st.fxScale); }
			if (st.hit != nullptr && k == 0) { modscfx::templateFor(st.hit, b.dst, holdS, st.fxScale); }
		}
		b.layer = psAttacker != nullptr ? modlayer::layerOf(psAttacker) : modlayer::HOME;
		s_beams.push_back(b);
	}
}

void drawDesignators(const glm::mat4 &viewMatrix);

namespace
{
/// Funken: duenne helle Striche entlang der Flugrichtung (Bewegungsunschaerfe), werden zum Ende kleiner und dunkler
void drawSparks(const glm::mat4 &viewMatrix)
{
	if (s_sparks.empty()) { return; }
	const modlayer::Layer view = modlayer::current();
	const float g = -900.f;
	s_sparks.erase(std::remove_if(s_sparks.begin(), s_sparks.end(), [](const Spark &sp) {
		return static_cast<float>(graphicsTime - std::min(graphicsTime, sp.t0)) / 1000.f > sp.life;
	}), s_sparks.end());
	if (!beamReady()) { return; }
	for (const Spark &sp : s_sparks)
	{
		if (sp.layer != view) { continue; }
		const float t = static_cast<float>(graphicsTime - std::min(graphicsTime, sp.t0)) / 1000.f;
		const float f = t / sp.life;
		const glm::vec3 p = sp.pos + sp.vel * t + glm::vec3(0.f, 0.5f * g * t * t, 0.f);
		const glm::vec3 v = sp.vel + glm::vec3(0.f, g * t, 0.f);
		const glm::vec3 tail = p - v * 0.018f;   // Strich: ~18 ms Weg
		const int a = static_cast<int>(255.f * (1.f - f * f));
		drawRibbon(s_core, tail, p, 0.55f * (1.f - 0.5f * f), sp.colour, a, viewMatrix, 0.f);
	}
}
}

void miningPulse(const DROID *psDroid, int weaponSlot, const Vector3i &hit)
{
	if (psDroid == nullptr || weaponSlot < 0 || weaponSlot >= static_cast<int>(psDroid->numWeaps) || psDroid->asWeaps[weaponSlot].nStat == 0) { return; }
	const WEAPON_STATS *st = &asWeaponStats[psDroid->asWeaps[weaponSlot].nStat];
	if (const unsigned sk = modweapvar::skin(psDroid, weaponSlot))
	{
		const int mi = modweapvar::modelIndex(sk);
		if (mi > 0 && static_cast<size_t>(mi) < asWeaponStats.size()) { st = &asWeaponStats[static_cast<size_t>(mi)]; }
	}
	if (s_beams.size() >= MAX_BEAMS) { s_beams.erase(s_beams.begin()); }
	Beam b;
	Vector3i m;
	if (modCalcDroidMuzzleVisual(psDroid, &m, weaponSlot, 0)) { b.src = m; }
	else { b.src = psDroid->pos + Vector3i(0, 0, 30); }
	b.dst = hit;
	b.srcId = psDroid->id;
	b.srcOff = b.src - psDroid->pos;
	b.t0 = gameTime;
	b.colour = beamColour(st, b.radius);
	b.pulse = st->id.contains("Heavy") ? 2 : 1;
	b.layer = modlayer::layerOf(psDroid);
	s_beams.push_back(b);
	const glm::vec3 A(static_cast<float>(b.src.x), static_cast<float>(b.src.z), -static_cast<float>(b.src.y));
	const glm::vec3 Z(static_cast<float>(hit.x), static_cast<float>(hit.z), -static_cast<float>(hit.y));
	const glm::vec3 back = glm::length(A - Z) > 1.f ? glm::normalize(A - Z) : glm::vec3(0.f, 1.f, 0.f);
	addSparks(Z, back, b.pulse == 2 ? 12 : 8, mixWhite(b.colour, 0.45f), b.pulse == 2 ? 320.f : 250.f, b.layer);
	addSparks(A, -back, 2, mixWhite(b.colour, 0.6f), 110.f, b.layer);
	// Klang: eigener Minenlaser-Klang (sound_mininglaser.py), am Einschlag
	static int s_trk[2] = { -2, -2 };
	const int which = b.pulse == 2 ? 1 : 0;
	if (s_trk[which] == -2) { s_trk[which] = audio_GetTrackID(which ? "modmining_laser_green.ogg" : "modmining_laser_red.ogg"); }
	if (s_trk[which] >= 0 && modlayer::layerOf(psDroid) == modlayer::current()) { audio_PlayStaticTrack(hit.x, hit.y, s_trk[which]); }
}

void draw(const glm::mat4 &viewMatrix)
{
	s_camPos = glm::vec3(glm::inverse(viewMatrix)[3]);
	// Sichttest (nur mit Umgebungsvariable WZ_MOD_BEAMTEST): ab 3 s Spielzeit jede Sekunde alle Strahl-Arten nebeneinander an der Blickmitte
	static const bool beamTest = std::getenv("WZ_MOD_BEAMTEST") != nullptr;
	static unsigned testNext = 3000;
	if (beamTest && gameTime >= testNext && scReady())
	{
		testNext = gameTime + 1000;
		const int cx = playerPos.p.x, cy = playerPos.p.z;
		for (int i = 0; i < static_cast<int>(sizeof(SC_STYLES) / sizeof(SC_STYLES[0])); ++i)
		{
			Beam b;
			const int ox = cx - 700, oy = cy - 560 + i * 160;
			b.src = Vector3i(ox, oy, map_Height(gameWorld.map, ox, oy) + 40);
			b.dst = Vector3i(ox + 1400, oy, map_Height(gameWorld.map, ox + 1400, oy) + 20);
			b.t0 = gameTime;
			b.style = i;
			b.radius = i == 3 ? 6.5f : 4.5f;
			b.layer = modlayer::current();
			const ScStyle &st = SC_STYLES[i];
			modscfx::templateFor(st.muzzle, b.src, 0.42f, st.fxScale);
			modscfx::templateFor(st.hit, b.dst, 0.42f, st.fxScale);
			s_beams.push_back(b);
		}
	}
	drawDesignators(viewMatrix);
	if (s_beams.empty()) { drawSparks(viewMatrix); return; }
	// abgelaufene Strahlen entfernen
	s_beams.erase(std::remove_if(s_beams.begin(), s_beams.end(), [](const Beam &b) {
		return static_cast<int>(graphicsTime) - static_cast<int>(b.t0) > static_cast<int>(HOLD_MS + FADE_MS);
	}), s_beams.end());
	if (s_beams.empty() || !beamReady()) { drawSparks(viewMatrix); return; }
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
		const float k = b.pulse != 0 ? pulseEnvelope(age)
		                             : (age < static_cast<int>(HOLD_MS) ? 1.f : 1.f - static_cast<float>(age - static_cast<int>(HOLD_MS)) / static_cast<float>(FADE_MS));
		if (k <= 0.01f) { continue; }
		Vector3i a = b.src, z = b.dst;
		const auto s = found.find(b.srcId);
		if (s != found.end()) { a = s->second->pos + b.srcOff; }
		const auto t = found.find(b.dstId);
		if (t != found.end()) { z = t->second->pos + Vector3i(0, 0, b.dstHeight); }
		const glm::vec3 A = toRender(a), Z = toRender(z);
		if (b.pulse != 0)
		{
			// Minenlaser: duenner, sehr heller Kern, knapper Schein, kleine scharfe Lichtpunkte an Muendung und Einschlag
			drawRibbon(s_glow, A, Z, b.radius * 2.2f, b.colour, static_cast<int>(120.f * k), viewMatrix, 0.f);
			drawRibbon(s_core, A, Z, b.radius * 0.55f, mixWhite(b.colour, 0.7f), static_cast<int>(255.f * k), viewMatrix, 1.f);
			drawSpark(A, b.radius * 1.6f, mixWhite(b.colour, 0.7f), static_cast<int>(255.f * k), viewMatrix);
			drawSpark(Z, b.radius * 2.0f, mixWhite(b.colour, 0.55f), static_cast<int>(255.f * k), viewMatrix);
			drawSpark(Z, b.radius * 4.0f, b.colour, static_cast<int>(90.f * k), viewMatrix);
		}
		else if (b.style >= 0 && scReady()) { drawScBeam(SC_STYLES[b.style], A, Z, b.radius, k, b.t0 * 31u + b.srcId, viewMatrix); }
		else { drawFlickerBeam(A, Z, b.radius, b.colour, k, b.t0 * 31u + b.srcId, viewMatrix, true); }
		// Licht an Muendung und Einschlag
		for (const Vector3i &at : { a, z })
		{
			LIGHT lt;
			lt.position = Vector3i(at.x, at.z + 20, at.y);
			lt.range = 380;
			lt.colour = b.colour;
			lt.intensity = (b.pulse != 0 ? 1.1f : 1.6f) * k;
			lights.lights.push_back(lt);
		}
	}
	drawSparks(viewMatrix);
}

// (Wunsch 06.12. 14:44 "das ist aus dem urspruenglichen WZ-Briefing"): der rote Ziellaser - haarduenn, ruhig (kein Flimmern), heller
// Kern in schwachem roten Schein, am Ziel ein roter Leuchtfleck wie im Briefing-Film
const PIELIGHT LASER_RED = { 255, 34, 22, 255 };

/// halbe Breite in Welteinheiten fuer "px" Bildpunkte an der Mitte von a..z (haarduenne Linien bleiben in jeder Zoomstufe sichtbar)
float pxWidth(const glm::vec3 &a, const glm::vec3 &z, float px, float minWorld)
{
	const float dist = glm::length(s_camPos - (a + z) * 0.5f);
	return std::max(minWorld, px * dist * 0.00105f);
}

/// coreW/glowW: halbe Breite in Bildpunkten
void drawRedLaser(const glm::vec3 &a, const glm::vec3 &z, float coreW, int coreA, float glowW, int glowA, const glm::mat4 &viewMatrix)
{
	drawRibbon(s_glow, a, z, pxWidth(a, z, glowW, 1.f), LASER_RED, glowA, viewMatrix, 0.f);
	drawRibbon(s_core, a, z, pxWidth(a, z, coreW, 0.3f), mixWhite(LASER_RED, 0.2f), coreA, viewMatrix, 0.5f);
}

/// waagerechter Ring (Funksignal) aus kurzen Laser-Stuecken
void drawRing(const glm::vec3 &c, float radius, float w, PIELIGHT colour, int alpha, const glm::mat4 &viewMatrix)
{
	if (alpha <= 0 || radius < 0.5f) { return; }
	const int n = radius < 12.f ? 10 : 16;
	glm::vec3 prev = c + glm::vec3(radius, 0.f, 0.f);
	for (int i = 1; i <= n; ++i)
	{
		const float ang = 6.2831853f * static_cast<float>(i) / static_cast<float>(n);
		const glm::vec3 cur = c + glm::vec3(std::cos(ang) * radius, 0.f, std::sin(ang) * radius);
		drawRibbon(s_core, prev, cur, pxWidth(prev, cur, w, 0.3f), colour, alpha, viewMatrix, 0.5f);
		prev = cur;
	}
}

struct TipRec { glm::vec3 p; uint32_t time; };
std::unordered_map<uint32_t, TipRec> s_tips;

/// Ende des Verbindungslasers an einer Einheit: ihre Antennenspitze (falls im letzten Bild gezeichnet), sonst etwas ueber ihr
glm::vec3 linkPoint(const DROID *d)
{
	auto it = s_tips.find(d->id);
	if (it != s_tips.end() && graphicsTime - it->second.time <= 150u) { return it->second.p; }
	return toRender(d->pos + Vector3i(0, 0, d->isCyborg() || d->droidType == DROID_PERSON ? 14 : 22));
}

void drawCommandLinks(const glm::mat4 &viewMatrix)
{
	// (Wunsch 06.12. 14:44 "die Verbindung eines Commanders mit seinen Einheiten mit einem superduennen schwachen roten Laser
	// visualisieren ... und eine schwache, duenne, weniger sichtbare Version zwischen den einzelnen Einheiten ... von der Antenne leicht
	// sichtbar Signale"): fuer eigene und verbuendete Kommandeure. Jede Verbindung traegt alle paar Sekunden ein Datenpaket (heller Punkt mit
	// kurzem Schweif) vom Kommandeur zur Einheit; kommt es an, geht von ihrer Antenne ein kleiner roter Funkring aus. Der Kommandeur sendet
	// langsame Ringe. Gewaehlt (Kommandeur oder ein Mitglied): kraeftiger. Nur Anzeige.
	if (selectedPlayer >= MAX_PLAYERS) { return; }
	const modlayer::Layer view = modlayer::current();
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		if (p != selectedPlayer && !aiCheckAlliances(p, selectedPlayer)) { continue; }
		for (const DROID *c : gameWorld.objects.droids[p])
		{
			if (c->died || c->droidType != DROID_COMMAND || c->psGroup == nullptr || c->psGroup->type != GT_COMMAND || c->psGroup->psCommander != c) { continue; }
			if (!c->visibleForLocalDisplay() || modlayer::layerOf(c) != view) { continue; }
			std::vector<const DROID *> mem;
			bool sel = c->selected;
			for (const DROID *m : c->psGroup->psList)
			{
				if (m == nullptr || m == c || m->died || modlayer::layerOf(m) != view) { continue; }
				if (iHypot((m->pos - c->pos).xy()) > 40 * TILE_UNITS) { continue; }
				mem.push_back(m);
				sel = sel || m->selected;
				if (mem.size() >= 64) { break; }
			}
			const float boost = sel ? 1.9f : 1.f;
			const glm::vec3 src = toRender(c->pos + Vector3i(0, 0, 40));
			// Kommandeur: langsame Funkringe
			{
				const float u = static_cast<float>((graphicsTime + c->id * 331u) % 2600u) / 2600.f;
				drawRing(src, 5.f + u * 40.f, 0.9f, LASER_RED, static_cast<int>(80.f * boost * (1.f - u)), viewMatrix);
				drawSpark(src, 2.6f, mixWhite(LASER_RED, 0.3f), static_cast<int>(150.f * boost), viewMatrix);
			}
			for (const DROID *m : mem)
			{
				const glm::vec3 dst = linkPoint(m);
				drawRedLaser(src, dst, 0.9f, static_cast<int>(85.f * boost), 3.5f, static_cast<int>(18.f * boost), viewMatrix);
				// Datenpaket: Phase 0..0.6 unterwegs, 0.6..0.85 Funkring an der Antenne
				const unsigned period = 3000u + (m->id * 2654435761u >> 20) % 1600u;
				const float u = static_cast<float>((graphicsTime + m->id * 977u) % period) / static_cast<float>(period);
				if (u < 0.6f)
				{
					const float t = u / 0.6f;
					const glm::vec3 head = src + (dst - src) * t;
					const glm::vec3 tail = src + (dst - src) * std::max(0.f, t - 0.07f);
					drawRibbon(s_core, tail, head, pxWidth(tail, head, 1.4f, 0.5f), mixWhite(LASER_RED, 0.4f), static_cast<int>(170.f * boost), viewMatrix, 1.f);
					drawSpark(head, 2.2f, mixWhite(LASER_RED, 0.5f), static_cast<int>(210.f * boost), viewMatrix);
				}
				else if (u < 0.85f)
				{
					const float k = (u - 0.6f) / 0.25f;
					drawRing(dst, 2.f + k * 14.f, 0.9f, LASER_RED, static_cast<int>(150.f * boost * (1.f - k)), viewMatrix);
					drawSpark(dst, 2.5f * (1.f - k) + 0.8f, mixWhite(LASER_RED, 0.4f), static_cast<int>(200.f * boost * (1.f - k)), viewMatrix);
				}
			}
			// zwischen den Einheiten: jede mit ihrem naechsten Nachbarn, noch schwaecher und duenner
			std::unordered_set<uint64_t> done;
			for (size_t i = 0; i < mem.size(); ++i)
			{
				size_t best = i;
				int64_t bestD = INT64_MAX;
				for (size_t j = 0; j < mem.size(); ++j)
				{
					if (j == i) { continue; }
					const Vector2i dd = (mem[j]->pos - mem[i]->pos).xy();
					const int64_t d2 = int64_t(dd.x) * dd.x + int64_t(dd.y) * dd.y;
					if (d2 < bestD) { bestD = d2; best = j; }
				}
				if (best == i || bestD > int64_t(12 * TILE_UNITS) * (12 * TILE_UNITS)) { continue; }
				const uint32_t lo = std::min(mem[i]->id, mem[best]->id), hi = std::max(mem[i]->id, mem[best]->id);
				if (!done.insert((uint64_t(lo) << 32) | hi).second) { continue; }
				const glm::vec3 pa = linkPoint(mem[i]), pb = linkPoint(mem[best]);
				drawRibbon(s_core, pa, pb, pxWidth(pa, pb, 0.7f, 0.25f), LASER_RED, static_cast<int>(34.f * boost), viewMatrix, 0.f);
			}
		}
	}
	if (s_tips.size() > 4096) { s_tips.clear(); }
}

void drawDesignators(const glm::mat4 &viewMatrix)
{
	// (Nutzer 03.12. 18:10) Kommandanten zeigen ihr Ziel mit einem Ziellaser - (06.12. 14:44 "den WZ-Strahl durch so einen roten Ziellaser
	// ersetzen") jetzt rot wie im WZ-Briefing: haarduenner ruhiger Strahl, roter Leuchtfleck auf dem Ziel (nur Anzeige)
	if (!beamReady()) { return; }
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
			const float pulse = 0.85f + 0.15f * std::sin(static_cast<float>(graphicsTime % 6283u) * 0.006f + static_cast<float>(d->id));
			drawRedLaser(toRender(a), toRender(z), 1.2f, 220, 4.5f, static_cast<int>(48.f * pulse), viewMatrix);
			drawSpark(toRender(a), 2.5f, mixWhite(LASER_RED, 0.3f), 170, viewMatrix);
			drawSpark(toRender(z), 8.f * pulse, mixWhite(LASER_RED, 0.25f), 200, viewMatrix);   // Leuchtfleck auf dem Ziel
			drawSpark(toRender(z), 20.f, LASER_RED, static_cast<int>(70.f * pulse), viewMatrix);
			LIGHT lt;
			lt.position = Vector3i(z.x, z.z + 10, z.y);
			lt.range = 150;
			lt.colour = LASER_RED;
			lt.intensity = 1.3f;
			getCurrentLightingData().lights.push_back(lt);
		}
	}
	drawCommandLinks(viewMatrix);
}

void drawTractorParticles(const glm::vec3 &top, const glm::vec3 &bottom, float radius, float k, uint32_t key, const glm::mat4 &viewMatrix)
{
	if (k <= 0.01f || !beamReady()) { return; }
	s_camPos = glm::vec3(glm::inverse(viewMatrix)[3]);
	const glm::vec3 d = top - bottom;
	const float len = glm::length(d);
	if (len < 1.f) { return; }
	const glm::vec3 ax = d / len;
	glm::vec3 u = glm::cross(ax, glm::vec3(0.f, 1.f, 0.f));
	if (glm::length(u) < 1e-3f) { u = glm::vec3(1.f, 0.f, 0.f); }
	u = glm::normalize(u);
	const glm::vec3 v = glm::cross(ax, u);
	const float t = static_cast<float>(graphicsTime % 600000u) / 1000.f;
	constexpr int N = 18;
	for (int i = 0; i < N; ++i)
	{
		// jedes Teilchen: eigener Startwinkel, eigenes Tempo; laeuft von unten nach oben und wird oben in den Strahl gesaugt
		const float h1 = twinkle(key + static_cast<uint32_t>(i) * 7919u, 3u);
		const float h2 = twinkle(key + static_cast<uint32_t>(i) * 104729u, 11u);
		const float s = std::fmod(t * (0.9f + 0.8f * h1) + h2, 1.f);
		const float ang = h1 * 6.2831853f + t * (4.f + 3.f * h2) + s * 7.f;
		const float r = radius * (2.4f - 1.9f * s) * (0.6f + 0.4f * h2);
		const glm::vec3 p = bottom + ax * (len * s) + (u * std::cos(ang) + v * std::sin(ang)) * r;
		const float a = k * std::sin(s * 3.14159265f);
		drawSpark(p, 0.55f + 0.5f * h1, pal_RGBA(170, 225, 255, 255), static_cast<int>(240.f * a), viewMatrix);
		drawSpark(p, 1.6f + 0.8f * h2, pal_RGBA(90, 170, 255, 255), static_cast<int>(70.f * a), viewMatrix);
	}
}

void drawBuildLaser(const glm::vec3 &a, const glm::vec3 &z, float k, uint32_t key, const glm::mat4 &viewMatrix)
{
	// MOD (11.12., Vorbild ref/1112_0357/fabrik_supcom_*.png): weiss-blauer Baulaser aus der Duese ueber dem Tor, flimmernd, mit hellem
	// Punkt an Duese und Einschlag
	if (k <= 0.f || !beamReady()) { return; }
	s_camPos = glm::vec3(glm::inverse(viewMatrix)[3]);
	drawFlickerBeam(a, z, 1.3f, pal_RGBA(150, 205, 255, 255), k, key, viewMatrix, true);
}

void drawTractor(const glm::vec3 &top, const glm::vec3 &bottom, float radius, float k, uint32_t key, const glm::mat4 &viewMatrix)
{
	// MOD (03.12., SupCom-Lufttransport): Traktorstrahl - breiter weicher hellblauer Schein und flimmernde Koernchen (wie die Laser)
	if (k <= 0.f) { return; }
	s_camPos = glm::vec3(glm::inverse(viewMatrix)[3]);
	if (scReady() && scBeam("terran_transport_beam_01") != nullptr)
	{
		// (05.12.) SupCom: Transportstrahl der UEF (terran_transport_beam_01 Funken + _02 Verlauf), hellblau getoent
		drawScRibbon(scBeam("terran_transport_beam_02"), bottom, top, radius * 2.0f, 400.f, pal_RGBA(140, 210, 255, 255), static_cast<int>(150.f * k), key, viewMatrix, 0.f);
		drawScRibbon(scBeam("terran_transport_beam_01"), bottom, top, radius * 1.6f, 160.f, pal_RGBA(190, 235, 255, 255), static_cast<int>(255.f * k), key * 5u, viewMatrix, 1.f);
		return;
	}
	if (!beamReady()) { return; }
	const PIELIGHT c = pal_RGBA(120, 200, 255, 255);
	drawRibbon(s_glow, top, bottom, radius * 2.2f, c, static_cast<int>(110.f * k), viewMatrix, 0.f);
	drawGrainBeam(top, bottom, radius * 0.6f, c, k * 0.8f, key, viewMatrix);
}

void reset()
{
	s_sparks.clear();
	s_beams.clear();
	s_tips.clear();
}

void noteAntennaTip(uint32_t droidId, const glm::vec3 &renderPos)
{
	s_tips[droidId] = TipRec { renderPos, graphicsTime };
}
}
