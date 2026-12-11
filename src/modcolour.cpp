// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Spielerfarbe im Einzelspieler (siehe modcolour.h)

#include "modcolour.h"

#include "lib/framework/frame.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/modcamotable.h"
#include "lib/netplay/netplay.h"
#include "lib/widget/button.h"
#include "lib/widget/widget.h"

#include "component.h"
#include "game_world.h"
#include "multiplay.h"
#include "objmem.h"
#include "warzoneconfig.h"

#include <algorithm>
#include <vector>

namespace modcolour
{
namespace
{
constexpr int NUM_COLOURS = MOD_NUM_PLAYER_COLOURS;   // (18.11.) 16 = Wuestentarn

class Swatch : public W_BUTTON
{
public:
	int colour = 0;
	bool inGame = false;

	void display(int xOffset, int yOffset) override
	{
		const int x0 = xOffset + x(), y0 = yOffset + y();
		const int x1 = x0 + width(), y1 = y0 + height();
		const bool ok = allowed(colour, inGame);
		const bool chosen = current(inGame) == colour;
		const bool hover = (getState() & WBUT_HIGHLIGHT) != 0;
		// (4.12. "Farbbuttons schoener, mehr Sci-Fi"): Farbchip mit abgeschraegten Ecken, Glanzstreifen oben, Schatten unten,
		// gewaehlt = cyan leuchtender Rand mit Lichthof, Maus darueber = cyan Rand, gesperrt = dunkel und durchgestrichen
		const PIELIGHT plate = pal_RGBA(8, 16, 26, 255);
		const int cut = std::max(3, std::min(x1 - x0, y1 - y0) / 4);
		if (chosen)
		{
			pie_UniTransBoxFill(x0 - 3, y0 - 3, x1 + 3, y1 + 3, pal_RGBA(64, 220, 255, 70));
		}
		pie_BoxFill(x0, y0, x1, y1, plate);
		PIELIGHT c = pal_GetTeamColour(colour);
		if (!ok) { c.byte.r /= 3; c.byte.g /= 3; c.byte.b /= 3; }
		pie_BoxFill(x0 + 2, y0 + 2, x1 - 2, y1 - 2, c);
		if (modcamo::schemeOf(colour) >= 0)
		{
			// (05.12.) Tarnmuster: 8x8 Ausschnitt des Musters (wie im Shader modcamo.glsl, siehe modcamo::sampleIndex)
			const int scheme = modcamo::schemeOf(colour);
			const int w = std::max(1, x1 - x0 - 4), h = std::max(1, y1 - y0 - 4);
			const int n = 8;
			for (int j = 0; j < n; ++j)
			{
				for (int i = 0; i < n; ++i)
				{
					const int k = modcamo::sampleIndex(scheme, static_cast<float>(i) * 2.2f, static_cast<float>(n - j) * 2.2f);
					const uint8_t *pc = modcamo::SCHEMES[scheme].pal[k];
					PIELIGHT p = pal_RGBA(pc[0], pc[1], pc[2], 255);
					if (!ok) { p.byte.r /= 3; p.byte.g /= 3; p.byte.b /= 3; }
					pie_BoxFill(x0 + 2 + i * w / n, y0 + 2 + j * h / n, x0 + 2 + (i + 1) * w / n, y0 + 2 + (j + 1) * h / n, p);
				}
			}
		}
		if (colour == MOD_COLOUR_NONE)
		{
			// (04.12.) keine Spielerfarbe: blankes Metall (zwei Grautoene) mit einem diagonalen Strich - "ohne Farbe"
			const PIELIGHT m1 = ok ? pal_RGBA(150, 154, 160, 255) : pal_RGBA(50, 52, 54, 255);
			const PIELIGHT m2 = ok ? pal_RGBA(104, 108, 114, 255) : pal_RGBA(36, 38, 40, 255);
			pie_BoxFill(x0 + 2, y0 + 2, x1 - 2, y1 - 2, m1);
			pie_BoxFill(x0 + 2, (y0 + y1) / 2, x1 - 2, y1 - 2, m2);
			iV_Line(x0 + 3, y1 - 3, x1 - 3, y0 + 3, pal_RGBA(230, 70, 60, 255));
		}
		const int ih = y1 - y0 - 4;
		pie_UniTransBoxFill(x0 + 2, y0 + 2, x1 - 2, y0 + 2 + ih / 3, pal_RGBA(255, 255, 255, ok ? 60 : 20));   // Glanz
		pie_UniTransBoxFill(x0 + 2, y1 - 2 - ih / 4, x1 - 2, y1 - 2, pal_RGBA(0, 0, 0, 80));                  // Schatten
		for (int i = 0; i < cut; ++i)   // abgeschraegte Ecken oben links / unten rechts
		{
			pie_BoxFill(x0, y0 + i, x0 + cut - i, y0 + i + 1, plate);
			pie_BoxFill(x1 - cut + i, y1 - i - 1, x1, y1 - i, plate);
		}
		const PIELIGHT edge = chosen ? pal_RGBA(120, 240, 255, 255) : (hover && ok) ? pal_RGBA(70, 190, 230, 255) : pal_RGBA(50, 80, 100, 255);
		const std::vector<glm::ivec4> outline = {
			{ x0 + cut, y0, x1, y0 }, { x1, y0, x1, y1 - cut }, { x1, y1 - cut, x1 - cut, y1 },
			{ x1 - cut, y1, x0, y1 }, { x0, y1, x0, y0 + cut }, { x0, y0 + cut, x0 + cut, y0 } };
		iV_Lines(outline, edge);
		if (chosen)
		{
			const std::vector<glm::ivec4> inner = {
				{ x0 + cut, y0 + 1, x1 - 1, y0 + 1 }, { x1 - 1, y0 + 1, x1 - 1, y1 - cut }, { x1 - cut, y1 - 1, x0 + 1, y1 - 1 }, { x0 + 1, y1 - 1, x0 + 1, y0 + cut } };
			iV_Lines(inner, edge);
		}
		if (!ok)
		{
			iV_Line(x0 + 2, y1 - 2, x1 - 2, y0 + 2, pal_RGBA(120, 40, 40, 255));
		}
	}
};

/// (Wunsch 06.12. 13:50) kleiner Knopf am Ende der Farbfelder: wechselt zwischen Tarnmustern (Standard) und den klassischen WZ-Farben
class ModeToggle : public W_BUTTON
{
public:
	std::shared_ptr<bool> legacyShown;

