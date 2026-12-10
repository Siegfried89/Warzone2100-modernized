// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (07.12.): Normalen-, Glanz- und Verschattungskarten fuer WZ-Texturseiten - siehe modpagemaps.h
#include "modpagemaps.h"

#include "lib/framework/frame.h"
#include "lib/framework/physfs_ext.h"
#include "ivisdef.h"
#include "pietypes.h"
#include "png_util.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace modpagemaps
{
namespace
{
constexpr const char *DIR = "cache/pagemaps/v3";   // Version erhoehen, wenn sich das Verfahren aendert
// (10.12.) v1/v2 waren auf dem Kopf gespeichert (iV_saveImage_PNG schreibt von unten nach oben - fuer Bildschirmfotos aus glReadPixels):
// Gras, Triebwerksstrahlen und alle Modelle ohne eigene Karten hatten die Textur gespiegelt. Die alten Ordner werden beim ersten Zugriff
// geloescht (reiner Zwischenspeicher, wird neu erzeugt).
constexpr const char *OLD_DIRS[] = { "cache/pagemaps/v1", "cache/pagemaps/v2" };

std::mutex s_mutex;
std::unordered_map<std::string, bool> s_state;   // Seite -> Karten vorhanden

bool endsWith(const std::string &s, const char *suffix)
{
	const size_t n = strlen(suffix);
	return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
}

float smoothstep(float a, float b, float x)
{
	const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
	return t * t * (3.f - 2.f * t);
}

/// trennbarer Gauss-Weichzeichner (Raender: Randwert)
void blur(const std::vector<float> &src, std::vector<float> &dst, int w, int h, float sigma)
{
	const int r = std::max(1, static_cast<int>(std::ceil(sigma * 3.f)));
	std::vector<float> k(static_cast<size_t>(2 * r + 1));
	float sum = 0.f;
	for (int i = -r; i <= r; i++) { k[static_cast<size_t>(i + r)] = std::exp(-0.5f * static_cast<float>(i * i) / (sigma * sigma)); sum += k[static_cast<size_t>(i + r)]; }
	for (float &v : k) { v /= sum; }
	std::vector<float> tmp(src.size());
	for (int y = 0; y < h; y++)
	{
		const float *row = &src[static_cast<size_t>(y) * w];
		float *out = &tmp[static_cast<size_t>(y) * w];
		for (int x = 0; x < w; x++)
		{
			float a = 0.f;
			for (int i = -r; i <= r; i++) { a += k[static_cast<size_t>(i + r)] * row[std::clamp(x + i, 0, w - 1)]; }
			out[x] = a;
		}
	}
	dst.assign(src.size(), 0.f);
	for (int y = 0; y < h; y++)
	{
		float *out = &dst[static_cast<size_t>(y) * w];
		for (int x = 0; x < w; x++)
		{
			float a = 0.f;
			for (int i = -r; i <= r; i++) { a += k[static_cast<size_t>(i + r)] * tmp[static_cast<size_t>(std::clamp(y + i, 0, h - 1)) * w + x]; }
			out[x] = a;
		}
	}
}

/// PNG von oben nach unten schreiben (die Zeilenreihenfolge der Seite, aus der die Karte entsteht)
bool savePngTopDown(const std::string &path, const iV_Image &img)
{
	std::vector<unsigned char> bytes;
	if (!iV_encodeImage_PNG(&img, bytes).noError() || bytes.empty()) { return false; }
	PHYSFS_file *f = PHYSFS_openWrite(path.c_str());
	if (f == nullptr) { return false; }
	const bool ok = WZ_PHYSFS_writeBytes(f, bytes.data(), static_cast<PHYSFS_uint32>(bytes.size())) == static_cast<PHYSFS_sint64>(bytes.size());
	PHYSFS_close(f);
	return ok;
}

/// die alten, gespiegelten Zwischenspeicher entfernen (einmal je Start)
void removeOldDirs()
{
	for (const char *dir : OLD_DIRS)
	{
		if (!PHYSFS_exists(dir)) { continue; }
		char **list = PHYSFS_enumerateFiles(dir);
		if (list != nullptr)
		{
			for (char **i = list; *i != nullptr; ++i) { PHYSFS_delete((std::string(dir) + "/" + *i).c_str()); }
			PHYSFS_freeList(list);
		}
		PHYSFS_delete(dir);
	}
}

std::string mapName(const std::string &page, const char *suffix)
{
	return page.substr(0, page.size() - 4) + suffix;
}

bool generate(const std::string &page)
{
	iV_Image img;
	if (!iV_loadImage_PNG2(("texpages/" + page).c_str(), img, true, true) || img.channels() != 4) { return false; }
	const int w = static_cast<int>(img.width()), h = static_cast<int>(img.height());
	if (w < 32 || h < 32) { return false; }
	const size_t n = static_cast<size_t>(w) * h;
	const unsigned char *px = img.bmp();
	std::vector<float> lum(n), sat(n), solid(n);
	for (size_t i = 0; i < n; i++)
	{
		const float r = px[i * 4] / 255.f, g = px[i * 4 + 1] / 255.f, b = px[i * 4 + 2] / 255.f, a = px[i * 4 + 3] / 255.f;
		lum[i] = 0.2126f * r + 0.7152f * g + 0.0722f * b;
		const float mx = std::max({r, g, b}), mn = std::min({r, g, b});
		sat[i] = mx > 1e-3f ? (mx - mn) / mx : 0.f;
		solid[i] = (a > 0.5f && mx > 0.03f) ? 1.f : 0.f;   // leere Flaechen der Seite bekommen keine Kanten
	}
	// leere Flaechen mit der Umgebung fuellen, damit an Inselraendern keine harten Kanten entstehen
	std::vector<float> wsum, lsum, lmask(n);
	for (size_t i = 0; i < n; i++) { lmask[i] = lum[i] * solid[i]; }
	blur(solid, wsum, w, h, 2.f);
	blur(lmask, lsum, w, h, 2.f);
	std::vector<float> ls(n);
	for (size_t i = 0; i < n; i++) { ls[i] = solid[i] > 0.f ? lum[i] : lsum[i] / (wsum[i] + 1e-4f); }
	// Hoehe: hell = erhaben (feine Nieten/Fugen + groessere Platten)
	std::vector<float> hf, hc, height(n);
	blur(ls, hf, w, h, 0.8f);
	blur(ls, hc, w, h, 3.f);
	for (size_t i = 0; i < n; i++) { height[i] = 0.65f * hf[i] + 0.35f * hc[i]; }
	std::vector<float> h4, h15;
	blur(height, h4, w, h, 4.f);
	blur(height, h15, w, h, 1.5f);
	// Flecken: nur dort duerfen Kanten blitzen ("manchmal, an kleinen Stellen")
	std::vector<float> noise(n), patch;
	uint32_t seed = 0x2922u;
	for (size_t i = 0; i < n; i++) { seed = seed * 1664525u + 1013904223u; noise[i] = static_cast<float>(seed >> 8) / 16777216.f * 2.f - 1.f; }
	blur(noise, patch, w, h, 9.f);
	double var = 0.0;
	for (float v : patch) { var += static_cast<double>(v) * v; }
	const float sd = static_cast<float>(std::sqrt(var / static_cast<double>(n))) + 1e-6f;

	iV_Image col, nm, gl;
	col.allocate(static_cast<unsigned>(w), static_cast<unsigned>(h), 4);
	nm.allocate(static_cast<unsigned>(w), static_cast<unsigned>(h), 3);
	gl.allocate(static_cast<unsigned>(w), static_cast<unsigned>(h), 3);
	unsigned char *pc = col.bmp_w(), *pn = nm.bmp_w(), *pg = gl.bmp_w();
	constexpr float NK = 4.5f;   // Staerke der Normalenkarte
	for (int y = 0; y < h; y++)
	{
		for (int x = 0; x < w; x++)
		{
			const size_t i = static_cast<size_t>(y) * w + x;
			const bool s = solid[i] > 0.f;
			// Normale aus dem Hoehengefaelle
			const float gx = (height[static_cast<size_t>(y) * w + std::min(x + 1, w - 1)] - height[static_cast<size_t>(y) * w + std::max(x - 1, 0)]) * 0.5f * NK;
			const float gy = (height[static_cast<size_t>(std::min(y + 1, h - 1)) * w + x] - height[static_cast<size_t>(std::max(y - 1, 0)) * w + x]) * 0.5f * NK;
			float nx = -gx, ny = gy, nz = 1.f;
			const float nl = std::sqrt(nx * nx + ny * ny + nz * nz);
			nx /= nl; ny /= nl; nz /= nl;
			if (!s) { nx = 0.f; ny = 0.f; nz = 1.f; }
			pn[i * 3 + 0] = static_cast<unsigned char>(std::clamp((nx * 0.5f + 0.5f) * 255.f, 0.f, 255.f));
			pn[i * 3 + 1] = static_cast<unsigned char>(std::clamp((ny * 0.5f + 0.5f) * 255.f, 0.f, 255.f));
			pn[i * 3 + 2] = static_cast<unsigned char>(std::clamp((nz * 0.5f + 0.5f) * 255.f, 0.f, 255.f));
			// Verschattung: Vertiefungen dunkler
			const float cav = h4[i] - height[i];
			const float ao = s ? std::clamp(1.f - 2.6f * std::max(cav, 0.f), 0.5f, 1.f) : 1.f;
			const float dark = 1.f - 0.75f * (1.f - ao);
			for (int c = 0; c < 3; c++) { pc[i * 4 + c] = static_cast<unsigned char>(std::clamp(px[i * 4 + c] * dark, 0.f, 255.f)); }
			pc[i * 4 + 3] = px[i * 4 + 3];
			// Glanz: Material aus der Farbe, Blitzer an erhabenen Metallkanten in Flecken
			const float metal = smoothstep(0.22f, 0.5f, lum[i]) * (1.f - smoothstep(0.12f, 0.38f, sat[i]));
			const float rubber = 1.f - smoothstep(0.07f, 0.18f, lum[i]);
			const float paint = smoothstep(0.25f, 0.5f, sat[i]) * smoothstep(0.15f, 0.35f, lum[i]);
			const float base = 0.14f + 0.36f * metal + 0.16f * paint - 0.1f * rubber;
			const float ridge = std::max(height[i] - h15[i], 0.f);
			const float pt = smoothstep(0.15f, 0.55f, patch[i] / sd * 0.5f + 0.5f);
			const float glint = std::clamp(ridge * 22.f, 0.f, 1.f) * metal * pt;
			const float spec = s ? std::clamp(base + 0.55f * glint, 0.f, 1.f) * ao : 0.f;
			const unsigned char sv = static_cast<unsigned char>(std::clamp(spec * 255.f, 0.f, 255.f));
			pg[i * 3 + 0] = sv; pg[i * 3 + 1] = sv; pg[i * 3 + 2] = sv;
		}
	}
	PHYSFS_mkdir(DIR);
	const std::string d = std::string(DIR) + "/";
	if (!savePngTopDown(d + mapName(page, "_cpao.png"), col)) { return false; }
	if (!savePngTopDown(d + mapName(page, "_cpnm.png"), nm)) { return false; }
	if (!savePngTopDown(d + mapName(page, "_cpglint.png"), gl)) { return false; }
	debug(LOG_INFO, "MOD Karten erzeugt: %s (%dx%d)", page.c_str(), w, h);
	return true;
}
}

const char *cacheDir()
{
	return DIR;
}

bool ensure(const std::string &page, std::string &colour, std::string &normal, std::string &glint)
{
	if (!endsWith(page, ".png") || page.rfind("page-", 0) != 0) { return false; }
	if (page.find("fx") != std::string::npos || endsWith(page, "_tcmask.png")) { return false; }   // Effekte: kein Relief, kein Glanz
	// (10.12.) Leucht-Ebenen (Triebwerksstrahl, Augen, Pulsieren), Regen und Lichtstrahlen leuchten nur - keine Verschattung, kein Glanz
	if (page.find("glowlvl") != std::string::npos || page.find("rain") != std::string::npos || page.find("eyerays") != std::string::npos) { return false; }
	colour = mapName(page, "_cpao.png");
	normal = mapName(page, "_cpnm.png");
	glint = mapName(page, "_cpglint.png");
	std::lock_guard<std::mutex> lock(s_mutex);
	static bool cleaned = false;
	if (!cleaned) { cleaned = true; removeOldDirs(); }
	auto it = s_state.find(page);
	if (it != s_state.end()) { return it->second; }
	bool ok = false;
	// nur unveraenderte WZ-Seiten: eigene (modtex/) und ersetzte (Grafik-Ersetzungen) Seiten bringen ihre Karten selbst mit
	const std::string over = std::string(WZ_CURRENT_GRAPHICS_OVERRIDES_PREFIX "/texpages/") + page;
	if (PHYSFS_exists(("texpages/" + page).c_str()) && !PHYSFS_exists(("modtex/" + page).c_str()) && !PHYSFS_exists(over.c_str()))
	{
		const std::string d = std::string(DIR) + "/";
		ok = (PHYSFS_exists((d + colour).c_str()) && PHYSFS_exists((d + normal).c_str()) && PHYSFS_exists((d + glint).c_str())) || generate(page);
	}
	s_state[page] = ok;
	return ok;
}
}
