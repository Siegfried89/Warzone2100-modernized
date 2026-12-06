// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Maschendrahtzaun unter Strom setzen (siehe modfencepower.h)
#include "modfencepower.h"
#include "modgrid.h"
#include "modlayer.h"
#include "modui.h"
#include "modwzhd.h"
#include "lib/framework/frame.h"
#include "lib/framework/fixedpoint.h"
#include "lib/framework/wzstring.h"
#include "lib/widget/widget.h"
#include "lib/widget/form.h"
#include "lib/widget/button.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piematrix.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/screen.h"
#include "lib/ivis_opengl/bitimage.h"
#include "lib/netplay/netplay.h"
#include "console.h"
#include "game_world.h"
#include "hci.h"
#include "intfac.h"
#include "intimage.h"
#include "map.h"
#include "multiplay.h"
#include "objmem.h"
#include "orderdef.h"
#include "stats.h"
#include "structure.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace modfencepower
{
namespace
{
constexpr int BTN_W = 236, BTN_H = 34;
constexpr int SOURCE_RANGE_TILES = 24;    // so weit reicht das Kabel vom Stromkasten zur Quelle
constexpr unsigned REFRESH_MS = 500;      // Anzeige (Strom am Zaun, Kabel) so oft neu ableiten

std::shared_ptr<W_SCREEN> s_screen;
std::shared_ptr<W_BUTTON> s_btn;
uint32_t s_fenceId = 0;

// Anzeige (aus den Bauwerken abgeleitet)
struct Cable { Vector3i a, b; uint32_t seed; int layer; };
std::unordered_set<uint32_t> s_live;   // Zaunstuecke unter Strom
std::vector<Cable> s_cables;
unsigned s_refreshAt = 0;

bool isSource(const STRUCTURE *s)
{
	if (s == nullptr || s->died || s->status != SS_BUILT || s->pStructureType == nullptr) { return false; }
	return s->pStructureType->type == REF_POWER_GEN || modgrid::isPole(s->pStructureType) || modgrid::isSubstation(s->pStructureType);
}

/// naechste eigene Stromquelle (Kraftwerk, Umspannwerk, Mast) im Kabelbereich
const STRUCTURE *nearestSource(unsigned player, int wx, int wy, modlayer::Layer layer)
{
	if (player >= MAX_PLAYERS) { return nullptr; }
	const STRUCTURE *best = nullptr;
	int64_t bestD = static_cast<int64_t>(world_coord(SOURCE_RANGE_TILES)) * world_coord(SOURCE_RANGE_TILES);
	for (const STRUCTURE *s : gameWorld.objects.structures[player])
	{
		if (!isSource(s) || modlayer::layerOf(s) != layer) { continue; }
		const int64_t dx = s->pos.x - wx, dy = s->pos.y - wy;
		const int64_t d = dx * dx + dy * dy;
		if (d < bestD) { bestD = d; best = s; }
	}
	return best;
}

STRUCTURE *structAtTile(int tx, int ty)
{
	if (!tileOnMap(gameWorld.map, tx, ty)) { return nullptr; }
	BASE_OBJECT *o = mapTile(gameWorld.map, tx, ty)->psObject;
	return (o != nullptr && o->type == OBJ_STRUCTURE) ? static_cast<STRUCTURE *>(o) : nullptr;
}

bool tileFree(int tx, int ty)
{
	if (tx < 1 || ty < 1 || tx >= gameWorld.map.width - 1 || ty >= gameWorld.map.height - 1) { return false; }
	MAPTILE *t = mapTile(gameWorld.map, tx, ty);
	return t != nullptr && !TileIsOccupied(t) && terrainType(t) != TER_WATER && terrainType(t) != TER_CLIFFFACE;
}

STRUCTURE_STATS *boxStats()
{
	for (unsigned i = 0; i < numStructureStats; i++)
	{
		if (isBox(&asStructureStats[i])) { return &asStructureStats[i]; }
	}
	return nullptr;
}

void say(const std::string &msg)
{
	addConsoleMessage(msg.c_str(), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
}

/// Strom am Zaun und Kabel neu ableiten (reine Anzeige, jeder Rechner fuer sich)
void refresh()
{
	if (realTime < s_refreshAt) { return; }
	s_refreshAt = realTime + REFRESH_MS;
	s_live.clear();
	s_cables.clear();
	for (unsigned p = 0; p < MAX_PLAYERS; p++)
	{
		for (const STRUCTURE *box : gameWorld.objects.structures[p])
		{
			if (box == nullptr || box->died || box->status != SS_BUILT || !isBox(box->pStructureType)) { continue; }
			const modlayer::Layer layer = modlayer::layerOf(box);
			const STRUCTURE *src = nearestSource(p, box->pos.x, box->pos.y, layer);
			if (src == nullptr) { continue; }
			s_cables.push_back(Cable{ box->pos, src->pos, box->id, layer.index() });
			// alle Zaunstuecke, die (auch schraeg) an den Kasten grenzen, und alles, was daran haengt
			std::deque<const STRUCTURE *> todo;
			const int bx = map_coord(box->pos.x), by = map_coord(box->pos.y);
			for (int dy = -1; dy <= 1; dy++)
			{
				for (int dx = -1; dx <= 1; dx++)
				{
					const STRUCTURE *f = structAtTile(bx + dx, by + dy);
					if (f != nullptr && f->player == p && isFence(f->pStructureType) && s_live.insert(f->id).second) { todo.push_back(f); }
				}
			}
			while (!todo.empty())
			{
				const STRUCTURE *f = todo.front();
				todo.pop_front();
				const int fx = map_coord(f->pos.x), fy = map_coord(f->pos.y);
				for (int dy = -1; dy <= 1; dy++)
				{
					for (int dx = -1; dx <= 1; dx++)
					{
						if ((dx == 0) == (dy == 0)) { continue; }   // nur waagrecht/senkrecht benachbart
						const STRUCTURE *g = structAtTile(fx + dx, fy + dy);
						if (g != nullptr && g->player == p && isFence(g->pStructureType) && s_live.insert(g->id).second) { todo.push_back(g); }
					}
				}
			}
		}
	}
}

STRUCTURE *selectedFence()
{
	if (selectedPlayer >= MAX_PLAYERS) { return nullptr; }
	STRUCTURE *found = nullptr;
	for (STRUCTURE *s : gameWorld.objects.structures[selectedPlayer])
	{
		if (s == nullptr || s->died || !s->selected) { continue; }
		if (found != nullptr) { return nullptr; }   // mehrere gewaehlt
		found = s;
	}
	if (found == nullptr || found->status != SS_BUILT || !isFence(found->pStructureType)) { return nullptr; }
	return found;
}

void drawButton(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	const W_BUTTON *b = static_cast<const W_BUTTON *>(psWidget);
	const int x0 = static_cast<int>(xOffset) + psWidget->x(), y0 = static_cast<int>(yOffset) + psWidget->y();
	const int w = psWidget->width(), h = psWidget->height();
	refresh();
	const bool live = s_fenceId != 0 && s_live.count(s_fenceId) != 0;
	const bool hover = b->isMouseOverWidget() && !live;
	const bool down = (b->getState() & WBUT_DOWN) != 0 && !live;
	modwzhd::textButton(x0, y0, w, h, "", live, hover, down);
	// Sinnbild: WZ-Blitz (Strom)
	const int is = h - 8;
	const int iw = iV_GetImageWidth(IntImages, IMAGE_DES_POWER), ih = iV_GetImageHeight(IntImages, IMAGE_DES_POWER);
	const float k = std::min(static_cast<float>(is) / std::max(1, iw), static_cast<float>(is) / std::max(1, ih));
	const int dw = std::max(1, static_cast<int>(iw * k)), dh = std::max(1, static_cast<int>(ih * k));
	const int ix = x0 + 8, iy = y0 + (h - dh) / 2;
	modwzhd::drawIntfac(IMAGE_DES_POWER, ix, iy, dw, dh, hover);
	const std::string label = live ? "Zaun steht unter Strom" : "Mit Stromnetz verbinden";
	const int tx = ix + dw + 10;
	modui::text(modui::fit(label, x0 + w - tx - 6, 0), tx, y0 + (h - 12) / 2, live ? pal_RGBA(150, 200, 255, 255) : pal_RGBA(220, 228, 255, 255), 0);
}

void ensureScreen()
{
	if (s_screen) { return; }
	auto screen = W_SCREEN::make();
	screen->psForm->hide();   // verborgene Wurzel = durchlaessig fuer Mausklicks
	auto b = std::make_shared<W_BUTTON>();
	screen->psForm->attach(b);
	b->displayFunction = drawButton;
	b->setTip("Stellt neben den Zaun einen kleinen Stromkasten und legt ein Kabel zum n\xC3\xA4" "chsten eigenen Kraftwerk, Umspannwerk oder "
	          "Strommast (bis 24 Felder). Der ganze zusammenh\xC3\xA4ngende Zaun steht dann unter Strom.");
	b->addOnClickHandler([](W_BUTTON &)
	{
		const uint32_t id = s_fenceId;
		widgScheduleTask([id]()
		{
			if (selectedPlayer >= MAX_PLAYERS) { return; }
			for (STRUCTURE *s : gameWorld.objects.structures[selectedPlayer])
			{
				if (s == nullptr || s->id != id || s->died) { continue; }
				refresh();
				if (s_live.count(id) != 0) { say("Dieser Zaun steht schon unter Strom."); return; }
				if (nearestSource(s->player, s->pos.x, s->pos.y, modlayer::layerOf(s)) == nullptr)
				{
					say("Kein eigenes Kraftwerk, Umspannwerk oder Strommast in Kabelreichweite (24 Felder).");
					return;
				}
				sendStructureFencePower(s, OrderSource::widget());
				return;
			}
		});
	});
	b->hide();
	widgRegisterOverlayScreenOnTopOfScreen(screen, psWScreen);
	s_screen = screen;
	s_btn = b;
}

bool project(const Vector3i &world, const glm::mat4 &m, Vector2i &out)
{
	const Vector3i pos(world.x, world.z, -world.y);   // wie clipXYZ(): Hoehe wird y, Kartenrichtung z (negiert)
	return pie_RotateProjectWithPerspective(&pos, m, &out) > 0;
}

} // namespace

bool isFence(const STRUCTURE_STATS *psStats)
{
	return psStats != nullptr && psStats->id == "A0ChainFence";
}

bool isBox(const STRUCTURE_STATS *psStats)
{
	return psStats != nullptr && psStats->id == "A0FenceBox";
}

void tick()
{
	STRUCTURE *fence = selectedFence();
	if (fence == nullptr && !s_screen) { return; }
	ensureScreen();
	if (fence == nullptr)
	{
		s_btn->hide();
		s_fenceId = 0;
		return;
	}
	s_fenceId = fence->id;
	const float sc = modui::uiScale();
	const int w = static_cast<int>(BTN_W * sc), h = static_cast<int>(BTN_H * sc);
	s_btn->setGeometry((static_cast<int>(screenWidth) - w) / 2, static_cast<int>(screenHeight) - h - static_cast<int>(150 * sc), w, h);
	s_btn->show();
}

void shutdown()
{
	if (s_screen)
	{
		widgRemoveOverlayScreen(s_screen);
	}
	s_btn.reset();
	s_screen.reset();
	s_fenceId = 0;
}

void connect(STRUCTURE *fence)
{
	if (fence == nullptr || fence->died || !isFence(fence->pStructureType) || fence->player >= MAX_PLAYERS) { return; }
	STRUCTURE_STATS *st = boxStats();
	if (st == nullptr) { return; }   // Mod-Paket ohne Stromkasten
	const modlayer::Layer layer = modlayer::layerOf(fence);
	const STRUCTURE *src = nearestSource(fence->player, fence->pos.x, fence->pos.y, layer);
	if (src == nullptr) { return; }
	// schon ein Kasten am selben Zaun? (zusammenhaengende Stuecke) - dann nichts
	std::vector<const STRUCTURE *> pieces{ fence };
	{
		std::unordered_set<uint32_t> seen;
		std::deque<const STRUCTURE *> todo{ fence };
		seen.insert(fence->id);
		while (!todo.empty())
		{
			const STRUCTURE *f = todo.front();
			todo.pop_front();
			const int fx = map_coord(f->pos.x), fy = map_coord(f->pos.y);
			for (int dy = -1; dy <= 1; dy++)
			{
				for (int dx = -1; dx <= 1; dx++)
				{
					const STRUCTURE *g = structAtTile(fx + dx, fy + dy);
					if (g == nullptr || g->player != fence->player) { continue; }
					if (isBox(g->pStructureType)) { return; }
					if ((dx == 0) != (dy == 0) && isFence(g->pStructureType) && seen.insert(g->id).second) { todo.push_back(g); pieces.push_back(g); }
				}
			}
		}
	}
	// freies Nachbarfeld am Zaunstueck, das der Quelle am naechsten ist (ganzer zusammenhaengender Zaun, nicht nur das angeklickte Stueck:
	// sonst lief das Kabel quer durch den eigenen Zaun)
	int fx = map_coord(fence->pos.x), fy = map_coord(fence->pos.y);
	int bestX = -1, bestY = -1;
	int64_t bestD = INT64_MAX;
	for (const STRUCTURE *f : pieces)
	{
		const int px = map_coord(f->pos.x), py = map_coord(f->pos.y);
		for (int dy = -1; dy <= 1; dy++)
		{
			for (int dx = -1; dx <= 1; dx++)
			{
				if ((dx == 0 && dy == 0) || !tileFree(px + dx, py + dy)) { continue; }
				const int64_t ddx = world_coord(px + dx) + TILE_UNITS / 2 - src->pos.x, ddy = world_coord(py + dy) + TILE_UNITS / 2 - src->pos.y;
				const int64_t d = ddx * ddx + ddy * ddy + ((dx != 0 && dy != 0) ? (int64_t(1) << 40) : 0);   // schraeg nur, wenn kein gerader Nachbar frei ist (Kasten direkt am Zaun)
				if (d < bestD) { bestD = d; bestX = px + dx; bestY = py + dy; fx = px; fy = py; }
			}
		}
	}
	if (bestX < 0)
	{
		if (fence->player == selectedPlayer) { say("Neben dem Zaun ist kein Platz f\xC3\xBCr den Stromkasten."); }
		return;
	}
	// Tuer zum Zaun hin
	const int ddx = fx - bestX, ddy = fy - bestY;
	const uint16_t dir = std::abs(ddx) >= std::abs(ddy) ? (ddx > 0 ? DEG(90) : DEG(270)) : (ddy > 0 ? DEG(180) : 0);
	STRUCTURE *box = buildStructureDir(gameWorld, st, static_cast<UDWORD>(world_coord(bestX) + TILE_UNITS / 2), static_cast<UDWORD>(world_coord(bestY) + TILE_UNITS / 2),
	                                   dir, fence->player, false, generateSynchronisedObjectId(), false, true, true);
	if (box == nullptr) { return; }
	box->status = SS_BUILT;
	buildingComplete(box, gameWorld);
	modlayer::assignLayer(box, layer);
	s_refreshAt = 0;
	if (fence->player == selectedPlayer) { say("Zaun ans Stromnetz angeschlossen."); }
}

bool isElectrified(const STRUCTURE *fence)
{
	if (fence == nullptr) { return false; }
	refresh();
	return s_live.count(fence->id) != 0;
}

// Kabel liegt lose geschlungen auf dem Boden: von (ax, ay) bis (bx, by), seitlich in Wellen, dazu zwei, drei Schlaufen - fest je Saat
// (06.12.) auch fuer die Ladekabel der Cyborgs (modcybpower)
void appendGroundCable(std::vector<glm::ivec4> &lines, int iax, int iay, int ibx, int iby, unsigned seed, const glm::mat4 &m)
{
	const double ax = iax, ay = iay, bx = ibx, by = iby;
	const double dx = bx - ax, dy = by - ay, len = std::max(1.0, std::sqrt(dx * dx + dy * dy));
	const double nx = -dy / len, ny = dx / len;
	const int steps = std::clamp(static_cast<int>(len / 14.0), 8, 160);
	const double ph = (seed % 97) * 0.13, waves = std::max(1.5, len / 260.0);
	Vector2i prev(0, 0);
	bool havePrev = false;
	for (int k = 0; k <= steps; k++)
	{
		const double t = static_cast<double>(k) / steps;
		const double fade = std::min(1.0, std::min(t, 1.0 - t) * 8.0);   // an den Enden gerade
		double off = std::sin(t * waves * 6.2831853 + ph) * 9.0 * fade;
		// Schlaufen: kleine Kreise an zwei Stellen
		for (double at : { 0.33 + (seed % 7) * 0.02, 0.68 - (seed % 5) * 0.02 })
		{
			const double u = (t - at) * len / 30.0;
			if (u > -0.5 && u < 0.5) { off += std::sin((u + 0.5) * 6.2831853) * 10.0; }
		}
		const double wx = ax + dx * t + nx * off, wy = ay + dy * t + ny * off;
		const int ix = std::clamp(static_cast<int>(wx), 0, world_coord(gameWorld.map.width) - 1);
		const int iy = std::clamp(static_cast<int>(wy), 0, world_coord(gameWorld.map.height) - 1);
		const Vector3i w(ix, iy, map_Height(gameWorld.map, ix, iy) + 2);
		Vector2i sp(0, 0);
		const bool ok = project(w, m, sp);
		if (ok && havePrev)
		{
			lines.emplace_back(prev.x, prev.y, sp.x, sp.y);
			lines.emplace_back(prev.x, prev.y + 1, sp.x, sp.y + 1);
		}
		prev = sp;
		havePrev = ok;
	}
}

void drawOverlay(const glm::mat4 &m)
{
	refresh();
	if (s_cables.empty()) { return; }
	const int view = modlayer::current().index();
	std::vector<glm::ivec4> lines;
	for (const Cable &c : s_cables)
	{
		if (c.layer != view) { continue; }
		appendGroundCable(lines, c.a.x + 10, c.a.y + 12, c.b.x, c.b.y, c.seed, m);
	}
	if (!lines.empty()) { iV_Lines(lines, pal_RGBA(28, 28, 30, 255)); }
}

void reset()
{
	s_live.clear();
	s_cables.clear();
	s_refreshAt = 0;
}

}
