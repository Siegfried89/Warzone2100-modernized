// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: WZ-Knoepfe in hoher Aufloesung (siehe modwzhd.h)
#include "modwzhd.h"

#include <physfs.h>
#include <unordered_map>
#include <vector>
#include <memory>

#include "lib/framework/frame.h"
#include "lib/framework/wzstring.h"
#include "lib/framework/frameresource.h"
#include "lib/ivis_opengl/bitimage.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piematrix.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/textdraw.h"

namespace modwzhd
{
namespace
{
IMAGEFILE *s_hd = nullptr;
bool s_triedHd = false;
std::vector<std::string> s_intfacNames;   // Bildnummer -> Dateiname ohne ".png"
IMAGEFILE *s_intfacNamed = nullptr;       // fuer welches intfac die Liste gilt
std::unordered_map<std::string, std::unique_ptr<WzText>> s_text;
std::vector<int> s_hdOf, s_glowOf;           // intfac-Nummer -> HD-Nummer (-2 = noch nicht gesucht, -1 = keine)

IMAGEFILE *intfac()
{
	return static_cast<IMAGEFILE *>(resGetData("IMG", "intfac.img"));
}

IMAGEFILE *hd()
{
	if (!s_triedHd)
	{
		s_triedHd = true;
		if (PHYSFS_exists("images/wzhd.img")) { s_hd = iV_LoadImageFile("images/wzhd.img"); }
	}
	return s_hd;
}

int idOf(IMAGEFILE *f, const std::string &name)
{
	if (f == nullptr) { return -1; }
	auto it = f->imageNamesMap.find(WzString::fromUtf8(name));
	if (it == f->imageNamesMap.end() || it->second == nullptr) { return -1; }
	return static_cast<int>(it->second - f->imageDefs.data());
}

const std::string &nameOf(unsigned id)
{
	static const std::string empty;
	IMAGEFILE *f = intfac();
	if (f == nullptr) { return empty; }
	if (f != s_intfacNamed)
	{
		s_intfacNamed = f;
		s_intfacNames.assign(f->imageDefs.size(), std::string());
		for (const auto &kv : f->imageNamesMap)
		{
			if (kv.second == nullptr) { continue; }
			const size_t i = static_cast<size_t>(kv.second - f->imageDefs.data());
			if (i >= s_intfacNames.size()) { continue; }
			std::string n = kv.first.toUtf8();
			const size_t slash = n.find_last_of('/');
			if (slash != std::string::npos) { n = n.substr(slash + 1); }
			if (n.size() > 4 && n.compare(n.size() - 4, 4, ".png") == 0) { n.resize(n.size() - 4); }
			s_intfacNames[i] = n;
		}
	}
	return id < s_intfacNames.size() ? s_intfacNames[id] : empty;
}

/// HD-Bild (id im HD-Paket) ins Rechteck; die glow-Fassung hat ringsum 10 Punkte Rand (bei 4-facher Groesse)
void drawHd(int hdId, int x, int y, int w, int h, bool glow, unsigned char alpha)
{
	IMAGEFILE *f = hd();
	const AtlasImageDef &d = f->imageDefs[static_cast<size_t>(hdId)];
	if (glow)
	{
		const int innerW = std::max(1, static_cast<int>(d.Width) - 20);
		const float sc = static_cast<float>(w) / static_cast<float>(innerW);
		const int pad = static_cast<int>(10.f * sc + 0.5f);
		iV_DrawImageFileAnisotropic(f, static_cast<UWORD>(hdId), x - pad, y - pad, Vector2f(static_cast<float>(w + 2 * pad), static_cast<float>(h + 2 * pad)), defaultProjectionMatrix(), alpha);
		return;
	}
	iV_DrawImageFileAnisotropic(f, static_cast<UWORD>(hdId), x, y, Vector2f(static_cast<float>(w), static_cast<float>(h)), defaultProjectionMatrix(), alpha);
}
}

bool ready()
{
	return hd() != nullptr;
}

void shutdown()
{
	if (s_hd != nullptr) { iV_FreeImageFile(s_hd); s_hd = nullptr; }
	s_triedHd = false;
	s_intfacNames.clear();
	s_intfacNamed = nullptr;
	s_hdOf.clear();
	s_glowOf.clear();
	s_text.clear();
}

bool drawIntfacHd(unsigned intfacId, int x, int y, int w, int h, bool glow, unsigned char alpha)
{
	if (hd() == nullptr) { return false; }
	IMAGEFILE *f = intfac();
	if (f == nullptr || intfacId >= f->imageDefs.size()) { return false; }
	if (s_hdOf.size() != f->imageDefs.size()) { s_hdOf.assign(f->imageDefs.size(), -2); s_glowOf.assign(f->imageDefs.size(), -2); }
	if (s_hdOf[intfacId] == -2)
	{
		const std::string &n = nameOf(intfacId);
		s_hdOf[intfacId] = n.empty() ? -1 : idOf(hd(), n + "_hd.png");
		s_glowOf[intfacId] = n.empty() ? -1 : idOf(hd(), n + "_hdglow.png");
	}
	int hid = glow ? s_glowOf[intfacId] : s_hdOf[intfacId];
	if (hid < 0 && glow) { hid = s_hdOf[intfacId]; glow = false; }
	if (hid < 0) { return false; }
	drawHd(hid, x, y, w, h, glow, alpha);
	return true;
}

void drawIntfac(unsigned intfacId, int x, int y, int w, int h, bool glow, unsigned char alpha)
{
	// (30.11.) the HD lookup is cached per image (it built two strings and searched the name table for every button, every frame)
	if (drawIntfacHd(intfacId, x, y, w, h, glow, alpha)) { return; }
	IMAGEFILE *f = intfac();
	if (f == nullptr || intfacId >= f->imageDefs.size()) { return; }
	iV_DrawImageFileAnisotropic(f, static_cast<UWORD>(intfacId), x, y, Vector2f(static_cast<float>(w), static_cast<float>(h)), defaultProjectionMatrix(), alpha);
}

bool drawNamed(const char *base, int x, int y, int w, int h, bool glow, unsigned char alpha)
{
	if (hd() == nullptr || base == nullptr) { return false; }
	// (30.11.) HD numbers per name cached (was two name-table searches per button and frame)
	static std::unordered_map<std::string, std::pair<int, int>> s_named;   // name -> (HD, HD-glow)
	auto it = s_named.find(base);
	if (it == s_named.end())
	{
		const std::string n(base);
		it = s_named.emplace(n, std::make_pair(idOf(hd(), n + "_hd.png"), idOf(hd(), n + "_hdglow.png"))).first;
	}
	int hid = glow ? it->second.second : it->second.first;
	if (hid < 0 && glow) { hid = it->second.first; glow = false; }
	if (hid < 0) { return false; }
	drawHd(hid, x, y, w, h, glow, alpha);
	return true;
}

void textButton(int x0, int y0, int w, int h, const std::string &label, bool selected, bool hover, bool down)
{
	// WZ-Farben (aus image_des_*: Rand 103,103,163 / hell 166,186,220; Flaeche 46,50,86 / hell 63,63,111)
	const bool hi = selected || down;
	const PIELIGHT fill = hi ? pal_RGBA(63, 63, 111, 255) : pal_RGBA(46, 50, 86, 255);
	const PIELIGHT edge = hi ? pal_RGBA(166, 186, 220, 255) : pal_RGBA(103, 103, 163, 255);
	if (hover || selected)
	{
		// Lichthof wie bei den HD-Knoepfen (weich, hellblau)
		for (int g = 5; g >= 1; --g)
		{
			PIELIGHT c = pal_RGBA(140, 200, 255, static_cast<uint8_t>((selected ? 46 : 34) * (6 - g) / 5));
			pie_UniTransBoxFill(static_cast<float>(x0 - g), static_cast<float>(y0 - g), static_cast<float>(x0 + w + g), static_cast<float>(y0 + h + g), c);
		}
	}
	pie_UniTransBoxFill(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x0 + w), static_cast<float>(y0 + h), fill);
	// dezenter Glanz in der oberen Haelfte
	pie_UniTransBoxFill(static_cast<float>(x0 + 1), static_cast<float>(y0 + 1), static_cast<float>(x0 + w - 1), static_cast<float>(y0 + h / 2), pal_RGBA(255, 255, 255, 18));
	// abgerundeter Rahmen: Ecken frei lassen wie bei den WZ-Bildern
	pie_UniTransBoxFill(static_cast<float>(x0 + 2), static_cast<float>(y0), static_cast<float>(x0 + w - 2), static_cast<float>(y0 + 1), edge);
	pie_UniTransBoxFill(static_cast<float>(x0 + 2), static_cast<float>(y0 + h - 1), static_cast<float>(x0 + w - 2), static_cast<float>(y0 + h), edge);
	pie_UniTransBoxFill(static_cast<float>(x0), static_cast<float>(y0 + 2), static_cast<float>(x0 + 1), static_cast<float>(y0 + h - 2), edge);
	pie_UniTransBoxFill(static_cast<float>(x0 + w - 1), static_cast<float>(y0 + 2), static_cast<float>(x0 + w), static_cast<float>(y0 + h - 2), edge);
	pie_UniTransBoxFill(static_cast<float>(x0 + 1), static_cast<float>(y0 + 1), static_cast<float>(x0 + 2), static_cast<float>(y0 + 2), edge);
	pie_UniTransBoxFill(static_cast<float>(x0 + w - 2), static_cast<float>(y0 + 1), static_cast<float>(x0 + w - 1), static_cast<float>(y0 + 2), edge);
	pie_UniTransBoxFill(static_cast<float>(x0 + 1), static_cast<float>(y0 + h - 2), static_cast<float>(x0 + 2), static_cast<float>(y0 + h - 1), edge);
	pie_UniTransBoxFill(static_cast<float>(x0 + w - 2), static_cast<float>(y0 + h - 2), static_cast<float>(x0 + w - 1), static_cast<float>(y0 + h - 1), edge);
	if (label.empty()) { return; }
	auto &t = s_text[label];
	if (!t) { t = std::make_unique<WzText>(WzString::fromUtf8(label), font_regular); }
	if (t->width() > w - 4)   // (04.12.) passt die Beschriftung nicht (z. B. die Fraktions-Reiter), kleinere Schrift statt Ueberlappen
	{
		auto &ts = s_text["\x01small\x01" + label];
		if (!ts) { ts = std::make_unique<WzText>(WzString::fromUtf8(label), font_small); }
		if (ts->width() <= w - 2 || ts->width() < t->width())
		{
			const int sx = x0 + std::max(1, (w - ts->width()) / 2);
			const int sy = y0 + (h - ts->lineSize()) / 2 - ts->aboveBase();
			ts->render(sx, sy, hi ? pal_RGBA(235, 240, 255, 255) : pal_RGBA(190, 196, 236, 255));
			return;
		}
	}
	const int tx = x0 + (w - t->width()) / 2;
	const int ty = y0 + (h - t->lineSize()) / 2 - t->aboveBase();
	t->render(tx, ty, hi ? pal_RGBA(235, 240, 255, 255) : pal_RGBA(190, 196, 236, 255));
}
}
