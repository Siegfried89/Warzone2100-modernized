/*
	This file is part of Warzone 2100.
	Copyright (C) 1999-2004  Eidos Interactive
	Copyright (C) 2005-2020  Warzone 2100 Project

	Warzone 2100 is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 2 of the License, or
	(at your option) any later version.

	Warzone 2100 is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with Warzone 2100; if not, write to the Free Software
	Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA
*/
/*
 * FrontEnd.c
 *
 * front end title and options screens.
 * Alex Lee. Pumpkin Studios. Eidos PLC 98,
 */

#include "lib/framework/wzapp.h"

#include "lib/framework/input.h"
#include "lib/framework/wzconfig.h"
#include "lib/framework/physfs_ext.h"
#include "lib/ivis_opengl/bitimage.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/netplay/netplay.h"
#include "lib/sound/mixer.h"
#include "lib/sound/tracklib.h"
#include "lib/widget/button.h"
#include "lib/widget/label.h"
#include "lib/widget/slider.h"
#include "lib/widget/dropdown.h"
#include "lib/widget/gridlayout.h"
#include "lib/widget/margin.h"
#include "lib/widget/alignment.h"
#include "lib/widget/image.h"
#include "lib/widget/resize.h"

#include <limits>

#include "advvis.h"
#include "challenge.h"
#include "component.h"
#include "configuration.h"
#include "modargfx.h"
#include "difficulty.h"
#include "display.h"
#include "droid.h"
#include "faction.h"
#include "frend.h"
#include "modcolour.h"
#include "modfactech.h"
#include "modfaction.h"
#include "modfleetdesigner.h"
#include "modunittest.h"
#include "modtestmap.h"
#include "modconquest.h"   // MOD (04.12.): Eroberungskarte
#include "frontend.h"
#include "modfleetstyle.h"   // MOD (01.12.): Standard-Design
#include "group.h"
#include "hci.h"
#include "init.h"
#include "levels.h"
#include "intdisplay.h"
#include "keybind.h"
#include "loadsave.h"
#include "main.h"
#include "mission.h"
#include "modding.h"
#include "multiint.h"
#include "multilimit.h"
#include "multiplay.h"
#include "radar.h"
#include "seqdisp.h"
#include "texture.h"
#include "version.h"
#include "warzoneconfig.h"
#include "wrappers.h"
#include "titleui/titleui.h"
#include "titleui/campaign.h"
#include "titleui/optionstitleui.h"
#include "urlhelpers.h"
#include "game.h"
#include "notifications.h"
#include "activity.h"
#include "lib/exceptionhandler/exceptionhandler.h"   // MOD (27.11.): Hinweis nach stillem Startabsturz

#if defined(__EMSCRIPTEN__)
# include "emscripten_helpers.h"
#endif

// ////////////////////////////////////////////////////////////////////////////
// Global variables

char			aLevelName[MAX_LEVEL_NAME_SIZE + 1];	//256];			// vital! the wrf file to use.

bool			bLimiterLoaded = false;

static std::shared_ptr<IMAGEFILE> pFlagsImages;

#define TUTORIAL_LEVEL "TUTORIAL3"
#define TRANSLATION_URL "https://translate.wz2100.net"

// ////////////////////////////////////////////////////////////////////////////
// Forward definitions

static std::shared_ptr<W_BUTTON> makeTextButton(UDWORD id, const std::string &txt, unsigned int style, optional<unsigned int> minimumWidth = nullopt);
static std::shared_ptr<W_SLIDER> makeFESlider(UDWORD id, UDWORD parent, UDWORD stops, UDWORD pos);

// ////////////////////////////////////////////////////////////////////////////
// Helper functions

// Returns true if escape key pressed.
//
bool CancelPressed()
{
	const bool cancel = keyPressed(KEY_ESC);
	if (cancel)
	{
		inputLoseFocus();	// clear the input buffer.
	}
	return cancel;
}

// Cycle through options as in program seq(1) from coreutils
// The T cast is to cycle through enums.
template <typename T> static T seqCycle(T value, T min, int inc, T max)
{
	return widgGetButtonKey_DEPRECATED(psWScreen) == WKEY_PRIMARY ?
		value < max ? T(value + inc) : min :  // Cycle forwards.
		min < value ? T(value - inc) : max;  // Cycle backwards.
}

// Cycle through options, which are powers of two, such as [128, 256, 512, 1024, 2048].
template <typename T> static T pow2Cycle(T value, T min, T max)
{
	return widgGetButtonKey_DEPRECATED(psWScreen) == WKEY_PRIMARY ?
		value < max ? std::max<T>(1, value) * 2 : min :  // Cycle forwards.
		min < value ? (value / 2 > 1 ? value / 2 : 0) : max;  // Cycle backwards.
}

[[maybe_unused]] static void moveToParentRightEdge(WIDGET *widget, int32_t right)
{
	if (auto parent = widget->parent())
	{
		widget->move(parent->width() - (widget->width() + right), widget->y());
	}
}

// ////////////////////////////////////////////////////////////////////////////
// Title Screen
static void runUpgrdHyperlink()
{
	std::string link = "https://wz2100.net/versioncheck/?ver=";
	std::string version = version_getVersionString();
	std::string versionStr;
	for (char ch : version)
	{
		versionStr += (ch == ' ') ? '_' : ch;
	}
	link += urlEncode(versionStr.c_str());
	openURLInBrowser(link.c_str());
}

static void runHyperlink()
{
	openURLInBrowser("https://wz2100.net/");
}

static void rundonatelink()
{
	openURLInBrowser("http://donations.wz2100.net/");
}

static void runchatlink()
{
	openURLInBrowser("https://wz2100.net/webchat/");
}

const char * VIDEO_TAG = "videoMissing";

// MOD (27.11.): ist der vorige Start in den ersten Sekunden abgestuerzt, wurde er still beendet (exchndl_win.cpp) - hier einmal je
// Programmstart ein kurzer Hinweis, wo der Bericht liegt (statt der englischen Absturzfenster beim Absturz selbst)
static void modNotifyPreviousStartCrash()
{
	static bool s_done = false;
	if (s_done) { return; }
	s_done = true;
	if (!modPreviousStartCrashed()) { return; }
	WZ_Notification notification;
	notification.duration = 12 * GAME_TICKS_PER_SEC;
	notification.contentTitle = "Letzter Start abgebrochen";
	notification.contentText = "Der letzte Start von Warzone modernized wurde kurz nach dem Laden unerwartet beendet. Der Bericht liegt im "
	                           "Benutzerordner unter logs (Warzone2100.RPT). Jetzt l\xC3\xA4uft alles normal weiter.";
	notification.largeIcon = WZ_Notification_Image("images/notifications/exclamation_triangle.png");
	addNotification(notification, WZ_Notification_Trigger(GAME_TICKS_PER_SEC));
}

void notifyAboutMissingVideos()
{
	if (!hasNotificationsWithTag(VIDEO_TAG))
	{
		WZ_Notification notification;
		notification.duration = 0;
		notification.contentTitle = _("Campaign videos are missing");
		notification.contentText = _("See our FAQ on how to install videos");
		notification.tag = VIDEO_TAG;
		notification.largeIcon = WZ_Notification_Image("images/notifications/exclamation_triangle.png");
		notification.action = WZ_Notification_Action("Open wz2100.net", [](const WZ_Notification&) {
			runHyperlink();
		});
		notification.displayOptions = WZ_Notification_Display_Options::makeIgnorable("campaignVideoNotification", 2);

		addNotification(notification, WZ_Notification_Trigger(GAME_TICKS_PER_SEC));
	}
}

// ////////////////////////////////////////////////////////////////////////////
// MOD: faction choice - ONE place (main menu), valid for every game mode (campaign, skirmish, multiplayer).
// The four buttons sit under the game logo; the chosen one is lit and framed.

namespace {
struct FactionMenuButton : public W_BUTTON
{
	AtlasImage imNormal;
	AtlasImage imHi;
	bool chosen = false;

	int faction = 0;
	unsigned hoverStart = 0;
	bool wasHover = false;

