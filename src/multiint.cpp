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
/*
 * MultiInt.c
 *
 * Alex Lee, 98. Pumpkin Studios, Bath.
 * Functions to display and handle the multiplayer interface screens,
 * along with connection and game options.
 */

#include <random>
#include "lib/framework/wzapp.h"
#include "lib/framework/wzconfig.h"
#include "lib/framework/wzpaths.h"

#include <time.h>

#include "lib/framework/frameresource.h"
#include "lib/framework/file.h"
#include "modfactech.h"   // MOD
#include "lib/framework/stdio_ext.h"
#include "lib/framework/physfs_ext.h"

#include <wzmaplib/map_preview.h>

/* Includes direct access to render library */
#include "lib/ivis_opengl/bitimage.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/pietypes.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/ivis_opengl/pieclip.h"
#include "lib/ivis_opengl/piemode.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/screen.h"

#include "lib/sound/audio.h"
#include "lib/sound/audio_id.h"

#include "lib/gamelib/gtime.h"
#include "lib/netplay/netplay.h"
#include "lib/netplay/netpermissions.h"
#include "lib/widget/editbox.h"
#include "lib/widget/button.h"
#include "lib/widget/scrollablelist.h"
#include "lib/widget/widget.h"
#include "lib/widget/widgint.h"
#include "lib/widget/label.h"
#include "lib/widget/paragraph.h"
#include "lib/widget/multibutform.h"
#include "lib/widget/checkbox.h"
#include "lib/widget/margin.h"

#include "challenge.h"
#include "corridordump.h"
#include "main.h"
#include "levels.h"
#include "objects.h"
#include "display.h"// pal stuff
#include "display3d.h"
#include "objmem.h"
#include "gateway.h"
#include "clparse.h"
#include "configuration.h"
#include "intdisplay.h"
#include "design.h"
#include "hci.h"
#include "power.h"
#include "loadsave.h"			// for blueboxes.
#include "component.h"
#include "map.h"
#include "console.h"			// chat box stuff
#include "frend.h"
#include "advvis.h"
#include "frontend.h"
#include "data.h"
#include "game.h"
#include "warzoneconfig.h"
#include "modding.h"
#include "movebench.h"
#include "qtscript.h"
#include "random.h"
#include "gamestate_harness.h"
#include "notifications.h"
#include "radar.h"
#include "lib/framework/resource_loading_controller.h"
#include "resource_loading_dispatch.h"
#include "lib/framework/loading_task.h"
#include "lib/framework/crc.h"
#include "lib/framework/wztime.h"

#include "multiplay.h"
#include "multiint.h"
#include "titleui/modskirmish.h"   // MOD (01.12.): Gefechts-Menue im Flotten-Stil
#include "modunitlimit.h"
#include "modbiome.h"   // MOD (01.12.): Gelaende-Variante
#include "modlayer.h"   // MOD (03.12.): Welt-Aufbau (Planeten, Ebenen)
#include "multijoin.h"
#include "multistat.h"
#include "multirecv.h"
#include "multimenu.h"
#include "multilimit.h"
#include "multigifts.h"

#include "titleui/titleui.h"

#include "warzoneconfig.h"

#include "init.h"
#include "levels.h"
#include "wrappers.h"
#include "faction.h"
#include "multilobbycommands.h"
#include "stdinreader.h"
#include "urlhelpers.h"
#include "hci/quickchat.h"
#include "hci/teamstrategy.h"
#include "hci/chatoptions.h"
#include "multivote.h"
#include "campaigninfo.h"
#include "lib/widget/popovermenu.h"
#include "titleui/widgets/advcheckbox.h"

#include "activity.h"
#include <algorithm>
#include <chrono>
#include <deque>
#include <set>
#include "3rdparty/gsl_finally.h"
#include "modunittest.h"   // MOD (28.11.): Testgelaende startet sofort
#include "modtestmap.h"    // MOD (04.12.): leere Testkarte startet sofort
#include "modconquest.h"   // MOD (04.12.): Schlacht der Eroberungskarte startet sofort

#define MAP_PREVIEW_DISPLAY_TIME 2500	// number of milliseconds to show map in preview
#define LOBBY_DISABLED_TAG       "lobbyDisabled"
#define KICK_REASON_TAG          "kickReason"
#define SLOTTYPE_TAG_PREFIX      "slotType"
#define SLOTTYPE_REQUEST_TAG     SLOTTYPE_TAG_PREFIX "::request"
#define SLOTTYPE_NOTIFICATION_ID_PREFIX SLOTTYPE_REQUEST_TAG "::"

#define PLAYERBOX_X0 7

// ////////////////////////////////////////////////////////////////////////////
// vars
extern char	MultiCustomMapsPath[PATH_MAX];
extern char	MultiPlayersPath[PATH_MAX];
extern bool bSendingMap;			// used to indicate we are sending a map

enum RoomMessageType {
	RoomMessagePlayer,
	RoomMessageSystem,
	RoomMessageNotify
};

struct RoomMessage
{
	std::shared_ptr<PlayerReference> sender = nullptr;
	std::string text;
	std::time_t time = std::time(nullptr);
	RoomMessageType type;

	static RoomMessage player(uint32_t messageSender, std::string messageText)
	{
		auto message = RoomMessage(RoomMessagePlayer, messageText);
		message.sender = NetPlay.playerReferences[messageSender];
		return message;
	}

	static RoomMessage system(std::string messageText)
	{
		return RoomMessage(RoomMessageSystem, messageText);
	}

	static RoomMessage notify(std::string messageText)
	{
		return RoomMessage(RoomMessageNotify, messageText);
	}

private:
	RoomMessage(RoomMessageType messageType, std::string messageText)
	{
		type = messageType;
		text = messageText;
	}
};

char sPlayer[128] = {'\0'}; // player name (to be used)
bool multiintDisableLobbyRefresh = false; // if we allow lobby to be refreshed or not.
std::string defaultSkirmishAI = "";

static UDWORD hideTime = 0;
static bool bInActualHostedLobby = false;
static bool bRequestedSelfMoveToPlayers = false;
static std::vector<bool> bHostRequestedMoveToPlayers = std::vector<bool>(MAX_CONNECTED_PLAYERS, false);

static inline bool isFullscreenMapPreviewActive()
{
	return hideTime != 0 && gameTime - hideTime < MAP_PREVIEW_DISPLAY_TIME;
}

static std::weak_ptr<WzMultiplayerOptionsTitleUI> currentMultiOptionsTitleUI;

/// end of globals.
// ////////////////////////////////////////////////////////////////////////////
// Function protos

// widget functions

// Drawing Functions
static void displayChatEdit(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset);
static void drawBlueBox_SpectatorOnly(UDWORD x, UDWORD y, UDWORD w, UDWORD h);
void intDisplayFeBox_SpectatorOnly(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset);

// pUserData structures used by drawing functions
struct DisplayPositionCache {
	WzText wzPositionText;
};
struct DisplayAICache {
	WzText wzText;
};
struct DisplayDifficultyCache {
	WzText wzDifficultyText;
};

// Game option functions
static void addChatBox(bool preserveOldChat = false);
static	void	SendFireUp();

static	void	decideWRF();

static bool		SendPlayerSlotTypeRequest(uint32_t player, bool isSpectator);
bool changeReadyStatus(UBYTE player, bool bReady);
static void stopJoining(std::shared_ptr<WzTitleUI> parent, LOBBY_ERROR_TYPES errorResult);

static void sendRoomChatMessage(char const *text, bool skipLocalDisplay = false);


// ////////////////////////////////////////////////////////////////////////////
// map previews..

static std::array<const char *, 5> difficultyList = { N_("Super Easy"), N_("Easy"), N_("Medium"), N_("Hard"), N_("Insane") };
static const AIDifficulty difficultyValue[] = { AIDifficulty::SUPEREASY, AIDifficulty::EASY, AIDifficulty::MEDIUM, AIDifficulty::HARD, AIDifficulty::INSANE };
static MultiplayOptionsLocked locked;
static bool spectatorHost = false;
static uint16_t defaultOpenSpectatorSlots = 0;
static std::vector<AIDATA> aidata;

const std::vector<AIDATA>& getAIData() { return aidata; }
const MultiplayOptionsLocked& getLockedOptions() { return locked; }

bool updateLockedOptionsFromHost(const MultiplayOptionsLocked& newOpts)
{
	ASSERT_OR_RETURN(false, !NetPlay.isHost, "Should not be called for the host");
	if (newOpts == locked)
	{
		return false;
	}
	locked = newOpts;
	return true;
}

class ChatBoxButton : public W_BUTTON
{
public:
	void display(int xOffset, int yOffset) override
	{
		int x0 = x() + xOffset;
		int y0 = y() + yOffset;
		int x1 = x0 + width();
		int y1 = y0 + height();

		bool haveText = !pText.isEmpty();

		bool isDown = (getState() & (WBUT_DOWN | WBUT_LOCK | WBUT_CLICKLOCK)) != 0;
		bool isDisabled = (getState() & WBUT_DISABLE) != 0;
		bool isHighlight = !isDisabled && ((getState() & WBUT_HIGHLIGHT) != 0);

		// Display the button.
		auto border_color = !isDisabled ? pal_RGBA(255, 255, 255, 120) : WZCOL_FORM_DARK;
		auto fill_color = isDown || isDisabled ? pal_RGBA(10, 0, 70, 250) : pal_RGBA(25, 0, 110, 220);
		iV_ShadowBox(x0, y0, x1, y1, 0, border_color, border_color, fill_color);
		if (isHighlight)
		{
			iV_Box(x0 + 2, y0 + 2, x1 - 2, y1 - 2, WZCOL_FORM_HILITE);
		}

		if (haveText)
		{
			text.setText(pText, FontID);
			int fw = text.width();
			int fx = x0 + (width() - fw) / 2;
			int fy = y0 + (height() - text.lineSize()) / 2 - text.aboveBase();
			PIELIGHT textColor = WZCOL_FORM_TEXT;
			if (isDisabled)
			{
				textColor.byte.a = (textColor.byte.a / 2);
			}
			text.render(fx, fy, textColor);
		}
	}
private:
	WzText text;
};

class ChatBoxWidget : public IntFormAnimated
{
public:
	enum class ChatBoxSendMode
	{
		DISABLED,
		HOSTMSG_ONLY,
		LOCAL_QUICKCHAT_ONLY,
		ENABLED
	};
protected:
	ChatBoxWidget(): IntFormAnimated(true) {}
	virtual void initialize();

public:
	static std::shared_ptr<ChatBoxWidget> make()
	{
		class make_shared_enabler: public ChatBoxWidget {};
		auto widget = std::make_shared<make_shared_enabler>();
		widget->initialize();
		return widget;
	}

	virtual ~ChatBoxWidget();
	void addMessage(RoomMessage const &message);
	void initializeMessages(bool preserveOldChat);

	void setSendMode(ChatBoxSendMode mode);

	void takeFocus();

	void handleUpdateInHostedLobby();

protected:
	void geometryChanged() override;
	void display(int xOffset, int yOffset) override;
	void run(W_CONTEXT *psContext) override;
	void focusLost() override;

private:
	void openQuickChatOverlay();
	void closeQuickChatOverlay();
	int32_t calculateQuickChatScreenPosY();

	void setQuickChatButtonDisplay();
	void setEditBoxDisplay();

	void displayOptionsOverlay(const std::shared_ptr<WIDGET>& psParent);

private:
	std::shared_ptr<ScrollableListWidget> messages;
	std::shared_ptr<ChatBoxButton> quickChatButton;
	std::shared_ptr<ChatBoxButton> optionsButton;
	std::shared_ptr<W_EDITBOX> editBox;
	std::shared_ptr<CONSOLE_MESSAGE_LISTENER> handleConsoleMessage;
	std::shared_ptr<W_SCREEN> quickChatOverlayScreen;
	std::shared_ptr<W_FORM> quickChatForm;
	std::shared_ptr<W_SCREEN> optionsOverlayScreen;

	ChatBoxSendMode currentMode = ChatBoxSendMode::ENABLED;
	bool hasFocus = false;

	void displayParagraphContextualMenu(const std::string& textToCopy, const std::shared_ptr<PlayerReference>& sender);
	std::shared_ptr<WIDGET> createParagraphContextualMenuPopoverForm(std::string textToCopy, std::shared_ptr<PlayerReference> sender);

	void displayMessage(RoomMessage const &message);

	static std::vector<RoomMessage> persistentMessageLocalStorage;
};

std::vector<RoomMessage> ChatBoxWidget::persistentMessageLocalStorage;

void displayRoomMessage(RoomMessage const &message)
{
	if (auto chatBox = (ChatBoxWidget *)widgGetFromID(psWScreen, MULTIOP_CHATBOX)) {
		chatBox->addMessage(message);
	}
}

void displayRoomSystemMessage(char const *text)
{
	displayRoomMessage(RoomMessage::system(text));
}

void displayRoomNotifyMessage(char const *text)
{
	displayRoomMessage(RoomMessage::notify(text));
}

const std::vector<WzString> getAINames()
{
	std::vector<WzString> l;
	for (const auto &i : aidata)
	{
		if (i.js[0] != '\0')
		{
			l.push_back(WzString::fromUtf8(i.js));
		}
	}
	return l;
}

void setDefaultSkirmishAI(const std::string& name)
{
	defaultSkirmishAI = name;
}

std::string getDefaultSkirmishAI(const bool& displayNameOnly/*=false*/)
{
	const std::string fallbackAI = DEFAULT_SKIRMISH_AI_SCRIPT_NAME;
	size_t fallbackIdx = 0;
	std::string name = "";

	for (size_t i = 0; i < aidata.size(); ++i)
	{
		if (aidata[i].js == fallbackAI)
		{
			fallbackIdx = i;
		}
		if (aidata[i].js == defaultSkirmishAI)
		{
			name = (displayNameOnly) ? aidata[i].name : aidata[i].js;
		}
	}

	// Something weird happened, config messed with, or mod AI missing?
	if (name.empty() && aidata.size() > 0)
	{
		setDefaultSkirmishAI(aidata[fallbackIdx].js);
		name = (displayNameOnly) ? aidata[fallbackIdx].name : aidata[fallbackIdx].js;
	}

	return name;
}

const char *getAIName(int player)
{
	if (NetPlay.players[player].ai >= 0 && NetPlay.players[player].ai != AI_CUSTOM)
	{
		ASSERT_OR_RETURN(_("Commander"), NetPlay.players[player].ai < aidata.size(), "Invalid AI (index: %" PRIi8 ", num AIs: %zu)", NetPlay.players[player].ai, aidata.size());
		return aidata[NetPlay.players[player].ai].name;
	}
	else
	{
		return _("Commander");
	}
}

static WzString launchScriptsIni;
static WzString launchScriptsPath;
static WzString restoredLaunchScriptsIni;
static WzString restoredLaunchScriptsPath;

const WzString &getLaunchScriptsIni()
{
	return launchScriptsIni;
}

const WzString &getLaunchScriptsPath()
{
	return launchScriptsPath;
}

void setRestoredLaunchScripts(const WzString &ini, const WzString &path)
{
	restoredLaunchScriptsIni = ini;
	restoredLaunchScriptsPath = path;
}

void loadMultiScripts()
{
	bool defaultRules = true;
	char aFileName[256];
	char aPathName[256];
	LEVEL_DATASET *psLevel = levFindDataSetLenient(game.map, &game.hash);   // MOD (Runde 4): auch fuer Spielstaende mit bearbeiteter Karte
	ASSERT_OR_RETURN(, psLevel, "No level found for %s", game.map);
	ASSERT_OR_RETURN(, psLevel->game >= 0 && psLevel->game < LEVEL_MAXFILES, "Invalid psLevel->game: %" PRIi16 " - may be a corrupt level load (%s; hash: %s)", psLevel->game, game.map, game.hash.toString().c_str());
	sstrcpy(aFileName, psLevel->apDataFiles[psLevel->game].c_str());
	aFileName[std::max<size_t>(strlen(aFileName), 4) - 4] = '\0';
	sstrcpy(aPathName, aFileName);
	sstrcat(aFileName, ".json");
	sstrcat(aPathName, "/");
	WzString ininame;
	WzString path;
	bool loadExtra = false;

	if (challengeFileName.length() > 0)
	{
		ininame = challengeFileName;
		path = "challenges/";
		loadExtra = true;
	}

	if (getHostLaunch() == HostLaunch::Skirmish)
	{
		ininame = "tests/" + WzString::fromUtf8(wz_skirmish_test());
		path = "tests/";
		loadExtra = true;
	}

	// A savegame of a game launched with such a settings file runs its scripts too
	launchScriptsIni.clear();
	launchScriptsPath.clear();
	if (getHostLaunch() == HostLaunch::Skirmish)
	{
		launchScriptsIni = ininame;
		launchScriptsPath = path;
	}
	else if (!loadExtra && !restoredLaunchScriptsIni.isEmpty())
	{
		ininame = launchScriptsIni = restoredLaunchScriptsIni;
		path = launchScriptsPath = restoredLaunchScriptsPath;
		loadExtra = true;
	}
	restoredLaunchScriptsIni.clear();
	restoredLaunchScriptsPath.clear();

	// Reset assigned counter
	for (auto it = aidata.begin(); it < aidata.end(); ++it)
	{
		(*it).assigned = 0;
	}

	// Load map scripts
	if (loadExtra && PHYSFS_exists(ininame.toUtf8().c_str()))
	{
		WzConfig ini(ininame, WzConfig::ReadOnly);
		debug(LOG_SAVE, "Loading map scripts");
		if (ini.beginGroup("scripts"))
		{
			if (ini.contains("extra"))
			{
				loadGlobalScript(path + ini.value("extra").toWzString());
			}
			if (ini.contains("rules"))
			{
				loadGlobalScript(path + ini.value("rules").toWzString());
				defaultRules = false;
			}
		}
		ini.endGroup();
	}
	// MOD (03.12.): Test-Einstellungen (--skirmish) koennen den Welt-Aufbau festlegen: "world": {"planets": 2, "underground": true, ...}
	if (getHostLaunch() == HostLaunch::Skirmish && PHYSFS_exists(ininame.toUtf8().c_str()))
	{
		WzConfig ini(ininame, WzConfig::ReadOnly);
		if (ini.beginGroup("world"))
		{
			modlayer::WorldConfig c = modlayer::chosenConfig();
			c.planets = ini.value("planets", c.planets).toInt();
			c.underground = ini.value("underground", c.underground).toBool();
			c.deep = ini.value("deep", c.deep).toBool();
			c.orbit = ini.value("orbit", c.orbit).toBool();
			c.highOrbit = ini.value("highOrbit", c.highOrbit).toBool();
			c.emptySpace = ini.value("emptySpace", c.emptySpace).toBool();
			modlayer::chooseConfig(c);
			modlayer::setConfig(modlayer::chosenConfig());
			ini.endGroup();
		}
	}

	// Load multiplayer rules
	resForceBaseDir("messages/");
	resLoadFile("SMSG", "multiplay.txt");
	if (defaultRules)
	{
		debug(LOG_SAVE, "Loading default rules");
		loadGlobalScript("multiplay/script/rules/init.js");
	}

	// Load AI players for skirmish games
	resForceBaseDir("multiplay/skirmish/");
	if (bMultiPlayer && game.type == LEVEL_TYPE::SKIRMISH)
	{
		for (unsigned i = 0; i < game.maxPlayers; i++)
		{
			// Skip human players. Do not skip local player for autogames
			const bool bIsLocalPlayer = i == selectedPlayer;
			const bool bShouldSkipThisPlayer = !bIsLocalPlayer || !autogame_enabled();
			if (NetPlay.players[i].allocated && bShouldSkipThisPlayer)
			{
				continue;
			}

			// Make sure local player has an AI in autogames
			if (/*NetPlay.players[i].ai < 0 &&*/ bIsLocalPlayer && autogame_enabled())
			{
				//NetPlay.players[i].ai = 0;
				// levLoadData handles making sure the local player has an AI in autogames
				// TODO: clean this mess up, and pick one place to handle initializing the AI in autogames
				continue;
			}

			if (NetPlay.players[i].ai >= 0 && static_cast<size_t>(NetPlay.players[i].ai) < aidata.size() && myResponsibility(i))
			{
				if (aidata[NetPlay.players[i].ai].js[0] != '\0')
				{
					debug(LOG_SAVE, "Loading javascript AI for player %d", i);
					if (!loadPlayerScript(WzString("multiplay/skirmish/") + aidata[NetPlay.players[i].ai].js, i, NetPlay.players[i].difficulty, wzapi::ScriptBinding::PlayerAI))
					{
						debug(LOG_ERROR, "Failed to load AI!: %s", aidata[NetPlay.players[i].ai].js);
					}
				}
			}
		}
	}

	// Load scavengers
	if (game.scavengers != NO_SCAVENGERS && myResponsibility(scavengerPlayer()))
	{
		debug(LOG_SAVE, "Loading scavenger AI for player %d", scavengerPlayer());
		loadPlayerScript("multiplay/script/scavengers/init.js", scavengerPlayer(), AIDifficulty::EASY, wzapi::ScriptBinding::PlayerAI);
	}

	// Reset resource path, otherwise things break down the line
	resForceBaseDir("");
}

static MAP_TILESET guessMapTilesetType(LEVEL_DATASET *psLevel)
{
	unsigned t = 0, c = 0;

	if (psLevel->psBaseData && !psLevel->psBaseData->pName.empty())
	{
		if (sscanf(psLevel->psBaseData->pName.c_str(), "MULTI_CAM_%u", &c) != 1)
		{
			sscanf(psLevel->psBaseData->pName.c_str(), "MULTI_T%u_C%u", &t, &c);
		}
	}

	switch (c)
	{
	case 1:
		return MAP_TILESET::ARIZONA;
		break;
	case 2:
		return MAP_TILESET::URBAN;
		break;
	case 3:
		return MAP_TILESET::ROCKIES;
		break;
	}

	debug(LOG_MAP, "Could not guess map tileset, using ARIZONA.");
	return MAP_TILESET::ARIZONA;
}

static void loadEmptyMapPreview(bool withQuestionMarks = true)
{
	// No map is available to preview, so improvise.
	iV_Image bckImage;
	if (!bckImage.allocate(BACKDROP_HACK_WIDTH, BACKDROP_HACK_HEIGHT, 3, true))
	{
		debug(LOG_ERROR, "Failed to allocate memory for map preview");
		return;
	}
	unsigned char *imageData = bckImage.bmp_w();
	memset(imageData, 0, BACKDROP_HACK_WIDTH * BACKDROP_HACK_HEIGHT * 3); //dunno about background color
	int const ex = 100, ey = 100;
	if (withQuestionMarks)
	{
		int const bx = 5, by = 8;
		for (unsigned n = 0; n < 125; ++n)
		{
			int sx = rand() % (ex - bx), sy = rand() % (ey - by);
			char col[3] = {char(rand() % 256), char(rand() % 256), char(rand() % 256)};
			for (unsigned y = 0; y < by; ++y)
				for (unsigned x = 0; x < bx; ++x)
					if (("\2\1\261\11\6"[x] >> y & 1) == 1) // ?
					{
						memcpy(imageData + 3 * (sx + x + BACKDROP_HACK_WIDTH * (sy + y)), col, 3);
					}
		}
	}

	// Slight hack to init array with a special value used to determine how many players on map
	Vector2i playerpos[MAX_PLAYERS];
	for (size_t i = 0; i < MAX_PLAYERS; ++i)
	{
		playerpos[i] = Vector2i(0x77777777, 0x77777777);
	}

	screen_enableMapPreview(ex, ey, playerpos);

	screen_Upload(std::move(bckImage));
}

static inline WzMap::MapPreviewColor PIELIGHT_to_MapPreviewColor(PIELIGHT color)
{
	WzMap::MapPreviewColor previewColor;
	previewColor.r = color.byte.r;
	previewColor.g = color.byte.g;
	previewColor.b = color.byte.b;
	previewColor.a = color.byte.a;
	return previewColor;
}

class WzLobbyPreviewPlayerColorProvider : public WzMap::MapPlayerColorProvider
{
public:
	~WzLobbyPreviewPlayerColorProvider() { }

	// -1 = scavs
	virtual WzMap::MapPreviewColor getPlayerColor(int8_t mapPlayer) override
	{
		unsigned player = mapPlayer == -1? scavengerSlot() : mapPlayer;
		if (player >= MAX_PLAYERS)
		{
			debug(LOG_ERROR, "Bad player");
			return MapPlayerColorProvider::getPlayerColor(mapPlayer);
		}
		unsigned playerid = getPlayerColour(RemapPlayerNumber(player));
		// kludge to fix black, so you can see it on some maps.
		PIELIGHT color = playerid == 3? WZCOL_GREY : clanColours[playerid];
		return PIELIGHT_to_MapPreviewColor(color);
	}
private:
	// -----------------------------------------------------------------------------------------
	// Remaps old player number based on position on map to new owner
	UDWORD RemapPlayerNumber(UDWORD OldNumber)
	{
		int i;

		if (game.type == LEVEL_TYPE::CAMPAIGN)		// don't remap for SP games
		{
			return OldNumber;
		}

		for (i = 0; i < MAX_PLAYERS; i++)
		{
			if (OldNumber == NetPlay.players[i].position)
			{
				return i;
			}
		}
		ASSERT(false, "Found no player position for player %d", (int)OldNumber);
		return 0;
	}
};

