// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Waffen im WASD-Modus selbst ausloesen (siehe modwasdfire.h)

#include "modwasdfire.h"
#include "modgroundfire.h"
#include "modlayer.h"
#include "modui.h"

#include "lib/framework/frame.h"
#include "lib/framework/input.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/screen.h"

#include "action.h"
#include "ai.h"
#include "combat.h"
#include "display.h"
#include "display3d.h"
#include "droid.h"
#include "feature.h"
#include "map.h"
#include "objmem.h"
#include "stats.h"
#include "warcam.h"

#include <algorithm>
#include <array>
#include <string>

namespace modwasdfire
{
namespace
{
constexpr unsigned HOLD_MS = 350;   // so lange gilt ein kurzer Tastendruck als "abfeuern, sobald bereit"
struct Req
{
	uint32_t pressed = 0;           // Spielzeit des letzten Drucks
	uint32_t targetId = 0;          // Ziel unter der Maus beim Druck (0 = Boden)
	Vector2i ground{0, 0};
};
std::array<Req, MAX_WEAPONS> s_req{};
uint32_t s_droid = 0;

bool keyHeld(unsigned n)
{
	return n >= 1 && n <= 9 && keyDown(static_cast<KEY_CODE>(KEY_1 + static_cast<int>(n) - 1));
}

} // namespace

DROID *controlled()
{
	if (!getWarCamStatus()) { return nullptr; }
	DROID *d = getTrackingDroid();
	if (d == nullptr || d->died || d->player != selectedPlayer || d->numWeaps == 0) { return nullptr; }
	return d;
}

bool handleKey(unsigned n)
{
	DROID *d = controlled();
	if (d == nullptr || n < 1 || n > d->numWeaps || n > MAX_WEAPONS) { return false; }
	if (s_droid != d->id) { s_req = {}; s_droid = d->id; }
	Req &r = s_req[n - 1];
	r.pressed = std::max(1u, gameTime);
	r.targetId = 0;
	BASE_OBJECT *t = mouseTarget();
	if (t != nullptr && t->player != d->player && !aiCheckAlliances(t->player, d->player) && !modgroundfire::isMarker(t)) { r.targetId = t->id; }
	r.ground = Vector2i(world_coord(mouseTileX) + TILE_UNITS / 2, world_coord(mouseTileY) + TILE_UNITS / 2);
	return true;
}

bool suppressAuto(const DROID *psDroid)
{
	const DROID *d = controlled();
	return d != nullptr && psDroid == d;
}

void tick()
{
	DROID *d = controlled();
	if (d == nullptr) { return; }
	if (s_droid != d->id) { s_req = {}; s_droid = d->id; return; }
	for (unsigned i = 0; i < d->numWeaps && i < MAX_WEAPONS; ++i)
	{
		Req &r = s_req[i];
		if (r.pressed == 0) { continue; }
		const bool held = keyHeld(i + 1);
		if (!held && gameTime - r.pressed > HOLD_MS) { r.pressed = 0; continue; }
		if (held)
		{
			// gehalten: das Ziel folgt der Maus
			BASE_OBJECT *t = mouseTarget();
			r.targetId = (t != nullptr && t->player != d->player && !aiCheckAlliances(t->player, d->player) && !modgroundfire::isMarker(t)) ? t->id : 0;
			r.ground = Vector2i(world_coord(mouseTileX) + TILE_UNITS / 2, world_coord(mouseTileY) + TILE_UNITS / 2);
		}
		BASE_OBJECT *target = r.targetId != 0 ? getBaseObjFromId(r.targetId) : nullptr;
		if (target == nullptr || target->died)
		{
			target = modgroundfire::markerAt(r.ground, d->player, modlayer::layerOf(d).index());
		}
		if (target == nullptr) { continue; }
		actionTargetTurret(d, target, &d->asWeaps[i]);
		if (combFire(&d->asWeaps[i], d, target, static_cast<int>(i)) && !held)
		{
			r.pressed = 0;   // kurzer Druck: ein Schuss (bzw. eine Salve)
		}
	}
}

void drawBar()
{
	const DROID *d = controlled();
	if (d == nullptr) { return; }
	const float s = modui::uiScale();
	const int n = std::min<int>(d->numWeaps, MAX_WEAPONS);
	const int bw = static_cast<int>(150 * s), bh = static_cast<int>(46 * s), gap = static_cast<int>(8 * s);
	const int total = n * bw + (n - 1) * gap;
	const int x0 = static_cast<int>(pie_GetVideoBufferWidth()) / 2 - total / 2;
	const int y0 = static_cast<int>(pie_GetVideoBufferHeight()) - bh - static_cast<int>(150 * s);   // ueber der Einheitengruppen-Leiste
	for (int i = 0; i < n; ++i)
	{
		const WEAPON &w = d->asWeaps[i];
		if (w.nStat == 0 || w.nStat >= asWeaponStats.size()) { continue; }
		const WEAPON_STATS &st = asWeaponStats[w.nStat];
		const int x = x0 + i * (bw + gap);
		const bool firing = s_req[static_cast<size_t>(i)].pressed != 0 && s_droid == d->id;
		modui::wzPanel(x, y0, x + bw, y0 + bh);
		// Taste
		const PIELIGHT keyCol = firing ? pal_RGBA(255, 210, 90, 255) : pal_RGBA(150, 220, 255, 255);
		modui::text(std::to_string(i + 1), x + static_cast<int>(8 * s), y0 + static_cast<int>(4 * s), keyCol, 2);
		// Name
		const std::string name = modui::fit(st.name.toUtf8(), bw - static_cast<int>(40 * s), 0);
		modui::text(name, x + static_cast<int>(30 * s), y0 + static_cast<int>(6 * s), modui::buttonText(firing), 0);
		// Ladebalken: Feuerpause bzw. Nachladen der Salve
		const unsigned pause = std::max(1, weaponFirePause(st, d->player));
		const unsigned reload = static_cast<unsigned>(std::max(0, weaponReloadTime(st, d->player)));
		const int rounds = static_cast<int>(st.upgrade[d->player].numRounds);
		const bool reloading = reload > 0 && w.ammo == 0;
		const unsigned need = reloading ? reload : pause;
		const float k = w.lastFired == 0 ? 1.f : std::clamp(static_cast<float>(gameTime - w.lastFired) / static_cast<float>(need), 0.f, 1.f);
		const int bx0 = x + static_cast<int>(8 * s), bx1 = x + bw - static_cast<int>(8 * s);
		const int by0 = y0 + bh - static_cast<int>(14 * s), by1 = y0 + bh - static_cast<int>(7 * s);
		pie_UniTransBoxFill(static_cast<float>(bx0), static_cast<float>(by0), static_cast<float>(bx1), static_cast<float>(by1), pal_RGBA(10, 14, 30, 200));
		const PIELIGHT barCol = k >= 1.f ? pal_RGBA(90, 230, 120, 230) : (reloading ? pal_RGBA(255, 150, 60, 230) : pal_RGBA(120, 190, 255, 230));
		pie_UniTransBoxFill(static_cast<float>(bx0), static_cast<float>(by0), static_cast<float>(bx0 + (bx1 - bx0) * k), static_cast<float>(by1), barCol);
		// Schuss der Salve
		if (reload > 0 && rounds > 1)
		{
			const int left = reloading && k >= 1.f ? rounds : static_cast<int>(w.ammo);
			const int pip = std::max(2, static_cast<int>(4 * s));
			for (int r = 0; r < std::min(rounds, 12); ++r)
			{
				const int px = bx1 - (r + 1) * (pip + 2);
				const PIELIGHT pc = r < left ? pal_RGBA(255, 230, 140, 230) : pal_RGBA(60, 60, 70, 200);
				pie_UniTransBoxFill(static_cast<float>(px), static_cast<float>(by0 - pip - 3), static_cast<float>(px + pip), static_cast<float>(by0 - 3), pc);
			}
		}
	}
}

void reset()
{
	s_req = {};
	s_droid = 0;
}
}