	void display(int xOffset, int yOffset) override
	{
		const int x0 = xOffset + x();
		const int y0 = yOffset + y();
		const bool hover = (getState() & WBUT_HIGHLIGHT) != 0;
		const bool lit = chosen || hover;
		if (hover && !wasHover) { hoverStart = realTime; }
		wasHover = hover;
		// MOD (16.11. Punkt 8): kein gelbes Quadrat mehr - die gewaehlte Fraktion ist hell und bewegt sich (Animation aus den Videos),
		// beim Ueberfahren mit der Maus spielt die Animation von vorn; die anderen stehen gedimmt still.
		const unsigned t = hover ? (realTime - hoverStart) : realTime;
		// (4.12. "mehr Sci-Fi, ins Fenster"): Kachel mit Eckwinkeln hinter dem Wappen, die gewaehlte leuchtet cyan
		modcolour::drawTile(x0, y0, x0 + width(), y0 + height(), chosen ? 2 : (hover ? 1 : 0));
		const int in = 4;
		if (!modfaction::draw(faction, modfaction::SIZE_S, x0 + in, y0 + in, width() - 2 * in, height() - 2 * in, t, lit, lit ? 255 : 150))
		{
			iV_DrawImageImage(lit ? imHi : imNormal, x0 + in, y0 + in, lit ? 255 : 170);
		}
	}
};
}

static_assert(FRONTEND_FACTION_0 + NUM_FACTIONS - 1 == FRONTEND_FACTION_4, "faction button ids must match NUM_FACTIONS");

static void refreshFactionChoice()
{
	const int chosen = war_getPlayerFaction();
	for (int f = 0; f < NUM_FACTIONS; ++f)
	{
		auto *button = dynamic_cast<FactionMenuButton *>(widgGetFromID(psWScreen, FRONTEND_FACTION_0 + f));
		if (button != nullptr)
		{
			button->chosen = (f == chosen);
		}
	}
	// (4.12.) Statuszeile unter den Kacheln: Fraktion und Farbe
	const std::string status = std::string(to_localized_string(static_cast<FactionID>(chosen))) + "   \xC2\xB7   " + modcolour::name(modcolour::current(false));
	widgSetString(psWScreen, FRONTEND_FACTION_LABEL, status.c_str());
}

namespace {
// MOD (4.12. 18:30 "Ganz oben kommt das Main Menu (was komischerweise links vertikal ist)"): waagerechte Ueberschrift mit
// Leuchtlinien links und rechts - fuer den Fenstertitel und die Abschnittsmarke "Kommandant"
struct MenuRule : public WIDGET
{
	WzText text;
	PIELIGHT colour = WZCOL_TEXT_BRIGHT;

	void display(int xOffset, int yOffset) override
	{
		drawMenuRule(xOffset + x(), yOffset + y(), width(), height(), text, colour);
	}
};

std::shared_ptr<MenuRule> addMenuRule(WIDGET *parent, int x, int y, int w, int h, const char *txt, iV_fonts font, PIELIGHT colour)
{
	auto r = std::make_shared<MenuRule>();
	parent->attach(r);
	r->setGeometry(x, y, w, h);
	r->text.setText(WzString::fromUtf8(txt), font);
	r->colour = colour;
	r->setTransparentToClicks(true);
	r->setTransparentToMouse(true);
	return r;
}
}

void addMenuTitle(WIDGET *form, int marginX, int y, int h, const char *txt)
{
	ASSERT_OR_RETURN(, form != nullptr, "Invalid form");
	auto r = addMenuRule(form, marginX, y, std::max(10, form->width() - 2 * marginX), h, txt, font_large, pal_RGBA(205, 240, 255, 255));
	r->setCalcLayout([marginX, y, h](WIDGET *psWidget) {
		if (auto p = psWidget->parent()) { psWidget->setGeometry(marginX, y, std::max(10, p->width() - 2 * marginX), h); }
	});
}

void addMenuTitleRect(WIDGET *parent, int x, int y, int w, int h, const char *txt)
{
	ASSERT_OR_RETURN(, parent != nullptr, "Invalid parent");
	addMenuRule(parent, x, y, w, h, txt, font_large, pal_RGBA(205, 240, 255, 255));
}

void drawMenuRule(int x0, int y0, int w, int h, WzText &text, PIELIGHT colour)
{
	const int tw = text.width();
	const int tx = x0 + (w - tw) / 2;
	const int ty = y0 + (h - text.lineSize()) / 2 - text.aboveBase();
	const int my = y0 + h / 2;
	const int pad = 12;
	const PIELIGHT line = pal_RGBA(64, 200, 240, 160);
	const PIELIGHT tick = pal_RGBA(120, 240, 255, 255);
	if (tx - pad > x0 + 6)
	{
		pie_UniTransBoxFill(x0 + 6, my, tx - pad, my + 1, line);
		pie_BoxFill(x0, my - 2, x0 + 4, my + 3, tick);
		pie_BoxFill(tx - pad + 2, my - 1, tx - pad + 5, my + 2, tick);
	}
	if (tx + tw + pad < x0 + w - 6)
	{
		pie_UniTransBoxFill(tx + tw + pad, my, x0 + w - 6, my + 1, line);
		pie_BoxFill(x0 + w - 4, my - 2, x0 + w, my + 3, tick);
		pie_BoxFill(tx + tw + pad - 5, my - 1, tx + tw + pad - 2, my + 2, tick);
	}
	text.render(tx, ty, colour);
}

// (4.12.) Menuefenster ohne Logo: mittig stellen und den Titel waagerecht oben hineinsetzen (statt senkrecht links daneben);
// withReturn = links oben sitzt der Zurueck-Knopf, der Titel laesst ihm Platz
static void addMenuWindowTitle(const char *txt, int formH, bool withReturn)
{
	WIDGET *botForm = widgGetFromID(psWScreen, FRONTEND_BOTFORM);
	ASSERT_OR_RETURN(, botForm != nullptr, "Unable to find FRONTEND_BOTFORM?");
	botForm->setCalcLayout([formH](WIDGET *psWidget) {
		psWidget->setGeometry(FRONTEND_BOTFORMX, (HIDDEN_FRONTEND_HEIGHT - formH) / 2, FRONTEND_BOTFORMW, formH);
	});
	const int margin = withReturn ? 50 : 20;
	addMenuRule(botForm, margin, 2, FRONTEND_BOTFORMW - 2 * margin, FRONTEND_BUTHEIGHT - 4, txt, font_large, pal_RGBA(205, 240, 255, 255));
}

