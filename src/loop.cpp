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
 * Loop.c
 *
 * The main game loop
 *
 */
#include "lib/framework/frame.h"
#include "lib/framework/gamepad_input.h"
#include "lib/framework/input.h"
#include "lib/framework/strres.h"
#include "lib/framework/wzapp.h"
#include "lib/framework/object_list_iteration.h"

#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piestate.h" //ivis render code
#include "lib/ivis_opengl/piemode.h"
// FIXME Direct iVis implementation include!
#include "lib/ivis_opengl/screen.h"

#include "lib/gamelib/gtime.h"
#include "lib/sound/audio.h"
#include "lib/sound/cdaudio.h"
#include "lib/sound/mixer.h"
#include "lib/netplay/netplay.h"

#include "loop.h"
#include "modguard.h"
#include "modmines.h"
#include "modspacemap.h"   // MOD (02.12.): Weltraumkarten
#include "modai.h"
#include "modfactech.h"
#include "modoutpost.h"
#include "modrocket.h"
#include "modapc.h"
#include "modrail.h"
#include "modbridge.h"
#include "modruin.h"
#include "modroad.h"
#include "modfacing.h"
#include "modnuke.h"
#include "modicbm.h"
#include "modsat.h"
#include "gamestate_serialize.h"
#include "gamestate_harness.h"
#include "movebench.h"
#include "pathbench.h"
#include "corridordump.h"
#include "corridor_gate.h"
#include "perfcounters.h"
#include "cameratrace.h"
#include "objects.h"
#include "display.h"
#include "map.h"
#include "hci.h"
#include "ingameop.h"
#include "miscimd.h"
#include "effects.h"
#include "radar.h"
#include "projectile.h"
#include "console.h"
#include "power.h"
#include "message.h"
#include "bucket3d.h"
#include "display3d.h"
#include "warzoneconfig.h"

#include "multiplay.h" //ajl
#include "levels.h"
#include "visibility.h"
#include "multimenu.h"
#include "intelmap.h"
#include "input/gamepadbindings.h"
#include "loadsave.h"
#include "game.h"
#include "gamestate_capture.h"
#include "gamestate_snapshot.h"
#include "gamestate_snapshot_ring.h"
#include "gamestate_replay_seek.h"
#include "multijoin.h"
#include "lighting.h"
#include "intimage.h"
#include "lib/framework/cursors.h"
#include "seqdisp.h"
#include "mission.h"
#include "warcam.h"
#include "lighting.h"
#include "mapgrid.h"
#include "edit3d.h"
#include "fpath.h"
#include "pathfinding_backend.h"
#include "cmddroid.h"
#include "keybind.h"
#include "wrappers.h"
#include "random.h"
#include "qtscript.h"
#include "version.h"
#include "notifications.h"
#include "scores.h"
#include "clparse.h"
#include "gamehistorylogger.h"
#include "profiling.h"
#include "wzapi.h"

#include "warzoneconfig.h"

#ifdef DEBUG
#include "objmem.h"
#endif
#include "modgrid.h"
#include "modlayer.h"
#include "modlayermap.h"
#include "modoil.h"
#include "modbldfx.h"
#include "modradio.h"
#include "modsalvage.h"
#include "moddrama.h"
#include "modvoice.h"
#include "modwreck.h"
#include "modparts.h"
#include "modmorale.h"
#include "modrecover.h"
#include "modnestcrew.h"
#include "modfort.h"
#include "modmobilefactory.h"
#include "modairwar.h"
#include "modgdiart.h"
#include "modshield.h"
#include "modcrates.h"
#include "modincoming.h"
#include "modterrain.h"
#include "modtunnel.h"
#include "modairlift.h"
#include "modwasdfire.h"
#include "modgroundfire.h"
#include "modbuild.h"
#include "modpaint.h"
#include "modinvade.h"
#include "modlava.h"
#include "modammo.h"
#include "modauto.h"
#include "modcover.h"
#include "modunitlimit.h"
#include "modcompbody.h"
#include "modtankguns.h"
#include "modfuel.h"
#include "modcybpower.h"

#include <numeric>


/*
 * Global variables
 */
size_t loopPieCount;
size_t loopPolyCount;

/*
 * local variables
 */
static bool paused = false;
static bool video = false;

// Time data for skipping videos.
struct VIDEO_TIME_SKIP_STATE
{
	std::chrono::steady_clock::time_point begin;
	bool canSkip;
};

//holds which pause is valid at any one time
struct PAUSE_STATE
{
	bool gameUpdatePause;
	bool audioPause;
	bool scriptPause;
	bool scrollPause;
	bool consolePause;
};
static PAUSE_STATE pauseState;
static VIDEO_TIME_SKIP_STATE videoTimeSkipState;
static size_t maxFastForwardTicks = WZ_DEFAULT_MAX_FASTFORWARD_TICKS;
static bool fastForwardTicksFixedToNormalTickRate = true; // can be set to false to "catch-up" as quickly as possible (but this may result in more jerky behavior)
static std::chrono::milliseconds sequenceMinSkipTime = std::chrono::milliseconds(800);

static unsigned numDroids[MAX_PLAYERS];
static unsigned numMissionDroids[MAX_PLAYERS];
static unsigned numTransporterDroids[MAX_PLAYERS];
static unsigned numCommandDroids[MAX_PLAYERS];
static unsigned numConstructorDroids[MAX_PLAYERS];

static SDWORD videoMode = 0;
static bool backdropWasActiveBeforeVideo = false;

LOOP_MISSION_STATE		loopMissionState = LMS_NORMAL;

bool levelChangePending()
{
	return loopMissionState != LMS_NORMAL;
}

// this is set by scrStartMission to say what type of new level is to be started
LEVEL_TYPE nextMissionType = LEVEL_TYPE::LDS_NONE;
LEVEL_TYPE prevMissionType = LEVEL_TYPE::LDS_NONE;

static void resetVideoSkipStates()
{
	videoTimeSkipState.begin = std::chrono::steady_clock::now();
	videoTimeSkipState.canSkip = false;
}