/// Loads the entire map just to show a picture of it
static void loadMapPreview(bool hideInterface, std::string mapName, const Sha256& mapHash)
{
	std::string		aFileName;
	Vector2i playerpos[MAX_PLAYERS];	// Will hold player positions

	// absurd hack, since there is a problem with updating this crap piece of info, we're setting it to
	// true by default for now, like it used to be
	// TODO: Is this still needed at all?
	game.mapHasScavengers = true; // this is really the wrong place for it, but this is where it has to be

	if (isBlindSimpleLobby(game.blindMode) && !NetPlay.isHost)
	{
		loadEmptyMapPreview(false);
		return;
	}

	// load the terrain types
	LEVEL_DATASET *psLevel = levFindDataSet(mapName.c_str(), &mapHash);
	if (psLevel == nullptr)
	{
		debug(LOG_INFO, "Could not find level dataset \"%s\" %s.", mapName.c_str(), mapHash.toString().c_str());
		loadEmptyMapPreview();
		return;
	}
	if (psLevel->game < 0 || psLevel->game >= LEVEL_MAXFILES)
	{
		debug(LOG_ERROR, "apDataFiles index (%" PRIi16 ") is out of bounds for: \"%s\" %s.", psLevel->game, mapName.c_str(), mapHash.toString().c_str());
		loadEmptyMapPreview();
		return;
	}
	if (psLevel->realFileName == nullptr)
	{
		debug(LOG_WZ, "Loading map preview: \"%s\" builtin t%d", psLevel->pName.c_str(), psLevel->dataDir);
	}
	else
	{
		debug(LOG_WZ, "Loading map preview: \"%s\" in (%s)\"%s\"  %s t%d", psLevel->pName.c_str(), WZ_PHYSFS_getRealDir_String(psLevel->realFileName).c_str(), psLevel->realFileName, psLevel->realFileHash.toString().c_str(), psLevel->dataDir);
	}
	rebuildSearchPath(psLevel->dataDir, false);
	if (psLevel->apDataFiles[psLevel->game].empty())
	{
		debug(LOG_ERROR, "No path for level \"%s\"? (%s)", psLevel->pName.c_str(), (psLevel->realFileName) ? psLevel->realFileName : "null");
		loadEmptyMapPreview();
		return;
	}
	aFileName = psLevel->apDataFiles[psLevel->game];

	auto gameLoadDetails = (psLevel->realFileName) ? GameLoadDetails::makeMapPackageLoad(psLevel->realFileName) : GameLoadDetails::makeLevelFileLoad(aFileName);

	// load the map data
	auto data = gameLoadDetails.getMap(rand());
	if (!data)
	{
		debug(LOG_ERROR, "Failed to load map from path: %s", aFileName.c_str());
		loadEmptyMapPreview();
		return;
	}

	WzMap::MapPreviewColorScheme previewColorScheme;
	previewColorScheme.hqColor = PIELIGHT_to_MapPreviewColor(WZCOL_MAP_PREVIEW_HQ);
	previewColorScheme.oilResourceColor = PIELIGHT_to_MapPreviewColor(WZCOL_MAP_PREVIEW_OIL);
	previewColorScheme.oilBarrelColor = PIELIGHT_to_MapPreviewColor(WZCOL_MAP_PREVIEW_BARREL);
	previewColorScheme.playerColorProvider = std::make_unique<WzLobbyPreviewPlayerColorProvider>();
	switch (guessMapTilesetType(psLevel))
	{
	case MAP_TILESET::ARIZONA:
		previewColorScheme.tilesetColors = WzMap::TilesetColorScheme::TilesetArizona();
		break;
	case MAP_TILESET::URBAN:
		previewColorScheme.tilesetColors = WzMap::TilesetColorScheme::TilesetUrban();
		break;
	case MAP_TILESET::ROCKIES:
		previewColorScheme.tilesetColors = WzMap::TilesetColorScheme::TilesetRockies();
		break;
//	default:
//		debug(LOG_FATAL, "Invalid tileset type");
//		// silence warnings
//		abort();
//		return;
	}

	// Slight hack to init array with a special value used to determine how many players on map
	for (size_t i = 0; i < MAX_PLAYERS; ++i)
	{
		playerpos[i] = Vector2i(0x77777777, 0x77777777);
	}

	std::unique_ptr<WzMap::LoggingProtocol> generatePreviewLogger(new WzMapDebugLogger());
	auto mapPreviewResult = WzMap::generate2DMapPreview(*data, previewColorScheme, WzMap::MapStatsConfiguration(WzMap::MapType::SKIRMISH), generatePreviewLogger.get());
	if (!mapPreviewResult || mapPreviewResult->width == 0 || mapPreviewResult->height == 0)
	{
		// Failed to generate map preview
		debug(LOG_ERROR, "Failed to generate map preview for: %s", psLevel->pName.c_str());
		loadEmptyMapPreview();
		return;
	}

	// for the backdrop, we currently need to copy this to the top-left of an image that's BACKDROP_HACK_WIDTH x BACKDROP_HACK_HEIGHT
	iV_Image bckImage;
	if (!bckImage.allocate(BACKDROP_HACK_WIDTH, BACKDROP_HACK_HEIGHT, 3, true))
	{
		debug(LOG_FATAL, "Failed to allocate memory for map preview");
		abort();	// should be a fatal error ?
		return;
	}
	unsigned char *backdropData = bckImage.bmp_w();
	if (!backdropData)
	{
		debug(LOG_FATAL, "Out of memory for texture!");
		abort();	// should be a fatal error ?
		return;
	}
	ASSERT(mapPreviewResult->width <= BACKDROP_HACK_WIDTH, "mapData width somehow exceeds backdrop width?");
	memset(backdropData, 0, sizeof(char) * BACKDROP_HACK_WIDTH * BACKDROP_HACK_HEIGHT * 3); //dunno about background color
	unsigned char *imageData = mapPreviewResult->imageData.data();
	for (int y = 0; y < mapPreviewResult->height; ++y)
	{
		unsigned char *pSrc = imageData + (3 * (y * mapPreviewResult->width));
		unsigned char *pDst = backdropData + (3 * (y * BACKDROP_HACK_WIDTH));
		memcpy(pDst, pSrc, std::min<size_t>(mapPreviewResult->width, BACKDROP_HACK_WIDTH) * 3);
	}

	for (auto kv : mapPreviewResult->playerHQPosition)
	{
		int8_t mapPlayer = kv.first;
		unsigned player = mapPlayer == -1? scavengerSlot() : mapPlayer;
		if (player >= MAX_PLAYERS)
		{
			debug(LOG_ERROR, "Bad player");
			continue;
		}
		playerpos[player] = Vector2i(kv.second.first, kv.second.second);
	}

	screen_enableMapPreview(mapPreviewResult->width, mapPreviewResult->height, playerpos);

	screen_Upload(std::move(bckImage));

	if (hideInterface)
	{
		hideTime = gameTime;
	}
}

static void loadMapPreview(bool hideInterface)
{
	loadMapPreview(hideInterface, game.map, game.hash);
}

namespace
{

LoadingTask<> mapPreviewLoadTaskImpl(bool hideInterface)
{
	loadMapPreview(hideInterface);
	co_return load_ok();
}

LoadingTask<> mapPreviewLoadTaskImpl(bool hideInterface, std::string mapName, Sha256 mapHash)
{
	loadMapPreview(hideInterface, std::move(mapName), mapHash);
	co_return load_ok();
}

} // anonymous namespace

LoadingTask<> mapPreviewLoadTask(ResourceLoadingController &, bool hideInterface)
{
	return mapPreviewLoadTaskImpl(hideInterface);
}

LoadingTask<> mapPreviewLoadTask(ResourceLoadingController &, bool hideInterface, std::string mapName, Sha256 mapHash)
{
	return mapPreviewLoadTaskImpl(hideInterface, std::move(mapName), mapHash);
}

// ////////////////////////////////////////////////////////////////////////////
// helper func

void refreshMultiplayerOptionsTitleUIIfActive()
{
	auto psCurr = std::dynamic_pointer_cast<WzMultiplayerOptionsTitleUI>(wzTitleUICurrent);
	if (psCurr)
	{
		psCurr->updateGameOptions();
	}
}

int matchAIbyName(const char *name)
{
	int i = 0;

	if (name[0] == '\0')
	{
		return AI_CLOSED;
	}
	for (auto it = aidata.cbegin(); it < aidata.cend(); ++it, i++)
	{
		if (strncasecmp(name, (*it).name, MAX_LEN_AI_NAME) == 0)
		{
			return i;
		}
	}
	return AI_NOT_FOUND;
}

void readAIs()
{
	char basepath[PATH_MAX];
	const char *sSearchPath = "multiplay/skirmish/";

	aidata.clear();

	sstrcpy(basepath, sSearchPath);
	WZ_PHYSFS_enumerateFiles(basepath, [&](const char *file) -> bool {
		char path[PATH_MAX];
		// See if this filename contains the extension we're looking for
		if (!strstr(file, ".json"))
		{
			return true; // continue;
		}
		sstrcpy(path, basepath);
		sstrcat(path, file);
		WzConfig aiconf(path, WzConfig::ReadOnly);
		AIDATA ai;
		aiconf.beginGroup("AI");

		if (aiconf.contains("name"))
		{
			sstrcpy(ai.name, _(aiconf.value("name", "").toWzString().toUtf8().c_str()));
		}
		else
		{
			sstrcpy(ai.name, _("MISSING AI NAME"));
		}

		sstrcpy(ai.js, aiconf.value("js", "").toWzString().toUtf8().c_str());

		const char *difficultyKeys[] = { "supereasy_dummy_tip", "easy_tip", "medium_tip", "hard_tip", "insane_tip" };
		for (int i = 0; i < ARRAY_SIZE(difficultyKeys); i++)
		{
			if (aiconf.contains(difficultyKeys[i]))
			{
				sstrcpy(ai.difficultyTips[i], _(aiconf.value(difficultyKeys[i], "").toWzString().toUtf8().c_str()));
			}
			else
			{
				// note that the empty string "" must never be translated
				sstrcpy(ai.difficultyTips[i], "");
			}
		}

		if (aiconf.contains("tip"))
		{
			sstrcpy(ai.tip, _(aiconf.value("tip", "").toWzString().toUtf8().c_str()));
		}
		else
		{
			sstrcpy(ai.tip, _("MISSING AI DESCRIPTION"));
		}

		int wins = aiconf.value("wins", 0).toInt();
		int losses = aiconf.value("losses", 0).toInt();
		int draws = aiconf.value("draws", 0).toInt();
		int total = wins + losses + draws;
		if (total)
		{
			float win_percentage = static_cast<float>(wins) / total * 100;
			float loss_percentage = static_cast<float>(losses) / total * 100;
			float draw_percentage = static_cast<float>(draws) / total * 100;
			sstrcat(ai.tip, "\n");
			char statistics[127];
			ssprintf(statistics, _("AI tournament: %3.1f%% wins, %3.1f%% losses, %3.1f%% draws"), win_percentage, loss_percentage, draw_percentage);
			sstrcat(ai.tip, statistics);
		}

		if (strcmp(ai.js, defaultSkirmishAI.c_str()) == 0)
		{
			aidata.insert(aidata.begin(), ai);
		}
		else
		{
			aidata.push_back(ai);
		}
		aiconf.endGroup();
		return true; // continue
	});
}

//sets sWRFILE form game.map
static void decideWRF()
{
	// try and load it from the maps directory first,
	sstrcpy(aLevelName, MultiCustomMapsPath);
	sstrcat(aLevelName, game.map);
	sstrcat(aLevelName, ".wrf");
	debug(LOG_WZ, "decideWRF: %s", aLevelName);
	//if the file exists in the downloaded maps dir then use that one instead.
	// FIXME: Try to incorporate this into physfs setup somehow for sane paths
	if (!PHYSFS_exists(aLevelName))
	{
		sstrcpy(aLevelName, game.map);		// doesn't exist, must be a predefined one.
	}
}

void to_json(nlohmann::json& j, const JoinConnectionDescription::JoinConnectionType& v)
{
	j = JoinConnectionDescription::connectiontype_to_string(v);
}

void from_json(const nlohmann::json& j, JoinConnectionDescription::JoinConnectionType& v)
{
	auto str = j.get<std::string>();
	auto result = JoinConnectionDescription::connectiontype_from_string(str);
	if (result.has_value())
	{
		v = result.value();
	}
	else
	{
		throw nlohmann::json::type_error::create(302, "JoinConnectionType value is unknown: \"" + str + "\"", &j);
	}
}

void to_json(nlohmann::json& j, const JoinConnectionDescription& v)
{
	j = nlohmann::json::object();
	j["h"] = v.host;
	j["p"] = v.port;
	j["t"] = v.type;
}

void from_json(const nlohmann::json& j, JoinConnectionDescription& v)
{
	v.host = j.at("h").get<std::string>();
	v.port = j.at("p").get<int32_t>();
	v.type = j.at("t").get<JoinConnectionDescription::JoinConnectionType>();
}

// ////////////////////////////////////////////////////////////////////////////
// Game Options Screen.

// ////////////////////////////////////////////////////////////////////////////

// Gebaeude, deren Sperre (Grenze 0) ein Bit in ingame.flags setzt - Reihenfolge wie MPFLAGS_NO_TANKS .. MPFLAGS_NO_LASSAT
static const std::array<const char *, 5> limitFlagStats = {"A0LightFactory", "A0CyborgFactory", "A0VTolFactory1", "A0Sat-linkCentre", "A0LasSatCommand"};

void updateStructureDisabledFlags()
{
	// The host works out the flags.
	if (ingame.side != InGameSide::HOST_OR_SINGLEPLAYER)
	{
		return;
	}

	unsigned flags = ingame.flags & MPFLAGS_FORCELIMITS;

	static_assert(MPFLAGS_FORCELIMITS == (1 << static_cast<unsigned>(limitFlagStats.size())), "");
	for (unsigned i = 0; i < static_cast<unsigned>(limitFlagStats.size()); ++i)
	{
		int stat = getStructStatFromName(limitFlagStats[i]);
		bool disabled = stat >= 0 && asStructureStats[stat].upgrade[0].limit == 0;
		flags |= disabled << i;
	}

	ingame.flags = flags;
}

static bool canChangeMapOrRandomize()
{
	ASSERT_HOST_ONLY(return false);

	if (!ingame.localJoiningInProgress)  // Only if game hasn't actually started yet.
	{
		debug(LOG_INFO, "Cannot randomize match options after game has started");
		return false;
	}

	uint8_t numHumans = NET_numHumanPlayers();
	bool allowed = (static_cast<float>(getLobbyChangeVoteTotal()) / static_cast<float>(numHumans)) > 0.5f;

	resetLobbyChangeVoteData(); //So the host can only do one change every vote session

	if (numHumans == 1)
	{
		return true;
	}

	if (!allowed)
	{
		startLobbyChangeVote();
		displayRoomSystemMessage(_("Not enough votes to randomize or change the map."));
	}

	return allowed;
}

void multiLobbyHandleHostOptionsChanges(const std::array<bool, MAX_CONNECTED_PLAYERS>& priorHostChatPermissions)
{
	modskirmishui::refresh();
}

bool isPlayerHostOrAdmin(uint32_t playerIdx)
{
	ASSERT_OR_RETURN(false, playerIdx < MAX_CONNECTED_PLAYERS, "Invalid player idx: %" PRIu32, playerIdx);
	return (playerIdx == NetPlay.hostPlayer) || NetPlay.players[playerIdx].isAdmin;
}

static bool shouldInformOfAdminAction(uint32_t targetPlayerIdx, uint32_t responsibleIdx)
{
	ASSERT_OR_RETURN(false, targetPlayerIdx < MAX_CONNECTED_PLAYERS, "Invalid targetPlayerIdx: %" PRIu32, targetPlayerIdx);
	ASSERT_OR_RETURN(false, responsibleIdx < MAX_CONNECTED_PLAYERS, "Invalid responsibleIdx: %" PRIu32, responsibleIdx);

	if (responsibleIdx == targetPlayerIdx)
	{
		return false; // do not inform about self-action
	}
	if (!isPlayerHostOrAdmin(responsibleIdx))
	{
		return false;
	}
	if (!NetPlay.players[targetPlayerIdx].allocated)
	{
		return false; // do not inform if target isn't a human player
	}

	return true;
}


// ////////////////////////////////////////////////////////////////////////////
// Colour functions

static int getPlayerTeam(int i)
{
	return alliancesSetTeamsBeforeGame(game.alliance) ? NetPlay.players[i].team : i;
}

/**
 * Checks if all players are on the same team. If so, return that team; if not, return -1;
 * if there are no players, return team MAX_PLAYERS.
 */
int allPlayersOnSameTeam(int except)
{
	int minTeam = MAX_PLAYERS, maxTeam = 0;
	for (unsigned i = 0; i < game.maxPlayers; ++i)
	{
		if (i != except && (!NetPlay.players[i].isSpectator) && (NetPlay.players[i].allocated || NetPlay.players[i].ai >= 0))
		{
			int team = getPlayerTeam(i);
			minTeam = std::min(minTeam, team);
			maxTeam = std::max(maxTeam, team);
		}
	}
	if (minTeam == MAX_PLAYERS || minTeam == maxTeam)
	{
		return minTeam;  // Players all on same team.
	}
	return -1;  // Players not all on same team.
}

static void changeAI(uint32_t player, int8_t ai)
{
	ASSERT_OR_RETURN(, player < MAX_CONNECTED_PLAYERS, "Invalid player: %" PRIu32, player);

	bool previousPlayersShouldCheckReadyValue = multiplayPlayersShouldCheckReady();

	NetPlay.players[player].ai = ai;

	if (ingame.localJoiningInProgress)  // Only if game hasn't actually started yet.
	{
		handlePossiblePlayersShouldCheckReadyChange(previousPlayersShouldCheckReadyValue);
	}
}

void WzMultiplayerOptionsTitleUI::updateGameOptions()
{
	modskirmishui::refresh();
}


void WzMultiplayerOptionsTitleUI::openMapChooser()
{
	widgDelete(psWScreen, MULTIOP_PLAYERS);
	widgDelete(psWScreen, FRONTEND_SIDETEXT2);					// del text too,

	debug(LOG_WZ, "openMapChooser: %s.wrf", MultiCustomMapsPath);
	addMultiRequest(MultiCustomMapsPath, ".wrf", MULTIOP_MAP, current_numplayers);

	if (NetPlay.isHost && NetPlay.bComms)
	{
		sendOptions();
	}
}

static void informIfAdminChangedOtherTeam(uint32_t targetPlayerIdx, uint32_t responsibleIdx)
{
	if (!shouldInformOfAdminAction(targetPlayerIdx, responsibleIdx))
	{
		return;
	}

	sendQuickChat(WzQuickChatMessage::INTERNAL_ADMIN_ACTION_NOTICE, realSelectedPlayer, WzQuickChatTargeting::targetAll(), WzQuickChatDataContexts::INTERNAL_ADMIN_ACTION_NOTICE::constructMessageData(WzQuickChatDataContexts::INTERNAL_ADMIN_ACTION_NOTICE::Context::Team, responsibleIdx, targetPlayerIdx));

	std::string senderPublicKeyB64 = base64Encode(getOutputPlayerIdentity(responsibleIdx).toBytes(EcKey::Public));
	debug(LOG_INFO, "Admin %s (%s) changed team of player ([%u] %s) to: %d", getPlayerName(responsibleIdx), senderPublicKeyB64.c_str(), NetPlay.players[targetPlayerIdx].position, getPlayerName(targetPlayerIdx), NetPlay.players[targetPlayerIdx].team);
}

void handlePossiblePlayersShouldCheckReadyChange(bool previousPlayersShouldCheckReadyValue)
{
	bool currentPlayersShouldCheckReadyValue = multiplayPlayersShouldCheckReady();
	if (previousPlayersShouldCheckReadyValue != currentPlayersShouldCheckReadyValue)
	{
		if (currentPlayersShouldCheckReadyValue)
		{
			debug(LOG_NET, "Starting to track not-ready time");

			// Player should now check ready
			// Update ingame.lastNotReadyTimes for all not-ready players to "now"
			auto now = std::chrono::steady_clock::now();
			for (size_t i = 0; i < NetPlay.players.size(); i++)
			{
				if (!isHumanPlayer(i)) { continue; }
				if (!NetPlay.players[i].ready)
				{
					ingame.lastNotReadyTimes[i] = now;
				}
			}

			if (NetPlay.isHost && bMultiPlayer && NetPlay.bComms)
			{
				auto autoNotReadyKickSeconds = war_getAutoNotReadyKickSeconds();
				sendQuickChat(WzQuickChatMessage::INTERNAL_LOCALIZED_LOBBY_NOTICE, realSelectedPlayer, WzQuickChatTargeting::targetAll(), WzQuickChatDataContexts::INTERNAL_LOCALIZED_LOBBY_NOTICE::constructMessageData(WzQuickChatDataContexts::INTERNAL_LOCALIZED_LOBBY_NOTICE::Context::PlayerShouldCheckReadyNotice, NetPlay.hostPlayer, (autoNotReadyKickSeconds > 0) ? static_cast<uint32_t>(autoNotReadyKickSeconds) : 0));
			}
		}
		else
		{
			debug(LOG_NET, "Stopping not-ready time tracking");
			bool shouldAccumulateNotReadyTime = isBlindSimpleLobby(game.blindMode);

			// Players are no longer required to check ready
			auto now = std::chrono::steady_clock::now();
			for (size_t i = 0; i < NetPlay.players.size(); i++)
			{
				if (!isHumanPlayer(i)) { continue; }
				if (shouldAccumulateNotReadyTime)
				{
					// Update ingame.secondsNotReady for all not-ready players
					if (!NetPlay.players[i].ready)
					{
						// accumulate time spent not ready while they _could_ check ready
						if (ingame.lastNotReadyTimes[i].has_value())
						{
							ingame.secondsNotReady[i] += std::chrono::duration_cast<std::chrono::seconds>(now - ingame.lastNotReadyTimes[i].value()).count();
						}
					}
				}
				else
				{
					// Reset the not-ready time for all players
					// (time will start accumulating again when multiplayPlayersShouldCheckReady becomes true)
					ingame.secondsNotReady[i] = 0;
				}
				// Reset ingame.lastNotReadyTimes to nullopt
				ingame.lastNotReadyTimes[i].reset();
			}
		}
		wz_command_interface_output_room_status_json(true);
	}
}

static bool changeTeam(UBYTE player, UBYTE team, uint32_t responsibleIdx)
{
	if (team >= MAX_CONNECTED_PLAYERS)
	{
		return false;
	}

	if (player >= MAX_CONNECTED_PLAYERS)
	{
		return false;
	}

	if (NetPlay.players[player].team == team)
	{
		NETBroadcastPlayerInfo(player); // we do this regardless, in case of sync issues // FUTURE TODO: Doublecheck if this is still needed?
		return false;  // Nothing to do.
	}

	bool previousPlayersShouldCheckReadyValue = multiplayPlayersShouldCheckReady();

	NetPlay.players[player].team = team;
	debug(LOG_WZ, "set %d as new team for player %d", team, player);
	NETBroadcastPlayerInfo(player);
	informIfAdminChangedOtherTeam(player, responsibleIdx);

	handlePossiblePlayersShouldCheckReadyChange(previousPlayersShouldCheckReadyValue);

	netPlayersUpdated = true;
	return true;
}

class LobbyRequestRateLimit
{
public:
	LobbyRequestRateLimit(size_t maxRequests, std::chrono::milliseconds period)
	: maxRequests(maxRequests)
	, period(period)
	{ }

	bool allow(uint32_t sender)
	{
		if (sender >= requestTimes.size())
		{
			return false;
		}
		const auto now = std::chrono::steady_clock::now();
		auto &times = requestTimes[sender];
		while (!times.empty() && now - times.front() >= period)
		{
			times.pop_front();
		}
		if (times.size() >= maxRequests)
		{
			return false;
		}
		times.push_back(now);
		return true;
	}

	void swap(uint32_t playerA, uint32_t playerB)
	{
		ASSERT_OR_RETURN(, playerA < requestTimes.size() && playerB < requestTimes.size(), "Invalid players: %" PRIu32 ", %" PRIu32, playerA, playerB);
		std::swap(requestTimes[playerA], requestTimes[playerB]);
	}

	void reset(uint32_t player)
	{
		ASSERT_OR_RETURN(, player < requestTimes.size(), "Invalid player: %" PRIu32, player);
		requestTimes[player].clear();
	}

private:
	size_t maxRequests;
	std::chrono::milliseconds period;
	std::array<std::deque<std::chrono::steady_clock::time_point>, MAX_CONNECTED_PLAYERS> requestTimes;
};

static LobbyRequestRateLimit teamRequestLimit(3, std::chrono::seconds(5));
static LobbyRequestRateLimit slotTypeRequestLimit(1, std::chrono::seconds(5));
static LobbyRequestRateLimit nameChangeRequestLimit(3, std::chrono::seconds(10));

void lobbyRequestRateLimitsNotifyIndexSwap(uint32_t playerIndexA, uint32_t playerIndexB)
{
	teamRequestLimit.swap(playerIndexA, playerIndexB);
	slotTypeRequestLimit.swap(playerIndexA, playerIndexB);
	nameChangeRequestLimit.swap(playerIndexA, playerIndexB);
}

void lobbyRequestRateLimitsReset(uint32_t playerIndex)
{
	teamRequestLimit.reset(playerIndex);
	slotTypeRequestLimit.reset(playerIndex);
	nameChangeRequestLimit.reset(playerIndex);
}

bool recvTeamRequest(NETQUEUE queue)
{
	ASSERT_HOST_ONLY(return true);

	auto r = NETbeginDecode(queue, NET_TEAMREQUEST);

	UBYTE player, team;
	NETuint8_t(r, player);
	NETuint8_t(r, team);
	NETend(r);

	if (player >= MAX_PLAYERS || team >= MAX_PLAYERS)
	{
		debug(LOG_NET, "NET_TEAMREQUEST invalid, player %d team, %d", (int) player, (int) team);
		debug(LOG_ERROR, "Invalid NET_TEAMREQUEST from player %d: Tried to change player %d (team %d)",
		      queue.index, (int)player, (int)team);
		return false;
	}

	if (whosResponsible(player) != queue.index && !NetPlay.players[queue.index].isAdmin)
	{
		HandleBadParam("NET_TEAMREQUEST given incorrect params.", player, queue.index);
		return false;
	}

	if (locked.teams)
	{
		return false;
	}

	if (!alliancesSetTeamsBeforeGame(game.alliance))
	{
		return false;
	}

	if (NetPlay.players[player].team != team)
	{
		if (queue.index != NetPlay.hostPlayer && player == queue.index && !teamRequestLimit.allow(queue.index))
		{
			debug(LOG_NET, "Ignoring NET_TEAMREQUEST from %" PRIu8 ": too many requests", queue.index);
			return false;
		}
		resetReadyStatus(false);
	}
	debug(LOG_NET, "%s is now part of team: %d", getPlayerName(player), (int) team);
	return changeTeam(player, team, queue.index); // we do this regardless, in case of sync issues
}

