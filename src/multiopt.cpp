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
 * multiopt.cpp
 *
 * Alex Lee,97/98, Pumpkin Studios
 *
 * Routines for setting the game options and starting the init process.
 */
#include "lib/framework/frame.h"			// for everything

#include "lib/framework/file.h"
#include "lib/framework/wzapp.h"
#include "lib/framework/physfs_ext.h"
#include "lib/framework/frameresource.h"
#include "lib/framework/resource_loading_controller.h"
#include "resource_loading_dispatch.h"

#include "lib/ivis_opengl/piepalette.h" // for pal_Init()
#include "lib/ivis_opengl/piestate.h"

#include "map.h"
#include "game.h"			// for loading maps
#include "message.h"		// for clearing messages.
#include "main.h"
#include "display3d.h"		// for changing the viewpoint
#include "power.h"
#include "lib/widget/widget.h"
#include "lib/gamelib/gtime.h"
#include "lib/netplay/netplay.h"
#include "hci.h"
#include "configuration.h"			// lobby cfg.
#include "clparse.h"

#include "component.h"
#include "console.h"
#include "multiplay.h"
#include "ordersource.h"
#include "lib/sound/audio.h"
#include "multijoin.h"
#include "frontend.h"
#include "levels.h"
#include "loadsave.h"
#include "modding.h"
#include "multistat.h"
#include "multiint.h"
#include "multilimit.h"
#include "multigifts.h"
#include "multiint.h"
#include "multirecv.h"
#include "multivote.h"
#include "template.h"
#include "activity.h"
#include "warzoneconfig.h"
#include "screens/netpregamescreen.h"
#include "game_world.h"

#define MAX_STRUCTURE_LIMITS 4096 // Set a high (but explicit) maximum for the number of structure limits supported
static constexpr uint32_t MaxModHashes = 255;

// send complete game info set!
void sendOptions()
{
	ASSERT_HOST_ONLY(return);
	ASSERT_OR_RETURN(, GetGameMode() != GS_NORMAL, "sendOptions shouldn't be called after the game has started");

	game.modHashes = getModHashList();

	auto w = NETbeginEncode(NETbroadcastQueue(), NET_OPTIONS);
	// First send information about the game
	NETuint8_t(w, static_cast<uint8_t>(game.type));
	NETstring(w, game.map, 128);
	NETbin(w, game.hash.bytes, game.hash.Bytes);
	uint32_t modHashesSize = game.modHashes.size();
	NETcount(w, modHashesSize, MaxModHashes);
	for (auto &hash : game.modHashes)
	{
		NETbin(w, hash.bytes, hash.Bytes);
	}
	NETuint8_t(w, game.maxPlayers);
	NETstring(w, game.name, 128);
	NETuint32_t(w, game.power);
	NETuint8_t(w, game.base);
	NETuint8_t(w, game.alliance);
	NETuint8_t(w, game.scavengers);
	NETbool(w, game.isMapMod);
	NETuint32_t(w, game.techLevel);
	if (game.inactivityMinutes > 0 && game.inactivityMinutes < MIN_MPINACTIVITY_MINUTES)
	{
		debug(LOG_ERROR, "Invalid inactivityMinutes value specified: %" PRIu32 "; resetting to: %" PRIu32, game.inactivityMinutes, static_cast<uint32_t>(MIN_MPINACTIVITY_MINUTES));
		game.inactivityMinutes = MIN_MPINACTIVITY_MINUTES;
	}
	NETuint32_t(w, game.inactivityMinutes);
	if (game.gameTimeLimitMinutes > 0 && game.gameTimeLimitMinutes < MIN_MPGAMETIMELIMIT_MINUTES)
	{
		debug(LOG_ERROR, "Invalid gameTimeLimitMinutes value specified: %" PRIu32 "; resetting to: %" PRIu32, game.gameTimeLimitMinutes, static_cast<uint32_t>(MIN_MPGAMETIMELIMIT_MINUTES));
		game.gameTimeLimitMinutes = MIN_MPGAMETIMELIMIT_MINUTES;
	}
	NETuint32_t(w, game.gameTimeLimitMinutes);
	NETuint8_t(w, static_cast<uint8_t>(game.playerLeaveMode));
	game.playerReconnectWaitSeconds = clampPlayerReconnectWaitSeconds(game.playerReconnectWaitSeconds);
	NETuint16_t(w, game.playerReconnectWaitSeconds);
	NETuint16_t(w, game.pathfindingBackend);

	for (unsigned i = 0; i < MAX_PLAYERS; i++)
	{
		NETint8_t(w, static_cast<int8_t>(NetPlay.players[i].difficulty));
	}

	// Send the list of who is still joining
	for (unsigned i = 0; i < MAX_CONNECTED_PLAYERS; i++)
	{
		NETbool(w, ingame.JoiningInProgress[i]);
	}

	// Same goes for the alliances
	for (unsigned i = 0; i < MAX_PLAYERS; i++)
	{
		for (unsigned j = 0; j < MAX_PLAYERS; j++)
		{
			NETuint8_t(w, alliances[i][j]);
		}
	}

	// Send the number of structure limits to expect
	uint32_t numStructureLimits = static_cast<uint32_t>(ingame.structureLimits.size());
	if (numStructureLimits > MAX_STRUCTURE_LIMITS)
	{
		debug(LOG_ERROR, "Number of structure limits (%" PRIu32") exceeds maximum supported - truncating", numStructureLimits);
		numStructureLimits = MAX_STRUCTURE_LIMITS;
	}
	NETcount(w, numStructureLimits, MAX_STRUCTURE_LIMITS);
	debug(LOG_NET, "(Host) Structure limits to process on client is %zu", ingame.structureLimits.size());
	// Send the structures changed
	for (uint32_t i = 0; i < numStructureLimits; ++i)
	{
		NETuint32_t(w, ingame.structureLimits[i].id);
		NETuint32_t(w, ingame.structureLimits[i].limit);
	}
	updateStructureDisabledFlags();
	NETuint8_t(w, ingame.flags);

	NETend(w);

	// also send a NET_HOST_CONFIG msg here
	sendHostConfig();

	ActivityManager::instance().updateMultiplayGameData(game, ingame, NETGameIsLocked());
}