// A save from the in-game save menu, at the next safe point (see gamestate_capture.h):
// now, unless a networked game is waiting for a player's messages for the next tick.
static void saveGameFromMenu(const std::string &path)
{
	requestGameStateCapture([path]() {
		char msgbuffer[256] = {'\0'};
		if (saveGame(path.c_str(), GTYPE_SAVE_MIDMISSION))
		{
			sstrcpy(msgbuffer, _("GAME SAVED: "));
			sstrcat(msgbuffer, savegameWithoutExtension(path.c_str()));
			addConsoleMessage(msgbuffer, LEFT_JUSTIFY, NOTIFY_MESSAGE);
		}
		else
		{
			ASSERT(false, "saveGame(\"%s\") failed", path.c_str());
			sstrcpy(msgbuffer, _("Could not save game!"));
			addConsoleMessage(msgbuffer, LEFT_JUSTIFY, NOTIFY_MESSAGE);
			deleteSaveGame_classic(path.c_str());
		}
	});
}

static GAMECODE renderLoop()
{
	WZ_PROFILE_SCOPE(renderLoop);
	camtrace::markStage(camtrace::Stage::RenderBegin);
	if (bMultiPlayer && !NetPlay.isHostAlive && NetPlay.bComms && !NetPlay.isHost)
	{
		handleInGameHostQuit();
	}

	audio_Update();
	camtrace::markStage(camtrace::Stage::AudioEnd);

	wzShowMouse(!isGamepadActiveInput());

	INT_RETVAL intRetVal = INT_NONE;
	if (!paused)
	{
		/* Always refresh the widgets' backing stores if needed, even if we don't process clicks below */
		intDoScreenRefresh();
		gamestate::harness::afterScreenRefresh();

		/* Run the in game interface and see if it grabbed any mouse clicks */
		if (!getRotActive() && getWidgetsStatus() && dragBox3D.status != DRAG_DRAGGING && wallDrag.status != DRAG_DRAGGING)
		{
			intRetVal = intRunWidgets();
			screen_FlipIfBackDropTransition();

			// Send droid orders, if any. (Should do between intRunWidgets() calls, to avoid droid orders getting mixed up, in the case of multiple orders given while the game freezes due to net lag.)
			sendQueuedDroidInfo();
		}

		//don't process the object lists if paused or about to quit to the front end
		if (!gameUpdatePaused() && intRetVal != INT_QUIT)
		{
			if (dragBox3D.status != DRAG_DRAGGING && wallDrag.status != DRAG_DRAGGING
			    && (intRetVal == INT_INTERCEPT || isMouseOverRadar()))
			{
				// Using software cursors (when on) for these menus due to a bug in SDL's SDL_ShowCursor()
				wzSetCursor(CURSOR_DEFAULT);
			}

#ifdef DEBUG
			// check all flag positions for duplicate delivery points
			checkFactoryFlags();
#endif

			//handles callbacks for positioning of DP's
			process3DBuilding();
			processDeliveryRepos();

			//ajl. get the incoming netgame messages and process them.
			// FIXME Previous comment is deprecated. multiPlayerLoop does some other weird stuff, but not that anymore.
			if (bMultiPlayer)
			{
				multiPlayerLoop();
			}

			for (unsigned i = 0; i < MAX_PLAYERS; i++)
			{
				for (DROID *psCurr : gameWorld.objects.droids[i])
				{
					// Don't copy the next pointer - if droids somehow get destroyed in the graphics rendering loop, who cares if we crash.
					calcDroidIllumination(psCurr);
				}
			}
		}

		if (!consolePaused())
		{
			/* Process all the console messages */
			updateConsoleMessages();
		}
		if (!scrollPaused() && dragBox3D.status != DRAG_DRAGGING && intMode != INT_INGAMEOP)
		{
			displayRenderLoop();
		}
	}
	else  // paused
	{
		// Using software cursors (when on) for these menus due to a bug in SDL's SDL_ShowCursor()
		wzSetCursor(CURSOR_DEFAULT);

		if (!scrollPaused() && dragBox3D.status != DRAG_DRAGGING)
		{
			displayRenderLoop();
		}

		if (!bLoadSaveUp)
		{
			WidgetTriggers const &triggers = widgRunScreen(psWScreen);		// always run the screen, so overlays can process input

			if (InGameOpUp || intHelpOverlayIsUp())		// ingame options menu up, run it!
			{
				unsigned widgval = triggers.empty() ? 0 : triggers.front().widget->id; // Just use first click here, since the next click could be on another menu.

				intProcessInGameOptions(widgval);
				if (widgval == INTINGAMEOP_QUIT || widgval == INTINGAMEOP_CQ_DRAW)   // MOD (06.12.): Waffenstillstand verlaesst die Schlacht wie "Beenden"
				{
					if (gamePaused())
					{
						kf_TogglePauseMode();
					}
					intRetVal = INT_QUIT;
				}
			}
		}
		else if (runLoadSave(true) && strlen(sRequestResult))
		{
			debug(LOG_NEVER, "Returned %s", sRequestResult);
			if (bRequestLoad)
			{
				loopMissionState = LMS_LOADGAME;
				sstrcpy(saveGameName, sRequestResult);
			}
			else
			{
				if (saveInMissionRes())
				{
					// NOTE: this mission-results save path is currently unreachable (FUTURE TODO: remove)
					// GTYPE_SAVE_START is deprecated, so use MIDMISSION
					saveGameFromMenu(sRequestResult);
				}
				else if (bMultiPlayer || saveMidMission())
				{
					saveGameFromMenu(sRequestResult); //mid mission from [esc] menu
				}
				else
				{
					ASSERT(false, "Attempt to save game with incorrect load/save mode");
				}
			}
		}
	}

	/* Check for quit */
	bool quitting = false;
	// (A replay seek that can't restore any snapshot plays the replay again from the start: see gamestate_replay_seek.h)
	if (intRetVal == INT_QUIT || gamestate::replayRestartPending())
	{
		if (!loop_GetVideoStatus())
		{
			//quitting from the game to the front end
			//so get a new backdrop
			quitting = true;

			pie_LoadBackDrop(SCREEN_RANDOMBDROP);
		}
	}
	if (!loop_GetVideoStatus() && !quitting && !headlessGameMode())
	{
		if (!gameUpdatePaused())
		{
			processInput();

			processGestureInput();
			processGamepadCameraInput();

			//no key clicks or in Intelligence Screen
			if (!isMouseOverRadar() && !isDraggingInGameNotification() && !isMouseClickDownOnScreenOverlayChild() && intRetVal == INT_NONE && !InGameOpUp)
			{
				processMouseClickInput();
			}
			if (!gameStateRestoreFailed())  // a half-restored world isn't drawn
			{
				displayWorld();
			}
		}
		else
		{
			gamepadProcessPausedBindings();
		}
	}

	pie_GetResetCounts(&loopPieCount, &loopPolyCount);

	// deal with the mission state
	if (loopMissionState != LMS_NORMAL)
	{
		wzapi::processScriptQueuedObjectRemovals();
	}
	switch (loopMissionState)
	{
	case LMS_CLEAROBJECTS:
		missionDestroyObjects();
		setScriptPause(true);
		loopMissionState = LMS_SETUPMISSION;
		break;

	case LMS_NORMAL:
		// default
		break;
	case LMS_SETUPMISSION:
		setScriptPause(false);
		if (!setUpMission(nextMissionType))
		{
			return GAMECODE_QUITGAME;
		}
		break;
	case LMS_SAVECONTINUE:
		// just wait for this to be changed when the new mission starts
		break;
	case LMS_NEWLEVEL:
		nextMissionType = LEVEL_TYPE::LDS_NONE;
		return GAMECODE_NEWLEVEL;
		break;
	case LMS_LOADGAME:
		return GAMECODE_LOADGAME;
		break;
	default:
		ASSERT(false, "unknown loopMissionState");
		break;
	}

	if (quitting)
	{
		return GAMECODE_QUITGAME;
	}
	else if (loop_GetVideoStatus())
	{
		audio_StopAll();
		return GAMECODE_PLAYVIDEO;
	}

	return GAMECODE_CONTINUE;
}

