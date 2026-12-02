// SPDX-License-Identifier: GPL-2.0-or-later

/*
	This file is part of Warzone 2100.
	Copyright (C) 1999-2004  Eidos Interactive
	Copyright (C) 2005-2026  Warzone 2100 Project (https://github.com/Warzone2100)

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
/** @file
 *  Interface defines/externs for warzone frontend.
 */

#ifndef __INCLUDED_SRC_MULTIINT_H__
#define __INCLUDED_SRC_MULTIINT_H__

#include "lib/ivis_opengl/ivisdef.h"
#include "lib/netplay/netplay.h"
#include "lib/widget/widgbase.h"
#include "lib/widget/form.h"
#include "lib/widget/button.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <set>
#include "lib/framework/wzstring.h"
#include "lib/framework/loading_task_fwd.h"
#include "titleui/multiplayer.h"
#include "faction.h"

#define MAX_LEN_AI_NAME   40
#define AI_CUSTOM        127
#define AI_OPEN           -2
#define AI_CLOSED         -1
#define AI_NOT_FOUND     -99
#define DEFAULT_SKIRMISH_AI_SCRIPT_NAME "nexus.js"

// WzMultiplayerOptionsTitleUI is in titleui.h to prevent dependency explosions

struct WzMultiButton : public W_BUTTON
{
	WzMultiButton() : W_BUTTON() {}

	void display(int xOffset, int yOffset) override;

	AtlasImage imNormal;
	AtlasImage imDown;
	unsigned doHighlight;
	unsigned tc;
	uint8_t alpha = 255;
	unsigned downStateMask = WBUT_DOWN | WBUT_LOCK | WBUT_CLICKLOCK;
	unsigned greyStateMask = WBUT_DISABLE;
	optional<bool> drawBlueBorder;
};

void calcBackdropLayoutForMultiplayerOptionsTitleUI(WIDGET *psWidget);
void readAIs();	///< step 1, load AI definition files
void loadMultiScripts();	///< step 2, load the actual AI scripts

/// The settings file whose "scripts" group (extra / rules scripts) the current game was started with, and the
/// directory those scripts are in: a --skirmish test or --autohost configuration. Both empty for other games.
/// Recorded in savegames, so that a loaded game runs the same scripts.
const WzString &getLaunchScriptsIni();
const WzString &getLaunchScriptsPath();
/// Set by a savegame load: the next loadMultiScripts uses these when the game was not itself launched with them.
void setRestoredLaunchScripts(const WzString &ini, const WzString &path);
const char *getAIName(int player);	///< only run this -after- readAIs() is called
const std::vector<WzString> getAINames();
int matchAIbyName(const char* name);	///< only run this -after- readAIs() is called

struct AIDATA
{
	AIDATA() : name{0}, js{0}, tip{0}, difficultyTips{0}, assigned(0) {}
	char name[MAX_LEN_AI_NAME];
	char js[MAX_LEN_AI_NAME];
	char tip[255 + 128];            ///< may contain optional AI tournament data
	char difficultyTips[5][255];    ///< optional difficulty level info
	int assigned;                   ///< How many AIs have we assigned of this type
};
const std::vector<AIDATA>& getAIData();

struct MultiplayOptionsLocked
{
	bool scavengers;
	bool alliances;
	bool teams;
	bool power;
	bool difficulty;
	bool ai;
	bool position;
	bool bases;
	bool spectators;
	bool name;
	bool readybeforefull;
	bool cheats;

	bool operator==(const MultiplayOptionsLocked& other) const
	{
		return scavengers == other.scavengers
			&& alliances == other.alliances
			&& teams == other.teams
			&& power == other.power
			&& difficulty == other.difficulty
			&& ai == other.ai
			&& position == other.position
			&& bases == other.bases
			&& spectators == other.spectators
			&& name == other.name
			&& readybeforefull == other.readybeforefull
			&& cheats == other.cheats;
	}
};
const MultiplayOptionsLocked& getLockedOptions();
bool updateLockedOptionsFromHost(const MultiplayOptionsLocked& newOpts);



bool isPlayerHostOrAdmin(uint32_t playerIdx);

void printBlindModeHelpMessagesToConsole();

/**
 * Checks if all players are on the same team. If so, return that team; if not, return -1;
 * if there are no players, return team MAX_PLAYERS.
 */
int allPlayersOnSameTeam(int except);

bool multiplayPlayersCanCheckReady();
bool multiplayPlayersShouldCheckReady();
void handlePossiblePlayersShouldCheckReadyChange(bool previousPlayersShouldCheckReadyValue);

bool multiplayPlayersReady();
bool multiplayIsStartingGame();

bool sendReadyRequest(UBYTE player, bool bReady);

/**
 * Updates structure limit flags. Flags indicate which structures are disabled.
 */
void updateStructureDisabledFlags();


std::shared_ptr<W_BUTTON> addMultiBut(WIDGET &parent, UDWORD id, UDWORD x, UDWORD y, UDWORD width, UDWORD height, const char *tipres, UDWORD norm, UDWORD down, UDWORD hi, unsigned tc = MAX_PLAYERS, uint8_t alpha = 255);
/**
 * @deprecated use `addMultiBut(WIDGET &parent, UDWORD id, UDWORD x, UDWORD y, UDWORD width, UDWORD height, const char *tipres, UDWORD norm, UDWORD down, UDWORD hi, unsigned tc = MAX_PLAYERS, uint8_t alpha = 255)` instead
 **/