// MOD (4.12. 18:30): Farben und Fraktionen sitzen jetzt IM Menuefenster (Abschnitt "Kommandant" unter den Knoepfen), im Sci-Fi-Stil
static void addFactionChoice(int y)
{
	WIDGET *form = widgGetFromID(psWScreen, FRONTEND_BOTFORM);
	ASSERT_OR_RETURN(, form != nullptr, "Unable to find FRONTEND_BOTFORM?");

	// TRANSLATORS: main menu, heading above the colour and faction choice
	addMenuRule(form, 20, y, FRONTEND_BOTFORMW - 40, 14, _("COMMANDER"), font_small, pal_RGBA(120, 210, 240, 255));

	const int iconSize = 44;
	const int gap = 10;
	const int chip = 16, chipGap = 4, chipCols = 8;   // (04.12.) 15 Farben (mit "keine Spielerfarbe") in 2 Reihen
	const int chipsW = chipCols * chip + (chipCols - 1) * chipGap;
	const int factionsW = NUM_FACTIONS * iconSize + (NUM_FACTIONS - 1) * gap;
	const int between = 36;
	const int rowX = (FRONTEND_BOTFORMW - (chipsW + between + factionsW)) / 2;
	const int rowY = y + 20;

	modcolour::addSwatches(form, rowX, rowY + (iconSize - (2 * chip + chipGap)) / 2, chipCols, chip, chipGap, false, [] { refreshFactionChoice(); });

	const int x0 = rowX + chipsW + between;
	static const int menuImg[NUM_FACTIONS] = {IMAGE_FACTION_MENU_NORMAL, IMAGE_FACTION_MENU_NEXUS, IMAGE_FACTION_MENU_COLLECTIVE, IMAGE_FACTION_MENU_NEWPARADIGM, IMAGE_FACTION_MENU_PROJECT};
	static const int menuImgHi[NUM_FACTIONS] = {IMAGE_FACTION_MENU_NORMAL_HI, IMAGE_FACTION_MENU_NEXUS_HI, IMAGE_FACTION_MENU_COLLECTIVE_HI, IMAGE_FACTION_MENU_NEWPARADIGM_HI, IMAGE_FACTION_MENU_PROJECT_HI};
	for (int f = 0; f < NUM_FACTIONS; ++f)
	{
		auto button = std::make_shared<FactionMenuButton>();
		form->attach(button);
		button->id = FRONTEND_FACTION_0 + f;
		button->setGeometry(x0 + f * (iconSize + gap), rowY, iconSize, iconSize);
		button->imNormal = AtlasImage(FrontImages, menuImg[f]);
		button->imHi = AtlasImage(FrontImages, menuImgHi[f]);
		button->faction = f;
		// TRANSLATORS: tooltip of a faction button in the main menu; %s is the faction name
		button->setTip(astringf(_("Play as %s (valid for every game mode)"), to_localized_string(static_cast<FactionID>(f))));
	}

	auto label = std::make_shared<W_LABEL>();
	form->attach(label);
	label->id = FRONTEND_FACTION_LABEL;
	label->setGeometry(20, rowY + iconSize + 4, FRONTEND_BOTFORMW - 40, 16);
	label->setTextAlignment(WLAB_ALIGNCENTRE);
	label->setFont(font_small, pal_RGBA(150, 205, 225, 255));
	label->setTransparentToClicks(true);
	label->setTransparentToMouse(true);

	refreshFactionChoice();
}

// MOD (Wunsch 18.11. 01:58): "Mach einen Button im Hauptmenue, dass man per Knopfdruck zwischen AR-Grafik und normaler Grafik wechseln kann."
// Das Paket mods/grafik/ARGrafik.wz (Modelle + Texturen der Art-Revolution-Mod, auf die Groessen des Mods gebracht) wird beim naechsten
// Spielstart ueber alle Mods gelegt (init.cpp rebuildSearchPath) - die bisherigen Dateien bleiben unveraendert.
static bool artRevolutionInstalled()
{
	return modargfx::installed();
}

static std::string artRevolutionLabel()
{
	return war_getArtRevolution() ? std::string(_("Graphics: Art Revolution")) : std::string(_("Graphics: Standard"));
}

static void addArtRevolutionButton()
{
	const bool have = artRevolutionInstalled();
	// (19.11. 19:33) lag 6 Pixel ueber "Spiel beenden" -> ein Klick auf den oberen Rand beendete das Spiel; jetzt mit Abstand darunter
	// (4.12.) die Knoepfe sind eine Zeile nach unten gerutscht (Titel oben im Fenster) -> etwas Abstand unter "Spiel beenden"
	const int y = FRONTEND_POS9Y + 10;
	auto b = addTextButton(FRONTEND_ARGRAPHICS, FRONTEND_POS1X, y, artRevolutionLabel(), WBUT_TXTCENTRE | (have ? 0 : WBUT_DISABLE));
	b->FontID = font_regular;
	b->setGeometry(FRONTEND_POS1X, y, FRONTEND_BUTWIDTH, 21);
	widgSetTip(psWScreen, FRONTEND_ARGRAPHICS, have ? _("Switch between the standard graphics and the Art Revolution models and textures (also in game with the Insert key)")
	                                                : _("The Art Revolution graphics package is not installed"));
}

// (4.12.) Hauptmenue-Fenster: Titel (1 Zeile) + 7 Knoepfe + Grafik-Umschalter + Abschnitt "Kommandant"
static constexpr int MAINMENU_IDENTITY_Y = FRONTEND_POS9Y + 10 + 21 + 12;
static constexpr int MAINMENU_H = MAINMENU_IDENTITY_Y + 20 + 44 + 4 + 16 + 10;

void startTitleMenu()
{
	intRemoveReticule();

	addBackdrop();
	// MOD (4.12. 18:30 "vom Warzone 2100 Logo muessen wir wegkommen"): kein Logo mehr; das Fenster steht mittig und enthaelt
	// oben den Titel, darunter die (eine Zeile nach unten gerutschten) Knoepfe und unten Farbe + Fraktion
	addBottomForm();
	addMenuWindowTitle(_("MAIN MENU"), MAINMENU_H, false);
	addFactionChoice(MAINMENU_IDENTITY_Y);

	const int dy = FRONTEND_BUTHEIGHT;   // eine Zeile nach unten (Platz fuer den Titel)
	addTextButton(FRONTEND_FLEETS, FRONTEND_POS1X, FRONTEND_POS1Y + dy, _("Fleets"), WBUT_TXTCENTRE);   // MOD (17.11.): Flotten-Menue
	widgSetTip(psWScreen, FRONTEND_FLEETS, _("Save your unit designs as named fleets and take them into every game mode"));
	addTextButton(FRONTEND_SINGLEPLAYER, FRONTEND_POS2X, FRONTEND_POS2Y + dy, _("Single Player"), WBUT_TXTCENTRE);
	// (30.11.) no "Multi Player" any more: the game is single player only (skirmish and its replays are under "Single Player")
	addTextButton(FRONTEND_TUTORIAL, FRONTEND_POS3X, FRONTEND_POS3Y + dy, _("Tutorial"), WBUT_TXTCENTRE);
	addTextButton(FRONTEND_OPTIONS, FRONTEND_POS4X, FRONTEND_POS4Y + dy, _("Options"), WBUT_TXTCENTRE);
	modNotifyPreviousStartCrash();   // MOD (27.11.)

	// check whether video sequences are installed
	if (seq_hasVideos())
	{
		addTextButton(FRONTEND_PLAYINTRO, FRONTEND_POS5X, FRONTEND_POS5Y + dy, _("View Intro"), WBUT_TXTCENTRE);
	}
	else
	{
		addTextButton(FRONTEND_PLAYINTRO, FRONTEND_POS5X, FRONTEND_POS5Y + dy, _("View Intro"), WBUT_TXTCENTRE | WBUT_DISABLE);
		widgSetTip(psWScreen, FRONTEND_PLAYINTRO, _("Videos are missing, download them from http://wz2100.net"));

		notifyAboutMissingVideos();
	}

	if (findLastSave())
	{
		addTextButton(FRONTEND_CONTINUE, FRONTEND_POS6X, FRONTEND_POS6Y + dy, _("Continue Last Save"), WBUT_TXTCENTRE);
	}
	else
	{
		addTextButton(FRONTEND_CONTINUE, FRONTEND_POS6X, FRONTEND_POS6Y + dy, _("Continue Last Save"), WBUT_TXTCENTRE | WBUT_DISABLE);
		widgSetTip(psWScreen, FRONTEND_CONTINUE, _("No last save available"));
	}
	addTextButton(FRONTEND_QUIT, FRONTEND_POS7X, FRONTEND_POS7Y + dy, _("Quit Game"), WBUT_TXTCENTRE);

	// MOD (Wunsch 18.11. 01:58): keine gelben Links/Schriftzuege mehr im Hauptmenue (Webseite, Spenden, Discord/IRC, Versionspruefung)
	addArtRevolutionButton();
}

void runContinue()
{
	SPinit(lastSaveMP ? LEVEL_TYPE::SKIRMISH : LEVEL_TYPE::CAMPAIGN);
	sstrcpy(saveGameName, lastSavePath.toPath(SaveGamePath_t::Extension::GAM).c_str());
	bMultiPlayer = lastSaveMP;
}