bool sendReadyRequest(UBYTE player, bool bReady)
{
	if (NetPlay.isHost)			// do or request the change.
	{
		bool changedValue = changeReadyStatus(player, bReady);
		if (changedValue && wz_command_interface_enabled())
		{
			const auto& identity = getOutputPlayerIdentity(player);
			std::string playerPublicKeyB64 = base64Encode(identity.toBytes(EcKey::Public));
			std::string playerIdentityHash = identity.publicHashString();
			std::string playerVerifiedStatus = (ingame.VerifiedIdentity[player]) ? "V" : "?";
			std::string playerName = getPlayerName(player);
			std::string playerNameB64 = base64Encode(std::vector<unsigned char>(playerName.begin(), playerName.end()));
			wz_command_interface_output("WZEVENT: readyStatus=%d: %" PRIu32 " %s %s %s %s %s\n", bReady ? 1 : 0, player, playerPublicKeyB64.c_str(), playerIdentityHash.c_str(), playerVerifiedStatus.c_str(), playerNameB64.c_str(), NetPlay.players[player].IPtextAddress);

			wz_command_interface_output_room_status_json();
		}
		return changedValue;
	}
	else
	{
		auto w = NETbeginEncode(NETnetQueue(NetPlay.hostPlayer), NET_READY_REQUEST);
		NETuint8_t(w, player);
		NETbool(w, bReady);
		NETend(w);
	}
	return true;
}

bool recvReadyRequest(NETQUEUE queue)
{
	ASSERT_HOST_ONLY(return true);

	auto r = NETbeginDecode(queue, NET_READY_REQUEST);

	UBYTE player;
	bool bReady = false;
	NETuint8_t(r, player);
	NETbool(r, bReady);
	NETend(r);

	if (player >= MAX_CONNECTED_PLAYERS)
	{
		debug(LOG_ERROR, "Invalid NET_READY_REQUEST from player %d: player id = %d",
		      queue.index, (int)player);
		return false;
	}

	if (whosResponsible(player) != queue.index)
	{
		HandleBadParam("NET_READY_REQUEST given incorrect params.", player, queue.index);
		return false;
	}

	// do not allow players to select 'ready' if we are sending a map to them!
	// TODO: make a new icon to show this state?
	if (NetPlay.players[player].fileSendInProgress())
	{
		return false;
	}

	// Sanity-check: players should always have an identity to check "ready"
	const PLAYERSTATS& stats = getMultiStats(player);
	if (stats.identity.empty() && bReady && !NetPlay.players[player].isSpectator)
	{
		// log this!
		debug(LOG_INFO, "Player has empty identity: (player: %u, name: \"%s\", IP: %s)", (unsigned)player, getPlayerName(player), NetPlay.players[player].IPtextAddress);

		// kick the player
		HandleBadParam("NET_READY_REQUEST failed due to player empty identity.", player, queue.index);
		return false;
	}

	if (!NetPlay.players[player].isSpectator && !multiplayPlayersCanCheckReady())
	{
		// silently ignore players trying to check ready when they shouldn't - refresh player info with current state
		NETBroadcastPlayerInfo(player);
		return false;
	}

	bool changedValue = changeReadyStatus((UBYTE)player, bReady);
	if (changedValue && wz_command_interface_enabled())
	{
		const auto& identity = getOutputPlayerIdentity(player);
		std::string playerPublicKeyB64 = base64Encode(identity.toBytes(EcKey::Public));
		std::string playerIdentityHash = identity.publicHashString();
		std::string playerVerifiedStatus = (ingame.VerifiedIdentity[player]) ? "V" : "?";
		std::string playerName = getPlayerName(player);
		std::string playerNameB64 = base64Encode(std::vector<unsigned char>(playerName.begin(), playerName.end()));
		wz_command_interface_output("WZEVENT: readyStatus=%d: %" PRIu32 " %s %s %s %s %s\n", bReady ? 1 : 0, player, playerPublicKeyB64.c_str(), playerIdentityHash.c_str(), playerVerifiedStatus.c_str(), playerNameB64.c_str(), NetPlay.players[player].IPtextAddress);

		wz_command_interface_output_room_status_json();
	}
	return changedValue;
}

static bool changeReadyStatusImpl(UBYTE player, bool bReady, bool skipBroadcastUpdate)
{
	bool changedValue = NetPlay.players[player].ready != bReady;
	NetPlay.players[player].ready = bReady;
	if (changedValue)
	{
		if (bReady)
		{
			auto now = std::chrono::steady_clock::now();
			if (ingame.lastNotReadyTimes[player].has_value())
			{
				// accumulate time spent since the player last went "not ready"
				ingame.secondsNotReady[player] += std::chrono::duration_cast<std::chrono::seconds>(now - ingame.lastNotReadyTimes[player].value()).count();
				ingame.lastNotReadyTimes[player].reset();
			}
			ingame.lastReadyTimes[player] = now;
		}
		else
		{
			if (multiplayPlayersShouldCheckReady())
			{
				ingame.lastNotReadyTimes[player] = std::chrono::steady_clock::now();
			}
		}
	}
	if (!skipBroadcastUpdate)
	{
		NETBroadcastPlayerInfo(player);
	}
	netPlayersUpdated = true;
	// Player is fast! Clicked the "Ready" button before we had a chance to ping him/her
	// change PingTime to some value less than PING_LIMIT, so that multiplayPlayersReady
	// doesnt block
	ingame.PingTimes[player] = ingame.PingTimes[player] == PING_LIMIT ? 1 : ingame.PingTimes[player];
	return changedValue;
}

bool changeReadyStatus(UBYTE player, bool bReady)
{
	return changeReadyStatusImpl(player, bReady, false);
}

static void informIfAdminChangedOtherPosition(uint32_t targetPlayerIdx, uint32_t responsibleIdx)
{
	if (!shouldInformOfAdminAction(targetPlayerIdx, responsibleIdx))
	{
		return;
	}

	sendQuickChat(WzQuickChatMessage::INTERNAL_ADMIN_ACTION_NOTICE, realSelectedPlayer, WzQuickChatTargeting::targetAll(), WzQuickChatDataContexts::INTERNAL_ADMIN_ACTION_NOTICE::constructMessageData(WzQuickChatDataContexts::INTERNAL_ADMIN_ACTION_NOTICE::Context::Position, responsibleIdx, targetPlayerIdx));

	std::string senderPublicKeyB64 = base64Encode(getOutputPlayerIdentity(responsibleIdx).toBytes(EcKey::Public));
	debug(LOG_INFO, "Admin %s (%s) changed position of player (%s) to: %d", getPlayerName(responsibleIdx), senderPublicKeyB64.c_str(), getPlayerName(targetPlayerIdx), NetPlay.players[targetPlayerIdx].position);
}

static bool changePosition(UBYTE player, UBYTE position, uint32_t responsibleIdx)
{
	ASSERT_HOST_ONLY(return false);
	ASSERT_OR_RETURN(false, player < MAX_PLAYERS, "Invalid player idx: %" PRIu8, player);
	int i;

	if (NetPlay.players[player].position == position)
	{
		// nothing to do
		return false;
	}

	for (i = 0; i < MAX_PLAYERS; i++)
	{
		if (NetPlay.players[i].position == position)
		{
			if (!isHumanPlayer(i) || isPlayerHostOrAdmin(responsibleIdx))
			{
				debug(LOG_NET, "Swapping positions between players %d(%d) and %d(%d)",
					  player, NetPlay.players[player].position, i, NetPlay.players[i].position);
				std::swap(NetPlay.players[i].position, NetPlay.players[player].position);
				std::swap(NetPlay.players[i].team, NetPlay.players[player].team);
				if (NetPlay.players[player].ready && isHumanPlayer(player) && ingame.JoiningInProgress[player])
				{
					changeReadyStatusImpl(player, false, true);
				}
				if (NetPlay.players[i].ready && isHumanPlayer(i) && ingame.JoiningInProgress[i])
				{
					changeReadyStatusImpl(i, false, true);
				}
				NETBroadcastTwoPlayerInfo(player, i);
				informIfAdminChangedOtherPosition(player, responsibleIdx);
				netPlayersUpdated = true;
				return true;
			}
			else
			{
				debug(LOG_INFO, "Unable to swap positions between players %d(%d) and %d(%d) - lack of privileges",
					  player, NetPlay.players[player].position, i, NetPlay.players[i].position);
				return false;
			}
		}
	}
	debug(LOG_ERROR, "Failed to swap positions for player %d, position %d", (int)player, (int)position);
	if (player < game.maxPlayers && position < game.maxPlayers)
	{
		debug(LOG_NET, "corrupted positions: player (%u) new position (%u) old position (%d)", player, position, NetPlay.players[player].position);
		// Positions were corrupted. Attempt to fix.
		NetPlay.players[player].position = position;
		if (NetPlay.players[player].ready && isHumanPlayer(player) && ingame.JoiningInProgress[player])
		{
			changeReadyStatusImpl(player, false, true);
		}
		NETBroadcastPlayerInfo(player);
		informIfAdminChangedOtherPosition(player, responsibleIdx);
		netPlayersUpdated = true;
		return true;
	}
	return false;
}

static void informIfAdminChangedOtherColor(uint32_t targetPlayerIdx, uint32_t responsibleIdx)
{
	if (!shouldInformOfAdminAction(targetPlayerIdx, responsibleIdx))
	{
		return;
	}

	sendQuickChat(WzQuickChatMessage::INTERNAL_ADMIN_ACTION_NOTICE, realSelectedPlayer, WzQuickChatTargeting::targetAll(), WzQuickChatDataContexts::INTERNAL_ADMIN_ACTION_NOTICE::constructMessageData(WzQuickChatDataContexts::INTERNAL_ADMIN_ACTION_NOTICE::Context::Color, responsibleIdx, targetPlayerIdx));

	std::string senderPublicKeyB64 = base64Encode(getOutputPlayerIdentity(responsibleIdx).toBytes(EcKey::Public));
	debug(LOG_INFO, "Admin %s (%s) changed color of player ([%u] %s) to: [%d] %s", getPlayerName(responsibleIdx), senderPublicKeyB64.c_str(), NetPlay.players[targetPlayerIdx].position, getPlayerName(targetPlayerIdx), NetPlay.players[targetPlayerIdx].colour, getPlayerColourName(targetPlayerIdx));
}

bool changeColour(unsigned player, int col, uint32_t responsibleIdx)
{
	if (col < 0 || col >= MAX_PLAYERS_IN_GUI)
	{
		return false;
	}

	if (player >= MAX_PLAYERS)
	{
		return false;
	}

	if (getPlayerColour(player) == col)
	{
		return false;  // Nothing to do.
	}

	for (unsigned i = 0; i < MAX_PLAYERS; ++i)
	{
		if (getPlayerColour(i) == col)
		{
			if (!isPlayerHostOrAdmin(responsibleIdx) && NetPlay.players[i].allocated)
			{
				return false;  // May not swap.
			}

			debug(LOG_NET, "Swapping colours between players %d(%d) and %d(%d)",
			      player, getPlayerColour(player), i, getPlayerColour(i));
			setPlayerColour(i, getPlayerColour(player));
			setPlayerColour(player, col);
			NETBroadcastTwoPlayerInfo(player, i);
			informIfAdminChangedOtherColor(player, responsibleIdx);
			netPlayersUpdated = true;
			return true;
		}
	}
	debug(LOG_ERROR, "Failed to swap colours for player %d, colour %d", (int)player, (int)col);
	if (player < game.maxPlayers && col < MAX_PLAYERS)
	{
		// Colours were corrupted. Attempt to fix.
		debug(LOG_NET, "corrupted colours: player (%u) new colour (%u) old colour (%d)", player, col, NetPlay.players[player].colour);
		setPlayerColour(player, col);
		NETBroadcastPlayerInfo(player);
		informIfAdminChangedOtherColor(player, responsibleIdx);
		netPlayersUpdated = true;
		return true;
	}
	return false;
}

static void informIfAdminChangedOtherFaction(uint32_t targetPlayerIdx, uint32_t responsibleIdx)
{
	if (!shouldInformOfAdminAction(targetPlayerIdx, responsibleIdx))
	{
		return;
	}

	sendQuickChat(WzQuickChatMessage::INTERNAL_ADMIN_ACTION_NOTICE, realSelectedPlayer, WzQuickChatTargeting::targetAll(), WzQuickChatDataContexts::INTERNAL_ADMIN_ACTION_NOTICE::constructMessageData(WzQuickChatDataContexts::INTERNAL_ADMIN_ACTION_NOTICE::Context::Faction, responsibleIdx, targetPlayerIdx));

	std::string senderPublicKeyB64 = base64Encode(getOutputPlayerIdentity(responsibleIdx).toBytes(EcKey::Public));
	debug(LOG_INFO, "Admin %s (%s) changed faction of player ([%u] %s) to: %s", getPlayerName(responsibleIdx), senderPublicKeyB64.c_str(), NetPlay.players[targetPlayerIdx].position, getPlayerName(targetPlayerIdx), to_localized_string(static_cast<FactionID>(NetPlay.players[targetPlayerIdx].faction)));
}

bool changeFaction(unsigned player, FactionID faction, uint32_t responsibleIdx)
{
	if (player >= MAX_PLAYERS)
	{
		return false;
	}

	if (NetPlay.players[player].faction == faction)
	{
		return false;  // Nothing to do.
	}

	NetPlay.players[player].faction = static_cast<FactionID>(faction);
	NETBroadcastPlayerInfo(player);

	informIfAdminChangedOtherFaction(player, responsibleIdx);

	return true;
}

bool recvFactionRequest(NETQUEUE queue)
{
	ASSERT_HOST_ONLY(return true);

	auto r = NETbeginDecode(queue, NET_FACTIONREQUEST);

	UBYTE player, faction;
	NETuint8_t(r, player);
	NETuint8_t(r, faction);
	NETend(r);

	if (player >= MAX_PLAYERS)
	{
		debug(LOG_ERROR, "Invalid NET_FACTIONREQUEST from player %d: Tried to change player %d to faction %d",
		      queue.index, (int)player, (int)faction);
		return false;
	}

	if (whosResponsible(player) != queue.index && !NetPlay.players[queue.index].isAdmin)
	{
		HandleBadParam("NET_FACTIONREQUEST given incorrect params.", player, queue.index);
		return false;
	}

	auto newFactionId = uintToFactionID(faction);
	if (!newFactionId.has_value())
	{
		HandleBadParam("NET_FACTIONREQUEST given incorrect params.", player, queue.index);
		return false;
	}

	return changeFaction(player, newFactionId.value(), queue.index);
}

bool recvColourRequest(NETQUEUE queue)
{
	ASSERT_HOST_ONLY(return true);

	auto r = NETbeginDecode(queue, NET_COLOURREQUEST);

	UBYTE player, col;
	NETuint8_t(r, player);
	NETuint8_t(r, col);
	NETend(r);

	if (player >= MAX_PLAYERS)
	{
		debug(LOG_ERROR, "Invalid NET_COLOURREQUEST from player %d: Tried to change player %d to colour %d",
		      queue.index, (int)player, (int)col);
		return false;
	}

	if (whosResponsible(player) != queue.index && !NetPlay.players[queue.index].isAdmin)
	{
		HandleBadParam("NET_COLOURREQUEST given incorrect params.", player, queue.index);
		return false;
	}

	return changeColour(player, col, queue.index);
}

bool recvPositionRequest(NETQUEUE queue)
{
	ASSERT_HOST_ONLY(return true);

	auto r = NETbeginDecode(queue, NET_POSITIONREQUEST);

	UBYTE	player, position;
	NETuint8_t(r, player);
	NETuint8_t(r, position);
	NETend(r);
	debug(LOG_NET, "Host received position request from player %d to %d", player, position);

	if (player >= MAX_PLAYERS)
	{
		if (recordInvalidMessage(queue.index, NET_POSITIONREQUEST))
		{
			debug(LOG_INFO, "Invalid NET_POSITIONREQUEST from player %d: Tried to change player %d to %d - further ones will not be logged",
			      queue.index, (int)player, (int)position);
		}
		return false;
	}
	if (position >= game.maxPlayers)
	{
		debug(LOG_NET, "NET_POSITIONREQUEST from player %d for position %d, which isn't available", queue.index, (int)position);
		return false;
	}

	if (whosResponsible(player) != queue.index && !NetPlay.players[queue.index].isAdmin)
	{
		HandleBadParam("NET_POSITIONREQUEST given incorrect params.", player, queue.index);
		return false;
	}

	if (locked.position)
	{
		return false;
	}

	if (!changePosition(player, position, queue.index))
	{
		return false;
	}

	wz_command_interface_output_room_status_json(true);
	return true;
}

static bool SendPlayerSlotTypeRequest(uint32_t player, bool isSpectator)
{
	const char* originalPlayerSlotType = (NetPlay.players[player].isSpectator) ? "Spectator" : "Player";
	const char* desiredPlayerSlotType = (isSpectator) ? "Spectator" : "Player";

	// If I'm a spectator, and I ask to be a player, record locally that I gave permission for such a change
	if (!NetPlay.isHost && NetPlay.players[player].isSpectator && !isSpectator)
	{
		bRequestedSelfMoveToPlayers = true;
	}
	if (NetPlay.isHost && NetPlay.players[player].isSpectator && !isSpectator)
	{
		// If the host asks the spectator if they want to be a player, record this so we can appropriately flag that later move as "host initiated"
		bHostRequestedMoveToPlayers[player] = true;
	}

	debug(LOG_NET, "Requesting the host to change our slot type. From %s to %s", originalPlayerSlotType, desiredPlayerSlotType);
	// clients tell the host which player slot type they want (but the host may not allow)
	auto w = NETbeginEncode(NETnetQueue((!NetPlay.isHost) ? NetPlay.hostPlayer : player), NET_PLAYER_SLOTTYPE_REQUEST);
	NETuint32_t(w, player);
	NETbool(w, isSpectator);
	NETend(w);
	return true;
}

enum class SwapPlayerIndexesResult
{
	SUCCESS,
	FAILURE,
	ERROR_HOST_MADE_US_PLAYER_WITHOUT_PERMISSION,
};

// ////////////////////////////////////////////////////////////////////////////

// ////////////////////////////////////////////////////////////////////////////
// box for players.

/*
 * Notify all players of host launching the game
 */
static void SendFireUp()
{
	// A forced backend from the command line wins over the lobby and config, for
	// testing a run under a specific planner. Applied here so it is in place
	// before the first tick.
	if (cli_pathfinding_backend() >= 0)
	{
		game.pathfindingBackend = static_cast<uint16_t>(cli_pathfinding_backend());
	}

	// Pick a random random seed for the synchronised random number generator.
	// The movement benchmark pins it instead, so a scenario reproduces exactly.
	// (So does --gamestate-test-seed.)
	const auto testSeed = gamestate::harness::testGameSeed();
	uint32_t randomSeed = movementBenchActive() ? movementBenchSeed() : testSeed.has_value() ? testSeed.value() : rand();
	if (testSeed.has_value())
	{
		debug(LOG_INFO, "Game random seed: %u (--gamestate-test-seed)", randomSeed);
	}

	debug(LOG_INFO, "Sending NET_FIREUP");

	auto w = NETbeginEncode(NETbroadcastQueue(), NET_FIREUP);
	NETuint32_t(w, randomSeed);
	NETend(w);
	printSearchPath();
	gameSRand(randomSeed);  // Set the seed for the synchronised random number generator. The clients will use the same seed.
}

void to_json(nlohmann::json& j, const KickRedirectInfo& v)
{
	j = nlohmann::json::object();
	j["c"] = v.connList;
	if (v.gamePassword.has_value())
	{
		j["p"] = v.gamePassword.value();
	}
	j["s"] = (v.asSpectator) ? 1 : 0;
}

void from_json(const nlohmann::json& j, KickRedirectInfo& v)
{
	v.connList = j.at("c").get<std::vector<JoinConnectionDescription>>();
	v.gamePassword = nullopt;
	auto it = j.find("p");
	if (it != j.end())
	{
		v.gamePassword = it.value().get<std::string>();
	}
	v.asSpectator = false;
	it = j.find("s");
	if (it != j.end())
	{
		v.asSpectator = it.value().get<uint32_t>() != 0;
	}
}

// host kicks a player from a game.
void kickPlayer(uint32_t player_id, const char *reason, LOBBY_ERROR_TYPES type, bool banPlayer)
{
	ASSERT_HOST_ONLY(return);
	ASSERT_OR_RETURN(, player_id < MAX_CONNECTED_PLAYERS, "Invalid player_id: %" PRIu32, player_id);
	ASSERT_OR_RETURN(, player_id != NetPlay.hostPlayer, "Can't kick the host");
	if (NETplayerWasKicked(player_id))
	{
		debug(LOG_NET, "Player %" PRIu32 " was already kicked", player_id);
		return;
	}

	debug(LOG_INFO, "Kicking player %u (%s). Reason: %s", (unsigned int)player_id, getPlayerName(player_id), reason);

	// send a kick msg
	auto w = NETbeginEncode(NETbroadcastQueue(), NET_KICK);
	NETuint32_t(w, player_id);
	NETstring(w, reason, MAX_KICK_REASON);
	NETenum(w, type);
	NETend(w);
	NETflush();

	ActivityManager::instance().hostKickPlayer(NetPlay.players[player_id], type, reason);

	if (banPlayer && NetPlay.players[player_id].allocated)
	{
		addIPToBanList(NetPlay.players[player_id].IPtextAddress, NetPlay.players[player_id].name);
	}

	NETplayerKicked(player_id);
}

bool kickRedirectPlayer(uint32_t player_id, const KickRedirectInfo& redirectInfo)
{
	ASSERT_HOST_ONLY(return false);
	ASSERT_OR_RETURN(false, player_id < NetPlay.players.size(), "Invalid player_id: %" PRIu32, player_id);
	ASSERT_OR_RETURN(false, player_id != NetPlay.hostPlayer, "Can't kick the host");
	ASSERT_OR_RETURN(false, ingame.localJoiningInProgress, "Only if the game hasn't started yet");

	std::string redirectStr;
	try {
		nlohmann::json obj = redirectInfo;
		redirectStr = obj.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
	}
	catch (const std::exception& e) {
		debug(LOG_ERROR, "Failed to encode redirect string with error: %s", e.what());
		return false;
	}

	if (redirectStr.size() > MAX_KICK_REASON)
	{
		debug(LOG_ERROR, "Encoded redirect string length (%zu) exceeds maximum supported - redirect failed", redirectStr.size());
		return false;
	}

	// send a kick msg, with redirect info, to the player
	LOBBY_ERROR_TYPES type = ERROR_REDIRECT;
	auto w = NETbeginEncode(NETnetQueue(player_id), NET_KICK);
	NETuint32_t(w, player_id);
	NETstring(w, redirectStr.c_str(), MAX_KICK_REASON);
	NETenum(w, type);
	NETend(w);

	// send a kick about this player to everyone else (without the redirect string)
	w = NETbeginEncode(NETbroadcastQueue(player_id), NET_KICK);
	NETuint32_t(w, player_id);
	char emptyReason[1] = {};
	NETstring(w, emptyReason, 0);
	NETenum(w, type);
	NETend(w);

	// flush
	NETflush();

	ActivityManager::instance().hostKickPlayer(NetPlay.players[player_id], type, redirectStr);
	NETplayerKicked(player_id);
	return true;
}

bool kickRedirectPlayer(uint32_t player_id, JoinConnectionDescription::JoinConnectionType connectionType, uint16_t newPort, bool asSpectator, optional<std::string> gamePassword)
{
	ASSERT_HOST_ONLY(return false);

	KickRedirectInfo redirectInfo;
	redirectInfo.connList.push_back(JoinConnectionDescription(connectionType, "=", newPort)); // special "=" value is treated as "same address" on the client side
	redirectInfo.gamePassword = gamePassword;
	redirectInfo.asSpectator = asSpectator;

	return kickRedirectPlayer(player_id, redirectInfo);
}

RoomMessage buildMessage(int32_t sender, const char *text)
{
	switch (sender)
	{
	case SYSTEM_MESSAGE:
		return RoomMessage::system(text);
	case NOTIFY_MESSAGE:
		return RoomMessage::notify(text);
	default:
		if (sender >= 0 && sender < MAX_CONNECTED_PLAYERS)
		{
			return RoomMessage::player(sender, text);
		}

		debug(LOG_ERROR, "Invalid message sender %d.", sender);
		return RoomMessage::system(text);
	}
}