// Carry out the various counting operations we perform each loop
void countUpdate(bool synch)
{
	for (unsigned i = 0; i < MAX_PLAYERS; i++)
	{
		//set the flag for each player
		setSatUplinkExists(false, i);

		numCommandDroids[i] = 0;
		numConstructorDroids[i] = 0;
		numDroids[i] = 0;
		numMissionDroids[i] = 0;
		numTransporterDroids[i] = 0;

		for (DROID *psCurr : gameWorld.objects.droids[i])
		{
			numDroids[i]++;
			switch (psCurr->droidType)
			{
			case DROID_COMMAND:
				numCommandDroids[i] += 1;
				break;
			case DROID_CONSTRUCT:
			case DROID_CYBORG_CONSTRUCT:
				numConstructorDroids[i] += 1;
				break;
			case DROID_TRANSPORTER:
			case DROID_SUPERTRANSPORTER:
				droidCountsInTransporter(psCurr, i);
				break;
			default:
				break;
			}
		}
		for (DROID *psCurr : mission.gameWorld.objects.droids[i])
		{
			numMissionDroids[i]++;
			switch (psCurr->droidType)
			{
			case DROID_COMMAND:
				numCommandDroids[i] += 1;
				break;
			case DROID_CONSTRUCT:
			case DROID_CYBORG_CONSTRUCT:
				numConstructorDroids[i] += 1;
				break;
			case DROID_TRANSPORTER:
			case DROID_SUPERTRANSPORTER:
				droidCountsInTransporter(psCurr, i);
				break;
			default:
				break;
			}
		}
		for (const DROID *psCurr : apsLimboDroids[i])
		{
			// count the type of units
			switch (psCurr->droidType)
			{
			case DROID_COMMAND:
				numCommandDroids[i] += 1;
				break;
			case DROID_CONSTRUCT:
			case DROID_CYBORG_CONSTRUCT:
				numConstructorDroids[i] += 1;
				break;
			default:
				break;
			}
		}
		// FIXME: These for-loops are code duplicationo
		setLasSatExists(false, i);
		for (const STRUCTURE *psCBuilding : gameWorld.objects.structures[i])
		{
			if (psCBuilding == nullptr || isDead(psCBuilding))
			{
				continue;
			}
			if (psCBuilding->pStructureType && psCBuilding->pStructureType->type == REF_SAT_UPLINK && psCBuilding->status == SS_BUILT)
			{
				setSatUplinkExists(true, i);
			}
			//don't wait for the Las Sat to be built - can't build another if one is partially built
			if (psCBuilding->getWeaponStats(0)->weaponSubClass == WSC_LAS_SAT)
			{
				setLasSatExists(true, i);
			}
		}
		for (const STRUCTURE *psCBuilding : mission.gameWorld.objects.structures[i])
		{
			if (psCBuilding == nullptr || isDead(psCBuilding))
			{
				continue;
			}
			if (psCBuilding->pStructureType && psCBuilding->pStructureType->type == REF_SAT_UPLINK && psCBuilding->status == SS_BUILT)
			{
				setSatUplinkExists(true, i);
			}
			//don't wait for the Las Sat to be built - can't build another if one is partially built
			if (psCBuilding->getWeaponStats(0)->weaponSubClass == WSC_LAS_SAT)
			{
				setLasSatExists(true, i);
			}
		}
		if (synch)
		{
			syncDebug("counts[%d] = {droid: %d, command: %d, constructor: %d, mission: %d, transporter: %d}", i, numDroids[i], numCommandDroids[i], numConstructorDroids[i], numMissionDroids[i], numTransporterDroids[i]);
		}
	}
}