std::vector<MULTISTRUCTLIMITS> oldStructureLimits;

// ////////////////////////////////////////////////////////////////////////////
// Host Campaign.
bool hostCampaign(const char *SessionName, char *hostPlayerName, bool spectatorHost, bool skipResetAIs, uint16_t desiredOpenSpectatorSlots)
{
	debug(LOG_WZ, "Hosting campaign: '%s', player: '%s'", SessionName, hostPlayerName);

	freeMessages();

	PLAYERSTATS playerStats;
	loadMultiStats(hostPlayerName, &playerStats);

	if (!NEThostGame())
	{
		return false;
	}

	NetPlay.players[selectedPlayer].ready = false;
	setPlayerName(selectedPlayer, hostPlayerName);

	ingame.localJoiningInProgress = true;
	ingame.JoiningInProgress[selectedPlayer] = true;
	ingame.PendingDisconnect[selectedPlayer] = false;
	ingame.joinTimes[selectedPlayer] = std::chrono::steady_clock::now();
	ingame.lastReadyTimes[selectedPlayer].reset();
	ingame.lastNotReadyTimes[selectedPlayer].reset();
	ingame.secondsNotReady[selectedPlayer] = 0;
	ingame.playerLeftGameTime[selectedPlayer].reset();
	bMultiPlayer = true;
	bMultiMessages = true; // enable messages

	setMultiStats(selectedPlayer, playerStats, false);
	setMultiStats(selectedPlayer, playerStats, true);

	multiStatsSetVerifiedHostIdentityFromJoin(playerStats.identity.toBytes(EcKey::Public));

	ActivityManager::instance().updateMultiplayGameData(game, ingame, NETGameIsLocked());
	return true;
}

// ////////////////////////////////////////////////////////////////////////////
// Tell the host we are leaving the game 'nicely', (we wanted to) and not
// because we have some kind of error. (dropped or disconnected)
bool sendLeavingMsg()
{
	debug(LOG_NET, "We are leaving 'nicely'");
	auto w = NETbeginEncode(NETnetQueue(NetPlay.hostPlayer), NET_PLAYER_LEAVING);
	{
		bool host = NetPlay.isHost;
		uint32_t id = selectedPlayer;

		NETuint32_t(w, id);
		NETbool(w, host);
	}
	NETend(w);
	NETflush();

	return true;
}