bool runTitleMenu()
{
	// MOD (17.11. 21:48): zurueck aus dem Einheiteneditor -> direkt ins Flotten-Menue
	if (modfleetdesigner::titleReturn())
	{
		changeTitleUI(std::make_shared<WzFleetTitleUI>());
		return true;
	}
	// MOD (04.12.): nach einer Schlacht der Eroberungskarte zurueck auf die Karte (Sieg: Sektor gehoert jetzt dem Projekt)
	if (modconquest::titleReturn())
	{
		changeTitleUI(std::make_shared<WzConquestTitleUI>());
		return true;
	}
	// MOD (04.12.): zurueck von der leeren Testkarte -> wieder ins Tutorial-Menue
	if (modtestmap::titleReturn())
	{
		changeTitleMode(TUTORIAL);
		return true;
	}
	// MOD (28.11.): zurueck vom Testgelaende -> wieder in den Einheiten-Designer, der Entwurf steht noch da
	if (modunittest::titleReturn())
	{
		changeTitleUI(std::make_shared<WzUnitDesignTitleUI>(modunittest::returnFleet(), true));
		return true;
	}
	// MOD (16.11. 18:00): waehrend das grosse Fraktionssymbol laeuft, ist das Menue ausgeblendet; ein Klick oder Esc beendet es sofort
	if (modfaction::splashActive())
	{
		if (mousePressed(MOUSE_LMB) || mousePressed(MOUSE_RMB) || keyPressed(KEY_ESC) || keyPressed(KEY_RETURN) || keyPressed(KEY_SPACE))
		{
			inputLoseFocus();   // der Klick soll nicht noch einen Menuepunkt ausloesen
			modfaction::endSplash();
		}
		return true;
	}
	WidgetTriggers const &triggers = widgRunScreen(psWScreen);
	unsigned id = triggers.empty() ? 0 : triggers.front().widget->id; // Just use first click here, since the next click could be on another menu.

	switch (id)
	{
	case FRONTEND_QUIT:
		changeTitleMode(QUIT);
		break;
	case FRONTEND_SINGLEPLAYER:
		changeTitleMode(SINGLE);
		break;
	case FRONTEND_OPTIONS:
		changeTitleUI(std::make_shared<WzOptionsTitleUI>(wzTitleUICurrent));
		break;
	case FRONTEND_TUTORIAL:
		changeTitleMode(TUTORIAL);
		break;
	case FRONTEND_PLAYINTRO:
		changeTitleMode(SHOWINTRO);
		break;
	case FRONTEND_HYPERLINK:
		runHyperlink();
		break;
	case FRONTEND_UPGRDLINK:
		runUpgrdHyperlink();
		break;
	case FRONTEND_DONATELINK:
		rundonatelink();
		break;
	case FRONTEND_CHATLINK:
		runchatlink();
		break;
	case FRONTEND_CONTINUE:
		runContinue();
		changeTitleMode(LOADSAVEGAME);
		break;
	case FRONTEND_FLEETS:   // MOD (17.11.)
		changeTitleUI(std::make_shared<WzFleetTitleUI>());
		break;
	case FRONTEND_ARGRAPHICS:   // MOD (18.11.): Grafik Standard / Art Revolution
		modargfx::toggle(false);
		widgSetString(psWScreen, FRONTEND_ARGRAPHICS, artRevolutionLabel().c_str());
		break;
	case FRONTEND_FACTION_0:
	case FRONTEND_FACTION_1:
	case FRONTEND_FACTION_2:
	case FRONTEND_FACTION_3:
	case FRONTEND_FACTION_4:
		war_setPlayerFaction(static_cast<int>(id - FRONTEND_FACTION_0));
		war_SetSPcolor(static_cast<int8_t>(modfactech::factionColour(static_cast<int>(id - FRONTEND_FACTION_0))));   // MOD (17.11.): Originalfarbe der Fraktion voreinstellen
		modfaction::splash(static_cast<int>(id - FRONTEND_FACTION_0));   // MOD: grosses Symbol + Fraktions-Klang
		refreshFactionChoice();
		break;

	default:
		break;
	}

	return true;
}

void displayTitleMenu()
{
	if (!modfaction::splashActive())   // MOD (16.11. 18:00): Menue waehrend des grossen Fraktionssymbols ausblenden
	{
		widgDisplayScreen(psWScreen); // show the widgets currently running
	}
	modfaction::drawSplash();     // MOD: grosses Fraktionssymbol nach dem Anklicken (ueber allem)
}


// ////////////////////////////////////////////////////////////////////////////
// Tutorial Menu
void startTutorialMenu()
{
	addBackdrop();
	addTopForm(false);
	addBottomForm();
	addMenuWindowTitle(_("TUTORIALS"), 6 * FRONTEND_BUTHEIGHT, true);   // (4.12.) Titel oben im Fenster, Fenster nur so hoch wie noetig

	addTextButton(FRONTEND_TUTORIAL, FRONTEND_POS3X, FRONTEND_POS3Y, _("Tutorial"), WBUT_TXTCENTRE);
	addTextButton(FRONTEND_FASTPLAY, FRONTEND_POS4X, FRONTEND_POS4Y, _("Fast Play"), WBUT_TXTCENTRE);
	// (Nutzer 04.12. 19:49) leere, helle Testkarte zum Zeigen von Vorlagen (setzen per Cheat)
	addTextButton(FRONTEND_TESTMAP, FRONTEND_POS5X, FRONTEND_POS5Y, _("Test"), WBUT_TXTCENTRE);
	widgSetTip(psWScreen, FRONTEND_TESTMAP, _("Empty, bright test map: no enemy, everything revealed, full power and technology"));
	// TRANSLATORS: "Return", in this context, means "return to previous screen/menu"
	addMultiBut(psWScreen, FRONTEND_BOTFORM, FRONTEND_QUIT, 10, 10, 30, 29, P_("menu", "Return"), IMAGE_RETURN, IMAGE_RETURN_HI, IMAGE_RETURN_HI);
}

bool runTutorialMenu()
{
	WidgetTriggers const &triggers = widgRunScreen(psWScreen);
	unsigned id = triggers.empty() ? 0 : triggers.front().widget->id; // Just use first click here, since the next click could be on another menu.

	switch (id)
	{
	case FRONTEND_TUTORIAL:
		SPinit(LEVEL_TYPE::CAMPAIGN);
		sstrcpy(aLevelName, TUTORIAL_LEVEL);
		changeTitleMode(STARTGAME);
		break;

	case FRONTEND_FASTPLAY:
		SPinit(LEVEL_TYPE::CAMPAIGN);
		sstrcpy(aLevelName, "FASTPLAY");
		changeTitleMode(STARTGAME);
		break;

	case FRONTEND_TESTMAP:
	{
		std::string err;
		if (!modtestmap::launch(err)) { debug(LOG_ERROR, "Testkarte: %s", err.c_str()); }
		return true;
	}

	case FRONTEND_QUIT:
		changeTitleMode(TITLE);
		break;

	default:
		break;
	}

	// If close button pressed then return from this menu.
	if (CancelPressed())
	{
		changeTitleMode(TITLE);
	}

	return true;
}

void displayTutorialMenu()
{
	widgDisplayScreen(psWScreen);						// show the widgets currently running
}


// ////////////////////////////////////////////////////////////////////////////
// Single Player Menu
void startSinglePlayerMenu()
{
	challengeActive = false;
	challengeFileName = "";
	addBackdrop();
	addTopForm(false);
	addBottomForm();
	addMenuWindowTitle(_("SINGLE PLAYER"), FRONTEND_BOTFORMH, true);   // (4.12.) Titel oben, Knoepfe eine Zeile tiefer

	const int dy = FRONTEND_BUTHEIGHT;
	addTextButton(FRONTEND_CONQUEST, FRONTEND_POS1X, FRONTEND_POS1Y + dy, _("Conquest"), WBUT_TXTCENTRE);   // MOD (04.12.): Eroberungskarte
	widgSetTip(psWScreen, FRONTEND_CONQUEST, _("Conquest map of the western United States in the style of the intro videos"));
	addTextButton(FRONTEND_NEWGAME,  FRONTEND_POS2X, FRONTEND_POS2Y + dy, _("New Campaign") , WBUT_TXTCENTRE);
	addTextButton(FRONTEND_SKIRMISH, FRONTEND_POS3X, FRONTEND_POS3Y + dy, _("Start Skirmish Game"), WBUT_TXTCENTRE);
	addTextButton(FRONTEND_CHALLENGES, FRONTEND_POS4X, FRONTEND_POS4Y + dy, _("Challenges"), WBUT_TXTCENTRE);
	addTextButton(FRONTEND_LOADGAME_MISSION, FRONTEND_POS5X, FRONTEND_POS5Y + dy, _("Load Campaign Game"), WBUT_TXTCENTRE);
	addTextButton(FRONTEND_LOADGAME_SKIRMISH, FRONTEND_POS6X, FRONTEND_POS6Y + dy, _("Load Skirmish Game"), WBUT_TXTCENTRE);
	addTextButton(FRONTEND_REPLAY, FRONTEND_POS7X,FRONTEND_POS7Y + dy, _("View Skirmish Replay"), WBUT_TXTCENTRE);
	addMultiBut(psWScreen, FRONTEND_BOTFORM, FRONTEND_QUIT, 10, 10, 30, 29, P_("menu", "Return"), IMAGE_RETURN, IMAGE_RETURN_HI, IMAGE_RETURN_HI);
	// MOD (18.11.): kein gelber Hinweis-Link "Campaign videos are missing" mehr
}