	void display(int xOffset, int yOffset) override
	{
		const int x0 = xOffset + x(), y0 = yOffset + y();
		const int x1 = x0 + width(), y1 = y0 + height();
		const bool hover = (getState() & WBUT_HIGHLIGHT) != 0;
		pie_BoxFill(x0, y0, x1, y1, pal_RGBA(8, 16, 26, 255));
		const int ix0 = x0 + 3, iy0 = y0 + 3, w = std::max(2, x1 - x0 - 6), h = std::max(2, y1 - y0 - 6);
		if (legacyShown && *legacyShown)
		{
			// zeigt die Tarnmuster: kleines Woodland-Muster
			const int n = 4;
			for (int j = 0; j < n; ++j)
			{
				for (int i = 0; i < n; ++i)
				{
					const int k = modcamo::sampleIndex(0, static_cast<float>(i) * 3.f, static_cast<float>(n - j) * 3.f);
					const uint8_t *pc = modcamo::SCHEMES[0].pal[k];
					pie_BoxFill(ix0 + i * w / n, iy0 + j * h / n, ix0 + (i + 1) * w / n, iy0 + (j + 1) * h / n, pal_RGBA(pc[0], pc[1], pc[2], 255));
				}
			}
		}
		else
		{
			// zeigt die klassischen Farben: vier feste Farben
			static const PIELIGHT q[4] = { { 16, 112, 16, 255 }, { 255, 176, 53, 255 }, { 155, 15, 15, 255 }, { 39, 49, 185, 255 } };
			pie_BoxFill(ix0, iy0, ix0 + w / 2, iy0 + h / 2, q[0]);
			pie_BoxFill(ix0 + w / 2, iy0, ix0 + w, iy0 + h / 2, q[1]);
			pie_BoxFill(ix0, iy0 + h / 2, ix0 + w / 2, iy0 + h, q[2]);
			pie_BoxFill(ix0 + w / 2, iy0 + h / 2, ix0 + w, iy0 + h, q[3]);
		}
		iV_Box(x0, y0, x1, y1, hover ? pal_RGBA(70, 190, 230, 255) : pal_RGBA(50, 80, 100, 255));
	}
};

const char *colourName(int c)
{
	// Namen je FARBE (getPlayerColourName erwartet einen Spieler)
	static const char *names[MOD_NUM_PLAYER_COLOURS] = {
		// (05.12.) Tarnmuster (modcamotable.h), 17 = keine Spielerfarbe
		N_("Woodland"), N_("Desert tiger"), N_("Urban"), N_("Night"), N_("Rust"), N_("Navy"), N_("Flecktarn"), N_("Splinter"), N_("Chocolate chip"),
		N_("Tiger stripes"), N_("Snow"), N_("Sky grey"), N_("Digital woodland"), N_("Danish dots"), N_("Multi-terrain"), N_("Autumn"), N_("Desert camo"),
		N_("No colour"),
		// (06.12.) klassische WZ-Farben 18..32 (ohne Pink)
		N_("Green"), N_("Orange"), N_("Grey"), N_("Black"), N_("Red"), N_("Blue"), N_("Cyan"), N_("Yellow"), N_("Purple"), N_("White"),
		N_("Bright blue"), N_("Neon green"), N_("Infrared"), N_("Ultraviolet"), N_("Brown"),
		// (06.12.) Alien-Muster 33..36
		N_("Alien splinter"), N_("Teal camo"), N_("Alien hex"), N_("Teal digital"),
		// (11.12.) Tigerstreifen weiss/schwarz 37
		N_("Tiger stripes white") };
	return (c >= 0 && c < MOD_NUM_PLAYER_COLOURS) ? gettext(names[c]) : "";
}

bool hasObjects(unsigned p)
{
	if (p >= MAX_PLAYERS) { return false; }
	return !gameWorld.objects.droids[p].empty() || !gameWorld.objects.structures[p].empty();
}
} // namespace

bool allowed(int colour, bool inGame)
{
	if (colour < 0 || colour >= NUM_COLOURS) { return false; }
	if (!inGame)
	{
		return colour == 0 || colour >= 4;   // Kampagne: 1-3 tragen die Gegner
	}
	if (bMultiPlayer && NetPlay.bComms) { return false; }
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		if (p == selectedPlayer) { continue; }
		if (hasObjects(p) && getPlayerColour(p) == colour) { return false; }
	}
	if (!bMultiPlayer && colour >= 1 && colour <= 3) { return false; }
	return true;
}

