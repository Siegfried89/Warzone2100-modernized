// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Auswahl-Leiste mit Drahtgitter-Einheiten wie StarCraft 1 (siehe modunitbar.h)
#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include "lib/framework/vector.h"   // vor glm (Swizzles)
#include "lib/framework/frame.h"
#include "modunitbar.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/gtx/transform.hpp>

#include "lib/framework/frame.h"
#include "lib/framework/input.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/screen.h"
#include "lib/ivis_opengl/textdraw.h"
#include "lib/widget/widget.h"
#include "lib/widget/form.h"

#include "display.h"
#include "droid.h"
#include "game_world.h"
#include "hci.h"
#include "multiplay.h"
#include "objmem.h"
#include "order.h"
#include "radar.h"
#include "modping.h"
#include "levels.h"
#include "loop.h"
#include "scores.h"
#include "lib/gamelib/gtime.h"
#include "lib/sound/audio.h"
#include "lib/sound/audio_id.h"
#include "lib/ivis_opengl/bitimage.h"
#include <physfs.h>
#include "stats.h"

namespace modunitbar
{
namespace
{

// ---------------------------------------------------------------- Drahtgitter
struct Wire { std::vector<glm::vec4> seg; };   // Strecken in -1..1 (y nach unten)
std::unordered_map<std::string, Wire> s_cache;
unsigned s_gen = 0;

/// Kanten eines Modells, die man als Linie zeichnet: Rand-Kanten und Knicke (keine Diagonalen in ebenen Vierecken)
void addShape(const iIMDShape *s, const glm::mat4 &m, std::vector<glm::vec3> &out)
{
	if (s == nullptr) { return; }
	struct E { int n = 0; Vector3f nrm; bool feature = false; };
	std::map<uint64_t, E> edges;
	for (const iIMDPoly &p : s->polys)
	{
		for (int k = 0; k < 3; ++k)
		{
			const uint32_t a = p.pindex[k], b = p.pindex[(k + 1) % 3];
			if (a >= s->points.size() || b >= s->points.size() || a == b) { continue; }
			const uint64_t key = (static_cast<uint64_t>(std::min(a, b)) << 32) | std::max(a, b);
			E &e = edges[key];
			if (e.n == 0) { e.nrm = p.normal; }
			else if (glm::dot(glm::vec3(e.nrm), glm::vec3(p.normal)) < 0.96f) { e.feature = true; }
			++e.n;
		}
	}
	for (const auto &kv : edges)
	{
		if (kv.second.n >= 2 && !kv.second.feature) { continue; }
		const Vector3f &pa = s->points[static_cast<size_t>(kv.first >> 32)];
		const Vector3f &pb = s->points[static_cast<size_t>(kv.first & 0xffffffffu)];
		out.push_back(glm::vec3(m * glm::vec4(pa.x, pa.y, pa.z, 1.f)));
		out.push_back(glm::vec3(m * glm::vec4(pb.x, pb.y, pb.z, 1.f)));
	}
}

const iIMDShape *dm(const iIMDBaseShape *b) { return b != nullptr ? b->displayModel() : nullptr; }

/// Turm (Halterung + Waffe/System) an einem Anschluss des Rumpfs
void addTurret(const iIMDShape *body, size_t conn, const iIMDBaseShape *mount, const iIMDBaseShape *gun, std::vector<glm::vec3> &out)
{
	glm::mat4 m(1.f);
	if (body != nullptr && conn < body->connectors.size()) { m = glm::translate(glm::vec3(body->connectors[conn].xzy())); }
	const iIMDShape *ms = dm(mount);
	addShape(ms, m, out);
	if (ms != nullptr && !ms->connectors.empty()) { m = m * glm::translate(glm::vec3(ms->connectors[0].xzy())); }
	addShape(dm(gun), m, out);
}

const Wire &wireFor(const DROID *d)
{
	std::string key = std::to_string(d->asBits[COMP_BODY]) + "/" + std::to_string(d->asBits[COMP_PROPULSION]) + "/" + std::to_string(d->asBits[COMP_SENSOR])
	                  + "/" + std::to_string(d->asBits[COMP_CONSTRUCT]) + "/" + std::to_string(d->asBits[COMP_REPAIRUNIT]);
	for (unsigned i = 0; i < d->numWeaps; ++i) { key += "w" + std::to_string(d->asWeaps[i].nStat); }
	auto it = s_cache.find(key);
	if (it != s_cache.end()) { return it->second; }
	std::vector<glm::vec3> pts;
	const BODY_STATS *bs = d->getBodyStats();
	const iIMDShape *body = bs != nullptr ? dm(bs->pIMD) : nullptr;
	addShape(body, glm::mat4(1.f), pts);
	if (bs != nullptr)
	{
		const size_t pi = static_cast<size_t>(d->asBits[COMP_PROPULSION]) * NUM_PROP_SIDES;
		if (pi + RIGHT_PROP < bs->ppIMDList.size())
		{
			addShape(dm(bs->ppIMDList[pi + LEFT_PROP]), glm::mat4(1.f), pts);
			addShape(dm(bs->ppIMDList[pi + RIGHT_PROP]), glm::mat4(1.f), pts);
		}
	}
	for (unsigned i = 0; i < d->numWeaps && i < MAX_WEAPONS; ++i)
	{
		const size_t w = d->asWeaps[i].nStat;
		if (w < asWeaponStats.size()) { addTurret(body, i, asWeaponStats[w].pMountGraphic, asWeaponStats[w].pIMD, pts); }
	}
	if (d->numWeaps == 0)
	{
		const size_t sc = d->asBits[COMP_SENSOR], cc = d->asBits[COMP_CONSTRUCT], rc = d->asBits[COMP_REPAIRUNIT];
		if (cc > 0 && cc < asConstructStats.size()) { addTurret(body, 0, asConstructStats[cc].pMountGraphic, asConstructStats[cc].pIMD, pts); }
		else if (rc > 0 && rc < asRepairStats.size()) { addTurret(body, 0, asRepairStats[rc].pMountGraphic, asRepairStats[rc].pIMD, pts); }
		else if (sc > 0 && sc < asSensorStats.size()) { addTurret(body, 0, asSensorStats[sc].pMountGraphic, asSensorStats[sc].pIMD, pts); }
	}
	// Blick schraeg von vorn rechts oben (wie die StarCraft-Bilder), parallel projiziert
	const glm::mat4 view = glm::rotate(glm::radians(28.f), glm::vec3(1.f, 0.f, 0.f)) * glm::rotate(glm::radians(-145.f), glm::vec3(0.f, 1.f, 0.f));
	glm::vec2 lo(1e9f), hi(-1e9f);
	std::vector<glm::vec2> p2;
	p2.reserve(pts.size());
	for (const glm::vec3 &p : pts)
	{
		const glm::vec3 v = glm::vec3(view * glm::vec4(p, 1.f));
		const glm::vec2 q(v.x, -v.y);
		lo = glm::min(lo, q); hi = glm::max(hi, q);
		p2.push_back(q);
	}
	Wire w;
	const glm::vec2 c = (lo + hi) * 0.5f;
	const float k = 2.f / std::max(1.f, std::max(hi.x - lo.x, hi.y - lo.y));
	for (size_t i = 0; i + 1 < p2.size(); i += 2)
	{
		const glm::vec2 a = (p2[i] - c) * k, b = (p2[i + 1] - c) * k;
		w.seg.push_back(glm::vec4(a, b));
	}
	return s_cache.emplace(key, std::move(w)).first->second;
}

PIELIGHT healthColour(int pct, int alpha)
{
	// StarCraft: gruen -> gelb -> rot
	PIELIGHT c;
	if (pct > 66) { c = pal_RGBA(90, 255, 110, static_cast<uint8_t>(alpha)); }
	else if (pct > 33) { c = pal_RGBA(255, 230, 70, static_cast<uint8_t>(alpha)); }
	else { c = pal_RGBA(255, 80, 60, static_cast<uint8_t>(alpha)); }
	return c;
}

void drawWire(const Wire &w, int cx, int cy, int half, int pct)
{
	std::vector<glm::ivec4> ln;
	ln.reserve(w.seg.size());
	for (const glm::vec4 &s : w.seg)
	{
		ln.push_back(glm::ivec4(cx + static_cast<int>(s.x * half), cy + static_cast<int>(s.y * half), cx + static_cast<int>(s.z * half), cy + static_cast<int>(s.w * half)));
	}
	// Leuchten: breiter, schwacher Schein darunter, dann die helle Linie
	const PIELIGHT glow = healthColour(pct, 45);
	for (const glm::ivec2 o : {glm::ivec2(1, 1)})
	{
		std::vector<glm::ivec4> g(ln);
		for (glm::ivec4 &l : g) { l += glm::ivec4(o, o); }
		iV_Lines(g, glow);
	}
	iV_Lines(ln, healthColour(pct, 255));
}

int healthPct(const DROID *d)
{
	const uint32_t mx = std::max<uint32_t>(1, d->originalBody);
	return std::clamp(static_cast<int>(static_cast<uint64_t>(d->body) * 100 / mx), 0, 100);
}

// ---------------------------------------------------------------- Supreme-Commander-Bilder (nur im lokalen Mod-Paket)
// Reihenfolge = w/scui.py (images/scui.img)
enum Img { I_STRIP, I_STRIPLINE, I_CORNER_L, I_CORNER_R, I_MFD, I_UNITS_L, I_UNITS_M, I_UNITS_R, I_ORDERS, I_EMPTY, I_BTNGLOW, I_UNITGLOW, I_ORDER0 };
enum Ord { O_STOP, O_PATROL, O_REPAIR, O_FERRY, O_RECLAIM, O_ATTACK, O_RETURNFIRE, O_RETALIATE, O_HOLDFIRE, O_MOVE, O_GUARD, O_STAND, O_COUNT };
enum Var { V_UP, V_OVER, V_DOWN, V_SEL };

IMAGEFILE *s_img = nullptr;
bool s_tried = false;

bool art()
{
	if (!s_tried)
	{
		s_tried = true;
		if (PHYSFS_exists("images/scui.img"))
		{
			s_img = iV_LoadImageFile("images/scui.img");
			if (s_img != nullptr && s_img->numImages() < static_cast<size_t>(I_ORDER0 + O_COUNT * 4)) { iV_FreeImageFile(s_img); s_img = nullptr; }
		}
	}
	return s_img != nullptr;
}

void img(int id, int x, int y, int w, int h, uint8_t alpha = 255)
{
	if (w <= 0 || h <= 0 || !art()) { return; }
	iV_DrawImageFileAnisotropic(s_img, static_cast<UWORD>(id), x, y, Vector2f(static_cast<float>(w), static_cast<float>(h)), defaultProjectionMatrix(), alpha);
}

void box(int x0, int y0, int x1, int y1, PIELIGHT c)
{
	if (x1 > x0 && y1 > y0) { pie_UniTransBoxFill(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1), static_cast<float>(y1), c); }
}

// ---------------------------------------------------------------- Aufteilung der Leiste (virtuelle Punkte)
// Supreme Commander (Bildschirm unten): schwarzer Balken ueber die ganze Breite, links das Multifunktionsfeld (hier hinter den
// Sechseck-Knoepfen), in der Mitte das Einheitenfeld, rechts das Befehlsfeld; die Minikarte behaelt ihren Rahmen ganz rechts.
constexpr int HS = 160;            // Hoehe des Balkens (SupCom: 216 von 768 Bildpunkten, hier bei 1080 Zeilen rund ein Fuenftel)
constexpr int ROWS = 3;
constexpr int CELL = 33;           // Kachel im Gitter
constexpr int GAP = 3;

struct Layout
{
	int W = 0, H = 0, y0 = 0;
	int mfdX = 0, mfdY = 0, mfdS = 0;
	int panX0 = 0, panY0 = 0, panX1 = 0, panY1 = 0;
	int ordX = 0, ordY = 0, ordW = 0, ordH = 0;
	int gridX0 = 0, gridY0 = 0, gridX1 = 0, gridY1 = 0;
	int pingX = 0, pingY = 0, pingW = 0, pingH = 0;   // (05.12.) vier SupCom-Ping-Knoepfe links im Einheitenfeld
};

Layout layout()
{
	Layout L;
	L.W = static_cast<int>(screenWidth);
	L.H = static_cast<int>(screenHeight);
	L.y0 = L.H - HS;
	L.mfdS = HS - 8;
	L.mfdX = std::max(0, RET_X + RET_FORMWIDTH / 2 - L.mfdS / 2);
	L.mfdY = L.H - L.mfdS - 4;
	int rx = L.W - 8;
	if (const std::shared_ptr<WIDGET> r = getRadarWidget())
	{
		if (r->visible()) { rx = r->x() + 6; }
	}
	L.ordH = HS - 4;
	L.ordW = static_cast<int>(std::lround(160.0 * L.ordH / 220.0));
	L.ordX = rx - 6 - L.ordW;
	L.ordY = L.y0 + 2;
	L.panX0 = L.mfdX + L.mfdS + 6;
	L.panX1 = L.ordX - 6;
	L.panY0 = L.y0 + 4;
	L.panY1 = L.H - 2;
	L.pingH = (ROWS * (CELL + GAP) - GAP - 3 * 2) / 4;
	L.pingW = L.pingH * 76 / 48;
	L.pingX = L.panX0 + 12;
	L.pingY = L.panY0 + 9;
	L.gridX0 = L.pingX + L.pingW + 10;
	L.gridX1 = L.panX1 - 12;
	L.gridY0 = L.panY0 + 9;
	L.gridY1 = L.gridY0 + ROWS * (CELL + GAP) - GAP;   // darunter bleibt der Energiebalken frei
	return L;
}

bool stripWanted()
{
	return selectedPlayer < MAX_PLAYERS && getWidgetsStatus() && intMode != INT_DESIGN && intMode != INT_INTELMAP && intMode != INT_MISSIONRES;
}

// ---------------------------------------------------------------- Hintergrund (ganz hinten im Bildschirm der Spieloberflaeche)
class Strip : public WIDGET
{
public:
	void display(int, int) override
	{
		const Layout L = layout();
		if (!art())
		{
			// ohne Mod-Paket: schlichter dunkler Balken
			box(0, L.y0, L.W, L.H, pal_RGBA(6, 9, 11, 235));
			box(0, L.y0, L.W, L.y0 + 1, pal_RGBA(70, 110, 115, 255));
			return;
		}
		img(I_STRIP, 0, L.y0 - 1, L.W, HS + 1);
		const int cs = 33;   // Ecken 48 SupCom-Punkte
		img(I_STRIPLINE, cs, L.y0 - 6, L.W - 2 * cs, 8);
		img(I_CORNER_L, 0, L.y0 - cs, cs, cs);
		img(I_CORNER_R, L.W - cs, L.y0 - cs, cs, cs);
		img(I_MFD, L.mfdX, L.mfdY, L.mfdS, L.mfdS);
		// Einheitenfeld: Kappen links/rechts, Mitte gestreckt
		const int ph = L.panY1 - L.panY0, cw = static_cast<int>(std::lround(80.0 * ph / 132.0));
		if (L.panX1 - L.panX0 > 2 * cw)
		{
			img(I_UNITS_L, L.panX0, L.panY0, cw, ph);
			img(I_UNITS_M, L.panX0 + cw, L.panY0, L.panX1 - L.panX0 - 2 * cw, ph);
			img(I_UNITS_R, L.panX1 - cw, L.panY0, cw, ph);
		}
		img(I_ORDERS, L.ordX, L.ordY, L.ordW, L.ordH);
		drawClock(L);
	}

private:
	/// Kartenname und Spielzeit oben rechts im Einheitenfeld (lagen frueher links unten im Bild - jetzt unter dem Balken)
	void drawClock(const Layout &L)
	{
		if (gamePaused()) { return; }
		char t[255];
		const bool showMs = gameTimeGetMod() < Rational(1, 4);
		getAsciiTime(t, showMs ? graphicsTime : gameTime, showMs);
		m_time.setText(WzString::fromUtf8(t), font_small);
		m_map.setText(WzString::fromUtf8(mapNameWithoutTechlevel(getLevelName())), font_small);
		const int right = L.panX1 - 14, top = L.panY0 + 4;
		m_time.render(static_cast<float>(right - m_time.width()), static_cast<float>(top - m_time.aboveBase()), pal_RGBA(150, 200, 205, 255));
		m_map.render(static_cast<float>(right - m_time.width() - 12 - m_map.width()), static_cast<float>(top - m_map.aboveBase()), pal_RGBA(110, 140, 145, 255));
	}