static void loadOK()
{
	if (strlen(sRequestResult))
	{
		sstrcpy(saveGameName, sRequestResult);
		changeTitleMode(LOADSAVEGAME);
	}
}

void SPinit(LEVEL_TYPE gameType)
{
	uint8_t playercolor;

	NetPlay.bComms = false;
	bMultiPlayer = false;
	bMultiMessages = false;
	game.type = gameType;
	game.techLevel = 1;	// MOD: ein Spiel startet in jeder Spielart auf derselben Technikstufe (nicht vom letzten Gefecht uebernommen)
	NET_InitPlayers();
	NetPlay.players[0].allocated = true;
	NetPlay.players[0].autoGame = false;
	NetPlay.players[0].difficulty = AIDifficulty::HUMAN;
	NetPlay.players[0].faction = static_cast<FactionID>(war_getPlayerFaction());	// MOD: the faction chosen in the main menu
	game.maxPlayers = MAX_PLAYERS - 1;	// Currently, 0 - 10 for a total of MAX_PLAYERS
	// make sure we have a valid color choice for our SP game. Valid values are 0, 4-7
	playercolor = war_GetSPcolor();

	if (playercolor >= 1 && playercolor <= 3)
	{
		playercolor = 0;	// default is green
	}
	setPlayerColour(0, playercolor);
	game.hash.setZero();	// must reset this to zero
}

bool runSinglePlayerMenu()
{
	if (bLoadSaveUp)
	{
		if (runLoadSave(false)) // check for file name.
		{
			loadOK();
		}
	}
	else if (challengesUp)
	{
		runChallenges();
	}
	else
	{
		WidgetTriggers const &triggers = widgRunScreen(psWScreen);
		unsigned id = triggers.empty() ? 0 : triggers.front().widget->id; // Just use first click here, since the next click could be on another menu.

		switch (id)
		{
		case FRONTEND_CONQUEST:   // MOD (04.12.)
			changeTitleUI(std::make_shared<WzConquestTitleUI>());
			break;

		case FRONTEND_NEWGAME:
			ActivityManager::instance().navigateToMenu("Campaign");
			changeTitleUI(std::make_shared<WzCampaignSelectorTitleUI>(wzTitleUICurrent));
			break;

		case FRONTEND_LOADGAME_MISSION:
			SPinit(LEVEL_TYPE::CAMPAIGN);
			addLoadSave(LOAD_FRONTEND_MISSION, _("Load Campaign Saved Game"));	// change mode when loadsave returns
			break;

		case FRONTEND_LOADGAME_SKIRMISH:
			SPinit(LEVEL_TYPE::SKIRMISH);
			bMultiPlayer = true;
			addLoadSave(LOAD_FRONTEND_SKIRMISH, _("Load Skirmish Saved Game"));	// change mode when loadsave returns
			break;

		case FRONTEND_REPLAY:
			SPinit(LEVEL_TYPE::SKIRMISH);
			bMultiPlayer = true;
			addLoadSave(LOADREPLAY_FRONTEND_SKIRMISH, _("Load Skirmish Replay"));  // change mode when loadsave returns
			break;

		case FRONTEND_SKIRMISH:
			SPinit(LEVEL_TYPE::SKIRMISH);
			sstrcpy(game.map, DEFAULTSKIRMISHMAP);
			game.hash = levGetMapNameHash(game.map);
			game.maxPlayers = DEFAULTSKIRMISHMAPMAXPLAYERS;

			ingame.side = InGameSide::HOST_OR_SINGLEPLAYER;
			changeTitleUI(std::make_shared<WzMultiplayerOptionsTitleUI>(wzTitleUICurrent));
			break;

		case FRONTEND_QUIT:
			changeTitleMode(TITLE);
			break;

		case FRONTEND_CHALLENGES:
			SPinit(LEVEL_TYPE::SKIRMISH);
			addChallenges();
			break;

		case FRONTEND_HYPERLINK:
			runHyperlink();
			break;

		default:
			break;
		}

		if (CancelPressed())
		{
			changeTitleMode(TITLE);
		}
	}

	return true;
}

void displaySinglePlayerMenu()
{
	if (!bLoadSaveUp && !challengesUp)						// if save/load screen is up
	{
		widgDisplayScreen(psWScreen);						// show the widgets currently running
	}
	if (bLoadSaveUp)								// if save/load screen is up
	{
		displayLoadSave();
	}
	else if (challengesUp)
	{
		displayChallenges();
	}
}




std::vector<unsigned int> availableDisplayScalesSorted()
{
	std::vector<unsigned int> displayScales = wzAvailableDisplayScales();
	std::sort(displayScales.begin(), displayScales.end());
	return displayScales;
}

std::shared_ptr<IMAGEFILE> getFlagsImages()
{
	if (pFlagsImages == nullptr)
	{
		pFlagsImages.reset(iV_LoadImageFile("images/flags.img"));
		if (pFlagsImages == nullptr)
		{
			std::string errorMessage = astringf(_("Unable to load: %s."), "flags.img");
			if (!getLoadedMods().empty())
			{
				errorMessage += " ";
				errorMessage += _("Please remove all incompatible mods.");
			}
			debug(LOG_FATAL, "%s", errorMessage.c_str());
		}
	}
	return pFlagsImages;
}

struct TitleBitmapCache {
	WzText formattedVersionString;
	WzText modListText;
	WzText gfxBackend;
};

// ////////////////////////////////////////////////////////////////////////////
// drawing functions

// show a background picture (currently used for version and mods labels)
static void displayTitleBitmap(WZ_DECL_UNUSED WIDGET *psWidget, WZ_DECL_UNUSED UDWORD xOffset, WZ_DECL_UNUSED UDWORD yOffset)
{
	// MOD (Wunsch 18.11. 01:58): keine Schriftzuege (Version, Mod-Liste, Grafikschnittstelle) mehr am Rand des Hauptmenues
}



// ////////////////////////////////////////////////////////////////////////////
// show, well have a guess..
static void displayBigSlider(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	W_SLIDER *Slider = (W_SLIDER *)psWidget;
	int x = xOffset + psWidget->x();
	int y = yOffset + psWidget->y();

	iV_DrawImage(IntImages, IMAGE_SLIDER_BIG, x + STAT_SLD_OX, y + STAT_SLD_OY);			// draw bdrop

	int sx = (Slider->width() - 3 - Slider->barSize) * Slider->pos / std::max<int>(Slider->numStops, 1);  // determine pos.
	iV_DrawImage(IntImages, IMAGE_SLIDER_BIGBUT, x + 3 + sx, y + 3);								//draw amount
}

// ////////////////////////////////////////////////////////////////////////////
// show text written on its side.
static void displayTextAt270(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	SDWORD		fx, fy;
	W_LABEL		*psLab;

	psLab = (W_LABEL *)psWidget;

	// Any widget using displayTextAt270 must have its pUserData initialized to a (DisplayTextOptionCache*)
	assert(psWidget->pUserData != nullptr);
	DisplayTextOptionCache& cache = *static_cast<DisplayTextOptionCache*>(psWidget->pUserData);

	// TODO: Only works for single-line (not "formatted text") labels
	cache.wzText.setText(psLab->getString(), font_large);

	fx = xOffset + psWidget->x();
	fy = yOffset + psWidget->y() + cache.wzText.width();

	cache.wzText.render(fx + 2, fy + 2, WZCOL_GREY, 270.f);
	cache.wzText.render(fx, fy, WZCOL_TEXT_BRIGHT, 270.f);
}

