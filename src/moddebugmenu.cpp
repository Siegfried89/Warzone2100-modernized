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
#include "faction.h"
#include "feature.h"
#include "hci.h"
#include "input/manager.h"
#include "input/debugmappings.h"
#include "keybind.h"
#include "lighting.h"
#include "modfactech.h"
#include "modui.h"
#include "modweather.h"
#include "multiplay.h"
#include "power.h"
#include "scene_effect_surfaces.h"
#include "structure.h"
#include "template.h"

#include <algorithm>
#include <functional>
#include <initializer_list>
#include <string>
#include <unordered_map>
#include <unordered_set>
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
constexpr int LIST_W = 300;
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
// (Wunsch 06.12. "Gebaeude und Einheiten JEDER Fraktion im Cheatmenue setzbar - in verschiedene Fraktions-Knoepfe aufteilen")
enum Grp { G_ALL = 0, G_SCAV, G_PROJECT, G_NP, G_COLL, G_NEXUS, G_MF, G_OTHER, G_COUNT };
const char *const GRP_LABEL[G_COUNT] = {"Alle", "Scav", "Project", "N.Parad.", "Kollektiv", "Nexus", "M.Fatigue", "Sonstige"};
int s_listGroup = G_ALL;
std::unordered_map<uint32_t, int> s_structFaction;   // gesetzte Gebaeude -> Fraktions-Aussehen (nur Anzeige)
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

bool startsWithAny(const std::string &id, std::initializer_list<const char *> pres)
{
	for (const char *p : pres) { if (id.rfind(p, 0) == 0) { return true; } }
	return false;
}

/// Gruppe eines Gebaeudes: G_SCAV ... G_OTHER, -1 = gemeinsames WZ-Gebaeude (sieht je Fraktion anders aus), -2 = nicht anbieten
int structGroup(const std::string &id)
{
	if (id == "_config_" || id == "A0ADemolishStructure" || (id.size() > 5 && id.compare(id.size() - 5, 5, "-Orig") == 0)) { return -2; }
	if (startsWithAny(id, {"A0BaBa", "A0Baba", "ScavRepair", "A0ShieldScav", "bbaatow", "A0BarrelPile"})) { return G_SCAV; }
	if (startsWithAny(id, {"CO-", "Collective", "A0CommandCentreCO"})) { return G_COLL; }
	if (startsWithAny(id, {"NX-", "NEXUS", "Sys-NX-", "Sys-NEXUS", "A0CommandCentreNE"})) { return G_NEXUS; }
	if (startsWithAny(id, {"A0CommandCentreNP"})) { return G_NP; }
	if (startsWithAny(id, {"MFS_", "MF"})) { return G_MF; }
	if (startsWithAny(id, {"A0Mayday", "A0Settle", "A0Rail", "A0Wrecked", "WreckedTransporter", "A0Bridge", "A0Road", "CoolingTower",
	                       "NuclearReactor", "A0TunnelMouth", "A0LayerShaft", "A0SpaceYard"}))
	{
		return G_OTHER;
	}
	return -1;
}

int unitGroup(const DROID_TEMPLATE *t)
{
	switch (modfactech::templateFaction(t))
	{
	case FACTION_NORMAL: return G_SCAV;
	case FACTION_PROJECT: return G_PROJECT;
	case FACTION_NEW_PARADIGM: return G_NP;
	case FACTION_COLLECTIVE: return G_COLL;
	case FACTION_NEXUS: return G_NEXUS;
	case modfactech::FACTION_GROUP_MF: return G_MF;
	default: return G_OTHER;
	}
}

/// Fraktions-Aussehen fuer Gebaeude, die mit gewaehlter WZ-Fraktion gesetzt werden (-1 = das des Spielers)
int groupFaction(int g)
{
	switch (g)
	{
	case G_SCAV: return FACTION_NORMAL;
	case G_PROJECT: return FACTION_PROJECT;
	case G_NP: return FACTION_NEW_PARADIGM;
	case G_COLL: return FACTION_COLLECTIVE;
	case G_NEXUS: return FACTION_NEXUS;
	default: return -1;
	}
}