static void gameStateUpdate()
{
	WZ_PROFILE_SCOPE(gameStateUpdate);
	WZ_PERF_SCOPE(T_gameStateUpdate);
	syncDebug("map = \"%s\", pseudorandom 32-bit integer = 0x%08X, allocated = %d %d %d %d %d %d %d %d %d %d, position = %d %d %d %d %d %d %d %d %d %d", game.map, gameRandU32(),
	          NetPlay.players[0].allocated, NetPlay.players[1].allocated, NetPlay.players[2].allocated, NetPlay.players[3].allocated, NetPlay.players[4].allocated, NetPlay.players[5].allocated, NetPlay.players[6].allocated, NetPlay.players[7].allocated, NetPlay.players[8].allocated, NetPlay.players[9].allocated,
	          NetPlay.players[0].position, NetPlay.players[1].position, NetPlay.players[2].position, NetPlay.players[3].position, NetPlay.players[4].position, NetPlay.players[5].position, NetPlay.players[6].position, NetPlay.players[7].position, NetPlay.players[8].position, NetPlay.players[9].position
	         );
	bool overrideHandleClientBlindNames = (game.blindMode >= BLIND_MODE::BLIND_GAME) && (NetPlay.isHost || NETisReplay()) && !ingame.endTime.has_value();
	for (unsigned n = 0; n < MAX_PLAYERS; ++n)
	{
		syncDebug("Player %d = \"%s\"", n, (!overrideHandleClientBlindNames) ? NetPlay.players[n].name : getPlayerGenericName(n));
	}

	// Add version string to desynch logs. Different version strings will not trigger a desynch dump per se, due to the syncDebug{Get, Set}Crc guard.
	auto crc = syncDebugGetCrc();
	syncDebug("My client version = %s", version_getVersionString());
	syncDebugSetCrc(crc);

	// Actually send pending droid orders.
	sendQueuedDroidInfo();

	modguard::run("modspacemap", [&] { modspacemap::tick(); });   // MOD (02.12.): Startregeln der Weltraumkarten
	modguard::run("modlayermap", [&] { modlayermap::ensureWorlds(); });   // MOD: Ebenen - Untergrund-/Orbit-Karte aus der Kartenkennung erzeugen (einmal, auf jedem Rechner gleich)
	modguard::run("modlayer", [&] { modlayer::applyLoadedState(); });  // MOD (17.11.): Ebenen aus dem Spielstand (Felder nachbohren, Objekte in die Karte ihrer Ebene umtragen)

	// The pathfinding overlays are built at the end of every update (below). After a load, an in-process restore
	// or at a level start there are none yet: build them here, from the world as loaded, which is the world the
	// saved run built them from (the layers are sorted just above). Unannounced, since the saved run did not
	// announce a build at this point either.
	fpathActiveBackend().rebuildIfStale(gameWorld.map);

	sendPlayerGameTime();
	NETflush();  // Make sure the game time tick message is really sent over the network.

	// The grid was built at the end of the last update.
	// Rebuild it first if objects were freed or worlds swapped since then (between updates), or if a level just started.
	gridResetIfDirty(gameWorld);

	// Apply the tile coverage changes made between ticks (a range upgrade from a research gift, ...)
	// before anything in this tick reads the coverage.
	// Every client has processed the same messages at this point,
	// unlike right after recvMessage, which runs at frame-dependent times.
	visFlushCoverageChanges();

	// MOD: Stromnetz neu berechnen (hoechstens einmal je Spielsekunde), bevor Sichtbarkeit und Strukturen es lesen
	modguard::run("modlayer", [&] { modlayer::gameTick(); });   // MOD: Ebenen (Schacht-Wechsel)
	modguard::run("modcrates", [&] { modcrates::tick(); });  // MOD: Munitionskisten per Lkw (vor dem Oel-Autopiloten)
	modguard::run("modoil", [&] { modoil::tick(); });     // MOD: Oelkreislauf (Explosionen, Lkw-Autopilot, Pipeline, Kraftwerk-Laufzeit)
	modguard::run("modbldfx", [&] { modbldfx::tick(); });   // MOD (04.12., C2 Variante 2): Aufgaben der bisher funktionslosen Gebaeude
	modguard::run("modwreck", [&] { modwreck::tick(gameWorld); });   // MOD: Wracks (Todesanimation, Qualm, Ablauf)
	modguard::run("modammo", [&] { modammo::tick(gameWorld); });    // MOD: Munition (Nachschub)
	modguard::run("modauto", [&] { modauto::tick(gameWorld); });    // MOD: "Fully autonomous" - Einheiten suchen sich selbst Gegner
	modguard::run("modcover", [&] { modcover::tick(); });            // MOD (17.11.): Schussrichtung - Infanterie in Deckung blickt nach aussen / zum Gegner
	modguard::run("modtankguns", [&] { modtankguns::tick(); });         // MOD (17.11.): Rumpf-MG der Panzer (Sudden Strike)
	modguard::run("modfuel", [&] { modfuel::tick(gameWorld); });    // MOD: Treibstoff (Verbrauch, Tankstelle, Selbstversorgung)
	modguard::run("modcybpower", [&] { modcybpower::tick(gameWorld); });   // MOD (06.12.): Strom der Cyborgs (Laden, Kaesten, Transporter)
	modguard::run("modparts", [&] { modparts::tick(gameWorld); });   // MOD: Teile-Schaden (Turm / Laufwerk)
	modguard::run("modmorale", [&] { modmorale::tick(); });
	modguard::run("modincoming", [&] { modincoming::tick(); });         // MOD: Granate im Anflug - Verteilen und Eingraben
	modguard::run("modrecover", [&] { modrecover::tick(); });          // MOD: Turm-Teile bergen, Werkstatt
	modguard::run("modnestcrew", [&] { modnestcrew::tick(); });         // MOD: leere MG-Stellungen neu besetzen
	modguard::run("modfort", [&] { modfort::tick(); });             // MOD (17.11.): Stellungsnetz (offene Seiten, Oeffnungen nach innen)
	modguard::run("modshield", [&] { modshield::tick(); });           // MOD (18.11.): Schildkuppeln aufladen / Ausfall
	modguard::run("modmobilefactory", [&] { modmobilefactory::update(); });  // MOD (18.11.): fahrende Fabrik (Fatboy) - Fabrik-Kern anlegen / mitfuehren / entfernen
	modguard::run("modairwar", [&] { modairwar::tick(); });           // MOD (18.11. 17:52): Luftkampf zwischen allen Fliegern (Vorbeiflug-Feuer, untaetige Flieger greifen an)
	modguard::run("modgdiart", [&] { modgdiart::tick(); });           // MOD (18.11. 19:09): GDI-Artillerie verankert sich zum Feuern (Juggernaut)
	modguard::run("modairlift", [&] { modairlift::tick(gameWorld); });
	modguard::run("modunitlimit", [&] { modunitlimit::tick(); });   // MOD (04.12., Punkt 22): Einheiten je Spieler
	modguard::run("modcompbody", [&] { modcompbody::tickAvailability(); });   // MOD (04.12.): Verbundrumpfe nach Forschungsstand (auch KI)
	modguard::run("modwasdfire", [&] { modwasdfire::tick(); });   // MOD (03.12., Punkt 24): Waffen im WASD-Modus per Taste   // MOD (03.12.): SupCom-Lufttransport (Abholen, Faehre, Evakuierung)
	modguard::run("modtunnel", [&] { modtunnel::tick(gameWorld); });  // MOD (22.11.): Tunnel wie Nydus-Kanaele (Bohrer graebt, Einheiten reisen durch, Einsturz)
	modguard::run("modbuild", [&] { modbuild::tick(gameWorld); });   // MOD: Befestigungsbau (Mulden zuschaufeln, Bauplan einreihen)
	modguard::run("modpaint", [&] { modpaint::simTick(); });         // MOD (30.11.): Schlachtplan-Auftraege (frueher im Bild-Takt der Oberflaeche)
	modguard::run("modai", [&] { modai::tick(gameWorld); });      // MOD: Computer-Spieler benutzen die Mod-Systeme (Tankstelle, Befestigung, Aussenposten, Orbit)
	modguard::run("modfactech", [&] { modfactech::tick(); });          // MOD (30.11.): Fraktions-Ruempfe zur Startausruestung (Nexus/Kollektiv/NP)
	modguard::run("modoutpost", [&] { modoutpost::tick(gameWorld); }); // MOD: Aussenposten-Teleport (MF)
	modguard::run("modrocket", [&] { modrocket::tick(); });           // MOD (17.11. 20:56): Raketensilo -> Pioniere in den Orbit
	modguard::run("modbridge", [&] { modbridge::tick(); });           // MOD (22.11.): Bruecken (befahrbare Wasserfelder) - vor den Zuegen
	modguard::run("modruin", [&] { modruin::tick(); });   // MOD (22.11. 20:50): Ruinen zerstoerter Gebaeude, schwarzer Rauch
	modguard::run("modroad", [&] { modroad::tick(); });   // MOD (22.11. 20:50): fertige Strassen werden zu Strassenkacheln
	modguard::run("modrail", [&] { modrail::tick(); });             // MOD (21.11.): Zuege (Gleisnetz, Ankuppeln, Absitz-Knopf der Lok) - vor modapc
	modguard::run("modfacing", [&] { modfacing::tick(); });           // MOD (21.11. 20:22): Ausrichten (Ziehen/Taste L), Fahren in der Verfolgerkamera
	modguard::run("modapc", [&] { modapc::tick(); });              // MOD (17.11. 21:01): Halbketten-Schuetzenpanzer (8 Mann)
	modguard::run("modnuke", [&] { modnuke::tick(); });             // MOD (17.11. 21:13): Atomkraftwerk + Uranbergwerk
	modguard::run("modicbm", [&] { modicbm::tick(); });             // MOD (18.11.): Atomraketen-Silo (erste Rakete, Einschlaege)
	modguard::run("modsat", [&] { modsat::tick(); });              // MOD (17.11. 21:34): NASDA-Lasersatelliten (nach modrocket)
	modguard::run("modinvade", [&] { modinvade::tick(gameWorld); });   // MOD: Invade (Bohrfahrzeug uebernimmt Gebaeude)
	modguard::run("modlava", [&] { modlava::tick(gameWorld); });   // MOD: Lavafelder, Solarpaneele, Energiebank
	modguard::run("modgroundfire", [&] { modgroundfire::tick(gameWorld); });   // MOD: Bodenziel-Punkte, die kein Befehl mehr braucht, entfernen
	modguard::run("modradio", [&] { modradio::tick(gameWorld); });   // MOD: Funkgebrabbel am Kommandozentrum / ATC-Turm
	modguard::run("modvoice", [&] { modvoice::tick(gameWorld); });   // MOD: Schlachtrufe im Gefecht
	modguard::run("moddrama", [&] { moddrama::tick(); });            // MOD: dramatische Rufe bei Gefechten
	modguard::run("modsalvage", [&] { modsalvage::tick(); });   // MOD: Analyse erbeuteter Teile
	modguard::run("modgrid", [&] { modgrid::update(); });

	if (!paused && !scriptPaused())
	{
		executeFnAndProcessScriptQueuedRemovals([]() { updateScripts(); });
	}

	// Update abandoned structures
	handleAbandonedStructures();

	// Update the visibility change stuff
	visUpdateLevel();

	// Check which objects are visible.
	executeFnAndProcessScriptQueuedRemovals([]() { processVisibility(); });
	modguard::run("modmines", [&] { modmines::tick(); });   // MOD (17.11.): Minen fuer Gegner verstecken, unter feindlichen Bodeneinheiten ausloesen

	// Update the map.
	mapUpdate(gameWorld);

	// Snapshot each corridor's flow direction before any droid moves, so every
	// droid this tick decides against the same picture. The congestion overlays
	// built at the end of this update read its contest state; a save carries
	// it (with the joint flow), so a loaded game rebuilds the same overlays.
	corridorGateUpdate(gameWorld);

	// update the command droids
	cmdDroidUpdate();

	for (unsigned i = 0; i < MAX_PLAYERS; i++)
	{
		//update the current power available for a player
		updatePlayerPower(i);

		executeFnAndProcessScriptQueuedRemovals([i]() {
			mutating_list_iterate(gameWorld.objects.droids[i], [](DROID* d)
			{
				modlayermap::Scope droidLayerScope(modlayer::layerOf(d));   // MOD: Ebenen - Einheit bewegt sich in der Karte ihrer Ebene
				droidUpdate(d);
				return IterationResult::CONTINUE_ITERATION;
			});
		});
		executeFnAndProcessScriptQueuedRemovals([i]() {
			mutating_list_iterate(mission.gameWorld.objects.droids[i], [](DROID* d)
			{
				missionDroidUpdate(d);
				return IterationResult::CONTINUE_ITERATION;
			});
		});
		// FIXME: These for-loops are code duplication
		executeFnAndProcessScriptQueuedRemovals([i]() {
			mutating_list_iterate(gameWorld.objects.structures[i], [](STRUCTURE* s)
			{
				modlayermap::Scope structLayerScope(modlayer::layerOf(s));   // MOD: Ebenen - Bauwerk arbeitet in der Karte seiner Ebene
				structureUpdate(s, gameWorld);
				return IterationResult::CONTINUE_ITERATION;
			});
		});
		executeFnAndProcessScriptQueuedRemovals([i]() {
			mutating_list_iterate(mission.gameWorld.objects.structures[i], [](STRUCTURE* s)
			{
				structureUpdate(s, mission.gameWorld); // update for mission
				return IterationResult::CONTINUE_ITERATION;
			});
		});
	}
	modguard::run("modfort", [&] { modfort::afterDroidUpdates(); });   // MOD (20.11. 15:57): an einer Sandsackwand festgehaltene Infanterie sucht sofort einen neuen Weg

	missionTimerUpdate();
	missionReinforcementUpdate();

	executeFnAndProcessScriptQueuedRemovals([]() { proj_UpdateAll(); });

	featureUpdateAll();   // (30.11.) only the burning features have anything to update

	// Free dead droid memory.
	executeFnAndProcessScriptQueuedRemovals([]() { objmemUpdate(); });

	// Put all droids/structures/features into the grid, for everything that reads it until the end of the next
	// update (see gridReset). Must follow objmemUpdate directly: the grid may point to the objects it freed.
	gridReset(gameWorld);

	// Bring the tile coverage of the objects that this tick's terrain changes and range upgrades may have changed
	// up to date, so that at the end of every tick it is what a recompute from the current state gives
	// (which is all a loaded game can do).
	visFlushCoverageChanges();

	// (30.11.) Build the pathfinding overlays from the world as this update leaves it. Every route asked for until
	// the end of the next update - the orders arriving between the updates, the queued orders, scripts, AI and mod
	// systems at the start of the next one and its droid updates - searches against them. They used to be built in
	// the middle of the update, so everything before that point searched against overlays of a world a loaded game
	// never sees (the fork test gamestate_bonecrusher routed differently right after a load); this world is the one
	// a save holds, so a loaded game rebuilds exactly these.
	fpathActiveBackend().updateTick(gameWorld.map);

	// accumulate occasional stats / snapshots
	if (!paused && !scriptPaused())
	{
		GameStoryLogger::instance().logGameFrame();
		movementBenchUpdate();
		pathBenchUpdate();
		corridorDumpUpdate();
	}

	// Must end update, since we may or may not have ticked, and some message queue processing code may vary depending on whether it's in an update.
	gameTimeUpdateEnd();

	// Must be at the end of gameStateUpdate, since countUpdate is also called randomly (unsynchronised) between gameStateUpdate calls, but should have no effect if we already called it, and recvMessage requires consistent counts on all clients.
	countUpdate(true);

	// Optional GameState reconstruct-fidelity test (no-op unless --gamestate-roundtrip was set).
	gamestate::gamestateMaybeRunRoundTripTest();
}