// ////////////////////////////////////////////////////////////////////////////
// called in Init.c to shutdown the whole netgame gubbins.
bool multiShutdown()
{
	debug(LOG_MAIN, "shutting down networking");
	NETshutdown();

	debug(LOG_MAIN, "free game data (structure limits)");
	ingame.structureLimits.clear();

	shutdownGameStartScreen();

	return true;
}

// ////////////////////////////////////////////////////////////////////////////
// fromSnapshot: a GameState load, whose restored world is authoritative
static bool gameInit(bool fromSnapshot)
{
	UDWORD			player;

	// Various sanity checks (for *true* multiplayer)
	for (player = 0; player < MAX_CONNECTED_PLAYERS; player++)
	{
		if (player < MAX_PLAYERS)
		{
			if (NetPlay.players[player].allocated)
			{
				ASSERT(NetPlay.players[player].difficulty == AIDifficulty::HUMAN, "Found an allocated (human) player (%u) with mis-matched difficulty (%d)", player, (int)NetPlay.players[player].difficulty);

			}
		}

		if (bMultiPlayer && NetPlay.bComms)
		{
			if (!NetPlay.players[player].allocated)
			{
				ASSERT(NetPlay.players[player].difficulty != AIDifficulty::HUMAN, "Found a non-human slot (%u) with mis-matched (human) difficulty (%d)", player, (int)NetPlay.players[player].difficulty);
				ASSERT(NetPlay.players[player].ai < 0 || NetPlay.players[player].difficulty != AIDifficulty::DISABLED, "Slot (%u) has AI, but disabled difficulty?", player);
			}
		}
	}

	// A GameState load restored the world with the players below already removed and the spectators converted.
	// Only the local player's spectator interface needs setting up again.
	if (fromSnapshot)
	{
		if (selectedPlayer < NetPlay.players.size() && NetPlay.players[selectedPlayer].isSpectator)
		{
			setUpLocalSpectatorInterface();
			setPlayerHasLost(true); // set this flag to true so we don't accumulate loss statistics
		}
		return true;
	}

	for (player = 1; player < MAX_CONNECTED_PLAYERS; player++)
	{
		// we want to remove disabled AI & all the other players that don't belong
		if ((NetPlay.players[player].difficulty == AIDifficulty::DISABLED || player >= game.maxPlayers)
			&& player != scavengerPlayer()
			&& !(NetPlay.players[player].isSpectator && NetPlay.players[player].allocated)
			&& !(player < game.maxPlayers && NetPlay.players[player].allocated))
		{
			clearPlayer(gameWorld, player, true);			// do this quietly
			debug(LOG_NET, "removing disabled AI (%d) from map.", player);
		}
	}

	for (auto i = 0; i < NetPlay.players.size(); i++)
	{
		if (NetPlay.players[i].isSpectator)
		{
			// player is starting as a spectator
			makePlayerSpectator(i, true, true);
			if (i == selectedPlayer)
			{
				setPlayerHasLost(true); // set this flag to true so we don't accumulate loss statistics
			}
		}
	}

	unsigned playerCount = 0;
	for (int index = 0; index < game.maxPlayers; ++index)
	{
		playerCount += NetPlay.players[index].ai >= 0 || NetPlay.players[index].allocated;
	}
	debug(LOG_NET, "Player count: %u", playerCount);

	return true;
}

// ////////////////////////////////////////////////////////////////////////////
// say hi to everyone else....
void playerResponding()
{
	ingame.startTime = std::chrono::steady_clock::now();
	ingame.localJoiningInProgress = false; // No longer joining.
	if (selectedPlayer < MAX_CONNECTED_PLAYERS)
	{
		ingame.JoiningInProgress[selectedPlayer] = false;
	}

	// Tell the world we're here
	auto w = NETbeginEncode(NETbroadcastQueue(), NET_PLAYERRESPONDING);
	NETuint32_t(w, selectedPlayer);
	NETend(w);
}

