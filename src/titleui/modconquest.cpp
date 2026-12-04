/*
	This file is part of Warzone 2100.
	Copyright (C) 2026  Warzone 2100 Project

	Warzone 2100 is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 2 of the License, or
	(at your option) any later version.
*/
// MOD (Wunsch 01.12. Punkte 21/27, 04.12. 03:34 "Erst soll es der Ausschnitt von Westamerika sein. Spaeter soll es noch eine Worldmap
// geben"): Eroberungskarte (Feldzug) im Stil der Karte aus den WZ-Intro-Videos (Sichtung 04.12.: Alpha-Intro ~174-188 s).
// - Aufbau als Mosaik: grobe Quadrate, die in Stufen feiner werden (wie das Videobild bei 176 s), anfangs gruenlich getoent
// - gedeckte Erdtoene, Meer dunkles Petrol, waagerechte Bildzeilen wie ein Monitor, petrolfarbene Balken oben und unten
// - quadratische Sektoren; unter der Maus Fadenkreuz-Linien ueber den ganzen Bildschirm an den Kanten des Sektors
// - Klick = grau aufblitzendes Sektor-Quadrat und Info-Fenster oben rechts (wie das Einblendfenster im Video)
// - gruene Markierung mit Ring am eigenen Hauptquartier, Besitz der Sektoren eingefaerbt (umschaltbar)
// - "Topographie" schaltet auf die Reliefkarte (wie auf der Taktikkarte umschaltbar)
// - rechte Maustaste ziehen = selbst auf die Karte zeichnen (Angriffsvektoren/Verteidigungslinien), gespeichert in userdata/conquest.json
// Daten: stats/modconquest.json + images/modconquest-*.png aus dem Mod-Paket (w/conquestmap.py).
#include <nlohmann/json.hpp> // Must come before WZ includes

