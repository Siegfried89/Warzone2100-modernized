// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Hitzeflimmern - siehe modheathaze.h
#include "modheathaze.h"
#include "modgfxquality.h"
#include "warzoneconfig.h"

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/piematrix.h"
#include "lib/ivis_opengl/pieclip.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace modheathaze
{
namespace
{
struct Source
{
	Vector3i pos;
	float radius = 64.f, strength = 1.f;
	UDWORD born = 0, life = 600;
};
std::vector<Source> s_src;
struct Screen { float u, v, r, s, d2; };
std::vector<Screen> s_screen;
float s_aspect = 1.f;

bool enabled()
{
	return modgfxquality::level(modgfxquality::Category::Effects) > 0;
}
}

void note(const Vector3i &pos, float radius, float strength, unsigned lifeMs)
{
	if (!enabled()) { return; }
	if (s_src.size() >= 256) { s_src.erase(s_src.begin()); }
	Source s;
	s.pos = pos; s.radius = radius; s.strength = std::clamp(strength, 0.f, 1.f); s.born = realTime; s.life = std::max(50u, lifeMs);
	s_src.push_back(s);
}

void project(const glm::mat4 &m)
{
	s_screen.clear();
	const UDWORD now = realTime;
	s_src.erase(std::remove_if(s_src.begin(), s_src.end(), [now](const Source &s) { return now - s.born > s.life; }), s_src.end());
	if (s_src.empty() || !enabled()) { return; }
	const float W = static_cast<float>(std::max(1, static_cast<int>(pie_GetVideoBufferWidth())));
	const float H = static_cast<float>(std::max(1, static_cast<int>(pie_GetVideoBufferHeight())));
	s_aspect = W / H;
	// Vulkan zaehlt die Bild-Koordinaten von oben, OpenGL von unten
	const bool topOrigin = war_getGfxBackend() == video_backend::vulkan;
	for (const Source &s : s_src)
	{
		const Vector3i a(s.pos.x, s.pos.y + static_cast<int>(s.radius * 0.35f), -s.pos.z);   // Mitte etwas ueber dem Boden (Hitze steigt)
		const Vector3i b(s.pos.x, s.pos.y + static_cast<int>(s.radius * 1.35f), -s.pos.z);
		Vector2i sa(0, 0), sb(0, 0);
		if (pie_RotateProjectWithPerspective(&a, m, &sa) <= 0 || pie_RotateProjectWithPerspective(&b, m, &sb) <= 0) { continue; }
		const float rPix = std::hypot(static_cast<float>(sb.x - sa.x), static_cast<float>(sb.y - sa.y));
		if (rPix < 3.f) { continue; }
		if (sa.x < -rPix || sa.y < -rPix || sa.x > W + rPix || sa.y > H + rPix) { continue; }
		const float t = static_cast<float>(now - s.born) / static_cast<float>(s.life);
		const float fade = std::min(1.f, t * 6.f) * (1.f - t);   // weich an, langsam aus
		Screen sc;
		sc.u = static_cast<float>(sa.x) / W;
		sc.v = topOrigin ? static_cast<float>(sa.y) / H : 1.f - static_cast<float>(sa.y) / H;
		sc.r = std::min(rPix / H, 0.35f);
		sc.s = s.strength * fade;
		const float dx = sc.u - 0.5f, dy = sc.v - 0.5f;
		sc.d2 = dx * dx + dy * dy - sc.s * 0.1f;
		if (sc.s > 0.01f) { s_screen.push_back(sc); }
	}
	// die naechsten zur Bildmitte (und staerksten) zuerst
	std::sort(s_screen.begin(), s_screen.end(), [](const Screen &x, const Screen &y) { return x.d2 < y.d2; });
	if (s_screen.size() > static_cast<size_t>(MAX_SOURCES)) { s_screen.resize(MAX_SOURCES); }
}

int uniforms(glm::vec4 &params, glm::vec4 src[MAX_SOURCES])
{
	const int n = enabled() ? static_cast<int>(s_screen.size()) : 0;
	const float quality = modgfxquality::level(modgfxquality::Category::Effects) >= 2 ? 1.f : 0.6f;
	params = glm::vec4(static_cast<float>(realTime % 600000u) / 1000.f, static_cast<float>(n), quality, s_aspect);
	for (int i = 0; i < MAX_SOURCES; ++i)
	{
		src[i] = i < n ? glm::vec4(s_screen[static_cast<size_t>(i)].u, s_screen[static_cast<size_t>(i)].v, s_screen[static_cast<size_t>(i)].r, s_screen[static_cast<size_t>(i)].s) : glm::vec4(0.f);
	}
	return n;
}

void reset()
{
	s_src.clear();
	s_screen.clear();
}
}
