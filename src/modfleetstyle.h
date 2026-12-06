// SPDX-License-Identifier: GPL-2.0-or-later
//
// Gemeinsamer Zeichenstil der Mod-Menues im Look des Flotten-Designers
// (Verlaufsflaechen, leuchtende Rahmen, Eckwinkel, Farben). Benutzt vom
// Gefechtsmenue (titleui/modskirmish) und vom Forschungsbaum (researchtree/modresearchview).

#ifndef __INCLUDED_SRC_MODFLEETSTYLE_H__
#define __INCLUDED_SRC_MODFLEETSTYLE_H__

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/textdraw.h"

#include <algorithm>
#include <cmath>

namespace modfleet
{
// ---------------------------------------------------------------- Farben (wie der Flotten-Designer)
inline const PIELIGHT COL_TITLE = pal_RGBA(200, 239, 243, 255);
inline const PIELIGHT COL_SUB = pal_RGBA(143, 184, 220, 255);
inline const PIELIGHT COL_GOLD = pal_RGBA(240, 192, 80, 255);
inline const PIELIGHT COL_TEXT = pal_RGBA(200, 212, 240, 255);
inline const PIELIGHT COL_LABEL = pal_RGBA(143, 211, 255, 255);
inline const PIELIGHT COL_ACCENT = pal_RGBA(170, 235, 255, 255);

/// 0..1, sanftes Pulsieren fuer Lichthoefe
inline float pulse(unsigned periodMs)
{
	return 0.5f + 0.5f * std::sin(static_cast<float>(realTime % periodMs) / static_cast<float>(periodMs) * 6.2831853f);
}

inline PIELIGHT rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255)
{
	return pal_RGBA(r, g, b, a);
}

inline PIELIGHT withAlpha(PIELIGHT c, uint8_t a)
{
	c.byte.a = a;
	return c;
}

inline void fillBox(int x0, int y0, int x1, int y1, PIELIGHT c)
{
	if (x1 <= x0 || y1 <= y0) { return; }
	pie_UniTransBoxFill(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1), static_cast<float>(y1), c);
}

/// Senkrechter Verlauf in Streifen
inline void gradientBox(int x0, int y0, int x1, int y1, PIELIGHT top, PIELIGHT bottom, int steps = 12)
{
	const int h = std::max(1, y1 - y0);
	steps = std::max(1, std::min(steps, h));
	for (int i = 0; i < steps; ++i)
	{
		const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(steps);
		PIELIGHT c;
		c.byte.r = static_cast<uint8_t>(top.byte.r + (bottom.byte.r - top.byte.r) * t);
		c.byte.g = static_cast<uint8_t>(top.byte.g + (bottom.byte.g - top.byte.g) * t);
		c.byte.b = static_cast<uint8_t>(top.byte.b + (bottom.byte.b - top.byte.b) * t);
		c.byte.a = static_cast<uint8_t>(top.byte.a + (bottom.byte.a - top.byte.a) * t);
		fillBox(x0, y0 + h * i / steps, x1, y0 + h * (i + 1) / steps, c);
	}
}

/// Waagerechter Verlauf (fuer gewaehlte Zeilen)
inline void hGradientBox(int x0, int y0, int x1, int y1, PIELIGHT left, PIELIGHT right, int steps = 16)
{
	const int w = std::max(1, x1 - x0);
	steps = std::max(1, std::min(steps, w));
	for (int i = 0; i < steps; ++i)
	{
		const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(steps);
		PIELIGHT c;
		c.byte.r = static_cast<uint8_t>(left.byte.r + (right.byte.r - left.byte.r) * t);
		c.byte.g = static_cast<uint8_t>(left.byte.g + (right.byte.g - left.byte.g) * t);
		c.byte.b = static_cast<uint8_t>(left.byte.b + (right.byte.b - left.byte.b) * t);
		c.byte.a = static_cast<uint8_t>(left.byte.a + (right.byte.a - left.byte.a) * t);
		fillBox(x0 + w * i / steps, y0, x0 + w * (i + 1) / steps, y1, c);
	}
}

