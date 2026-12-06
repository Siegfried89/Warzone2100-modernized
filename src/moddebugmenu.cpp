// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Collapse Protocol): schmale Test-Leiste am rechten Rand - siehe moddebugmenu.h
#include "moddebugmenu.h"

#include "lib/framework/frame.h"
#include "lib/framework/fixedpoint.h"
#include "lib/gamelib/gtime.h"
#include "lib/widget/widget.h"
#include "lib/widget/form.h"
#include "lib/widget/button.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/screen.h"
#include "atmos.h"
#include "display.h"
#include "feature.h"
#include "hci.h"
#include "input/manager.h"
#include "input/debugmappings.h"
#include "keybind.h"
#include "lighting.h"
#include "modui.h"
#include "modweather.h"
#include "multiplay.h"
#include "power.h"
#include "scene_effect_surfaces.h"
#include "structure.h"
#include "template.h"

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#ifndef GLM_ENABLE_EXPERIMENTAL
#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/gtx/rotate_vector.hpp>

namespace moddebugmenu
{

namespace
{

constexpr int PANEL_W = 236;   // bei Skalierung 1
constexpr int LIST_W = 250;
constexpr int LIST_ROWS = 18;
constexpr int BTN_H = 21;
constexpr int HEAD_H = 19;
constexpr int GAP = 2;
constexpr int PAD = 6;
constexpr int TITLE_H = 21;

struct Btn
{
	std::function<std::string()> label;
	std::function<void()> action;
	std::function<bool()> active;   // hervorgehoben (an / gewaehlt)
};

struct Row
{
	std::string header;            // nicht leer = Abschnittsueberschrift vor der Zeile
	std::vector<Btn> buttons;
};

std::shared_ptr<W_SCREEN> s_screen;
std::shared_ptr<W_FORM> s_panel;
std::shared_ptr<W_FORM> s_listForm;
std::vector<Btn> s_btns;            // alle Knoepfe (Leiste + Liste); W_BUTTON::UserData = Index
std::vector<Row> s_rows;
float s_scale = 1.f;
int s_dayChoice = -1;               // zuletzt gewaehlte Tageszeit (nur Anzeige)
bool s_invincible = false;
bool s_instant = false;
int s_listCat = -1;                 // offene Spawn-Liste: OBJ_DROID / OBJ_STRUCTURE / OBJ_FEATURE, -1 = zu
int s_listPage = 0;
std::vector<BASE_STATS *> s_listItems;
bool s_rebuild = false;

bool cheatsAllowed()
{
	return !runningMultiplayer();
}

std::function<std::string()> text(const char *s)
{
	return [s]() { return std::string(s); };
}

void setSpeed(int num, int den)
{
	gameTimeSetMod(Rational(num, den));
}

bool speedIs(int num, int den)
{
	return gameTimeGetMod() == Rational(num, den);
}

int scaled(int v)
{
	return static_cast<int>(static_cast<float>(v) * s_scale + 0.5f);
}

std::string statsName(const BASE_STATS *s)
{
	const char *n = getLocalizedStatsName(s);
	return (n != nullptr && *n != '\0') ? std::string(n) : s->id.toUtf8();
}

/// Inhalt der Spawn-Liste (alphabetisch)
void fillList()
{
	s_listItems.clear();
	if (s_listCat == OBJ_DROID)
	{
		for (DROID_TEMPLATE &t : localTemplates)
		{
			if (t.hidden) { continue; }
			// (Wunsch 17./20.11.) keine vorgefertigten Combots ausser den drei Konzern-Combots
			const std::string tid = t.id.toUtf8();
			if (tid.rfind("MFP_", 0) == 0 && tid != "MFP_Rimtech" && tid != "MFP_MilAgro" && tid != "MFP_Neuropa") { continue; }
			s_listItems.push_back(&t);
		}
	}
	else if (s_listCat == OBJ_STRUCTURE)
	{
		for (unsigned i = 0; i < numStructureStats; ++i) { s_listItems.push_back(asStructureStats + i); }
	}
	else if (s_listCat == OBJ_FEATURE)
	{
		for (FEATURE_STATS &f : asFeatureStats) { s_listItems.push_back(&f); }
	}
	std::stable_sort(s_listItems.begin(), s_listItems.end(), [](const BASE_STATS *a, const BASE_STATS *b) { return statsName(a) < statsName(b); });
}

int pageCount()
{
	return std::max(1, (static_cast<int>(s_listItems.size()) + LIST_ROWS - 1) / LIST_ROWS);
}

void openList(int cat)
{
	if (s_listCat == cat) { s_listCat = -1; }   // zweiter Klick schliesst die Liste
	else { s_listCat = cat; s_listPage = 0; fillList(); }
	s_rebuild = true;
}

void buildRows()
{
	s_rows.clear();
	s_rows.push_back({ "Spawnen", {
		{ text("Einheiten"), []() { openList(OBJ_DROID); }, []() { return s_listCat == OBJ_DROID; } },
		{ text("Geb\xC3\xA4ude"), []() { openList(OBJ_STRUCTURE); }, []() { return s_listCat == OBJ_STRUCTURE; } },
		{ text("Objekte"), []() { openList(OBJ_FEATURE); }, []() { return s_listCat == OBJ_FEATURE; } },
	} });
	s_rows.push_back({ "", {
		{ []() { return std::string("F\xC3\xBCr Spieler ") + std::to_string(selectedPlayer < MAX_PLAYERS ? selectedPlayer : 0) + "  \xE2\x96\xB8"; },
		  []() {
			  // wie der alte Debugger: realSelectedPlayer bleibt, damit das Spiel nicht pausiert
			  selectedPlayer = (selectedPlayer + 1) % static_cast<unsigned>(std::max<int>(1, game.maxPlayers));
		  }, nullptr },
	} });
	s_rows.push_back({ "", {
		{ text("Auswahl l\xC3\xB6schen"), []() { kf_KillSelected(); }, nullptr },
	} });

	s_rows.push_back({ "Spiel", {
		{ text("Alles erforschen"), []() { kf_FinishAllResearch(); }, nullptr },
	} });
	s_rows.push_back({ "", {
		{ text("Karte aufdecken"), []() { kf_ToggleGodMode(); }, []() { return godMode; } },
	} });
	s_rows.push_back({ "", {
		{ text("Unverwundbar"), []() { s_invincible = !s_invincible; }, []() { return s_invincible; } },
		{ text("Sofort bauen"), []() { s_instant = !s_instant; }, []() { return s_instant; } },
	} });
	s_rows.push_back({ "", {
		{ text("Strom +10.000"), []() {
			if (selectedPlayer < MAX_PLAYERS) { setPower(selectedPlayer, getPower(selectedPlayer) + 10000); }
		}, nullptr },
	} });
	s_rows.push_back({ "", {
		{ text("\xC2\xBD\xC3\x97"), []() { setSpeed(1, 2); }, []() { return speedIs(1, 2); } },
		{ text("1\xC3\x97"), []() { setSpeed(1, 1); }, []() { return speedIs(1, 1); } },
		{ text("2\xC3\x97"), []() { setSpeed(2, 1); }, []() { return speedIs(2, 1); } },
		{ text("4\xC3\x97"), []() { setSpeed(4, 1); }, []() { return speedIs(4, 1); } },
	} });

	s_rows.push_back({ "Ansicht", {
		{ text("Tag"), []() { modweather::debugSetTimeOfDay(0); s_dayChoice = 0; }, []() { return s_dayChoice == 0; } },
		{ text("Abend"), []() { modweather::debugSetTimeOfDay(1); s_dayChoice = 1; }, []() { return s_dayChoice == 1; } },
		{ text("Nacht"), []() { modweather::debugSetTimeOfDay(2); s_dayChoice = 2; }, []() { return s_dayChoice == 2; } },
	} });
	s_rows.push_back({ "", {
		{ text("Sonne drehen"), []() {
			setTheSun(glm::rotate(getTheSun(), glm::pi<float>() / 10.f, glm::vec3(0, 1, 0)));
		}, nullptr },
	} });
	s_rows.push_back({ "", {
		{ text("Schatten"), []() { setDrawShadows(!getDrawShadows()); }, []() { return getDrawShadows(); } },
		{ text("Nebel"), []() {
			if (pie_GetFogEnabled()) { pie_SetFogStatus(false); pie_EnableFog(false); }
			else { pie_EnableFog(true); }
			applySceneEffectSurfaces();
		}, []() { return pie_GetFogEnabled(); } },
		{ text("Wetter"), []() { atmosSetWeatherEnabled(!atmosGetWeatherEnabled()); }, []() { return atmosGetWeatherEnabled(); } },
	} });
	s_rows.push_back({ "", {
		{ text("Modelle neu laden"), []() { modelReloadAllModelTextures(); debugReloadAllDisplayModels(); }, nullptr },
	} });
}

void drawFrame(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset, const char *title)
{
	const int x0 = psWidget->x() + static_cast<int>(xOffset), y0 = psWidget->y() + static_cast<int>(yOffset);
	modui::wzPanel(x0, y0, x0 + psWidget->width(), y0 + psWidget->height(), title, 0);
}

void drawPanel(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	drawFrame(psWidget, xOffset, yOffset, "Test");
	const int x0 = psWidget->x() + static_cast<int>(xOffset), y0 = psWidget->y() + static_cast<int>(yOffset);
	int y = y0 + scaled(TITLE_H);
	for (const Row &r : s_rows)
	{
		if (!r.header.empty())
		{
			y += scaled(GAP);
			modui::text(r.header, x0 + scaled(PAD), y + scaled(2), modui::cyan(), 0);
			y += scaled(HEAD_H);
		}
		y += scaled(BTN_H) + scaled(GAP);
	}
}

void drawList(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	const char *title = s_listCat == OBJ_DROID ? "Einheiten setzen" : (s_listCat == OBJ_STRUCTURE ? "Geb\xC3\xA4ude setzen" : "Objekte setzen");
	drawFrame(psWidget, xOffset, yOffset, title);
}

void drawButton(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	auto *b = static_cast<W_BUTTON *>(psWidget);
	if (b->UserData >= s_btns.size()) { return; }
	const Btn &d = s_btns[b->UserData];
	const bool on = d.active && d.active();
	const bool hover = (b->getState() & WBUT_HIGHLIGHT) != 0;
	const bool down = (b->getState() & WBUT_DOWN) != 0;
	const std::string label = modui::fit(d.label(), b->width() - scaled(6), 0);
	modui::wzButton(b->x() + static_cast<int>(xOffset), b->y() + static_cast<int>(yOffset), b->width(), b->height(), label, on, hover, down, 0);
}

std::shared_ptr<W_BUTTON> addButton(const std::shared_ptr<W_FORM> &parent, Btn spec, int x, int y, int w, int h)
{
	auto b = std::make_shared<W_BUTTON>();
	parent->attach(b);
	b->UserData = static_cast<UDWORD>(s_btns.size());
	s_btns.push_back(std::move(spec));
	b->displayFunction = drawButton;
	b->setGeometry(x, y, w, h);
	const UDWORD idx = b->UserData;
	b->addOnClickHandler([idx](W_BUTTON &)
	{
		widgScheduleTask([idx]()
		{
			if (!cheatsAllowed() || idx >= s_btns.size()) { return; }
			const std::function<void()> action = s_btns[idx].action;   // Kopie: die Aktion kann die Leiste neu aufbauen
			if (action) { action(); }
			if (s_rebuild && s_screen)
			{
				s_rebuild = false;
				close();
				toggle();
			}
		});
	});
	return b;
}

void buildPanel(const std::shared_ptr<W_FORM> &root)
{
	auto panel = std::make_shared<W_FORM>();
	root->attach(panel);
	panel->displayFunction = drawPanel;
	const int w = scaled(PANEL_W);
	int y = scaled(TITLE_H);
	for (const Row &r : s_rows)
	{
		if (!r.header.empty()) { y += scaled(GAP) + scaled(HEAD_H); }
		const int n = static_cast<int>(r.buttons.size());
		const int inner = w - 2 * scaled(PAD);
		const int bw = (inner - (n - 1) * scaled(GAP)) / std::max(1, n);
		for (int bi = 0; bi < n; ++bi)
		{
			addButton(panel, r.buttons[static_cast<size_t>(bi)], scaled(PAD) + bi * (bw + scaled(GAP)), y, bw, scaled(BTN_H));
		}
		y += scaled(BTN_H) + scaled(GAP);
	}
	const int h = y + scaled(PAD);
	// rechter Rand, links neben den Ebenen-Knoepfen und ueber den Befehls-Sechsecken
	const int right = static_cast<int>(screenWidth) - static_cast<int>(84.f * modui::uiScale());
	panel->setGeometry(right - w, static_cast<int>(67.f * modui::uiScale()), w, h);
	// Schliessen: kleines x oben rechts in der Titelzeile
	auto closeBtn = std::make_shared<W_BUTTON>();
	panel->attach(closeBtn);
	closeBtn->setTip("Test-Leiste schlie\xC3\x9F" "en");
	closeBtn->displayFunction = [](WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
	{
		auto *b = static_cast<W_BUTTON *>(psWidget);
		const bool hover = (b->getState() & WBUT_HIGHLIGHT) != 0;
		modui::text("\xC3\x97", b->x() + static_cast<int>(xOffset) + scaled(5), b->y() + static_cast<int>(yOffset), modui::buttonText(hover), 0);
	};
	closeBtn->addOnClickHandler([](W_BUTTON &) { widgScheduleTask([]() { close(); }); });
	closeBtn->setGeometry(w - scaled(TITLE_H), 0, scaled(TITLE_H), scaled(TITLE_H));
	s_panel = panel;
}

void buildList(const std::shared_ptr<W_FORM> &root)
{
	if (s_listCat < 0 || !s_panel) { return; }
	auto form = std::make_shared<W_FORM>();
	root->attach(form);
	form->displayFunction = drawList;
	const int w = scaled(LIST_W);
	const int inner = w - 2 * scaled(PAD);
	int y = scaled(TITLE_H);
	s_listPage = std::clamp(s_listPage, 0, pageCount() - 1);
	const int first = s_listPage * LIST_ROWS;
	for (int i = 0; i < LIST_ROWS; ++i)
	{
		const int k = first + i;
		if (k >= static_cast<int>(s_listItems.size())) { break; }
		BASE_STATS *stats = s_listItems[static_cast<size_t>(k)];
		addButton(form, { [stats]() { return statsName(stats); },
		                  [stats]() { intModDebugPlace(stats); },
		                  [stats]() { return intModDebugPlacing() == stats; } },
		          scaled(PAD), y, inner, scaled(BTN_H));
		y += scaled(BTN_H) + scaled(GAP);
	}
	y = scaled(TITLE_H) + LIST_ROWS * (scaled(BTN_H) + scaled(GAP)) + scaled(GAP);
	const int navW = scaled(34);
	addButton(form, { text("\xE2\x97\x82"), []() { if (s_listPage > 0) { --s_listPage; s_rebuild = true; } }, nullptr }, scaled(PAD), y, navW, scaled(BTN_H));
	addButton(form, { []() { return std::string("Seite ") + std::to_string(s_listPage + 1) + " / " + std::to_string(pageCount()); }, nullptr, nullptr },
	          scaled(PAD) + navW + scaled(GAP), y, inner - 2 * (navW + scaled(GAP)), scaled(BTN_H));
	addButton(form, { text("\xE2\x96\xB8"), []() { if (s_listPage + 1 < pageCount()) { ++s_listPage; s_rebuild = true; } }, nullptr }, scaled(PAD) + inner - navW, y, navW, scaled(BTN_H));
	y += scaled(BTN_H) + scaled(PAD);
	form->setGeometry(s_panel->x() - w - scaled(4), s_panel->y(), w, y);
	s_listForm = form;
}

void build()
{
	s_scale = modui::uiScale() * 0.75f;   // (23:04 "viel kleiner")
	buildRows();
	s_btns.clear();
	auto screen = W_SCREEN::make();
	screen->psForm->hide();   // verborgene Wurzel = durchlaessig fuer Mausklicks ausserhalb der Leiste
	buildPanel(screen->psForm);
	buildList(screen->psForm);
	s_screen = screen;
	widgRegisterOverlayScreenOnTopOfScreen(screen, psWScreen);
}

} // namespace

void toggle()
{
	if (s_screen)
	{
		close();
		return;
	}
	if (!cheatsAllowed())
	{
		return;
	}
	// Spawnen und Cheats brauchen den Debug-Modus (sonst verwirft das Spiel die Befehle) - beim Oeffnen einschalten
	if (!gInputManager.debugManager().debugMappingsAllowed())
	{
		kf_ToggleDebugMappings();
	}
	build();
}

void close()
{
	if (!s_screen) { return; }
	widgRemoveOverlayScreen(s_screen);
	s_screen.reset();
	s_panel.reset();
	s_listForm.reset();
}

bool isOpen()
{
	return s_screen != nullptr;
}

void tick()
{
	if (s_screen) { (void)intModDebugPlacing(); }   // beendet den Setz-Modus der Test-Leiste nach Rechtsklick/Escape sauber
}

bool invincible(unsigned player)
{
	return s_invincible && player == selectedPlayer && !runningMultiplayer();
}

bool instantBuild(unsigned player)
{
	return s_instant && player == selectedPlayer && !runningMultiplayer();
}

} // namespace moddebugmenu