// ////////////////////////////////////////////////////////////////////////////
//called when the game finally gets fired up.
bool multiGameInit(bool fromSnapshot)
{
	UDWORD player;

	for (player = 0; player < MAX_CONNECTED_PLAYERS; player++)
	{
		openchannels[player] = true;								//open comms to this player.
	}

	gameInit(fromSnapshot);
	resetInvalidMessageLog();

	return true;
}

bool multiStartScreenInit()
{
	bDisplayMultiJoiningStatus = 1; // always display this
	gameTimeStop();
	intHideInterface(true);
	intHideInGameOptionsButton();
	createGameStartScreen([] {
		// on game start overlay screen close...
		bDisplayMultiJoiningStatus = 0;
		intShowInterface();
		// restart gameTime
		gameTimeStart();
	});

	return true;
}

////////////////////////////////
// at the end of every game.
bool multiGameShutdown()
{
	debug(LOG_NET, "%s is shutting down.", getPlayerName(selectedPlayer));

	{
		const std::string provenance = orderProvenanceSummary();
		if (!provenance.empty())
		{
			debug(LOG_INFO, "Order provenance: %s", provenance.c_str());
		}
	}

	shutdownGameStartScreen();	// make sure the start screen overlay is closed (in case the game shuts down before it fully starts)

	sendLeavingMsg();							// say goodbye

	if (selectedPlayer < MAX_CONNECTED_PLAYERS && !NETisReplay())
	{
		PLAYERSTATS st = getMultiStats(selectedPlayer);	// save stats

		saveMultiStats(sPlayer, sPlayer, &st);
	}

	// close game
	NETclose();
	resetInvalidMessageLog();

	ingame.structureLimits.clear();
	ingame.flags = 0;

	ingame.localJoiningInProgress = false; // Clean up
	ingame.localOptionsReceived = false;
	ingame.side = InGameSide::HOST_OR_SINGLEPLAYER;
	ingame.TimeEveryoneIsInGame = nullopt;
	ingame.cheatsLocked = nullopt;
	ingame.startTime = std::chrono::steady_clock::time_point();
	ingame.endTime = nullopt;
	ingame.lastLagCheck = std::chrono::steady_clock::time_point();
	ingame.lastDesyncCheck = std::chrono::steady_clock::time_point();
	ingame.lastPlayerDataCheck2 = std::chrono::steady_clock::time_point();
	NetPlay.isHost					= false;
	bMultiPlayer					= false;	// Back to single player mode
	bMultiMessages					= false;
	selectedPlayer					= 0;		// Back to use player 0 (single player friendly)

	NET_InitPlayers();

	resetKickVoteData();
	resetAllMultiOptionPrefValues();

	return true;
}