/// Record the object census and write this tick's counter line. Runs after gameStateUpdate() has
/// returned so that T_gameStateUpdate is on the line for the tick it measured.
static void gameStatePerfEndOfTick()
{
	if (!perf::g_enabled)
	{
		return;
	}
#if defined(WZ_PERF_COUNTERS)
	size_t numDroidsAlive = 0, numStructuresAlive = 0;
	for (unsigned i = 0; i < MAX_PLAYERS; ++i)
	{
		numDroidsAlive += gameWorld.objects.droids[i].size();
		numStructuresAlive += gameWorld.objects.structures[i].size();
	}
	WZ_PERF_COUNT(C_droidsAlive, numDroidsAlive);
	WZ_PERF_COUNT(C_structuresAlive, numStructuresAlive);
	WZ_PERF_COUNT(C_projectilesAlive, proj_Count());
#endif
	perf::endOfTick(gameTime);
}

size_t getMaxFastForwardTicks()
{
	return maxFastForwardTicks;
}

void setMaxFastForwardTicks(optional<size_t> value, bool fixedToNormalTickRate)
{
	maxFastForwardTicks = value.value_or(WZ_DEFAULT_MAX_FASTFORWARD_TICKS);
	fastForwardTicksFixedToNormalTickRate = fixedToNormalTickRate;
}