int current(bool inGame)
{
	if (inGame && selectedPlayer < MAX_PLAYERS) { return getPlayerColour(selectedPlayer); }
	return war_GetSPcolor();
}

void apply(int colour, bool inGame)
{
	if (!allowed(colour, inGame)) { return; }
	if (!bMultiPlayer || !inGame)
	{
		war_SetSPcolor(colour);   // Einzelspieler: merken (gilt auch fuer die naechste Kampagne)
	}
	if (inGame && selectedPlayer < MAX_PLAYERS)
	{
		setPlayerColour(selectedPlayer, static_cast<UDWORD>(colour));
	}
}

int addSwatches(WIDGET *parent, int x, int y, int cols, int size, int gap, bool inGame, const std::function<void()> &afterPick)
{
	if (parent == nullptr) { return 0; }
	// (06.12.) zwei Saetze an denselben Plaetzen: Tarnmuster (Standard) und klassische Farben - der kleine Knopf am Ende wechselt
	struct Sets { std::vector<std::shared_ptr<Swatch>> camo, legacy; };
	auto sets = std::make_shared<Sets>();
	auto legacyShown = std::make_shared<bool>(modLegacyTeam(current(inGame)) >= 0);
	int shownCamo = 0, shownLegacy = 0;
	auto place = [&](const std::shared_ptr<WIDGET> &w, int idx) {
		const int col = idx % cols, row = idx / cols;
		w->setGeometry(x + col * (size + gap), y + row * (size + gap), size, size);
	};
	for (int c = 0; c < NUM_COLOURS; ++c)
	{
		if (!inGame && !allowed(c, false)) { continue; }
		const bool legacy = modLegacyTeam(c) >= 0;
		auto b = std::make_shared<Swatch>();
		parent->attach(b);
		b->colour = c;
		b->inGame = inGame;
		place(b, legacy ? shownLegacy++ : shownCamo++);
		b->setTip(colourName(c));
		b->addOnClickHandler([c, inGame, afterPick](W_BUTTON &) {
			apply(c, inGame);
			if (afterPick) { afterPick(); }
		});
		(legacy ? sets->legacy : sets->camo).push_back(b);
	}
	auto showSets = [sets, legacyShown]() {
		for (auto &b : sets->camo) { if (*legacyShown) { b->hide(); } else { b->show(); } }
		for (auto &b : sets->legacy) { if (*legacyShown) { b->show(); } else { b->hide(); } }
	};
	const int toggleIdx = std::max(shownCamo, shownLegacy);
	auto t = std::make_shared<ModeToggle>();
	parent->attach(t);
	t->legacyShown = legacyShown;
	place(t, toggleIdx);
	t->setTip(*legacyShown ? _("Camouflage patterns") : _("Classic colours"));
	t->addOnClickHandler([legacyShown, showSets](W_BUTTON &btn) {
		*legacyShown = !*legacyShown;
		showSets();
		btn.setTip(*legacyShown ? _("Camouflage patterns") : _("Classic colours"));
	});
	showSets();
	const int rows = (toggleIdx + 1 + cols - 1) / cols;
	return rows * size + (rows - 1) * gap;
}
const char *name(int colour)
{
	return colourName(colour);
}