// ////////////////////////////////////////////////////////////////////////////
// show a text option.
void displayTextOption(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	SDWORD			fx, fy, fw;
	W_BUTTON		*psBut = (W_BUTTON *)psWidget;
	bool			hilight = false;
	bool			greyOut = psWidget->UserData || (psBut->getState() & WBUT_DISABLE); // if option is unavailable.

	// Any widget using displayTextOption must have its pUserData initialized to a (DisplayTextOptionCache*)
	assert(psWidget->pUserData != nullptr);
	DisplayTextOptionCache& cache = *static_cast<DisplayTextOptionCache*>(psWidget->pUserData);

	iV_fonts fontID = cache.wzText.getFontID();
	if (fontID == font_count || cache.lastWidgetWidth != psBut->width() || cache.wzText.getText() != psBut->pText)
	{
		fontID = psBut->FontID;
	}
	cache.wzText.setText(psBut->pText, fontID);

	if (cache.wzText.width() > psBut->width())
	{
		// text would exceed the bounds of the button area
		switch (cache.overflowBehavior)
		{
			case DisplayTextOptionCache::OverflowBehavior::ShrinkFont:
				do {
					if (fontID == font_small || fontID == font_bar || fontID == font_regular || fontID == font_regular_bold)
					{
						break;
					}
					auto result = iV_ShrinkFont(fontID);
					if (!result.has_value())
					{
						break;
					}
					fontID = result.value();
					cache.wzText.setText(psBut->pText, fontID);
				} while (cache.wzText.width() > psBut->width());
				break;
			default:
				break;
		}
	}
	cache.lastWidgetWidth = psBut->width();

	if (psBut->isMouseOverWidget()) // if mouse is over text then hilight.
	{
		hilight = true;
	}

	fw = cache.wzText.width();
	fy = yOffset + psWidget->y() + (psWidget->height() - cache.wzText.lineSize()) / 2 - cache.wzText.aboveBase();

	if (psWidget->style & WBUT_TXTCENTRE)							//check for centering, calculate offset.
	{
		fx = xOffset + psWidget->x() + ((psWidget->width() - fw) / 2);
	}
	else
	{
		fx = xOffset + psWidget->x();
	}

	PIELIGHT colour;

	// MOD (Wunsch 01.12. 14:01 "alle UIs, auch das Hauptmenue, auf unser Design"): Menue-Eintraege im Flotten-Stil - helle, kuehle
	// Schrift; unter der Maus ein Lichtbalken, der zur Mitte hin aufleuchtet, mit feinen Kanten
	if (greyOut)														// unavailable
	{
		colour = modfleet::rgba(96, 108, 140);
	}
	else															// available
	{
		if (hilight)													// hilight
		{
			const int bx0 = static_cast<int>(xOffset) + psWidget->x(), bx1 = bx0 + psWidget->width();
			const int by0 = static_cast<int>(yOffset) + psWidget->y() + 2, by1 = static_cast<int>(yOffset) + psWidget->y() + psWidget->height() - 2;
			const int mid = (bx0 + bx1) / 2;
			const uint8_t a = static_cast<uint8_t>(90 + 40 * modfleet::pulse(2400));
			modfleet::hGradientBox(bx0, by0, mid, by1, modfleet::rgba(50, 130, 210, 0), modfleet::rgba(50, 130, 210, a), 10);
			modfleet::hGradientBox(mid, by0, bx1, by1, modfleet::rgba(50, 130, 210, a), modfleet::rgba(50, 130, 210, 0), 10);
			modfleet::hGradientBox(bx0, by0, mid, by0 + 1, modfleet::rgba(170, 235, 255, 0), modfleet::rgba(170, 235, 255, 200), 10);
			modfleet::hGradientBox(mid, by0, bx1, by0 + 1, modfleet::rgba(170, 235, 255, 200), modfleet::rgba(170, 235, 255, 0), 10);
			modfleet::hGradientBox(bx0, by1 - 1, mid, by1, modfleet::rgba(170, 235, 255, 0), modfleet::rgba(170, 235, 255, 160), 10);
			modfleet::hGradientBox(mid, by1 - 1, bx1, by1, modfleet::rgba(170, 235, 255, 160), modfleet::rgba(170, 235, 255, 0), 10);
			colour = modfleet::COL_TITLE;
		}
		else if (psWidget->id == FRONTEND_HYPERLINK || psWidget->id == FRONTEND_DONATELINK || psWidget->id == FRONTEND_CHATLINK) // special case for our hyperlink
		{
			colour = modfleet::COL_GOLD;
		}
		else														// don't highlight
		{
			colour = modfleet::COL_TEXT;
		}
	}

	cache.wzText.render(fx, fy, colour);

	return;
}


// ////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////
// common widgets.

W_FORM *addBackdrop()
{
	return addBackdrop(psWScreen);
}

W_FORM *addBackdrop(const std::shared_ptr<W_SCREEN> &screen)
{
	ASSERT_OR_RETURN(nullptr, screen != nullptr, "Invalid screen pointer");
	W_FORMINIT sFormInit;                              // Backdrop
	sFormInit.formID = 0;
	sFormInit.id = FRONTEND_BACKDROP;
	sFormInit.style = WFORM_PLAIN;
	sFormInit.calcLayout = LAMBDA_CALCLAYOUT_SIMPLE({
		psWidget->setGeometry((SWORD)((pie_GetVideoBufferWidth() - HIDDEN_FRONTEND_WIDTH) / 2),
							  (SWORD)((pie_GetVideoBufferHeight() - HIDDEN_FRONTEND_HEIGHT) / 2),
							  HIDDEN_FRONTEND_WIDTH - 1,
							  HIDDEN_FRONTEND_HEIGHT - 1);
	});
	sFormInit.pDisplay = displayTitleBitmap;
	sFormInit.pUserData = new TitleBitmapCache();
	sFormInit.onDelete = [](WIDGET *psWidget) {
		assert(psWidget->pUserData != nullptr);
		delete ((TitleBitmapCache *)psWidget->pUserData);
		psWidget->pUserData = nullptr;
	};

	return widgAddForm(screen, &sFormInit);
}

// ////////////////////////////////////////////////////////////////////////////
void addTopForm(bool wide)
{
	WIDGET *parent = widgGetFromID(psWScreen, FRONTEND_BACKDROP);
	ASSERT(parent != nullptr, "Unable to find FRONTEND_BACKDROP?");

	auto topForm = std::make_shared<IntFormTransparent>();
	parent->attach(topForm);
	topForm->id = FRONTEND_TOPFORM;
	if (wide)
	{
		topForm->setCalcLayout(LAMBDA_CALCLAYOUT_SIMPLE({
			psWidget->setGeometry(FRONTEND_TOPFORM_WIDEX, FRONTEND_TOPFORM_WIDEY, FRONTEND_TOPFORM_WIDEW, FRONTEND_TOPFORM_WIDEH);
		}));
	}
	else
	{
		topForm->setCalcLayout(LAMBDA_CALCLAYOUT_SIMPLE({
			psWidget->setGeometry(FRONTEND_TOPFORMX, FRONTEND_TOPFORMY, FRONTEND_TOPFORMW, FRONTEND_TOPFORMH);
		}));
	}

	// MOD (4.12. 18:30 "vom Warzone 2100 Logo muessen wir wegkommen"): kein Logo mehr - die (leere) Kopfleiste bleibt fuer die Untermenues
}