void ChatBoxWidget::initialize()
{
	id = MULTIOP_CHATBOX;
	std::weak_ptr<ChatBoxWidget> weakSelf = std::weak_ptr<ChatBoxWidget>(std::dynamic_pointer_cast<ChatBoxWidget>(shared_from_this()));

	attach(messages = ScrollableListWidget::make());
	messages->setSnapOffset(true);
	messages->setStickToBottom(true);
	messages->setPadding({3, 4, 3, 4});
	messages->setItemSpacing(1);

	handleConsoleMessage = std::make_shared<CONSOLE_MESSAGE_LISTENER>([&](ConsoleMessage const &message) -> void
	{
		addMessage(buildMessage(message.sender, message.text));
	});

	attach(quickChatButton = std::make_shared<ChatBoxButton>());
	setQuickChatButtonDisplay();
	quickChatButton->addOnClickHandler([weakSelf](W_BUTTON& widg) {
		widgScheduleTask([weakSelf]() {
			auto strongParentForm = weakSelf.lock();
			ASSERT_OR_RETURN(, strongParentForm != nullptr, "No parent form");
			strongParentForm->openQuickChatOverlay();
		});
	});

	if (NetPlay.bComms)
	{
		attach(optionsButton = std::make_shared<ChatBoxButton>());
		optionsButton->setString("\u2699"); // "⚙"
		optionsButton->setTip(_("Chat Options"));
		optionsButton->FontID = font_regular;
		int minButtonWidthForText = iV_GetTextWidth(optionsButton->pText, optionsButton->FontID);
		optionsButton->setGeometry(0, 0, minButtonWidthForText + 10, iV_GetTextLineSize(optionsButton->FontID));
		optionsButton->addOnClickHandler([weakSelf](W_BUTTON& widg) {
			widgScheduleTask([weakSelf]() {
				auto strongParentForm = weakSelf.lock();
				ASSERT_OR_RETURN(, strongParentForm != nullptr, "No parent form");
				strongParentForm->displayOptionsOverlay(strongParentForm->optionsButton);
			});
		});
	}

	W_EDBINIT sEdInit;
	sEdInit.formID = MULTIOP_CHATBOX;
	sEdInit.id = MULTIOP_CHATEDIT;
	sEdInit.pUserData = nullptr;
	sEdInit.pBoxDisplay = displayChatEdit;
	editBox = std::make_shared<W_EDITBOX>(&sEdInit);
	attach(editBox);
	setEditBoxDisplay();
	editBox->setOnReturnHandler([weakSelf](W_EDITBOX& widg) {
		// don't send empty lines to other players in the lobby
		WzString str = widg.getString();
		if (str.isEmpty())
		{
			return;
		}

		auto strongParentForm = weakSelf.lock();
		ASSERT_OR_RETURN(, strongParentForm != nullptr, "No parent form");

		switch (strongParentForm->currentMode)
		{
			case ChatBoxWidget::ChatBoxSendMode::DISABLED:
				displayRoomSystemMessage(_("The host has disabled free chat. Please use Quick Chat."));
				return;
			case ChatBoxWidget::ChatBoxSendMode::HOSTMSG_ONLY:
			case ChatBoxWidget::ChatBoxSendMode::LOCAL_QUICKCHAT_ONLY:
				// Always ensure sent message starts with /hostmsg
				if (!str.startsWith(LOBBY_COMMAND_PREFIX "hostmsg"))
				{
					str = LOBBY_COMMAND_PREFIX "hostmsg " + str;
				}
				break;
			case ChatBoxWidget::ChatBoxSendMode::ENABLED:
				// just send message as-is
				break;
		}

		sendRoomChatMessage(str.toUtf8().c_str(), (strongParentForm->currentMode != ChatBoxWidget::ChatBoxSendMode::ENABLED));
		widg.setString("");
	});
	editBox->setOnTabHandler([weakSelf](W_EDITBOX& widg) -> bool {
		// on tab handler
		widgScheduleTask([weakSelf]() {
			auto strongParentForm = weakSelf.lock();
			ASSERT_OR_RETURN(, strongParentForm != nullptr, "No parent form");
			strongParentForm->openQuickChatOverlay();
		});
		return true;
	});

	consoleAddMessageListener(handleConsoleMessage);

	// Initialize the overlay screen
	quickChatOverlayScreen = W_SCREEN::make();
	auto newRootFrm = W_FULLSCREENOVERLAY_CLICKFORM::make();
	std::weak_ptr<ChatBoxWidget> psWeakChatBoxWidget = std::dynamic_pointer_cast<ChatBoxWidget>(shared_from_this());
	newRootFrm->onClickedFunc = [psWeakChatBoxWidget]() {
		widgScheduleTask([psWeakChatBoxWidget]{
			auto psChatBoxWidget = psWeakChatBoxWidget.lock();
			ASSERT_OR_RETURN(, psChatBoxWidget != nullptr, "ChatBoxWidget is null");
			psChatBoxWidget->closeQuickChatOverlay();
		});
	};
	newRootFrm->onCancelPressed = newRootFrm->onClickedFunc;
	quickChatOverlayScreen->psForm->attach(newRootFrm);

	// Add the Quick Chat form to the overlay screen form
	quickChatForm = createQuickChatForm(WzQuickChatContext::Lobby, [psWeakChatBoxWidget]() {
		// on quick chat sent: close the overlay
		widgScheduleTask([psWeakChatBoxWidget]{
			auto psChatBoxWidget = psWeakChatBoxWidget.lock();
			ASSERT_OR_RETURN(, psChatBoxWidget != nullptr, "ChatBoxWidget is null");
			psChatBoxWidget->closeQuickChatOverlay();
		});
	});
	newRootFrm->attach(quickChatForm);
	quickChatForm->setCalcLayout([psWeakChatBoxWidget](WIDGET* psWidget){
		auto psChatBoxWidget = psWeakChatBoxWidget.lock();
		ASSERT_OR_RETURN(, psChatBoxWidget != nullptr, "ChatBoxWidget is null");
		int quickChatWidth = psChatBoxWidget->width();
		int x0 = psChatBoxWidget->screenPosX();
		int y0 = psChatBoxWidget->calculateQuickChatScreenPosY();
		psWidget->setGeometry(x0, y0, quickChatWidth, psWidget->idealHeight());
	});

	handleUpdateInHostedLobby();
}

void ChatBoxWidget::handleUpdateInHostedLobby()
{
	if (optionsButton)
	{
		if (bInActualHostedLobby)
		{
			optionsButton->setState(0);
		}
		else
		{
			optionsButton->setState(WBUT_DISABLE);
		}
	}
}

void ChatBoxWidget::setQuickChatButtonDisplay()
{
	ASSERT_OR_RETURN(, quickChatButton != nullptr, "No quick chat button?");
	bool compactButtonForm = (currentMode == ChatBoxSendMode::ENABLED);
	if (compactButtonForm)
	{
		quickChatButton->setString("+");
	}
	else
	{
		WzString str = WzString("+ ") + _("Quick Chat");
		quickChatButton->setString(str);
	}
	quickChatButton->setTip(_("Quick Chat"));
	quickChatButton->FontID = font_regular_bold;
	int minButtonWidthForText = iV_GetTextWidth(quickChatButton->pText, quickChatButton->FontID);
	quickChatButton->setGeometry(quickChatButton->x(), quickChatButton->y(), minButtonWidthForText + 20, iV_GetTextLineSize(quickChatButton->FontID));
}

void ChatBoxWidget::setEditBoxDisplay()
{
	switch (currentMode)
	{
		case ChatBoxSendMode::DISABLED:
			editBox->setPlaceholder(_("Press the Tab key to open Quick Chat."));
			editBox->setPlaceholderTextColor(WZCOL_TEXT_MEDIUM);
			editBox->setTip(_("The host has disabled free chat. Please use Quick Chat."));
			editBox->setState(WEDBS_DISABLE);
			break;
		case ChatBoxSendMode::HOSTMSG_ONLY:
			editBox->setPlaceholder(_("Press the Tab key to open Quick Chat."));
			editBox->setPlaceholderTextColor(WZCOL_TEXT_MEDIUM);
			editBox->setTip(_("The host has disabled free chat. Please use Quick Chat or /hostmsg commands."));
			editBox->setState(0);
			break;
		case ChatBoxSendMode::LOCAL_QUICKCHAT_ONLY:
			editBox->setPlaceholder(_("Press the Tab key to open Quick Chat."));
			editBox->setPlaceholderTextColor(WZCOL_TEXT_MEDIUM);
			editBox->setTip(_("Free chat is set to \"Quick Chat Only\" in your Options. Please use Quick Chat or /hostmsg commands."));
			editBox->setState(0);
			break;
		case ChatBoxSendMode::ENABLED:
			editBox->setPlaceholder("");
			editBox->setPlaceholderTextColor(nullopt);
			editBox->setTip("");
			editBox->setState(0);
			break;
	}
}

void ChatBoxWidget::setSendMode(ChatBoxSendMode mode)
{
	if (mode == currentMode)
	{
		return;
	}
	const auto priorMode = currentMode;
	currentMode = mode;
	// Update UI
	setQuickChatButtonDisplay();
	setEditBoxDisplay();
	geometryChanged();
	// message the user
	switch (mode)
	{
		case ChatBoxSendMode::DISABLED:
			displayRoomSystemMessage(_("The host has disabled free chat. Please use Quick Chat."));
			break;
		case ChatBoxSendMode::HOSTMSG_ONLY:
			displayRoomSystemMessage(_("The host has disabled free chat. Please use Quick Chat or /hostmsg commands."));
			break;
		case ChatBoxSendMode::LOCAL_QUICKCHAT_ONLY:
			displayRoomSystemMessage(_("Free chat is set to \"Quick Chat Only\" in your Options. Incoming free chat is hidden. Please use Quick Chat or /hostmsg commands."));
			break;
		case ChatBoxSendMode::ENABLED:
			if (priorMode == ChatBoxSendMode::LOCAL_QUICKCHAT_ONLY)
			{
				displayRoomSystemMessage(_("Free chat is enabled."));
			}
			else
			{
				displayRoomSystemMessage(_("The host has enabled free chat for you."));
			}
			break;
	}
}

int32_t ChatBoxWidget::calculateQuickChatScreenPosY()
{
	int32_t idealQuickChatHeight = quickChatForm->idealHeight();
	// Try to position it above the chat widget
	int32_t screenY0 = screenPosY() - idealQuickChatHeight;
	return std::max(screenY0, 0);
}

void ChatBoxWidget::takeFocus()
{
	if (currentMode != ChatBoxSendMode::DISABLED)
	{
		// give the edit box the focus
		W_CONTEXT context = W_CONTEXT::ZeroContext();
		context.mx			= mouseX();
		context.my			= mouseY();
		editBox->simulateClick(&context, true);
	}
	else
	{
		// when the edit box is disabled, keyboard events (tab, enter) should open the quick chat
		// to handle this, tell the form that the ChatBoxWidget has focus
		if (auto lockedScreen = screenPointer.lock())
		{
			lockedScreen->setFocus(shared_from_this());
			hasFocus = true;
		}
		else
		{
			// If the ChatBoxWidget isn't currently attached to a screen when this is triggered, focus issues may occur
			ASSERT(false, "ChatBoxWidget is not attached to any screen?");
		}
	}
}

void ChatBoxWidget::run(W_CONTEXT *psContext)
{
	if (!hasFocus) { return; }

	if (keyPressed(KEY_TAB))
	{
		std::weak_ptr<ChatBoxWidget> weakSelf = std::weak_ptr<ChatBoxWidget>(std::dynamic_pointer_cast<ChatBoxWidget>(shared_from_this()));
		widgScheduleTask([weakSelf]() {
			auto strongParentForm = weakSelf.lock();
			ASSERT_OR_RETURN(, strongParentForm != nullptr, "No parent form");
			strongParentForm->openQuickChatOverlay();
		});
		inputLoseFocus();
	}
	if (keyPressed(KEY_ESC))
	{
		// "eat" the ESC keypress, just as if the editbox had focus
		inputLoseFocus();
	}
}

void ChatBoxWidget::focusLost()
{
	hasFocus = false;
}

void ChatBoxWidget::openQuickChatOverlay()
{
	quickChatOverlayScreen->screenSizeDidChange(screenWidth, screenHeight, screenWidth, screenHeight); // trigger a screenSizeDidChange so it can relayout (if screen size changed since last time it was registered as an overlay screen)
	widgRegisterOverlayScreen(quickChatOverlayScreen, 1);
	editBox->stopEditing();

	// Set the focus to the quickChatForm by simulating a click on it
	W_CONTEXT context = W_CONTEXT::ZeroContext();
	context.mx			= quickChatForm->screenPosX();
	context.my			= quickChatForm->screenPosY();
	quickChatForm->clicked(&context, WKEY_PRIMARY);
	quickChatForm->released(&context, WKEY_PRIMARY);
}

void ChatBoxWidget::closeQuickChatOverlay()
{
	widgRemoveOverlayScreen(quickChatOverlayScreen);
	// Auto-click edit box
	W_CONTEXT sContext = W_CONTEXT::ZeroContext();
	editBox->clicked(&sContext);
}

ChatBoxWidget::~ChatBoxWidget()
{
	consoleRemoveMessageListener(handleConsoleMessage);
	widgRemoveOverlayScreen(quickChatOverlayScreen);
	if (optionsOverlayScreen)
	{
		widgRemoveOverlayScreen(optionsOverlayScreen);
	}
}

void ChatBoxWidget::displayOptionsOverlay(const std::shared_ptr<WIDGET>& psParent)
{
	auto lockedScreen = screenPointer.lock();
	ASSERT(lockedScreen != nullptr, "The ChatBoxWidget does not have an associated screen pointer?");

	// Initialize the options overlay screen
	optionsOverlayScreen = W_SCREEN::make();
	auto newRootFrm = W_FULLSCREENOVERLAY_CLICKFORM::make();
	std::weak_ptr<W_SCREEN> psWeakOptionsOverlayScreen(optionsOverlayScreen);
	std::weak_ptr<ChatBoxWidget> psWeakChatBoxWidget = std::dynamic_pointer_cast<ChatBoxWidget>(shared_from_this());
	newRootFrm->onClickedFunc = [psWeakOptionsOverlayScreen, psWeakChatBoxWidget]() {
		if (auto psOverlayScreen = psWeakOptionsOverlayScreen.lock())
		{
			widgRemoveOverlayScreen(psOverlayScreen);
		}
		// Destroy Options overlay / overlay screen
		if (auto strongChatBoxWidget = psWeakChatBoxWidget.lock())
		{
			strongChatBoxWidget->optionsOverlayScreen.reset();
		}
	};
	newRootFrm->onCancelPressed = newRootFrm->onClickedFunc;
	optionsOverlayScreen->psForm->attach(newRootFrm);

	// Add the Chat Options form to the overlay screen form
	auto chatOptionsForm = createChatOptionsForm(NetPlay.isHost, []() {
		// on settings change, refresh the chat box to reflect permission changes
		addChatBox();
	});
	newRootFrm->attach(chatOptionsForm);
	chatOptionsForm->setCalcLayout([psWeakChatBoxWidget](WIDGET* psWidget){
		auto psChatBoxWidget = psWeakChatBoxWidget.lock();
		ASSERT_OR_RETURN(, psChatBoxWidget != nullptr, "ChatBoxWidget is null");
		int chatBoxScreenPosX = psChatBoxWidget->screenPosX();
		int chatBoxScreenWidth = psChatBoxWidget->width();
		int idealChatOptionsWidth = psWidget->idealWidth();
		int maxWidth = screenWidth - 40;
		int w = std::min(idealChatOptionsWidth, maxWidth);
		int x0 = chatBoxScreenPosX + (chatBoxScreenWidth - w) / 2;
		// Try to position it above the chat widget
		int idealChatOptionsHeight = psWidget->idealHeight();
		int y0 = std::max(20, psChatBoxWidget->screenPosY() - idealChatOptionsHeight);
		int maxHeight = screenHeight - y0 - 20;
		psWidget->setGeometry(x0, y0, w, std::min(maxHeight, idealChatOptionsHeight));
		// idealHeight may have changed due to the width change, so check and set again...
		int lastIdealChatOptionsHeight = idealChatOptionsHeight;
		idealChatOptionsHeight = psWidget->idealHeight();
		if (lastIdealChatOptionsHeight != idealChatOptionsHeight)
		{
			y0 = std::max(20, psChatBoxWidget->screenPosY() - idealChatOptionsHeight);
			psWidget->setGeometry(x0, y0, w, std::min(maxHeight, idealChatOptionsHeight));
		}
	});

	widgRegisterOverlayScreenOnTopOfScreen(optionsOverlayScreen, lockedScreen);
}


class ChatBoxPlayerNameWidget: public WIDGET
{
public:
	ChatBoxPlayerNameWidget(std::shared_ptr<PlayerReference> const &player):
		WIDGET(WIDG_UNSPECIFIED_TYPE),
		player(player),
		font(font_regular),
		cachedText("", font)
	{
		updateLayout();
		setTransparentToMouse(true);
	}

	void display(int xOffset, int yOffset) override
	{
		auto left = xOffset + x();
		auto top = yOffset + y();
		auto marginLeft = left + leftMargin;
		auto textX = marginLeft + horizontalPadding;
		auto textY = top - cachedText->aboveBase();
		bool isSpectator = (*player)->isSpectator;
		PIELIGHT bckColor = pal_RGBA(0, 0, 0, 70);
		if (!isSpectator)
		{
			bckColor = pal_GetTeamColour((*player)->colour);
		}
		pie_UniTransBoxFill(marginLeft, top, left + width(), top + height(), bckColor);
		cachedText->renderOutlined(textX, textY, WZCOL_WHITE, {0, 0, 0, 128});
	}

	void run(W_CONTEXT *) override
	{
		if (layoutName != (*player)->name)
		{
			updateLayout();
		}
		cachedText.tick();
	}

	int aboveBase()
	{
		return ptsAboveBase;
	}

private:
	std::shared_ptr<PlayerReference> player;
	iV_fonts font;
	WzString layoutName;
	WzCachedText cachedText;
	int32_t horizontalPadding = 3;
	int32_t leftMargin = 3;
	int32_t ptsAboveBase = 0;

	void updateLayout()
	{
		layoutName = (*player)->name;
		cachedText = WzCachedText(layoutName, font);
		ptsAboveBase = cachedText->aboveBase();
		setGeometry(x(), y(), cachedText->width() + leftMargin + 2 * horizontalPadding, cachedText->lineSize());
	}
};

void ChatBoxWidget::addMessage(RoomMessage const &message)
{
	ChatBoxWidget::persistentMessageLocalStorage.push_back(message);
	displayMessage(message);
}

constexpr int MULTIOP_CHATEDITAREA_INSET = 5;
constexpr int MULTIOP_CHATEDITAREA_INTERNAL_PADDING = 6;
constexpr int MULTIOP_CHATEDITAREA_HEIGHT = MULTIOP_CHATEDITH + (MULTIOP_CHATEDITAREA_INSET * 2);

void ChatBoxWidget::geometryChanged()
{
	auto messagesHeight = height() - MULTIOP_CHATEDITAREA_HEIGHT - 1;
	messages->setGeometry(1, 1, width() - 2, messagesHeight);

	int messageEditAreaY0 = messages->y() + messagesHeight + MULTIOP_CHATEDITAREA_INSET;

	quickChatButton->setGeometry(MULTIOP_CHATEDITAREA_INSET, messageEditAreaY0, quickChatButton->width(), MULTIOP_CHATEDITH);
	if (optionsButton)
	{
		optionsButton->setGeometry(width() - MULTIOP_CHATEDITAREA_INSET - optionsButton->width(), messageEditAreaY0, optionsButton->width(), MULTIOP_CHATEDITH);
	}
	int buttonsWidth = quickChatButton->width() + ((optionsButton) ? optionsButton->width() : 0);

	int chatEditBoxWidth = width() - (MULTIOP_CHATEDITAREA_INSET * 2) - buttonsWidth - (MULTIOP_CHATEDITAREA_INTERNAL_PADDING * 2);
	editBox->setGeometry(quickChatButton->x() + quickChatButton->width() + MULTIOP_CHATEDITAREA_INTERNAL_PADDING, messageEditAreaY0, chatEditBoxWidth, MULTIOP_CHATEDITH);
}

void ChatBoxWidget::display(int xOffset, int yOffset)
{
	IntFormAnimated::display(xOffset, yOffset);

	int x0 = xOffset + x();
	int y0 = yOffset + y();

	// draws the line at the bottom of the multiplayer join dialog separating the chat
	// box from the input area
	int messageEditAreaY0 = y0 + messages->y() + messages->height();
	int messageEditAreaX0 = x0;

	pie_UniTransBoxFill(messageEditAreaX0 + 1, messageEditAreaY0, messageEditAreaX0 + width() - 1, y0 + height() - 1, pal_RGBA(0,0,100,80));

	iV_Line(messageEditAreaX0 + 1, messageEditAreaY0, messageEditAreaX0 + width() - 1, messageEditAreaY0, WZCOL_FORM_DARK);
}

void ChatBoxWidget::initializeMessages(bool preserveOldChat)
{
	if (preserveOldChat)
	{
		for (auto message: ChatBoxWidget::persistentMessageLocalStorage)
		{
			displayMessage(message);
		}
	} else {
		ChatBoxWidget::persistentMessageLocalStorage.clear();
	}
}

void ChatBoxWidget::displayMessage(RoomMessage const &message)
{
	auto paragraph = std::make_shared<Paragraph>();

	switch (message.type)
	{
	case RoomMessageSystem:
		paragraph->setFontColour(WZCOL_CONS_TEXT_SYSTEM);
		paragraph->addText(WzString::fromUtf8(message.text));
		break;

	case RoomMessagePlayer:
	{
		ASSERT(message.sender.get() != nullptr, "Null message sender?");
		paragraph->setFont(font_small);
		paragraph->setFontColour({0xc0, 0xc0, 0xc0, 0xff});
		paragraph->addText(WzString::fromUtf8(formatLocalDateTime("%H:%M", message.time)));

		auto playerNameWidget = std::make_shared<ChatBoxPlayerNameWidget>(message.sender);
		paragraph->addWidget(playerNameWidget, playerNameWidget->aboveBase());

		paragraph->setFont(font_regular);
		paragraph->setShadeColour({0, 0, 0, 0});
		bool specSender = (*message.sender)->isSpectator && !message.sender->isHost();
		paragraph->setFontColour((!specSender) ? WZCOL_WHITE : WZCOL_TEXT_MEDIUM);
		paragraph->addText(WzString::format(" %s", message.text.c_str()));

		break;
	}

	case RoomMessageNotify:
	default:
		paragraph->setFontColour(WZCOL_YELLOW);
		paragraph->addText(WzString::fromUtf8(message.text));
		break;
	}

	std::string msgText = message.text;
	std::shared_ptr<PlayerReference> senderCopy = (message.type == RoomMessagePlayer) ? message.sender : nullptr;
	paragraph->addOnClickHandler([msgText, senderCopy](Paragraph& paragraph, WIDGET_KEY key) {
		// take advantage of the fact that this widget is the great-grand-child of the ChatBoxWidget
		auto psParent = paragraph.parent();
		ASSERT_OR_RETURN(, psParent != nullptr, "Expected parent?");
		auto psMessages = std::dynamic_pointer_cast<ScrollableListWidget>(psParent->parent());
		ASSERT_OR_RETURN(, psMessages != nullptr, "Expected grand-parent missing?");
		auto psChatBoxWidget = std::dynamic_pointer_cast<ChatBoxWidget>(psMessages->parent());
		ASSERT_OR_RETURN(, psChatBoxWidget != nullptr, "Expected great-grand-parent missing?");
		// display contextual menu
		psChatBoxWidget->displayParagraphContextualMenu(msgText, senderCopy);
	});

	// Sized once it has its text, so it settles on the height that text wraps to
	paragraph->setGeometry(0, 0, messages->calculateListViewWidth(), 0);

	messages->addItem(paragraph);
}

#define MENU_BUTTONS_PADDING 20

std::shared_ptr<WIDGET> ChatBoxWidget::createParagraphContextualMenuPopoverForm(std::string textToCopy, std::shared_ptr<PlayerReference> sender)
{
	// create all the buttons / option rows
	std::weak_ptr<ChatBoxWidget> weakChatBoxWidget = std::dynamic_pointer_cast<ChatBoxWidget>(shared_from_this());
	auto createOptionsButton = [weakChatBoxWidget](const WzString& text, const std::function<void (W_BUTTON& button)>& onClickFunc) -> std::shared_ptr<W_BUTTON> {
		auto button = std::make_shared<W_BUTTON>();
		button->setString(text);
		button->FontID = font_regular;
		button->displayFunction = PopoverMenuButtonDisplayFunc;
		auto cache = new PopoverMenuButtonDisplayCache();
		button->pUserData = cache;
		cache->text.setText(text, button->FontID);
		button->setOnDelete([](WIDGET *psWidget) {
			assert(psWidget->pUserData != nullptr);
			delete static_cast<PopoverMenuButtonDisplayCache *>(psWidget->pUserData);
			psWidget->pUserData = nullptr;
		});
		int minButtonWidthForText = cache->text.width();
		button->setGeometry(0, 0, minButtonWidthForText + MENU_BUTTONS_PADDING, cache->text.lineSize() + 4);

		// On click, perform the designated onClickHandler and close the popover form / overlay
		button->addOnClickHandler([weakChatBoxWidget, onClickFunc](W_BUTTON& button) {
			if (auto chatBoxWidget = weakChatBoxWidget.lock())
			{
				widgRemoveOverlayScreen(chatBoxWidget->optionsOverlayScreen);
				onClickFunc(button);
				chatBoxWidget->optionsOverlayScreen.reset();
			}
		});
		return button;
	};

	std::vector<std::shared_ptr<WIDGET>> buttons;
	buttons.push_back(createOptionsButton(_("Copy Text to Clipboard"), [weakChatBoxWidget, textToCopy](W_BUTTON& button){
		if (auto chatBoxWidget = weakChatBoxWidget.lock())
		{
			wzSetClipboardText(textToCopy.c_str());
		}
	}));
	if (sender && !sender->isDetached())
	{
		auto senderIdx = sender->originalIndex();
		if (senderIdx != selectedPlayer)
		{
			bool currentlyMuted = ingame.muteChat[senderIdx];
			std::string muteString;
			if (!currentlyMuted)
			{
				muteString = astringf(_("Mute Player: %s"), (*sender)->name);
			}
			else
			{
				muteString = astringf(_("Unmute Player: %s"), (*sender)->name);
			}
			buttons.push_back(createOptionsButton(WzString::fromUtf8(muteString), [sender, currentlyMuted](W_BUTTON& button){
				if (!sender->isDetached())
				{
					auto playerIdx = sender->originalIndex();
					setPlayerMuted(playerIdx, !currentlyMuted);
				}
			}));
		}
	}

	// determine required height for all buttons
	int totalButtonHeight = std::accumulate(buttons.begin(), buttons.end(), 0, [](int a, const std::shared_ptr<WIDGET>& b) {
		return a + b->height();
	});
	int maxButtonWidth = (*(std::max_element(buttons.begin(), buttons.end(), [](const std::shared_ptr<WIDGET>& a, const std::shared_ptr<WIDGET>& b){
		return a->width() < b->width();
	})))->width();

	auto itemsList = ScrollableListWidget::make();
	itemsList->setBackgroundColor(WZCOL_MENU_BACKGROUND);
	itemsList->setPadding({3, 4, 3, 4});
	const int itemSpacing = 4;
	itemsList->setItemSpacing(itemSpacing);
	itemsList->setGeometry(itemsList->x(), itemsList->y(), maxButtonWidth + 8, totalButtonHeight + (static_cast<int>(buttons.size()) * itemSpacing) + 6);
	for (auto& button : buttons)
	{
		itemsList->addItem(button);
	}

	return itemsList;
}

