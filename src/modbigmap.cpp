// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: strategische Karte / geteilter Bildschirm wie in Supreme Commander (siehe modbigmap.h)
#include "modbigmap.h"

#include "lib/framework/frame.h"
#include "lib/framework/input.h"
#include "lib/framework/wzapp.h"
#include "lib/framework/vector.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/gfx_api.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piematrix.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/ivis_opengl/screen.h"
#include "lib/sound/audio.h"
#include "lib/sound/audio_id.h"
#include "lib/widget/button.h"
#include "lib/widget/form.h"
#include "lib/widget/widget.h"

#include "ai.h"
#include "component.h"
#include "display.h"
#include "display3d.h"
#include "feature.h"
#include "featuredef.h"
#include "droid.h"
#include "game_world.h"
#include "hci.h"
#include "map.h"
#include "modlayer.h"
#include "modpaint.h"
#include "modtactical.h"
#include "modui.h"
#include "modfleetstyle.h"
#include "order.h"
#include "radar.h"
#include "structure.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace modbigmap
{
namespace
{
int s_mode = 0;                  // 0 zu, 1 ganzer Bildschirm, 2 geteilt (Karte links)
float s_cx = 0.f, s_cy = 0.f;    // Weltmitte der Kartenansicht
float s_wpp = 16.f;              // Welteinheiten je Bildpunkt
// (E1 SupCom-Zoom, 04.12.): Mausrad ueber die Kameragrenze hinaus -> die Karte geht aus dem Kamerabild heraus auf; hineinzoomen bis
// unter die Kamerasicht -> zurueck in die 3D-Ansicht an der Mausstelle
UDWORD s_zoomAnimT0 = 0;
float s_animWpp0 = 0.f, s_animCx0 = 0.f, s_animCy0 = 0.f;
const UDWORD ZOOM_ANIM_MS = 320;
bool s_fromZoom = false;         // durch Herauszoomen geoeffnet (Hineinzoomen fuehrt zurueck)
float s_fit = 16.f;
// (Wunsch 17.11. 19:42) Anzeigearten wie in Supreme Commander: Gelaende, kartografisch (Papierkarte mit Hoehenlinien), Hoehen
// (Hoehenschichtfarben), strategisch (dunkel, nur Relief) - dazu die Einblendung der Rohstoffe (Oelquellen)
enum View { V_TERRAIN = 0, V_CARTO, V_ELEV, V_STRAT, V_COUNT };
int s_view = V_TERRAIN;
bool s_res = true;
int s_texView = -1;
GFX *s_gfx = nullptr;
iV_Image s_img;
int s_texW = 0, s_texH = 0, s_texF = 2;
unsigned s_texAt = 0;
// Maus
bool s_lDown = false, s_dragSel = false, s_mDown = false;
Vector2i s_lStart(0, 0), s_mLast(0, 0);
unsigned s_lastClick = 0;
Vector2i s_lastClickPos(0, 0);
// Knoepfe
std::shared_ptr<W_SCREEN> s_screen;
std::vector<std::shared_ptr<W_BUTTON>> s_btn;
// (Wunsch 22.11. 15:47) Kartenoptionen wie die Map Options in Supreme Commander: Anzeigeart als Auswahlkaestchen (eins aktiv) und
// "Resource Icons" als Haekchen; Bildschirmteilung mit zwei Knoepfen (Haelfte / ganz) wie die geteilte Ansicht dort (Pos1 / Ende)
// (E1, SupCom-Karte) Zeichen-Filter wie die "Strategic Filters" in Supreme Commander: Militaer (Kampfeinheiten), Wirtschaft (Fabriken,
// Labore, Kraftwerke, Bohrtuerme, Bautrupps), Aufklaerung (Sensoren, Radar, Spaeher), Verteidigung (Stellungen, Mauern, Tuerme)
enum Btn { B_MAP = 0, B_SYM, B_SPLIT, B_FULL, B_CLOSE, B_V_TERRAIN, B_V_CARTO, B_V_ELEV, B_V_STRAT, B_RES, B_F_MIL, B_F_ECO, B_F_INT, B_F_DEF, B_COUNT };
bool isViewBtn(int b) { return b >= B_V_TERRAIN && b <= B_V_STRAT; }
bool isFilterBtn(int b) { return b >= B_F_MIL && b <= B_F_DEF; }
enum Cat { C_MIL = 0, C_ECO, C_INT, C_DEF };
bool s_filter[4] = { true, true, true, true };

Cat droidCat(const DROID *d)
{
	switch (d->droidType)
	{
	case DROID_CONSTRUCT: case DROID_CYBORG_CONSTRUCT: case DROID_REPAIR: case DROID_CYBORG_REPAIR: return C_ECO;
	case DROID_SENSOR: return C_INT;
	default: return C_MIL;
	}
}

Cat structCat(const STRUCTURE *st)
{
	switch (st->pStructureType->type)
	{
	case REF_WALL: case REF_WALLCORNER: case REF_GATE: case REF_FORTRESS:
		return C_DEF;
	case REF_DEFENSE:   // Sensor-, Gegenbatterie- und VTOL-Tuerme (echter Sensorturm, keine Waffe) zaehlen zur Aufklaerung
		return (st->numWeaps == 0 && st->pStructureType->pSensor != nullptr && st->pStructureType->pSensor->location == LOC_TURRET) ? C_INT : C_DEF;
	case REF_SAT_UPLINK: case REF_LASSAT: return C_INT;
	default: return C_ECO;
	}
}

struct Rect { float x0, y0, x1, y1; };

Rect panel()
{
	const float W = static_cast<float>(pie_GetVideoBufferWidth()), H = static_cast<float>(pie_GetVideoBufferHeight());
	return s_mode == 2 ? Rect{ 0.f, 0.f, std::floor(W * 0.5f), H } : Rect{ 0.f, 0.f, W, H };
}

int s_rows = 1;   // Kopfleiste ein- oder zweizeilig (schmaler geteilter Bildschirm: Filter in der zweiten Zeile)
float rowH() { return 34.f * modui::uiScale(); }
float barH() { return rowH() * static_cast<float>(s_rows); }

Rect mapArea()
{
	Rect r = panel();
	r.y0 += barH();
	return r;
}

float worldW() { return static_cast<float>(world_coord(gameWorld.map.width)); }
float worldH() { return static_cast<float>(world_coord(gameWorld.map.height)); }

glm::vec2 toScreen(float wx, float wy)
{
	const Rect a = mapArea();
	return glm::vec2((a.x0 + a.x1) * 0.5f + (wx - s_cx) / s_wpp, (a.y0 + a.y1) * 0.5f + (wy - s_cy) / s_wpp);
}

glm::vec2 toWorld(float sx, float sy)
{
	const Rect a = mapArea();
	return glm::vec2(s_cx + (sx - (a.x0 + a.x1) * 0.5f) * s_wpp, s_cy + (sy - (a.y0 + a.y1) * 0.5f) * s_wpp);
}

bool inRect(const Rect &r, float x, float y) { return x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1; }

void fit()
{
	const Rect a = mapArea();
	s_fit = std::max(worldW() / std::max(1.f, a.x1 - a.x0), worldH() / std::max(1.f, a.y1 - a.y0)) * 1.04f;
	s_wpp = s_fit;
	s_cx = worldW() * 0.5f; s_cy = worldH() * 0.5f;
}

void clampView()
{
	s_wpp = std::clamp(s_wpp, s_fit * 0.06f, s_fit * 1.3f);
	s_cx = std::clamp(s_cx, 0.f, worldW());
	s_cy = std::clamp(s_cy, 0.f, worldH());
	// (Nutzer 06.12. 21:26 "beim Herauszoomen soll die Map in der Mitte bleiben ... wie bei Supreme Commander 1"): sieht man die ganze
	// Karte, steht sie in der Mitte (kein Verschieben an den Rand)
	if (s_wpp >= s_fit) { s_cx = worldW() * 0.5f; s_cy = worldH() * 0.5f; }
}

// ---------------------------------------------------------------- Gelaendebild (Kachelfarben, Hoehenschattierung, Nebel)
void rebuildTexture()
{
	const int mw = gameWorld.map.width, mh = gameWorld.map.height;
	if (mw <= 0 || mh <= 0) { return; }
	// (22.11.) feiner aufgeloest (bis zu 4 Texel je Feld) und weich verlaufend - vorher grob und pixelig
	const int F = std::clamp(1024 / std::max(mw, mh), 2, 4);
	s_texF = F;
	const int tw = mw * F, th = mh * F;
	if (s_gfx == nullptr || tw != s_texW || th != s_texH)
	{
		if (s_gfx == nullptr) { s_gfx = new GFX(GFX_TEXTURE, 2); }
		s_gfx->makeTexture(static_cast<size_t>(tw), static_cast<size_t>(th), gfx_api::pixel_format::FORMAT_RGBA8_UNORM_PACK8, "mem::modbigmap");
		s_img.clear();
		s_img.allocate(static_cast<unsigned>(tw), static_cast<unsigned>(th), 4, true);
		s_texW = tw; s_texH = th;
	}
	std::vector<float> rgb(static_cast<size_t>(mw) * mh * 3, 0.f);
	std::vector<float> hgt(static_cast<size_t>(mw) * mh, 0.f);
	std::vector<unsigned char> wat(static_cast<size_t>(mw) * mh, 0), see(static_cast<size_t>(mw) * mh, 0);
	float hMin = 1e9f, hMax = -1e9f;
	for (int y = 0; y < mh; ++y)
	{
		for (int x = 0; x < mw; ++x)
		{
			const MAPTILE *t = mapTile(gameWorld.map, x, y);
			const size_t i = static_cast<size_t>(y) * mw + x;
			hgt[i] = static_cast<float>(t->height);
			wat[i] = terrainType(t) == TER_WATER ? 1 : 0;
			see[i] = (selectedPlayer >= MAX_PLAYERS || TEST_TILE_VISIBLE_TO_SELECTEDPLAYER(const_cast<MAPTILE *>(t))) ? 1 : 0;
			hMin = std::min(hMin, hgt[i]); hMax = std::max(hMax, hgt[i]);
		}
	}
	const float hRange = std::max(1.f, hMax - hMin);
	for (int y = 0; y < mh; ++y)
	{
		for (int x = 0; x < mw; ++x)
		{
			const size_t i = static_cast<size_t>(y) * mw + x;
			MAPTILE *t = mapTile(gameWorld.map, x, y);
			// Licht von Nordwest: Hoehenunterschied zum Nachbarn
			const float hn = hgt[static_cast<size_t>(std::max(0, y - 1)) * mw + std::max(0, x - 1)];
			const float shade = std::clamp(1.f + (hgt[i] - hn) / 260.f, 0.55f, 1.45f);
			const bool seen = see[i] != 0;
			const float e = (hgt[i] - hMin) / hRange;   // 0 tief .. 1 hoch
			float *o = &rgb[i * 3];
			switch (s_view)
			{
			case V_CARTO:
			{
				// Papierkarte: helles Beige, mit der Hoehe etwas dunkler/braeunlicher, Wasser hellblau (Hoehenlinien kommen unten dazu)
				const float sh = 1.f + (shade - 1.f) * 0.45f;
				o[0] = (236.f - 30.f * e) * sh; o[1] = (226.f - 42.f * e) * sh; o[2] = (196.f - 58.f * e) * sh;
				if (wat[i]) { o[0] = 168.f; o[1] = 206.f; o[2] = 232.f; }
				if (!seen) { o[0] *= 0.55f; o[1] *= 0.55f; o[2] *= 0.6f; }
				break;
			}
			case V_ELEV:
			{
				// Hoehenschichten: dunkelgruen - hellgruen - gelb - braun - grau/weiss
				static const float stops[6][3] = { { 40, 110, 60 }, { 110, 170, 80 }, { 215, 205, 110 }, { 175, 120, 70 }, { 135, 110, 100 }, { 235, 235, 235 } };
				const float f = std::clamp(e, 0.f, 1.f) * 5.f;
				const int k = std::min(4, static_cast<int>(f));
				const float a = f - static_cast<float>(k);
				for (int c = 0; c < 3; ++c) { o[c] = (stops[k][c] * (1.f - a) + stops[k + 1][c] * a) * shade; }
				if (wat[i]) { o[0] = 40.f; o[1] = 90.f; o[2] = 170.f; }
				if (!seen) { o[0] *= 0.35f; o[1] *= 0.35f; o[2] *= 0.4f; }
				break;
			}
			case V_STRAT:
			{
				// strategisch: tiefes Blau, nur das Relief, Wasser etwas heller
				const float sh = std::clamp(shade, 0.7f, 1.3f);
				o[0] = 14.f * sh + 10.f * e; o[1] = 24.f * sh + 14.f * e; o[2] = 44.f * sh + 18.f * e;
				if (wat[i]) { o[0] = 10.f; o[1] = 36.f; o[2] = 70.f; }
				if (!seen) { o[0] *= 0.5f; o[1] *= 0.5f; o[2] *= 0.5f; }
				break;
			}
			default:
			{
				// (Wunsch 22.11. 15:47 "Der Hintergrund ist richtig schlecht mit dem grau, der Kontrast ist nicht gut"): kraeftige, helle
				// Bodenfarben mit deutlichem Relief statt entsaettigtem Grau; Unerforschtes dunkles Marineblau (nicht grauschwarz)
				const PIELIGHT c = radarTileColour(TileNumber_tile(t->texture));
				const float lum = (c.byte.r * 0.3f + c.byte.g * 0.59f + c.byte.b * 0.11f);
				const float sat = 1.45f;
				const float rr = lum + (c.byte.r - lum) * sat, gg = lum + (c.byte.g - lum) * sat, bb = lum + (c.byte.b - lum) * sat;
				const float k = 1.08f * (1.f + (shade - 1.f) * 1.25f);
				o[0] = rr * k; o[1] = gg * k; o[2] = bb * k;
				if (wat[i]) { o[0] = 38.f * shade; o[1] = 96.f * shade; o[2] = 168.f * shade; }
				if (!seen) { o[0] = 12.f + 6.f * e; o[1] = 18.f + 8.f * e; o[2] = 36.f + 10.f * e; }
				break;
			}
			}
		}
	}
	// Hoehe je Texel (fuer Hoehenlinien)
	std::vector<float> th2(static_cast<size_t>(tw) * th, 0.f);
	unsigned char *dst = s_img.bmp_w();
	for (int y = 0; y < th; ++y)
	{
		for (int x = 0; x < tw; ++x)
		{
			// bilinear zwischen den Kachelmitten
			const float inv = 1.f / static_cast<float>(F);
			const float fx = (static_cast<float>(x) + 0.5f) * inv - 0.5f, fy = (static_cast<float>(y) + 0.5f) * inv - 0.5f;
			const int x0 = std::clamp(static_cast<int>(std::floor(fx)), 0, mw - 1), y0 = std::clamp(static_cast<int>(std::floor(fy)), 0, mh - 1);
			const int x1 = std::min(mw - 1, x0 + 1), y1 = std::min(mh - 1, y0 + 1);
			const float ax = std::clamp(fx - static_cast<float>(x0), 0.f, 1.f), ay = std::clamp(fy - static_cast<float>(y0), 0.f, 1.f);
			unsigned char *p = dst + (static_cast<size_t>(y) * tw + x) * 4;
			for (int ch = 0; ch < 3; ++ch)
			{
				const float a = rgb[(static_cast<size_t>(y0) * mw + x0) * 3 + ch] * (1 - ax) + rgb[(static_cast<size_t>(y0) * mw + x1) * 3 + ch] * ax;
				const float b = rgb[(static_cast<size_t>(y1) * mw + x0) * 3 + ch] * (1 - ax) + rgb[(static_cast<size_t>(y1) * mw + x1) * 3 + ch] * ax;
				p[ch] = static_cast<unsigned char>(std::clamp(a * (1 - ay) + b * ay, 0.f, 255.f));
			}
			p[3] = 255;
			const float ha = hgt[static_cast<size_t>(y0) * mw + x0] * (1 - ax) + hgt[static_cast<size_t>(y0) * mw + x1] * ax;
			const float hb = hgt[static_cast<size_t>(y1) * mw + x0] * (1 - ax) + hgt[static_cast<size_t>(y1) * mw + x1] * ax;
			th2[static_cast<size_t>(y) * tw + x] = ha * (1 - ay) + hb * ay;
		}
	}
	// Hoehenlinien (kartografisch: braun, jede fuenfte kraeftiger; Hoehen/strategisch: zart)
	if (s_view != V_TERRAIN)
	{
		const float iv = std::max(12.f, hRange / 14.f);
		for (int y = 0; y + 1 < th; ++y)
		{
			for (int x = 0; x + 1 < tw; ++x)
			{
				const float h0 = th2[static_cast<size_t>(y) * tw + x];
				const int c0 = static_cast<int>(std::floor((h0 - hMin) / iv));
				const int cr = static_cast<int>(std::floor((th2[static_cast<size_t>(y) * tw + x + 1] - hMin) / iv));
				const int cd = static_cast<int>(std::floor((th2[static_cast<size_t>(y + 1) * tw + x] - hMin) / iv));
				if (c0 == cr && c0 == cd) { continue; }
				const bool index = (std::max({ c0, cr, cd }) % 5) == 0;
				unsigned char *p = dst + (static_cast<size_t>(y) * tw + x) * 4;
				if (wat[static_cast<size_t>(std::min(mh - 1, y / F)) * mw + std::min(mw - 1, x / F)]) { continue; }
				if (s_view == V_CARTO)
				{
					const float k = index ? 0.55f : 0.75f;
					p[0] = static_cast<unsigned char>(p[0] * k * 0.95f); p[1] = static_cast<unsigned char>(p[1] * k * 0.8f); p[2] = static_cast<unsigned char>(p[2] * k * 0.65f);
				}
				else if (s_view == V_STRAT)
				{
					const int add = index ? 46 : 24;
					p[0] = static_cast<unsigned char>(std::min(255, p[0] + add / 2)); p[1] = static_cast<unsigned char>(std::min(255, p[1] + add)); p[2] = static_cast<unsigned char>(std::min(255, p[2] + add + 10));
				}
				else
				{
					const float k = index ? 0.6f : 0.82f;
					p[0] = static_cast<unsigned char>(p[0] * k); p[1] = static_cast<unsigned char>(p[1] * k); p[2] = static_cast<unsigned char>(p[2] * k);
				}
			}
		}
	}
	s_gfx->updateTexture(s_img);
	s_texAt = realTime;
	s_texView = s_view;
}

void line(const glm::vec2 &a, const glm::vec2 &b, float w, PIELIGHT c);

// (E1, SupCom-Karte) Die Karte liegt als Flaeche im Weltraum: Sterne (mit leichter Parallaxe beim Verschieben) und farbige Nebel
// hinter der Karte, statt einer einfarbigen Flaeche. Billig: ein paar hundert Punkte und drei weiche Flecken.
void drawSpace(const Rect &p)
{
	using namespace modfleet;
	modfleet::gradientBox(static_cast<int>(p.x0), static_cast<int>(p.y0), static_cast<int>(p.x1), static_cast<int>(p.y1), rgba(6, 8, 18), rgba(2, 3, 9), 8);
	const float W = p.x1 - p.x0, H = p.y1 - p.y0;
	const float px = -(s_cx / std::max(1.f, worldW()) - 0.5f) * 40.f, py = -(s_cy / std::max(1.f, worldH()) - 0.5f) * 40.f;
	// Nebel: violett, blau, tuerkis - sehr weich, wenig Deckkraft
	static const PIELIGHT neb[3] = { rgba(120, 50, 170, 34), rgba(40, 80, 190, 30), rgba(30, 150, 160, 24) };
	static const float nx[3] = { 0.22f, 0.78f, 0.55f }, ny[3] = { 0.30f, 0.62f, 0.88f }, nr[3] = { 0.42f, 0.36f, 0.30f };
	for (int k = 0; k < 3; ++k)
	{
		const float cx = p.x0 + W * nx[k] + px * 0.5f, cy = p.y0 + H * ny[k] + py * 0.5f, r = std::max(W, H) * nr[k];
		pie_DrawSoftRoundedBox(cx - r, cy - r * 0.7f, cx + r, cy + r * 0.7f, neb[k], r * 0.7f, r * 0.6f);
	}
	// Sterne: feste Zufallsorte (Hash), wenige hell mit Lichthof
	const int n = std::clamp(static_cast<int>(W * H / 2600.f), 60, 700);
	for (int i = 0; i < n; ++i)
	{
		uint32_t h = static_cast<uint32_t>(i) * 2654435761u;
		h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
		const float fx = static_cast<float>(h & 0xffff) / 65535.f, fy = static_cast<float>((h >> 16) & 0xffff) / 65535.f;
		const float depth = 0.3f + 0.7f * static_cast<float>((h >> 7) & 0xff) / 255.f;
		float x = p.x0 + std::fmod(fx * W + px * depth + W, W), y = p.y0 + std::fmod(fy * H + py * depth + H, H);
		const UBYTE a = static_cast<UBYTE>(70 + 150 * depth);
		const bool blue = (h & 3u) == 0u, warm = (h & 7u) == 1u;
		const PIELIGHT c = blue ? pal_RGBA(170, 200, 255, a) : (warm ? pal_RGBA(255, 220, 180, a) : pal_RGBA(235, 238, 255, a));
		if ((h % 41u) == 0u)
		{
			pie_DrawSoftRoundedBox(x - 4.f, y - 4.f, x + 4.f, y + 4.f, pal_RGBA(c.byte.r, c.byte.g, c.byte.b, 60), 4.f, 3.f);
			pie_UniTransBoxFill(x - 1.f, y - 1.f, x + 1.f, y + 1.f, c);
		}
		else
		{
			pie_UniTransBoxFill(x, y, x + 1.f, y + 1.f, c);
		}
	}
}

/// leuchtender Kartenrand (nur die Kanten, die im Bild liegen), sanft pulsierend
void drawMapEdge(const Rect &a)
{
	const glm::vec2 m0 = toScreen(0.f, 0.f), m1 = toScreen(worldW(), worldH());
	const float x0 = std::max(a.x0, m0.x), y0 = std::max(a.y0, m0.y), x1 = std::min(a.x1, m1.x), y1 = std::min(a.y1, m1.y);
	if (x1 <= x0 || y1 <= y0) { return; }
	const float glow = 0.55f + 0.25f * modfleet::pulse(4200);
	for (int g = 7; g >= 0; --g)
	{
		const UBYTE al = static_cast<UBYTE>(g == 0 ? 235 : std::clamp(glow * 120.f * (1.f - (g - 1) / 7.f), 0.f, 255.f));
		const PIELIGHT c = g == 0 ? pal_RGBA(170, 235, 255, al) : pal_RGBA(90, 190, 255, al);
		const float o = static_cast<float>(g);
		if (m0.y >= a.y0) { line(glm::vec2(x0 - o, m0.y - o), glm::vec2(x1 + o, m0.y - o), 1.f, c); }
		if (m1.y <= a.y1) { line(glm::vec2(x0 - o, m1.y + o), glm::vec2(x1 + o, m1.y + o), 1.f, c); }
		if (m0.x >= a.x0) { line(glm::vec2(m0.x - o, y0 - o), glm::vec2(m0.x - o, y1 + o), 1.f, c); }
		if (m1.x <= a.x1) { line(glm::vec2(m1.x + o, y0 - o), glm::vec2(m1.x + o, y1 + o), 1.f, c); }
	}
}

void drawTerrain()
{
	if (s_gfx == nullptr) { return; }
	const Rect a = mapArea();
	// sichtbarer Ausschnitt der Karte (Schnitt aus Kartenflaeche und Anzeigebereich), Texturkoordinaten passend
	const glm::vec2 m0 = toScreen(0.f, 0.f), m1 = toScreen(worldW(), worldH());
	const float x0 = std::max(a.x0, m0.x), y0 = std::max(a.y0, m0.y), x1 = std::min(a.x1, m1.x), y1 = std::min(a.y1, m1.y);
	if (x1 <= x0 || y1 <= y0) { return; }
	const float u0 = (x0 - m0.x) / (m1.x - m0.x), u1 = (x1 - m0.x) / (m1.x - m0.x);
	const float v0 = (y0 - m0.y) / (m1.y - m0.y), v1 = (y1 - m0.y) / (m1.y - m0.y);
	gfx_api::gfxFloat tc[] = { u0, v0, u1, v0, u0, v1, u1, v1 };
	gfx_api::gfxFloat vx[] = { x0, y0, x1, y0, x0, y1, x1, y1 };
	s_gfx->buffers(4, vx, tc);
	const glm::mat4 mvp = glm::ortho(0.f, static_cast<float>(pie_GetVideoBufferWidth()), static_cast<float>(pie_GetVideoBufferHeight()), 0.f);
	gfx_api::RadarPSO::get().bind();
	gfx_api::RadarPSO::get().bind_constants({ mvp, glm::vec2(0), glm::vec2(0), glm::vec4(1), 0 });
	s_gfx->draw<gfx_api::RadarPSO>(mvp);
}

void line(const glm::vec2 &a, const glm::vec2 &b, float w, PIELIGHT c)
{
	const glm::vec2 d = b - a;
	const float len = glm::length(d);
	if (len < 0.01f) { return; }
	pie_DrawSoftRoundedBoxRotated((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, len + w, w, std::atan2(d.y, d.x), c, w * 0.5f, 0.9f);
}

bool visibleObj(const BASE_OBJECT *o)
{
	if (o == nullptr || o->died || selectedPlayer >= MAX_PLAYERS) { return false; }
	if (o->player == selectedPlayer) { return true; }
	return o->visible[selectedPlayer] == UBYTE_MAX;
}

float symbolScale() { return std::clamp(1.15f - s_wpp / 36.f, 0.5f, 1.0f); }

DROID *droidAt(float sx, float sy, bool ownOnly, bool enemyOnly)
{
	const float pick = 13.f * modui::uiScale();
	DROID *best = nullptr;
	float bestD = pick * pick;
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		if (ownOnly && p != selectedPlayer) { continue; }
		if (enemyOnly && (p == selectedPlayer || (selectedPlayer < MAX_PLAYERS && aiCheckAlliances(p, selectedPlayer)))) { continue; }
		for (DROID *d : gameWorld.objects.droids[p])
		{
			if (!visibleObj(d) || modlayer::layerOf(d) != modlayer::current()) { continue; }
			const glm::vec2 s = toScreen(static_cast<float>(d->pos.x), static_cast<float>(d->pos.y));
			const float dd = (s.x - sx) * (s.x - sx) + (s.y - sy) * (s.y - sy);
			if (dd < bestD) { bestD = dd; best = d; }
		}
	}
	return best;
}

STRUCTURE *enemyStructAt(float sx, float sy)
{
	const glm::vec2 w = toWorld(sx, sy);
	const int tx = map_coord(static_cast<int>(w.x)), ty = map_coord(static_cast<int>(w.y));
	if (tx < 0 || ty < 0 || tx >= gameWorld.map.width || ty >= gameWorld.map.height) { return nullptr; }
	BASE_OBJECT *o = mapTile(gameWorld.map, tx, ty)->psObject;
	if (o == nullptr || o->type != OBJ_STRUCTURE || !visibleObj(o) || selectedPlayer >= MAX_PLAYERS) { return nullptr; }
	if (o->player == selectedPlayer || aiCheckAlliances(o->player, selectedPlayer)) { return nullptr; }
	return static_cast<STRUCTURE *>(o);
}

// ---------------------------------------------------------------- Knoepfe
const char *btnLabel(int b)
{
	switch (b)
	{
	case B_MAP: return s_mode != 0 ? "Map: on" : "Map";
	case B_SYM: return modtactical::enabled() ? "Symbols: on" : "Symbols";
	case B_SPLIT: return "Hälfte";
	case B_FULL: return "Ganz";
	case B_CLOSE: return "";
	case B_V_TERRAIN: return "Gelände";
	case B_V_CARTO: return "Karte";
	case B_V_ELEV: return "Höhen";
	case B_V_STRAT: return "Strategisch";
	case B_RES: return "Rohstoffe";
	case B_F_MIL: return "Militär";
	case B_F_ECO: return "Wirtschaft";
	case B_F_INT: return "Aufklärung";
	case B_F_DEF: return "Verteidigung";
	default: return "";
	}
}

bool btnChecked(int b)
{
	if (isViewBtn(b)) { return s_view == b - B_V_TERRAIN; }
	if (isFilterBtn(b)) { return s_filter[b - B_F_MIL]; }
	return b == B_RES && s_res;
}

// (Wunsch 01.12. 18:47 "nur die Knoepfe und das Layout waren noch nicht ausgereift") Kopfleiste neu im Flotten-Stil:
// Anzeigearten als zusammenhaengende Knopfgruppe mit kleinen Bildern, Rohstoffe als Schalter, rechts Haelfte / Ganz / Schliessen.
// Passt die Leiste nicht in die Breite (geteilter Bildschirm), faellt erst der Titel und dann die Beschriftung weg (Bild + Tooltip bleiben).
bool s_labels = true;            // Beschriftung neben den Bildern (Platz reicht)
bool s_title = true;             // Titel "STRATEGISCHE KARTE" links (Platz reicht)

/// Breite eines Kopfleisten-Knopfs: Bild + (wenn Platz) Beschriftung
int headWidth(int b, float s, bool labels)
{
	const int icon = static_cast<int>(22 * s);
	if (b == B_CLOSE) { return static_cast<int>(30 * s); }
	if (!labels) { return icon + static_cast<int>(14 * s); }
	return icon + static_cast<int>(16 * s) + modui::textWidth(btnLabel(b), modui::sizeClassFor(s));
}

/// kleines Bild je Anzeigeart (in ein Quadrat der Kantenlaenge q)
void viewIcon(int b, int x, int y, int q, bool on)
{
	using namespace modfleet;
	const PIELIGHT rim = on ? rgba(200, 240, 255) : rgba(140, 170, 215);
	switch (b)
	{
	case B_V_TERRAIN:   // Gelaende: braun-gruene Flaeche mit Bergzug
		gradientBox(x, y, x + q, y + q, rgba(120, 150, 80), rgba(150, 110, 60), 4);
		for (int t = 0; t < 2; ++t)
		{
			iV_Line(x + 1, y + q * 3 / 4 + t, x + q * 2 / 5, y + q / 4 + t, rgba(240, 235, 210));
			iV_Line(x + q * 2 / 5, y + q / 4 + t, x + q * 3 / 5, y + q / 2 + t, rgba(240, 235, 210));
			iV_Line(x + q * 3 / 5, y + q / 2 + t, x + q - 1, y + q / 3 + t, rgba(240, 235, 210));
		}
		break;
	case B_V_CARTO:     // Karte: Papier mit Hoehenlinien
		fillBox(x, y, x + q, y + q, rgba(226, 214, 170));
		for (int k = 1; k <= 3; ++k)
		{
			const int r = q * k / 7;
			iV_Box(x + q / 2 - r, y + q / 2 - r * 3 / 4, x + q / 2 + r, y + q / 2 + r * 3 / 4, rgba(140, 100, 60));
		}
		break;
	case B_V_ELEV:      // Hoehen: Farbschichten
	{
		static const PIELIGHT band[5] = { rgba(40, 90, 170), rgba(70, 150, 80), rgba(190, 190, 80), rgba(180, 110, 60), rgba(240, 240, 240) };
		for (int k = 0; k < 5; ++k) { fillBox(x, y + q * (4 - k) / 5, x + q, y + q * (5 - k) / 5, band[k]); }
		break;
	}
	default:            // Strategisch: dunkel mit Gitter und Zeichen
		fillBox(x, y, x + q, y + q, rgba(12, 24, 44));
		for (int k = 1; k < 3; ++k)
		{
			iV_Line(x + q * k / 3, y, x + q * k / 3, y + q, rgba(60, 110, 170));
			iV_Line(x, y + q * k / 3, x + q, y + q * k / 3, rgba(60, 110, 170));
		}
		fillBox(x + q / 5, y + q / 5, x + q / 5 + q / 4, y + q / 5 + q / 4, rgba(90, 170, 255));
		fillBox(x + q * 3 / 5, y + q * 3 / 5, x + q * 3 / 5 + q / 4, y + q * 3 / 5 + q / 4, rgba(255, 90, 80));
		break;
	}
	iV_Box(x, y, x + q, y + q, rim);
}

/// Bild je Zeichen-Filter (Strichzeichnung)
void filterIcon(int b, int x, int y, int q, PIELIGHT ink)
{
	const float cx = x + q * 0.5f, cy = y + q * 0.5f;
	switch (b)
	{
	case B_F_MIL:   // Panzer: Wanne, Turm, Rohr
		iV_Box(x + q / 8, y + q / 2, x + q * 7 / 8, y + q * 7 / 8, ink);
		iV_Box(x + q * 3 / 8, y + q / 4 + 2, x + q * 5 / 8, y + q / 2, ink);
		iV_Line(x + q * 5 / 8, y + q * 3 / 8, x + q - 1, y + q * 3 / 8, ink);
		iV_Line(x + q * 5 / 8, y + q * 3 / 8 + 1, x + q - 1, y + q * 3 / 8 + 1, ink);
		break;
	case B_F_ECO:   // Fabrik: Saegedach und Schornstein
		iV_Line(x + 1, y + q - 2, x + q - 1, y + q - 2, ink);
		iV_Line(x + 1, y + q - 2, x + 1, y + q / 2, ink);
		iV_Line(x + 1, y + q / 2, x + q / 3, y + q / 3, ink);
		iV_Line(x + q / 3, y + q / 3, x + q / 3, y + q / 2, ink);
		iV_Line(x + q / 3, y + q / 2, x + q * 2 / 3, y + q / 3, ink);
		iV_Line(x + q * 2 / 3, y + q / 3, x + q * 2 / 3, y + q / 2, ink);
		iV_Box(x + q * 3 / 4, y + 2, x + q - 2, y + q - 2, ink);
		break;
	case B_F_INT:   // Radar: Schale und Wellen
		for (int k = 0; k < 3; ++k)
		{
			const float r = q * (0.18f + 0.15f * k);
			for (int t = 0; t < 8; ++t)
			{
				const float a0 = -2.36f + t * 0.196f, a1 = a0 + 0.196f;
				iV_Line(static_cast<int>(cx - q * 0.3f + r * std::cos(a0)), static_cast<int>(cy + q * 0.3f + r * std::sin(a0)),
				        static_cast<int>(cx - q * 0.3f + r * std::cos(a1)), static_cast<int>(cy + q * 0.3f + r * std::sin(a1)), ink);
			}
		}
		break;
	default:        // Verteidigung: Schild
		iV_Line(x + 2, y + 2, x + q - 2, y + 2, ink);
		iV_Line(x + 2, y + 2, x + 2, y + q / 2, ink);
		iV_Line(x + q - 2, y + 2, x + q - 2, y + q / 2, ink);
		iV_Line(x + 2, y + q / 2, static_cast<int>(cx), y + q - 1, ink);
		iV_Line(x + q - 2, y + q / 2, static_cast<int>(cx), y + q - 1, ink);
		iV_Line(static_cast<int>(cx), y + 4, static_cast<int>(cx), y + q - 4, ink);
		break;
	}
}

void drawBtn(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	const int b = static_cast<int>(psWidget->UserData & 0xffu);
	const bool noLabel = (psWidget->UserData & 0x100u) != 0;
	const W_BUTTON *wb = static_cast<const W_BUTTON *>(psWidget);
	const float s = modui::uiScale();
	const int x = static_cast<int>(xOffset) + psWidget->x(), y = static_cast<int>(yOffset) + psWidget->y();
	const int w = psWidget->width(), h = psWidget->height();
	const bool hover = (wb->getState() & WBUT_HIGHLIGHT) != 0, down = (wb->getState() & WBUT_DOWN) != 0;
	const int sc = modui::sizeClassFor(s);
	const int fh = (sc <= 0) ? 9 : (sc == 1 ? 12 : 16);
	if (isViewBtn(b) || isFilterBtn(b) || b == B_RES || b == B_SPLIT || b == B_FULL || b == B_CLOSE)
	{
		using namespace modfleet;
		const bool on = btnChecked(b) || (b == B_SPLIT && s_mode == 2) || (b == B_FULL && s_mode == 1);
		const int x1 = x + w, y1 = y + h;
		// Grund: gewaehlt hell mit Lichthof, sonst dunkles Glas; Anzeigearten bilden eine zusammenhaengende Gruppe
		if (on)
		{
			gradientBox(x, y, x1, y1, rgba(70, 110, 180, 245), rgba(36, 60, 120, 245), 4);
			glowFrame(x, y, x1 - 1, y1 - 1, rgba(150, 220, 255), static_cast<int>(3 * s), 0.6f);
		}
		else
		{
			gradientBox(x, y, x1, y1, hover ? rgba(52, 70, 120, 235) : rgba(30, 42, 78, 225), hover ? rgba(34, 48, 92, 235) : rgba(16, 24, 50, 225), 4);
			iV_Box(x, y, x1 - 1, y1 - 1, hover ? rgba(120, 180, 240) : rgba(64, 104, 160));
		}
		if (down) { fillBox(x, y, x1, y1, rgba(255, 255, 255, 30)); }
		const int q = std::min(h - static_cast<int>(8 * s), static_cast<int>(18 * s));
		const bool lab = isFilterBtn(b) ? !noLabel : s_labels;
		const int ix = (b == B_CLOSE || !lab) ? x + (w - q) / 2 : x + static_cast<int>(7 * s);
		const int iy = y + (h - q) / 2;
		const PIELIGHT ink = on || hover ? rgba(235, 248, 255) : rgba(170, 195, 230);
		if (isViewBtn(b)) { viewIcon(b, ix, iy, q, on); }
		else if (isFilterBtn(b)) { filterIcon(b, ix, iy, q, on ? ink : rgba(120, 132, 160)); }
		else if (b == B_RES)
		{
			// Rohstoffe: gruener Ring wie die Oelquellen auf der Karte
			const float cx = ix + q * 0.5f, cy = iy + q * 0.5f, r = q * 0.5f;
			const UBYTE a = on ? 255 : 150;
			pie_DrawSoftRoundedBox(cx - r, cy - r, cx + r, cy + r, pal_RGBA(140, 255, 100, a), r, 1.f);
			pie_DrawSoftRoundedBox(cx - r * 0.62f, cy - r * 0.62f, cx + r * 0.62f, cy + r * 0.62f, pal_RGBA(10, 30, 8, 255), r * 0.62f, 1.f);
			if (!on) { iV_Line(ix, iy + q, ix + q, iy, rgba(230, 90, 80)); }
		}
		else if (b == B_SPLIT || b == B_FULL)
		{
			// Teilung als kleines Bild: zwei Haelften bzw. ein ganzer Schirm
			const int ih = q * 3 / 4, iy2 = y + (h - ih) / 2;
			iV_Box(ix, iy2, ix + q, iy2 + ih, ink);
			if (b == B_SPLIT)
			{
				fillBox(ix + 2, iy2 + 2, ix + q / 2 - 1, iy2 + ih - 1, withAlpha(ink, 200));
				iV_Line(ix + q / 2, iy2, ix + q / 2, iy2 + ih, ink);
			}
			else { fillBox(ix + 2, iy2 + 2, ix + q - 1, iy2 + ih - 1, withAlpha(ink, 200)); }
		}
		else
		{
			// Schliessen: Kreuz
			for (int t = -1; t <= 1; ++t)
			{
				iV_Line(ix + 3 + t, iy + 3, ix + q - 3 + t, iy + q - 3, hover ? rgba(255, 150, 140) : ink);
				iV_Line(ix + q - 3 + t, iy + 3, ix + 3 + t, iy + q - 3, hover ? rgba(255, 150, 140) : ink);
			}
		}
		if (lab && b != B_CLOSE)
		{
			modui::text(btnLabel(b), ix + q + static_cast<int>(7 * s), y + (h - fh) / 2 - 1, on ? rgba(255, 255, 255) : (hover ? COL_TITLE : COL_TEXT), sc);
		}
		return;
	}
	const bool on = (b == B_MAP && s_mode != 0) || (b == B_SYM && modtactical::enabled());
	if (b == B_MAP || b == B_SYM)
	{
		// (Wunsch 22.11. 16:20 "Aus den Knoepfen Map und Symbols statt Schrift lieber Bilder machen - eine symbolische Kartendarstellung
		// und ein taktisches Symbol")
		modui::wzButton(x, y, w, h, "", on, hover, down, sc, nullptr);
		const PIELIGHT ink = on || hover ? pal_RGBA(235, 245, 255, 255) : pal_RGBA(185, 200, 230, 255);
		const int ih = h - static_cast<int>(6 * s), iw = std::min(w - static_cast<int>(8 * s), ih * 3 / 2);
		const int ix = x + (w - iw) / 2, iy = y + (h - ih) / 2;
		if (b == B_MAP)
		{
			// gefaltete Karte: drei Bahnen, gruene Landflaeche, blauer Fluss, rote Marke
			pie_UniTransBoxFill(ix, iy, ix + iw, iy + ih, pal_RGBA(226, 214, 170, 255));
			pie_UniTransBoxFill(ix + iw / 6, iy + ih / 5, ix + iw / 2, iy + ih * 3 / 4, pal_RGBA(120, 175, 95, 255));
			pie_UniTransBoxFill(ix + iw * 2 / 3, iy + ih / 3, ix + iw * 5 / 6, iy + ih * 4 / 5, pal_RGBA(140, 190, 110, 255));
			for (int t = 0; t < 2; ++t)
			{
				iV_Line(ix + 1, iy + ih * 4 / 5 + t, ix + iw / 3, iy + ih / 2 + t, pal_RGBA(70, 130, 210, 255));
				iV_Line(ix + iw / 3, iy + ih / 2 + t, ix + iw - 1, iy + ih / 4 + t, pal_RGBA(70, 130, 210, 255));
			}
			iV_Line(ix + iw / 3, iy, ix + iw / 3, iy + ih, pal_RGBA(120, 100, 70, 200));
			iV_Line(ix + iw * 2 / 3, iy, ix + iw * 2 / 3, iy + ih, pal_RGBA(120, 100, 70, 200));
			pie_UniTransBoxFill(ix + iw * 3 / 5 - 2, iy + ih / 2 - 2, ix + iw * 3 / 5 + 2, iy + ih / 2 + 2, pal_RGBA(230, 50, 40, 255));
			iV_Box(ix, iy, ix + iw, iy + ih, ink);
		}
		else
		{
			// taktisches Zeichen: blauer Rahmen (eigene Einheit) mit Ellipse (Panzer) und Kreuz (Infanterie) = Panzergrenadiere
			pie_UniTransBoxFill(ix, iy, ix + iw, iy + ih, pal_RGBA(150, 205, 255, on ? 120 : 70));
			iV_Box(ix, iy, ix + iw, iy + ih, ink);
			iV_Box(ix + 1, iy + 1, ix + iw - 1, iy + ih - 1, ink);
			iV_Line(ix + 1, iy + 1, ix + iw - 1, iy + ih - 1, ink);
			iV_Line(ix + 1, iy + ih - 1, ix + iw - 1, iy + 1, ink);
			const float ecx = ix + iw * 0.5f, ecy = iy + ih * 0.5f, ea = iw * 0.32f, eb = ih * 0.26f;
			for (int k = 0; k < 20; ++k)
			{
				const float a0 = k * 0.3141593f, a1 = (k + 1) * 0.3141593f;
				iV_Line(static_cast<int>(ecx + ea * std::cos(a0)), static_cast<int>(ecy + eb * std::sin(a0)), static_cast<int>(ecx + ea * std::cos(a1)), static_cast<int>(ecy + eb * std::sin(a1)), ink);
			}
		}
		return;
	}
	static const PIELIGHT accent = pal_RGBA(110, 200, 255, 255);
	modui::wzButton(x, y, w, h, btnLabel(b), on, hover, down, sc, b == B_CLOSE ? nullptr : &accent);
}

void open(int mode)
{
	const bool was = s_mode != 0;
	s_mode = mode;
	if (!was && mode != 0)
	{
		fit();
		s_texAt = 0;
		s_fromZoom = false;   // (06.12.) per Minikarte/Knopf geoeffnet: die Kamera bleibt, wo sie ist (zoomOutFromCamera setzt es danach)
		audio_PlayTrack(ID_SOUND_BUTTON_CLICK_5);
	}
	if (mode != 0 && was) { const float w = s_wpp; fit(); s_wpp = std::min(w, s_fit * 1.3f); }
}

void ensureScreen()
{
	if (s_screen) { return; }
	auto screen = W_SCREEN::make();
	screen->psForm->hide();   // durchlaessige Wurzel (siehe modpaint)
	s_btn.clear();
	static const char *tips[B_COUNT] = {
		"Strategische Karte - öffnet auch mit einem Klick auf die Minikarte. Pos1: geteilter Bildschirm, Ende: zurück zum Schlachtfeld",
		"Symbole: bei mittlerem und weitem Zoom zeigen sich die Einheiten als militärische Kartenzeichen statt als Modelle",
		"Geteilter Bildschirm: links die strategische Karte, rechts das Schlachtfeld (Pos1)",
		"Strategische Karte über den ganzen Bildschirm",
		"Karte schließen - zurück zum Schlachtfeld (Ende)",
		"Gelände: der Boden in seinen eigenen Farben mit Relief",
		"Karte: Papierkarte mit Höhenlinien",
		"Höhen: Höhenschichtfarben mit Höhenlinien",
		"Strategisch: dunkles Relief - die Zeichen stechen am deutlichsten hervor",
		"Rohstoffe: alle Ölquellen (unerkundete gedämpft) und die Bohrtürme darauf",
		"Militär: Kampfeinheiten zeigen oder ausblenden",
		"Wirtschaft: Fabriken, Labore, Kraftwerke, Bohrtürme und Bautrupps zeigen oder ausblenden",
		"Aufklärung: Sensoren, Radar und Späher zeigen oder ausblenden",
		"Verteidigung: Stellungen, Türme und Mauern zeigen oder ausblenden" };
	for (int b = 0; b < B_COUNT; ++b)
	{
		auto w = std::make_shared<W_BUTTON>();
		screen->psForm->attach(w);
		w->displayFunction = drawBtn;
		w->UserData = static_cast<UDWORD>(b);
		w->setTip(tips[b]);
		w->addOnClickHandler([b](W_BUTTON &) { widgScheduleTask([b]() {
			switch (b)
			{
			case B_MAP: open(s_mode != 0 ? 0 : 1); break;
			case B_SYM: modtactical::toggle(); break;
			case B_SPLIT: open(2); break;
			case B_FULL: open(1); break;
			case B_CLOSE: open(0); break;
			case B_RES: s_res = !s_res; break;
			case B_F_MIL: case B_F_ECO: case B_F_INT: case B_F_DEF: s_filter[b - B_F_MIL] = !s_filter[b - B_F_MIL]; break;
			default:
				if (isViewBtn(b)) { s_view = b - B_V_TERRAIN; s_texAt = 0; }
				break;
			}
		}); });
		s_btn.push_back(w);
	}
	widgRegisterOverlayScreenOnTopOfScreen(screen, psWScreen);
	s_screen = screen;
}

void layout()
{
	const float s = modui::uiScale();
	const int bw = static_cast<int>(70 * s), bh = static_cast<int>(18 * s), gap = static_cast<int>(3 * s);
	const int W = static_cast<int>(screenWidth);
	// "Map" und "Symbols" ueber der Minikarte
	// (18.11. 12:10) ohne Minikarte: rechts unten ueber dem Schlachtplan (nicht darauf)
	int rx = W - 2 * bw - gap - 6, ry = modpaint::stackTop() - bh - gap;
	const std::shared_ptr<WIDGET> radar = getRadarWidget();
	if (radar && radar->visible() && radar->width() > 0)
	{
		// (18.11. 01:14 "Das Menue rechts liegt teilweise uebereinander"): die gedrehte Minikarte ragt mit den Ecken bis zu 21 % ueber ihren
		// Rahmen hinaus - die Knoepfe liegen darueber mit Abstand
		const int m = rotateRadar ? static_cast<int>(radar->height() * 0.21f) : 0;
		rx = radar->x() + std::max(0, (radar->width() - (2 * bw + gap)) / 2);
		ry = radar->y() - bh - gap - m;
	}
	// (Wunsch 27.11. "Fehler beim Karten UI und den buttons ganz rechts unten: sie rutschen komplett aus dem Bild und sind nicht mehr
	// klickbar"): bei einer schmalen, hohen Karte (cam1a) ist die Minikarte schmaler als die Knopfzeile - die Zeile begann an ihrem linken
	// Rand und ragte rechts aus dem Bild ("Symbols" ganz, "Map" halb). Die Zeile bleibt jetzt immer im Bild.
	rx = std::clamp(rx, 4, std::max(4, W - (2 * bw + gap) - 6));
	ry = std::max(4, ry);
	// (22.11.) Bildknoepfe: etwas hoeher und schmaler als die Textknoepfe, rechtsbuendig in derselben Zeile
	const int iw = static_cast<int>(34 * s), ih = static_cast<int>(22 * s);
	s_btn[B_MAP]->setGeometry(rx + 2 * bw + gap - 2 * iw - gap, ry - (ih - bh), iw, ih);
	s_btn[B_SYM]->setGeometry(rx + 2 * bw + gap - iw, ry - (ih - bh), iw, ih);
	// Kopfleiste der Karte: links Titel, Anzeigearten (eine Gruppe), Rohstoffe und die Zeichen-Filter, rechts Haelfte / Ganz / Schliessen.
	// Passt das nicht in eine Zeile, faellt erst der Titel, dann die Beschriftung weg; reicht auch das nicht, kommen die Filter in eine
	// zweite Zeile (mit Beschriftung, wenn sie dort Platz hat).
	const Rect p = panel();
	const int hh = static_cast<int>(rowH() - 8.f * s);
	const int pad = static_cast<int>(10 * s), seg = static_cast<int>(2 * s), grp = static_cast<int>(12 * s);
	const int titleW = modui::textWidth("STRATEGISCHE KARTE", std::min(2, modui::sizeClassFor(s) + 1)) + static_cast<int>(18 * s);
	const int gear = s_mode == 1 ? static_cast<int>(56 * s) : 0;
	auto filtersW = [&](bool labels) { int n = 0; for (int b = B_F_MIL; b <= B_F_DEF; ++b) { n += headWidth(b, s, labels) + seg; } return n + grp; };
	auto need = [&](bool labels, bool title, bool filters) {
		int n = pad * 2 + (title ? titleW : 0);
		for (int b = B_V_TERRAIN; b <= B_V_STRAT; ++b) { n += headWidth(b, s, labels) + seg; }
		n += grp + headWidth(B_RES, s, labels) + grp;
		n += filters ? filtersW(labels) : 0;
		n += headWidth(B_SPLIT, s, labels) + headWidth(B_FULL, s, labels) + headWidth(B_CLOSE, s, labels) + 2 * seg + grp + gear;
		return n;
	};
	const int avail = static_cast<int>(p.x1 - p.x0);
	// Reihenfolge: Beschriftung geht vor einer einzigen Zeile (lieber zwei beschriftete Zeilen als nur Bilder)
	struct Try { bool labels, title; int rows; };
	static const Try tries[] = { {true, true, 1}, {true, true, 2}, {true, false, 2}, {false, true, 2}, {false, false, 2} };
	s_rows = 2; s_title = false; s_labels = false;
	for (const Try &t : tries)
	{
		if (need(t.labels, t.title, t.rows == 1) <= avail) { s_rows = t.rows; s_title = t.title; s_labels = t.labels; break; }
	}
	const int by = static_cast<int>(p.y0 + (rowH() - static_cast<float>(hh)) * 0.5f);
	int cx = static_cast<int>(p.x0) + pad + (s_title ? titleW : 0);
	for (int b = B_V_TERRAIN; b <= B_V_STRAT; ++b)
	{
		const int cw = headWidth(b, s, s_labels);
		s_btn[b]->setGeometry(cx, by, cw, hh);
		cx += cw + seg;
	}
	cx += grp;
	s_btn[B_RES]->setGeometry(cx, by, headWidth(B_RES, s, s_labels), hh);
	cx += headWidth(B_RES, s, s_labels) + grp;
	// Filter: in der ersten Zeile hinter den Rohstoffen, sonst links in der zweiten Zeile
	const bool fLabels = s_rows == 2 ? (pad * 2 + (s_title ? titleW : 0) + filtersW(true) <= avail) : s_labels;
	int fx = s_rows == 2 ? static_cast<int>(p.x0) + pad + (s_title ? titleW : 0) : cx;   // zweite Zeile unter den Anzeigearten
	const int fy = s_rows == 2 ? by + static_cast<int>(rowH()) : by;
	for (int b = B_F_MIL; b <= B_F_DEF; ++b)
	{
		const int cw = headWidth(b, s, fLabels);
		s_btn[b]->setGeometry(fx, fy, cw, hh);
		s_btn[b]->UserData = static_cast<UDWORD>(b) | (fLabels ? 0u : 0x100u);   // Beschriftung je Knopf (zweite Zeile kann sie haben)
		fx += cw + seg;
	}
	// ganzer Bildschirm: rechts oben sitzt das Zahnrad (Spielmenue) - die Knoepfe bleiben links davon
	int rx2 = static_cast<int>(p.x1) - pad - gear;
	for (int b : { B_CLOSE, B_FULL, B_SPLIT })
	{
		const int cw = headWidth(b, s, s_labels);
		rx2 -= cw;
		s_btn[b]->setGeometry(rx2, by, cw, hh);
		rx2 -= (b == B_CLOSE ? grp : seg);
	}
	for (int b = B_SPLIT; b < B_COUNT; ++b) { s_btn[b]->show(s_mode != 0); }
}
} // namespace

void tick()
{
	if (selectedPlayer >= MAX_PLAYERS || gameWorld.map.width <= 0) { return; }
	ensureScreen();
	if (s_btn.size() != B_COUNT) { return; }
	// (18.11. 12:30) im Design-Bildschirm keine Map/Symbol-Knoepfe (lagen ueber der Vorlagenliste)
	const bool design = intMode == INT_DESIGN;
	s_btn[B_MAP]->show(!design);
	s_btn[B_SYM]->show(!design);
	if (design) { return; }
	// (22.11.) wie die geteilte Ansicht in Supreme Commander: Pos1 = Bildschirm teilen, Ende = zurueck zur einfachen Ansicht
	if (!isInTextInputMode())
	{
		if (keyPressed(KEY_HOME)) { open(2); }
		else if (keyPressed(KEY_END) && s_mode != 0) { open(0); }
	}
	layout();
	if (s_mode != 0 && (s_texAt == 0 || s_texView != s_view || realTime - s_texAt > 3000u)) { rebuildTexture(); }
}

int viewCenterX(int screenW)
{
	return s_mode == 2 ? screenW * 3 / 4 : screenW / 2;
}

bool isOpen() { return s_mode != 0; }

void radarClicked(int tileX, int tileY)
{
	(void)tileX; (void)tileY;
	open(s_mode != 0 ? 0 : 1);
}

// Breite des Bodens, die die 3D-Kamera an ihrer Grenze zeigt (wie das Sichtfenster auf der Karte)
float cameraViewWidth(float dist) { return 2.f * std::max(900.f, std::min(3600.f, dist * 0.55f + 640.f)); }

void animateZoom()
{
	if (s_zoomAnimT0 == 0) { return; }
	const float t = std::min(1.f, static_cast<float>(realTime - s_zoomAnimT0) / static_cast<float>(ZOOM_ANIM_MS));
	const float e = 1.f - (1.f - t) * (1.f - t);
	s_wpp = std::exp(std::log(s_animWpp0) + (std::log(s_fit) - std::log(s_animWpp0)) * e);
	s_cx = s_animCx0 + (worldW() * 0.5f - s_animCx0) * e;
	s_cy = s_animCy0 + (worldH() * 0.5f - s_animCy0) * e;
	if (t >= 1.f) { s_zoomAnimT0 = 0; }
}

bool zoomOutFromCamera()
{
	if (s_mode != 0 || selectedPlayer >= MAX_PLAYERS || gameWorld.map.width <= 0) { return false; }
	open(1);
	const Rect a = mapArea();
	s_animWpp0 = std::min(s_fit, cameraViewWidth(getViewDistance()) / std::max(1.f, a.x1 - a.x0));
	s_animCx0 = static_cast<float>(playerPos.p.x); s_animCy0 = static_cast<float>(playerPos.p.z);
	s_zoomAnimT0 = std::max<UDWORD>(1, realTime);
	s_fromZoom = true;
	animateZoom();
	return true;
}

bool zoom(int multiplier)
{
	if (s_mode == 0 || !inRect(mapArea(), static_cast<float>(mouseX()), static_cast<float>(mouseY()))) { return false; }
	s_zoomAnimT0 = 0;
	// SupCom: auf der ganzen Karte so weit hineinzoomen, dass sie weniger zeigt als die Kamera -> zurueck ins 3D-Bild an der Mausstelle
	if (multiplier < 0 && s_mode == 1)
	{
		const Rect a = mapArea();
		if (s_wpp / 1.18f * (a.x1 - a.x0) < cameraViewWidth(static_cast<float>(MAXDISTANCE)))
		{
			const glm::vec2 w = toWorld(static_cast<float>(mouseX()), static_cast<float>(mouseY()));
			const int tx = std::clamp(map_coord(static_cast<int>(w.x)), 1, gameWorld.map.width - 2), ty = std::clamp(map_coord(static_cast<int>(w.y)), 1, gameWorld.map.height - 2);
			open(0);
			setViewPos(static_cast<UDWORD>(tx), static_cast<UDWORD>(ty), false);
			setViewDistance(static_cast<float>(MAXDISTANCE));
			s_fromZoom = false;
			return true;
		}
	}
	const glm::vec2 before = toWorld(static_cast<float>(mouseX()), static_cast<float>(mouseY()));
	s_wpp *= multiplier > 0 ? 1.18f : (1.f / 1.18f);   // wie die Kamera: positiv = heraus
	clampView();
	const glm::vec2 after = toWorld(static_cast<float>(mouseX()), static_cast<float>(mouseY()));
	s_cx += before.x - after.x; s_cy += before.y - after.y;
	// (06.12.) wie Supreme Commander: beim Herauszoomen wandert die Mitte der Ansicht zur Kartenmitte (hineinzoomen bleibt an der Maus) -
	// je weiter heraus, desto mehr; bei ganzer Karte genau in der Mitte
	if (multiplier > 0)
	{
		const Rect a = mapArea();
		const float wCam = std::min(s_fit * 0.5f, cameraViewWidth(static_cast<float>(MAXDISTANCE)) / std::max(1.f, a.x1 - a.x0));
		const float t = std::clamp((std::log(s_wpp) - std::log(wCam)) / std::max(1e-3f, std::log(s_fit) - std::log(wCam)), 0.f, 1.f);
		const float k = t * t;
		s_cx += (worldW() * 0.5f - s_cx) * k;
		s_cy += (worldH() * 0.5f - s_cy) * k;
	}
	clampView();
	return true;
}

bool processMouse(bool overUi)
{
	if (s_mode == 0 || selectedPlayer >= MAX_PLAYERS) { return false; }
	if (overUi && !s_lDown && !s_mDown) { return false; }
	const float mx = static_cast<float>(mouseX()), my = static_cast<float>(mouseY());
	const Rect pr = panel(), a = mapArea();
	const bool over = inRect(pr, mx, my);
	if (!over && !s_lDown && !s_mDown) { return false; }
	const glm::vec2 w = toWorld(mx, my);
	const Vector2i wpos(std::clamp(static_cast<int>(w.x), 0, static_cast<int>(worldW()) - 1), std::clamp(static_cast<int>(w.y), 0, static_cast<int>(worldH()) - 1));
	// Schlachtplan-Zeichnen auf der grossen Karte
	if (inRect(a, mx, my) && modpaint::processMouse(false, wpos)) { return true; }
	// verschieben: mittlere Maustaste
	if (mousePressed(MOUSE_MMB) && inRect(a, mx, my)) { s_mDown = true; s_mLast = Vector2i(mouseX(), mouseY()); }
	if (s_mDown)
	{
		if (!mouseDown(MOUSE_MMB)) { s_mDown = false; }
		else
		{
			s_cx -= static_cast<float>(mouseX() - s_mLast.x) * s_wpp; s_cy -= static_cast<float>(mouseY() - s_mLast.y) * s_wpp;
			s_mLast = Vector2i(mouseX(), mouseY());
			clampView();
		}
	}
	const bool shift = keyDown(KEY_LSHIFT) || keyDown(KEY_RSHIFT);
	// Auswahl: Klick / Rahmen
	if (mousePressed(MOUSE_LMB) && inRect(a, mx, my)) { s_lDown = true; s_dragSel = false; s_lStart = Vector2i(mouseX(), mouseY()); }
	if (s_lDown && mouseDown(MOUSE_LMB) && (std::abs(mouseX() - s_lStart.x) > 5 || std::abs(mouseY() - s_lStart.y) > 5)) { s_dragSel = true; }
	if (s_lDown && mouseReleased(MOUSE_LMB))
	{
		s_lDown = false;
		if (s_dragSel)
		{
			const float x0 = std::min<float>(s_lStart.x, mx), x1 = std::max<float>(s_lStart.x, mx);
			const float y0 = std::min<float>(s_lStart.y, my), y1 = std::max<float>(s_lStart.y, my);
			if (!shift) { clearSelection(); }
			for (DROID *d : gameWorld.objects.droids[selectedPlayer])
			{
				if (d->died || modlayer::layerOf(d) != modlayer::current()) { continue; }
				const glm::vec2 s = toScreen(static_cast<float>(d->pos.x), static_cast<float>(d->pos.y));
				if (s.x >= x0 && s.x <= x1 && s.y >= y0 && s.y <= y1) { SelectDroid(d); }
			}
		}
		else
		{
			DROID *d = droidAt(mx, my, true, false);
			const bool dbl = realTime - s_lastClick < 350u && std::abs(s_lastClickPos.x - mouseX()) < 8 && std::abs(s_lastClickPos.y - mouseY()) < 8;
			s_lastClick = realTime; s_lastClickPos = Vector2i(mouseX(), mouseY());
			if (d != nullptr)
			{
				if (!shift) { clearSelection(); }
				SelectDroid(d);
			}
			else if (dbl)
			{
				// Doppelklick: Kamera dorthin (ganzer Bildschirm: Karte schliessen)
				setViewPos(static_cast<UDWORD>(map_coord(wpos.x)), static_cast<UDWORD>(map_coord(wpos.y)), true);
				if (s_mode == 1) { s_mode = 0; }
			}
			else if (!shift) { clearSelection(); }
		}
	}
	// Befehl: Rechtsklick
	if (mouseReleased(MOUSE_RMB) && inRect(a, mx, my))
	{
		BASE_OBJECT *target = droidAt(mx, my, false, true);
		if (target == nullptr) { target = enemyStructAt(mx, my); }
		if (target != nullptr) { orderSelectedObjAdd(selectedPlayer, target, shift); }
		else { orderSelectedLoc(selectedPlayer, static_cast<uint32_t>(wpos.x), static_cast<uint32_t>(wpos.y), shift); }
		audio_PlayTrack(ID_SOUND_MESSAGEEND);
	}
	return true;
}

void draw()
{
	if (s_mode == 0 || selectedPlayer >= MAX_PLAYERS || gameWorld.map.width <= 0) { return; }
	animateZoom();
	// (Nutzer 06.12. 21:26 "die Kamera soll sich mit dem Quadrat-Ausschnitt mitbewegen ... wie bei Supreme Commander 1"): per Herauszoomen
	// geoeffnet ist die Karte die weit herausgezogene Kamera - die Kamera steht immer in der Mitte der Ansicht, ihr Sichtfenster wandert mit
	if (s_mode == 1 && s_fromZoom)
	{
		const int fx = std::clamp(static_cast<int>(s_cx), world_coord(1), world_coord(gameWorld.map.width - 1) - 1);
		const int fy = std::clamp(static_cast<int>(s_cy), world_coord(1), world_coord(gameWorld.map.height - 1) - 1);
		setPlayerPos(gameWorld.map, fx, fy);
	}
	const float sc = modui::uiScale();
	const Rect p = panel(), a = mapArea();
	// Grund (Weltraum) und Gelaende mit leuchtendem Rand
	drawSpace(p);
	if (s_gfx == nullptr) { rebuildTexture(); }
	drawTerrain();
	drawMapEdge(a);
	// Gitter (alle 16 Felder); (22.11.) kein grauer Blauschleier mehr ueber dem Gelaende
	const PIELIGHT gridCol = s_view == V_CARTO ? pal_RGBA(90, 70, 50, 45) : pal_RGBA(170, 210, 255, 34);
	const float step = static_cast<float>(world_coord(16));
	for (float gx = 0.f; gx <= worldW(); gx += step)
	{
		const glm::vec2 s0 = toScreen(gx, 0.f), s1 = toScreen(gx, worldH());
		if (s0.x < a.x0 || s0.x > a.x1) { continue; }
		line(glm::vec2(s0.x, std::max(a.y0, s0.y)), glm::vec2(s1.x, std::min(a.y1, s1.y)), 1.f, gridCol);
	}
	for (float gy = 0.f; gy <= worldH(); gy += step)
	{
		const glm::vec2 s0 = toScreen(0.f, gy), s1 = toScreen(worldW(), gy);
		if (s0.y < a.y0 || s0.y > a.y1) { continue; }
		line(glm::vec2(std::max(a.x0, s0.x), s0.y), glm::vec2(std::min(a.x1, s1.x), s1.y), 1.f, gridCol);
	}
	const modlayer::Layer view = modlayer::current();
	const float ss = symbolScale();
	// Rohstoffe: freie Oelquellen als leuchtende gruene Ringe, Bohrtuerme mit einem Ring in Spielerfarbe.
	// (Wunsch 22.11. 15:47 "Funktioniert Resources on ueberhaupt?"): vorher nur erkundete freie Quellen - im Nebel war nichts zu sehen.
	// Jetzt alle Oelquellen (wie die Massepunkte auf strategischen Karten bekannt), noch nicht erkundete gedaempft, und groesser.
	if (s_res)
	{
		const float r = std::clamp(7.f * sc * std::sqrt(s_fit / std::max(1.f, s_wpp)), 5.f * sc, 12.f * sc);
		for (const FEATURE *f : gameWorld.objects.features[0])
		{
			if (f == nullptr || f->died || f->psStats == nullptr || f->psStats->subType != FEAT_OIL_RESOURCE) { continue; }
			const bool known = selectedPlayer >= MAX_PLAYERS || TEST_TILE_VISIBLE_TO_SELECTEDPLAYER(mapTile(gameWorld.map, map_coord(f->pos.x), map_coord(f->pos.y)));
			const glm::vec2 c = toScreen(static_cast<float>(f->pos.x), static_cast<float>(f->pos.y));
			if (!inRect(a, c.x, c.y)) { continue; }
			const float k = known ? 1.f : 0.5f;
			pie_DrawSoftRoundedBox(c.x - r * 2.f, c.y - r * 2.f, c.x + r * 2.f, c.y + r * 2.f, pal_RGBA(120, 255, 90, static_cast<UBYTE>(70 * k)), r * 2.f, r * 1.2f);
			pie_DrawSoftRoundedBox(c.x - r, c.y - r, c.x + r, c.y + r, pal_RGBA(10, 30, 8, static_cast<UBYTE>(235 * k)), r, 1.f);
			pie_DrawSoftRoundedBox(c.x - r + 2.f * sc, c.y - r + 2.f * sc, c.x + r - 2.f * sc, c.y + r - 2.f * sc, pal_RGBA(140, 255, 100, static_cast<UBYTE>(255 * k)), r, 1.f);
			pie_DrawSoftRoundedBox(c.x - r * 0.42f, c.y - r * 0.42f, c.x + r * 0.42f, c.y + r * 0.42f, pal_RGBA(10, 30, 8, static_cast<UBYTE>(255 * k)), r * 0.42f, 1.f);
		}
		for (unsigned pl = 0; pl < MAX_PLAYERS; ++pl)
		{
			const PIELIGHT tc = pal_GetTeamColour(getPlayerColour(pl));
			for (const STRUCTURE *st : gameWorld.objects.structures[pl])
			{
				if (!visibleObj(st) || st->pStructureType == nullptr || st->pStructureType->type != REF_RESOURCE_EXTRACTOR) { continue; }
				const glm::vec2 c = toScreen(static_cast<float>(st->pos.x), static_cast<float>(st->pos.y));
				if (!inRect(a, c.x, c.y)) { continue; }
				const float rr = r * 1.35f;
				pie_DrawSoftRoundedBox(c.x - rr * 1.6f, c.y - rr * 1.6f, c.x + rr * 1.6f, c.y + rr * 1.6f, pal_RGBA(120, 255, 90, 60), rr * 1.6f, rr);
				pie_DrawSoftRoundedBox(c.x - rr, c.y - rr, c.x + rr, c.y + rr, pal_RGBA(140, 255, 100, 255), rr, 1.f);
				pie_DrawSoftRoundedBox(c.x - rr + 2.5f * sc, c.y - rr + 2.5f * sc, c.x + rr - 2.5f * sc, c.y + rr - 2.5f * sc, pal_RGBA(tc.byte.r, tc.byte.g, tc.byte.b, 255), rr, 1.f);
			}
		}
	}
	// Bauwerke: kleine Flaechen in Spielerfarbe, wichtige als Symbol
	for (unsigned pl = 0; pl < MAX_PLAYERS; ++pl)
	{
		const PIELIGHT tc = pal_GetTeamColour(getPlayerColour(pl));
		for (const STRUCTURE *s : gameWorld.objects.structures[pl])
		{
			if (!visibleObj(s) || modlayer::layerOf(s) != view || s->pStructureType == nullptr || s->isMobileCore()) { continue; }
			if (!s_filter[structCat(s)]) { continue; }
			const glm::vec2 c = toScreen(static_cast<float>(s->pos.x), static_cast<float>(s->pos.y));
			if (!inRect(a, c.x, c.y)) { continue; }
			const STRUCTURE_TYPE t = s->pStructureType->type;
			const bool key = t == REF_FACTORY || t == REF_CYBORG_FACTORY || t == REF_VTOL_FACTORY || t == REF_RESEARCH || t == REF_POWER_GEN
			                 || t == REF_HQ || t == REF_REPAIR_FACILITY || t == REF_RESOURCE_EXTRACTOR || (t == REF_DEFENSE && s->numWeaps > 0) || t == REF_FORTRESS;
			if (key && s_wpp < s_fit * 0.75f)
			{
				modtactical::drawStructureSymbol(s, c.x, c.y, ss * 0.85f);
			}
			else
			{
				const Vector2i size = s->size();
				const float hx = std::max(1.5f, static_cast<float>(size.x * TILE_UNITS) * 0.5f / s_wpp), hy = std::max(1.5f, static_cast<float>(size.y * TILE_UNITS) * 0.5f / s_wpp);
				pie_UniTransBoxFill(static_cast<int>(c.x - hx), static_cast<int>(c.y - hy), static_cast<int>(c.x + hx + 1.f), static_cast<int>(c.y + hy + 1.f), pal_RGBA(tc.byte.r, tc.byte.g, tc.byte.b, 220));
			}
		}
	}
	// Sichtfenster der Kamera (wie auf der Minikarte, gedrehtes Quadrat)
	{
		const float half = std::max(900.f, std::min(3600.f, getViewDistance() * 0.55f + 640.f));
		const float ang = static_cast<float>(playerPos.r.y) * (2.f * 3.14159265f / 65536.f);
		const float c = std::cos(ang), sn = std::sin(ang);
		glm::vec2 q[4];
		static const float CX[4] = { -1.f, 1.f, 1.f, -1.f }, CY[4] = { -1.f, -1.f, 1.f, 1.f };
		for (int k = 0; k < 4; ++k)
		{
			const float lx = CX[k] * half, ly = CY[k] * half;
			q[k] = toScreen(static_cast<float>(playerPos.p.x) + lx * c + ly * sn, static_cast<float>(playerPos.p.z) + ly * c - lx * sn);
		}
		for (int k = 0; k < 4; ++k) { line(q[k], q[(k + 1) % 4], 6.f * sc, pal_RGBA(255, 255, 255, 40)); }
		for (int k = 0; k < 4; ++k) { line(q[k], q[(k + 1) % 4], 1.8f * sc, pal_RGBA(255, 255, 255, 220)); }
	}
	// Schlachtplan-Zeichnungen auf der Karte
	modpaint::drawOnMap([](const Vector2i &wp, Vector2i &out) {
		const glm::vec2 s = toScreen(static_cast<float>(wp.x), static_cast<float>(wp.y));
		out = Vector2i(static_cast<int>(s.x), static_cast<int>(s.y));
		return true;
	});
	// Einheiten als taktische Symbole
	for (unsigned pl = 0; pl < MAX_PLAYERS; ++pl)
	{
		for (const DROID *d : gameWorld.objects.droids[pl])
		{
			if (!visibleObj(d) || modlayer::layerOf(d) != view || !s_filter[droidCat(d)]) { continue; }
			const glm::vec2 c = toScreen(static_cast<float>(d->pos.x), static_cast<float>(d->pos.y));
			if (!inRect(a, c.x, c.y)) { continue; }
			modtactical::drawDroidSymbol(d, c.x, c.y, ss);
		}
	}
	// Auswahlrahmen
	if (s_lDown && s_dragSel)
	{
		const float x0 = std::min<float>(s_lStart.x, mouseX()), x1 = std::max<float>(s_lStart.x, mouseX());
		const float y0 = std::min<float>(s_lStart.y, mouseY()), y1 = std::max<float>(s_lStart.y, mouseY());
		pie_UniTransBoxFill(static_cast<int>(x0), static_cast<int>(y0), static_cast<int>(x1), static_cast<int>(y1), pal_RGBA(120, 220, 255, 40));
		line(glm::vec2(x0, y0), glm::vec2(x1, y0), 1.5f, pal_RGBA(150, 230, 255, 220)); line(glm::vec2(x1, y0), glm::vec2(x1, y1), 1.5f, pal_RGBA(150, 230, 255, 220));
		line(glm::vec2(x1, y1), glm::vec2(x0, y1), 1.5f, pal_RGBA(150, 230, 255, 220)); line(glm::vec2(x0, y1), glm::vec2(x0, y0), 1.5f, pal_RGBA(150, 230, 255, 220));
	}
	// Kopfleiste im Flotten-Stil und Trennlinie zur 3D-Ansicht
	{
		using namespace modfleet;
		const int hx0 = static_cast<int>(p.x0), hy0 = static_cast<int>(p.y0), hx1 = static_cast<int>(p.x1), hy1 = static_cast<int>(p.y0 + barH());
		gradientBox(hx0, hy0, hx1, hy1, rgba(24, 36, 70, 240), rgba(10, 15, 34, 240), 6);
		fillBox(hx0, hy0 + 1, hx1, hy0 + 2, rgba(140, 215, 255, 60));
		hGradientBox(hx0 + 12, hy1 - 2, hx1 - 12, hy1, rgba(120, 220, 255, 230), rgba(54, 98, 142, 160), 12);
		if (s_title)
		{
			const int tsc = std::min(2, modui::sizeClassFor(sc) + 1);
			const int fh = tsc <= 0 ? 9 : (tsc == 1 ? 12 : 16);
			modui::text("STRATEGISCHE KARTE", hx0 + static_cast<int>(12 * sc), hy0 + (static_cast<int>(rowH()) - fh) / 2 - 1, COL_TITLE, tsc);
		}
	}
	if (s_mode == 2)
	{
		pie_UniTransBoxFill(static_cast<int>(p.x1) - 2, 0, static_cast<int>(p.x1) + 2, static_cast<int>(p.y1), pal_RGBA(150, 200, 255, 200));
	}
}

void shutdown()
{
	s_mode = 0;
	delete s_gfx;
	s_gfx = nullptr;
	s_texW = s_texH = 0;
	s_img.clear();
	if (s_screen) { widgRemoveOverlayScreen(s_screen); }
	s_screen = nullptr; s_btn.clear();
}
}