static int renderBudget = 0;  // Scaled time spent rendering minus scaled time spent updating.
const Rational renderFraction(2, 5);  // Minimum fraction of time spent rendering.
const Rational updateFraction = Rational(1) - renderFraction;

#if defined(__EMSCRIPTEN__)
unsigned lastRenderDelta = 0;
void wz_emscripten_did_finish_render(unsigned int browserRenderDelta)
{
	if (GetGameMode() != GS_NORMAL)
	{
		return;
	}
	renderBudget += (lastRenderDelta + browserRenderDelta) * updateFraction.n;
	renderBudget = std::min(renderBudget, (renderFraction * 500).floor());
	lastRenderDelta = 0;
}
#endif

/* The main game loop */
GAMECODE gameLoop()
{
	WZ_PROFILE_SCOPE(gameLoop);
	static uint32_t lastFlushTime = 0;

	static size_t numForcedUpdatesLastCall = 0;
	static bool previousUpdateWasRender = false;

	size_t numRegularUpdatesTicks = 0;
	size_t numFastForwardTicks = 0;
	const uint32_t loopStartTicks = wzGetTicks();
	constexpr uint32_t SEEK_FASTFORWARD_MS_PER_FRAME = 100;
	gameTimeUpdateBegin();
	while (true)
	{
		// MOD: Ebenen - Nachrichten und Spielschritt laufen immer mit der Oberflaechenkarte (Anzeige-Ebene ist nur fuers Zeichnen/Eingaben)
		modlayermap::Scope simLayerScope(modlayer::SURFACE);

		// Receive NET_BLAH messages.
		// Receive GAME_BLAH messages, and if it's time, process exactly as many GAME_BLAH messages as required to be able to tick the gameTime.
		executeFnAndProcessScriptQueuedRemovals([]() { recvMessage(); });
		// Saves and snapshots requested while the messages for the next tick were still to arrive (networked games)
		runPendingGameStateCaptures();
		gamestate::harness::afterMessages();  // (the harness save point)
		// (Both do nothing unless started)
		gamestate::replaySeekAtCapturePoint();
		gamestate::snapshotRingAtCapturePoint();

		bool selectedPlayerIsSpectator = bMultiPlayer && NetPlay.players[selectedPlayer].isSpectator;
		bool multiplayerHostDisconnected = bMultiPlayer && !NetPlay.isHostAlive && NetPlay.bComms && !NetPlay.isHost; // do not fast-forward after the host has disconnected
		bool canFastForwardGameTime =
			selectedPlayerIsSpectator			// current player must be a spectator
			&& !NetPlay.isHost					// AND NOT THE HOST (!)
			&& !multiplayerHostDisconnected		// and the multiplayer host must not be disconnected ("host quit")
			&& numFastForwardTicks < maxFastForwardTicks // and the number of forced updates this call of gameLoop must not exceed the max allowed
			&& checkPlayerGameTime(NET_ALL_PLAYERS);	// and there must be a new game tick available to process from all players

		bool forceTryGameTickUpdate = canFastForwardGameTime && ((!fastForwardTicksFixedToNormalTickRate && numForcedUpdatesLastCall > 0) || numRegularUpdatesTicks > 0) && NETgameIsBehindPlayersByAtLeast(4);
		// A replay seek fast-forwards to its target as fast as the ticks run, rendering a frame every so often
		if (gamestate::replaySeekFastForwarding() && wzGetTicks() - loopStartTicks < SEEK_FASTFORWARD_MS_PER_FRAME && checkPlayerGameTime(NET_ALL_PLAYERS))
		{
			forceTryGameTickUpdate = true;
		}

		// No game state update once a level change or a savegame load has been requested
		// (in a tick, by a script's loadLevel()): renderLoop() hands over to it in the next frames,
		// which block for a while, and the ticks run until then would depend on how long those frames take.
		// (The world would also go on without its scripts.)
		// Game time stops at the tick that made the request, and the next level starts from that tick.
		// Nor after an in-process restore failed halfway (gamestate_snapshot.h): the world isn't consistent.
		const bool mayTick = !levelChangePending() && !gameStateRestoreFailed();

		// Update gameTime and graphicsTime, and corresponding deltas. Note that gameTime and graphicsTime pause, if we aren't getting our GAME_GAME_TIME messages.
		auto timeUpdateResult = gameTimeUpdate(mayTick && (renderBudget > 0 || previousUpdateWasRender), mayTick && forceTryGameTickUpdate);

		if (timeUpdateResult == GameTimeUpdateResult::GAME_TIME_UPDATED_FORCED)
		{
			numFastForwardTicks++;
			// FUTURE TODO: Could trigger the display of a UI icon here (if (numFastForwardTicks == maxFastForwardTicks)?) to indicate that the game is fast-forwarding substantially
		}
		else if (timeUpdateResult == GameTimeUpdateResult::GAME_TIME_UPDATED)
		{
			numRegularUpdatesTicks++;
		}

		if (deltaGameTime == 0)
		{
			break;  // Not doing a game state update.
		}
		gameStateCaptureOnTick();

		ASSERT(!paused && !gameUpdatePaused(), "Nonsensical pause values.");

		unsigned before = wzGetTicks();
		syncDebug("Begin game state update, gameTime = %d", gameTime);
		camtrace::tickBegin();
		gameStateUpdate();
		camtrace::tickEnd();
		gameStatePerfEndOfTick();
		syncDebug("End game state update, gameTime = %d", gameTime);
		// No-op unless a --gamestate-* harness option was set.
		// Between two ticks, so a save sees what a menu save sees.
		gamestate::harness::tick();
		unsigned after = wzGetTicks();

		renderBudget -= (after - before) * renderFraction.n;
		renderBudget = std::max(renderBudget, (-updateFraction * 500).floor());
		previousUpdateWasRender = false;

		ASSERT(deltaGraphicsTime == 0, "Shouldn't update graphics and game state at once.");
	}
	numForcedUpdatesLastCall = numFastForwardTicks;

	if (realTime - lastFlushTime >= 400u)
	{
		lastFlushTime = realTime;
		NETflush();  // Make sure that we aren't waiting too long to send data.
	}

	frameTimePredictLate();

	unsigned before, after;
	GAMECODE renderReturn;
	executeFnAndProcessScriptQueuedRemovals([&before, &after, &renderReturn]()
	{
		before = wzGetTicks();
		renderReturn = renderLoop();
		camtrace::markStage(camtrace::Stage::RenderEnd);
		pie_ScreenFrameRenderEnd(); // must happen here for proper renderBudget calculation
		camtrace::markPresentEnd();
		after = wzGetTicks();
	});


#if defined(__EMSCRIPTEN__)
	lastRenderDelta = (after - before);
#else
	renderBudget += (after - before) * updateFraction.n;
	renderBudget = std::min(renderBudget, (renderFraction * 500).floor());
#endif
	previousUpdateWasRender = true;

	if (headlessGameMode() && autogame_enabled())
	{
		// Output occasional stats to stdout
		stdOutGameSummary();
	}

	return renderReturn;
}

