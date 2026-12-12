// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * titleui/modskirmish.cpp - MOD (Wunsch 30.11. 22:44 "Das Layout ist gut. Aber bitte nimm den Fleet Designer im WZ-Stil als Designreferenz:
 * Buttons, Hintergruende, Gesamtgefuehl, inklusive der leuchtenden Elemente"; 01.12. 02:47 "jetzt wieder autonom alle Punkte abarbeiten").
 *
 * Gefechts-Menue nach dem abgenommenen Entwurf (Design-Canvas "Main.dc.html"): alles auf einen Blick, ein Klick pro Einstellung.
 *   Kopf:   Titel GEFECHT + Schnellwahl (Schnellstart, 1 gegen 1, 2 gegen 2, Jeder gegen jeden, Ich gegen alle)
 *   links:  Karte - Vorschau (mit Startplaetzen), "Karte waehlen" (Kartenliste), "Zufallskarte" (zufaellige passende Karte)
 *   Mitte:  Spieler - je Platz Farbe, Name, Fraktion (Klick wechselt), Team A-D, Staerke 1-4 (KI), Startplatz (Klick tauscht mit dem naechsten),
 *           KI entfernen; darunter "KI hinzufuegen" und "Teams ausgleichen"
 *   rechts: Regeln - Startbasis, Energie, Technik, Scavenger, Buendnisse, Zeitlimit; "Gebaeude- und Einheiten-Grenzen ..."
 *   Fuss:   Zurueck, Zusammenfassung, START
 * Farben und Leuchten wie der Flotten-Designer (titleui/modfleets.cpp): Tafel #121c31 -> #070c18, Eckwinkel #aaebff mit Lichthof, goldene
 * Ueberschriften #f0c050, Knoepfe #3d4062 -> #2e3256 (Rand #55588a), gewaehlt #4d4d79 (Rand #b8c4ff, Lichthof), eigene Zeile #234897.
 * Zustand und Spielstart ueber die bisherigen Wege (NetPlay.players, game, modskirmishapi in multiint.cpp).
 */