// ////////////////////////////////////////////////////////////////////////////
void addBottomForm(bool wide)
{
	WIDGET *parent = widgGetFromID(psWScreen, FRONTEND_BACKDROP);

	auto botForm = std::make_shared<IntFormAnimated>();
	parent->attach(botForm);
	botForm->id = FRONTEND_BOTFORM;

	if (wide)
	{
		botForm->setCalcLayout(LAMBDA_CALCLAYOUT_SIMPLE({
			psWidget->setGeometry(FRONTEND_BOTFORM_WIDEX, FRONTEND_BOTFORM_WIDEY, FRONTEND_BOTFORM_WIDEW, FRONTEND_BOTFORM_WIDEH);
		}));
	}
	else
	{
		botForm->setCalcLayout(LAMBDA_CALCLAYOUT_SIMPLE({
			psWidget->setGeometry(FRONTEND_BOTFORMX, FRONTEND_BOTFORMY, FRONTEND_BOTFORMW, FRONTEND_BOTFORMH);
		}));
	}
}

// ////////////////////////////////////////////////////////////////////////////
void addText(UDWORD id, UDWORD PosX, UDWORD PosY, const char *txt, UDWORD formID)
{
	WIDGET *parent = widgGetFromID(psWScreen, formID);
	ASSERT(parent != nullptr, "Unable to find formID: %" PRIu32, formID);

	auto label = std::make_shared<W_LABEL>();
	parent->attach(label);
	label->id = id;
	label->setGeometry(PosX, PosY, MULTIOP_READY_WIDTH, FRONTEND_BUTHEIGHT);
	label->setTextAlignment(WLAB_ALIGNCENTRE);
	label->setFont(font_small, WZCOL_TEXT_BRIGHT);
	label->setString(txt);
}

// ////////////////////////////////////////////////////////////////////////////
std::shared_ptr<W_LABEL> addSideText(WIDGET* psParent, UDWORD id, UDWORD PosX, UDWORD PosY, const char *txt)
{
	ASSERT_OR_RETURN(nullptr, psParent != nullptr, "Invalid parent");

	W_LABINIT sLabInit;

	sLabInit.formID = 0;
	sLabInit.id = id;
	sLabInit.x = (short) PosX;
	sLabInit.y = (short) PosY;
	sLabInit.width = 30;
	sLabInit.height = FRONTEND_BOTFORMH;

	sLabInit.FontID = font_large;

	sLabInit.pDisplay = displayTextAt270;
	sLabInit.pText = WzString::fromUtf8(txt);
	sLabInit.pUserData = new DisplayTextOptionCache();
	sLabInit.onDelete = [](WIDGET *psWidget) {
		assert(psWidget->pUserData != nullptr);
		delete static_cast<DisplayTextOptionCache *>(psWidget->pUserData);
		psWidget->pUserData = nullptr;
	};

	auto psLabel = std::make_shared<W_LABEL>(&sLabInit);
	psLabel->setTransparentToClicks(true);
	psLabel->setTransparentToMouse(true);
	psParent->attach(psLabel);
	return psLabel;
}

W_LABEL *addSideText(const std::shared_ptr<W_SCREEN> &psScreen, UDWORD formId, UDWORD id, UDWORD PosX, UDWORD PosY, const char *txt)
{
	ASSERT_OR_RETURN(nullptr, psScreen != nullptr, "Invalid screen pointer");

	WIDGET *psParent = widgGetFromID(psScreen, formId);
	return addSideText(psParent, id, PosX, PosY, txt).get();
}

W_LABEL *addSideText(UDWORD id, UDWORD PosX, UDWORD PosY, const char *txt)
{
	return addSideText(psWScreen, FRONTEND_BACKDROP, id, PosX, PosY, txt);
}

// ////////////////////////////////////////////////////////////////////////////
static std::shared_ptr<W_BUTTON> makeTextButton(UDWORD id, const std::string &txt, unsigned int style, optional<unsigned int> minimumWidth)
{
	W_BUTINIT sButInit;

	sButInit.formID = FRONTEND_BOTFORM;
	sButInit.id = id;

	// Align
	sButInit.FontID = font_large;
	if (!(style & WBUT_TXTCENTRE))
	{
		auto textWidth = iV_GetTextWidth(txt.c_str(), sButInit.FontID);
		sButInit.width = (short)std::max<unsigned int>(minimumWidth.value_or(0), textWidth);
	}
	else
	{
		sButInit.style |= WBUT_TXTCENTRE;
	}

	// Enable right clicks
	if (style & WBUT_SECONDARY)
	{
		sButInit.style |= WBUT_SECONDARY;
	}

	sButInit.UserData = (style & WBUT_DISABLE); // store disable state
	auto pUserData = new DisplayTextOptionCache();
	pUserData->overflowBehavior = DisplayTextOptionCache::OverflowBehavior::ShrinkFont;
	sButInit.pUserData = pUserData;
	sButInit.onDelete = [](WIDGET *psWidget) {
		assert(psWidget->pUserData != nullptr);
		delete static_cast<DisplayTextOptionCache *>(psWidget->pUserData);
		psWidget->pUserData = nullptr;
	};

	sButInit.height = FRONTEND_BUTHEIGHT;
	sButInit.pDisplay = displayTextOption;
	sButInit.pText = txt.c_str();

	auto button = std::make_shared<W_BUTTON>(&sButInit);
	// Disable button
	if (style & WBUT_DISABLE)
	{
		button->setState(WBUT_DISABLE);
	}

	return button;
}

std::shared_ptr<W_BUTTON> addTextButton(UDWORD id,  UDWORD PosX, UDWORD PosY, const std::string &txt, unsigned int style)
{
	auto button = makeTextButton(id, txt, style);
	if (style & WBUT_TXTCENTRE)
	{
		button->setGeometry(PosX, PosY, FRONTEND_BUTWIDTH, button->height());
	}
	else
	{
		button->move(PosX + 35, PosY);
	}

	WIDGET *parent = widgGetFromID(psWScreen, FRONTEND_BOTFORM);
	ASSERT(parent != nullptr, "Unable to find FRONTEND_BOTFORM?");
	parent->attach(button);
	return button;
}

W_BUTTON * addSmallTextButton(UDWORD id,  UDWORD PosX, UDWORD PosY, const char *txt, unsigned int style)
{
	W_BUTINIT sButInit;

	sButInit.formID = FRONTEND_BOTFORM;
	sButInit.id = id;
	sButInit.x = (short)PosX;
	sButInit.y = (short)PosY;

	// Align
	if (!(style & WBUT_TXTCENTRE))
	{
		sButInit.width = (uint16_t)(iV_GetTextWidth(txt, font_small)) + 4;
		sButInit.x += 35;
	}
	else
	{
		sButInit.style |= WBUT_TXTCENTRE;
		sButInit.width = FRONTEND_BUTWIDTH;
	}

	// Enable right clicks
	if (style & WBUT_SECONDARY)
	{
		sButInit.style |= WBUT_SECONDARY;
	}

	sButInit.UserData = (style & WBUT_DISABLE); // store disable state
	sButInit.pUserData = new DisplayTextOptionCache();
	sButInit.onDelete = [](WIDGET *psWidget) {
		assert(psWidget->pUserData != nullptr);
		delete static_cast<DisplayTextOptionCache *>(psWidget->pUserData);
		psWidget->pUserData = nullptr;
	};

	sButInit.height = FRONTEND_BUTHEIGHT;
	sButInit.pDisplay = displayTextOption;
	sButInit.FontID = font_small;
	sButInit.pText = txt;
	W_BUTTON * pButton = widgAddButton(psWScreen, &sButInit);

	// Disable button
	if (style & WBUT_DISABLE)
	{
		widgSetButtonState(psWScreen, id, WBUT_DISABLE);
	}
	return pButton;
}

// ////////////////////////////////////////////////////////////////////////////
static std::shared_ptr<W_SLIDER> makeFESlider(UDWORD id, UDWORD parent, UDWORD stops, UDWORD pos)
{
	W_SLDINIT sSldInit;
	sSldInit.formID		= parent;
	sSldInit.id			= id;
	sSldInit.width		= iV_GetImageWidth(IntImages, IMAGE_SLIDER_BIG);
	sSldInit.height		= iV_GetImageHeight(IntImages, IMAGE_SLIDER_BIG);
	sSldInit.numStops	= (UBYTE) stops;
	sSldInit.barSize	= iV_GetImageHeight(IntImages, IMAGE_SLIDER_BIG);
	sSldInit.pos		= (UBYTE) pos;
	sSldInit.pDisplay	= displayBigSlider;
	sSldInit.pCallback  = intUpdateQuantitySlider;

	auto slider = std::make_shared<W_SLIDER>(&sSldInit);
	return slider;
}