static void informOnHostChatPermissionChanges(const std::array<bool, MAX_CONNECTED_PLAYERS>& priorHostChatPermissions)
{
	uint32_t numSlotsWithChatPermissionsEnabled = 0;
	uint32_t numSlotsWithChatPermissionsDisabled = 0;
	uint32_t numPlayersWithChatPermissionsFreshlyEnabled = 0;
	uint32_t numPlayersWithChatPermissionsFreshlyDisabled = 0;
	for (int i = 0; i < MAX_CONNECTED_PLAYERS; i++)
	{
		if (priorHostChatPermissions[i] != ingame.hostChatPermissions[i])
		{
			if (isHumanPlayer(i))
			{
				if (ingame.hostChatPermissions[i])
				{
					++numPlayersWithChatPermissionsFreshlyEnabled;
				}
				else
				{
					++numPlayersWithChatPermissionsFreshlyDisabled;
				}
			}
		}

		if (ingame.hostChatPermissions[i])
		{
			++numSlotsWithChatPermissionsEnabled;
		}
		else
		{
			++numSlotsWithChatPermissionsDisabled;
		}
	}

	if (numPlayersWithChatPermissionsFreshlyEnabled == 0 && numPlayersWithChatPermissionsFreshlyDisabled == 0)
	{
		// no changes detected
		return;
	}

	if (numSlotsWithChatPermissionsEnabled > 0 && numSlotsWithChatPermissionsDisabled == 0
		&& numPlayersWithChatPermissionsFreshlyEnabled > 1)
	{
		// Enabled for everyone (and more than one person changed)
		addConsoleMessage(_("The host has enabled free chat for everyone."), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
		return;
	}

	if (numSlotsWithChatPermissionsEnabled == 0 && numSlotsWithChatPermissionsDisabled > 0
		&& numPlayersWithChatPermissionsFreshlyDisabled > 1)
	{
		// Disabled for everyone
		addConsoleMessage(_("The host has muted free chat for everyone."), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
		return;
	}

	// Otherwise, output changes for each changed player
	std::vector<int> playerIdxFreechatEnabled;
	std::vector<int> playerIdxFreechatDisabled;
	for (int i = 0; i < MAX_CONNECTED_PLAYERS; i++)
	{
		if (priorHostChatPermissions[i] != ingame.hostChatPermissions[i])
		{
			if (!isHumanPlayer(i))
			{
				// skip notices for non-human slots
				continue;
			}
			if (i == selectedPlayer)
			{
				if (GetGameMode() != GS_NORMAL)
				{
					// skip notices for self when in lobby - those are handled elsewhere
					continue;
				}
			}
			if (ingame.hostChatPermissions[i])
			{
				// Host enabled free chat for player
				playerIdxFreechatEnabled.push_back(i);
			}
			else
			{
				// Host disabled free chat for player
				playerIdxFreechatDisabled.push_back(i);
			}
		}
	}

	if (!playerIdxFreechatEnabled.empty())
	{
		if (playerIdxFreechatEnabled.size() == 1)
		{
			auto msg = astringf(_("The host has enabled free chat for player: %s"), getPlayerName(playerIdxFreechatEnabled[0]));
			addConsoleMessage(msg.c_str(), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
		}
		else
		{
			auto msg = astringf(_("The host has enabled free chat for %d players"), static_cast<int>(playerIdxFreechatEnabled.size()));
			addConsoleMessage(msg.c_str(), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
	   }
	}

	if (!playerIdxFreechatDisabled.empty())
	{
		if (playerIdxFreechatDisabled.size() == 1)
		{
			auto msg = astringf(_("The host has muted free chat for player: %s"), getPlayerName(playerIdxFreechatDisabled[0]));
			addConsoleMessage(msg.c_str(), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
		}
		else
		{
			auto msg = astringf(_("The host has muted free chat for %d players"), static_cast<int>(playerIdxFreechatDisabled.size()));
			addConsoleMessage(msg.c_str(), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
		}
	}
}

static void NETlockedOptions(MessageWriter& w, const MultiplayOptionsLocked& lockedOpts)
{
	NETbool(w, lockedOpts.scavengers);
	NETbool(w, lockedOpts.alliances);
	NETbool(w, lockedOpts.teams);
	NETbool(w, lockedOpts.power);
	NETbool(w, lockedOpts.difficulty);
	NETbool(w, lockedOpts.ai);
	NETbool(w, lockedOpts.position);
	NETbool(w, lockedOpts.bases);
	NETbool(w, lockedOpts.spectators);
	NETbool(w, lockedOpts.name);
	NETbool(w, lockedOpts.readybeforefull);
	NETbool(w, lockedOpts.cheats);
}

static void NETlockedOptions(MessageReader &r, MultiplayOptionsLocked& lockedOpts)
{
	NETbool(r, lockedOpts.scavengers);
	NETbool(r, lockedOpts.alliances);
	NETbool(r, lockedOpts.teams);
	NETbool(r, lockedOpts.power);
	NETbool(r, lockedOpts.difficulty);
	NETbool(r, lockedOpts.ai);
	NETbool(r, lockedOpts.position);
	NETbool(r, lockedOpts.bases);
	NETbool(r, lockedOpts.spectators);
	NETbool(r, lockedOpts.name);
	NETbool(r, lockedOpts.readybeforefull);
	NETbool(r, lockedOpts.cheats);
}

void sendHostConfig()
{
	ASSERT_HOST_ONLY(return);

	auto w = NETbeginEncode(NETbroadcastQueue(), NET_HOST_CONFIG);

	// Send the list of host-set player chat permissions
	for (unsigned i = 0; i < MAX_CONNECTED_PLAYERS; i++)
	{
		NETbool(w, ingame.hostChatPermissions[i]);
	}

	// Send the "locked" options configuration
	NETlockedOptions(w, getLockedOptions());

	NETend(w);
}

// ////////////////////////////////////////////////////////////////////////////
// host config (options that don't impact gameplay but might impact things like chat). (recvd in both frontend and in-game)
// returns: false if the host config details should be considered invalid and the client should disconnect
bool recvHostConfig(NETQUEUE queue)
{
	ASSERT_OR_RETURN(true /* silently ignore */, queue.index == NetPlay.hostPlayer, "NET_HOST_CONFIG received from unexpected player: %" PRIu8 " - ignoring", queue.index);

	std::array<bool, MAX_CONNECTED_PLAYERS> priorHostChatPermissions = ingame.hostChatPermissions;

	debug(LOG_NET, "Receiving host_config from host");
	auto r = NETbeginDecode(queue, NET_HOST_CONFIG);

	// Host-set player chat permissions
	for (unsigned int i = 0; i < MAX_CONNECTED_PLAYERS; i++)
	{
		NETbool(r, ingame.hostChatPermissions[i]);
	}

	// "Locked" options configuration
	MultiplayOptionsLocked newLockedOpts;
	NETlockedOptions(r, newLockedOpts);
	updateLockedOptionsFromHost(newLockedOpts);

	NETend(r);

	informOnHostChatPermissionChanges(priorHostChatPermissions);
	multiLobbyHandleHostOptionsChanges(priorHostChatPermissions);

	return true;
}

void printStructureLimitsInfo(std::vector<MULTISTRUCTLIMITS>& structureLimits, const PrintStructureLimitsLineFunc& printLineFunc)
{
	if (!bLimiterLoaded)
	{
		// Can't print full limits information if we don't have them loaded
		if (!structureLimits.empty())
		{
			printLineFunc(astringf(_("Host initialized %u limits, unable to show them due to mods"), static_cast<unsigned>(structureLimits.size())));
		}
		else
		{
			printLineFunc(_("Limits set to default."));
		}
		return;
	}

	// need to calculate nondefaultlimitsize
	size_t nondefaultlimitsize = 0;
	for (size_t i = 0; i < structureLimits.size(); ++i)
	{
		if (structureLimits[i].id < numStructureStats)
		{
			ASSERT(asStructureStats != nullptr, "numStructureStats > 0, but asStructureStats is null??");
			if (asStructureStats[structureLimits[i].id].base.limit != structureLimits[i].limit)
			{
				nondefaultlimitsize++;
			}
		}
	}

	if (nondefaultlimitsize == 0)
	{
		printLineFunc(_("Limits set to default."));
		return;
	}

	printLineFunc(astringf(_("Changed structure limits [%u]:"), static_cast<unsigned>(nondefaultlimitsize)));
	int changedNum = 1;
	for (size_t i = 0; i < structureLimits.size(); i++)
	{
		if (structureLimits[i].id < numStructureStats)
		{
			if (asStructureStats[structureLimits[i].id].base.limit != structureLimits[i].limit)
			{
				WzString structname = asStructureStats[structureLimits[i].id].name;
				std::string tmpConsoleMsgStr;
				if (asStructureStats[structureLimits[i].id].base.limit != LOTS_OF)
				{
					tmpConsoleMsgStr = astringf(_("[%d] Limit [%s]: %u (default: %u)"), changedNum, structname.toUtf8().c_str(), structureLimits[i].limit, asStructureStats[structureLimits[i].id].base.limit);
				}
				else
				{
					tmpConsoleMsgStr = astringf(_("[%d] Limit [%s]: %u (default: no limit)"), changedNum, structname.toUtf8().c_str(), structureLimits[i].limit);
				}
				printLineFunc(tmpConsoleMsgStr);
				changedNum++;
			}
		}
		else
		{
			std::string tmpConsoleMsgStr = astringf(_("[%zu] Limit that is bigger than numStructureStats (%u): %u"), i, structureLimits[i].id, structureLimits[i].limit);
			printLineFunc(tmpConsoleMsgStr);
		}
	}
}