void ChatBoxWidget::displayParagraphContextualMenu(const std::string& textToCopy, const std::shared_ptr<PlayerReference>& sender)
{
	auto lockedScreen = screenPointer.lock();
	ASSERT(lockedScreen != nullptr, "The ChatBoxWidget does not have an associated screen pointer?");

	// Initialize the options overlay screen
	optionsOverlayScreen = W_SCREEN::make();
	auto newRootFrm = W_FULLSCREENOVERLAY_CLICKFORM::make();
	newRootFrm->displayFunction = displayChildDropShadows;
	std::weak_ptr<W_SCREEN> psWeakOptionsOverlayScreen(optionsOverlayScreen);
	std::weak_ptr<ChatBoxWidget> psWeakChatBoxWidget = std::dynamic_pointer_cast<ChatBoxWidget>(shared_from_this());
	newRootFrm->onClickedFunc = [psWeakOptionsOverlayScreen, psWeakChatBoxWidget]() {
		if (auto psOverlayScreen = psWeakOptionsOverlayScreen.lock())
		{
			widgRemoveOverlayScreen(psOverlayScreen);
		}
		// Destroy Options overlay / overlay screen
		if (auto strongChatBoxWidget = psWeakChatBoxWidget.lock())
		{
			strongChatBoxWidget->optionsOverlayScreen.reset();
		}
	};
	newRootFrm->onCancelPressed = newRootFrm->onClickedFunc;
	optionsOverlayScreen->psForm->attach(newRootFrm);

	// Create the pop-over form
	auto optionsPopOver = createParagraphContextualMenuPopoverForm(textToCopy, sender);
	newRootFrm->attach(optionsPopOver);

	// Position the pop-over form - use current mouse position
	int popOverX0 = std::min<int>(mouseX(), screenWidth - optionsPopOver->width());
	int popOverY0 = std::min<int>(mouseY(), screenHeight - optionsPopOver->height());
	optionsPopOver->move(popOverX0, popOverY0);

	widgRegisterOverlayScreenOnTopOfScreen(optionsOverlayScreen, lockedScreen);
}

static void addChatBox(bool preserveOldChat)
{
	if (ingame.side == InGameSide::HOST_OR_SINGLEPLAYER) { return; }   // MOD: das Gefechtsmenü hat keinen Chat
	if (widgGetFromID(psWScreen, FRONTEND_TOPFORM))
	{
		widgDelete(psWScreen, FRONTEND_TOPFORM);
	}

	if (headlessGameMode())
	{
		return;
	}

	auto desiredSendMode = ChatBoxWidget::ChatBoxSendMode::ENABLED;
	if (selectedPlayer >= MAX_CONNECTED_PLAYERS || !ingame.hostChatPermissions[selectedPlayer])
	{
		desiredSendMode = ChatBoxWidget::ChatBoxSendMode::HOSTMSG_ONLY;
	}
	else if (isLocalQuickChatOnlyMode())
	{
		desiredSendMode = ChatBoxWidget::ChatBoxSendMode::LOCAL_QUICKCHAT_ONLY;
	}

	auto psExistingChatBoxWidget = widgGetFromID(psWScreen, MULTIOP_CHATBOX);
	if (psExistingChatBoxWidget)
	{
		// chat is already up
		// update send mode if needed
		if (auto chatBox = dynamic_cast<ChatBoxWidget *>(psExistingChatBoxWidget))
		{
			chatBox->setSendMode(desiredSendMode);
		}
		return;
	}

	WIDGET *parent = widgGetFromID(psWScreen, FRONTEND_BACKDROP);
	auto chatBox = ChatBoxWidget::make();
	parent->attach(chatBox);
	chatBox->setCalcLayout(LAMBDA_CALCLAYOUT_SIMPLE({
		if (auto parent = psWidget->parent())
		{
			psWidget->setGeometry(MULTIOP_CHATBOXX, MULTIOP_CHATBOXY, MULTIOP_CHATBOXW, parent->height() - MULTIOP_CHATBOXY);
		}
	}));
	chatBox->setSendMode(desiredSendMode);
	chatBox->initializeMessages(preserveOldChat);

	addSideText(FRONTEND_SIDETEXT4, MULTIOP_CHATBOXX - 6, MULTIOP_CHATBOXY, _("CHAT"));

	if (!getModList().empty())
	{
		WzString modListMessage = _("Mod: ");
		modListMessage += getModList().c_str();
		displayRoomSystemMessage(modListMessage.toUtf8().c_str());
	}
}

// ////////////////////////////////////////////////////////////////////////////
static void updateInActualHostedLobby(bool value)
{
	bInActualHostedLobby = value;
	auto pChatBox = dynamic_cast<ChatBoxWidget *>(widgGetFromID(psWScreen, MULTIOP_CHATBOX));
	if (pChatBox)
	{
		pChatBox->handleUpdateInHostedLobby();
	}
}

////////////////////////////////////////////////////////////////////////////
static void stopJoining(std::shared_ptr<WzTitleUI> parent, LOBBY_ERROR_TYPES errorResult)
{
	updateInActualHostedLobby(false);

	reloadMPConfig(); // reload own settings
	cancelOrDismissVoteNotifications();
	cancelOrDismissNotificationIfTag([](const std::string& tag) {
		return (tag.rfind(SLOTTYPE_TAG_PREFIX, 0) == 0);
	});

	debug(LOG_NET, "player %u (Host is %s) stopping.", selectedPlayer, NetPlay.isHost ? "true" : "false");

	pie_LoadBackDrop(SCREEN_RANDOMBDROP);

	if (NetPlay.isHost) // cancel a hosted game.
	{
		// annouce we are leaving...
		debug(LOG_NET, "Host is quitting game...");
		auto w = NETbeginEncode(NETbroadcastQueue(), NET_HOST_DROPPED);
		NETend(w);
		sendLeavingMsg();								// say goodbye
		NETclose();										// quit running game.
		ActivityManager::instance().hostLobbyQuit(errorResult);
		changeTitleUI(wzTitleUICurrent);				// refresh options screen.
		ingame.localJoiningInProgress = false;
		return;
	}
	else if (ingame.localJoiningInProgress)				// cancel a joined game.
	{
		auto origInGameSide = ingame.side;

		debug(LOG_NET, "Canceling game...");
		sendLeavingMsg();								// say goodbye
		NETclose();										// quit running game.

		ingame.localJoiningInProgress = false;			// reset local flags
		ingame.localOptionsReceived = false;

		if (origInGameSide == InGameSide::MULTIPLAYER_CLIENT)
		{
			saveMultiOptionPrefValues(sPlayer, selectedPlayer); // persist any changes to multioption preferences

			ingame.side = InGameSide::HOST_OR_SINGLEPLAYER; // must reset to default so that rebuildSearchPath properly rebuilds local mods paths
			bool needsLevReload = !game.modHashes.empty();
			game.modHashes.clear(); // must clear this so that when search paths are reloaded we don't reload mods downloaded for the last game
			rebuildSearchPath(mod_multiplay, true);
			if (needsLevReload)
			{
				// Clear & reload level list
				levShutDown();
				levInitialise();
				pal_Init(); // Update palettes.
				if (!buildMapList(false))
				{
					debug(LOG_FATAL, "Failed to rebuild map / level list?");
				}
			}
		}

		// joining and host was transferred.
		if (origInGameSide == InGameSide::MULTIPLAYER_CLIENT && NetPlay.isHost)
		{
			NetPlay.isHost = false;
		}

		ActivityManager::instance().joinedLobbyQuit(errorResult);
		if (parent)
		{
			changeTitleUI(parent);
		}
		else
		{
			changeTitleMode(TITLE);   // (30.11.) no multiplayer menu any more
		}

		selectedPlayer = 0;
		realSelectedPlayer = 0;
		return;
	}
	debug(LOG_NET, "We have stopped joining.");
	ActivityManager::instance().joinedLobbyQuit(errorResult);
	changeTitleUI(parent);
	selectedPlayer = 0;
	realSelectedPlayer = 0;
	for (auto& player : NetPlay.players)
	{
		player.resetAll();
	}
	NetPlay.players.resize(MAX_CONNECTED_PLAYERS);
	for (size_t i = 0; i < NetPlay.scriptSetPlayerDataStrings.size(); i++)
	{
		NetPlay.scriptSetPlayerDataStrings[i].clear();
	}
}

static void resetPlayerPositions()
{
	// Reset players' positions or bad things could happen to scavenger slot

	for (unsigned int i = 0; i < MAX_CONNECTED_PLAYERS; ++i)
	{
		NetPlay.players[i].position = i;
		NetPlay.players[i].team = i;
		NETBroadcastPlayerInfo(i);
	}
}

static unsigned int repositionHumanSlots()
{
	unsigned int pos = 0;

	// First, put human players at the top
	for (unsigned int i = 0; i < MAX_PLAYERS; ++i)
	{
		if (isHumanPlayer(i))
		{
			// Skip the scavenger slot
			if (game.mapHasScavengers && pos == scavengerSlot())
			{
				++pos;
			}
			NetPlay.players[i].position = pos;
			NETBroadcastPlayerInfo(i);
			++pos;
		}
	}

	return pos;
}

static void updateMapSettings(LEVEL_DATASET *mapData)
{
	ASSERT_OR_RETURN(, mapData != nullptr, "Invalid mapData?");
	sstrcpy(game.map, mapData->pName.c_str());
	game.hash = levGetFileHash(mapData);
	game.maxPlayers = mapData->players;
	game.isMapMod = CheckForMod(mapData->realFileName);
	game.isRandom = CheckForRandom(mapData->realFileName, mapData->apDataFiles[0].c_str());
}

bool blindModeFromStr(const WzString& str, BLIND_MODE& mode_output)
{
	const std::unordered_map<WzString, BLIND_MODE> mappings = {
		{"none", BLIND_MODE::NONE},
		{"blind_lobby", BLIND_MODE::BLIND_LOBBY},
		{"blind_lobby_simple_lobby", BLIND_MODE::BLIND_LOBBY_SIMPLE_LOBBY},
		{"blind_game", BLIND_MODE::BLIND_GAME},
		{"blind_game_simple_lobby", BLIND_MODE::BLIND_GAME_SIMPLE_LOBBY},
	};

	auto it = mappings.find(str);
	if (it != mappings.end())
	{
		mode_output = it->second;
		return true;
	}

	mode_output = BLIND_MODE::NONE;
	return false;
}

static bool loadMapChallengeSettings(WzConfig& ini)
{
	ini.beginGroup("locked"); // GUI lockdown
	{
		locked.power = ini.value("power", challengeActive).toBool();
		locked.alliances = ini.value("alliances", challengeActive).toBool();
		locked.teams = ini.value("teams", challengeActive).toBool();
		locked.difficulty = ini.value("difficulty", challengeActive).toBool();
		locked.ai = ini.value("ai", challengeActive).toBool();
		locked.scavengers = ini.value("scavengers", challengeActive).toBool();
		locked.position = ini.value("position", challengeActive).toBool();
		locked.bases = ini.value("bases", challengeActive).toBool();
		locked.spectators = ini.value("spectators", challengeActive).toBool();
		locked.name = ini.value("name", false).toBool();
		locked.readybeforefull = ini.value("readybeforefull", false).toBool();
		locked.cheats = ini.value("cheats", false).toBool();
	}
	ini.endGroup();

	const bool bIsAutoHostOrAutoGame = getHostLaunch() == HostLaunch::Skirmish;
	if (challengeActive || bIsAutoHostOrAutoGame)
	{
		ini.beginGroup("challenge");
		{
			char mapName[256] = {0};
			sstrcpy(mapName, ini.value("map", game.map).toWzString().toUtf8().c_str());
			if (corridorDumpActive())
			{
				sstrcpy(mapName, corridorDumpMapName());   // dump the map named on the command line, not the config placeholder
			}
			Sha256 mapHash = levGetMapNameHash(mapName);

			LEVEL_DATASET* mapData = levFindDataSet(mapName, &mapHash);
			if (!mapData)
			{
				code_part log_level = (bIsAutoHostOrAutoGame) ? LOG_ERROR : LOG_FATAL;
				debug(log_level, "Map %s not found!", mapName);
				if (wz_command_interface_enabled())
				{
					std::string mapNameB64 = base64Encode(std::vector<unsigned char>(mapName, mapName + strlen(mapName)));
					wz_command_interface_output("WZEVENT: mapNotFound: %s %s\n", mapNameB64.c_str(), mapHash.toString().c_str());
				}
				if (bIsAutoHostOrAutoGame && headlessGameMode())
				{
					wzQuit(1);
				}
				return false;
			}
			sstrcpy(game.map, mapName);
			game.hash = mapHash;
			game.maxPlayers = mapData->players;

			uint8_t configuredMaxPlayers = ini.value("maxPlayers", game.maxPlayers).toUInt();
			game.maxPlayers = std::min(std::max((uint8_t)1u, configuredMaxPlayers), game.maxPlayers);
			game.scavengers = ini.value("scavengers", game.scavengers).toInt();
			game.alliance = ini.value("alliances", ALLIANCES_TEAMS).toInt();
			game.power = ini.value("powerLevel", game.power).toInt();
			game.base = ini.value("bases", game.base + 1).toInt() - 1;		// count from 1 like the humans do
			sstrcpy(game.name, ini.value("name").toWzString().toUtf8().c_str());
			game.techLevel = ini.value("techLevel", game.techLevel).toInt();
			game.pathfindingBackend = static_cast<uint16_t>(ini.value("pathfindingBackend", game.pathfindingBackend).toInt());

			// Allow making the host a spectator (for MP games)
			spectatorHost = ini.value("spectatorHost", false).toBool();

			// Allow configuring of open spectator slots (for MP games)
			unsigned int openSpectatorSlots_uint = ini.value("openSpectatorSlots", 0).toUInt();
			defaultOpenSpectatorSlots = static_cast<uint16_t>(std::min<unsigned int>(openSpectatorSlots_uint, MAX_SPECTATOR_SLOTS));

			// Allow setting "blind mode"
			WzString blindMode_str = ini.value("blindMode", "none").toWzString();
			if (!blindModeFromStr(blindMode_str, game.blindMode))
			{
				debug(LOG_ERROR, "Invalid blindMode (%s) specified in config .json - ignoring", blindMode_str.toUtf8().c_str());
			}

			// Allow setting gamePassword
			WzString gamePass_str = ini.value("gamePassword", "").toWzString();
			if (!gamePass_str.isEmpty())
			{
				NETsetGamePassword(gamePass_str.toUtf8().c_str());
			}

			// DEPRECATED: This seems to have been odd workaround for not having the locked group handled.
			//             Keeping it around in case mods use it.
			locked.position = !ini.value("allowPositionChange", !locked.position).toBool();
		}
		ini.endGroup();
	}
	else
	{
		ini.beginGroup("defaults");
		{
			game.scavengers = ini.value("scavengers", game.scavengers).toInt();
			game.base = ini.value("bases", game.base).toInt();
			game.alliance = ini.value("alliances", game.alliance).toInt();
			game.power = ini.value("powerLevel", game.power).toInt();
		}
		ini.endGroup();
	}

	return true;
}


static void resolveAIForPlayer(int player, WzString& aiValue)
{
	if (aiValue.compare("null") == 0)
	{
		return;
	}

	// strip given path down to filename
	WzString filename = WzString::fromUtf8(WzPathInfo::fromPlatformIndependentPath(aiValue.toUtf8()).fileName().c_str());

	// look up AI value in vector of known skirmish AIs
	for (unsigned ai = 0; ai < aidata.size(); ++ai)
	{
		if (filename == aidata[ai].js || aiValue == aidata[ai].js)
		{
			NetPlay.players[player].ai = ai;
			return;
		}
	}

	// did not find from known skirmish AIs, assume custom AI
	NetPlay.players[player].ai = AI_CUSTOM;
}

static void loadMapPlayerSettings(WzConfig& ini)
{
	for (int i = 0; i < MAX_PLAYERS; i++)
	{
		ini.beginGroup("player_" + WzString::number(i));
		if (ini.contains("team"))
		{
			NetPlay.players[i].team = ini.value("team").toInt();
		}
		else if (challengeActive) // team is a required key for challenges
		{
			NetPlay.players[i].ai = AI_CLOSED;
		}

		/* Load pre-configured AIs */
		if (ini.contains("ai"))
		{
			WzString val = ini.value("ai").toWzString();
			resolveAIForPlayer(i, val);
		}

		// MOD (Wunsch 04.12. 14:15 "alle Kanon-Farben"): Herausforderungen (Feldzug) duerfen die Spielerfarbe festlegen
		if (challengeActive && ini.contains("colour"))
		{
			setPlayerColour(i, static_cast<UDWORD>(std::clamp(ini.value("colour").toInt(), 0, MAX_PLAYERS - 1)));
		}

		/* Try finding a name field, if not found use AI names for AI players if in SP skirmish */
		if (ini.contains("name"))
		{
			setPlayerName(i, ini.value("name").toWzString().toUtf8().c_str());
		}
		else if (!NetPlay.bComms && i != selectedPlayer)
		{
			setPlayerName(i, getAIName(i));
		}

		NetPlay.players[i].position = MAX_PLAYERS;  // Invalid value, fix later.
		if (ini.contains("position"))
		{
			NetPlay.players[i].position = std::min(std::max(ini.value("position").toInt(), 0), MAX_PLAYERS);
		}
		if (ini.contains("difficulty"))
		{
			/* If difficulty is set, but we have no AI, use default */
			if (!ini.contains("ai"))
			{
				NetPlay.players[i].ai = 0;
			}

			WzString value = ini.value("difficulty", "Medium").toWzString();
			for (unsigned j = 0; j < difficultyList.size(); ++j)
			{
				if (strcasecmp(difficultyList[j], value.toUtf8().c_str()) == 0)
				{
					NetPlay.players[i].difficulty = difficultyValue[j];
				}
			}
		}
		if (ini.contains("faction"))
		{
			WzString value = ini.value("faction", "Normal").toWzString();
			for (uint8_t f_id = 0; f_id < NUM_FACTIONS; ++f_id)
			{
				const FACTION* faction = getFactionByID(static_cast<FactionID>(f_id));
				if (faction->name == value)
				{
					NetPlay.players[i].faction = static_cast<FactionID>(f_id);
				}
			}
		}
		if (ini.contains("spectator") && !challengeActive)
		{
			NetPlay.players[i].isSpectator = ini.value("spectator", false).toBool();
			if (NetPlay.players[i].isSpectator)
			{
				ASSERT(!ini.contains("ai"), "Player %d is set to be a spectator, but also has the \"ai\" key specified - this is unsupported", i);
				NetPlay.players[i].ai = AI_OPEN;
			}
		}

		if (ini.contains("closed"))
		{
			if (ini.value("closed").toBool())
			{
				NetPlay.players[i].ai = AI_CLOSED;
			}
		}
		ini.endGroup();
	}

	// Fix duplicate or unset player positions.
	PlayerMask havePosition = 0;
	for (int i = 0; i < MAX_PLAYERS; ++i)
	{
		if (NetPlay.players[i].position < MAX_PLAYERS)
		{
			PlayerMask old = havePosition;
			havePosition |= PlayerMask(1) << NetPlay.players[i].position;
			if (havePosition == old)
			{
				ASSERT(false, "Duplicate position %d at index: %d", NetPlay.players[i].position, i);
				NetPlay.players[i].position = MAX_PLAYERS;
			}
		}
	}
	int pos = 0;
	for (int i = 0; i < MAX_PLAYERS; ++i)
	{
		if (NetPlay.players[i].position >= MAX_PLAYERS)
		{
			while ((havePosition & (PlayerMask(1) << pos)) != 0)
			{
				++pos;
			}
			NetPlay.players[i].position = pos;
			++pos;
		}
	}
}

static int playersPerTeam()
{
	for (unsigned numTeams = game.maxPlayers - 1; numTeams > 1; --numTeams)
	{
		if (game.maxPlayers % numTeams == 0)
		{
			return numTeams;
		}
	}
	return 1;
}

static void swapPlayerColours(uint32_t player1, uint32_t player2)
{
	ASSERT_OR_RETURN(, player1 < MAX_PLAYERS && player2 < MAX_PLAYERS, "player1 (%" PRIu32 ") & player2 (%" PRIu32 ") must be < MAX_PLAYERS", player1, player2);
	auto player1Colour = getPlayerColour(player1);
	setPlayerColour(player1, getPlayerColour(player2));
	setPlayerColour(player2, player1Colour);
}

/**
 * Resets all player difficulties, positions, teams and colors etc.
 */
static void resetPlayerConfiguration(const bool bShouldResetLocal = false)
{
	auto selectedPlayerPosition = bShouldResetLocal? 0: NetPlay.players[selectedPlayer].position;
	// The colours are shuffled with rand(), whose state depends on how many rand() calls the loading made
	// (worker threads, effects). Test runs (--gamestate-test-seed) shuffle with their own generator instead,
	// so the same seed always gives the computer players the same colours (and so the same factions).
	const auto testSeed = gamestate::harness::testGameSeed();
	std::minstd_rand testColourRand(testSeed.has_value() ? testSeed.value() + 1u : 1u);
	for (unsigned playerIndex = 0; playerIndex < MAX_PLAYERS_IN_GUI; playerIndex++)
	{
		setPlayerColour(playerIndex, playerIndex);
		const unsigned r = testSeed.has_value() ? static_cast<unsigned>(testColourRand()) : static_cast<unsigned>(rand());
		swapPlayerColours(playerIndex, r % (playerIndex + 1));
		NetPlay.players[playerIndex].position = playerIndex;

		if (!bShouldResetLocal && playerIndex == selectedPlayer)
		{
			continue;
		}

		NetPlay.players[playerIndex].team = playerIndex / playersPerTeam();

		if (NetPlay.bComms)
		{
			NetPlay.players[playerIndex].difficulty =  AIDifficulty::DISABLED;
			NetPlay.players[playerIndex].ai = AI_OPEN;
			clearPlayerName(playerIndex);
			if (playerIndex == PLAYER_FEATURE)
			{
				NetPlay.players[playerIndex].ai = AI_CLOSED;
			}
		}
		else
		{
			NetPlay.players[playerIndex].difficulty = AIDifficulty::DEFAULT;
			NetPlay.players[playerIndex].ai = 0;

			/* ensure all players have a name in One Player Skirmish games */
			setPlayerName(playerIndex, getAIName(playerIndex));
		}
	}

	for (unsigned playerIndex = MAX_PLAYERS_IN_GUI; playerIndex < MAX_CONNECTED_PLAYERS; playerIndex++)
	{
		clearPlayerName(playerIndex);
	}

	if (!bShouldResetLocal && selectedPlayerPosition < game.maxPlayers && selectedPlayer != selectedPlayerPosition) {
		std::swap(NetPlay.players[selectedPlayer].position, NetPlay.players[selectedPlayerPosition].position);
	}

	setPlayerName(selectedPlayer, sPlayer);

	if (selectedPlayer < MAX_PLAYERS)
	{
		for (unsigned playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++)
		{
			if (static_cast<int>(getPlayerColour(playerIndex)) == static_cast<int>(war_GetSPcolor()))	// MOD (26.11.): Farbe aus dem Hauptmenue
			{
				swapPlayerColours(selectedPlayer, playerIndex);
				break;
			}
		}
	}
}

/**
 * Loads challenge and player configurations from level/autohost/test .json-files.
 */
static bool loadMapChallengeAndPlayerSettings(bool forceLoadPlayers = false)
{
	char aFileName[256];
	LEVEL_DATASET* psLevel = levFindDataSet(game.map, &game.hash);

	ASSERT_OR_RETURN(false, psLevel, "No level found for %s", game.map);
	ASSERT_OR_RETURN(false, psLevel->game >= 0 && psLevel->game < LEVEL_MAXFILES, "Invalid psLevel->game: %" PRIi16 " - may be a corrupt level load (%s; hash: %s)", psLevel->game, game.map, game.hash.toString().c_str());
	sstrcpy(aFileName, psLevel->apDataFiles[psLevel->game].c_str());
	aFileName[std::max<size_t>(strlen(aFileName), 4) - 4] = '\0';
	sstrcat(aFileName, ".json");

	WzString ininame = challengeActive ? sRequestResult : aFileName;
	bool warnIfMissing = false;
	if (getHostLaunch() == HostLaunch::Skirmish)
	{
		ininame = "tests/" + WzString::fromUtf8(wz_skirmish_test());
		warnIfMissing = true;
	}

	const bool bIsOnline = NetPlay.bComms && NetPlay.isHost;
	if (!PHYSFS_exists(ininame.toUtf8().c_str()))
	{
		if (warnIfMissing)
		{
			debug(LOG_ERROR, "Missing specified file: %s", ininame.toUtf8().c_str());
		}

		/* Just reset the players if config is not found and host is not started yet */
		if (!bIsOnline) {
			resetPlayerConfiguration();
		}

		return !warnIfMissing; // not treated as fatal failure unless warnIfMissing
	}
	WzConfig ini(ininame, WzConfig::ReadOnly);

	bool retVal = loadMapChallengeSettings(ini);

	/* Do not load player settings if we are already hosting an online match */
	if (!bIsOnline || forceLoadPlayers)
	{
		loadMapPlayerSettings(ini);
	}

	return retVal;
}