#include "titleui.h"
#include "lib/framework/frame.h"
#include "lib/framework/input.h"
#include "lib/framework/physfs_ext.h"
#include "lib/framework/wzapp.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/ivis_opengl/screen.h"
#include "lib/ivis_opengl/textdraw.h"
#include "lib/widget/widget.h"
#include "lib/gamelib/gtime.h"
#include "../hci.h"
#include "../frontend.h"
#include "../frend.h"
#include "../game.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace
{
const char *const FILE_DATA = "stats/modconquest.json";
const char *const FILE_STATE = "userdata/conquest.json";
const int LEVELS = 4;                              // Mosaik-Stufen: 3 grobe + die fertige Karte
const UDWORD BUILD_MS[LEVELS] = {0, 650, 1250, 1850};
const UDWORD BUILD_END_MS = 2500;

struct Sector
{
	int c = 0, r = 0;
	float lon = 0, lat = 0, land = 0;
	std::string name, terrain;
	int owner = 0;
};

struct Owner
{
	std::string name;
	PIELIGHT colour = WZCOL_WHITE;
};

struct Stroke
{
	std::vector<Vector2f> pts;                     // 0..1 im Kartenbild
};

struct Data
{
	bool loaded = false, failed = false;
	std::string title;
	int cols = 0, rows = 0;
	float lon0 = 0, lon1 = 0, lat0 = 0, lat1 = 0;
	std::vector<Sector> sectors;
	std::vector<Owner> owners;
	std::string imgMap, imgRelief;
	std::array<gfx_api::texture *, LEVELS> tex = {};
	gfx_api::texture *relief = nullptr;
	int hq[3] = {-1, -1, -1};                      // Hauptquartier je Besitzer (Sektor-Index)
	std::vector<Stroke> strokes;
};
Data s_d;

PIELIGHT rgba(int r, int g, int b, int a) { PIELIGHT p; p.byte.r = static_cast<uint8_t>(r); p.byte.g = static_cast<uint8_t>(g); p.byte.b = static_cast<uint8_t>(b); p.byte.a = static_cast<uint8_t>(std::clamp(a, 0, 255)); return p; }

PIELIGHT hexColour(const std::string &h, int a)
{
	unsigned v = 0xffffff;
	try { v = static_cast<unsigned>(std::stoul(h, nullptr, 16)); } catch (...) {}
	return rgba((v >> 16) & 255, (v >> 8) & 255, v & 255, a);
}

void freeTextures()
{
	for (auto &t : s_d.tex) { delete t; t = nullptr; }
	delete s_d.relief; s_d.relief = nullptr;
}

void saveState()
{
	nlohmann::json j = nlohmann::json::object();
	nlohmann::json st = nlohmann::json::array();
	for (const auto &s : s_d.strokes)
	{
		nlohmann::json pts = nlohmann::json::array();
		for (const auto &p : s.pts) { pts.push_back(p.x); pts.push_back(p.y); }
		st.push_back(pts);
	}
	j["strokes"] = st;
	nlohmann::json own = nlohmann::json::array();
	for (const auto &s : s_d.sectors) { own.push_back(s.owner); }
	j["owners"] = own;
	PHYSFS_mkdir("userdata");
	saveJSONToFile(j, FILE_STATE);
}

void loadState()
{
	s_d.strokes.clear();
	if (!PHYSFS_exists(FILE_STATE)) { return; }
	auto j = parseJsonFile(FILE_STATE);
	if (!j.has_value() || !j->is_object()) { return; }
	for (const auto &a : j->value("strokes", nlohmann::json::array()))
	{
		Stroke s;
		for (size_t i = 0; i + 1 < a.size(); i += 2) { s.pts.push_back(Vector2f(a[i].get<float>(), a[i + 1].get<float>())); }
		if (s.pts.size() >= 2) { s_d.strokes.push_back(std::move(s)); }
	}
	const auto own = j->value("owners", nlohmann::json::array());
	if (own.size() == s_d.sectors.size())
	{
		for (size_t i = 0; i < own.size(); ++i) { s_d.sectors[i].owner = own[i].get<int>(); }
	}
}

bool loadData()
{
	if (s_d.loaded) { return true; }
	if (s_d.failed) { return false; }
	auto j = PHYSFS_exists(FILE_DATA) ? parseJsonFile(FILE_DATA) : nonstd::nullopt;
	if (!j.has_value() || !j->is_object())
	{
		debug(LOG_ERROR, "Eroberungskarte: %s fehlt", FILE_DATA);
		s_d.failed = true;
		return false;
	}
	s_d.title = j->value("title", std::string("Conquest"));
	s_d.cols = j->value("cols", 0); s_d.rows = j->value("rows", 0);
	const auto lon = j->value("lon", nlohmann::json::array({0, 1})), lat = j->value("lat", nlohmann::json::array({0, 1}));
	s_d.lon0 = lon[0].get<float>(); s_d.lon1 = lon[1].get<float>(); s_d.lat0 = lat[0].get<float>(); s_d.lat1 = lat[1].get<float>();
	s_d.imgMap = j->value("image", std::string());
	s_d.imgRelief = j->value("relief", std::string());
	for (const auto &o : j->value("owners", nlohmann::json::array()))
	{
		Owner ow; ow.name = o.value("name", std::string()); ow.colour = hexColour(o.value("colour", std::string("808080")), 255);
		s_d.owners.push_back(ow);
	}
	for (const auto &e : j->value("sectors", nlohmann::json::array()))
	{
		Sector s;
		s.c = e.value("c", 0); s.r = e.value("r", 0); s.lon = e.value("lon", 0.f); s.lat = e.value("lat", 0.f); s.land = e.value("land", 0.f);
		s.name = e.value("name", std::string()); s.terrain = e.value("terrain", std::string()); s.owner = e.value("owner", 0);
		s_d.sectors.push_back(s);
	}
	if (s_d.cols <= 0 || s_d.rows <= 0 || static_cast<int>(s_d.sectors.size()) != s_d.cols * s_d.rows || s_d.imgMap.empty())
	{
		debug(LOG_ERROR, "Eroberungskarte: %s ist unvollstaendig", FILE_DATA);
		s_d.failed = true;
		return false;
	}
	loadState();
	s_d.loaded = true;
	return true;
}

void ensureTextures()
{
	if (!s_d.loaded || s_d.tex[LEVELS - 1] != nullptr) { return; }
	const std::string stem = s_d.imgMap.substr(0, s_d.imgMap.size() - 4);   // ".png"
	for (int i = 0; i < LEVELS; ++i)
	{
		const std::string f = i == LEVELS - 1 ? s_d.imgMap : astringf("%s-p%d.png", stem.c_str(), i + 1);
		s_d.tex[i] = gfx_api::context::get().loadTextureFromFile(f.c_str(), gfx_api::texture_type::user_interface, -1, -1, true);
	}
	if (!s_d.imgRelief.empty()) { s_d.relief = gfx_api::context::get().loadTextureFromFile(s_d.imgRelief.c_str(), gfx_api::texture_type::user_interface, -1, -1, true); }
}

// Hauptquartiere: der Sektor jedes Besitzers, der am weitesten innen liegt (die meisten gleichen Nachbarn), bei Gleichstand der erste
void findHQs()
{
	for (int o = 0; o < 3; ++o) { s_d.hq[o] = -1; }
	std::array<int, 3> best = {-1, -1, -1};
	for (size_t i = 0; i < s_d.sectors.size(); ++i)
	{
		const Sector &s = s_d.sectors[i];
		if (s.owner < 1 || s.owner > 2) { continue; }
		int n = 0;
		for (int dr = -1; dr <= 1; ++dr)
		{
			for (int dc = -1; dc <= 1; ++dc)
			{
				const int c = s.c + dc, r = s.r + dr;
				if (c < 0 || r < 0 || c >= s_d.cols || r >= s_d.rows) { continue; }
				n += s_d.sectors[static_cast<size_t>(r * s_d.cols + c)].owner == s.owner ? 1 : 0;
			}
		}
		if (n > best[s.owner]) { best[s.owner] = n; s_d.hq[s.owner] = static_cast<int>(i); }
	}
}

struct Layout
{
	int W = 0, H = 0, barH = 0;
	float mx = 0, my = 0, mw = 0, mh = 0;   // Kartenbild auf dem Bildschirm
};

Layout layout()
{
	Layout l;
	l.W = static_cast<int>(pie_GetVideoBufferWidth()); l.H = static_cast<int>(pie_GetVideoBufferHeight());
	l.barH = std::max(28, l.H * 7 / 100);
	const float aw = static_cast<float>(l.W) - 40.f, ah = static_cast<float>(l.H - 2 * l.barH) - 24.f;
	const float aspect = 1664.f / 1280.f;
	l.mw = std::min(aw, ah * aspect); l.mh = l.mw / aspect;
	l.mx = (static_cast<float>(l.W) - l.mw) / 2.f; l.my = static_cast<float>(l.barH) + (static_cast<float>(l.H - 2 * l.barH) - l.mh) / 2.f;
	return l;
}

int sectorAt(const Layout &l, int x, int y)
{
	if (x < l.mx || y < l.my || x >= l.mx + l.mw || y >= l.my + l.mh) { return -1; }
	const int c = std::clamp(static_cast<int>((static_cast<float>(x) - l.mx) / l.mw * static_cast<float>(s_d.cols)), 0, s_d.cols - 1);
	const int r = std::clamp(static_cast<int>((static_cast<float>(y) - l.my) / l.mh * static_cast<float>(s_d.rows)), 0, s_d.rows - 1);
	return r * s_d.cols + c;
}

void sectorRect(const Layout &l, int idx, float &x0, float &y0, float &x1, float &y1)
{
	const Sector &s = s_d.sectors[static_cast<size_t>(idx)];
	x0 = l.mx + l.mw * static_cast<float>(s.c) / static_cast<float>(s_d.cols); x1 = l.mx + l.mw * static_cast<float>(s.c + 1) / static_cast<float>(s_d.cols);
	y0 = l.my + l.mh * static_cast<float>(s.r) / static_cast<float>(s_d.rows); y1 = l.my + l.mh * static_cast<float>(s.r + 1) / static_cast<float>(s_d.rows);
}

// Knoepfe in der unteren Leiste (selbst gezeichnet, Stil wie die Balken im Video)
enum Btn { BTN_BACK = 0, BTN_TOPO, BTN_OWNERS, BTN_CLEAR, BTN_COUNT };
struct BtnRect { float x0, y0, x1, y1; };
std::array<BtnRect, BTN_COUNT> buttons(const Layout &l)
{
	std::array<BtnRect, BTN_COUNT> b;
	const float h = static_cast<float>(l.barH) * 0.62f, y0 = static_cast<float>(l.H - l.barH) + (static_cast<float>(l.barH) - h) / 2.f;
	const float w = std::max(120.f, static_cast<float>(l.W) * 0.105f), gap = 10.f;
	b[BTN_BACK] = {20.f, y0, 20.f + w, y0 + h};
	float x = static_cast<float>(l.W) - 20.f;
	for (int i : {BTN_CLEAR, BTN_OWNERS, BTN_TOPO}) { b[static_cast<size_t>(i)] = {x - w, y0, x, y0 + h}; x -= w + gap; }
	return b;
}

std::string latLon(float lat, float lon)
{
	return astringf("%.0f%s %s  %.0f%s %s", std::fabs(lat), "\xc2\xb0", lat >= 0 ? "N" : "S", std::fabs(lon), "\xc2\xb0", lon < 0 ? "W" : "E");
}
} // namespace

