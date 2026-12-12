// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 19:02 "man klickt auf das Gebaeude und man kann sie so upgraden (aehnlich wie in supreme commander die
// masseextraktoren) ... Auch dowgraden geht wieder"): Knoepfe ueber der unteren Leiste, solange genau ein eigenes, fertiges Bauwerk
// gewaehlt ist, das umgebaut werden oder ein Modul bekommen kann. Jeder Knopf zeigt Pfeil (auf/ab), Namen und Kosten; der Klick schickt
// STRUCTUREINFO_MOD_SWITCH (auf allen Rechnern gleich, modupgrade::startSwitch / startModule).
#include "modupgradeui.h"
#include "modupgrade.h"
#include "modui.h"
#include "modwzhd.h"
#include "lib/framework/frame.h"
#include "lib/widget/widget.h"
#include "lib/widget/form.h"
#include "lib/widget/button.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/screen.h"
#include "lib/netplay/netplay.h"
#include "game_world.h"
#include "hci.h"
#include "multiplay.h"
#include "objmem.h"
#include "orderdef.h"
#include "power.h"
#include "stats.h"
#include "structure.h"
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace modupgradeui
{
namespace
{
constexpr int MAX_BTN = 24;
constexpr int BTN_W = 250, BTN_H = 28, GAP = 4, ROWS = 6;
constexpr uint32_t MODULE = 0xFFFFFFFFu;

struct Btn { std::shared_ptr<W_BUTTON> w; uint32_t stats = 0; int cost = 0; bool up = true; std::string label; };
std::shared_ptr<W_SCREEN> s_screen;
Btn s_btn[MAX_BTN];
uint32_t s_structId = 0;
uint32_t s_listKey = 0;
int s_count = 0;

STRUCTURE *selectedStructure()
{
	if (selectedPlayer >= MAX_PLAYERS) { return nullptr; }
	STRUCTURE *found = nullptr;
	for (STRUCTURE *s : gameWorld.objects.structures[selectedPlayer])
	{
		if (s == nullptr || s->died || !s->selected) { continue; }
		if (found != nullptr) { return nullptr; }   // mehrere gewaehlt
		found = s;
	}
	if (found == nullptr || found->status != SS_BUILT) { return nullptr; }
	return found;
}

std::string nameOf(const STRUCTURE_STATS *st)
{
	return st->name.isEmpty() ? st->id.toUtf8() : std::string(getStatsName(st));
}

void drawButton(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	const W_BUTTON *b = static_cast<const W_BUTTON *>(psWidget);
	const int x0 = static_cast<int>(xOffset) + psWidget->x(), y0 = static_cast<int>(yOffset) + psWidget->y();
	const int w = psWidget->width(), h = psWidget->height();
	const Btn *bt = nullptr;
	for (const Btn &c : s_btn) { if (c.w.get() == b) { bt = &c; break; } }
	if (bt == nullptr) { return; }
	const bool hover = b->isMouseOverWidget();
	const bool down = (b->getState() & WBUT_DOWN) != 0;
	const bool afford = selectedPlayer < MAX_PLAYERS && getPower(selectedPlayer) >= bt->cost;
	modwzhd::textButton(x0, y0, w, h, "", false, hover, down);
	// Pfeil: gruen aufwaerts (Ausbau/Modul), gelb abwaerts
	const PIELIGHT arrowCol = bt->up ? pal_RGBA(120, 230, 120, 255) : pal_RGBA(240, 200, 90, 255);
	const int ax = x0 + 12, ay = y0 + h / 2;
	for (int k = 0; k < 6; ++k)
	{
		const int yy = bt->up ? ay - 3 + k : ay + 3 - k;
		pie_BoxFill(ax - k, yy, ax + k + 1, yy + 1, arrowCol);
	}
	const std::string cost = std::to_string(bt->cost);
	const int cw = static_cast<int>(cost.size()) * 7 + 6;
	modui::text(modui::fit(bt->label, w - 34 - cw, 0), x0 + 24, y0 + (h - 12) / 2, pal_RGBA(220, 228, 255, 255), 0);
	modui::text(cost, x0 + w - cw, y0 + (h - 12) / 2, afford ? pal_RGBA(255, 214, 90, 255) : pal_RGBA(230, 90, 80, 255), 0);
}

void ensureScreen()
{
	if (s_screen) { return; }
	auto screen = W_SCREEN::make();
	screen->psForm->hide();   // verborgene Wurzel = durchlaessig fuer Mausklicks
	for (int i = 0; i < MAX_BTN; ++i)
	{
		auto b = std::make_shared<W_BUTTON>();
		screen->psForm->attach(b);
		b->displayFunction = drawButton;
		const int idx = i;
		b->addOnClickHandler([idx](W_BUTTON &)
		{
			const uint32_t id = s_structId, stats = s_btn[idx].stats;
			widgScheduleTask([id, stats]()
			{
				if (selectedPlayer >= MAX_PLAYERS) { return; }
				STRUCTURE *s = IdToStruct(id, selectedPlayer);
				if (s == nullptr || s->died) { return; }
				sendStructureSwitch(s, stats, OrderSource::widget());
			});
		});
		b->hide();
		s_btn[i].w = b;
	}
	widgRegisterOverlayScreenOnTopOfScreen(screen, psWScreen);
	s_screen = screen;
}

void hideAll()
{
	for (Btn &b : s_btn) { if (b.w) { b.w->hide(); } }
	s_structId = 0;
	s_listKey = 0;
	s_count = 0;
}
}

void tick()
{
	STRUCTURE *s = selectedStructure();
	if (s == nullptr && !s_screen) { return; }
	ensureScreen();
	if (s == nullptr || modupgrade::isSelfBuilding(s)) { hideAll(); return; }
	const unsigned player = s->player;
	std::vector<STRUCTURE_STATS *> opts = modupgrade::switchOptions(s, player);
	STRUCTURE_STATS *mod = modupgrade::moduleFor(s, player);
	if (opts.empty() && mod == nullptr) { hideAll(); return; }
	// Liste nur bei Aenderung neu belegen (Bauwerk, Moeglichkeiten)
	uint32_t key = s->id * 2654435761u ^ static_cast<uint32_t>(opts.size()) * 97u ^ (mod != nullptr ? 0x55u : 0u) ^ static_cast<uint32_t>(s->capacity) * 131u;
	int n = 0;
	if (key != s_listKey || s_structId != s->id)
	{
		s_listKey = key;
		s_structId = s->id;
		const int po = s->pStructureType->powerToBuild;
		if (mod != nullptr && n < MAX_BTN)
		{
			Btn &b = s_btn[n++];
			b.stats = MODULE; b.cost = mod->powerToBuild; b.up = true;
			b.label = nameOf(mod);
			b.w->setTip("Modul anbauen - ohne Baufahrzeug, das Bauwerk baut es selbst an.");
		}
		for (STRUCTURE_STATS *st : opts)
		{
			if (n >= MAX_BTN) { break; }
			Btn &b = s_btn[n++];
			b.stats = static_cast<uint32_t>(st - asStructureStats);
			b.cost = modupgrade::switchCost(s->pStructureType, st, player);
			b.up = st->powerToBuild >= po;
			b.label = nameOf(st);
			b.w->setTip(b.up ? "Aufwerten: das Bauwerk baut sich selbst um (80 % des alten Preises werden angerechnet)."
			                 : "Abwerten: kostet den vollen Preis der einfacheren Stufe (kein Geld zurueck).");
		}
		for (int i = n; i < MAX_BTN; ++i) { s_btn[i].w->hide(); }
		s_count = n;
	}
	n = s_count;
	// Anordnung: Spalten zu je ROWS Knoepfen, mittig ueber der unteren Leiste
	const float sc = modui::uiScale();
	const int w = static_cast<int>(BTN_W * sc), h = static_cast<int>(BTN_H * sc), g = static_cast<int>(GAP * sc);
	const int cols = (n + ROWS - 1) / ROWS;
	const int rows = std::min(n, ROWS);
	const int totalW = cols * w + (cols - 1) * g;
	const int x0 = (static_cast<int>(screenWidth) - totalW) / 2;
	const int yBottom = static_cast<int>(screenHeight) - static_cast<int>(150 * sc);
	for (int i = 0; i < n; ++i)
	{
		const int c = i / ROWS, r = i % ROWS;
		s_btn[i].w->setGeometry(x0 + c * (w + g), yBottom - (rows - r) * (h + g), w, h);
		s_btn[i].w->show();
	}
}

void shutdown()
{
	if (s_screen)
	{
		widgRemoveOverlayScreen(s_screen);
	}
	for (Btn &b : s_btn) { b.w.reset(); b.stats = 0; }
	s_screen.reset();
	s_structId = 0;
	s_listKey = 0;
}
}