	WzText m_time, m_map;
};

// ---------------------------------------------------------------- Einheiten-Gitter
class Bar : public WIDGET
{
public:
	std::vector<uint32_t> ids;   // Einheiten in der Reihenfolge der Kacheln
	int cols = 0;

	void display(int xOffset, int yOffset) override
	{
		if (modelCacheStale(s_gen)) { s_cache.clear(); }
		const int x0 = xOffset + x(), y0 = yOffset + y(), w = width(), h = height();
		std::vector<DROID *> ds;
		for (uint32_t id : ids) { if (DROID *d = IdToDroid(gameWorld.objects, id, selectedPlayer)) { ds.push_back(d); } }
		if (ds.empty()) { return; }
		if (ds.size() == 1)
		{
			// eine Einheit: gross mit Namen und Lebensbalken
			DROID *d = ds[0];
			const int pct = healthPct(d);
			const int big = h;
			box(x0, y0, x0 + big, y0 + big, pal_RGBA(2, 8, 4, 200));
			if (art()) { img(I_UNITGLOW, x0, y0, big, big, 22); }
			drawWire(wireFor(d), x0 + big / 2, y0 + big / 2, big * 44 / 100, pct);
			const int tx = x0 + big + 14;
			m_name.setText(WzString::fromUtf8(droidGetName(d)), font_regular_bold);
			m_name.render(static_cast<float>(tx), static_cast<float>(y0 + 18), healthColour(pct, 255));
			m_info.setText(WzString::fromUtf8(astringf("%d %%  (%u / %u)", pct, d->body, d->originalBody)), font_regular);
			m_info.render(static_cast<float>(tx), static_cast<float>(y0 + 42), pal_RGBA(200, 230, 210, 255));
			const int bx0 = tx, bx1 = std::min(x0 + w, tx + 300), by = y0 + 54;
			box(bx0, by, bx1, by + 8, pal_RGBA(30, 40, 34, 230));
			box(bx0, by, bx0 + (bx1 - bx0) * pct / 100, by + 8, healthColour(pct, 230));
			return;
		}
		for (size_t i = 0; i < ds.size(); ++i)
		{
			const int c = static_cast<int>(i) / ROWS, r = static_cast<int>(i) % ROWS;
			if (c >= cols) { break; }
			const int cx0 = x0 + c * (CELL + GAP), cy0 = y0 + r * (CELL + GAP);
			const bool over = mouseX() >= cx0 && mouseX() < cx0 + CELL && mouseY() >= cy0 && mouseY() < cy0 + CELL;
			box(cx0, cy0, cx0 + CELL, cy0 + CELL, pal_RGBA(3, 12, 6, 220));
			iV_Box(cx0, cy0, cx0 + CELL - 1, cy0 + CELL - 1, pal_RGBA(30, 70, 40, 200));
			if (over && art()) { img(I_UNITGLOW, cx0 - 4, cy0 - 4, CELL + 8, CELL + 8, 60); }
			drawWire(wireFor(ds[i]), cx0 + CELL / 2, cy0 + CELL / 2, CELL * 42 / 100, healthPct(ds[i]));
		}
	}

