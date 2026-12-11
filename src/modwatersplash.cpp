// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54): Einschlaege ins Wasser - siehe modwatersplash.h
#include "modwatersplash.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include "lib/framework/frame.h"
#include "lib/framework/fixedpoint.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/sound/audio.h"
#include "display3d.h"
#include "game_world.h"
#include "map.h"
#include "modlayer.h"
#include <glm/glm.hpp>
#ifndef GLM_ENABLE_EXPERIMENTAL
#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/gtx/transform.hpp>

namespace modwatersplash
{
namespace
{
enum Kind : uint8_t { SMALL = 0, MEDIUM, HEAVY };

struct Splash
{
	glm::vec3 pos;          // Zeichenkoordinaten (x, Hoehe, -y)
	float strength = 1.f;
	Kind kind = MEDIUM;
	uint32_t seed = 0;
	uint32_t t0 = 0;
	modlayer::Layer layer = modlayer::SURFACE;
	bool twin = false;      // Variante: zweite, schraeg versetzte Fontaene
	bool collapse = false;  // Variante (schwer): Saeule stuerzt in eine breite Nebelwalze
	float life = 3.f;
};

std::vector<Splash> s_splashes;
const iIMDShape *s_column = nullptr, *s_ring = nullptr, *s_puff = nullptr, *s_drop = nullptr;
unsigned s_gen = 0;
int s_sndSmall = -2, s_sndMedium = -2, s_sndHeavy = -2;

float r01(uint32_t &s)
{
	s ^= s << 13; s ^= s >> 17; s ^= s << 5;
	return static_cast<float>(s & 0xFFFFFF) / 16777216.f;
}

float smooth01(float x)
{
	x = std::clamp(x, 0.f, 1.f);
	return x * x * (3.f - 2.f * x);
}

bool ready()
{
	if (modelCacheStale(s_gen))
	{
		auto get = [](const char *n) -> const iIMDShape * {
			const iIMDBaseShape *b = modelGet(WzString::fromUtf8(n));
			return b != nullptr ? b->displayModel() : nullptr;
		};
		s_column = get("modsplash_column.pie");
		s_ring = get("modsplash_ring.pie");
		s_puff = get("modsplash_puff.pie");
		s_drop = get("modcrystal_mote.pie");
	}
	return s_column != nullptr && s_ring != nullptr && s_puff != nullptr;
}

/// zur Kamera gedrehte (nur um die Hochachse) Saeule: Breite w, Hoehe h, Neigung tilt (Bogenmass, quer zur Blickrichtung)
void drawColumn(const glm::vec3 &base, float w, float h, float yawToCam, float tilt, int alpha, PIELIGHT tint, const glm::mat4 &view)
{
	if (alpha <= 2 || h < 1.f) { return; }
	const glm::mat4 m = glm::translate(base) * glm::rotate(yawToCam, glm::vec3(0.f, 1.f, 0.f)) * glm::rotate(tilt, glm::vec3(0.f, 0.f, 1.f))
	                    * glm::scale(glm::vec3(w / 32.f, h / 128.f, 1.f));
	pie_Draw3DShape(s_column, 0, 0, tint, pie_TRANSLUCENT, std::min(alpha, 255), m, view, 0.f, true);
}
}

void spawn(int worldX, int worldY, float strength, uint32_t seed)
{
	const int tx = map_coord(worldX), ty = map_coord(worldY);
	if (tx < 0 || ty < 0 || tx >= gameWorld.map.width || ty >= gameWorld.map.height) { return; }
	if (s_splashes.size() > 90) { s_splashes.erase(s_splashes.begin()); }   // Dauerfeuer: aelteste weg
	Splash sp;
	const float wl = static_cast<float>(std::max(map_WaterHeight(gameWorld.map, tx, ty), map_TileHeight(gameWorld.map, tx, ty)));
	sp.pos = glm::vec3(static_cast<float>(worldX), wl + 1.f, -static_cast<float>(worldY));
	sp.strength = std::clamp(strength, 0.15f, 3.f);
	sp.kind = sp.strength < 0.45f ? SMALL : (sp.strength < 1.3f ? MEDIUM : HEAVY);
	sp.seed = seed | 1u;
	sp.t0 = 0;   // Startzeit beim ersten Zeichnen (aus der Spiellogik heraus ist graphicsTime nicht die Zeit der Anzeige)
	sp.layer = modlayer::current();
	uint32_t s = sp.seed;
	sp.twin = sp.kind != SMALL && r01(s) < 0.35f;
	sp.collapse = sp.kind == HEAVY && r01(s) < 0.6f;
	sp.life = sp.kind == SMALL ? 1.6f : (sp.kind == MEDIUM ? 3.2f : 5.0f);
	s_splashes.push_back(sp);
	// Klang: klein der alte Spritzer, mittel/schwer eigene (tools/collapse/splash_sounds.py: Aufschlag, Zischen der Saeule, Tropfenregen)
	int &snd = sp.kind == SMALL ? s_sndSmall : (sp.kind == MEDIUM ? s_sndMedium : s_sndHeavy);
	if (snd == -2) { snd = audio_GetTrackID(sp.kind == SMALL ? "splash.ogg" : (sp.kind == MEDIUM ? "modsplash_medium.ogg" : "modsplash_heavy.ogg")); }
	if (snd >= 0) { audio_PlayStaticTrack(worldX, worldY, snd); }
}

void draw(const glm::mat4 &viewMatrix)
{
	if (s_splashes.empty()) { return; }
	for (Splash &sp : s_splashes) { if (sp.t0 == 0) { sp.t0 = std::max(1u, graphicsTime); } }
	s_splashes.erase(std::remove_if(s_splashes.begin(), s_splashes.end(), [](const Splash &sp) {
		return static_cast<float>(graphicsTime - std::min(graphicsTime, sp.t0)) / 1000.f > sp.life;
	}), s_splashes.end());
	if (!ready()) { return; }
	const modlayer::Layer view = modlayer::current();
	const glm::mat4 bill(glm::transpose(glm::mat3(viewMatrix)));
	const glm::vec3 cam = glm::vec3(glm::inverse(viewMatrix)[3]);
	const PIELIGHT white = pal_RGBA(235, 242, 250, 255);
	const PIELIGHT mist = pal_RGBA(215, 225, 235, 255);
	for (const Splash &sp : s_splashes)
	{
		if (sp.layer != view) { continue; }
		const float t = static_cast<float>(graphicsTime - std::min(graphicsTime, sp.t0)) / 1000.f;
		const float s = sp.strength;
		const float ss = std::sqrt(s);
		uint32_t rs = sp.seed;
		const float yawToCam = std::atan2(cam.x - sp.pos.x, cam.z - sp.pos.z);

		// --- Wassersaeule: schiesst hoch (0,3 s), steht kurz, faellt in sich zusammen (oben zuerst), wird breiter und blasser
		const float H = (sp.kind == SMALL ? 46.f : (sp.kind == MEDIUM ? 190.f : 420.f)) * (0.8f + 0.4f * r01(rs)) * (sp.kind == SMALL ? ss * 1.6f : ss);
		const float W = (sp.kind == SMALL ? 10.f : (sp.kind == MEDIUM ? 36.f : 64.f)) * ss;   // (Test 11.12.) Saeule voller
		const float rise = sp.kind == SMALL ? 0.16f : (sp.kind == MEDIUM ? 0.30f : 0.45f);
		const float hold = sp.kind == SMALL ? 0.05f : 0.25f;
		const float fall = sp.kind == SMALL ? 0.6f : (sp.kind == MEDIUM ? 1.2f : 1.9f);
		float h = 0.f, a = 0.f;
		if (t < rise) { const float k = t / rise; h = H * (1.f - (1.f - k) * (1.f - k) * (1.f - k)); a = 1.f; }
		else if (t < rise + hold) { h = H; a = 1.f; }
		else
		{
			const float k = std::clamp((t - rise - hold) / fall, 0.f, 1.f);
			h = H * (1.f - 0.75f * k * k);
			a = 1.f - smooth01(k);
		}
		const float wNow = W * (0.7f + 0.3f * smooth01(t / rise) + 0.6f * smooth01((t - rise) / (fall + hold)));
		const int ca = static_cast<int>(235.f * a);
		drawColumn(sp.pos, wNow, h, yawToCam, 0.f, ca, white, viewMatrix);
		// zweite und dritte Lage (etwas gedreht, schmaler) geben der Saeule Volumen
		drawColumn(sp.pos, wNow * 0.75f, h * 0.92f, yawToCam + 0.45f, 0.06f, ca * 2 / 3, white, viewMatrix);
		drawColumn(sp.pos, wNow * 0.70f, h * 0.85f, yawToCam - 0.40f, -0.07f, ca * 2 / 3, white, viewMatrix);
		if (sp.twin)   // Doppelfontaene: zweite Saeule schraeg daneben, etwas spaeter
		{
			const float td = 0.09f;
			const float k2 = std::clamp((t - td) / rise, 0.f, 1.f);
			const float h2 = h * 0.62f * (1.f - (1.f - k2) * (1.f - k2));
			const glm::vec3 off(std::cos(sp.seed * 0.001f) * W * 0.9f, 0.f, std::sin(sp.seed * 0.001f) * W * 0.9f);
			drawColumn(sp.pos + off, wNow * 0.7f, h2, yawToCam, (sp.seed & 2u) ? 0.22f : -0.22f, ca * 3 / 4, white, viewMatrix);
		}

		// --- Tropfen-Krone: ballistisch, glitzern (additiv), verschwinden beim Wiedereintauchen
		if (s_drop != nullptr)
		{
			const int nDrops = sp.kind == SMALL ? 10 : (sp.kind == MEDIUM ? 34 : 64);
			const float vUp = (sp.kind == SMALL ? 260.f : (sp.kind == MEDIUM ? 520.f : 760.f)) * (sp.kind == SMALL ? 1.f : ss);
			uint32_t ds = sp.seed ^ 0x9E3779B9u;
			for (int i = 0; i < nDrops; ++i)
			{
				const float ang = r01(ds) * 6.2831853f;
				const float vy = vUp * (0.45f + 0.55f * r01(ds));
				const float vh = (40.f + 170.f * r01(ds)) * (sp.kind == SMALL ? 0.6f : ss);
				const float delay = r01(ds) * rise * 0.8f;
				const float tt = t - delay;
				if (tt <= 0.f) { continue; }
				const float y = vy * tt - 0.5f * 980.f * tt * tt;
				if (y < 0.f) { continue; }
				const glm::vec3 p = sp.pos + glm::vec3(std::cos(ang) * vh * tt, y, std::sin(ang) * vh * tt);
				const float size = (0.2f + 0.22f * r01(ds)) * (sp.kind == HEAVY ? 1.5f : 1.f);
				const int al = static_cast<int>(150.f * (1.f - std::clamp(tt / 2.2f, 0.f, 1.f)));
				pie_Draw3DShape(s_drop, 0, 0, pal_RGBA(200, 225, 255, 255), pie_ADDITIVE, al,
				                glm::translate(p) * bill * glm::scale(glm::vec3(size)), viewMatrix, 0.f, true);
			}
		}

		// --- Schaumringe auf dem Wasser: laufen nach aussen, verblassen; schwere Treffer zweite Ringwelle beim Zusammenfallen
		auto ringAt = [&](float tr, float r0, float r1, float dur, float alpha) {
			if (tr <= 0.f || tr > dur) { return; }
			const float k = tr / dur;
			const float rad = r0 + (r1 - r0) * (1.f - (1.f - k) * (1.f - k));
			const int al = static_cast<int>(alpha * (1.f - smooth01(k)) * 255.f);
			if (al <= 2) { return; }
			const glm::mat4 m = glm::translate(sp.pos + glm::vec3(0.f, 0.6f, 0.f)) * glm::rotate(static_cast<float>(sp.seed % 628u) * 0.01f, glm::vec3(0.f, 1.f, 0.f))
			                    * glm::scale(glm::vec3(rad / 32.f, 1.f, rad / 32.f));
			pie_Draw3DShape(s_ring, 0, 0, white, pie_TRANSLUCENT, al, m, viewMatrix, 0.f, true);
		};
		ringAt(t, W * 0.8f, W * (sp.kind == SMALL ? 3.5f : 5.5f), sp.kind == SMALL ? 1.2f : 2.6f, 0.85f);
		if (sp.kind != SMALL) { ringAt(t - (rise + hold + fall * 0.45f), W * 1.2f, W * 7.5f, 2.4f, 0.65f); }
		if (sp.kind == HEAVY) { ringAt(t - 0.15f, W * 0.5f, W * 10.f, 3.6f, 0.35f); }

		// --- Spruehnebel: Wolken am Fuss (mittel/schwer), steigen langsam, wachsen, verwehen; "collapse": breite Nebelwalze
		if (sp.kind != SMALL)
		{
			const int nPuff = sp.kind == MEDIUM ? 5 : (sp.collapse ? 12 : 8);
			uint32_t ps = sp.seed ^ 0x51ED270Bu;
			for (int i = 0; i < nPuff; ++i)
			{
				const float ang = r01(ps) * 6.2831853f;
				const float start = rise * 0.6f + r01(ps) * (sp.collapse ? rise + hold + fall * 0.5f : rise);
				const float tt = t - start;
				const float dur = 1.6f + 1.4f * r01(ps) + (sp.kind == HEAVY ? 1.0f : 0.f);
				if (tt <= 0.f || tt > dur) { continue; }
				const float k = tt / dur;
				const float out = W * (0.4f + (sp.collapse ? 4.0f : 2.0f) * (1.f - (1.f - k) * (1.f - k)) * (0.5f + 0.5f * r01(ps)));
				const float up = W * 0.5f + H * (sp.collapse ? 0.10f : 0.18f) * k * (0.5f + r01(ps));
				const glm::vec3 p = sp.pos + glm::vec3(std::cos(ang) * out, up, std::sin(ang) * out);
				const float size = W * (0.06f + 0.10f * k) * (1.f + r01(ps)) * (sp.kind == HEAVY ? 1.3f : 1.f);
				const int al = static_cast<int>(120.f * std::sin(std::min(k * 1.5f, 1.f) * 3.14159f * 0.5f) * (1.f - k));
				pie_Draw3DShape(s_puff, 0, 0, mist, pie_TRANSLUCENT, al, glm::translate(p) * bill * glm::scale(glm::vec3(size)), viewMatrix, 0.f, true);
			}
		}
	}
}

void reset()
{
	s_splashes.clear();
}
}
