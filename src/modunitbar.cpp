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
#include "stats.h"

namespace modunitbar
{
namespace
{
constexpr int ROWS = 3;
constexpr int CELL = 40;          // Kachel (virtuelle Punkte)
constexpr int GAP = 3;
constexpr int PAD = 8;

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

// ---------------------------------------------------------------- Leiste
class Bar : public WIDGET
{
public:
	std::vector<uint32_t> ids;   // Einheiten in der Reihenfolge der Kacheln
	int cols = 0;

	void display(int xOffset, int yOffset) override
	{
		if (modelCacheStale(s_gen)) { s_cache.clear(); }
		const int x0 = xOffset + x(), y0 = yOffset + y(), w = width(), h = height();
		if (ids.empty()) { return; }
		// Rahmen (Platzhalter, bis die Supreme-Commander-Leiste kommt): dunkles Metall mit hellem Rand
		pie_UniTransBoxFill(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x0 + w), static_cast<float>(y0 + h), pal_RGBA(10, 18, 14, 215));
		iV_Box(x0, y0, x0 + w - 1, y0 + h - 1, pal_RGBA(110, 130, 120, 230));
		iV_Box(x0 + 2, y0 + 2, x0 + w - 3, y0 + h - 3, pal_RGBA(40, 70, 50, 200));
		std::vector<DROID *> ds;
		for (uint32_t id : ids) { if (DROID *d = IdToDroid(gameWorld.objects, id, selectedPlayer)) { ds.push_back(d); } }
		if (ds.size() == 1)
		{
			// eine Einheit: gross mit Namen und Lebensbalken
			DROID *d = ds[0];
			const int pct = healthPct(d);
			const int big = h - 2 * PAD;
			pie_UniTransBoxFill(static_cast<float>(x0 + PAD), static_cast<float>(y0 + PAD), static_cast<float>(x0 + PAD + big), static_cast<float>(y0 + PAD + big), pal_RGBA(4, 12, 6, 230));
			drawWire(wireFor(d), x0 + PAD + big / 2, y0 + PAD + big / 2, big * 44 / 100, pct);
			m_name.setText(WzString::fromUtf8(droidGetName(d)), font_regular_bold);
			m_name.render(static_cast<float>(x0 + 2 * PAD + big), static_cast<float>(y0 + PAD + 16), healthColour(pct, 255));
			m_info.setText(WzString::fromUtf8(astringf("%d %%  (%u / %u)", pct, d->body, d->originalBody)), font_regular);
			m_info.render(static_cast<float>(x0 + 2 * PAD + big), static_cast<float>(y0 + PAD + 40), pal_RGBA(200, 230, 210, 255));
			const int bx0 = x0 + 2 * PAD + big, bx1 = x0 + w - PAD, by = y0 + PAD + 52;
			pie_UniTransBoxFill(static_cast<float>(bx0), static_cast<float>(by), static_cast<float>(bx1), static_cast<float>(by + 8), pal_RGBA(30, 40, 34, 230));
			pie_UniTransBoxFill(static_cast<float>(bx0), static_cast<float>(by), static_cast<float>(bx0 + (bx1 - bx0) * pct / 100), static_cast<float>(by + 8), healthColour(pct, 230));
			return;
		}
		for (size_t i = 0; i < ds.size(); ++i)
		{
			const int c = static_cast<int>(i) / ROWS, r = static_cast<int>(i) % ROWS;
			if (c >= cols) { break; }
			const int cx0 = x0 + PAD + c * (CELL + GAP), cy0 = y0 + PAD + r * (CELL + GAP);
			const bool over = mouseX() >= cx0 && mouseX() < cx0 + CELL && mouseY() >= cy0 && mouseY() < cy0 + CELL;
			pie_UniTransBoxFill(static_cast<float>(cx0), static_cast<float>(cy0), static_cast<float>(cx0 + CELL), static_cast<float>(cy0 + CELL), over ? pal_RGBA(20, 50, 28, 240) : pal_RGBA(4, 12, 6, 230));
			drawWire(wireFor(ds[i]), cx0 + CELL / 2, cy0 + CELL / 2, CELL * 42 / 100, healthPct(ds[i]));
		}
	}

	void clicked(W_CONTEXT *psContext, WIDGET_KEY) override
	{
		const int mx = psContext->mx - x(), my = psContext->my - y();
		const int c = (mx - PAD) / (CELL + GAP), r = (my - PAD) / (CELL + GAP);
		if (mx < PAD || my < PAD || c < 0 || r < 0 || r >= ROWS) { return; }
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

std::shared_ptr<W_SCREEN> s_screen;
std::shared_ptr<Bar> s_bar;

void ensureScreen()
{
	if (s_screen) { return; }
	auto screen = W_SCREEN::make();
	screen->psForm->hide();   // verborgene Wurzel = durchlaessig fuer Mausklicks
	auto bar = std::make_shared<Bar>();
	screen->psForm->attach(bar);
	widgRegisterOverlayScreenOnTopOfScreen(screen, psWScreen);
	s_screen = screen;
	s_bar = bar;
}
} // namespace

void tick()
{
	if (selectedPlayer >= MAX_PLAYERS || !getWidgetsStatus()) { if (s_bar) { s_bar->hide(); } return; }
	ensureScreen();
	std::vector<uint32_t> ids;
	for (const DROID *d : gameWorld.objects.droids[selectedPlayer]) { if (d != nullptr && d->selected && !d->died) { ids.push_back(d->id); } }
	Bar &b = *s_bar;
	if (ids.empty()) { b.ids.clear(); b.hide(); return; }
	const int W = static_cast<int>(screenWidth), H = static_cast<int>(screenHeight);
	const int maxCols = std::max(4, (W * 55 / 100 - 2 * PAD) / (CELL + GAP));
	const int need = (static_cast<int>(ids.size()) + ROWS - 1) / ROWS;
	b.cols = std::min(maxCols, need);
	const int bw = ids.size() == 1 ? 360 : 2 * PAD + std::max(b.cols, 4) * (CELL + GAP) - GAP;
	const int bh = 2 * PAD + ROWS * (CELL + GAP) - GAP;
	b.setGeometry((W - bw) / 2, H - bh - 30, bw, bh);   // ueber dem Energiebalken
	b.ids.swap(ids);
	b.show();
}

void shutdown()
{
	if (s_screen) { widgRemoveOverlayScreen(s_screen); }
	s_bar.reset();
	s_screen.reset();
	s_cache.clear();
}
}