/* The video playback loop */
void videoLoop()
{
	bool videoFinished;

	ASSERT(videoMode == 1, "videoMode out of sync");

	// display a frame of the FMV
	videoFinished = !seq_UpdateFullScreenVideo();

	if (!videoTimeSkipState.canSkip &&
		(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - videoTimeSkipState.begin) > sequenceMinSkipTime))
	{
		videoTimeSkipState.canSkip = true;
	}

	// should we stop playing?
	if (videoFinished || (videoTimeSkipState.canSkip && (keyPressed(KEY_ESC) || mouseReleased(MOUSE_LMB))))
	{
		seq_StopFullScreenVideo();

		//set the next video off - if any
		if (seq_AnySeqLeft())
		{
			resetVideoSkipStates();
			seq_StartNextFullScreenVideo();
		}
		else
		{
			// remove the intelligence screen if necessary
			if (messageIsImmediate())
			{
				intResetScreen(true);
				setMessageImmediate(false);
			}
			if (!bMultiPlayer && getScriptWinLoseVideo())
			{
				displayGameOver(getScriptWinLoseVideo() == PLAY_WIN, false);
			}
			executeFnAndProcessScriptQueuedRemovals([]() { triggerEvent(TRIGGER_VIDEO_QUIT); });
		}

		// Only resume the music once the video quit handlers have run
		// (Scripts may chain the next video via eventVideoDone, and resuming in-between could let the music
		// briefly interrupt - and potentially cause audio glitches / clicks.)
		if (videoMode == 0)
		{
			cdAudio_Resume();
		}
	}
}