bool WzMultiplayerOptionsTitleUI::startHost()
{
	debug(LOG_NET, "MULTIOP_HOST enabled");
	resetLobbyChangeVoteData();
	resetReadyStatus(false);
	removeWildcards((char*)sPlayer);
	for (size_t i = 0; i < MAX_CONNECTED_PLAYERS; i++)
	{
		ingame.PingTimes[i] = 0;
		ingame.VerifiedIdentity[i] = false;
		ingame.muteChat[i] = false;
	}
	resetAllMultiOptionPrefValues();

	if (game.blindMode != BLIND_MODE::NONE)
	{
		generateBlindIdentity();
	}

	const bool bIsAutoHostOrAutoGame = getHostLaunch() == HostLaunch::Skirmish;
	if (!hostCampaign((char*)game.name, (char*)sPlayer, spectatorHost, bIsAutoHostOrAutoGame, defaultOpenSpectatorSlots))
	{
		displayRoomSystemMessage(_("Sorry! Failed to host the game."));
		wz_command_interface_output("WZEVENT: hostingFailed\n");
		if (bIsAutoHostOrAutoGame && headlessGameMode())
		{
			wzQuit(1);
		}
		return false;
	}

	updateInActualHostedLobby(true);

	widgDelete(psWScreen, MULTIOP_REFRESH);
	widgDelete(psWScreen, MULTIOP_FILTER_TOGGLE);

	ingame.localOptionsReceived = true;


	modskirmishui::refresh();
	addChatBox();

	if (game.blindMode != BLIND_MODE::NONE)
	{
		printBlindModeHelpMessagesToConsole();
	}

	return true;
}

/*
 * Process click events on the multiplayer/skirmish options screen
 * 'id' is id of the button that was pressed
 */
void WzMultiplayerOptionsTitleUI::processMultiopWidgets(UDWORD id)
{
	switch (id)
	{
	case CON_CANCEL:

		resetHostLaunch(); // Dont load the autohost file on subsequent hosts
		performedFirstStart = false; // Reset everything
		if (!challengeActive)
		{
			if (NetPlay.bComms && ingame.side == InGameSide::MULTIPLAYER_CLIENT && !NetPlay.isHost)
			{
				// remove a potential "allow" vote if we gracefully leave
				sendLobbyChangeVoteData(0);
			}
			NETGameLocked(false);		// reset status on a cancel
			stopJoining(parent, ERROR_NOERROR);
		}
		else
		{
			NETclose();
			ingame.localJoiningInProgress = false;
			changeTitleMode(SINGLE);
			pie_LoadBackDrop(SCREEN_RANDOMBDROP);
			addChallenges();
		}
		break;
	default:
		break;
	}
}

/* Start a multiplayer or skirmish game */
void startMultiplayerGame()
{
	ASSERT_HOST_ONLY(return);

	wz_command_interface_output("WZEVENT: startMultiplayerGame\n");
	debug(LOG_INFO, "startMultiplayerGame");

	cancelOrDismissNotificationsWithTag(LOBBY_DISABLED_TAG);
	cancelOrDismissNotificationIfTag([](const std::string& tag) {
		return (tag.rfind(SLOTTYPE_TAG_PREFIX, 0) == 0);
	});

	modbiome::startGame(!challengeActive);       // MOD (01.12.): Gelaende-Variante aus dem Gefechtsmenue (Herausforderungen: Standard)
	if (modconquest::battleGreen()) { modbiome::setActive(modbiome::Biome::Gruen); }   // MOD (04.12.): Wald-Sektor der Eroberungskarte
	else if (modconquest::battleDesert()) { modbiome::setActive(modbiome::Biome::MaydayWueste); }   // MOD (05.12. M2): Wuesten-Sektor -> Mayday-Wueste
	modlayer::startGame(!challengeActive);       // MOD (03.12.): Planeten und Ebenen aus dem Gefechtsmenue
	modunitlimit::startGame(!challengeActive);   // MOD (04.12., Punkt 22): Einheiten je Spieler aus dem Gefechtsmenue
	decideWRF();										// set up swrf & game.map
	bMultiPlayer = true;
	bMultiMessages = true;
	NETsetPlayerConnectionStatus(CONNECTIONSTATUS_NORMAL, NET_ALL_PLAYERS);  // reset disconnect conditions
	initLoadingScreen(true);
	if (NetPlay.isHost)
	{
		// This sets the limits to whatever the defaults are for the limiter screen
		// If host sets limits, then we do not need to do the following routine.
		if (!bLimiterLoaded)
		{
			debug(LOG_NET, "limiter was NOT activated, setting defaults");

			auto& controller = ResourceLoadingController::instance();
			ResourceLoadingController::FramePolicy policy;
			policy.showLoadingScreen = true;
			if (!runBlockingResourceLoad(resLoad(controller, "wrf/limiter_data.wrf", 503), policy))
			{
				debug(LOG_INFO, "Unable to load limiter_data.");
			}
			else
			{
				bLimiterLoaded = true;
			}
		}
		else
		{
			debug(LOG_NET, "limiter was activated");
		}

		createLimitSet();
		modfactech::prepareStart();   // MOD (17.11. 15:46): KI-Gegner zufaellige Fraktion, Fraktionsfarben
		debug(LOG_NET, "sending our options to all clients");
		sendOptions();
		ingame.TimeEveryoneIsInGame = nullopt;
		ingame.cheatsLocked = getLockedOptions().cheats;
		ingame.endTime = nullopt;
		SendFireUp();								//bcast a fireup message
	}

	debug(LOG_NET, "title mode STARTGAME is set--Starting Game!");
	changeTitleMode(STARTGAME);

	if (NetPlay.isHost)
	{
		sendHostNotice(WzQuickChatDataContexts::INTERNAL_LOCALIZED_HOST_NOTICE::Context::HostStartingGame);
	}
}

// ////////////////////////////////////////////////////////////////////////////
// Net message handling

void multiClearHostRequestMoveToPlayer(uint32_t playerIdx)
{
	ASSERT_OR_RETURN(, playerIdx < MAX_CONNECTED_PLAYERS, "Invalid playerIdx: %" PRIu32 "", playerIdx);
	if (!NetPlay.isHost) { return; }
	bHostRequestedMoveToPlayers[playerIdx] = false;
}

class WzHostLobbyOperationsInterface : public HostLobbyOperationsInterface
{
public:
	virtual ~WzHostLobbyOperationsInterface() { }

public:
	virtual bool changeTeam(uint32_t player, uint8_t team, uint32_t responsibleIdx) override
	{
		ASSERT_HOST_ONLY(return false);
		ASSERT_OR_RETURN(false, player < MAX_PLAYERS, "Invalid player: %" PRIu32, player);
		ASSERT_OR_RETURN(false, team < MAX_PLAYERS, "Invalid team: %" PRIu8, team);
		if (locked.teams)
		{
			debug(LOG_INFO, "Unable to change team - teams are locked");
			return false;
		}
		if (NetPlay.players[player].team == team)
		{
			// no-op - nothing to do
			return true;
		}
		::changeTeam(player, team, responsibleIdx);
		resetReadyStatus(false, isBlindSimpleLobby(game.blindMode));
		return true;
	}
	virtual bool changePosition(uint32_t player, uint8_t position, uint32_t responsibleIdx) override
	{
		ASSERT_HOST_ONLY(return false);
		ASSERT_OR_RETURN(false, player < MAX_PLAYERS, "Invalid player: %" PRIu32, player);
		ASSERT_OR_RETURN(false, position < game.maxPlayers, "Invalid position: %" PRIu8, position);
		if (locked.position)
		{
			debug(LOG_INFO, "Unable to change position - positions are locked");
			return false;
		}
		if (NetPlay.players[player].position == position)
		{
			// no-op request - nothing to do
			return true;
		}
		if (!::changePosition(player, position, responsibleIdx))
		{
			return false;
		}
		wz_command_interface_output_room_status_json(true);
		return true;
	}
	virtual bool changeBase(uint8_t baseValue) override
	{
		ASSERT_HOST_ONLY(return false);
		ASSERT_OR_RETURN(false, baseValue == CAMP_CLEAN || baseValue == CAMP_BASE || baseValue == CAMP_WALLS, "Invalid baseValue: %" PRIu8, baseValue);
		if (locked.bases)
		{
			debug(LOG_INFO, "Unable to change bases to %" PRIu8 " - bases are locked", baseValue);
			return false;
		}
		game.base = baseValue;
		resetReadyStatus(false);
		sendOptions();
		refreshMultiplayerOptionsTitleUIIfActive(); //refresh to see the proper tech level in the map name
		return true;
	}
	virtual bool changeAlliances(uint8_t allianceValue) override
	{
		ASSERT_HOST_ONLY(return false);
		ASSERT_OR_RETURN(false, allianceValue == NO_ALLIANCES || allianceValue == ALLIANCES || allianceValue == ALLIANCES_UNSHARED || allianceValue == ALLIANCES_TEAMS, "Invalid allianceValue: %" PRIu8, allianceValue);
		if (locked.alliances)
		{
			debug(LOG_INFO, "Unable to change alliances to %" PRIu8 " - alliances are locked", allianceValue);
			return false;
		}
		game.alliance = static_cast<AllianceType>(allianceValue);
		resetReadyStatus(false);
		netPlayersUpdated = true;
		sendOptions();
		refreshMultiplayerOptionsTitleUIIfActive(); //refresh to see the proper tech level in the map name
		return true;
	}
	virtual bool changeScavengers(uint8_t scavsValue) override
	{
		ASSERT_HOST_ONLY(return false);
		ASSERT_OR_RETURN(false, scavsValue == NO_SCAVENGERS || scavsValue == SCAVENGERS || scavsValue == ULTIMATE_SCAVENGERS, "Invalid scavsValue: %" PRIu8, scavsValue);
		if (locked.scavengers)
		{
			debug(LOG_INFO, "Unable to change scavengers to %" PRIu8 " - scavengers are locked", scavsValue);
			return false;
		}
		game.scavengers = scavsValue;
		resetReadyStatus(false);
		netPlayersUpdated = true;
		sendOptions();
		refreshMultiplayerOptionsTitleUIIfActive(); //refresh to see the proper tech level in the map name
		return true;
	}
	virtual bool kickPlayer(uint32_t player, const char *reason, bool ban, uint32_t requester) override
	{
		ASSERT_HOST_ONLY(return false);
		ASSERT_OR_RETURN(false, player != NetPlay.hostPlayer, "Unable to kick the host");
		ASSERT_OR_RETURN(false, player < MAX_CONNECTED_PLAYERS, "Invalid player id: %" PRIu32, player);
		if (!NetPlay.players[player].allocated)
		{
			debug(LOG_INFO, "Unable to kick player: %" PRIu32 " - not a connected human player", player);
			return false;
		}
		sendHostNotice(WzQuickChatDataContexts::INTERNAL_LOCALIZED_HOST_NOTICE::Context::KickingPlayer, (NetPlay.players[player].isSpectator) ? 1 : 0, player);
		::kickPlayer(player, reason, ERROR_KICKED, ban);
		resetReadyStatus(false, shouldSkipReadyResetOnPlayerJoinLeaveEvent());
		return true;
	}
	virtual bool changeHostChatPermissions(uint32_t player, bool freeChatEnabled) override
	{
		ASSERT_HOST_ONLY(return false);
		ASSERT_OR_RETURN(false, player != NetPlay.hostPlayer, "Unable to mute the host");
		ASSERT_OR_RETURN(false, player < MAX_CONNECTED_PLAYERS, "Invalid player id: %" PRIu32, player);
		if (!NetPlay.players[player].allocated)
		{
			debug(LOG_INFO, "Unable to mute / unmute player: %" PRIu32 " - not a connected human player", player);
			return false;
		}
		if (ingame.hostChatPermissions[player] == freeChatEnabled)
		{
			// no change - nothing to do
			return true;
		}
		ingame.hostChatPermissions[player] = freeChatEnabled;
		sendHostConfig();

		// other clients will automatically display a notice of the change, but display one locally for the host as well
		const char *pPlayerName = getPlayerName(player);
		std::string playerNameStr = (pPlayerName) ? pPlayerName : (std::string("[p") + std::to_string(player) + "]");
		std::string msg;
		if (freeChatEnabled)
		{
			msg = astringf(_("Host: Free chat enabled for: %s"), playerNameStr.c_str());
		}
		else
		{
			msg = astringf(_("Host: Free chat muted for: %s"), playerNameStr.c_str());
		}
		displayRoomSystemMessage(msg.c_str());

		if (wz_command_interface_enabled())
		{
			const auto& identity = getOutputPlayerIdentity(player);
			std::string playerPublicKeyB64 = base64Encode(identity.toBytes(EcKey::Public));
			std::string playerIdentityHash = identity.publicHashString();
			std::string playerVerifiedStatus = (ingame.VerifiedIdentity[player]) ? "V" : "?";
			std::string playerName = getPlayerName(player);
			std::string playerNameB64 = base64Encode(std::vector<unsigned char>(playerName.begin(), playerName.end()));
			wz_command_interface_output("WZEVENT: hostChatPermissions=%s: %" PRIu32 " %" PRIu32 " %s %s %s %s %s\n", (freeChatEnabled) ? "Y" : "N", player, gameTime, playerPublicKeyB64.c_str(), playerIdentityHash.c_str(), playerVerifiedStatus.c_str(), playerNameB64.c_str(), NetPlay.players[player].IPtextAddress);
		}

		return true;
	}
	virtual bool movePlayerToSpectators(uint32_t player) override
	{
		ASSERT_HOST_ONLY(return false);
		ASSERT_OR_RETURN(false, player != NetPlay.hostPlayer, "Unable to move the host");
		ASSERT_OR_RETURN(false, player < MAX_PLAYER_SLOTS, "Invalid player id: %" PRIu32, player);
		if (!isHumanPlayer(player))
		{
			debug(LOG_INFO, "Unable to move player: %" PRIu32 " - not a connected human player", player);
			return false;
		}
		auto newSpectatorIdx = NETmovePlayerToSpectatorOnlySlot(player, true);
		if (!newSpectatorIdx.has_value())
		{
			// failure is already logged by NETmovePlayerToSpectatorOnlySlot
			return false;
		}
		sendHostNotice(WzQuickChatDataContexts::INTERNAL_LOCALIZED_HOST_NOTICE::Context::MovingPlayerToSpectators, 0, newSpectatorIdx);
		resetReadyStatus(true);		//reset and send notification to all clients
		return true;
	}
	virtual bool requestMoveSpectatorToPlayers(uint32_t player) override
	{
		ASSERT_HOST_ONLY(return false);
		ASSERT_OR_RETURN(false, player != NetPlay.hostPlayer, "Unable to move the host");
		ASSERT_OR_RETURN(false, player < MAX_CONNECTED_PLAYERS, "Invalid player id: %" PRIu32, player);
		if (!isHumanPlayer(player))
		{
			debug(LOG_INFO, "Unable to move player: %" PRIu32 " - not a connected human player", player);
			return false;
		}

		if (!NetPlay.players[player].isSpectator)
		{
			debug(LOG_INFO, "Unable to move to players: %" PRIu32 " (not a spectator)", player);
			return false;
		}

		// Ask the spectator if they are okay with a move from spectator -> player?
		SendPlayerSlotTypeRequest(player, false);

		sendHostNotice(WzQuickChatDataContexts::INTERNAL_LOCALIZED_HOST_NOTICE::Context::AskingSpectatorToMoveToPlayers, 0, player);
		return true;
	}
	virtual void quitGame(int exitCode) override
	{
		ASSERT_HOST_ONLY(return);
		wzAsyncExecOnMainThread([exitCode]() {
			auto psStrongMultiOptionsTitleUI = currentMultiOptionsTitleUI.lock();
			if (psStrongMultiOptionsTitleUI)
			{
				stopJoining(psStrongMultiOptionsTitleUI->getParentTitleUI(), ERROR_NOERROR);
			}
			wzQuit(exitCode);
		});
	}
};

static WzHostLobbyOperationsInterface cmdInterface;

TITLECODE WzMultiplayerOptionsTitleUI::run()
{
	static UDWORD	lastrefresh = 0;

	bool isHeadless = headlessGameMode();

	// MOD (Wunsch 28.11. 17:34): Test-Knopf im Einheiten-Designer - das Testgelaende startet ohne Halt in den Spieleinstellungen
	if (NetPlay.isHost && (modunittest::consumeAutostart() || modconquest::consumeAutostart() || modtestmap::consumeAutostart()))   // MOD (04.12.): auch Schlacht der Eroberungskarte und leere Testkarte
	{
		sendReadyRequest(selectedPlayer, true);
		startMultiplayerGame();
		return TITLECODE_CONTINUE;
	}

	// update boxes?
	if (netPlayersUpdated || (NetPlay.isHost && mouseDown(MOUSE_LMB) && gameTime - lastrefresh > 500))
	{
		netPlayersUpdated = false;
		lastrefresh = gameTime;
		if (!multiRequestUp && (NetPlay.isHost || ingame.localJoiningInProgress) && !isHeadless)
		{
			requestMapPreviewLoad(false);
			modskirmishui::refresh();
		}
	}


	// if we don't have the focus, then autoclick in the chatbox.
	if (!isHeadless && psWScreen->psFocus.expired() && !isMouseOverScreenOverlayChild(mouseX(), mouseY()) && !mouseDown(MOUSE_LMB))
	{
		auto pChatBox = dynamic_cast<ChatBoxWidget *>(widgGetFromID(psWScreen, MULTIOP_CHATBOX));
		if (pChatBox)
		{
			if (wzSeemsLikeNonTouchPlatform()) // only grab focus for chat edit box on non-touch platforms (i.e. platforms that ought to have a physical keyboard)
			{
				pChatBox->takeFocus();
			}
		}
	}

	// console message history handling
	while (getNumberConsoleMessages() > getConsoleLineInfo())
	{
		removeTopConsoleMessage();
	}
	updateConsoleMessages();								// run the chatbox

	// widget handling

	if (isHeadless)
	{
		return TITLECODE_CONTINUE; // shortcut everything after this in headless mode
	}

	/* Map or player selection is open */
	if (multiRequestUp)
	{
		WidgetTriggers const &triggers = widgRunScreen(psRScreen);
		unsigned id = triggers.empty() ? 0 : triggers.front().widget->id; // Just use first click here, since the next click could be on another menu.

		LEVEL_DATASET *mapData = nullptr;
		bool isHoverPreview = false;
		WzString sTemp;
		if (runMultiRequester(id, &id, &sTemp, &mapData, &isHoverPreview))
		{
			switch (id)
			{
			case MULTIOP_MAP:
				{
					if (isHoverPreview)
					{
						char oldGameMap[128];

						sstrcpy(oldGameMap, game.map);
						Sha256 oldGameHash = game.hash;
						uint8_t oldMaxPlayers = game.maxPlayers;
						bool oldGameIsMapMod = game.isMapMod;
						bool oldGameIsRandom = game.isRandom;

						sstrcpy(game.map, mapData->pName.c_str());
						game.hash = levGetFileHash(mapData);
						game.maxPlayers = mapData->players;
						game.isMapMod = CheckForMod(mapData->realFileName);
						game.isRandom = CheckForRandom(mapData->realFileName, mapData->apDataFiles[0].c_str());
						requestMapPreviewLoad(false, mapData->pName, game.hash);

						/* Change game info to match the previous selection if hover preview was displayed */
						sstrcpy(game.map, oldGameMap);
						game.hash = oldGameHash;
						game.maxPlayers = oldMaxPlayers;
						game.isMapMod = oldGameIsMapMod;
						game.isRandom = oldGameIsRandom;
						break;
					}

					if (NetPlay.bComms && NetPlay.isHost)
					{
						uint8_t numHumans = NET_numHumanPlayers();
						if (numHumans > mapData->players)
						{
							displayRoomSystemMessage(_("Cannot change to a map with too few slots for all players."));
							break;
						}
						if (mapData->players < game.maxPlayers)
						{
							displayRoomSystemMessage(_("Cannot change to a map with fewer slots."));
							break;
						}
						if (!canChangeMapOrRandomize())
						{
							break;
						}
					}

					uint8_t oldMaxPlayers = game.maxPlayers;
					updateMapSettings(mapData);

					requestMapPreviewLoad(false);
					loadMapChallengeAndPlayerSettings();
					debug(LOG_INFO, "Switching map: %s (builtin: %d)", (!mapData->pName.empty()) ? mapData->pName.c_str() : "n/a", (int)builtInMap);

					//Reset player slots if it's a smaller map.
					if (NetPlay.isHost && NetPlay.bComms && oldMaxPlayers > game.maxPlayers)
					{
						resetPlayerPositions();
						repositionHumanSlots();

						const std::vector<uint8_t>& humans = NET_getHumanPlayers();
						size_t playerInc = 0;

						for (uint8_t slotInc = 0; slotInc < game.maxPlayers && playerInc < humans.size(); ++slotInc)
						{
							changePosition(humans[playerInc], slotInc, realSelectedPlayer);
							++playerInc;
						}
					}

					modskirmishui::refresh();

					if (NetPlay.isHost && NetPlay.bComms)
					{
						sendOptions();
					}

					wz_command_interface_output_room_status_json(true);
				}
				break;
			default:
				requestMapPreviewLoad(false);  // Restore the preview of the old map.
				break;
			}
			if (!isHoverPreview)
			{
				modskirmishui::refresh();
			}
		}
	}
	/* Map/Player selection (multi-requester) is closed */
	else
	{
		if (hideTime != 0)
		{
			// we abort the 'hidetime' on press of a mouse button.
			if (isFullscreenMapPreviewActive() && !mousePressed(MOUSE_LMB) && !mousePressed(MOUSE_RMB))
			{
				return TITLECODE_CONTINUE;
			}
			inputLoseFocus();	// remove the mousepress from the input stream.
			hideTime = 0;
		}
		else
		{
			WidgetTriggers const &triggers = widgRunScreen(psWScreen);
			unsigned id = triggers.empty() ? 0 : triggers.front().widget->id; // Just use first click here, since the next click could be on another menu.

			if (!triggers.empty() && (!multiplayIsStartingGame() || id == CON_CANCEL))
			{
				processMultiopWidgets(id);
			}
		}
	}

	if (CancelPressed())
	{
		processMultiopWidgets(CON_CANCEL);  // "Press" the cancel button to clean up net connections and stuff.
	}
	if (!NetPlay.isHostAlive && ingame.side == InGameSide::MULTIPLAYER_CLIENT)
	{
		cancelOrDismissVoteNotifications();
		cancelOrDismissNotificationsWithTag(LOBBY_DISABLED_TAG);
		cancelOrDismissNotificationIfTag([](const std::string& tag) {
			return (tag.rfind(SLOTTYPE_TAG_PREFIX, 0) == 0);
		});
		stopJoining(std::make_shared<WzMsgBoxTitleUI>(WzString(_("Connection lost:")), WzString(_("The host has quit.")), parent), ERROR_HOSTDROPPED);
		pie_LoadBackDrop(SCREEN_RANDOMBDROP);
	}

	return TITLECODE_CONTINUE;
}

void WzMultiplayerOptionsTitleUI::render()
{
	if (isFullscreenMapPreviewActive())
	{
		return;
	}

	widgDisplayScreen(psWScreen);									// show the widgets currently running

	if (multiRequestUp)
	{
		widgDisplayScreen(psRScreen);								// show the Requester running
	}
}

WzMultiplayerOptionsTitleUI::WzMultiplayerOptionsTitleUI(std::shared_ptr<WzTitleUI> parent)
	: parent(parent)
{
}

WzMultiplayerOptionsTitleUI::~WzMultiplayerOptionsTitleUI()
{
	modskirmishui::shutdown();
	closeMultiRequester();
	bInActualHostedLobby = false; // don't bother calling updateInActualHostedLobby here because we're destroying everything
}

void WzMultiplayerOptionsTitleUI::screenSizeDidChange(unsigned int oldWidth, unsigned int oldHeight, unsigned int newWidth, unsigned int newHeight)
{
	// NOTE: To properly support resizing the inline overlay screen based on underlying screen layer recalculations
	// frontendScreenSizeDidChange() should be called after intScreenSizeDidChange() in gameScreenSizeDidChange()
}

static void printHostHelpMessagesToConsole()
{
	char buf[512] = { '\0' };
	if (challengeActive)
	{
		ssprintf(buf, "%s", _("Hit the ready box to begin your challenge!"));
		displayRoomNotifyMessage(buf);
	}
	else if (!NetPlay.isHost)
	{
		ssprintf(buf, "%s", _("Press the start hosting button to begin hosting a game."));
		displayRoomNotifyMessage(buf);
	}
}

void printBlindModeHelpMessagesToConsole()
{
	if (game.blindMode == BLIND_MODE::NONE)
	{
		return;
	}

	WzString blindLobbyMessage;
	if (game.blindMode >= BLIND_MODE::BLIND_GAME)
	{
		blindLobbyMessage = _("BLIND GAME NOTICE:");
		blindLobbyMessage += "\n- ";
		blindLobbyMessage += _("Player names will not be visible to other players (until the game is over)");
	}
	else
	{
		blindLobbyMessage = _("BLIND LOBBY NOTICE:");
		blindLobbyMessage += "\n- ";
		blindLobbyMessage += _("Player names will not be visible to other players (until the game has started)");
	}
	if (NetPlay.hostPlayer < MAX_PLAYERS)
	{
		blindLobbyMessage += "\n- ";
		blindLobbyMessage += _("IMPORTANT: The host is a player, and can see and configure other players (!)");
	}
	else
	{
		blindLobbyMessage += "\n- ";
		blindLobbyMessage += _("The host is a spectator, and can see player identities and configure players / teams");
	}
	displayRoomNotifyMessage(blindLobbyMessage.toUtf8().c_str());
	if (selectedPlayer < MAX_PLAYERS)
	{
		std::string blindLobbyCodenameMessage = "- ";
		blindLobbyCodenameMessage += astringf(_("You have been assigned the codename: \"%s\""), getPlayerGenericName(selectedPlayer));
		displayRoomNotifyMessage(blindLobbyCodenameMessage.c_str());
	}
}

void calcBackdropLayoutForMultiplayerOptionsTitleUI(WIDGET *psWidget)
{
	auto height = screenHeight - 80;
	CLIP(height, HIDDEN_FRONTEND_HEIGHT, HIDDEN_FRONTEND_WIDTH);

	psWidget->setGeometry(
		((screenWidth - HIDDEN_FRONTEND_WIDTH) / 2),
		((screenHeight - height) / 2),
		HIDDEN_FRONTEND_WIDTH - 1,
		height
	);
}

#if defined(__GNUC__) && !defined(__INTEL_COMPILER) && !defined(__clang__) && (12 <= __GNUC__)
# pragma GCC diagnostic push
# pragma GCC diagnostic ignored "-Wstringop-overflow" // Ignore on GCC 12+`
#endif