namespace modconquestui
{
void shutdown()
{
	freeTextures();
}
}

struct WzConquestTitleUI::Texts
{
	WzText title, hint, btn[BTN_COUNT], infoName, infoLines[4], noData;
};

WzConquestTitleUI::WzConquestTitleUI() : texts(std::make_unique<Texts>())
{
}

WzConquestTitleUI::~WzConquestTitleUI() = default;

void WzConquestTitleUI::start()
{
	widgDelete(psWScreen, FRONTEND_BACKDROP);
	if (loadData())
	{
		ensureTextures();
		findHQs();
	}
	startTime = realTime;
	selected = -1;
	selectTime = 0;
	textsFor = -2;
}

TITLECODE WzConquestTitleUI::run()
{
	screen_disableMapPreview();
	widgRunScreen(psWScreen);
	const Layout l = layout();
	const int x = mouseX(), y = mouseY();
	if (keyPressed(KEY_ESC)) { changeTitleMode(SINGLE); return TITLECODE_CONTINUE; }
	if (!s_d.loaded)
	{
		if (mouseReleased(MOUSE_LMB)) { changeTitleMode(SINGLE); }
		return TITLECODE_CONTINUE;
	}
	if (keyPressed(KEY_T)) { showRelief = !showRelief; }
	if (mouseReleased(MOUSE_LMB))
	{
		const auto b = buttons(l);
		int hit = -1;
		for (int i = 0; i < BTN_COUNT; ++i) { if (x >= b[i].x0 && x < b[i].x1 && y >= b[i].y0 && y < b[i].y1) { hit = i; } }
		if (hit == BTN_BACK) { changeTitleMode(SINGLE); return TITLECODE_CONTINUE; }
		if (hit == BTN_TOPO) { showRelief = !showRelief; }
		else if (hit == BTN_OWNERS) { showOwners = !showOwners; }
		else if (hit == BTN_CLEAR) { s_d.strokes.clear(); saveState(); }
		else
		{
			const int s = sectorAt(l, x, y);
			if (s >= 0 && s_d.sectors[static_cast<size_t>(s)].land >= 0.15f)
			{
				selected = s;
				selectTime = realTime;
			}
			else if (s >= 0) { selected = -1; }
		}
	}
	// selbst auf die Karte zeichnen: rechte Maustaste gedrueckt halten und ziehen
	const bool inMap = x >= l.mx && y >= l.my && x < l.mx + l.mw && y < l.my + l.mh;
	if (mousePressed(MOUSE_RMB) && inMap)
	{
		drawing = true;
		s_d.strokes.push_back(Stroke());
	}
	if (drawing)
	{
		if (mouseDown(MOUSE_RMB))
		{
			const Vector2f p((static_cast<float>(x) - l.mx) / l.mw, (static_cast<float>(y) - l.my) / l.mh);
			auto &pts = s_d.strokes.back().pts;
			if (pts.empty() || std::hypot((p.x - pts.back().x) * l.mw, (p.y - pts.back().y) * l.mh) >= 6.f)
			{
				pts.push_back(Vector2f(std::clamp(p.x, 0.f, 1.f), std::clamp(p.y, 0.f, 1.f)));
			}
		}
		else
		{
			drawing = false;
			if (s_d.strokes.back().pts.size() < 2) { s_d.strokes.pop_back(); }
			saveState();
		}
	}
	return TITLECODE_CONTINUE;
}