/// Inhalt der Spawn-Liste: erst die Eigenen der gewaehlten Fraktion, dann (bei Gebaeuden) die gemeinsamen WZ-Gebaeude, je alphabetisch
void fillList()
{
	s_listItems.clear();
	std::vector<BASE_STATS *> shared;
	if (s_listCat == OBJ_DROID)
	{
		// alle Vorlagen aller Spieler (auch die vorgefertigten der Computer-Gegner und Kampagnen-Fraktionen), je Kennung einmal
		std::unordered_set<std::string> seen;
		for (int p = 0; p < MAX_PLAYERS; ++p)
		{
			enumerateTemplates(p, [&](DROID_TEMPLATE *t) {
				const std::string tid = t->id.toUtf8();
				// (Wunsch 17./20.11.) keine vorgefertigten Combots ausser den drei Konzern-Combots
				if (tid.rfind("MFP_", 0) == 0 && tid != "MFP_Rimtech" && tid != "MFP_MilAgro" && tid != "MFP_Neuropa") { return true; }
				if (!seen.insert(tid).second) { return true; }
				if (s_listGroup == G_ALL || unitGroup(t) == s_listGroup) { s_listItems.push_back(t); }
				return true;
			});
		}
	}
	else if (s_listCat == OBJ_STRUCTURE)
	{
		for (unsigned i = 0; i < numStructureStats; ++i)
		{
			STRUCTURE_STATS *st = asStructureStats + i;
			const int g = structGroup(st->id.toUtf8());
			if (g == -2) { continue; }
			if (s_listGroup == G_ALL || g == s_listGroup) { s_listItems.push_back(st); }
			else if (g == -1 && groupFaction(s_listGroup) >= 0) { shared.push_back(st); }
		}
	}
	else if (s_listCat == OBJ_FEATURE)
	{
		for (FEATURE_STATS &f : asFeatureStats) { s_listItems.push_back(&f); }
	}
	auto byName = [](const BASE_STATS *a, const BASE_STATS *b) { return statsName(a) < statsName(b); };
	std::stable_sort(s_listItems.begin(), s_listItems.end(), byName);
	std::stable_sort(shared.begin(), shared.end(), byName);
	s_listItems.insert(s_listItems.end(), shared.begin(), shared.end());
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
	int top = y;
	if (s_listCat != OBJ_FEATURE)
	{
		// Fraktions-Knoepfe in zwei Reihen zu je vier
		const int bw = (inner - 3 * scaled(GAP)) / 4;
		for (int g = 0; g < G_COUNT; ++g)
		{
			const int col = g % 4, row = g / 4;
			addButton(form, { text(GRP_LABEL[g]), [g]() { if (s_listGroup != g) { s_listGroup = g; s_listPage = 0; fillList(); s_rebuild = true; } },
			                  [g]() { return s_listGroup == g; } },
			          scaled(PAD) + col * (bw + scaled(GAP)), y + row * (scaled(BTN_H) + scaled(GAP)), bw, scaled(BTN_H));
		}
		y += 2 * (scaled(BTN_H) + scaled(GAP)) + scaled(GAP) * 2;
		top = y;
	}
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
	y = top + LIST_ROWS * (scaled(BTN_H) + scaled(GAP)) + scaled(GAP);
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

void notePlacedStructure(uint32_t structId)
{
	const int f = groupFaction(s_listGroup);
	if (s_screen && s_listCat == OBJ_STRUCTURE && f >= 0) { s_structFaction[structId] = f; }
}

const FACTION *displayFaction(const STRUCTURE *psStructure)
{
	if (!s_structFaction.empty())
	{
		const auto it = s_structFaction.find(psStructure->id);
		if (it != s_structFaction.end()) { return getFactionByID(static_cast<FactionID>(it->second)); }
	}
	return getPlayerFaction(psStructure->player);
}

void reset()
{
	s_structFaction.clear();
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