#include "lib/framework/frame.h"
#include "modskirmish.h"
#include "multiplayer.h"
#include "titleui.h"
#include "lib/framework/wzapp.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/ivis_opengl/screen.h"
#include "lib/ivis_opengl/textdraw.h"
#include "lib/netplay/netplay.h"
#include "lib/widget/button.h"
#include "lib/widget/form.h"
#include "lib/widget/widget.h"
#include "../ai.h"
#include "../component.h"
#include "../faction.h"
#include "../frend.h"
#include "../frontend.h"
#include "../hci.h"
#include "../levels.h"
#include "../multiint.h"
#include "../multiplay.h"
#include "../warzoneconfig.h"
#include "../modfleetstyle.h"
#include "../modunitlimit.h"
#include "../modbiome.h"
#include "../modlayer.h"   // MOD (03.12.): Planeten und Ebenen
#include "../challenge.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace
{
constexpr unsigned ID_ROOT = 4598000;
std::weak_ptr<WzMultiplayerOptionsTitleUI> s_ui;
bool s_built = false;
bool s_locked = false;
unsigned s_savedAt = 0;   // Echtzeit des letzten "Merken" (Bestaetigung)   // Herausforderung: Einstellungen fest vorgegeben, nur ansehen und starten

using namespace modfleet;

// ---------------------------------------------------------------- Bausteine
/// Knopf im Flotten-Stil: Verlauf, Rand, gewaehlt mit Lichthof; Text mittig
class Chip : public W_BUTTON
{
public:
	std::function<bool()> isOn;           // gewaehlt?
	PIELIGHT fg = pal_RGBA(200, 204, 240, 255);
	PIELIGHT fgOn = pal_RGBA(255, 255, 255, 255);
	bool big = false;                     // START-Knopf
	iV_fonts font = font_regular;
	void setLabel(const std::string &s) { label = s; fitted = -1; }
	void display(int xOffset, int yOffset) override
	{
		const int x0 = xOffset + x(), y0 = yOffset + y(), x1 = x0 + width(), y1 = y0 + height();
		const bool on = isOn && isOn();
		const bool hover = isMouseOverWidget();
		const bool dis = (getState() & WBUT_DISABLE) != 0;
		if (big)
		{
			gradientBox(x0, y0, x1, y1, pal_RGBA(77, 90, 150, 255), pal_RGBA(38, 48, 106, 255), 10);
			glowFrame(x0, y0, x1, y1, COL_ACCENT, 7, 0.55f + 0.35f * pulse(2600) + (hover ? 0.3f : 0.f));
		}
		else if (on)
		{
			fillBox(x0, y0, x1, y1, pal_RGBA(77, 77, 121, 255));
			glowFrame(x0, y0, x1, y1, pal_RGBA(184, 196, 255, 255), 3, 0.65f);
		}
		else
		{
			gradientBox(x0, y0, x1, y1, hover ? pal_RGBA(75, 79, 120, 255) : pal_RGBA(61, 64, 98, 255), hover ? pal_RGBA(55, 60, 100, 255) : pal_RGBA(46, 50, 86, 255), 6);
			iV_Box(x0, y0, x1, y1, hover ? pal_RGBA(120, 126, 190, 255) : pal_RGBA(85, 88, 138, 255));
		}
		if (fitted != width() && !label.empty())   // Text einpassen: Schrift wie gewuenscht, sonst klein, sonst gekuerzt
		{
			fitted = width();
			text.setText(WzString::fromUtf8(label), font);
			if (text.width() > width() - 6 && font != font_small) { text.setText(WzString::fromUtf8(label), font_small); }
			std::string t = label;
			while (text.width() > width() - 4 && t.size() > 2)
			{
				// (12.12.) ein ganzes UTF-8-Zeichen entfernen: Folgebytes, dann das Startbyte (vorher blieb vom "ü" das Startbyte stehen)
				while (!t.empty() && (static_cast<unsigned char>(t.back()) & 0xC0) == 0x80) { t.pop_back(); }
				if (!t.empty()) { t.pop_back(); }
				text.setText(WzString::fromUtf8(t + "."), font_small);
			}
		}
		PIELIGHT c = big ? COL_TITLE : (on ? fgOn : fg);
		if (dis) { c = pal_RGBA(110, 114, 140, 255); }
		drawText(text, x0, y0, width(), height(), c, true);
	}
private:
	std::string label;
	WzText text;
	int fitted = -1;
};

/// fester Text (Ueberschrift, Name, Hinweis)
class Txt : public WIDGET
{
public:
	Txt(const std::string &s, iV_fonts f, PIELIGHT c, bool centre = false) : col(c), centre(centre) { text.setText(WzString::fromUtf8(s), f); setTransparentToClicks(true); }
	void set(const std::string &s, iV_fonts f) { text.setText(WzString::fromUtf8(s), f); }
	void display(int xOffset, int yOffset) override { drawText(text, xOffset + x(), yOffset + y(), width(), height(), col, centre); }
	PIELIGHT col;
private:
	bool centre;
	WzText text;
};

/// Farbpunkt eines Spielers (mit Lichthof)
class Dot : public WIDGET
{
public:
	explicit Dot(int p) : player(p) { setTransparentToClicks(true); }
	void display(int xOffset, int yOffset) override
	{
		const int cx = xOffset + x() + width() / 2, cy = yOffset + y() + height() / 2;
		PIELIGHT c = pal_GetTeamColour(getPlayerColour(static_cast<UDWORD>(player)));
		for (int g = 4; g >= 1; --g) { PIELIGHT h = c; h.byte.a = static_cast<uint8_t>(40 * (5 - g)); fillBox(cx - 6 - g, cy - 6 - g, cx + 6 + g, cy + 6 + g, h); }
		c.byte.a = 255; fillBox(cx - 6, cy - 6, cx + 6, cy + 6, c);
	}
	int player;
};

/// Spielerzeile: eigene Zeile hell (#234897 -> #193464, Akzentstreifen #8ce6ff), sonst durchscheinend dunkel
class RowBg : public WIDGET
{
public:
	explicit RowBg(bool mine) : mine(mine) { setTransparentToClicks(true); }
	void display(int xOffset, int yOffset) override
	{
		const int x0 = xOffset + x(), y0 = yOffset + y(), x1 = x0 + width(), y1 = y0 + height();
		if (mine)
		{
			for (int i = 0; i < 8; ++i)   // waagerechter Verlauf
			{
				const float t = (i + 0.5f) / 8.f;
				fillBox(x0 + (x1 - x0) * i / 8, y0, x0 + (x1 - x0) * (i + 1) / 8, y1,
				        pal_RGBA(static_cast<uint8_t>(35 - 10 * t), static_cast<uint8_t>(72 - 20 * t), static_cast<uint8_t>(151 - 51 * t), 235));
			}
			fillBox(x0, y0, x0 + 3, y1, pal_RGBA(140, 230, 255, 255));
		}
		else
		{
			fillBox(x0, y0, x1, y1, pal_RGBA(20, 30, 58, 140));
			fillBox(x0, y0, x0 + 3, y1, pal_RGBA(34, 50, 79, 255));
		}
	}
private:
	bool mine;
};

/// Startplatz-Kreis (Klick tauscht mit dem naechsten Platz)
class PosButton : public W_BUTTON
{
public:
	int player = 0;
	void display(int xOffset, int yOffset) override
	{
		const int x0 = xOffset + x(), y0 = yOffset + y(), x1 = x0 + width(), y1 = y0 + height();
		PIELIGHT c = pal_GetTeamColour(getPlayerColour(static_cast<UDWORD>(player))); c.byte.a = 255;
		if (isMouseOverWidget()) { fillBox(x0, y0, x1, y1, pal_RGBA(60, 80, 130, 200)); }
		iV_Box(x0, y0, x1, y1, c);
		iV_Box(x0 + 1, y0 + 1, x1 - 1, y1 - 1, c);
		const int pos = NetPlay.players[player].position + 1;
		if (pos != shown) { shown = pos; text.setText(WzString::number(pos), font_regular_bold); }
		drawText(text, x0, y0, width(), height(), pal_RGBA(230, 232, 255, 255), true);
	}
private:
	WzText text;
	int shown = -999;
};

/// Tafel: Verlauf, leuchtender Rahmen, Eckwinkel, Trennlinien; die Kartenbox bleibt frei (dort liegt die Kartenvorschau der Engine)
class Panel : public W_FORM
{
public:
	int mapX = 0, mapY = 0, mapW = 0, mapH = 0;   // Kartenbox (relativ zur Tafel)
	int colA = 0, colB = 0;                         // Spaltentrenner (x)
	int headY = 0, footY = 0;                       // Linie unter dem Kopf / ueber dem Fuss
	void display(int xOffset, int yOffset) override
	{
		const int x0 = xOffset + x(), y0 = yOffset + y(), x1 = x0 + width(), y1 = y0 + height();
		const PIELIGHT top = pal_RGBA(18, 28, 49, 250), bottom = pal_RGBA(8, 11, 21, 252);
		// Verlauf ueberall ausser in der Kartenbox (dort scheint die Vorschau durch)
		const int mx0 = x0 + mapX, my0 = y0 + mapY, mx1 = mx0 + mapW, my1 = my0 + mapH;
		auto band = [&](int ya, int yb, int xa, int xb) {
			const int steps = 16;
			for (int i = 0; i < steps; ++i)
			{
				const int sa = y0 + (y1 - y0) * i / steps, sb = y0 + (y1 - y0) * (i + 1) / steps;
				const int a = std::max(sa, ya), b = std::min(sb, yb);
				if (b <= a) { continue; }
				const float t = (static_cast<float>(i) + 0.5f) / steps;
				PIELIGHT c;
				c.byte.r = static_cast<uint8_t>(top.byte.r + (bottom.byte.r - top.byte.r) * t);
				c.byte.g = static_cast<uint8_t>(top.byte.g + (bottom.byte.g - top.byte.g) * t);
				c.byte.b = static_cast<uint8_t>(top.byte.b + (bottom.byte.b - top.byte.b) * t);
				c.byte.a = static_cast<uint8_t>(top.byte.a + (bottom.byte.a - top.byte.a) * t);
				fillBox(xa, a, xb, b, c);
			}
		};
		band(y0, my0, x0, x1);
		band(my1, y1, x0, x1);
		band(my0, my1, x0, mx0);
		band(my0, my1, mx1, x1);
		glowFrame(x0, y0, x1, y1, pal_RGBA(90, 190, 255, 255), 6, 0.45f + 0.25f * pulse(4200));
		for (int cx : {x0, x1})
		{
			for (int cy : {y0, y1})
			{
				const int dx = cx == x0 ? 1 : -1, dy = cy == y0 ? 1 : -1;
				fillBox(std::min(cx, cx + dx * 32), std::min(cy, cy + dy * 4), std::max(cx, cx + dx * 32), std::max(cy, cy + dy * 4), COL_ACCENT);
				fillBox(std::min(cx, cx + dx * 4), std::min(cy, cy + dy * 32), std::max(cx, cx + dx * 4), std::max(cy, cy + dy * 32), COL_ACCENT);
			}
		}
		gradientBox(x0 + 16, y0 + headY, x1 - 16, y0 + headY + 2, pal_RGBA(120, 220, 255, 230), pal_RGBA(54, 98, 142, 160), 2);
		gradientBox(x0 + 16, y0 + footY, x1 - 16, y0 + footY + 2, pal_RGBA(54, 98, 142, 200), pal_RGBA(120, 220, 255, 200), 2);
		for (int cx : {colA, colB}) { fillBox(x0 + cx, y0 + headY + 10, x0 + cx + 2, y0 + footY - 10, pal_RGBA(49, 90, 132, 255)); }
		// Kartenbox: Rahmen (die Vorschau selbst zeichnet die Engine darunter, ins hier gemeldete Rechteck)
		iV_Box(mx0 - 1, my0 - 1, mx1 + 1, my1 + 1, pal_RGBA(63, 143, 196, 255));
		screen_setMapPreviewRect(mx0, my0, mapW, mapH);
	}
};

struct Layout
{
	int PW = 1240, PH = 700;
	int colA = 430, colB = 920;    // Trenner Karte|Spieler, Spieler|Regeln
	int headH = 66, footH = 58;
	float k = 1.f;                 // Verdichtung bei kleinen Fenstern
};
Layout s_lay;

Layout computeLayout()
{
	Layout L;
	const int bw = static_cast<int>(pie_GetVideoBufferWidth()), bh = static_cast<int>(pie_GetVideoBufferHeight());
	L.PW = std::clamp(bw - 24, 620, 1240);
	L.PH = std::clamp(bh - 20, 460, 700);
	L.k = std::min(1.f, static_cast<float>(L.PW) / 1240.f);
	// Spieler-Spalte braucht die meiste Breite: Karte ~30 %, Regeln ~24 %
	L.colA = std::max(240, static_cast<int>(L.PW * 0.27f));
	L.colB = L.PW - std::max(214, static_cast<int>(L.PW * 0.215f));
	L.headH = L.PH < 600 ? 58 : 66;
	L.footH = L.PH < 600 ? 50 : 58;
	return L;
}

std::shared_ptr<Panel> s_panel;
std::vector<std::shared_ptr<Txt>> s_dynText;   // Texte, die refresh() neu setzt
std::shared_ptr<Txt> s_mapCaption, s_summary, s_mapInfo;

std::shared_ptr<Chip> addChip(WIDGET *parent, int x, int y, int w, int h, const std::string &label, std::function<void()> onClick, std::function<bool()> isOn = {}, const char *tip = nullptr)
{
	auto c = std::make_shared<Chip>();
	parent->attach(c);
	c->setGeometry(x, y, w, h);
	c->setLabel(label);
	c->isOn = std::move(isOn);
	if (tip != nullptr) { c->setTip(tip); }
	if (s_locked) { c->setState(WBUT_DISABLE); }
	auto cb = std::move(onClick);
	c->addOnClickHandler([cb](W_BUTTON &) { widgScheduleTask([cb] { if (cb) { cb(); } modskirmishui::refresh(); }); });
	return c;
}

std::shared_ptr<Txt> addText(WIDGET *parent, int x, int y, int w, int h, const std::string &s, iV_fonts f, PIELIGHT c, bool centre = false)
{
	auto t = std::make_shared<Txt>(s, f, c, centre);
	parent->attach(t);
	t->setGeometry(x, y, w, h);
	return t;
}

// ---------------------------------------------------------------- Zustand
bool isAiSlot(unsigned p) { return p < MAX_PLAYERS && NetPlay.players[p].ai >= 0 && !isHumanPlayer(static_cast<int>(p)); }
bool isOpenOrClosed(unsigned p) { return p < MAX_PLAYERS && !isHumanPlayer(static_cast<int>(p)) && NetPlay.players[p].ai < 0; }

std::string slotName(unsigned p)
{
	if (isHumanPlayer(static_cast<int>(p))) { return p == selectedPlayer ? std::string("Du") : NetPlay.players[p].name; }
	if (isAiSlot(p)) { return getAIName(static_cast<int>(p)); }
	return "– frei –";
}

/// Fraktion als Kuerzel (voller Name im Tooltip): mehrere Woerter -> Anfangsbuchstaben, lange Namen gekuerzt
std::string factionShort(FactionID f)
{
	const std::string full = to_localized_string(f);
	if (full.find(' ') != std::string::npos)
	{
		std::string r;
		bool start = true;
		for (char c : full) { if (start && c != ' ') { r += c; } start = (c == ' '); }
		return r;
	}
	return full.size() > 6 ? full.substr(0, 4) + "." : full;
}

int difficultyLevel(unsigned p)   // 0..3 = Leicht, Mittel, Schwer, Brutal
{
	switch (NetPlay.players[p].difficulty)
	{
	case AIDifficulty::SUPEREASY: case AIDifficulty::EASY: return 0;
	case AIDifficulty::MEDIUM: return 1;
	case AIDifficulty::HARD: return 2;
	case AIDifficulty::INSANE: return 3;
	default: return 1;
	}
}

const char *tilesetName()
{
	switch (modskirmishapi::tileset())
	{
	case 0: return modbiome::biomeName(modbiome::chosen());
	case 1: return "Stadt";
	case 2: return "Gebirge";
	default: return "";
	}
}

/// alle Plaetze der Karte mit KI fuellen bzw. schliessen; teamOf(Platz) bestimmt das Team
void applyPreset(int kind)
{
	const unsigned me = selectedPlayer;
	const int ai = modskirmishapi::defaultAI();
	const unsigned n = game.maxPlayers;
	auto setTeam = [](unsigned p, int t) { modskirmishapi::setTeam(p, static_cast<unsigned>(t)); };
	setTeam(me, 0);
	int others = 0;
	for (unsigned p = 0; p < n; ++p)
	{
		if (p == me || isHumanPlayer(static_cast<int>(p))) { continue; }
		bool use = false; int team = 1; int lvl = 1;
		switch (kind)
		{
		case 0: use = others < 1; team = 1; lvl = 1; break;                        // Schnellstart: ein Gegner, Mittel
		case 1: use = others < 1; team = 1; lvl = 2; break;                        // 1 gegen 1: ein Gegner, Schwer
		case 2: use = others < 3; team = (others == 0) ? 0 : 1; lvl = 1; break;    // 2 gegen 2: ein Verbuendeter, zwei Gegner
		case 3: use = true; team = std::min(others + 1, 3); lvl = 1; break;        // Jeder gegen jeden
		case 4: use = true; team = 1; lvl = 1; break;                              // Ich gegen alle
		}
		if (use)
		{
			modskirmishapi::setAI(p, ai);
			modskirmishapi::setDifficulty(p, lvl);
			setTeam(p, team);
			++others;
		}
		else
		{
			modskirmishapi::setAI(p, AI_CLOSED);
		}
	}
	modskirmishapi::setAlliance(kind == 3 ? NO_ALLIANCES : ALLIANCES_TEAMS);
}

void balanceTeams()
{
	int t = 0;
	for (unsigned p = 0; p < game.maxPlayers; ++p)
	{
		if (isHumanPlayer(static_cast<int>(p)) || isAiSlot(p)) { modskirmishapi::setTeam(p, static_cast<unsigned>(t)); t = 1 - t; }
	}
	modskirmishapi::setAlliance(ALLIANCES_TEAMS);
}

void addAI()
{
	for (unsigned p = 0; p < game.maxPlayers; ++p)
	{
		if (isOpenOrClosed(p))
		{
			modskirmishapi::setAI(p, modskirmishapi::defaultAI());
			modskirmishapi::setDifficulty(p, 1);
			return;
		}
	}
}

void cycleFaction(unsigned p)
{
	const auto enabled = getEnabledFactions();
	std::vector<FactionID> list(enabled.begin(), enabled.end());
	std::sort(list.begin(), list.end());
	if (list.empty()) { return; }
	auto it = std::find(list.begin(), list.end(), NetPlay.players[p].faction);
	const size_t i = (it == list.end()) ? 0 : static_cast<size_t>((it - list.begin() + 1) % static_cast<long>(list.size()));
	changeFaction(p, list[i], selectedPlayer);
}

void nextPosition(unsigned p)
{
	if (game.maxPlayers == 0) { return; }
	modskirmishapi::setPosition(p, static_cast<unsigned>((NetPlay.players[p].position + 1) % game.maxPlayers));
}

std::string summaryText()
{
	int ais = 0, humans = 0;
	for (unsigned p = 0; p < game.maxPlayers; ++p) { if (isAiSlot(p)) { ++ais; } else if (isHumanPlayer(static_cast<int>(p))) { ++humans; } }
	return astringf("%s · %d Spieler (%d KI) · %s", game.map, ais + humans, ais, tilesetName());
}

// ---------------------------------------------------------------- Aufbau
void buildAll()
{
	auto ui = s_ui.lock();
	if (!ui) { return; }
	widgDelete(psWScreen, ID_ROOT);
	s_dynText.clear();
	s_lay = computeLayout();
	s_locked = modskirmishapi::challenge();
	const Layout &L = s_lay;
	auto panel = std::make_shared<Panel>();
	psWScreen->psForm->attach(panel);
	panel->id = ID_ROOT;
	panel->setCalcLayout(LAMBDA_CALCLAYOUT_SIMPLE({
		const Layout l = computeLayout();
		psWidget->setGeometry((static_cast<int>(pie_GetVideoBufferWidth()) - l.PW) / 2, (static_cast<int>(pie_GetVideoBufferHeight()) - l.PH) / 2, l.PW, l.PH);
	}));
	s_panel = panel;
	WIDGET *f = panel.get();
	const int PW = L.PW, PH = L.PH;
	panel->headY = L.headH; panel->footY = PH - L.footH; panel->colA = L.colA; panel->colB = L.colB;
	const bool narrow = L.k < 0.8f;
	const iV_fonts fSmall = narrow ? font_small : font_regular;

	// ---- Kopf
	addText(f, 22, 8, 400, 32, s_locked ? "HERAUSFORDERUNG" : "GEFECHT", font_large, COL_TITLE);
	{
		const char *cname = currentChallengeName();
		addText(f, 22, 40, PW - 44, 18, s_locked ? std::string(cname ? cname : "") + " – Einstellungen sind fest vorgegeben" : std::string("Alles auf einen Blick – ein Klick pro Einstellung"), fSmall, COL_SUB);
	}
	if (!s_locked)
	{
		const char *names[] = {"Schnellstart", "1 gegen 1", "2 gegen 2", "Jeder gegen jeden", "Ich gegen alle"};
		const int gap = 6;
		const bool label = PW >= 1000;
		const int area = PW - 22 - (label ? 420 : 300);
		const int bw = std::min(132, (area - 4 * gap) / 5);
		int x = PW - 22 - 5 * bw - 4 * gap;
		if (label) { addText(f, x - 110, 18, 104, 30, "Schnellwahl", font_regular_bold, COL_GOLD); }
		for (int i = 0; i < 5; ++i)
		{
			addChip(f, x, 18, bw, 32, names[i], [i] { applyPreset(i); })->font = font_small;
			x += bw + gap;
		}
	}

	// ---- links: Karte
	const int top = L.headH + 12;
	const int ax = 22, aw = L.colA - 22 - 16;
	addText(f, ax, top, 120, 26, "Karte", font_medium_bold, COL_GOLD);
	std::weak_ptr<WzMultiplayerOptionsTitleUI> wui = ui;
	const bool mapBtnsOwnRow = aw < 440;   // (04.12.) drei Knoepfe: Karte waehlen / Zufallskarte / Neue Welt (Generator)
	const int mbw = mapBtnsOwnRow ? (aw - 12) / 3 : 104;
	const int mby = mapBtnsOwnRow ? top + 30 : top;
	const int mbx = mapBtnsOwnRow ? ax : ax + aw - 3 * mbw - 12;
	if (!s_locked)
	{
		addChip(f, mbx, mby, mbw, 28, "Karte wählen", [wui] { if (auto u = wui.lock()) { u->openMapChooser(); } })->font = font_small;
		addChip(f, mbx + mbw + 6, mby, mbw, 28, "Zufallskarte", [] { modskirmishapi::randomMap(); }, {}, "Wählt eine zufällige vorhandene Karte mit derselben Spielerzahl")->font = font_small;
		addChip(f, mbx + 2 * (mbw + 6), mby, mbw, 28, "Neue Welt", [] { modskirmishapi::generatedMap(); }, {},
		        "Zufallskarten-Generator: bei jedem Spielstart entsteht eine neue Landschaft (Arizona oder Rockies, nochmal klicken wechselt)")->font = font_small;
	}
	int mapTop = (mapBtnsOwnRow ? mby + 36 : top + 36);
	panel->mapX = ax; panel->mapY = mapTop; panel->mapW = aw; panel->mapH = std::clamp(PH - L.footH - mapTop - 76 - (s_locked ? 0 : 36), 110, static_cast<int>(aw * 0.80f));
	s_mapCaption = addText(f, ax + 6, panel->mapY + panel->mapH + 6, aw - 12, 20, "", font_regular_bold, COL_TITLE);
	s_mapInfo = addText(f, ax + 6, panel->mapY + panel->mapH + 28, aw - 12, 18, "", fSmall, COL_SUB);
	addText(f, ax + 6, panel->mapY + panel->mapH + 48, aw - 12, 20, "Zahlen = Startplätze", font_small, COL_SUB);
	// (03.12.) "Bau-Grenzen" unter der Karte (vorher unten in der Regel-Spalte - die lief darunter)
	if (!s_locked) addChip(f, ax, PH - L.footH - 36, aw, 28, "Bau-Grenzen …", [wui] { if (auto u = wui.lock()) { modskirmishui::shutdown(); changeTitleUI(std::make_shared<WzMultiLimitTitleUI>(u)); } })->font = font_small;

	// ---- Mitte: Spieler (Breiten aus der Spaltenbreite: Name bekommt den Rest)
	const int bx = L.colA + 16, bwid = L.colB - 16 - bx;
	addText(f, bx, top, 120, 26, "Spieler", font_medium_bold, COL_GOLD);
	addText(f, bx + 112, top + 2, bwid - 112, 24, "Team A–D · Stärke 1–4 · Start", font_small, COL_SUB);
	const int nSlots = std::min<int>(game.maxPlayers, MAX_PLAYERS);
	const int listTop = top + 32;
	const int listBottom = PH - L.footH - 96;   // Platz fuer die zwei Knoepfe und den Hinweis
	const int rowH = std::clamp((listBottom - listTop) / std::max(1, nSlots), 24, 36);
	const int chipH = rowH - 8;
	const int chipW = std::clamp(bwid / 24, 17, 26);
	const int facW = std::clamp(bwid / 9, 40, 80);
	const int posW = 26, xW = 22;
	// rechts verankert: [Fraktion] [A B C D] [1 2 3 4] [Start] [x]; der Name bekommt den Rest
	const int xRight = bx + bwid - 6;
	const int xX = xRight - xW;
	const int xPos = xX - 4 - posW;
	const int xLvl = xPos - 8 - 4 * (chipW + 2) + 2;
	const int xTeam = xLvl - 8 - 4 * (chipW + 2) + 2;
	const int xFac = xTeam - 8 - facW;
	int y = listTop;
	for (int pi = 0; pi < nSlots; ++pi)
	{
		const unsigned p = static_cast<unsigned>(pi);
		const bool human = isHumanPlayer(pi);
		const bool aiSlot = isAiSlot(p);
		const bool mine = p == selectedPlayer;
		auto rowBg = std::make_shared<RowBg>(mine);
		f->attach(rowBg);
		rowBg->setGeometry(bx, y, bwid, rowH - 3);
		auto dot = std::make_shared<Dot>(pi);
		f->attach(dot);
		dot->setGeometry(bx + 8, y + (rowH - 3 - 16) / 2, 16, 16);
		const int nameX = bx + 28;
		const int cy = y + (rowH - 3 - chipH) / 2;
		if (human || aiSlot)
		{
			addText(f, nameX, y, std::max(30, xFac - 6 - nameX), rowH - 3, slotName(p), font_small, mine ? pal_RGBA(255, 255, 255, 255) : pal_RGBA(230, 232, 255, 255));
			{
				auto fc = addChip(f, xFac, cy, facW, chipH, factionShort(NetPlay.players[p].faction), [p] { cycleFaction(p); });
				fc->font = font_small;
				fc->setTip(std::string(to_localized_string(NetPlay.players[p].faction)) + " – Klick: nächste Fraktion");
			}
			for (int t = 0; t < 4; ++t)
			{
				const char lab[2] = {static_cast<char>('A' + t), 0};
				addChip(f, xTeam + t * (chipW + 2), cy, chipW, chipH, lab, [p, t] { modskirmishapi::setTeam(p, static_cast<unsigned>(t)); }, [p, t] { return NetPlay.players[p].team == t; })->font = font_small;
			}
			if (aiSlot)
			{
				const char *tips[] = {"Leicht", "Mittel", "Schwer", "Brutal"};
				for (int lv = 0; lv < 4; ++lv)
				{
					const char lab[2] = {static_cast<char>('1' + lv), 0};
					addChip(f, xLvl + lv * (chipW + 2), cy, chipW, chipH, lab, [p, lv] { modskirmishapi::setDifficulty(p, lv); }, [p, lv] { return difficultyLevel(p) == lv; }, tips[lv])->font = font_small;
				}
			}
			auto pos = std::make_shared<PosButton>();
			f->attach(pos);
			pos->player = pi;
			pos->setGeometry(xPos, cy, posW, chipH);
			if (!s_locked)
			{
				pos->setTip("Startplatz – Klick tauscht mit dem nächsten");
				pos->addOnClickHandler([p](W_BUTTON &) { widgScheduleTask([p] { nextPosition(p); modskirmishapi::touch(); modskirmishui::refresh(); }); });
			}
			if (aiSlot && !s_locked)
			{
				addChip(f, xX, cy, xW, chipH, "x", [p] { modskirmishapi::setAI(p, AI_CLOSED); }, {}, "Diese KI entfernen")->font = font_small;
			}
		}
		else
		{
			addText(f, nameX, y, std::max(30, xFac - 6 - nameX), rowH - 3, slotName(p), font_small, pal_RGBA(120, 126, 160, 255));
			if (!s_locked) addChip(f, xFac, cy, xRight - xFac, chipH, "+ KI", [p] { modskirmishapi::setAI(p, modskirmishapi::defaultAI()); modskirmishapi::setDifficulty(p, 1); })->font = font_small;
		}
		y += rowH;
	}
	y += 8;
	if (!s_locked)
	{
		const int bbw = std::min(170, (bwid - 10) / 2);
		addChip(f, bx, y, bbw, 32, "KI hinzufügen", [] { addAI(); });
		addChip(f, bx + bbw + 10, y, bbw, 32, "Teams ausgleichen", [] { balanceTeams(); });
	}
	addText(f, bx, PH - L.footH - 48, bwid, 18, "Stärke: 1 Leicht · 2 Mittel · 3 Schwer · 4 Brutal", font_small, COL_SUB);
	addText(f, bx, PH - L.footH - 30, bwid, 18, s_locked ? "Die Herausforderung legt Gegner und Plätze fest" : "Startnummer anklicken = Platz tauschen", font_small, COL_SUB);

	// ---- rechts: Regeln (Hoehen aus dem verfuegbaren Platz)
	const int cx = L.colB + 16, cw = PW - 22 - cx;
	addText(f, cx, top, 120, 26, "Regeln", font_medium_bold, COL_GOLD);
	// on: gesetzt = jede Schaltflaeche schaltet einzeln an/aus (set schaltet um), sonst genau eine Wahl je Zeile
	struct Opt { const char *label; std::vector<std::pair<const char *, int>> opts; std::function<int()> get; std::function<void(int)> set; std::function<bool(int)> on = nullptr; };
	std::vector<Opt> rules = {
		{"Startbasis", {{"Keine", CAMP_CLEAN}, {"Basis", CAMP_BASE}, {"Ausgebaut", CAMP_WALLS}}, [] { return static_cast<int>(game.base); }, [](int v) { modskirmishapi::setBase(v); }},
		{"Energie", {{"Wenig", LEV_LOW}, {"Mittel", LEV_MED}, {"Viel", LEV_HI}}, [] { return static_cast<int>(game.power); }, [](int v) { modskirmishapi::setPower(v); }},
		{"Technik", {{"T1", TECH_1}, {"T2", TECH_2}, {"T3", TECH_3}, {"T4", TECH_4}}, [] { return static_cast<int>(game.techLevel); }, [](int v) { modskirmishapi::setTech(v); }},
		{"Scavenger", {{"Aus", NO_SCAVENGERS}, {"Normal", SCAVENGERS}, {"Ultimativ", ULTIMATE_SCAVENGERS}}, [] { return static_cast<int>(game.scavengers); }, [](int v) { modskirmishapi::setScavengers(v); }},
		{"Bündnisse", {{"Keine", NO_ALLIANCES}, {"Erlaubt", ALLIANCES}, {"Fest", ALLIANCES_TEAMS}}, [] { return static_cast<int>(game.alliance); }, [](int v) { modskirmishapi::setAlliance(v); }},
		{"Zeitlimit (min)", {{"Aus", 0}, {"30", 30}, {"60", 60}, {"90", 90}}, [] { return static_cast<int>(game.gameTimeLimitMinutes); }, [](int v) { modskirmishapi::setTimeLimit(v); }},
		// (04.12., Punkt 22) SupCom-Dimensionen: 500 je Spieler wie Supreme Commander (Standard); 150 = WZ-Original
		{"Einheiten je Spieler", {{"150", 150}, {"300", 300}, {"500", 500}}, [] { return modunitlimit::chosen(); }, [](int v) { modunitlimit::choose(v); modskirmishapi::touch(); }},
	};
	// (01.12.) Gelaende-Variante der Wuestenkarten
	if (modskirmishapi::tileset() == 0)
	{
		// (12.12.) Biome aus CC0-Fotoscans: zwei Reihen, damit die Namen lesbar bleiben
		rules.push_back({"Gelände", {{"Wüste", 0}, {"Grün", 1}, {"Mayday", 2}, {"Dünen", 3}, {"Strand", 4}},
			[] { return static_cast<int>(modbiome::chosen()); }, [](int v) { modbiome::choose(modbiome::fromInt(v)); }});
		rules.push_back({"Gelände (Welten)", {{"Wald", 5}, {"Gebirge", 6}, {"Eis", 7}},
			[] { return static_cast<int>(modbiome::chosen()); }, [](int v) { modbiome::choose(modbiome::fromInt(v)); }});
		// (Nutzer 12.12. 17:09 "A und B - beide behalten"): gedaempft und kraeftig
		rules.push_back({"Gelände (SupCom)", {{"Grün sanft", 8}, {"Grün kräftig", 10}, {"Rot tief", 9}, {"Rot kräftig", 11}},
			[] { return static_cast<int>(modbiome::chosen()); }, [](int v) { modbiome::choose(modbiome::fromInt(v)); }});
	}
	// (Nutzer 03.12. "Ebenen in der Mapauswahl einfach hinzuschalten oder abziehen ... Mehrere Planeten eines Sonnensystems"): Welt-Aufbau.
	// Jeder Planet hat dieselben Ebenen; die Heimatkarte ist Planet 1, die weiteren Planeten entstehen aus ihr (eigene Landschaft, Rohstoffe).
	rules.push_back({"Planeten", {{"1", 1}, {"2", 2}, {"3", 3}, {"4", 4}}, [] { return modlayer::chosenConfig().planets; },
		[](int v) { modlayer::WorldConfig c = modlayer::chosenConfig(); c.planets = v; modlayer::chooseConfig(c); }});
	// (03.12.) die drei Zusatz-Ebenen in einer Zeile, jede einzeln an/aus (vorher drei Zeilen - die Spalte lief unter "Bau-Grenzen")
	auto layerFlag = [](modlayer::WorldConfig &c, int v) -> bool & { return v == 0 ? c.underground : (v == 1 ? c.orbit : c.highOrbit); };
	rules.push_back({"Ebenen (je Planet)", {{"Untergrund", 0}, {"Orbit", 1}, {"Hochorbit", 2}}, [] { return 0; },
		[layerFlag](int v) { modlayer::WorldConfig c = modlayer::chosenConfig(); bool &b = layerFlag(c, v); b = !b; modlayer::chooseConfig(c); },
		[layerFlag](int v) { modlayer::WorldConfig c = modlayer::chosenConfig(); return layerFlag(c, v); }});
	// (Nutzer 11.12. 03:54 "Space battles koennen im komplett leeren Raum stattfinden mit der Erde ... die sich unter ihnen dreht")
	rules.push_back({"Hochorbit", {{"Asteroiden", 0}, {"Leerer Raum", 1}}, [] { return modlayer::chosenConfig().emptySpace ? 1 : 0; },
		[](int v) { modlayer::WorldConfig c = modlayer::chosenConfig(); c.emptySpace = (v == 1); if (c.emptySpace) { c.highOrbit = true; } modlayer::chooseConfig(c); }});
	const int rulesTop = top + 30, rulesBottom = PH - L.footH - 6;   // (03.12.) "Bau-Grenzen" sitzt jetzt unter der Karte - mehr Platz fuer die Regeln
	const int groupH = std::clamp((rulesBottom - rulesTop) / static_cast<int>(rules.size()), 28, 62);
	const int labH = groupH < 48 ? 14 : 16, optH = std::clamp(groupH - labH - 5, 16, 30);   // Luft, damit die Ueberschrift nicht an der Zeile darueber klebt
	y = rulesTop;
	for (const Opt &o : rules)
	{
		addText(f, cx, y, cw, labH, o.label, font_small, COL_LABEL);
		int x = cx;
		const int n = static_cast<int>(o.opts.size());
		const int w = (cw - (n - 1) * 4) / n;
		for (const auto &op : o.opts)
		{
			const int v = op.second;
			auto get = o.get; auto set = o.set; auto on = o.on;
			addChip(f, x, y + labH + 1, w, optH, std::string(op.first), [set, v] { set(v); },
			        [get, on, v] { return on ? on(v) : get() == v; })->font = font_small;
			x += w + 4;
		}
		y += groupH;
	}

	// ---- Fuss
	const int fy = PH - L.footH + 10;
	addChip(f, 22, fy, 110, 40, "Zurück", [wui] { if (auto u = wui.lock()) { modskirmishui::shutdown(); u->modCancel(); } })->setState(0);
	s_summary = addText(f, 150, fy, PW - 150 - 400, 40, "", font_regular, COL_TEXT);
	if (!s_locked)
	{
		// (E3, Entwurf "Merken") diese Aufstellung merken - das Menue oeffnet beim naechsten Mal genau so; kurz hell als Bestaetigung
		auto keep = addChip(f, PW - 22 - 220 - 14 - 120, fy, 120, 40, "Merken", [] { modskirmishapi::saveSetup(); s_savedAt = realTime; },
		                    [] { return s_savedAt != 0 && realTime - s_savedAt < 1500; }, "Diese Aufstellung merken – das Gefechtsmenü öffnet beim nächsten Mal genau so");
		keep->font = font_regular;
	}
	auto start = addChip(f, PW - 22 - 220, fy - 2, 220, 46, "START", [] { modskirmishapi::startGame(); });
	start->big = true; start->font = font_large; start->setLabel("START");
	start->setState(0);
	s_built = true;
	modskirmishui::refresh();
}
}