void WzConquestTitleUI::render()
{
	const Layout l = layout();
	const float W = static_cast<float>(l.W), H = static_cast<float>(l.H), bar = static_cast<float>(l.barH);
	pie_UniTransBoxFill(0, 0, W, H, rgba(10, 20, 22, 255));
	if (!s_d.loaded)
	{
		texts->noData.setText(_("The conquest map data is missing (stats/modconquest.json). Click to go back."), font_regular);
		texts->noData.render((W - static_cast<float>(texts->noData.width())) / 2.f, H / 2.f, WZCOL_TEXT_BRIGHT);
		return;
	}
	const UDWORD age = realTime - startTime;
	// --- Karte: Mosaik-Aufbau in Stufen (grob -> fein), anfangs gruenlich wie im Video
	int lvl = 0;
	for (int i = 0; i < LEVELS; ++i) { if (age >= BUILD_MS[i]) { lvl = i; } }
	const float green = age >= BUILD_END_MS ? 0.f : 1.f - static_cast<float>(age) / static_cast<float>(BUILD_END_MS);
	const float fadeIn = std::min(1.f, static_cast<float>(age) / 350.f);
	auto drawTex = [&](gfx_api::texture *t, float alpha) {
		if (t == nullptr || alpha <= 0.f) { return; }
		const int gr = static_cast<int>(255.f - 70.f * green), rb = static_cast<int>(255.f - 110.f * green);
		iV_DrawImageAnisotropic(*t, Vector2i(static_cast<int>(l.mx), static_cast<int>(l.my)), Vector2f(0.f, 0.f), Vector2f(l.mw, l.mh), 0.f, rgba(rb, gr, rb, static_cast<int>(255.f * alpha)));
	};
	if (showRelief && s_d.relief != nullptr && age >= BUILD_END_MS)
	{
		drawTex(s_d.relief, 1.f);
	}
	else
	{
		drawTex(s_d.tex[static_cast<size_t>(lvl)], fadeIn);
		if (lvl + 1 < LEVELS)   // kurzes Ueberblenden in die naechste Stufe ("klick")
		{
			const float f = std::clamp((static_cast<float>(age) - static_cast<float>(BUILD_MS[lvl + 1]) + 140.f) / 140.f, 0.f, 1.f);
			drawTex(s_d.tex[static_cast<size_t>(lvl + 1)], f);
		}
	}
	const bool built = age >= BUILD_MS[LEVELS - 1];
	// --- Besitz der Sektoren (leicht eingefaerbt) und Grenzen zwischen verschiedenen Besitzern
	if (showOwners && built)
	{
		const float a = std::min(1.f, static_cast<float>(age - BUILD_MS[LEVELS - 1]) / 400.f);
		std::vector<glm::ivec4> border[3];
		for (size_t i = 0; i < s_d.sectors.size(); ++i)
		{
			const Sector &s = s_d.sectors[i];
			if (s.owner < 1 || s.owner >= static_cast<int>(s_d.owners.size())) { continue; }
			float x0, y0, x1, y1; sectorRect(l, static_cast<int>(i), x0, y0, x1, y1);
			const PIELIGHT c = s_d.owners[static_cast<size_t>(s.owner)].colour;
			if (s.owner <= 2) { pie_UniTransBoxFill(x0, y0, x1, y1, rgba(c.byte.r, c.byte.g, c.byte.b, static_cast<int>(42.f * a))); }
			if (s.owner > 2) { continue; }
			auto other = [&](int c2, int r2) { return c2 < 0 || r2 < 0 || c2 >= s_d.cols || r2 >= s_d.rows || s_d.sectors[static_cast<size_t>(r2 * s_d.cols + c2)].owner != s.owner; };
			const int ix0 = static_cast<int>(x0) + 1, iy0 = static_cast<int>(y0) + 1, ix1 = static_cast<int>(x1) - 1, iy1 = static_cast<int>(y1) - 1;
			if (other(s.c - 1, s.r)) { border[s.owner].push_back(glm::ivec4(ix0, iy0, ix0, iy1)); }
			if (other(s.c + 1, s.r)) { border[s.owner].push_back(glm::ivec4(ix1, iy0, ix1, iy1)); }
			if (other(s.c, s.r - 1)) { border[s.owner].push_back(glm::ivec4(ix0, iy0, ix1, iy0)); }
			if (other(s.c, s.r + 1)) { border[s.owner].push_back(glm::ivec4(ix0, iy1, ix1, iy1)); }
		}
		for (int o = 1; o <= 2 && o < static_cast<int>(s_d.owners.size()); ++o)
		{
			const PIELIGHT c = s_d.owners[static_cast<size_t>(o)].colour;
			if (!border[o].empty()) { iV_Lines(border[o], rgba(c.byte.r, c.byte.g, c.byte.b, static_cast<int>(200.f * a))); }
		}
	}
	// --- feines Sektor-Raster
	if (built)
	{
		std::vector<glm::ivec4> grid;
		for (int c = 1; c < s_d.cols; ++c) { const int gx = static_cast<int>(l.mx + l.mw * static_cast<float>(c) / static_cast<float>(s_d.cols)); grid.push_back(glm::ivec4(gx, static_cast<int>(l.my), gx, static_cast<int>(l.my + l.mh))); }
		for (int r = 1; r < s_d.rows; ++r) { const int gy = static_cast<int>(l.my + l.mh * static_cast<float>(r) / static_cast<float>(s_d.rows)); grid.push_back(glm::ivec4(static_cast<int>(l.mx), gy, static_cast<int>(l.mx + l.mw), gy)); }
		iV_Lines(grid, rgba(232, 232, 176, 34));
	}
	// --- eigene Zeichnungen (Angriffsvektoren/Verteidigungslinien) mit Pfeilspitze am Ende
	{
		std::vector<glm::ivec4> lines;
		for (const auto &s : s_d.strokes)
		{
			for (size_t i = 1; i < s.pts.size(); ++i)
			{
				const int ax = static_cast<int>(l.mx + s.pts[i - 1].x * l.mw), ay = static_cast<int>(l.my + s.pts[i - 1].y * l.mh);
				const int bx = static_cast<int>(l.mx + s.pts[i].x * l.mw), by = static_cast<int>(l.my + s.pts[i].y * l.mh);
				for (int o = -1; o <= 1; ++o) { lines.push_back(glm::ivec4(ax + o, ay, bx + o, by)); lines.push_back(glm::ivec4(ax, ay + o, bx, by + o)); }
			}
			if (s.pts.size() >= 2 && !(drawing && &s == &s_d.strokes.back()))
			{
				const Vector2f e(l.mx + s.pts.back().x * l.mw, l.my + s.pts.back().y * l.mh);
				const size_t k = s.pts.size() >= 4 ? s.pts.size() - 4 : 0;
				const Vector2f b0(l.mx + s.pts[k].x * l.mw, l.my + s.pts[k].y * l.mh);
				const float ang = std::atan2(e.y - b0.y, e.x - b0.x), len = 26.f;
				for (float side : {-0.5f, 0.5f})
				{
					const int hx = static_cast<int>(e.x - len * std::cos(ang + side)), hy = static_cast<int>(e.y - len * std::sin(ang + side));
					for (int o = -1; o <= 1; ++o) { lines.push_back(glm::ivec4(static_cast<int>(e.x) + o, static_cast<int>(e.y), hx + o, hy)); lines.push_back(glm::ivec4(static_cast<int>(e.x), static_cast<int>(e.y) + o, hx, hy + o)); }
				}
			}
		}
		if (!lines.empty()) { iV_Lines(lines, rgba(255, 196, 60, 230)); }
	}
	// --- Hauptquartiere: gruene (eigene) bzw. rote Markierung mit pulsierendem Ring und Fadenkreuz-Strichen
	if (built)
	{
		for (int o = 1; o <= 2; ++o)
		{
			if (s_d.hq[o] < 0) { continue; }
			float x0, y0, x1, y1; sectorRect(l, s_d.hq[o], x0, y0, x1, y1);
			const float cx = (x0 + x1) / 2.f, cy = (y0 + y1) / 2.f, sw = x1 - x0;
			const PIELIGHT c = o == 1 ? rgba(80, 255, 120, 255) : rgba(255, 90, 70, 255);
			const float ph = static_cast<float>((realTime + static_cast<UDWORD>(o) * 700) % 1400) / 1400.f;
			const float rr = sw * (0.16f + 0.22f * ph);
			pie_DrawRoundedBox(cx - rr, cy - rr, cx + rr, cy + rr, rgba(0, 0, 0, 0), rr, rgba(c.byte.r, c.byte.g, c.byte.b, static_cast<int>(230.f * (1.f - ph))), 2.f);
			const float r0 = sw * 0.12f;
			pie_DrawRoundedBox(cx - r0, cy - r0, cx + r0, cy + r0, rgba(c.byte.r, c.byte.g, c.byte.b, 60), r0, c, 2.f);
			std::vector<glm::ivec4> ticks;
			const int ix = static_cast<int>(cx), iy = static_cast<int>(cy), a = static_cast<int>(sw * 0.20f), b = static_cast<int>(sw * 0.34f);
			for (int k = -1; k <= 0; ++k)
			{
				ticks.push_back(glm::ivec4(ix - b, iy + k, ix - a, iy + k)); ticks.push_back(glm::ivec4(ix + a, iy + k, ix + b, iy + k));
				ticks.push_back(glm::ivec4(ix + k, iy - b, ix + k, iy - a)); ticks.push_back(glm::ivec4(ix + k, iy + a, ix + k, iy + b));
			}
			iV_Lines(ticks, c);
		}
	}
	// --- gewaehlter Sektor: graues Quadrat, das beim Klick hell aufblitzt (wie im Video)
	if (selected >= 0)
	{
		float x0, y0, x1, y1; sectorRect(l, selected, x0, y0, x1, y1);
		const float t = std::min(1.f, static_cast<float>(realTime - selectTime) / 450.f);
		const bool blink = realTime - selectTime < 300 && ((realTime - selectTime) / 75) % 2 == 1;
		pie_UniTransBoxFill(x0, y0, x1, y1, rgba(206, 206, 200, blink ? 120 : static_cast<int>(235.f - 70.f * t)));
		iV_Box(static_cast<int>(x0), static_cast<int>(y0), static_cast<int>(x1), static_cast<int>(y1), rgba(240, 240, 220, 255));
	}
	// --- waagerechte Bildzeilen wie auf einem Monitor
	{
		std::vector<glm::ivec4> scan;
		for (int y = static_cast<int>(l.my); y < static_cast<int>(l.my + l.mh); y += 3) { scan.push_back(glm::ivec4(static_cast<int>(l.mx), y, static_cast<int>(l.mx + l.mw), y)); }
		iV_Lines(scan, rgba(0, 0, 0, 38));
	}
	// --- Fadenkreuz: Linien ueber den ganzen Bildschirm an den Kanten des Sektors unter der Maus, Ring am Mauszeiger
	const int mxp = mouseX(), myp = mouseY();
	const int hover = built ? sectorAt(l, mxp, myp) : -1;
	if (hover >= 0)
	{
		float x0, y0, x1, y1; sectorRect(l, hover, x0, y0, x1, y1);
		std::vector<glm::ivec4> ch;
		for (float vx : {x0, x1}) { ch.push_back(glm::ivec4(static_cast<int>(vx), 0, static_cast<int>(vx), l.H)); ch.push_back(glm::ivec4(static_cast<int>(vx) + 4, 0, static_cast<int>(vx) + 4, l.H)); }
		for (float hy : {y0, y1}) { ch.push_back(glm::ivec4(0, static_cast<int>(hy), l.W, static_cast<int>(hy))); ch.push_back(glm::ivec4(0, static_cast<int>(hy) + 4, l.W, static_cast<int>(hy) + 4)); }
		iV_Lines(ch, rgba(240, 236, 170, 120));
		pie_DrawRoundedBox(static_cast<float>(mxp) - 9.f, static_cast<float>(myp) - 9.f, static_cast<float>(mxp) + 9.f, static_cast<float>(myp) + 9.f, rgba(0, 0, 0, 0), 9.f, rgba(240, 240, 220, 230), 1.5f);
	}
	// --- petrolfarbene Balken oben und unten mit hellen Linien
	pie_UniTransBoxFill(0, 0, W, bar, rgba(30, 70, 80, 235));
	pie_UniTransBoxFill(0, H - bar, W, H, rgba(30, 70, 80, 235));
	iV_Lines({glm::ivec4(0, l.barH - 3, l.W, l.barH - 3), glm::ivec4(0, l.H - l.barH + 2, l.W, l.H - l.barH + 2)}, rgba(200, 230, 210, 110));
	texts->title.setText(WzString::fromUtf8(astringf("%s - %s", _("CONQUEST"), s_d.title.c_str())), font_large);
	texts->title.render(24.f, bar / 2.f + static_cast<float>(iV_GetTextLineSize(font_large)) / 3.f, rgba(210, 240, 220, 255));
	texts->hint.setText(_("Left click: select sector   Right mouse drag: draw on the map   T: topography   Esc: back"), font_small);
	texts->hint.render(W - static_cast<float>(texts->hint.width()) - 24.f, bar / 2.f + 4.f, rgba(170, 210, 200, 255));
	const auto b = buttons(l);
	const char *labels[BTN_COUNT] = {_("Back"), showRelief ? _("Mosaic") : _("Topography"), showOwners ? _("Hide owners") : _("Show owners"), _("Clear drawings")};
	for (int i = 0; i < BTN_COUNT; ++i)
	{
		const bool over = mxp >= b[i].x0 && mxp < b[i].x1 && myp >= b[i].y0 && myp < b[i].y1;
		pie_DrawRoundedBox(b[i].x0, b[i].y0, b[i].x1, b[i].y1, over ? rgba(70, 130, 130, 240) : rgba(16, 44, 50, 230), 3.f, rgba(150, 210, 190, 200), 1.f);
		texts->btn[i].setText(labels[i], font_regular);
		texts->btn[i].render((b[i].x0 + b[i].x1 - static_cast<float>(texts->btn[i].width())) / 2.f, (b[i].y0 + b[i].y1) / 2.f + static_cast<float>(iV_GetTextLineSize(font_regular)) / 3.f, rgba(225, 245, 230, 255));
	}
	// --- Info-Fenster oben rechts (wie das Einblendfenster im Video): Name, Lage, Gelaende, Besitzer
	const int info = selected >= 0 ? selected : hover;
	if (info >= 0 && s_d.sectors[static_cast<size_t>(info)].land >= 0.15f)
	{
		const Sector &s = s_d.sectors[static_cast<size_t>(info)];
		if (textsFor != info)
		{
			textsFor = info;
			texts->infoName.setText(WzString::fromUtf8(s.name), font_large);
			texts->infoLines[0].setText(WzString::fromUtf8(astringf(_("Sector %c%d   %s"), 'A' + s.c, s.r + 1, latLon(s.lat, s.lon).c_str())), font_regular);
			texts->infoLines[1].setText(WzString::fromUtf8(astringf(_("Terrain: %s"), s.terrain.c_str())), font_regular);
			const std::string own = s.owner >= 0 && s.owner < static_cast<int>(s_d.owners.size()) ? s_d.owners[static_cast<size_t>(s.owner)].name : std::string("?");
			texts->infoLines[2].setText(WzString::fromUtf8(astringf(_("Controlled by: %s"), own.c_str())), font_regular);
			texts->infoLines[3].setText(WzString::fromUtf8(astringf(_("Land: %d %%"), static_cast<int>(s.land * 100.f + 0.5f))), font_regular);
		}
		const float pw = std::max(300.f, W * 0.24f), lh = static_cast<float>(iV_GetTextLineSize(font_regular)) + 4.f;
		const float ph = static_cast<float>(iV_GetTextLineSize(font_large)) + 4.f * lh + 30.f;
		const float px = l.mx + l.mw - pw - 14.f, py = l.my + 14.f;
		pie_DrawRoundedBox(px, py, px + pw, py + ph, rgba(12, 40, 38, 215), 2.f, rgba(120, 230, 150, 220), 1.5f);
		pie_UniTransBoxFill(px + 6.f, py + 6.f, px + 12.f, py + ph - 6.f, rgba(90, 230, 130, 200));
		float ty = py + 10.f + static_cast<float>(iV_GetTextLineSize(font_large)) * 0.8f;
		texts->infoName.render(px + 22.f, ty, rgba(150, 255, 170, 255));
		ty += 10.f;
		for (auto &t : texts->infoLines) { ty += lh; t.render(px + 22.f, ty, rgba(200, 236, 210, 255)); }
	}
}