std::shared_ptr<W_BUTTON> addMultiBut(const std::shared_ptr<W_SCREEN> &screen, UDWORD formid, UDWORD id, UDWORD x, UDWORD y, UDWORD width, UDWORD height, const char *tipres, UDWORD norm, UDWORD down, UDWORD hi, unsigned tc = MAX_PLAYERS, uint8_t alpha = 255);

AtlasImage mpwidgetGetFrontHighlightImage(AtlasImage image);
bool changeColour(unsigned player, int col, uint32_t responsibleIdx);
bool changeFaction(unsigned player, FactionID faction, uint32_t responsibleIdx);

extern char sPlayer[128];
extern bool multiintDisableLobbyRefresh; // gamefind
extern std::string defaultSkirmishAI;

void setDefaultSkirmishAI(const std::string& name);
std::string getDefaultSkirmishAI(const bool& displayNameOnly=false);

void kickPlayer(uint32_t player_id, const char *reason, LOBBY_ERROR_TYPES type, bool banPlayer = false);

struct Sha256;
class ResourceLoadingController;

LoadingTask<> mapPreviewLoadTask(ResourceLoadingController &controller, bool hideInterface);
LoadingTask<> mapPreviewLoadTask(ResourceLoadingController &controller, bool hideInterface, std::string mapName, Sha256 mapHash);

bool changeReadyStatus(UBYTE player, bool bReady);
void sendRoomSystemMessage(char const *text);
void sendRoomSystemMessageToSingleReceiver(char const *text, uint32_t receiver, bool skipLocalDisplay = false);
void displayRoomSystemMessage(char const *text);
void displayRoomNotifyMessage(char const *text);

void multiLobbyHandleHostOptionsChanges(const std::array<bool, MAX_CONNECTED_PLAYERS>& priorHostChatPermissions);




void multiClearHostRequestMoveToPlayer(uint32_t playerIdx);
void lobbyRequestRateLimitsNotifyIndexSwap(uint32_t playerIndexA, uint32_t playerIndexB);
void lobbyRequestRateLimitsReset(uint32_t playerIndex);

// ////////////////////////////////////////////////////////////////
// CONNECTION SCREEN




#define CON_CANCEL			10102





//for clients


// ////////////////////////////////////////////////////////////////
// GAME FIND SCREEN

// We can have a max of 4 icons for status, current icon size if 36x25.

// ////////////////////////////////////////////////////////////////
// GAME OPTIONS SCREEN

#define MULTIOP_PLAYERS			10231
#define MULTIOP_PLAYERSX		315
#define MULTIOP_PLAYERSY		1
#define MULTIOP_PLAYERSW		298
#define MULTIOP_PLAYERS_TABS_H	24
#define MULTIOP_PLAYERSH		(384 + MULTIOP_PLAYERS_TABS_H + 1)


//Team chooser



// 'Ready' button
#define MULTIOP_READY_WIDTH			41


#define MULTIOP_OPTIONS			10250
#define MULTIOP_OPTIONSX		32


#define MULTIOP_SEARCHBOXH		15




#define MULTIOP_MAP				10259

#define MULTIOP_REFRESH			10275

#define MULTIOP_FILTER_TOGGLE   30277



#define MULTIOP_CHATBOX			10278
#define MULTIOP_CHATBOXX		MULTIOP_OPTIONSX
#define MULTIOP_CHATBOXY		MULTIOP_PLAYERSH
#define MULTIOP_CHATBOXW		((MULTIOP_PLAYERSX+MULTIOP_PLAYERSW) - MULTIOP_OPTIONSX)


#define MULTIOP_CHATEDIT		10279
#define MULTIOP_CHATEDITH		20









// ///////////////////////////////
// Many Button Variations..


#define MULTIOP_OKW			37
#define MULTIOP_OKH			24



// MOD (01.12.): Gefechts-Menue im Flotten-Stil (titleui/modskirmish.cpp) - dieselben Wege wie der bisherige Lobby-Bildschirm
namespace modskirmishapi
{
bool challenge();                              ///< Herausforderung aktiv (die behaelt ihren eigenen Bildschirm)
int defaultAI();                               ///< Index der Standard-KI in getAIData()
bool setTeam(unsigned player, unsigned team);
bool setPosition(unsigned player, unsigned position);
void setDifficulty(unsigned player, int level);   ///< 0 Leicht, 1 Mittel, 2 Schwer, 3 Brutal
void setAI(unsigned player, int ai);           ///< KI-Index oder AI_CLOSED
void setBase(int v);
void setPower(int v);
void setTech(int v);
void setScavengers(int v);
void setAlliance(int v);
void setTimeLimit(int minutes);                ///< 0 = aus
void randomMap();                              ///< zufaellige Karte mit derselben Spielerzahl (und derselben Spielwelt)
bool spaceWorld();                             ///< (02.12.) Spielwelt der aktuellen Karte: Weltraum (true) oder Planet
void setSpaceWorld(bool space);                ///< Spielwelt wechseln: waehlt eine Karte der anderen Welt (moeglichst gleiche Spielerzahl)
int tileset();                                 ///< Kartensatz der aktuellen Karte (0 Wueste, 1 Stadt, 2 Gebirge), -1 unbekannt
void touch();                                  ///< Spielerliste neu zeigen
void startGame();
/// MOD (E3, Entwurf "Merken"): Aufstellung (Karte, KI-Plaetze, Staerke, Teams, Fraktionen, Regeln, Gelaende) merken bzw. beim
/// naechsten Oeffnen des Gefechtsmenues wieder einstellen (Datei modskirmish.json im Benutzerordner)
void saveSetup();
bool loadSetup();
}

#endif // __INCLUDED_SRC_MULTIINT_H__