	void clicked(W_CONTEXT *psContext, WIDGET_KEY) override
	{
		const int mx = psContext->mx - x(), my = psContext->my - y();
		const int c = mx / (CELL + GAP), r = my / (CELL + GAP);
		if (mx < 0 || my < 0 || r >= ROWS) { return; }
		const size_t i = static_cast<size_t>(c * ROWS + r);
		if (i >= ids.size() || ids.size() == 1) { return; }
		DROID *d = IdToDroid(gameWorld.objects, ids[i], selectedPlayer);
		if (d == nullptr) { return; }
		const bool shift = keyDown(KEY_LSHIFT) || keyDown(KEY_RSHIFT), ctrl = keyDown(KEY_LCTRL) || keyDown(KEY_RCTRL);
		if (shift) { DeSelectDroid(d); return; }
		const Wire *same = &wireFor(d);
		std::vector<DROID *> keep;
		for (uint32_t id : ids)
		{
			DROID *o = IdToDroid(gameWorld.objects, id, selectedPlayer);
			if (o != nullptr && (o == d || (ctrl && &wireFor(o) == same))) { keep.push_back(o); }
		}
		clearSelection();
		for (DROID *o : keep) { SelectDroid(o); }
	}

private:
	WzText m_name, m_info;
};

// ---------------------------------------------------------------- Befehlsfeld (4 Reihen x 3, Platz-Lage wie orders_bmp_layout.lua)
struct Slot { Ord ord; int lx, ly; const char *tip; };
const Slot SLOTS[12] = {
	{O_STOP, 7, 12, "Stopp – alle Befehle abbrechen"},
	{O_PATROL, 57, 12, "Patrouille – der nächste Bewegungsbefehl wird eine Patrouille zwischen beiden Punkten"},
	{O_GUARD, 106, 12, "Diese Stelle bewachen"},
	{O_REPAIR, 7, 63, "Zur Reparatur fahren"},
	{O_FERRY, 57, 63, "Zurück zur Basis"},
	{O_RECLAIM, 106, 63, "Recyceln (braucht eine Fabrik oder Reparaturanlage)"},
	{O_RETURNFIRE, 6, 111, "Feuer frei"},
	{O_RETALIATE, 56, 111, "Nur das Feuer erwidern"},
	{O_HOLDFIRE, 106, 111, "Feuer einstellen"},
	{O_ATTACK, 6, 161, "Verfolgen – Ziele verfolgen"},
	{O_MOVE, 56, 161, "Nur kurz nachsetzen"},
	{O_STAND, 106, 161, "Position halten – nie verfolgen"},
};

template <typename F>
void forEachSelected(F f)
{
	if (selectedPlayer >= MAX_PLAYERS) { return; }
	for (DROID *d : gameWorld.objects.droids[selectedPlayer])
	{
		if (d != nullptr && !d->died && d->selected && !d->isTransporter()) { f(d); }
	}
}

bool anySelected()
{
	bool any = false;
	forEachSelected([&](DROID *) { any = true; });
	return any;
}

/// Zustandsknopf: leuchtet, wenn alle ausgewaehlten Einheiten so eingestellt sind
bool ordActive(Ord o)
{
	SECONDARY_ORDER sec;
	SECONDARY_STATE st;
	switch (o)
	{
	case O_PATROL: sec = DSO_PATROL; st = DSS_PATROL_SET; break;
	case O_RETURNFIRE: sec = DSO_ATTACK_LEVEL; st = DSS_ALEV_ALWAYS; break;
	case O_RETALIATE: sec = DSO_ATTACK_LEVEL; st = DSS_ALEV_ATTACKED; break;
	case O_HOLDFIRE: sec = DSO_ATTACK_LEVEL; st = DSS_ALEV_NEVER; break;
	case O_ATTACK: sec = DSO_HALTTYPE; st = DSS_HALT_PURSUE; break;
	case O_MOVE: sec = DSO_HALTTYPE; st = DSS_HALT_GUARD; break;
	case O_STAND: sec = DSO_HALTTYPE; st = DSS_HALT_HOLD; break;
	case O_REPAIR: sec = DSO_RETURN_TO_LOC; st = DSS_RTL_REPAIR; break;
	case O_FERRY: sec = DSO_RETURN_TO_LOC; st = DSS_RTL_BASE; break;
	default: return false;
	}
	bool all = true, any = false;
	forEachSelected([&](DROID *d) { any = true; all = all && secondaryGetState(d, sec, ModeQueue) == st; });
	return any && all;
}

void setSecondary(SECONDARY_ORDER sec, SECONDARY_STATE st)
{
	forEachSelected([&](DROID *d) { secondarySetState(d, gameWorld.objects, sec, st); });
}

void runOrd(Ord o)
{
	switch (o)
	{
	case O_STOP: forEachSelected([](DROID *d) { orderDroid(d, DORDER_STOP, ModeQueue); }); break;
	case O_PATROL: setSecondary(DSO_PATROL, ordActive(O_PATROL) ? DSS_NONE : DSS_PATROL_SET); break;
	case O_GUARD: forEachSelected([](DROID *d) { orderDroidLoc(d, DORDER_GUARD, d->pos.x, d->pos.y, ModeQueue); }); break;
	case O_REPAIR: setSecondary(DSO_RETURN_TO_LOC, DSS_RTL_REPAIR); break;
	case O_FERRY: setSecondary(DSO_RETURN_TO_LOC, DSS_RTL_BASE); break;
	case O_RECLAIM: setSecondary(DSO_RECYCLE, DSS_RECYCLE_SET); break;
	case O_RETURNFIRE: setSecondary(DSO_ATTACK_LEVEL, DSS_ALEV_ALWAYS); break;
	case O_RETALIATE: setSecondary(DSO_ATTACK_LEVEL, DSS_ALEV_ATTACKED); break;
	case O_HOLDFIRE: setSecondary(DSO_ATTACK_LEVEL, DSS_ALEV_NEVER); break;
	case O_ATTACK: setSecondary(DSO_HALTTYPE, DSS_HALT_PURSUE); break;
	case O_MOVE: setSecondary(DSO_HALTTYPE, DSS_HALT_GUARD); break;
	case O_STAND: setSecondary(DSO_HALTTYPE, DSS_HALT_HOLD); break;
	default: break;
	}
}

class OrderBtn : public WIDGET
{
public:
	explicit OrderBtn(int slot) : m_slot(slot) {}