std::shared_ptr<W_SLIDER> addFESlider(UDWORD id, UDWORD parent, UDWORD x, UDWORD y, UDWORD stops, UDWORD pos)
{
	auto slider = makeFESlider(id, parent, stops, pos);
	slider->move(x, y);
	widgGetFromID(psWScreen, parent)->attach(slider);
	return slider;
}

// ////////////////////////////////////////////////////////////////////////////
// Change Mode
void changeTitleMode(tMode mode)
{
	changeTitleUI(std::make_shared<WzOldTitleUI>(mode));
}

// ////////////////////////////////////////////////////////////////////////////
// Handling Screen Size Changes

#define DISPLAY_SCALE_PROMPT_TAG_PREFIX		"displayscale::prompt::"
#define DISPLAY_SCALE_PROMPT_INCREASE_TAG	DISPLAY_SCALE_PROMPT_TAG_PREFIX "increase"
#define WZ_SUGGESTED_MAX_LOGICAL_SCREEN_SIZE_DIMENSION 1440
static unsigned int lastProcessedDisplayScale = 0;
static int lastProcessedScreenWidth = 0;
static int lastProcessedScreenHeight = 0;

/* Tell the frontend when the screen has been resized */
void frontendScreenSizeDidChange(int oldWidth, int oldHeight, int newWidth, int newHeight)
{
	// NOTE:
	// By setting the appropriate calcLayout functions on all interface elements,
	// they should automatically recalculate their layout on screen resize.
	if (wzTitleUICurrent)
	{
		std::shared_ptr<WzTitleUI> current = wzTitleUICurrent;
		current->screenSizeDidChange(oldWidth, oldHeight, newWidth, newHeight);
	}

	// Determine if there should be a prompt to increase display scaling
	const unsigned int currentDisplayScale = wzGetCurrentDisplayScale();
	if ((newWidth >= oldWidth && newHeight >= oldHeight)
		&& (lastProcessedScreenWidth != newWidth || lastProcessedScreenHeight != newHeight) // filter out duplicate events
		&& (lastProcessedDisplayScale == 0 || lastProcessedDisplayScale == currentDisplayScale)	// filter out duplicate events & display-scale-only changes
		&& (newWidth >= WZ_SUGGESTED_MAX_LOGICAL_SCREEN_SIZE_DIMENSION || newHeight >= WZ_SUGGESTED_MAX_LOGICAL_SCREEN_SIZE_DIMENSION))
	{
		unsigned int suggestedDisplayScale = wzGetSuggestedDisplayScaleForCurrentWindowSize(WZ_SUGGESTED_MAX_LOGICAL_SCREEN_SIZE_DIMENSION);
		// MOD (Wunsch 18.11. 01:20 "das ganze Fenster und UI ist viel zu klein - die PS1-Variante wirkt besser"): Einblendungen sind seit 16.11.
		// abgeschaltet, die Frage nach dem groesseren Anzeigemassstab kam deshalb nie. Jetzt wird der vorgeschlagene Massstab direkt eingestellt
		// (bei 1920 x 1080: 150 %), solange "Anzeigemassstab automatisch" an ist (Standard) - der Spieler muss nichts einstellen.
		if (suggestedDisplayScale > currentDisplayScale && war_getAutoAdjustDisplayScale())
		{
			const unsigned int wanted = suggestedDisplayScale;
			wzAsyncExecOnMainThread([wanted]() {
				if (wanted <= wzGetCurrentDisplayScale()) { return; }
				const unsigned int prior = war_GetDisplayScale();
				war_SetDisplayScale(wanted);
				if (!wzChangeDisplayScale(wanted)) { war_SetDisplayScale(prior); }
				else { debug(LOG_INFO, "MOD: Anzeigemassstab automatisch auf %u%% gestellt", wanted); }
			});
		}
		else if ((suggestedDisplayScale > currentDisplayScale)
			&& !hasNotificationsWithTag(DISPLAY_SCALE_PROMPT_INCREASE_TAG, NotificationScope::DISPLAYED_ONLY))
		{
			cancelOrDismissNotificationIfTag([](const std::string& tag) {
				return (tag.rfind(DISPLAY_SCALE_PROMPT_TAG_PREFIX, 0) == 0);
			});

			WZ_Notification notification;
			notification.duration = 0;
			notification.contentTitle = _("Increase Game Display Scale?");
			std::string contextText = "\n";
			contextText += _("With your current resolution & display scale settings, the game's user interface may appear small, and the game perspective may appear distorted.");
			contextText += "\n\n";
			contextText += _("You can fix this by increasing the game's Display Scale setting.");
			contextText += "\n\n";
			contextText += astringf(_("Would you like to increase the game's Display Scale to: %u%%?"), suggestedDisplayScale);
			notification.contentText = contextText;
			notification.action = WZ_Notification_Action(_("Increase Display Scale"), [](const WZ_Notification&) {
				// Determine maximum display scale for current window size
				unsigned int desiredDisplayScale = wzGetSuggestedDisplayScaleForCurrentWindowSize(WZ_SUGGESTED_MAX_LOGICAL_SCREEN_SIZE_DIMENSION);
				if (desiredDisplayScale == wzGetCurrentDisplayScale())
				{
					// nothing to do now
					return;
				}

				// Store the new display scale
				auto priorDisplayScale = war_GetDisplayScale();
				war_SetDisplayScale(desiredDisplayScale);

				if (wzChangeDisplayScale(desiredDisplayScale))
				{
					WZ_Notification completed_notification;
					completed_notification.duration = 6 * GAME_TICKS_PER_SEC;
					completed_notification.contentTitle = astringf(_("Display Scale Increased to: %u%%"), desiredDisplayScale);
					std::string contextText = _("You can adjust the Display Scale at any time in the Video Options menu.");
					completed_notification.contentText = contextText;
					completed_notification.tag = DISPLAY_SCALE_PROMPT_TAG_PREFIX "completed";
					addNotification(completed_notification, WZ_Notification_Trigger::Immediate());
				}
				else
				{
					// failed to change display scale - restore the prior setting
					war_SetDisplayScale(priorDisplayScale);
				}
			});
			notification.onDismissed = [](const WZ_Notification&, WZ_Notification_Dismissal_Reason reason) {
				if (reason != WZ_Notification_Dismissal_Reason::USER_DISMISSED) { return; }
				WZ_Notification dismissed_notification;
				dismissed_notification.duration = 0;
				dismissed_notification.contentTitle = _("Tip: Adjusting Display Scale");
				std::string contextText = _("You can adjust the Display Scale at any time in the Video Options menu.");
				dismissed_notification.contentText = contextText;
				dismissed_notification.tag = DISPLAY_SCALE_PROMPT_TAG_PREFIX "dismissed_info";
				dismissed_notification.displayOptions = WZ_Notification_Display_Options::makeOneTime("displayscale::tip");
				addNotification(dismissed_notification, WZ_Notification_Trigger::Immediate());
			};
			notification.tag = DISPLAY_SCALE_PROMPT_INCREASE_TAG;
			notification.displayOptions = WZ_Notification_Display_Options::makeIgnorable("displayscale::prompt_increase", 4);

			addNotification(notification, WZ_Notification_Trigger(GAME_TICKS_PER_SEC * 2));
		}
	}
	lastProcessedDisplayScale = currentDisplayScale;
	lastProcessedScreenWidth = newWidth;
	lastProcessedScreenHeight = newHeight;
}

// To be called from frontendShutdown(), which for some reason is in init.cpp...
void frontendIsShuttingDown()
{
	std::weak_ptr<IMAGEFILE> pFlagsImagesWeak(pFlagsImages);
	pFlagsImages.reset();
	ASSERT(pFlagsImagesWeak.expired(), "A reference to the flags.img IMAGEFILE still exists!");
}
