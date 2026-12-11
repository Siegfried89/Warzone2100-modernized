// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54): Ladebalken fuer Einheiten mit vielen Waffen - siehe modreloadbars.h
#include "modreloadbars.h"
#include <algorithm>
#include <vector>
#include "lib/framework/frame.h"
#include "lib/framework/physfs_ext.h"
#include "lib/ivis_opengl/bitimage.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piematrix.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/piestate.h"
#include "droid.h"
#include "droiddef.h"
#include "statsdef.h"
#include "stats.h"

namespace modreloadbars
{
namespace
{
std::vector<DROID *> s_noted;
IMAGEFILE *s_img = nullptr;
bool s_tried = false;

bool imagesReady()
{
	if (!s_tried)
	{
		s_tried = true;
		if (PHYSFS_exists("images/modweapicons.img")) { s_img = iV_LoadImageFile("images/modweapicons.img"); }
	}
	return s_img != nullptr && s_img->imageDefs.size() >= static_cast<size_t>(CAT_COUNT);
}

void bar(int x0, int y0, int w, int armed)
{
	const int fill = std::clamp(w * armed / 100, 0, w);
	pie_BoxFill(x0 - 1, y0 - 1, x0 + w + 1, y0 + 3, WZCOL_RELOAD_BACKGROUND);
	pie_BoxFill(x0, y0, x0 + fill, y0 + 2, WZCOL_RELOAD_BAR);
}
}

Category categoryOf(const WEAPON_STATS *st)
{
	if (st == nullptr) { return CAT_OTHER; }
	switch (st->weaponSubClass)
	{
	case WSC_MGUN: return CAT_MG;
	case WSC_CANNON: return CAT_CANNON;
	case WSC_ROCKET: case WSC_SLOWROCKET: return CAT_ROCKET;
	case WSC_MISSILE: case WSC_SLOWMISSILE: return CAT_MISSILE;
	case WSC_MORTARS: case WSC_HOWITZERS: case WSC_BOMB: return CAT_ARTILLERY;
	case WSC_FLAME: return CAT_FLAME;
	case WSC_ENERGY: case WSC_LAS_SAT: return CAT_LASER;
	case WSC_ELECTRONIC: case WSC_EMP: return CAT_EMP;
	case WSC_AAGUN: return CAT_AA;
	case WSC_GAUSS: return CAT_GAUSS;
	default: return CAT_OTHER;
	}
}

void drawIcon(Category c, int x, int y, int size, unsigned char alpha)
{
	if (!imagesReady() || c < 0 || c >= CAT_COUNT) { return; }
	iV_DrawImageFileAnisotropic(s_img, static_cast<UWORD>(c), x, y, Vector2f(static_cast<float>(size), static_cast<float>(size)), defaultProjectionMatrix(), alpha);
}

bool handles(const DROID *psDroid)
{
	return psDroid != nullptr && psDroid->numWeaps > 3;
}

void note(DROID *psDroid)
{
	s_noted.push_back(psDroid);
}

void drawAll(const glm::mat4 &perspectiveViewMatrix)
{
	if (s_noted.empty()) { return; }
	for (DROID *d : s_noted)
	{
		const int scrX = d->sDisplay.screenX, scrY = d->sDisplay.screenY, scrR = d->sDisplay.screenR;
		if (scrX + scrR < 0 || scrX - scrR > pie_GetVideoBufferWidth() || scrY + scrR < 0 || scrY - scrR > pie_GetVideoBufferHeight()) { continue; }
		// sehr gross im Bild: an jeder Waffe ein eigener kleiner Balken
		if (scrR >= 90)
		{
			for (unsigned i = 0; i < d->numWeaps && i < MAX_WEAPONS; ++i)
			{
				const int armed = droidReloadBar(d, &d->asWeaps[i], static_cast<int>(i));
				if (armed < 0 || armed >= 100) { continue; }
				Vector3i w;
				if (!calcDroidMuzzleBaseLocation(d, &w, static_cast<int>(i))) { continue; }
				const Vector3i pos(w.x, w.z, -w.y);   // Zeichenkoordinaten
				Vector2i s(0, 0);
				pie_RotateProjectWithPerspective(&pos, perspectiveViewMatrix, &s);
				const int bw = 22;
				drawIcon(categoryOf(d->getWeaponStats(static_cast<int>(i))), s.x - bw / 2 - 10, s.y + 3, 9);
				bar(s.x - bw / 2, s.y + 6, bw, armed);
			}
			continue;
		}
		// sonst: je Waffenart ein Balken (Mittelwert), mit Symbol
		int sum[CAT_COUNT] = {}, cnt[CAT_COUNT] = {};
		bool any[CAT_COUNT] = {};
		for (unsigned i = 0; i < d->numWeaps && i < MAX_WEAPONS; ++i)
		{
			const int armed = droidReloadBar(d, &d->asWeaps[i], static_cast<int>(i));
			if (armed < 0) { continue; }
			const Category c = categoryOf(d->getWeaponStats(static_cast<int>(i)));
			sum[c] += std::min(armed, 100);
			++cnt[c];
			if (armed < 100) { any[c] = true; }
		}
		int row = 0;
		const int w = std::max(2 * scrR, 24);
		for (int c = 0; c < CAT_COUNT; ++c)
		{
			if (!any[c] || cnt[c] == 0) { continue; }
			const int y = scrY + scrR + 5 + row * 9;
			drawIcon(static_cast<Category>(c), scrX - w / 2 - 11, y - 3, 9);
			bar(scrX - w / 2, y, w, sum[c] / cnt[c]);
			++row;
		}
	}
	s_noted.clear();
}

void shutdown()
{
	s_noted.clear();
	if (s_img != nullptr) { iV_FreeImageFile(s_img); s_img = nullptr; }
	s_tried = false;
}
}