void drawTile(int x0, int y0, int x1, int y1, int state)
{
	if (state == 2)
	{
		pie_UniTransBoxFill(x0 - 3, y0 - 3, x1 + 3, y1 + 3, pal_RGBA(64, 220, 255, 45));
	}
	pie_UniTransBoxFill(x0, y0, x1, y1, state == 2 ? pal_RGBA(20, 70, 100, 210) : pal_RGBA(6, 14, 24, 200));
	const PIELIGHT dim = state == 2 ? pal_RGBA(70, 170, 210, 255) : pal_RGBA(35, 60, 80, 255);
	iV_Box(x0, y0, x1, y1, dim);
	const PIELIGHT edge = state == 2 ? pal_RGBA(120, 240, 255, 255) : state == 1 ? pal_RGBA(80, 200, 240, 255) : pal_RGBA(55, 110, 140, 255);
	const int l = std::max(5, std::min(x1 - x0, y1 - y0) / 4);
	std::vector<glm::ivec4> br = {
		{ x0, y0, x0 + l, y0 }, { x0, y0, x0, y0 + l }, { x1, y0, x1 - l, y0 }, { x1, y0, x1, y0 + l },
		{ x0, y1, x0 + l, y1 }, { x0, y1, x0, y1 - l }, { x1, y1, x1 - l, y1 }, { x1, y1, x1, y1 - l } };
	if (state != 0)
	{
		const std::vector<glm::ivec4> thick = {
			{ x0 + 1, y0 + 1, x0 + l, y0 + 1 }, { x0 + 1, y0 + 1, x0 + 1, y0 + l }, { x1 - 1, y0 + 1, x1 - l, y0 + 1 }, { x1 - 1, y0 + 1, x1 - 1, y0 + l },
			{ x0 + 1, y1 - 1, x0 + l, y1 - 1 }, { x0 + 1, y1 - 1, x0 + 1, y1 - l }, { x1 - 1, y1 - 1, x1 - l, y1 - 1 }, { x1 - 1, y1 - 1, x1 - 1, y1 - l } };
		br.insert(br.end(), thick.begin(), thick.end());
	}
	iV_Lines(br, edge);
}
} // namespace modcolour