void WzMultiplayerOptionsTitleUI::start()
{
	const bool bReenter = performedFirstStart;
	performedFirstStart = true;
	netPlayersUpdated = true;

	addBackdrop()->setCalcLayout(calcBackdropLayoutForMultiplayerOptionsTitleUI);

	/* Entering the first time */
	if (!bReenter)
	{
		currentMultiOptionsTitleUI = std::dynamic_pointer_cast<WzMultiplayerOptionsTitleUI>(shared_from_this());
		bRequestedSelfMoveToPlayers = false;
		bHostRequestedMoveToPlayers.assign(MAX_CONNECTED_PLAYERS, false);
		initKnownPlayers();
		resetPlayerConfiguration(true);
		memset(&locked, 0, sizeof(locked));
		if (ingame.side == InGameSide::HOST_OR_SINGLEPLAYER)
		{
			spectatorHost = false;
			game.blindMode = BLIND_MODE::NONE;
		}
		defaultOpenSpectatorSlots = war_getMPopenSpectatorSlots();
		if (!loadMapChallengeAndPlayerSettings(true))
		{
			if (challengeActive)
			{
				changeTitleUI(std::make_shared<WzMsgBoxTitleUI>(WzString(_("Failed to load challenge:")), WzString(_("Failed to load the challenge's map or config")), parent));
				return;
			}
			// otherwise, treat as non-fatal...
		}
		game.isMapMod = false;
		game.isRandom = false;
		game.mapHasScavengers = true; // FIXME, should default to false

		const std::string notificationIdentifierPrefix = SLOTTYPE_NOTIFICATION_ID_PREFIX;
		removeNotificationPreferencesIf([&notificationIdentifierPrefix](const std::string &uniqueNotificationIdentifier) -> bool {
			bool hasPrefix = (strncmp(uniqueNotificationIdentifier.c_str(), notificationIdentifierPrefix.c_str(), notificationIdentifierPrefix.size()) == 0);
			return hasPrefix;
		});

		ingame.localOptionsReceived = false;

		PLAYERSTATS	playerStats;

		loadMultiStats((char*)sPlayer, &playerStats);
		setMultiStats(selectedPlayer, playerStats, true); // just set this locally so that the identity is cached, if changing name

		/* Entering the first time with challenge, immediately start the host */
		if (challengeActive)
		{
			if (!startHost())
			{
				debug(LOG_ERROR, "Failed to host the challenge.");
				return;
			}
		}
	}

	requestMapPreviewLoad(false);

	const bool hostOrSingle = ingame.side == InGameSide::HOST_OR_SINGLEPLAYER;
	// MOD (E3): gemerkte Aufstellung beim ersten Oeffnen wieder einstellen (nur Einzelspieler-Gefecht, keine Herausforderung/Testgelaende)
	if (!bReenter && !challengeActive && !NetPlay.bComms && hostOrSingle && getHostLaunch() == HostLaunch::Normal && !headlessGameMode())
	{
		modskirmishapi::loadSetup();
	}
	// MOD (01.12.): Gefechts-Menue im Flotten-Stil, auch fuer Herausforderungen (dort nur ansehen und starten)
	modskirmishui::build(std::dynamic_pointer_cast<WzMultiplayerOptionsTitleUI>(shared_from_this()));
	if (hostOrSingle)
	{
		printHostHelpMessagesToConsole();
	}
	if (!bReenter && game.blindMode != BLIND_MODE::NONE && ingame.side == InGameSide::MULTIPLAYER_CLIENT)
	{
		printBlindModeHelpMessagesToConsole();
	}

	/* Reset structure limits if we are entering the first time or if we have a challenge */
	if (!bReenter || challengeActive)
	{
		resetLimits();
		ingame.flags &= ~MPFLAGS_FORCELIMITS;
		createLimitSet(); // should effectively just free it
		updateStructureDisabledFlags();
		updateGameOptions();
	}

	if (autogame_enabled())
	{
		if (!ingame.localJoiningInProgress)
		{
			startHost();
		}
		sendReadyRequest(selectedPlayer, true);
		if (getHostLaunch() == HostLaunch::Skirmish)
		{
			startMultiplayerGame();
			// reset flag in case people dropped/quit on join screen
			NETsetPlayerConnectionStatus(CONNECTIONSTATUS_NORMAL, NET_ALL_PLAYERS);
		}
	}
}

#if defined(__GNUC__) && !defined(__INTEL_COMPILER) && !defined(__clang__) && (12 <= __GNUC__)
# pragma GCC diagnostic pop
#endif

std::shared_ptr<WzTitleUI> WzMultiplayerOptionsTitleUI::getParentTitleUI()
{
	return parent;
}

/////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////
// Drawing functions

void displayChatEdit(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	auto psSelf = static_cast<W_EDITBOX*>(psWidget);

	int x = xOffset + psWidget->x();
	int y = yOffset + psWidget->y();

	PIELIGHT borderColor = WZCOL_MENU_SEPARATOR;
	if (!psSelf->isEditing())
	{
		borderColor.byte.a = borderColor.byte.a / 2;
	}
	iV_Box(x, y, x + psWidget->width(), y + psWidget->height(), borderColor);
}

// ////////////////////////////////////////////////////////////////////////////

static void drawBlueBox_SpectatorOnly(UDWORD x, UDWORD y, UDWORD w, UDWORD h)
{
	// Match drawBlueBox behavior
	x -= 1;
	y -= 1;
	w += 2;
	h += 2;
	PIELIGHT backgroundClr = WZCOL_FORM_DARK;
	backgroundClr.byte.a = 175;
//	PIELIGHT borderClr = pal_RGBA(30, 30, 30, 120);
//	pie_UniTransBoxFill(x, y, x + w, y + h, borderClr);
//	pie_UniTransBoxFill(x + 1, y + 1, x + w - 1, y + h - 1, backgroundClr);
	pie_UniTransBoxFill(x, y, x + w, y + h, backgroundClr);
}

void intDisplayFeBox_SpectatorOnly(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	int x = xOffset + psWidget->x();
	int y = yOffset + psWidget->y();
	int w = psWidget->width();
	int h = psWidget->height();

	drawBlueBox_SpectatorOnly(x, y, w, h);
}

AtlasImage mpwidgetGetFrontHighlightImage(AtlasImage image)
{
	if (image.isNull())
	{
		return AtlasImage();
	}
	switch (image.width())
	{
	case 30: return AtlasImage(FrontImages, IMAGE_HI34);
	case 60: return AtlasImage(FrontImages, IMAGE_HI64);
	case 19: return AtlasImage(FrontImages, IMAGE_HI23);
	case 27: return AtlasImage(FrontImages, IMAGE_HI31);
	case 35: return AtlasImage(FrontImages, IMAGE_HI39);
	case 37: return AtlasImage(FrontImages, IMAGE_HI41);
	case 56: return AtlasImage(FrontImages, IMAGE_HI56);
	}
	return AtlasImage();
}

void WzMultiButton::display(int xOffset, int yOffset)
{
	int x0 = xOffset + x();
	int y0 = yOffset + y();
	AtlasImage hiToUse(nullptr, 0);

	// FIXME: This seems to be a way to conserve space, so you can use a
	// transparent icon with these edit boxes.
	// hack for multieditbox
	if (imNormal.id == IMAGE_EDIT_MAP || imNormal.id == IMAGE_EDIT_GAME || imNormal.id == IMAGE_EDIT_PLAYER
	    || imNormal.id == IMAGE_LOCK_BLUE || imNormal.id == IMAGE_UNLOCK_BLUE || drawBlueBorder.value_or(false))
	{
		if (drawBlueBorder.value_or(true)) // if drawBlueBox is explicitly set to false, don't draw the box
		{
			::drawBlueBox(x0 - 2, y0 - 2, height(), height());  // box on end.
		}
	}

	// evaluate auto-frame
	bool highlight = (getState() & WBUT_HIGHLIGHT) != 0;

	// evaluate auto-frame
	if (doHighlight == 1 && highlight)
	{
		hiToUse = mpwidgetGetFrontHighlightImage(imNormal);
	}

	bool down = (getState() & downStateMask) != 0;
	bool grey = (getState() & greyStateMask) != 0;

	AtlasImage toDraw[3];
	int numToDraw = 0;

	// now display
	toDraw[numToDraw++] = imNormal;

	// hilights etc..
	if (down)
	{
		toDraw[numToDraw++] = imDown;
	}
	if (highlight && !grey && hiToUse.images != nullptr)
	{
		toDraw[numToDraw++] = hiToUse;
	}

	for (int n = 0; n < numToDraw; ++n)
	{
		AtlasImage tcImage(toDraw[n].images, toDraw[n].id + 1);
		if (tc == MAX_PLAYERS)
		{
			iV_DrawImageImage(toDraw[n], x0, y0, alpha);
		}
		else if (tc == MAX_PLAYERS + 1)
		{
			const int scale = 4000;
			int f = realTime % scale;
			PIELIGHT mix;
			mix.byte.r = 128 + iSinR(65536 * f / scale + 65536 * 0 / 3, 127);
			mix.byte.g = 128 + iSinR(65536 * f / scale + 65536 * 1 / 3, 127);
			mix.byte.b = 128 + iSinR(65536 * f / scale + 65536 * 2 / 3, 127);
			mix.byte.a = 255;
			iV_DrawImageTc(toDraw[n], tcImage, x0, y0, mix);
		}
		else
		{
			iV_DrawImageTc(toDraw[n], tcImage, x0, y0, pal_GetTeamColour(tc));
		}
	}

	if (grey)
	{
		// disabled, render something over it!
		iV_TransBoxFill(x0, y0, x0 + width(), y0 + height());
	}
}

/////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////
// common widgets

void updateMultiBut(std::shared_ptr<WzMultiButton> button, UDWORD width, UDWORD height, const char *tipres, UDWORD norm, UDWORD down, UDWORD hi, unsigned tc, uint8_t alpha = 255)
{
	button->setGeometry(button->x(), button->y(), width, height);
	button->setTip((tipres != nullptr) ? std::string(tipres) : std::string());
	button->imNormal = AtlasImage(FrontImages, norm);
	button->imDown = AtlasImage(FrontImages, down);
	button->doHighlight = hi;
	button->tc = tc;
	button->alpha = alpha;
}

/////////////////////////////////////////////////////////////////////////////////////////
std::shared_ptr<W_BUTTON> addMultiBut(WIDGET &parent, UDWORD id, UDWORD x, UDWORD y, UDWORD width, UDWORD height, const char *tipres, UDWORD norm, UDWORD down, UDWORD hi, unsigned tc, uint8_t alpha)
{
	std::shared_ptr<WzMultiButton> button;
	auto existingWidget = widgFormGetFromID(parent.shared_from_this(), id);
	if (existingWidget)
	{
		button = std::dynamic_pointer_cast<WzMultiButton>(existingWidget);
	}
	if (button == nullptr)
	{
		button = std::make_shared<WzMultiButton>();
		parent.attach(button);
		button->id = id;
	}
	button->move(x, y);
	updateMultiBut(button, width, height, tipres, norm, down, hi, tc, alpha);
	return button;
}

std::shared_ptr<W_BUTTON> addMultiBut(const std::shared_ptr<W_SCREEN> &screen, UDWORD formid, UDWORD id, UDWORD x, UDWORD y, UDWORD width, UDWORD height, const char *tipres, UDWORD norm, UDWORD down, UDWORD hi, unsigned tc, uint8_t alpha)
{
	WIDGET *pWidget = widgGetFromID(screen, formid);
	ASSERT(pWidget != nullptr, "Unable to find formID: %" PRIu32, formid);
	return addMultiBut(*pWidget, id, x, y, width, height, tipres, norm, down, hi, tc, alpha);
}

static bool multiplayHasOpenPlayerSlot()
{
	for (int j = 0; j < MAX_PLAYERS; j++)
	{
		if (NetPlay.players[j].ai == AI_OPEN && !NetPlay.players[j].allocated && NetPlay.players[j].position < game.maxPlayers)
		{
			return true;
		}
	}
	return false;
}

bool multiplayPlayersCanCheckReady()
{
	if (isBlindSimpleLobby(game.blindMode))
	{
		// if in a blind simple lobby, players can always check ready
		return true;
	}

	if (locked.readybeforefull && multiplayHasOpenPlayerSlot())
	{
		return false;
	}

	return (allPlayersOnSameTeam(-1) == -1);
}

bool multiplayPlayersShouldCheckReady()
{
	if (!multiplayPlayersCanCheckReady())
	{
		return false;
	}
	return isBlindSimpleLobby(game.blindMode) || !multiplayHasOpenPlayerSlot();
}

/* Returns true if the multiplayer game can start (i.e. all players are ready) */
bool multiplayPlayersReady()
{
	bool bReady = true;
	size_t numReadyPlayers = 0;

	for (size_t player = 0; player < NetPlay.players.size(); player++)
	{
		// check if this human player is ready, ignore AIs
		if (NetPlay.players[player].allocated)
		{
			if ((!NetPlay.players[player].ready || ingame.PingTimes[player] >= PING_LIMIT))
			{
				bReady = false;
			}
			else
			{
				numReadyPlayers++;
			}
		}
		else if (NetPlay.players[player].ai >= 0)
		{
			numReadyPlayers++;
		}
	}

	return bReady && (numReadyPlayers > 1) && (allPlayersOnSameTeam(-1) == -1);
}

bool multiplayIsStartingGame()
{
	return bInActualHostedLobby && multiplayPlayersReady();
}

void sendRoomSystemMessage(char const *text)
{
	ASSERT_HOST_ONLY(return);
	NetworkTextMessage message(SYSTEM_MESSAGE, text);
	displayRoomSystemMessage(text);
	message.enqueue(NETbroadcastQueue());
}

void sendRoomSystemMessageToSingleReceiver(char const *text, uint32_t receiver, bool skipLocalDisplay)
{
	ASSERT_OR_RETURN(, isHumanPlayer(receiver), "Invalid receiver: %" PRIu32 "", receiver);
	NetworkTextMessage message(SYSTEM_MESSAGE, text);
	if (!skipLocalDisplay || receiver == selectedPlayer)
	{
		displayRoomSystemMessage(text);
	}
	message.enqueue(NETnetQueue(receiver));
}

static void sendRoomChatMessage(char const *text, bool skipLocalDisplay)
{
	if (NetPlay.bComms)
	{
		auto mutedUntil = playerSpamMutedUntil(selectedPlayer);
		if (mutedUntil.has_value())
		{
			auto currentTime = std::chrono::steady_clock::now();
			addConsoleMessage(_("You have sent too many messages in the last few seconds. Please wait and try again."), DEFAULT_JUSTIFY, INFO_MESSAGE, false, static_cast<UDWORD>(std::chrono::duration_cast<std::chrono::milliseconds>(mutedUntil.value() - currentTime).count()));
			return;
		}
		recordPlayerMessageSent(selectedPlayer);
	}

	NetworkTextMessage message(selectedPlayer, text);
	if (!skipLocalDisplay)
	{
		displayRoomMessage(RoomMessage::player(selectedPlayer, text));
	}
	if (NetPlay.isHost)
	{
		// Always allow the host to execute lobby slash commands
		if (processChatLobbySlashCommands(message, cmdInterface))
		{
			// consume the message
			return;
		}
	}
	if (strncmp(message.text, LOBBY_COMMAND_PREFIX "hostmsg", LOBBY_COMMAND_PREFIX_LENGTH + 7) == 0)
	{
		// send the message to the host only
		message.enqueue(NETnetQueue(NetPlay.hostPlayer));
	}
	else
	{
		message.enqueue(NETbroadcastQueue());
	}
}

//// NOTE: Pass in NetPlay.players[i].position
//static inline bool isSpectatorOnlyPosition(UDWORD playerPosition)
//{
//	return playerPosition >= game.maxPlayers;
//}

// MARK: -

#include "version.h"
#include "lib/framework/file.h"

inline void to_json(nlohmann::json& j, const Sha256& p) {
	j = p.toString();
}

inline void from_json(const nlohmann::json& j, Sha256& p) {
	std::string str = j.get<std::string>();
	p.fromString(str);
}

inline void to_json(nlohmann::json& j, const MULTIPLAYERGAME& p) {
	j = nlohmann::json::object();
	j["type"] = p.type;
	j["scavengers"] = p.scavengers;
	j["map"] = WzString::fromUtf8(p.map).toStdString(); // Wrap this in WzString to handle invalid UTF-8 before adding to json object
	j["maxPlayers"] = p.maxPlayers;
	j["name"] = WzString::fromUtf8(p.name).toStdString(); // Wrap this in WzString to handle invalid UTF-8 before adding to json object
	j["hash"] = p.hash;
	j["modHashes"] = p.modHashes;
	j["power"] = p.power;
	j["base"] = p.base;
	j["alliance"] = p.alliance;
	j["mapHasScavengers"] = p.mapHasScavengers;
	j["isMapMod"] = p.isMapMod;
	j["isRandom"] = p.isRandom;
	j["techLevel"] = p.techLevel;
	j["inactivityMinutes"] = p.inactivityMinutes;
	j["gameTimeLimitMinutes"] = p.gameTimeLimitMinutes;
	j["playerLeaveMode"] = p.playerLeaveMode;
	j["playerReconnectWaitSeconds"] = p.playerReconnectWaitSeconds;
	j["blindMode"] = p.blindMode;
	j["pathfindingBackend"] = p.pathfindingBackend;
}

inline void from_json(const nlohmann::json& j, MULTIPLAYERGAME& p) {
	p.type = j.at("type").get<LEVEL_TYPE>();
	p.scavengers = j.at("scavengers").get<uint8_t>();
	std::string str = j.at("map").get<std::string>();
	sstrcpy(p.map, str.c_str());
	p.maxPlayers = j.at("maxPlayers").get<uint8_t>();
	str = j.at("name").get<std::string>();
	sstrcpy(p.name, str.c_str());
	p.hash = j.at("hash").get<Sha256>();
	p.modHashes = j.at("modHashes").get<std::vector<Sha256>>();
	p.power = j.at("power").get<uint32_t>();
	p.base = j.at("base").get<uint8_t>();
	p.alliance = j.at("alliance").get<uint8_t>();
	p.mapHasScavengers = j.at("mapHasScavengers").get<bool>();
	p.isMapMod = j.at("isMapMod").get<bool>();
	p.isRandom = j.at("isRandom").get<bool>();
	p.techLevel = j.at("techLevel").get<uint32_t>();
	if (j.contains("inactivityMinutes"))
	{
		p.inactivityMinutes = j.at("inactivityMinutes").get<uint32_t>();
	}
	else
	{
		// default to the old (4.2.0 beta-era) value of 4 minutes
		p.inactivityMinutes = 4;
	}
	if (j.contains("gameTimeLimitMinutes"))
	{
		p.gameTimeLimitMinutes = j.at("gameTimeLimitMinutes").get<uint32_t>();
	}
	else
	{
		// default to the old (pre-4.4.0) default value of 0 minutes (disabled)
		p.gameTimeLimitMinutes = 0;
	}
	if (j.contains("playerLeaveMode"))
	{
		p.playerLeaveMode = j.at("playerLeaveMode").get<PLAYER_LEAVE_MODE>();
	}
	else
	{
		// default to the old (pre-4.4.0) behavior of destroy resources
		p.playerLeaveMode = PLAYER_LEAVE_MODE::DESTROY_RESOURCES;
	}
	if (j.contains("playerReconnectWaitSeconds"))
	{
		p.playerReconnectWaitSeconds = clampPlayerReconnectWaitSeconds(j.at("playerReconnectWaitSeconds").get<uint32_t>());
	}
	else
	{
		// default to no reconnect wait (prior behavior: a dropped player was declared left immediately)
		p.playerReconnectWaitSeconds = 0;
	}
	if (j.contains("blindMode"))
	{
		p.blindMode = j.at("blindMode").get<BLIND_MODE>();
	}
	else
	{
		// default to the old (pre-4.6.0) behavior (no blind mode)
		p.blindMode = BLIND_MODE::NONE;
	}
	// default to the legacy A* planner for replays recorded before this setting existed
	p.pathfindingBackend = j.value("pathfindingBackend", static_cast<uint16_t>(0));
}

inline void to_json(nlohmann::json& j, const MULTISTRUCTLIMITS& p) {
	j = nlohmann::json::object();
	j["id"] = p.id;
	j["limit"] = p.limit;
}

inline void from_json(const nlohmann::json& j, MULTISTRUCTLIMITS& p) {
	p.id = j.at("id").get<uint32_t>();
	p.limit = j.at("limit").get<uint32_t>();
}

inline void to_json(nlohmann::json& j, const InGameSide& p) {
	j = static_cast<bool>(p);
}

inline void from_json(const nlohmann::json& j, InGameSide& p) {
	auto val = j.get<bool>();
	p = static_cast<InGameSide>(val);
}


inline void to_json(nlohmann::json& j, const MULTIPLAYERINGAME& p) {
	j = nlohmann::json::object();

//	auto joiningInProgress = nlohmann::json::array();
//	for (size_t idx = 0; idx < MAX_CONNECTED_PLAYERS; idx++)
//	{
//		joiningInProgress.push_back(p.JoiningInProgress[idx]);
//	}
//	j["JoiningInProgress"] = joiningInProgress;
	j["side"] = p.side;
	j["structureLimits"] = p.lastAppliedStructureLimits; // See applyLimitSet() for why we save `lastAppliedStructureLimits` as `structureLimits`
	j["flags"] = p.flags;
	if (p.cheatsLocked.has_value())
	{
		j["cheatsLocked"] = p.cheatsLocked.value();
	}
}

inline void from_json(const nlohmann::json& j, MULTIPLAYERINGAME& p) {
//	auto joiningInProgress = j["JoiningInProgress"];
//	ASSERT(joiningInProgress.is_array(), "joiningInProgress should be an array");
//	for (size_t idx = 0; idx < joiningInProgress.size(); idx++)
//	{
//		if (idx >= MAX_CONNECTED_PLAYERS)
//		{
//			debug(LOG_ERROR, "Unexpected size: %zu", joiningInProgress.size());
//			break;
//		}
//		p.JoiningInProgress[idx] = joiningInProgress[idx].get<bool>();
//	}
	p.side = j.at("side").get<InGameSide>();
	p.structureLimits = j.at("structureLimits").get<std::vector<MULTISTRUCTLIMITS>>();
	p.flags = j.at("flags").get<uint8_t>();
	if (j.contains("cheatsLocked"))
	{
		p.cheatsLocked = j.at("cheatsLocked").get<bool>();
	}
}

inline void to_json(nlohmann::json& j, const PLAYER& p) {

	j = nlohmann::json::object();
	j["name"] = WzString::fromUtf8(p.name).toStdString(); // Wrap this in WzString to handle invalid UTF-8 before adding to json object
	j["position"] = p.position;
	j["colour"] = p.colour;
	j["allocated"] = p.allocated;
	j["heartattacktime"] = p.heartattacktime;
	j["heartbeat"] = p.heartbeat;
	j["kick"] = false; // Store fixed false value for now (PLAYER.kick removed in WZ 4.6.2)
	j["team"] = p.team;
	j["ready"] = p.ready;
	j["ai"] = p.ai;
	j["difficulty"] = static_cast<int8_t>(p.difficulty);
	//j["autoGame"] = p.autoGame; // MAYBE NOT?
	// Do not persist wzFiles
	// Do not persist IPtextAddress
	j["faction"] = static_cast<uint8_t>(p.faction);
	j["isSpectator"] = p.isSpectator;
	j["isAdmin"] = p.isAdmin;
}

inline void from_json(const nlohmann::json& j, PLAYER& p) {
	std::string str = j.at("name").get<std::string>();
	sstrcpy(p.name, str.c_str());
	p.position = j.at("position").get<int32_t>();
	p.colour = j.at("colour").get<int32_t>();
	p.allocated = j.at("allocated").get<bool>();
	p.heartattacktime = j.at("heartattacktime").get<uint32_t>();
	p.heartbeat = j.at("heartbeat").get<bool>();
	p.team = j.at("team").get<int32_t>();
	p.ready = j.at("ready").get<bool>();
	p.ai = j.at("ai").get<int8_t>();
	auto difficultyInt = j.at("difficulty").get<int8_t>();
	p.difficulty = static_cast<AIDifficulty>(difficultyInt); // TODO CHECK
	// autoGame // MAYBE NOT?
	// Do not persist wzFiles
	if (p.wzFiles)
	{
		p.wzFiles->clear();
	}
	else
	{
		ASSERT(false, "Null wzFiles?");
	}
	// Do not persist IPtextAddress
	auto factionUint = j.at("faction").get<uint8_t>();
	p.faction = uintToFactionID(factionUint).value_or(FACTION_NORMAL);
	p.isSpectator = j.at("isSpectator").get<bool>();
	if (j.contains("isAdmin"))
	{
		p.isAdmin = j.at("isAdmin").get<bool>();
	}
	else
	{
		// default to the old (pre-4.5.4) default value of false
		p.isAdmin = false;
	}
}

bool WZGameReplayOptionsHandler::saveOptions(nlohmann::json& object) const
{
	// random seed
	object["randSeed"] = gameRand_GetSeed();

	// Save versionString
	object["versionString"] = version_getVersionString();

	// Save `game`
	object["game"] = game;

	// Save `ingame` (? all of it? some of it?)
	object["ingame"] = ingame;

	// Save `selectedPlayer` (even though we don't actually use it on restore - for now)
	object["selectedPlayer"] = selectedPlayer;

	// Save campaignName
	object["campaignName"] = getCampaignName();

	// Save tweakOptions
	object["tweakOptions"] = getCamTweakOptions();

	// ? Do not need to save alliances (?)

	// Save `NetPlay.players` -- possibly recreate NetPlay.playerReferences on load?
	object["netplay.players"] = NetPlay.players;

	// Save `NetPlay.hostPlayer`
	object["netplay.hostPlayer"] = NetPlay.hostPlayer;

	// Save `NetPlay.bComms`
	object["netplay.bComms"] = NetPlay.bComms;

//	// Save `NetPlay.isHost` (but don't load it)
//	object["netplay.isHost"] = NetPlay.isHost;

	// multistats
	auto multiStatsJson = nlohmann::json::array();
	if (!saveMultiStatsToJSON(multiStatsJson))
	{
		debug(LOG_ERROR, "Failed to save multistats info to JSON");
		return false;
	}
	object["multistats"] = multiStatsJson;

	return true;
}