/// Rahmen mit Lichthof nach aussen
inline void glowFrame(int x0, int y0, int x1, int y1, PIELIGHT col, int glow, float strength)
{
	for (int g = glow; g >= 1; --g)
	{
		PIELIGHT c = col;
		c.byte.a = static_cast<uint8_t>(std::clamp(strength * 110.f * (1.f - static_cast<float>(g - 1) / static_cast<float>(glow)), 0.f, 255.f));
		iV_Box(x0 - g, y0 - g, x1 + g, y1 + g, c);
	}
	PIELIGHT c = col; c.byte.a = 255;
	iV_Box(x0, y0, x1, y1, c);
}

/// Leuchtende Eckwinkel wie am Flotten-Designer
inline void cornerAccents(int x0, int y0, int x1, int y1, int len, PIELIGHT col)
{
	const PIELIGHT glow = withAlpha(col, 70);
	for (int t = 0; t < 4; ++t)
	{
		const PIELIGHT c = (t < 3) ? col : glow;
		const int o = t - 2;
		fillBox(x0 + o, y0 + o, x0 + len, y0 + o + 1, c); fillBox(x0 + o, y0 + o, x0 + o + 1, y0 + len, c);
		fillBox(x1 - len, y0 + o, x1 - o, y0 + o + 1, c); fillBox(x1 - o - 1, y0 + o, x1 - o, y0 + len, c);
		fillBox(x0 + o, y1 - o - 1, x0 + len, y1 - o, c); fillBox(x0 + o, y1 - len, x0 + o + 1, y1 - o, c);
		fillBox(x1 - len, y1 - o - 1, x1 - o, y1 - o, c); fillBox(x1 - o - 1, y1 - len, x1 - o, y1 - o, c);
	}
}

/// MOD (Wunsch 01.12. 14:01 "alle UIs ... auf dieses Design - es gilt als Standard"; 05.12. 23:40 "guck ob das neue sogar noch mehr
/// verschoenert werden kann, und professioneller aussieht ... Es soll jetzt alles high quality werden"): Standard-Fenster aller
/// Mod- und WZ-Fenster (RenderWindowFrame). Dunkler Marine-Graphit-Verlauf, abgeschraegte Ecken oben links und unten rechts,
/// feine stahlblaue Kante mit Glaslicht, schmale leuchtende Akzentlinie oben links und kurzer Gegenstrich unten rechts,
/// weicher Schlagschatten. Sparsam: rund 30 Rechtecke/Linien je Fenster.
inline const PIELIGHT COL_EDGE = pal_RGBA(64, 102, 138, 235);
inline const PIELIGHT COL_GLOW = pal_RGBA(84, 206, 255, 255);

/// Groesse der Eckabschraegung fuer ein Fenster dieser Groesse
inline int chamferFor(int w, int h)
{
	return std::clamp(std::min(w, h) / 10, 3, 9);
}

/// Flaeche mit abgeschraegten Ecken oben links / unten rechts (Verlauf top -> bottom)
inline void chamferFill(int x0, int y0, int x1, int y1, int c, PIELIGHT top, PIELIGHT bottom)
{
	gradientBox(x0, y0 + c, x1, y1 - c, top, bottom, std::clamp((y1 - y0) / 24, 2, 8));
	for (int r = 0; r < c; ++r)
	{
		fillBox(x0 + (c - r), y0 + r, x1, y0 + r + 1, top);
		fillBox(x0, y1 - 1 - r, x1 - (c - r), y1 - r, bottom);
	}
}

/// 1-px-Kante passend zu chamferFill
inline void chamferEdge(int x0, int y0, int x1, int y1, int c, PIELIGHT col)
{
	iV_Line(x0 + c, y0, x1 - 1, y0, col);
	iV_Line(x1 - 1, y0, x1 - 1, y1 - 1 - c, col);
	iV_Line(x1 - 1 - c, y1 - 1, x0, y1 - 1, col);
	iV_Line(x0, y1 - 1, x0, y0 + c, col);
	iV_Line(x0, y0 + c, x0 + c, y0, col);
	iV_Line(x1 - 1, y1 - 1 - c, x1 - 1 - c, y1 - 1, col);
}