	void display(int xOffset, int yOffset) override
	{
		const int x0 = xOffset + x(), y0 = yOffset + y(), w = width(), h = height();
		if (!anySelected())
		{
			img(I_EMPTY, x0, y0, w, h);
			return;
		}
		const Ord o = SLOTS[m_slot].ord;
		const bool over = mouseX() >= x0 && mouseX() < x0 + w && mouseY() >= y0 && mouseY() < y0 + h;
		const bool down = over && mouseDown(MOUSE_LMB);
		const Var v = down ? V_DOWN : (ordActive(o) ? V_SEL : (over ? V_OVER : V_UP));
		if (!art())
		{
			box(x0, y0, x0 + w, y0 + h, v == V_SEL ? pal_RGBA(40, 120, 90, 230) : pal_RGBA(20, 30, 34, 230));
			iV_Box(x0, y0, x0 + w - 1, y0 + h - 1, over ? pal_RGBA(150, 230, 220, 255) : pal_RGBA(70, 110, 115, 255));
			return;
		}
		img(I_ORDER0 + static_cast<int>(o) * 4 + static_cast<int>(v), x0, y0, w, h);
	}

	void clicked(W_CONTEXT *, WIDGET_KEY key) override
	{
		if (key != WKEY_PRIMARY || !anySelected()) { return; }
		runOrd(SLOTS[m_slot].ord);
		audio_PlayTrack(ID_SOUND_SELECT);
	}

