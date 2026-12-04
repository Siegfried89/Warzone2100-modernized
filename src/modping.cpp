// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Pings wie in Supreme Commander (siehe modping.h)
#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include "lib/framework/vector.h"   // vor glm (Swizzles)
#include "lib/framework/frame.h"
#include "modping.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <glm/gtx/transform.hpp>
#include <physfs.h>

#include "lib/framework/input.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/bitimage.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piematrix.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/screen.h"
#include "lib/sound/audio.h"
#include "lib/sound/audio_id.h"
#include "lib/sound/track.h"

#include "console.h"
#include "display3d.h"
#include "objmem.h"
#include "game_world.h"
#include "map.h"
#include "modlayer.h"
#include "modui.h"
#include "modunitbar.h"

namespace modping
{
namespace
{
// Bilder (w/scping.py, images/scping.img)
constexpr int I_RING0 = 0, I_BLUR0 = 3, I_EDGE0 = 6, I_GLOW0 = 30, I_BTN0 = 33, I_COUNT = 47;   // 45, 46: ping_marker (noch frei)
enum Colour { C_YELLOW, C_RED, C_BLUE };

struct Def
{
	Colour colour;
	PIELIGHT tint;          // weiss = SupCom-Farbe; sonst Umfaerbung (z. B. Gruen fuer Landezone/Erobert)
	const char *label;
	const char *sound;      // audio/scfx (w/scsound.py)
	unsigned lifeMs;
	float radius;           // Weltpunkte
	bool small;             // Klick-Rueckmeldung: klein, kurz, keine Tafel/Randpfeile
};
const PIELIGHT WHITE = {{255, 255, 255, 255}};
const PIELIGHT GREEN = {{120, 255, 130, 255}};
const PIELIGHT TEAL = {{140, 255, 200, 255}};
const PIELIGHT PINK = {{255, 150, 255, 255}};
const Def DEFS[TYPE_COUNT] = {
	{C_YELLOW, WHITE, "Achtung", "sc_ping_alert.ogg", 6000, 170.f, false},
	{C_BLUE, WHITE, "Hierher", "sc_ping_move.ogg", 6000, 170.f, false},
	{C_RED, WHITE, "Angriff", "sc_ping_attack.ogg", 6000, 170.f, false},
	{C_YELLOW, WHITE, "Markierung", "sc_ping_marker.ogg", 60000, 150.f, false},
	{C_RED, WHITE, "ATOMZIEL", "sc_ping_attack.ogg", 16000, 460.f, false},
	{C_RED, WHITE, "Raketenziel", "sc_ping_attack.ogg", 9000, 280.f, false},
	{C_RED, PINK, "Lasersatellit", "sc_ping_attack.ogg", 9000, 300.f, false},
	{C_BLUE, WHITE, "Transport", "sc_ping_move.ogg", 7000, 210.f, false},
	{C_BLUE, TEAL, "Landezone", "sc_ping_move.ogg", 10000, 260.f, false},
	{C_YELLOW, WHITE, "Wir werden angegriffen!", "sc_ping_alert.ogg", 5000, 220.f, false},
	{C_YELLOW, GREEN, "Erobert", "sc_ping_marker.ogg", 6000, 200.f, false},
	{C_RED, WHITE, "Schlacht", "sc_ping_attack.ogg", 7000, 200.f, false},
	{C_BLUE, WHITE, "", nullptr, 700, 75.f, true},
	{C_RED, WHITE, "", nullptr, 700, 75.f, true},
};

struct Spot
{
	Type t = ALERT;
	int ctx = 0;            // 0 Spielwelt (Weltpunkte), 1 Feldzug-Karte (u, v)
	float x = 0.f, y = 0.f;
	unsigned t0 = 0;        // realTime
	std::string label;
	modlayer::Layer layer;
};
std::vector<Spot> s_spots;
constexpr size_t MAX_SPOTS = 64;

bool s_armed = false;
Type s_armedType = ALERT;

IMAGEFILE *s_img = nullptr;
bool s_tried = false;

bool art()
{
	if (!s_tried)
	{
		s_tried = true;
		if (PHYSFS_exists("images/scping.img"))
		{
			s_img = iV_LoadImageFile("images/scping.img");
			if (s_img != nullptr && s_img->numImages() < static_cast<size_t>(I_COUNT)) { iV_FreeImageFile(s_img); s_img = nullptr; }
		}
	}
	return s_img != nullptr;
}

void img(int id, float cx, float cy, float size, PIELIGHT tint, int alpha, const glm::mat4 &mvp = defaultProjectionMatrix())
{
	if (!art() || size < 1.f || alpha <= 0) { return; }
	tint.byte.a = static_cast<UBYTE>(std::clamp(alpha, 0, 255));
	iV_DrawImageFileAnisotropicTint(s_img, static_cast<UWORD>(id), static_cast<int>(cx - size * 0.5f), static_cast<int>(cy - size * 0.5f), Vector2f(size, size), tint, mvp);
}

PIELIGHT plain(Colour c, int alpha)
{
	const UBYTE a = static_cast<UBYTE>(std::clamp(alpha, 0, 255));
	switch (c)
	{
	case C_RED: return pal_RGBA(255, 60, 50, a);
	case C_BLUE: return pal_RGBA(70, 200, 255, a);
	default: return pal_RGBA(255, 210, 60, a);
	}
}

PIELIGHT tinted(const Def &d, int alpha)
{
	PIELIGHT c = plain(d.colour, 255);
	c.byte.r = static_cast<UBYTE>(c.byte.r * d.tint.byte.r / 255);
	c.byte.g = static_cast<UBYTE>(c.byte.g * d.tint.byte.g / 255);
	c.byte.b = static_cast<UBYTE>(c.byte.b * d.tint.byte.b / 255);
	c.byte.a = static_cast<UBYTE>(std::clamp(alpha, 0, 255));
	return c;
}

int trackFor(Type t)
{
	static int cache[TYPE_COUNT];
	static bool init = false;
	if (!init) { std::fill(cache, cache + TYPE_COUNT, -2); init = true; }
	if (cache[t] != -2) { return cache[t]; }
	cache[t] = NO_SOUND;
	if (DEFS[t].sound != nullptr)
	{
		int id = audio_GetIDFromStr(DEFS[t].sound);
		if (id == NO_SOUND) { id = sound_GetTrackIDByName(DEFS[t].sound); }
		if (id > 0) { cache[t] = id; }
	}
	return cache[t];
}

void prune()
{
	const unsigned now = realTime;
	s_spots.erase(std::remove_if(s_spots.begin(), s_spots.end(), [now](const Spot &s) { return now - s.t0 > DEFS[s.t].lifeMs; }), s_spots.end());
}

/// Sichtbarkeit 0..1: kurz einblenden, am Ende ausblenden
float fadeOf(const Spot &s)
{
	const float age = static_cast<float>(realTime - s.t0), life = static_cast<float>(DEFS[s.t].lifeMs);
	const float in = std::min(1.f, age / 150.f), out = std::clamp((life - age) / std::min(800.f, life * 0.4f), 0.f, 1.f);
	return in * out;
}

void push(Spot s)
{
	prune();
	const Def &d = DEFS[s.t];
	// gleiche Art an fast gleicher Stelle: nur erneuern (z. B. mehrere Raketen auf ein Ziel)
	for (Spot &o : s_spots)
	{
		if (o.t == s.t && o.ctx == s.ctx && std::abs(o.x - s.x) + std::abs(o.y - s.y) < (s.ctx == 0 ? d.radius : 0.01f))
		{
			o.t0 = realTime;
			return;
		}
	}
	if (s_spots.size() >= MAX_SPOTS) { s_spots.erase(s_spots.begin()); }
	s_spots.push_back(s);
	static unsigned lastSound[TYPE_COUNT] = {};
	const int tr = trackFor(s.t);
	if (tr > 0 && realTime - lastSound[s.t] > 350u)
	{
		lastSound[s.t] = realTime;
		audio_PlayTrack(tr);
	}
}

// ---------------------------------------------------------------- 3D-Modelle (Ringe flach / stehend)
const iIMDShape *s_ring[3][2][2] = {};   // [Farbe][scharf/weich][flach/stehend]
unsigned s_gen = 0;

bool models()
{
	if (modelCacheStale(s_gen))
	{
		static const char *const COL[3] = {"yellow", "red", "blue"};
		for (int c = 0; c < 3; ++c)
		{
			for (int k = 0; k < 2; ++k)
			{
				for (int o = 0; o < 2; ++o)
				{
					const std::string n = std::string("scping_") + (k == 0 ? "ring_" : "blur_") + COL[c] + (o == 0 ? "_flat.pie" : "_up.pie");
					const iIMDBaseShape *b = modelGet(WzString::fromUtf8(n));
					s_ring[c][k][o] = b != nullptr ? b->displayModel() : nullptr;
				}
			}
		}
	}
	return s_ring[0][0][0] != nullptr;
}

void shape(const iIMDShape *sh, const glm::mat4 &m, PIELIGHT tint, float alpha, const glm::mat4 &viewMatrix)
{
	const int a = std::clamp(static_cast<int>(alpha * 255.f), 0, 255);
	if (sh == nullptr || a <= 0) { return; }
	pie_Draw3DShape(sh, 0, 0, tint, pie_ADDITIVE | pie_NODEPTHWRITE, a, m, viewMatrix, 0.f, true);
}

bool project(float wx, float wy, float h, const glm::mat4 &m, Vector2i &out, int &z)
{
	const Vector3i pos(static_cast<int>(wx), static_cast<int>(h), -static_cast<int>(wy));
	z = pie_RotateProjectWithPerspective(&pos, m, &out);
	return z > 0;
}
} // namespace

void add(Type t, int worldX, int worldY, const std::string &label)
{
	if (t < 0 || t >= TYPE_COUNT) { return; }
	Spot s;
	s.t = t;
	s.ctx = 0;
	s.x = static_cast<float>(worldX);
	s.y = static_cast<float>(worldY);
	s.t0 = realTime;
	s.label = label;
	s.layer = modlayer::current();
	push(s);
}

void addMap(Type t, float u, float v, const std::string &label)
{
	if (t < 0 || t >= TYPE_COUNT) { return; }
	Spot s;
	s.t = t;
	s.ctx = 1;
	s.x = u;
	s.y = v;
	s.t0 = realTime;
	s.label = label;
	push(s);
}

void arm(Type t)
{
	s_armed = true;
	s_armedType = t;
	addConsoleMessage((std::string("Ping \"") + DEFS[t].label + "\": Klick auf Boden, Minikarte oder strategische Karte setzt ihn, Rechtsklick bricht ab").c_str(),
	                  DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
}

void disarm() { s_armed = false; }
bool armed() { return s_armed; }
Type armedType() { return s_armedType; }

void placeArmed(const Vector2i &worldPos)
{
	if (!s_armed) { return; }
	add(s_armedType, worldPos.x, worldPos.y);
	s_armed = false;
}

void draw3D(const glm::mat4 &viewMatrix)
{
	prune();
	if (s_spots.empty() || !models()) { return; }
	const modlayer::Layer view = modlayer::current();
	const glm::mat4 bill(glm::transpose(glm::mat3(viewMatrix)));
	for (const Spot &s : s_spots)
	{
		if (s.ctx != 0 || !(s.layer == view)) { continue; }
		const Def &d = DEFS[s.t];
		const float age = static_cast<float>(realTime - s.t0), f = fadeOf(s);
		const int wx = std::clamp(static_cast<int>(s.x), 0, world_coord(gameWorld.map.width) - 1), wy = std::clamp(static_cast<int>(s.y), 0, world_coord(gameWorld.map.height) - 1);
		const glm::vec3 p(s.x, static_cast<float>(map_Height(gameWorld.map, wx, wy)) + 6.f, -s.y);
		const int c = d.colour;
		if (d.small)
		{
			const float k = age / static_cast<float>(d.lifeMs);
			const float r = d.radius * (1.3f - 0.7f * k);
			shape(s_ring[c][0][0], glm::translate(p) * glm::rotate(glm::radians(age * 0.2f), glm::vec3(0.f, 1.f, 0.f)) * glm::scale(glm::vec3(r / 64.f)), d.tint, 0.9f * f, viewMatrix);
			continue;
		}
		const bool urgent = s.t == NUKE || s.t == UNDERATTACK;
		const float spin = glm::radians(age * 0.04f);
		const float beat = urgent ? 0.85f + 0.15f * std::sin(age * 0.012f) : 1.f;
		shape(s_ring[c][0][0], glm::translate(p) * glm::rotate(spin, glm::vec3(0.f, 1.f, 0.f)) * glm::scale(glm::vec3(d.radius * beat / 64.f)), d.tint, 0.95f * f, viewMatrix);
		// Welle nach aussen (SupCom "blur"-Ring)
		const float period = urgent ? 700.f : 1200.f;
		const float k = std::fmod(age, period) / period;
		shape(s_ring[c][1][0], glm::translate(p) * glm::scale(glm::vec3(d.radius * (0.7f + 1.1f * k) / 64.f)), d.tint, (1.f - k) * 0.8f * f, viewMatrix);
		// stehende Tafel ueber dem Ring (zur Kamera gedreht, wippt)
		const float bob = 8.f * std::sin(age * 0.004f);
		const glm::vec3 top = p + glm::vec3(0.f, 70.f + d.radius * 0.35f + bob, 0.f);
		shape(s_ring[c][0][1], glm::translate(top) * bill * glm::rotate(-spin * 2.f, glm::vec3(0.f, 0.f, 1.f)) * glm::scale(glm::vec3(d.radius * 0.32f / 64.f)), d.tint, 0.9f * f, viewMatrix);
	}
}

void drawOverlay(const glm::mat4 &m)
{
	prune();
	const int W = static_cast<int>(pie_GetVideoBufferWidth()), H = static_cast<int>(pie_GetVideoBufferHeight());
	const float sc = modui::uiScale();
	if (s_armed)
	{
		const std::string t = std::string("Ping: ") + DEFS[s_armedType].label;
		modui::text(t, mouseX() + 18, mouseY() + 14, tinted(DEFS[s_armedType], 255), 1);
	}
	if (s_spots.empty()) { return; }
	const modlayer::Layer view = modlayer::current();
	const int margin = static_cast<int>(30.f * sc);
	const int bottom = H - modunitbar::reservedBottom() - margin;
	for (const Spot &s : s_spots)
	{
		const Def &d = DEFS[s.t];
		if (s.ctx != 0 || d.small || !(s.layer == view)) { continue; }
		const float f = fadeOf(s);
		const float age = static_cast<float>(realTime - s.t0);
		const int wx = std::clamp(static_cast<int>(s.x), 0, world_coord(gameWorld.map.width) - 1), wy = std::clamp(static_cast<int>(s.y), 0, world_coord(gameWorld.map.height) - 1);
		const float h = static_cast<float>(map_Height(gameWorld.map, wx, wy)) + 110.f + d.radius * 0.35f;
		Vector2i sp(0, 0);
		int z = 0;
		const bool front = project(s.x, s.y, h, m, sp, z);
		const std::string &label = s.label.empty() ? std::string(d.label) : s.label;
		if (front && sp.x >= margin && sp.x <= W - margin && sp.y >= margin && sp.y <= bottom)
		{
			if (!label.empty())
			{
				const int tw = modui::textWidth(label, 1);
				modui::text(label, sp.x - tw / 2 + 1, sp.y - static_cast<int>(26.f * sc) + 1, pal_RGBA(0, 0, 0, static_cast<int>(200 * f)), 1);
				modui::text(label, sp.x - tw / 2, sp.y - static_cast<int>(26.f * sc), tinted(d, static_cast<int>(255 * f)), 1);
			}
			continue;
		}
		// ausserhalb: Pfeil am Bildrand (SupCom ping_edge)
		const float cx = static_cast<float>(W) * 0.5f, cy = static_cast<float>(bottom + margin) * 0.5f;
		float dx = static_cast<float>(sp.x) - cx, dy = static_cast<float>(sp.y) - cy;
		if (!front) { dx = -dx; dy = -dy; }
		if (std::abs(dx) + std::abs(dy) < 1.f) { dy = 1.f; }
		const float tx = dx > 0.f ? (static_cast<float>(W - margin) - cx) / dx : (dx < 0.f ? (static_cast<float>(margin) - cx) / dx : 1e9f);
		const float ty = dy > 0.f ? (static_cast<float>(bottom) - cy) / dy : (dy < 0.f ? (static_cast<float>(margin) - cy) / dy : 1e9f);
		const float t = std::min(tx, ty);
		const float ex = cx + dx * t, ey = cy + dy * t;
		const float ang = std::atan2(dy, dx);
		const int oct = (static_cast<int>(std::lround(ang / 0.785398f)) % 8 + 8) % 8;   // 0 rechts, 2 unten, 4 links, 6 oben
		const int dir = (oct + 2) % 8;                                                   // Reihenfolge der Bilder: t tr r br b bl l tl
		const float pulse = 0.85f + 0.15f * std::sin(age * 0.01f);
		const int a = static_cast<int>(255.f * f);
		if (art())
		{
			img(I_GLOW0 + d.colour, ex, ey, 62.f * sc * pulse, d.tint, a * 3 / 4);
			img(I_EDGE0 + d.colour * 8 + dir, ex, ey, 40.f * sc, d.tint, a);
		}
		else
		{
			modui::ring(static_cast<int>(ex), static_cast<int>(ey), static_cast<int>(12.f * sc * pulse), tinted(d, a));
		}
	}
}

void drawRadar(int radarX, int radarY, float pixSizeH, float pixSizeV, const glm::mat4 &mvp)
{
	prune();
	if (s_spots.empty()) { return; }
	const modlayer::Layer view = modlayer::current();
	for (const Spot &s : s_spots)
	{
		const Def &d = DEFS[s.t];
		if (s.ctx != 0 || !(s.layer == view)) { continue; }
		const float x = static_cast<float>(radarX) + (s.x / static_cast<float>(TILE_UNITS) - static_cast<float>(gameWorld.map.scroll.minX)) * pixSizeH;
		const float y = static_cast<float>(radarY) + (s.y / static_cast<float>(TILE_UNITS) - static_cast<float>(gameWorld.map.scroll.minY)) * pixSizeV;
		const float age = static_cast<float>(realTime - s.t0), f = fadeOf(s);
		const float k = std::fmod(age, 900.f) / 900.f;
		const int a = static_cast<int>(255.f * f);
		if (art())
		{
			if (!d.small) { img(I_BLUR0 + d.colour, x, y, 10.f + 18.f * k, d.tint, static_cast<int>(a * (1.f - k)), mvp); }
			img(I_RING0 + d.colour, x, y, d.small ? 7.f : 12.f, d.tint, a, mvp);
		}
		else
		{
			pie_UniTransBoxFill(x - 2.f, y - 2.f, x + 2.f, y + 2.f, tinted(d, a));
		}
	}
}

void drawOnMap(const std::function<bool(const Vector2i &, Vector2i &)> &proj, float scale)
{
	prune();
	const modlayer::Layer view = modlayer::current();
	for (const Spot &s : s_spots)
	{
		const Def &d = DEFS[s.t];
		if (s.ctx != 0 || !(s.layer == view)) { continue; }
		Vector2i sp(0, 0);
		if (!proj(Vector2i(static_cast<int>(s.x), static_cast<int>(s.y)), sp)) { continue; }
		const float age = static_cast<float>(realTime - s.t0), f = fadeOf(s);
		const float k = std::fmod(age, 1100.f) / 1100.f;
		const int a = static_cast<int>(255.f * f);
		const float base = (d.small ? 14.f : 30.f) * scale;
		if (art())
		{
			if (!d.small) { img(I_BLUR0 + d.colour, static_cast<float>(sp.x), static_cast<float>(sp.y), base * (0.8f + 1.2f * k), d.tint, static_cast<int>(a * (1.f - k))); }
			img(I_RING0 + d.colour, static_cast<float>(sp.x), static_cast<float>(sp.y), base, d.tint, a);
		}
		else
		{
			modui::ring(sp.x, sp.y, static_cast<int>(base * 0.5f), tinted(d, a));
		}
		const std::string &label = s.label.empty() ? std::string(d.label) : s.label;
		if (!d.small && !label.empty())
		{
			const int tw = modui::textWidth(label, 0);
			modui::text(label, sp.x - tw / 2, sp.y + static_cast<int>(base * 0.6f), tinted(d, a), 0);
		}
	}
}

void drawMapPings(const std::function<bool(float, float, Vector2i &)> &proj, float scale)
{
	prune();
	for (const Spot &s : s_spots)
	{
		if (s.ctx != 1) { continue; }
		const Def &d = DEFS[s.t];
		Vector2i sp(0, 0);
		if (!proj(s.x, s.y, sp)) { continue; }
		const float age = static_cast<float>(realTime - s.t0), f = fadeOf(s);
		const float k = std::fmod(age, 1100.f) / 1100.f;
		const int a = static_cast<int>(255.f * f);
		const float base = (d.small ? 18.f : 40.f) * scale;
		if (art())
		{
			if (!d.small) { img(I_BLUR0 + d.colour, static_cast<float>(sp.x), static_cast<float>(sp.y), base * (0.8f + 1.3f * k), d.tint, static_cast<int>(a * (1.f - k))); }
			img(I_RING0 + d.colour, static_cast<float>(sp.x), static_cast<float>(sp.y), base, d.tint, a);
		}
		else
		{
			modui::ring(sp.x, sp.y, static_cast<int>(base * 0.5f), tinted(d, a));
		}
		const std::string &label = s.label.empty() ? std::string(d.label) : s.label;
		if (!d.small && !label.empty())
		{
			const int tw = modui::textWidth(label, 1);
			modui::text(label, sp.x - tw / 2 + 1, sp.y + static_cast<int>(base * 0.6f) + 1, pal_RGBA(0, 0, 0, a * 3 / 4), 1);
			modui::text(label, sp.x - tw / 2, sp.y + static_cast<int>(base * 0.6f), tinted(d, a), 1);
		}
	}
}

void drawButton(int k, int x, int y, int w, int h, int state)
{
	k = std::clamp(k, 0, 3);
	if (s_armed && static_cast<int>(s_armedType) == k) { state = 2; }
	if (art())
	{
		iV_DrawImageFileAnisotropic(s_img, static_cast<UWORD>(I_BTN0 + k * 3 + std::clamp(state, 0, 2)), x, y, Vector2f(static_cast<float>(w), static_cast<float>(h)), defaultProjectionMatrix(), 255);
		return;
	}
	const Def &d = DEFS[k];
	pie_UniTransBoxFill(static_cast<float>(x), static_cast<float>(y), static_cast<float>(x + w), static_cast<float>(y + h), state == 2 ? tinted(d, 160) : pal_RGBA(16, 22, 26, 230));
	iV_Box(x, y, x + w - 1, y + h - 1, tinted(d, state == 1 ? 255 : 180));
}

void onUnderAttack(const BASE_OBJECT *obj)
{
	if (obj == nullptr || selectedPlayer >= MAX_PLAYERS || obj->player != selectedPlayer) { return; }
	const int dx = obj->pos.x - playerPos.p.x, dy = obj->pos.y - playerPos.p.z;
	if (dx * dx + dy * dy < 1800 * 1800 && modlayer::layerOf(obj) == modlayer::current()) { return; }   // im Blick: kein Ping
	static std::vector<std::pair<Vector2i, unsigned>> recent;
	recent.erase(std::remove_if(recent.begin(), recent.end(), [](const std::pair<Vector2i, unsigned> &r) { return realTime - r.second > 12000u; }), recent.end());
	for (const auto &r : recent)
	{
		const int ex = r.first.x - obj->pos.x, ey = r.first.y - obj->pos.y;
		if (ex * ex + ey * ey < 1500 * 1500) { return; }
	}
	recent.emplace_back(Vector2i(obj->pos.x, obj->pos.y), realTime);
	Spot s;
	s.t = UNDERATTACK;
	s.x = static_cast<float>(obj->pos.x);
	s.y = static_cast<float>(obj->pos.y);
	s.t0 = realTime;
	s.layer = modlayer::layerOf(obj);
	push(s);
}

void reset()
{
	s_spots.clear();
	s_armed = false;
}
}
