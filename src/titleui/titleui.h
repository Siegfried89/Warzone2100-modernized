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
/** \file
 *  The various title screen UIs go here.
 */

#ifndef __INCLUDED_SRC_TITLEUI_TITLEUI_H__
#define __INCLUDED_SRC_TITLEUI_TITLEUI_H__

// tMode
#include "../frontend.h"
// TITLECODE
#include "../wrappers.h"

#include <memory>
#include <functional>
#include <string>
#include <vector>

// Regarding construction vs. start():
// This allows a reference to the parent to be held for a stack-like effect.
class WzTitleUI : public std::enable_shared_from_this<WzTitleUI>
{
public:
	virtual ~WzTitleUI();
	virtual void start() = 0;
	// NOTE! When porting, add screen_disableMapPreview(); if relevant!
	virtual TITLECODE run() = 0;
	virtual void render() = 0;
	virtual void screenSizeDidChange(unsigned int oldWidth, unsigned int oldHeight, unsigned int newWidth, unsigned int newHeight);
};

// Pointer to the current UI. Dynamic allocation helps with the encapsulation.
extern std::shared_ptr<WzTitleUI> wzTitleUICurrent;

void changeTitleUI(std::shared_ptr<WzTitleUI> ui);

// - old.cpp -
class WzOldTitleUI: public WzTitleUI
{
public:
	WzOldTitleUI(tMode mode);
	virtual void start() override;
	virtual TITLECODE run() override;
	virtual void render() override;
	virtual void screenSizeDidChange(unsigned int oldWidth, unsigned int oldHeight, unsigned int newWidth, unsigned int newHeight) override;
private:
	tMode mode;
};

// - multiint.cpp (defined in titleui/multiplayer.h) -
class WzMultiplayerOptionsTitleUI;

// - multilimit.cpp -
class WzMultiLimitTitleUI: public WzTitleUI
{
public:
	WzMultiLimitTitleUI(std::shared_ptr<WzMultiplayerOptionsTitleUI> parent);
	virtual void start() override;
	virtual TITLECODE run() override;
	virtual void render() override;
private:
	// The parent WzMultiplayerOptionsTitleUI to return to.
	std::shared_ptr<WzMultiplayerOptionsTitleUI> parent;
};

// - msgbox.cpp -
class WzMsgBoxTitleUI: public WzTitleUI
{
public:
	WzMsgBoxTitleUI(WzString title, WzString text, std::shared_ptr<WzTitleUI> next);
	virtual void start() override;
	virtual TITLECODE run() override;
	virtual void render() override;
private:
	WzString title;
	WzString text;
	// Where to go after the user has acknowledged.
	std::shared_ptr<WzTitleUI> next;
};

#define WZ_MSGBOX_TUI_LEAVE 4597000

// - modfleets.cpp - MOD (Wunsch 17.11.): Flotten im Hauptmenue (benannte Sammlungen gespeicherter Entwuerfe, fuer alle Spielarten)
class WzFleetTitleUI: public WzTitleUI
{
public:
	WzFleetTitleUI();
	virtual void start() override;
	virtual TITLECODE run() override;
	virtual void render() override;
private:
	void build();
	void buildBody();   // MOD (04.12.): build() = buildBody() + Rueckfrage darueber
	int selected = 0;
	int page = 0;
};

// - modfleets.cpp - MOD (Wunsch 23.11. 17:55): Rumpf-Baukasten als reines Menue-Werkzeug (kein Spielstart); next = zurueck dorthin
class WzHullForgeTitleUI: public WzTitleUI
{
public:
	explicit WzHullForgeTitleUI(std::shared_ptr<WzTitleUI> next);
	virtual void start() override;
	virtual TITLECODE run() override;
	virtual void render() override;
private:
	std::shared_ptr<WzTitleUI> next;
};

// - modconquest.cpp - MOD (Wunsch 01.12./04.12.): Eroberungskarte (Feldzug) im Stil der Karte aus den Intro-Videos, zuerst Westamerika
namespace modconquestui { void shutdown(); }   // Kartentexturen freigeben (frontendShutdown)
class WzConquestTitleUI: public WzTitleUI
{
public:
	WzConquestTitleUI();
	~WzConquestTitleUI();
	virtual void start() override;
	virtual TITLECODE run() override;
	virtual void render() override;
private:
	struct Texts;
	std::unique_ptr<Texts> texts;
	UDWORD startTime = 0, selectTime = 0;
	int selected = -1, textsFor = -2;
	int topoMode = 0;             // (05.12. M5) Kartendarstellung: Mosaik, Relief, Hoehe, kombiniert, nur Besitz, Rohstoffe, Untergrund
	bool showOwners = true, drawing = false;
	int zoomSector = -1;          // Zoom in den Sektor vor der Schlacht (wie im Video nach dem Klick)
	UDWORD zoomStart = 0;
};

// - modfleets.cpp - MOD (Wunsch 18.11. 00:51): Einheiteneditor direkt im Hauptmenue (ohne Karte, alle Teile frei); speichert in die Flotte
namespace modfleetsui
{
void shutdown();
/// (04.12.) Flotten-Menue von der Eroberungskarte geoeffnet: "Zurueck" fuehrt dorthin
void returnToConquest(bool on);
void leave();
/// (04.12.) 3D-Vorschau einer Vorlage (Feldzug: Einheitenkarten)
bool drawUnitPreview(const std::string &body, const std::string &prop, const std::vector<std::string> &turrets, int x0, int y0, int x1, int y1);
}   // MOD (18.11.): Flotten-Sinnbilder freigeben (frontendShutdown)

class WzUnitDesignTitleUI: public WzTitleUI
{
public:
	explicit WzUnitDesignTitleUI(int fleetIndex, bool keepDesign = false);   // keepDesign: zurueck vom Testgelaende (Entwurf bleibt)
	virtual void start() override;
	virtual TITLECODE run() override;
	virtual void render() override;
private:
	void build();
	int fleet = 0;
};

#endif