namespace modskirmishui
{
void build(const std::shared_ptr<WzMultiplayerOptionsTitleUI> &ui)
{
	s_ui = ui;
	buildAll();
}

void refresh()
{
	if (!s_built) { return; }
	// Spielerzeilen haengen von Plaetzen/KI ab -> neu aufbauen (billig; nur bei Klicks)
	static unsigned lastKey = 0;
	unsigned key = game.maxPlayers;
	for (unsigned p = 0; p < game.maxPlayers && p < MAX_PLAYERS; ++p)
	{
		key = key * 31u + static_cast<unsigned>(NetPlay.players[p].ai + 3) * 7u + static_cast<unsigned>(isHumanPlayer(static_cast<int>(p)) ? 1 : 0) + static_cast<unsigned>(NetPlay.players[p].faction) * 131u;
	}
	key = key * 131u + static_cast<unsigned>(std::hash<std::string>{}(game.map));
	if (key != lastKey && widgGetFromID(psWScreen, ID_ROOT) != nullptr && s_panel)
	{
		lastKey = key;
		widgScheduleTask([] { buildAll(); });
		return;
	}
	lastKey = key;
	if (s_mapCaption) { s_mapCaption->set(astringf("%s · %u Spieler", game.map, static_cast<unsigned>(game.maxPlayers)), font_regular_bold); }
	if (s_mapInfo) { s_mapInfo->set(tilesetName(), font_regular); }
	if (s_summary) { s_summary->set(summaryText(), font_regular); }
}

void shutdown()
{
	s_built = false;
	if (psWScreen && s_panel) { widgDelete(psWScreen, ID_ROOT); }
	s_panel.reset();
	s_mapCaption.reset(); s_summary.reset(); s_mapInfo.reset();
	screen_setMapPreviewRect(0, 0, 0, 0);
}
}