void loop_SetVideoPlaybackMode()
{
	backdropWasActiveBeforeVideo = screen_GetBackDrop();
	videoMode += 1;
	paused = true;
	video = true;
	resetVideoSkipStates();
	gameTimeStop();
	pie_SetFogStatus(false);
	audio_StopAll();
	wzShowMouse(false);
	screen_StopBackDrop();
}


void loop_ClearVideoPlaybackMode()
{
	videoMode -= 1;
	paused = false;
	video = false;
	resetVideoSkipStates();
	gameTimeStart();
	pie_SetFogStatus(true);
	// NOTE: The music is resumed by videoLoop(), once it's known that no other video follows
	wzShowMouse(!isGamepadActiveInput());
	ASSERT(videoMode == 0, "loop_ClearVideoPlaybackMode: out of sync.");
	if (backdropWasActiveBeforeVideo)
	{
		screen_RestartBackDrop();
		backdropWasActiveBeforeVideo = false;
	}
}


SDWORD loop_GetVideoMode()
{
	return videoMode;
}

bool loop_GetVideoStatus()
{
	return video;
}

bool gamePaused()
{
	return paused;
}

void setGamePauseStatus(bool val)
{
	paused = val;
}

bool gameUpdatePaused()
{
	return pauseState.gameUpdatePause;
}
bool audioPaused()
{
	return pauseState.audioPause;
}
bool scriptPaused()
{
	return pauseState.scriptPause;
}
bool scrollPaused()
{
	return pauseState.scrollPause;
}
bool consolePaused()
{
	return pauseState.consolePause;
}

void setGameUpdatePause(bool state)
{
	pauseState.gameUpdatePause = state;
}
void setAudioPause(bool state)
{
	pauseState.audioPause = state;
}
void setScriptPause(bool state)
{
	pauseState.scriptPause = state;
}
void setScrollPause(bool state)
{
	pauseState.scrollPause = state;
}
void setConsolePause(bool state)
{
	pauseState.consolePause = state;
}

//set all the pause states to the state value
void setAllPauseStates(bool state)
{
	setGameUpdatePause(state);
	setAudioPause(state);
	setScriptPause(state);
	setScrollPause(state);
	setConsolePause(state);
}

UDWORD	getNumDroids(UDWORD player)
{
	return numDroids[player];
}

UDWORD	getNumTransporterDroids(UDWORD player)
{
	return numTransporterDroids[player];
}

UDWORD	getNumMissionDroids(UDWORD player)
{
	return numMissionDroids[player];
}

UDWORD	getNumCommandDroids(UDWORD player)
{
	return numCommandDroids[player];
}

UDWORD	getNumConstructorDroids(UDWORD player)
{
	return numConstructorDroids[player];
}

// increase the droid counts - used by update factory to keep the counts in sync
void adjustDroidCount(DROID *droid, int delta) {
	int player = droid->player;
	syncDebug("numDroids[%d]:%d=%d→%d", player, droid->droidType, numDroids[player], numDroids[player] + delta);
	numDroids[player] += delta;
	switch (droid->droidType)
	{
	case DROID_COMMAND:
		numCommandDroids[player] += delta;
		break;
	case DROID_CONSTRUCT:
	case DROID_CYBORG_CONSTRUCT:
		numConstructorDroids[player] += delta;
		break;
	default:
		break;
	}
}

// Increase counts of droids in a transporter
void droidCountsInTransporter(DROID *droid, int player)
{
	if (!droid->isTransporter() || droid->psGroup == nullptr)
	{
		return;
	}

	numTransporterDroids[player] += droid->psGroup->refCount - 1;

	// and count the units inside it...
	for (DROID* psDroid : droid->psGroup->psList)
	{
		if (psDroid == droid)
		{
			break;
		}
		if (psDroid->droidType == DROID_CYBORG_CONSTRUCT || psDroid->droidType == DROID_CONSTRUCT)
		{
			numConstructorDroids[player] += 1;
		}
		if (psDroid->droidType == DROID_COMMAND)
		{
			numCommandDroids[player] += 1;
		}
	}
}