bool WZGameReplayOptionsHandler::optionsUpdatePlayerInfo(nlohmann::json& object) const
{
	// update player names
	auto& netPlayers = object.at("netplay.players");
	if (!netPlayers.is_array())
	{
		debug(LOG_ERROR, "Invalid netplay.players (not an array)");
		return false;
	}
	if (netPlayers.size() > NetPlay.players.size())
	{
		debug(LOG_ERROR, "Unsupported netplay.players size (%zu)", netPlayers.size());
		return false;
	}
	for (size_t i = 0; i < netPlayers.size(); ++i)
	{
		PLAYER p = netPlayers.at(i).get<PLAYER>();
		sstrcpy(p.name, NetPlay.players[i].name);
		netPlayers[i] = p;
	}

	// update identities stored in multistats
	if (game.blindMode != BLIND_MODE::NONE)
	{
		auto& multistats = object.at("multistats");
		updateMultiStatsIdentitiesInJSON(multistats, true);
	}

	return true;
}

constexpr PHYSFS_sint64 MAX_REPLAY_EMBEDDED_MAP_SIZE_LIMIT = 150 * 1024;

size_t WZGameReplayOptionsHandler::maximumEmbeddedMapBufferSize() const
{
	return MAX_REPLAY_EMBEDDED_MAP_SIZE_LIMIT;
}

bool WZGameReplayOptionsHandler::saveMap(EmbeddedMapData& embeddedMapData) const
{
	ASSERT_OR_RETURN(false, embeddedMapData.mapBinaryData.empty(), "Non empty output buffer?");

	// Provide "version" for this data, just in case it needs to change in the future
	embeddedMapData.dataVersion = 1;

	if (game.isMapMod)
	{
		// do not store map-mods in the replay as they are (a) deprecated and (b) may be huge
		return true;
	}

	LEVEL_DATASET *mapData = levFindDataSet(game.map, &game.hash);
	ASSERT_OR_RETURN(false, mapData != nullptr, "Unable to find map??");

	if (!mapData->realFileName)
	{
		// built-in maps don't have realFileNames for the map archives, nor do we want to save them
		return true;
	}

	PHYSFS_file *mapFileHandle = PHYSFS_openRead(mapData->realFileName);
	if (mapFileHandle == nullptr)
	{
		debug(LOG_INFO, "Unable to open for reading: %s; error: %s", mapData->realFileName, WZ_PHYSFS_getLastError());
		return false;
	}
	{
		auto free_map_handle_ref = gsl::finally([mapFileHandle] { PHYSFS_close(mapFileHandle); });  // establish exit action

		PHYSFS_sint64 filesize = PHYSFS_fileLength(mapFileHandle);
		ASSERT_OR_RETURN(false, filesize > 0, "Invalid filesize");
		if (filesize > MAX_REPLAY_EMBEDDED_MAP_SIZE_LIMIT)
		{
			// currently, an expected failure
			return true;
		}
		// resize the mapBinaryData to be able to contain the map data
		embeddedMapData.mapBinaryData.resize(static_cast<size_t>(filesize));
		auto readBytes = WZ_PHYSFS_readBytes(mapFileHandle, embeddedMapData.mapBinaryData.data(), static_cast<PHYSFS_uint32>(filesize));
		ASSERT_OR_RETURN(false, readBytes == filesize, "Read failed");
	}

	return true;
}

size_t WZGameReplayOptionsHandler::desiredBufferSize() const
{
	auto currentGameMode = ActivityManager::instance().getCurrentGameMode();
	switch (currentGameMode)
	{
		case ActivitySink::GameMode::MENUS:
			// should not happen
			break;
		case ActivitySink::GameMode::CAMPAIGN:
			// replays not currently supported
			break;
		case ActivitySink::GameMode::CHALLENGE:
		case ActivitySink::GameMode::SKIRMISH:
			return 0; // use default
		case ActivitySink::GameMode::MULTIPLAYER:
			// big games need a big buffer
			return std::numeric_limits<size_t>::max();
		default:
			debug(LOG_INFO, "Unhandled case: %u", (unsigned int)currentGameMode);
	}
	return 0;
}

bool WZGameReplayOptionsHandler::restoreOptions(const nlohmann::json& object, EmbeddedMapData&& embeddedMapData, uint32_t replay_netcodeMajor, uint32_t replay_netcodeMinor)
{
	// random seed
	uint32_t rand_seed = object.at("randSeed").get<uint32_t>();
	gameSRand(rand_seed);

	// compare version_string and throw a pop-up warning if not equal
	auto replayVersionStr = object.at("versionString").get<std::string>();
	auto expectedVersionStr = version_getVersionString();
	bool nonMatchingVersionString = replayVersionStr != expectedVersionStr;
	bool nonMatchingNetcodeVersion = !NETisCorrectVersion(replay_netcodeMajor, replay_netcodeMinor);
	if (nonMatchingVersionString || nonMatchingNetcodeVersion)
	{
		if (nonMatchingVersionString)
		{
			debug(LOG_INFO, "Version string mismatch: (replay: %s) - (current: %s)", replayVersionStr.c_str(), expectedVersionStr);
		}
		std::string mismatchVersionDescription = _("The version of Warzone 2100 used to save this replay file does not match the currently-running version.");
		mismatchVersionDescription += "\n\n";
		mismatchVersionDescription += astringf(_("Replay File Saved With: \"%s\""), replayVersionStr.c_str());
		mismatchVersionDescription += "\n";
		if (nonMatchingVersionString)
		{
			mismatchVersionDescription += astringf(_("Current Warzone 2100 Version: \"%s\""), expectedVersionStr);
		}
		else
		{
			// only a netcode mismatch - weird, but display the netcode version info
			mismatchVersionDescription += astringf("Replay File NetcodeVer: (0x%" PRIx32 ", 0x%" PRIx32 ")", replay_netcodeMajor, replay_netcodeMinor);
			mismatchVersionDescription += "\n";
			mismatchVersionDescription += astringf("Current Warzone 2100 NetcodeVer: (0x%" PRIx32 ", 0x%" PRIx32 ")", NETGetMajorVersion(), NETGetMinorVersion());
		}
		mismatchVersionDescription += "\n\n";
		mismatchVersionDescription += _("Replays should usually be played back with the same version used to save the replay.");
		mismatchVersionDescription += "\n";
		mismatchVersionDescription += _("The replay may not playback successfully, or there may be differences in the simulation.");
		wzDisplayDialog((nonMatchingVersionString) ? Dialog_Warning : Dialog_Error, _("Replay Version Mismatch"), mismatchVersionDescription.c_str());
	}

	// restore `game`
	auto replayGame = object.at("game").get<MULTIPLAYERGAME>();
	if (replayGame.maxPlayers == 0 || replayGame.maxPlayers > MAX_PLAYERS)
	{
		debug(LOG_ERROR, "Invalid maxPlayers (%u)", static_cast<unsigned>(replayGame.maxPlayers));
		return false;
	}
	game = std::move(replayGame);

	// restore `ingame`
	ingame = object.at("ingame").get<MULTIPLAYERINGAME>();

	// restore `campaignName`
	if (object.contains("campaignName"))
	{
		auto restoredCampaignName = object.at("campaignName").get<std::string>();
		if (!restoredCampaignName.empty())
		{
			setCampaignName(restoredCampaignName);
		}
		else
		{
			clearCampaignName();
		}
	}
	else
	{
		clearCampaignName();
	}

	// restore `tweakOptions`
	if (object.contains("tweakOptions"))
	{
		auto tweakOptionsJSON = object.at("tweakOptions");
		std::unordered_map<std::string, nlohmann::json> tweakOptionsJSONMap;
		for (auto it : tweakOptionsJSON.items())
		{
			tweakOptionsJSONMap[it.key()] = it.value();
		}
		setCamTweakOptions(tweakOptionsJSONMap);
	}
	else
	{
		clearCamTweakOptions();
	}

	// ? Do not need to restore alliances (?)

	// restore NetPlay.players
	auto netPlayers = object.at("netplay.players");
	if (!netPlayers.is_array())
	{
		debug(LOG_ERROR, "Invalid netplay.players (not an array)");
		return false;
	}
	if (netPlayers.size() > NetPlay.players.size())
	{
		debug(LOG_ERROR, "Unsupported netplay.players size (%zu)", netPlayers.size());
		return false;
	}
	std::vector<PLAYER> restoredPlayers;
	restoredPlayers.reserve(netPlayers.size());
	for (size_t i = 0; i < netPlayers.size(); ++i)
	{
		PLAYER player = NetPlay.players[i];
		from_json(netPlayers.at(i), player);
		if (player.position < 0 || player.position >= MAX_CONNECTED_PLAYERS)
		{
			debug(LOG_ERROR, "Invalid position (%" PRIi32 ") for player %zu", player.position, i);
			return false;
		}
		restoredPlayers.push_back(std::move(player));
	}

	// restore NetPlay.hostPlayer
	const uint32_t hostPlayer = object.at("netplay.hostPlayer").get<uint32_t>();
	if (hostPlayer >= MAX_CONNECTED_PLAYERS)
	{
		debug(LOG_ERROR, "Invalid netplay.hostPlayer (%" PRIu32 ")", hostPlayer);
		return false;
	}
	std::move(restoredPlayers.begin(), restoredPlayers.end(), NetPlay.players.begin());
	NetPlay.hostPlayer = hostPlayer;

	// restore `NetPlay.bComms` (?)
	NetPlay.bComms = object.at("netplay.bComms").get<bool>();

	// restore multistats
	if (!loadMultiStatsFromJSON(object.at("multistats")))
	{
		debug(LOG_ERROR, "Failed to load multistats info from JSON");
		return false;
	}

	// Now verify the info - especially that we can load the level!

	// clear out the old level list.
	levShutDown();
	levInitialise();
	rebuildSearchPath(mod_multiplay, true);	// MUST rebuild search path for the new maps we just got!
	pal_Init(); //Update palettes.
	if (!buildMapList())
	{
		debug(LOG_ERROR, "Failed to build map list");
		return false;
	}

	if (embeddedMapData.dataVersion == 1)
	{
		if (!embeddedMapData.mapBinaryData.empty())
		{
			if (embeddedMapData.mapBinaryData.size() <= MAX_REPLAY_EMBEDDED_MAP_SIZE_LIMIT)
			{
				setSpecialInMemoryMap(std::move(embeddedMapData.mapBinaryData));
			}
			else
			{
				debug(LOG_ERROR, "Embedded map data size (%zu) exceeds maximum supported size", embeddedMapData.mapBinaryData.size());
			}
		}
	}

	LEVEL_DATASET *mapData = levFindDataSet(game.map, &game.hash);
	// See if we have the map or not
	if (mapData == nullptr)
	{
		// Failed to load map
		debug(LOG_POPUP, "Missing map used for replay: \"%s\" (hash: %s)", game.map, game.hash.toString().c_str());
		return false;
	}
	for (Sha256 &hash : game.modHashes)
	{
		// TODO: Actually check the loaded mods??

		char filename[256];
		ssprintf(filename, "mods/downloads/%s", hash.toString().c_str());

		if (!PHYSFS_exists(filename))
		{
			debug(LOG_ERROR, "Downloaded mod does not exist: %s", filename);
			return false;
		}
		else if (findHashOfFile(filename) != hash)
		{
			debug(LOG_ERROR, "Downloaded mod is incomplete or corrupt: %s", filename);
			return false;
		}
		else
		{
			// Have the file!
			debug(LOG_INFO, "Downloaded mod found: %s", filename);
		}
	}

	if (mapData && CheckForMod(mapData->realFileName))
	{
		game.isMapMod = true;
	}
	game.isRandom = mapData && CheckForRandom(mapData->realFileName, mapData->apDataFiles[0].c_str());

	// Set various other initialization things (see NET_FIREUP)
	ingame.TimeEveryoneIsInGame = nullopt;			// reset time
	ingame.endTime = nullopt;
	decideWRF();

	// set selectedPlayer to a *new* spectator slot
	if (NetPlay.players.size() != MAX_CONNECTED_PLAYERS)
	{
		// NetPlay.players.size() should always start at MAX_CONNECTED_PLAYERS before this is called
		debug(LOG_ERROR, "Unexpected NetPlay.players.size(): %zu", NetPlay.players.size());
		return false;
	}
	NetPlay.players.push_back(PLAYER());
	size_t replaySpectatorIndex = NetPlay.players.size() - 1;
	NET_InitPlayer(replaySpectatorIndex, false);  // re-init everything
	NetPlay.players[replaySpectatorIndex].allocated = true;
	sstrcpy(NetPlay.players[replaySpectatorIndex].name, "Replay Viewer"); //setPlayerName() asserts cause this index is now equal to MAX_CONNECTED_PLAYERS
	NetPlay.players[replaySpectatorIndex].isSpectator = true;

	selectedPlayer = replaySpectatorIndex;
	realSelectedPlayer = selectedPlayer;

	// Need to initialize net/game queues here before we try to add messages to them
	for (unsigned i = 0; i < MAX_GAMEQUEUE_SLOTS; ++i)
	{
		NETinitQueue(NETgameQueue(i));
		NETsetNoSendOverNetwork(NETgameQueue(i));
	}

	// simulate "NET_PLAYERRESPONDING" sent by all clients
	// ensure that all humans players are set to "joined"
	for (size_t i = 0; i < MAX_CONNECTED_PLAYERS; ++i)
	{
		if (isHumanPlayer(i) && ingame.JoiningInProgress[i])
		{
			ingame.JoiningInProgress[i] = false;
		}
	}
	NetPlay.isHostAlive = true; // lie and say the host is alive for multiplayer games

	return true;
}

// ---------------------------------------------------------------- MOD (01.12.): Schnittstelle fuer das Gefechts-Menue im Flotten-Stil
void WzMultiplayerOptionsTitleUI::modCancel()
{
	processMultiopWidgets(CON_CANCEL);
}

namespace modskirmishapi
{
bool challenge() { return challengeActive; }

int defaultAI()
{
	const std::string js = getDefaultSkirmishAI();
	for (size_t i = 0; i < aidata.size(); ++i) { if (js == aidata[i].js) { return static_cast<int>(i); } }
	return aidata.empty() ? AI_CLOSED : 0;
}

bool setTeam(unsigned player, unsigned team)
{
	if (player >= MAX_PLAYERS || team >= MAX_PLAYERS) { return false; }
	return changeTeam(static_cast<UBYTE>(player), static_cast<UBYTE>(team), realSelectedPlayer);
}

bool setPosition(unsigned player, unsigned position)
{
	if (player >= MAX_PLAYERS || position >= MAX_PLAYERS) { return false; }
	return changePosition(static_cast<UBYTE>(player), static_cast<UBYTE>(position), realSelectedPlayer);
}

void setDifficulty(unsigned player, int level)
{
	if (player >= MAX_PLAYERS || NetPlay.players[player].ai < 0) { return; }
	static const AIDifficulty levels[] = {AIDifficulty::EASY, AIDifficulty::MEDIUM, AIDifficulty::HARD, AIDifficulty::INSANE};
	NetPlay.players[player].difficulty = levels[std::clamp(level, 0, 3)];
	NETBroadcastPlayerInfo(player);
	resetReadyStatus(false);
	netPlayersUpdated = true;
}

void setAI(unsigned player, int ai)
{
	if (player >= MAX_PLAYERS || isHumanPlayer(static_cast<int>(player)) || NetPlay.players[player].allocated) { return; }
	NetPlay.players[player].isSpectator = false;
	if (ai >= 0 && ai < static_cast<int>(aidata.size()))
	{
		changeAI(player, static_cast<int8_t>(ai));
		setPlayerName(static_cast<int>(player), getAIName(static_cast<int>(player)));
		if (NetPlay.players[player].difficulty == AIDifficulty::DISABLED) { NetPlay.players[player].difficulty = AIDifficulty::DEFAULT; }
	}
	else
	{
		changeAI(player, AI_CLOSED);
		NetPlay.players[player].difficulty = AIDifficulty::DISABLED;
	}
	NETBroadcastPlayerInfo(player);
	resetReadyStatus(false);
	netPlayersUpdated = true;
}

void setBase(int v) { game.base = static_cast<uint8_t>(v); resetReadyStatus(false); }
void setPower(int v) { game.power = static_cast<uint32_t>(v); resetReadyStatus(false); }
void setTech(int v) { game.techLevel = static_cast<uint32_t>(v); resetReadyStatus(false); }
void setScavengers(int v) { game.scavengers = static_cast<uint8_t>(v); resetReadyStatus(false); }
void setAlliance(int v) { game.alliance = static_cast<uint8_t>(v); resetReadyStatus(false); netPlayersUpdated = true; }
void setTimeLimit(int minutes) { game.gameTimeLimitMinutes = static_cast<uint32_t>(std::max(0, minutes)); resetReadyStatus(false); }

/// Kartenwechsel im Gefechtsmenue; die Spieler-Aufstellung (KI, Staerke, Team, Fraktion) bleibt
static void switchMapKeepSlots(LEVEL_DATASET *pick)
{
	struct Slot { int8_t ai; AIDifficulty diff; int32_t team; FactionID faction; };
	std::array<Slot, MAX_PLAYERS> keep;
	for (unsigned p = 0; p < MAX_PLAYERS; ++p) { keep[p] = {NetPlay.players[p].ai, NetPlay.players[p].difficulty, NetPlay.players[p].team, NetPlay.players[p].faction}; }
	updateMapSettings(pick);
	requestMapPreviewLoad(false);
	loadMapChallengeAndPlayerSettings();
	for (unsigned p = 0; p < MAX_PLAYERS && p < static_cast<unsigned>(game.maxPlayers); ++p)
	{
		if (isHumanPlayer(static_cast<int>(p))) { NetPlay.players[p].team = keep[p].team; NetPlay.players[p].faction = keep[p].faction; continue; }
		NetPlay.players[p].ai = keep[p].ai;
		NetPlay.players[p].difficulty = keep[p].diff;
		NetPlay.players[p].team = keep[p].team;
		NetPlay.players[p].faction = keep[p].faction;
		if (keep[p].ai < 0) { NetPlay.players[p].allocated = false; }
	}
	netPlayersUpdated = true;
}

void randomMap()
{
	LEVEL_LIST maps = enumerateMultiMaps(static_cast<int>(game.techLevel), game.maxPlayers);
	maps.erase(std::remove_if(maps.begin(), maps.end(), [](LEVEL_DATASET *l) { return l == nullptr || l->pName == game.map; }), maps.end());
	if (maps.empty()) { return; }
	switchMapKeepSlots(maps[static_cast<size_t>(rand()) % maps.size()]);
}

// (Gesamtliste E3, 04.12.) "Neue Welt": eine der Generator-Karten (multiplay/maps/<n>c-Zufall-*, game.js wie Entropy) - die Landschaft
// entsteht bei jedem Spielstart neu. Kleinste Generator-Karte mit mindestens so vielen Plaetzen wie jetzt; Wueste/Rockies im Wechsel.
void generatedMap()
{
	std::vector<LEVEL_DATASET *> gen;
	int best = 1000;
	for (int cam = 1; cam <= 4; ++cam)
	{
		for (LEVEL_DATASET *l : enumerateMultiMaps(cam, 0))
		{
			if (l == nullptr || l->pName.rfind("Zufall-", 0) != 0 || l->players < game.maxPlayers) { continue; }
			if (l->players < best) { best = l->players; gen.clear(); }
			if (l->players == best) { gen.push_back(l); }
		}
	}
	if (gen.empty()) { randomMap(); return; }
	std::sort(gen.begin(), gen.end(), [](const LEVEL_DATASET *a, const LEVEL_DATASET *b) { return a->pName < b->pName; });
	size_t pick = 0;
	for (size_t i = 0; i < gen.size(); ++i) { if (gen[i]->pName == game.map) { pick = (i + 1) % gen.size(); break; } }
	switchMapKeepSlots(gen[pick]);
}

int tileset()
{
	LEVEL_DATASET *lev = levFindDataSet(game.map, &game.hash);
	return lev ? static_cast<int>(guessMapTilesetType(lev)) : -1;
}

void touch() { netPlayersUpdated = true; }

static const char *SETUP_FILE = "modskirmish.json";

void saveSetup()
{
	nlohmann::json j;
	j["version"] = 1;
	j["map"] = std::string(game.map);
	j["base"] = static_cast<int>(game.base);
	j["power"] = static_cast<int>(game.power);
	j["tech"] = static_cast<int>(game.techLevel);
	j["scavengers"] = static_cast<int>(game.scavengers);
	j["alliance"] = static_cast<int>(game.alliance);
	j["timeLimit"] = static_cast<int>(game.gameTimeLimitMinutes);
	j["biome"] = static_cast<int>(modbiome::chosen());
	j["unitLimit"] = modunitlimit::chosen();   // MOD (04.12.)
	{
		const modlayer::WorldConfig wc = modlayer::chosenConfig();   // MOD (03.12.)
		j["world"] = nlohmann::json{ {"planets", wc.planets}, {"underground", wc.underground}, {"orbit", wc.orbit}, {"highOrbit", wc.highOrbit}, {"deep", wc.deep},
		                             {"emptySpace", wc.emptySpace} };
	}
	nlohmann::json slots = nlohmann::json::array();
	for (unsigned p = 0; p < game.maxPlayers && p < MAX_PLAYERS; ++p)
	{
		const PLAYER &pl = NetPlay.players[p];
		nlohmann::json sl;
		sl["human"] = isHumanPlayer(static_cast<int>(p));
		sl["ai"] = (pl.ai >= 0 && pl.ai < static_cast<int>(aidata.size())) ? std::string(aidata[static_cast<size_t>(pl.ai)].js) : std::string();
		sl["difficulty"] = static_cast<int>(pl.difficulty);
		sl["team"] = pl.team;
		sl["faction"] = static_cast<int>(pl.faction);
		slots.push_back(sl);
	}
	j["slots"] = slots;
	const std::string out = j.dump(1);
	saveFile(SETUP_FILE, out.c_str(), static_cast<UDWORD>(out.size()));
}

bool loadSetup()
{
	if (!PHYSFS_exists(SETUP_FILE)) { return false; }
	std::vector<char> buf;
	if (!loadFileToBufferVector(SETUP_FILE, buf, false, true)) { return false; }
	nlohmann::json j = nlohmann::json::parse(buf.data(), nullptr, false);
	if (j.is_discarded() || !j.is_object()) { return false; }
	LEVEL_DATASET *lev = levFindDataSet(j.value("map", std::string()).c_str());
	if (lev == nullptr) { return false; }   // Karte gibt es nicht mehr: Standard lassen
	updateMapSettings(lev);
	requestMapPreviewLoad(false);
	loadMapChallengeAndPlayerSettings();
	setBase(j.value("base", static_cast<int>(game.base)));
	setPower(j.value("power", static_cast<int>(game.power)));
	setTech(j.value("tech", static_cast<int>(game.techLevel)));
	setScavengers(j.value("scavengers", static_cast<int>(game.scavengers)));
	setAlliance(j.value("alliance", static_cast<int>(game.alliance)));
	setTimeLimit(j.value("timeLimit", 0));
	modbiome::choose(modbiome::fromInt(j.value("biome", 0)));
	modunitlimit::choose(j.value("unitLimit", 500));   // MOD (04.12.)
	if (j.contains("world") && j["world"].is_object())   // MOD (03.12.)
	{
		const nlohmann::json &w = j["world"];
		modlayer::WorldConfig wc{ w.value("planets", 1), w.value("underground", true), w.value("orbit", true), w.value("highOrbit", true) };
		wc.deep = w.value("deep", true);   // (11.12.)
		wc.emptySpace = w.value("emptySpace", false);
		modlayer::chooseConfig(wc);
	}
	const nlohmann::json slots = j.value("slots", nlohmann::json::array());
	for (unsigned p = 0; p < game.maxPlayers && p < MAX_PLAYERS && p < slots.size(); ++p)
	{
		const nlohmann::json &sl = slots[p];
		if (!sl.is_object()) { continue; }
		const FactionID fac = static_cast<FactionID>(std::clamp(sl.value("faction", 0), 0, static_cast<int>(NUM_FACTIONS) - 1));
		if (isHumanPlayer(static_cast<int>(p)))
		{
			setTeam(p, static_cast<unsigned>(std::max(0, sl.value("team", 0))));
			changeFaction(p, fac, realSelectedPlayer);
			continue;
		}
		const std::string js = sl.value("ai", std::string());
		int ai = AI_CLOSED;
		for (size_t i = 0; i < aidata.size() && !js.empty(); ++i) { if (js == aidata[i].js) { ai = static_cast<int>(i); break; } }
		setAI(p, ai);
		if (ai >= 0)
		{
			NetPlay.players[p].difficulty = static_cast<AIDifficulty>(sl.value("difficulty", static_cast<int>(AIDifficulty::MEDIUM)));
			setTeam(p, static_cast<unsigned>(std::max(0, sl.value("team", 1))));
			changeFaction(p, fac, realSelectedPlayer);
		}
	}
	netPlayersUpdated = true;
	return true;
}

void startGame()
{
	if (!NetPlay.isHost)
	{
		// im Gefecht wird erst beim Start "gehostet" (ersetzt den alten Host-Knopf)
		auto ui = currentMultiOptionsTitleUI.lock();
		if (!ui || ingame.side != InGameSide::HOST_OR_SINGLEPLAYER || !ui->modStartHost()) { return; }
	}
	sendReadyRequest(selectedPlayer, true);
	if (!multiplayPlayersReady())
	{
		debug(LOG_INFO, "MOD-Gefecht: Start nicht moeglich (zu wenige Spieler oder alle im selben Team)");
		return;
	}
	modskirmishui::shutdown();
	startMultiplayerGame();
	NETsetPlayerConnectionStatus(CONNECTIONSTATUS_NORMAL, NET_ALL_PLAYERS);   // wie der Bereit-Knopf
}
}