	std::string getTip() override { return anySelected() ? std::string(SLOTS[m_slot].tip) : std::string(); }

private:
	int m_slot;
};

// ---------------------------------------------------------------- Ping-Knoepfe (SupCom-Multifunktionsfeld: Achtung, Bewegen, Angriff, Markierung)
const char *const PING_TIPS[4] = {
	"Ping \"Achtung\" (gelb) - dann auf Boden, Minikarte oder strategische Karte klicken",
	"Ping \"Hierher\" (blau) - dann auf Boden, Minikarte oder strategische Karte klicken",
	"Ping \"Angriff\" (rot) - dann auf Boden, Minikarte oder strategische Karte klicken",
	"Markierung (gelb, bleibt eine Minute) - dann auf Boden, Minikarte oder strategische Karte klicken",
};

class PingBtn : public WIDGET
{
public:
	explicit PingBtn(int k) : m_k(k) {}

	void display(int xOffset, int yOffset) override
	{
		const int x0 = xOffset + x(), y0 = yOffset + y(), w = width(), h = height();
		const bool over = mouseX() >= x0 && mouseX() < x0 + w && mouseY() >= y0 && mouseY() < y0 + h;
		modping::drawButton(m_k, x0, y0, w, h, over && mouseDown(MOUSE_LMB) ? 2 : (over ? 1 : 0));
	}