inline void panel(int x0, int y0, int x1, int y1)
{
	if (x1 - x0 < 6 || y1 - y0 < 6) { return; }
	const int w = x1 - x0, h = y1 - y0;
	const int c = chamferFor(w, h);
	// weicher Schlagschatten unten rechts
	fillBox(x0 + c, y1, x1 + 2, y1 + 2, pal_RGBA(0, 0, 0, 80));
	fillBox(x1, y0 + 3, x1 + 2, y1, pal_RGBA(0, 0, 0, 80));
	fillBox(x0 + c + 1, y1 + 2, x1 + 3, y1 + 3, pal_RGBA(0, 0, 0, 36));
	fillBox(x1 + 2, y0 + 4, x1 + 3, y1 + 2, pal_RGBA(0, 0, 0, 36));
	chamferFill(x0, y0, x1, y1, c, pal_RGBA(25, 36, 56, 236), pal_RGBA(8, 12, 21, 244));
	fillBox(x0 + c + 1, y0 + 1, x1 - 1, y0 + 2, pal_RGBA(150, 205, 255, 44));   // Glaslicht innen oben
	fillBox(x0 + 1, y0 + c + 1, x0 + 2, y1 - 1, pal_RGBA(150, 205, 255, 18));   // ... und links
	chamferEdge(x0, y0, x1, y1, c, COL_EDGE);
	// Akzent: leuchtende Linie oben links (mit Lichthof) und kurzer Gegenstrich unten rechts
	const int al = std::clamp(w / 3, 10, 120);
	fillBox(x0 + c + 3, y0 - 1, x0 + c + 3 + al, y0 + 1, COL_GLOW);
	fillBox(x0 + c + 3, y0 + 1, x0 + c + 3 + al, y0 + 2, withAlpha(COL_GLOW, 70));
	fillBox(x0 + c + 3 + al, y0 - 1, x0 + c + 3 + al + std::max(4, al / 6), y0, withAlpha(COL_GLOW, 110));
	const int bl = std::clamp(w / 8, 6, 40);
	fillBox(x1 - c - 3 - bl, y1 - 1, x1 - c - 3, y1 + 1, withAlpha(COL_GLOW, 190));
}

/// Vertiefte Flaeche (Mulde) in einem Fenster oder in der unteren Leiste: dunkler, Innenschatten oben, feine Lichtkante unten
inline void well(int x0, int y0, int x1, int y1)
{
	if (x1 - x0 < 4 || y1 - y0 < 4) { return; }
	const int c = std::clamp(std::min(x1 - x0, y1 - y0) / 14, 2, 6);
	chamferFill(x0, y0, x1, y1, c, pal_RGBA(4, 7, 12, 236), pal_RGBA(7, 11, 18, 236));
	fillBox(x0 + c + 1, y0 + 1, x1 - 1, y0 + 3, pal_RGBA(0, 0, 0, 120));        // Innenschatten
	fillBox(x0 + 1, y1 - 2, x1 - c - 1, y1 - 1, pal_RGBA(110, 160, 210, 40));    // Lichtkante unten
	chamferEdge(x0, y0, x1, y1, c, pal_RGBA(36, 56, 80, 230));
}

/// Text in einem Rechteck (links oder mittig), senkrecht zentriert
inline void drawText(WzText &t, int x, int y, int w, int h, PIELIGHT col, bool centre)
{
	const int tx = centre ? x + (w - t.width()) / 2 : x;
	const int ty = y + (h - t.lineSize()) / 2 - t.aboveBase();
	t.render(static_cast<float>(tx), static_cast<float>(ty), col, 0.f, centre ? -1 : w);
}
}

#endif // __INCLUDED_SRC_MODFLEETSTYLE_H__