	void clicked(W_CONTEXT *, WIDGET_KEY key) override
	{
		if (key != WKEY_PRIMARY) { return; }
		const modping::Type t = static_cast<modping::Type>(m_k);
		if (modping::armed() && modping::armedType() == t) { modping::disarm(); }
		else { modping::arm(t); }
		audio_PlayTrack(ID_SOUND_SELECT);
	}

	std::string getTip() override { return PING_TIPS[m_k]; }

private:
	int m_k;
};

// ---------------------------------------------------------------- Anlegen im Bildschirm der Spieloberflaeche
std::weak_ptr<W_SCREEN> s_owner;
std::shared_ptr<Strip> s_strip;
std::shared_ptr<Bar> s_bar;
std::vector<std::shared_ptr<OrderBtn>> s_btns;
std::vector<std::shared_ptr<PingBtn>> s_pings;

void detach()
{
	for (const std::shared_ptr<WIDGET> &w : std::vector<std::shared_ptr<WIDGET>>{s_strip, s_bar})
	{
		if (w && w->parent()) { w->parent()->detach(w.get()); }
	}
	for (const auto &b : s_btns) { if (b && b->parent()) { b->parent()->detach(b.get()); } }
	for (const auto &b : s_pings) { if (b && b->parent()) { b->parent()->detach(b.get()); } }
	s_pings.clear();
	s_strip.reset();
	s_bar.reset();
	s_btns.clear();
	s_owner.reset();
}

void ensureWidgets()
{
	if (!psWScreen) { return; }
	if (s_strip && s_owner.lock() == psWScreen) { return; }
	detach();
	s_strip = std::make_shared<Strip>();
	s_strip->id = 0x5C0B0000;
	psWScreen->psForm->attach(s_strip, WIDGET::ChildZPos::Back);   // unter allen Knoepfen und Fenstern
	s_bar = std::make_shared<Bar>();
	s_bar->id = 0x5C0B0001;
	psWScreen->psForm->attach(s_bar);
	for (int i = 0; i < 12; ++i)
	{
		auto b = std::make_shared<OrderBtn>(i);
		b->id = static_cast<UDWORD>(0x5C0B0010 + i);
		psWScreen->psForm->attach(b);
		s_btns.push_back(b);
	}
	for (int i = 0; i < 4; ++i)
	{
		auto b = std::make_shared<PingBtn>(i);
		b->id = static_cast<UDWORD>(0x5C0B0020 + i);
		psWScreen->psForm->attach(b);
		s_pings.push_back(b);
	}
	s_owner = psWScreen;
}
} // namespace

void tick()
{
	if (!stripWanted())
	{
		if (s_strip) { s_strip->hide(); s_bar->hide(); for (auto &b : s_btns) { b->hide(); } for (auto &b : s_pings) { b->hide(); } }
		return;
	}
	ensureWidgets();
	if (!s_strip) { return; }
	const Layout L = layout();
	s_strip->setGeometry(0, L.y0, L.W, HS);   // Ecken und Kante darueber zeichnet display() ausserhalb (Klicks dort gehen in die Welt)
	s_strip->show();
	const double k = L.ordH / 220.0;
	for (int i = 0; i < 12; ++i)
	{
		const int bs = static_cast<int>(std::lround(48 * k));
		s_btns[static_cast<size_t>(i)]->setGeometry(L.ordX + static_cast<int>(std::lround(SLOTS[i].lx * k)), L.ordY + static_cast<int>(std::lround(SLOTS[i].ly * k)), bs, bs);
		s_btns[static_cast<size_t>(i)]->show();
	}
	for (int i = 0; i < 4; ++i)
	{
		s_pings[static_cast<size_t>(i)]->setGeometry(L.pingX, L.pingY + i * (L.pingH + 2), L.pingW, L.pingH);
		s_pings[static_cast<size_t>(i)]->show();
	}
	std::vector<uint32_t> ids;
	for (const DROID *d : gameWorld.objects.droids[selectedPlayer]) { if (d != nullptr && d->selected && !d->died) { ids.push_back(d->id); } }
	Bar &b = *s_bar;
	// SupCom: im Einheitenfeld stehen beim Bauen die Bauoptionen - das WZ-Bau-/Fabrikfenster liegt dort, dann ruht das Gitter
	if (ids.empty() || widgGetFromID(psWScreen, IDOBJ_FORM) != nullptr) { b.ids.clear(); b.hide(); return; }
	b.cols = std::max(1, (L.gridX1 - L.gridX0 + GAP) / (CELL + GAP));
	b.setGeometry(L.gridX0, L.gridY0, L.gridX1 - L.gridX0, L.gridY1 - L.gridY0);
	b.ids.swap(ids);
	b.show();
}

int reservedBottom()
{
	return s_strip != nullptr && s_strip->visible() ? HS : 0;
}

bool ownsClock()
{
	return s_strip != nullptr && s_strip->visible();
}

void shutdown()
{
	detach();
	s_cache.clear();
	if (s_img != nullptr) { iV_FreeImageFile(s_img); s_img = nullptr; }
	s_tried = false;
}
}
