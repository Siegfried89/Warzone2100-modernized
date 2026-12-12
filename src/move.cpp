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
 * Move.c
 *
 * Routines for moving units about the map
 *
 */
#include "lib/framework/frame.h"

#include "lib/framework/trig.h"
#include "lib/framework/math_ext.h"
#include "lib/gamelib/gtime.h"
#include "lib/sound/audio.h"
#include "lib/sound/audio_id.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "console.h"

#include "modarty.h"
#include <unordered_map>
#include "modfort.h"
#include "modduel.h"
#include "modlayer.h"
#include "modgdiart.h"
#include "modicbm.h"
#include "modrecover.h"
#include "modsalvage.h"
#include "modburrow.h"
#include "modpilot.h"   // MOD (11.12.): eigene Flughoehe
#include "modparts.h"
#include "modrail.h"   // MOD (21.11.): Zuege
#include "modfuel.h"
#include "modcybpower.h"
#include "modoil.h"   // MOD
#include "modtankguns.h"   // MOD
#include "modinertia.h"
#include "modfacing.h"   // MOD (27.11.): Tastensteuerung hat Vorrang
#include "modmines.h"      // MOD: Minenraeumer    // MOD (17.11. 19:45): Anlassen + Traegheit
#include "move.h"
#include "modextparts.h"
#include "modterrain.h"
#include "modbridge.h"

#include "objects.h"
#include "visibility.h"
#include "map.h"
#include "fpath.h"
#include "pathfinding_backend.h"
#include "corridor_gate.h"
#include "loop.h"
#include "geometry.h"
#include "action.h"
#include "formationdef.h"
#include "formation.h"
#include "order.h"
#include "astar.h"
#include "mapgrid.h"
#include "display.h"	// needed for widgetsOn flag.
#include "effects.h"
#include "power.h"
#include "scores.h"
#include "multiplay.h"
#include "multigifts.h"
#include "random.h"
#include "mission.h"
#include "campaigninfo.h"
#include "qtscript.h"
#include "steering/steering.h"
#include "steering/collision_avoidance_behavior.h"
#include "combat.h"
#include "movebench.h"
#include "perfcounters.h"
#include "transporter.h"   // MOD (19.11.): frei steuerbare Transporter

/* max and min vtol heights above terrain */
#define	VTOL_HEIGHT_MIN				250
#define	VTOL_HEIGHT_LEVEL			300
#define	VTOL_HEIGHT_MAX				350

// Maximum size of an object for collision
#define OBJ_MAXRADIUS	(DIST_TILE * 4)

// how long a shuffle can propagate before they all stop
#define MOVE_SHUFFLETIME	10000

// Length of time a droid has to be stationery to be considered blocked
#define BLOCK_TIME		6000
#define SHUFFLE_BLOCK_TIME	2000
// How long a droid has to be stationary before stopping trying to move
#define BLOCK_PAUSETIME	1500
#define BLOCK_PAUSERELEASE 500
// How far a droid has to move before it is no longer 'stationary'
#define BLOCK_DIST		64
// How long a droid moving to work may make no progress, with no bump clock running, before it is given one
#define STILL_BUMP_TIME	5000
// Progress smaller than this over that time counts as none
#define STILL_DIST		32
// How far a droid has to rotate before it is no longer 'stationary'
#define BLOCK_DIR		90

// How far out from an obstruction to start avoiding it
#define AVOID_DIST		(DIST_TILE*2)

// Speed to approach a final way point, if possible.
#define MIN_END_SPEED		60

// distance from final way point to start slowing
#define END_SPEED_RANGE		(3 * DIST_TILE)

// how long to pause after firing a FOM_NO weapon
#define FOM_MOVEPAUSE		1500

// distance to consider droids for a shuffle
#define SHUFFLE_DIST		(3*DIST_TILE/2)
// how far to move for a shuffle
#define SHUFFLE_MOVE		(2*DIST_TILE/2)

/// Extra precision added to movement calculations.
#define EXTRA_BITS                              8
#define EXTRA_PRECISION                         (1 << EXTRA_BITS)

static std::vector<bool> playerFormationSpeedLimiting = std::vector<bool>(MAX_PLAYERS, true);   // MOD (06.12.): Verband faehrt im Tempo des Langsamsten - Voreinstellung an

static steering::SteeringManager& moveSteeringManager()
{
	using namespace steering;
	static SteeringManager instance = [] {
		SteeringManager inst;
		inst.addBehavior(std::make_unique<CollisionAvoidanceBehavior>());
		return inst;
	}();
	return instance;
}

// MOD (21.11.): Ausweich-Versuche je Einheit (siehe modTryDetour)
struct ModDetour { UDWORD last = 0; int count = 0; };
static std::unordered_map<uint32_t, ModDetour> s_modDetour;
static void modMoveClearGaitAccel();

void moveInit()
{
	s_modDetour.clear();   // MOD (21.11.)
	modMoveClearGaitAccel();   // MOD (30.11.): Anlauf der Laeufer nicht aus dem vorigen Spiel mitnehmen
	// Initialize formation speed limiting to off for all players
	playerFormationSpeedLimiting.resize(MAX_PLAYERS);
	for (size_t i = 0; i < playerFormationSpeedLimiting.size(); ++i)
	{
		playerFormationSpeedLimiting[i] = true;   // MOD (06.12.): Voreinstellung an (Verband bleibt zusammen)
	}
}

bool moveSetFormationSpeedLimiting(uint32_t player, bool enabled)
{
	ASSERT_OR_RETURN(false, player < MAX_PLAYERS, "Invalid player: %u", player);
	if (myResponsibility(player))
	{
		// always send a net message! (must be synchronized!)
		ASSERT_OR_RETURN(false, player < static_cast<uint32_t>(std::numeric_limits<uint8_t>::max()), "player exceeds expected bounds?");
		auto currentPlayer = static_cast<uint8_t>(player);
		uint8_t optType = SYNC_OPT_FORMATION_SPEED_LIMITING;
		uint8_t value = (enabled) ? 1 : 0;
		auto w = NETbeginEncode(NETgameQueue(currentPlayer), GAME_SYNC_OPT_CHANGE);
		NETuint8_t(w, currentPlayer);		// player
		NETuint8_t(w, optType);
		NETuint8_t(w, value);				// formation speed limiting value
		return NETend(w);
	}
	else
	{
		return false;
	}
}

bool moveToggleFormationSpeedLimiting(uint32_t player, bool *pBoolResultingValue)
{
	ASSERT_OR_RETURN(false, player < MAX_PLAYERS, "Invalid player: %u", player);
	ASSERT_OR_RETURN(false, myResponsibility(player), "Cannot change for player: %u", player);
	bool newValue = !moveFormationSpeedLimitingOn(player);
	if (moveSetFormationSpeedLimiting(player, newValue))
	{
		if (pBoolResultingValue)
		{
			*pBoolResultingValue = newValue;
		}
		return true;
	}
	return false;
}

bool moveFormationSpeedLimitingOn(uint32_t player)
{
	return playerFormationSpeedLimiting[player];
}

void moveRestoreFormationSpeedLimiting(uint32_t player, bool enabled)
{
	ASSERT_OR_RETURN(, player < MAX_PLAYERS, "Invalid player: %u", player);
	// Restore the synchronised value verbatim - no net message (every client restores from the snapshot).
	playerFormationSpeedLimiting[player] = enabled;
}

bool recvSyncOptChange(NETQUEUE queue)
{
	uint8_t player;
	uint8_t optType;
	uint8_t	value;

	auto r = NETbeginDecode(queue, GAME_SYNC_OPT_CHANGE);
	NETuint8_t(r, player); // the player
	NETuint8_t(r, optType);
	NETuint8_t(r, value);
	if (!NETend(r))
	{
		if (recordInvalidMessage(queue.index, GAME_SYNC_OPT_CHANGE))
		{
			debug(LOG_INFO, "Ignoring truncated GAME_SYNC_OPT_CHANGE from %d - further invalid ones will not be logged", (int)queue.index);
		}
		return false;
	}

	if (!canGiveOrdersFor(queue.index, player))
	{
		debug(LOG_WARNING, "Sync opt change (by %d) for wrong player (%d).", queue.index, player);
		syncDebug("Wrong player.");
		return false;
	}

	ASSERT_OR_RETURN(false, player < MAX_PLAYERS, "Invalid player: %u", player);

	switch (optType)
	{
		case SYNC_OPT_FORMATION_SPEED_LIMITING:
			debug(LOG_WZ, "Received formation speed limiting change for player: %d, from: %d", player, queue.index);
			playerFormationSpeedLimiting[player] = (value != 0);
			break;
		default:
			debug(LOG_WARNING, "Sync opt change for player: %d, invalid sync opt type: %d", player, optType);
			syncDebug("Invalid sync opt type: %d", optType);
			return false;
	}

	return true;
}


/* Function prototypes */
static void	moveUpdatePersonModel(DROID *psDroid, SDWORD speed, uint16_t direction);

const char *moveDescription(MOVE_STATUS status)
{
	switch (status)
	{
	case MOVEINACTIVE : return "Inactive";
	case MOVENAVIGATE : return "Navigate";
	case MOVETURN : return "Turn";
	case MOVEPAUSE : return "Pause";
	case MOVEPOINTTOPOINT : return "P2P";
	case MOVETURNTOTARGET : return "Turn2target";
	case MOVEHOVER : return "Hover";
	case MOVEWAITROUTE : return "Waitroute";
	case MOVESHUFFLE : return "Shuffle";
	}
	return "Error";	// satisfy compiler
}

/** Set a target location in world coordinates for a droid to move to
 *  @return true if the routing was successful, if false then the calling code
 *          should not try to route here again for a while
 *  @todo Document what "should not try to route here again for a while" means.
 */
static bool moveDroidToBase(DROID *psDroid, UDWORD x, UDWORD y, bool bFormation, FPATH_MOVETYPE moveType)
{
	FPATH_RETVAL		retVal = FPR_OK;

	CHECK_DROID(psDroid);

	// MOD (Wunsch 27.11. "WASD Kontrolle ... zu 100% vom Spieler steuern. Sie haelt nicht mehr ab und zu an"): die per Tasten gefahrene
	// Einheit bewegt nur die Tastensteuerung (modfacing) - Angriffs-, Wach- und Mod-Logik duerfen sie nicht umlenken
	if (modfacing::blocksMove(psDroid))
	{
		return false;
	}

	if (modrail::isTrain(psDroid))
	{
		// MOD (21.11.): Zuege fahren nur auf Schienen - Weg im Gleisnetz (modrail)
		return modrail::routeTrain(psDroid, static_cast<int>(x), static_cast<int>(y));
	}

	if (modparts::immobile(psDroid))
	{
		// MOD: Laufwerk zerstoert - das Fahrzeug bleibt stehen
		psDroid->sMove.Status = MOVEINACTIVE;
		return false;
	}

	// in multiPlayer make Transporter move like the vtols
	if (psDroid->isTransporter() && game.maxPlayers == 0)
	{
		fpathSetDirectRoute(psDroid, x, y);
		psDroid->sMove.Status = MOVENAVIGATE;
		psDroid->sMove.pathIndex = 0;
		return true;
	}
	// NOTE: While Vtols can fly, then can't go through things, like the transporter.
	else if ((game.maxPlayers > 0 && psDroid->isTransporter()))
	{
		fpathSetDirectRoute(psDroid, x, y);
		retVal = FPR_OK;
	}
	else
	{
		retVal = fpathDroidRoute(psDroid, gameWorld.map, x, y, moveType);
	}

	if (retVal == FPR_OK)
	{
		// bit of a hack this - john
		// if astar doesn't have a complete route, it returns a route to the nearest clear tile.
		// the location of the clear tile is in DestinationX,DestinationY.
		// reset x,y to this position so the formation gets set up correctly
		x = psDroid->sMove.destination.x;
		y = psDroid->sMove.destination.y;

		objTrace(psDroid->id, "unit %d: path ok - base Speed %u, speed %d, target(%u|%d, %u|%d)",
		         (int)psDroid->id, psDroid->baseSpeed, psDroid->sMove.speed, x, map_coord(x), y, map_coord(y));

		psDroid->sMove.Status = MOVENAVIGATE;
		psDroid->sMove.pathIndex = 0;

		// leave any old formation
		if (psDroid->sMove.psFormation)
		{
			formationLeave(psDroid->sMove.psFormation, psDroid);
			psDroid->sMove.psFormation = nullptr;
		}

		if (bFormation)
		{
			// MOD (Wunsch 06.12. "Formationen viel besser"): Verbandsbefehl (orderSelectedLoc) - jede Einheit hat ihren eigenen Zielplatz,
			// die Formation haengt am gemeinsamen Anker (Klickpunkt) und traegt die Front-Richtung des Befehls
			const bool modGroup = psDroid->action == DACTION_MOVE && (psDroid->order.type == DORDER_MOVE || psDroid->order.type == DORDER_SCOUT)
			                      && psDroid->order.pos2 != Vector2i(0, 0);
			const Vector2i modKey = modGroup ? psDroid->order.pos2 : Vector2i(static_cast<int>(x), static_cast<int>(y));
			// join a formation if it exists at the destination
			FORMATION* psFormation = formationFind(psDroid->player, modKey.x, modKey.y);
			SDWORD	fmx1, fmy1, fmx2, fmy2;

			if (psFormation)
			{
				psDroid->sMove.psFormation = psFormation;
				formationJoin(psFormation, psDroid);
			}
			else if (modGroup)
			{
				if (formationNew(&psDroid->sMove.psFormation, psDroid->player, FT_LINE, modKey.x, modKey.y, psDroid->order.direction))
				{
					formationJoin(psDroid->sMove.psFormation, psDroid);
				}
			}
			else
			{
				ASSERT_OR_RETURN(false, psDroid->sMove.asPath.size() > 0, "Invalid point count for path of %s", droidGetName(psDroid));
				// align the formation with the last path of the route
				fmx2 = psDroid->sMove.asPath.back().x;
				fmy2 = psDroid->sMove.asPath.back().y;
				if (psDroid->sMove.asPath.size() == 1)
				{
					fmx1 = (SDWORD)psDroid->pos.x;
					fmy1 = (SDWORD)psDroid->pos.y;
				}
				else
				{
					ASSERT_OR_RETURN(false, psDroid->sMove.asPath.size() > 1, "Invalid point count for path of %s", droidGetName(psDroid));
					fmx1 = psDroid->sMove.asPath[psDroid->sMove.asPath.size() -2].x;
					fmy1 = psDroid->sMove.asPath[psDroid->sMove.asPath.size() -2].y;
				}

				// no formation so create a new one
				if (formationNew(&psDroid->sMove.psFormation, psDroid->player, FT_LINE, (SDWORD)x,(SDWORD)y,
						 calcDirection(fmx1,fmy1, fmx2,fmy2)))
				{
					formationJoin(psDroid->sMove.psFormation, psDroid);
				}
			}
		}
	}
	else if (retVal == FPR_WAIT)
	{
		// the route will be calculated by the path-finding thread
		psDroid->sMove.Status = MOVEWAITROUTE;
		psDroid->sMove.destination.x = x;
		psDroid->sMove.destination.y = y;
	}
	else // if (retVal == FPR_FAILED)
	{
		objTrace(psDroid->id, "Path to (%d, %d) failed for droid %d", (int)x, (int)y, (int)psDroid->id);
		psDroid->sMove.Status = MOVEINACTIVE;
		actionDroid(psDroid, DACTION_SULK);
		return (false);
	}

	CHECK_DROID(psDroid);
	return true;
}

/** Move a droid to a location, joining a formation
 *  @see moveDroidToBase() for the parameter and return value specification
 */
bool moveDroidTo(DROID *psDroid, UDWORD x, UDWORD y, FPATH_MOVETYPE moveType)
{
	return moveDroidToBase(psDroid, x, y, true, moveType);
}

/** Move a droid to a location, not joining a formation
 *  @see moveDroidToBase() for the parameter and return value specification
 */
bool moveDroidToNoFormation(DROID *psDroid, UDWORD x, UDWORD y, FPATH_MOVETYPE moveType)
{
	ASSERT_OR_RETURN(false, x > 0 && y > 0, "Bad movement position");
	return moveDroidToBase(psDroid, x, y, false, moveType);
}


/** Move a droid directly to a location.
 *  @note This is (or should be) used for VTOLs only.
 */
void moveDroidToDirect(DROID *psDroid, UDWORD x, UDWORD y)
{
	ASSERT_OR_RETURN(, psDroid != nullptr && psDroid->isVtol(), "Only valid for a VTOL unit");

	fpathSetDirectRoute(psDroid, x, y);
	psDroid->sMove.Status = MOVENAVIGATE;
	psDroid->sMove.pathIndex = 0;

	// leave any old formation
	if (psDroid->sMove.psFormation)
	{
		formationLeave(psDroid->sMove.psFormation, psDroid);
		psDroid->sMove.psFormation = nullptr;
	}
}


/** Turn a droid towards a given location.
 */
void moveTurnDroid(DROID *psDroid, UDWORD x, UDWORD y)
{
	if (modfacing::blocksMove(psDroid)) { return; }   // MOD (27.11.): gefahrene Einheit dreht nur auf Tastendruck
	uint16_t moveDir = calcDirection(psDroid->pos.x, psDroid->pos.y, x, y);

	if (psDroid->rot.direction != moveDir)
	{
		psDroid->sMove.target.x = x;
		psDroid->sMove.target.y = y;
		psDroid->sMove.Status = MOVETURNTOTARGET;
	}
}

// MOD (17.11.): Wegschieben abgeschaltet (siehe Aufruf in moveCalcDroidCollision); als Funktion, damit kein Compiler "konstante Bedingung" meldet
// (Nutzer 26.11. 23:17: bleibt drin - wenn die Wegfindung versagt, kann es fuer Infanterie in engen Schuetzengraeben und fuer leichte
// Fahrzeuge noetig werden. Idee fuer spaeter: schwerere Fahrzeuge schieben leichtere, nicht umgekehrt; Scav-Einheiten dabei nicht anfassen.)
static bool modAllowShuffle()
{
	static volatile bool s_allow = false;
	return s_allow;
}

// Tell a droid to move out the way for a shuffle
static void moveShuffleDroid(DROID *psDroid, Vector2i s)
{
	SDWORD  mx, my;
	bool	frontClear = true, leftClear = true, rightClear = true;
	SDWORD	lvx, lvy, rvx, rvy, svx, svy;
	SDWORD	shuffleMove;

	ASSERT_OR_RETURN(, psDroid != nullptr, "Bad droid pointer");
	CHECK_DROID(psDroid);

	uint16_t shuffleDir = iAtan2(s);
	int32_t shuffleMag = iHypot(s);

	if (shuffleMag == 0)
	{
		return;
	}

	shuffleMove = SHUFFLE_MOVE;

	// calculate the possible movement vectors
	svx = s.x * shuffleMove / shuffleMag;  // Straight in the direction of s.
	svy = s.y * shuffleMove / shuffleMag;

	// iAtan2 maps the vector (sin a, cos a) to the angle a, so left lies at shuffleDir - 90°, and a
	// neighbor on that side reads as angleDelta(shuffleDir - droidDir) = +90°.
	lvx = -svy;  // shuffleDir - 90°
	lvy = svx;

	rvx = svy;   // shuffleDir + 90°
	rvy = -svx;

	const auto droidPropType = modlayer::effectivePropulsion(psDroid, psDroid->getPropulsionStats()->propulsionType);   // MOD: Ebenen
	// check for blocking tiles
	if (fpathBlockingTile(gameWorld.map, map_coord((SDWORD)psDroid->pos.x + lvx),
	                      map_coord((SDWORD)psDroid->pos.y + lvy), droidPropType))
	{
		leftClear = false;
	}
	if (fpathBlockingTile(gameWorld.map, map_coord((SDWORD)psDroid->pos.x + rvx),
	                      map_coord((SDWORD)psDroid->pos.y + rvy), droidPropType))
	{
		rightClear = false;
	}
	if (fpathBlockingTile(gameWorld.map, map_coord((SDWORD)psDroid->pos.x + svx),
	                      map_coord((SDWORD)psDroid->pos.y + svy), droidPropType))
	{
		frontClear = false;
	}

	// find any droids that could block the shuffle
	for (BASE_OBJECT *gridObj : gridStartIterate(psDroid->pos.x, psDroid->pos.y, SHUFFLE_DIST))
	{
		DROID *psCurr = castDroid(gridObj);
		if (psCurr == nullptr || psCurr->died || psCurr == psDroid || !modlayer::canInteract(psDroid, psCurr))
		{
			continue;
		}

		uint16_t droidDir = iAtan2((psCurr->pos - psDroid->pos).xy());
		int diff = angleDelta(shuffleDir - droidDir);
		if (diff > DEG(45) && diff < DEG(135))
		{
			leftClear = false;
		}
		else if (diff > -DEG(135) && diff < -DEG(45))
		{
			rightClear = false;
		}
	}

	// calculate a target
	if (leftClear)
	{
		mx = lvx;
		my = lvy;
	}
	else if (rightClear)
	{
		mx = rvx;
		my = rvy;
	}
	else if (frontClear)
	{
		mx = svx;
		my = svy;
	}
	else
	{
		// nowhere to shuffle to, quit
		if (g_moveMetrics)
		{
			g_moveMetrics->shufflesNowhere++;
		}
		return;
	}

	// check the location for vtols
	Vector2i tar = psDroid->pos.xy() + Vector2i(mx, my);
	if (psDroid->isVtol())
	{
		actionVTOLLandingPos(psDroid, &tar);
	}


	// set up the move state
	if (psDroid->sMove.Status != MOVESHUFFLE)
	{
		psDroid->sMove.shuffleStart = gameTime;
		if (g_moveMetrics)
		{
			g_moveMetrics->shuffles++;
		}
	}
	psDroid->sMove.Status = MOVESHUFFLE;
	psDroid->sMove.src = psDroid->pos.xy();
	psDroid->sMove.target = tar;
	psDroid->sMove.clearRoute();

	if (psDroid->sMove.psFormation != nullptr)
	{
		formationLeave(psDroid->sMove.psFormation, psDroid);
		psDroid->sMove.psFormation = nullptr;
	}

	CHECK_DROID(psDroid);
}


/** Stop a droid from moving.
 */
void moveStopDroid(DROID *psDroid)
{
	CHECK_DROID(psDroid);
	if (modfacing::blocksMove(psDroid)) { return; }   // MOD (27.11.): z. B. "Ziel weg -> nichts tun" hielt die gefahrene Einheit an
	PROPULSION_STATS* psPropStats = psDroid->getPropulsionStats();
	ASSERT_OR_RETURN(, psPropStats != nullptr, "invalid propulsion stats pointer");

	if (psPropStats->propulsionType == PROPULSION_TYPE_LIFT)
	{
		psDroid->sMove.Status = MOVEHOVER;
	}
	else
	{
		psDroid->sMove.Status = MOVEINACTIVE;
	}
}

/** Stops a droid dead in its tracks.
 *  Doesn't allow for any little skidding bits.
 *  @param psDroid the droid to stop from moving
 */
void moveReallyStopDroid(DROID *psDroid)
{
	CHECK_DROID(psDroid);
	if (modfacing::blocksMove(psDroid)) { return; }   // MOD (27.11.)

	psDroid->sMove.Status = MOVEINACTIVE;
	psDroid->sMove.speed = 0;
}


#define PITCH_LIMIT 150

/* Get pitch and roll from direction and tile data */
void updateDroidOrientation(DROID *psDroid, const WorldMapState& mapState)
{
	int32_t hx0, hx1, hy0, hy1;
	int newPitch, deltaPitch, pitchLimit;
	int32_t dzdx, dzdy, dzdv, dzdw;
	const int d = 20;
	int32_t vX, vY;

	if (psDroid->droidType == DROID_PERSON || psDroid->isCyborg() || psDroid->isFlightBasedTransporter()
	    || psDroid->isFlying())
	{
		/* The ground doesn't affect the pitch/roll of these droids*/
		return;
	}

	// Find the height of 4 points around the droid.
	//    hy0
	// hx0 * hx1      (* = droid)
	//    hy1
	hx1 = map_Height(mapState, psDroid->pos.x + d, psDroid->pos.y);
	hx0 = map_Height(mapState, MAX(0, psDroid->pos.x - d), psDroid->pos.y);
	hy1 = map_Height(mapState, psDroid->pos.x, psDroid->pos.y + d);
	hy0 = map_Height(mapState, psDroid->pos.x, MAX(0, psDroid->pos.y - d));

	//update height in case were in the bottom of a trough
	psDroid->pos.z = MAX(psDroid->pos.z, (hx0 + hx1) / 2);
	psDroid->pos.z = MAX(psDroid->pos.z, (hy0 + hy1) / 2);

	// MOD (29.11. 18:41 "Es sieht bloed aus, wenn Panzer und andere Fahrzeuge in einen Krater fast hineinkippen / sich schraeg stellen"):
	// die Neigung kommt vom Gelaende OHNE Krater- und Grabenabsenkung (modterrain::sinkAt) - das Fahrzeug sinkt weiter in den Krater ein,
	// bleibt dabei aber so gerade wie auf dem Boden ringsum
	if (&mapState == &gameWorld.map)
	{
		hx1 += modterrain::sinkAt(mapState, psDroid->pos.x + d, psDroid->pos.y);
		hx0 += modterrain::sinkAt(mapState, MAX(0, psDroid->pos.x - d), psDroid->pos.y);
		hy1 += modterrain::sinkAt(mapState, psDroid->pos.x, psDroid->pos.y + d);
		hy0 += modterrain::sinkAt(mapState, psDroid->pos.x, MAX(0, psDroid->pos.y - d));
	}

	// Vector of length 65536 pointing in direction droid is facing.
	vX = iSin(psDroid->rot.direction);
	vY = iCos(psDroid->rot.direction);

	// Calculate pitch of ground.
	dzdx = hx1 - hx0;                                    // 2*d*∂z(x, y)/∂x       of ground
	dzdy = hy1 - hy0;                                    // 2*d*∂z(x, y)/∂y       of ground
	dzdv = dzdx * vX + dzdy * vY;                        // 2*d*∂z(x, y)/∂v << 16 of ground, where v is the direction the droid is facing.
	newPitch = iAtan2(dzdv, (2 * d) << 16);              // pitch = atan(∂z(x, y)/∂v)/2π << 16

	deltaPitch = angleDelta(newPitch - psDroid->rot.pitch);

	// Limit the rate the front comes down to simulate momentum
	pitchLimit = gameTimeAdjustedIncrement(DEG(PITCH_LIMIT));
	deltaPitch = MAX(deltaPitch, -pitchLimit);

	// Update pitch.
	psDroid->rot.pitch += deltaPitch;

	// Calculate and update roll of ground (not taking pitch into account, but good enough).
	dzdw = dzdx * vY - dzdy * vX;				// 2*d*∂z(x, y)/∂w << 16 of ground, where w is at right angles to the direction the droid is facing.
	psDroid->rot.roll = iAtan2(dzdw, (2 * d) << 16);		// pitch = atan(∂z(x, y)/∂w)/2π << 16
}


struct BLOCKING_CALLBACK_DATA
{
	PROPULSION_TYPE propulsionType;
	bool heavy = false;   // MOD (17.11.): schwerer Kettenpanzer - Stellungen sind fuer ihn frei
	bool blocking;
	Vector2i src;
	Vector2i dst;
};

static bool moveBlockingTileCallback(WorldMapState& mapState, Vector2i pos, int32_t dist, void *data_)
{
	BLOCKING_CALLBACK_DATA *data = (BLOCKING_CALLBACK_DATA *)data_;
	data->blocking |= pos != data->src && pos != data->dst && fpathBlockingTile(mapState, map_coord(pos.x), map_coord(pos.y), data->propulsionType)
	                  && !(data->heavy && modfort::fortTile(map_coord(pos.x), map_coord(pos.y)));
	return !data->blocking;
}

// Returns -1 - distance if the direct path to the waypoint is blocked, otherwise returns the distance to the waypoint.
static int32_t moveDirectPathToWaypoint(DROID *psDroid, unsigned positionIndex)
{
	Vector2i src(psDroid->pos.xy());
	Vector2i dst = psDroid->sMove.asPath[positionIndex];
	Vector2i delta = dst - src;
	int32_t dist = iHypot(delta);
	BLOCKING_CALLBACK_DATA data;
	data.propulsionType = modlayer::effectivePropulsion(psDroid, psDroid->getPropulsionStats()->propulsionType);   // MOD: Ebenen
	data.heavy = modfort::heavyCrosser(psDroid);
	data.blocking = false;
	data.src = src;
	data.dst = dst;
	rayCast(gameWorld.map, src, dst, &moveBlockingTileCallback, &data);
	return data.blocking ? -1 - dist : dist;
}

/// MOD (Wunsch 23.11. 04:23 "Das Pathfinding bei den Sandsackstellungen ist immer noch schlecht - sie bleiben staendig haengen und
/// stehen, anstatt nach dem Ausgang zu suchen"): beruehrt die gerade Linie zu einem spaeteren Wegpunkt ein Stellungsfeld? Dann wird
/// dieser Wegpunkt nicht vorgezogen - sonst lief die Einheit schraeg durch die Sandsackwand, statt den Wegpunkten durch die Oeffnung
/// zu folgen (Stellungen sind fuer die Blockier-Pruefung frei begehbar). Spiellogik: Stellungsraster aus dem Spielzustand.
static bool modSegmentTouchesFort(Vector2i a, Vector2i b)
{
	const int32_t len = iHypot(b - a);
	const int steps = std::max(1, static_cast<int>(len / 32));
	for (int i = 0; i <= steps; ++i)
	{
		const Vector2i p = a + (b - a) * i / steps;
		if (modfort::sides(map_coord(p.x), map_coord(p.y)) != 0)
		{
			return true;
		}
	}
	return false;
}

// Returns true if still able to find the path.
static bool moveBestTarget(DROID *psDroid)
{
	int positionIndex = std::max(psDroid->sMove.pathIndex - 1, 0);
	int32_t dist = moveDirectPathToWaypoint(psDroid, positionIndex);
	const bool fortCareful = !modfort::heavyCrosser(psDroid);
	if (dist >= 0)
	{
		// Look ahead in the path.
		while (dist >= 0 && dist < DIST_TILE * 5)
		{
			++positionIndex;
			if (positionIndex >= (int)psDroid->sMove.asPath.size())
			{
				dist = -1;
				break;  // Reached end of path.
			}
			if (fortCareful && modSegmentTouchesFort(psDroid->pos.xy(), psDroid->sMove.asPath[positionIndex]))
			{
				dist = -1;   // MOD (23.11.): nicht ueber Stellungen hinweg vorgreifen
				break;
			}
			dist = moveDirectPathToWaypoint(psDroid, positionIndex);
		}
		if (dist < 0)
		{
			--positionIndex;
		}
	}
	else
	{
		// Lost sight of path, backtrack.
		while (dist < 0 && dist >= -DIST_TILE * 7 && positionIndex > 0)
		{
			--positionIndex;
			dist = moveDirectPathToWaypoint(psDroid, positionIndex);
		}
		if (dist < 0)
		{
			return false;  // Couldn't find path, and backtracking didn't help.
		}
	}
	psDroid->sMove.pathIndex = positionIndex + 1;
	psDroid->sMove.src = psDroid->pos.xy();
	psDroid->sMove.target = psDroid->sMove.asPath[positionIndex];
	return true;
}

/* Get the next target point from the route */
static bool moveNextTarget(DROID *psDroid)
{
	CHECK_DROID(psDroid);

	// See if there is anything left in the move list
	if (psDroid->sMove.pathIndex == (int)psDroid->sMove.asPath.size())
	{
		return false;
	}
	ASSERT_OR_RETURN(false, psDroid->sMove.pathIndex >= 0 && psDroid->sMove.pathIndex < (int)psDroid->sMove.asPath.size(), "psDroid->sMove.pathIndex out of bounds %d/%d.", psDroid->sMove.pathIndex, (int)psDroid->sMove.asPath.size());

	if (psDroid->sMove.pathIndex == 0)
	{
		psDroid->sMove.src = psDroid->pos.xy();
	}
	else
	{
		psDroid->sMove.src = psDroid->sMove.asPath[psDroid->sMove.pathIndex - 1];
	}
	psDroid->sMove.target = psDroid->sMove.asPath[psDroid->sMove.pathIndex];
	++psDroid->sMove.pathIndex;

	CHECK_DROID(psDroid);
	return true;
}

// Watermelon:fix these magic number...the collision radius should be based on pie imd radius not some static int's...
static	int mvPersRad = 20, mvCybRad = 30, mvSmRad = 40, mvMedRad = 50, mvLgRad = 60;

// Get the radius of a base object for collision
SDWORD moveObjRadius(const BASE_OBJECT *psObj)
{
	switch (psObj->type)
	{
	case OBJ_DROID:
		{
			const DROID *psDroid = (const DROID *)psObj;
			if (psDroid->droidType == DROID_PERSON)
			{
				return mvPersRad;
			}
			else if (psDroid->isCyborg())
			{
				return mvCybRad;
			}
			else
			{
				const BODY_STATS *psBdyStats = psDroid->getBodyStats();
				if (psBdyStats->collisionRadius > 0)
				{
					return psBdyStats->collisionRadius;   // MOD (18.11.): sehr grosse Rumpfe (Fatboy)
				}
				switch (psBdyStats->size)
				{
				case SIZE_LIGHT:
					return mvSmRad;

				case SIZE_MEDIUM:
					return mvMedRad;

				case SIZE_HEAVY:
					return mvLgRad;

				case SIZE_SUPER_HEAVY:
					return 130;

				default:
					return psDroid->sDisplay.imd->radius;
				}
			}
			break;
		}
	case OBJ_STRUCTURE:
		return psObj->sDisplay.imd->radius / 2;

	case OBJ_FEATURE:
		return psObj->sDisplay.imd->radius / 2;

	default:
		ASSERT(false, "unknown object type");
		return 0;
	}
}


// see if a Droid has run over a person
static void moveCheckSquished(DROID *psDroid, int32_t emx, int32_t emy)
{
	WZ_PERF_SCOPE(T_moveCheckSquished);
	int32_t		rad, radSq, objR, xdiff, ydiff, distSq;
	const int32_t	droidR = moveObjRadius((BASE_OBJECT *)psDroid);
	const int32_t   mx = gameTimeAdjustedAverage(emx, EXTRA_PRECISION);
	const int32_t   my = gameTimeAdjustedAverage(emy, EXTRA_PRECISION);

	for (BASE_OBJECT *psObj : gridStartIterate(psDroid->pos.x, psDroid->pos.y, OBJ_MAXRADIUS))
	{
		if (psObj->type != OBJ_DROID || ((DROID *)psObj)->droidType != DROID_PERSON)
		{
			// ignore everything but people
			continue;
		}
		if (psObj->died)
		{
			// Already dead (ex. squished earlier in this tick): the grid keeps dead objects until the end of the tick
			continue;
		}

		ASSERT_OR_RETURN(, psObj->type == OBJ_DROID && ((DROID *)psObj)->droidType == DROID_PERSON, "squished - eerk");

		objR = moveObjRadius(psObj);
		rad = droidR + objR;
		radSq = rad * rad;

		xdiff = psDroid->pos.x + mx - psObj->pos.x;
		ydiff = psDroid->pos.y + my - psObj->pos.y;
		distSq = xdiff * xdiff + ydiff * ydiff;

		if (((2 * radSq) / 3) > distSq)
		{
			if ((psDroid->player != psObj->player) && !aiCheckAlliances(psDroid->player, psObj->player))
			{
				// run over a bloke - kill him
				destroyDroid((DROID *)psObj, gameTime, gameWorld);
				scoreUpdateVar(WD_BARBARIANS_MOWED_DOWN);
				giveExperienceForSquish(psDroid);
			}
		}
	}
}


// How far apart two clicks may land and still count as the same rally point,
// how much beyond body contact a settled neighbour still counts as touching,
// and how far from the destination a droid may settle at all.
#define SETTLE_DEST_MATCH	(DIST_TILE * 2)
#define SETTLE_CONTACT_SLACK	(DIST_TILE / 2)
#define SETTLE_MAX_RADIUS	(DIST_TILE * 5)

// A droid blocked against a neighbour that has already given up on the same
// destination will not find a way through however often it repaths - the crowd
// is the destination now. Contact with such a neighbour standing no farther
// from the shared goal counts as arrival, so a pack grows outward ring by ring
// instead of its last entrants rerouting forever. The radius cap keeps a
// blocked single file from parking itself all the way back up a corridor.
static bool moveSettledPackAtDestination(const DROID *psDroid)
{
	if (!pathfindingCorridorLanesEnabled())
	{
		return false;
	}
	const Vector2i dest = psDroid->sMove.destination;
	const int32_t myDist = iHypot(dest - psDroid->pos.xy());
	if (myDist > SETTLE_MAX_RADIUS)
	{
		return false;
	}
	for (BASE_OBJECT *gridObj : gridStartIterate(psDroid->pos.x, psDroid->pos.y, DIST_TILE * 2))
	{
		const DROID *psOther = castDroid(gridObj);
		if (psOther == nullptr || psOther == psDroid || psOther->died
		    || psOther->player != psDroid->player
		    || psOther->sMove.Status != MOVEINACTIVE
		    || psOther->action != DACTION_NONE)
		{
			continue;
		}
		if (iHypot(psOther->sMove.destination - dest) > SETTLE_DEST_MATCH)
		{
			continue;
		}
		const int32_t contact = moveObjRadius(psDroid) + moveObjRadius(psOther) + SETTLE_CONTACT_SLACK;
		if (iHypot(psOther->pos.xy() - psDroid->pos.xy()) > contact)
		{
			continue;
		}
		if (iHypot(dest - psOther->pos.xy()) <= myDist)
		{
			return true;
		}
	}
	return false;
}

// Clear the blocked watchdog clock. Both pause exits need a running clock, so
// a paused droid losing its clock would be stranded in the pause for good, it
// resumes moving instead.
static void moveClearBump(DROID *psDroid)
{
	psDroid->sMove.bumpTime = 0;
	psDroid->sMove.lastBump = 0;
	// MOD (Wunsch 21.11. 18:31 "Einheiten bleiben oefter stecken und fahren nicht wieder an"): auch ohne Korridor-Spuren - eine
	// pausierende Einheit ohne Uhr blieb sonst fuer immer in der Pause stehen
	if (psDroid->sMove.Status == MOVEPAUSE)
	{
		psDroid->sMove.Status = MOVEPOINTTOPOINT;
	}
}

// MOD (Wunsch 21.11. 18:31 "... bleiben stecken und versuchen keinen neuen Weg zu finden, wenn sie gegen jemanden dagegen fahren"):
// Einheiten schieben andere nicht mehr weg (17.11., Blockieren ist gewollt), und der Wegfinder kennt keine Einheiten - ein neuer Weg
// fuehrte deshalb wieder gegen dasselbe Hindernis, am Ende gab die Einheit auf und blieb stehen. Jetzt weicht sie zuerst seitlich aus:
// ein Zwischenpunkt 1,5 bzw. 2,5 Felder schraeg/seitlich vor ihr (befahrbar, keine andere Einheit dort), danach geht es auf dem alten
// Weg weiter. Bis zu vier Versuche je halbe Minute, die Seite wechselt; erst dann wie bisher neu planen bzw. aufgeben.

static bool modTryDetour(DROID *psDroid)
{
	MOVE_CONTROL &m = psDroid->sMove;
	const Vector2i pos = psDroid->pos.xy();
	if (m.asPath.empty() || iHypot(m.destination - pos) < 2 * DIST_TILE)
	{
		return false;   // am Ziel: dort parken ist richtig
	}
	ModDetour &st = s_modDetour[psDroid->id];
	if (gameTime - st.last > 30000) { st.count = 0; }
	if (st.count >= 4) { return false; }
	const PROPULSION_TYPE prop = psDroid->getPropulsionStats()->propulsionType;
	const uint16_t dir = (m.target != pos) ? iAtan2(m.target - pos) : psDroid->rot.direction;
	const int side = ((psDroid->id + static_cast<uint32_t>(st.count)) & 1) ? 1 : -1;
	static const int ANG[] = {55, 90, 125, 30};
	const int dists[2] = {DIST_TILE * 3 / 2, DIST_TILE * 5 / 2};
	for (const int dist : dists)
	{
		for (const int a : ANG)
		{
			for (int flip = 0; flip < 2; ++flip)
			{
				const int sgn = flip ? -side : side;
				const uint16_t d = static_cast<uint16_t>(dir + DEG(a) * sgn);
				const Vector2i p = pos + iSinCosR(d, dist);
				const Vector2i mid = pos + iSinCosR(d, dist / 2);
				if (p.x < TILE_UNITS || p.y < TILE_UNITS || map_coord(p.x) >= gameWorld.map.width - 1 || map_coord(p.y) >= gameWorld.map.height - 1)
				{
					continue;
				}
				if (fpathBlockingTile(gameWorld.map, map_coord(p.x), map_coord(p.y), prop) || fpathBlockingTile(gameWorld.map, map_coord(mid.x), map_coord(mid.y), prop))
				{
					continue;
				}
				bool occupied = false;
				for (BASE_OBJECT *o : gridStartIterate(p.x, p.y, DIST_TILE * 3 / 4))
				{
					if (o != psDroid && o->type == OBJ_DROID && !o->died) { occupied = true; break; }
				}
				if (occupied) { continue; }
				const int idx = std::max(0, m.pathIndex - 1);
				std::vector<Vector2i> np = m.asPath;
				np.insert(np.begin() + idx, p);
				m.setRoute(std::move(np), idx + 1);   // (zaehlt die Weg-Generation hoch - gemerkte Antworten zum alten Weg verfallen)
				m.src = pos;
				m.target = p;
				m.Status = MOVEPOINTTOPOINT;
				st.last = gameTime;
				++st.count;
				objTrace(psDroid->id, "MOD: detour around block to (%d,%d)", p.x, p.y);
				return true;
			}
		}
	}
	st.last = gameTime;
	++st.count;
	return false;
}

// See if the droid has been stopped long enough to give up on the move
bool moveBlocked(DROID *psDroid)
{
	SDWORD	xdiff, ydiff, diffSq;
	UDWORD	blockTime;

	if (psDroid->sMove.bumpTime == 0 || psDroid->sMove.bumpTime > gameTime)
	{
		// no bump - can't be blocked
		return false;
	}

	// A droid held by the corridor layer, queued at an outer mouth or waiting
	// into an inner junction, is waiting by design, not stuck, so don't reroute
	// it or give up its move. The watch merely pauses, its clock keeps running,
	// so a droid still pinned when its grace runs out gets recovered by the
	// normal machinery.
	if (pathfindingCorridorLanesEnabled() && corridorHold(gameWorld, psDroid) != CORRIDOR_HOLD_NONE)
	{
		return false;
	}

	// See if the block can be cancelled
	if (abs(angleDelta(psDroid->rot.direction - psDroid->sMove.bumpDir)) > DEG(BLOCK_DIR))
	{
		// Move on, clear the bump
		moveClearBump(psDroid);
		return false;
	}
	xdiff = (SDWORD)psDroid->pos.x - (SDWORD)psDroid->sMove.bumpPos.x;
	ydiff = (SDWORD)psDroid->pos.y - (SDWORD)psDroid->sMove.bumpPos.y;
	diffSq = xdiff * xdiff + ydiff * ydiff;
	if (diffSq > BLOCK_DIST * BLOCK_DIST)
	{
		// Move on, clear the bump
		moveClearBump(psDroid);
		return false;
	}

	if (psDroid->sMove.Status == MOVESHUFFLE)
	{
		blockTime = SHUFFLE_BLOCK_TIME;
	}
	else
	{
		blockTime = BLOCK_TIME;
	}

	// MOD (21.11.): schon nach 2,5 s Stillstand am Hindernis seitlich ausweichen (nicht erst nach 6 s neu planen/aufgeben)
	if (gameTime - psDroid->sMove.bumpTime > 2500 && psDroid->sMove.Status != MOVESHUFFLE && modTryDetour(psDroid))
	{
		psDroid->sMove.bumpTime = 0;
		psDroid->sMove.lastBump = 0;
		return false;
	}
	if (gameTime - psDroid->sMove.bumpTime > blockTime)
	{
		// Stopped long enough - blocked
		psDroid->sMove.bumpTime = 0;
		psDroid->sMove.lastBump = 0;
		if (!isHumanPlayer(psDroid->player) && bMultiPlayer)
		{
			psDroid->lastFrustratedTime = gameTime;
			objTrace(psDroid->id, "FRUSTRATED");
		}
		else
		{
			objTrace(psDroid->id, "BLOCKED");
		}
		// MOD (21.11.): zuerst seitlich ausweichen (siehe modTryDetour)
		if (modTryDetour(psDroid))
		{
			return false;
		}
		// if the unit cannot see the next way point - reroute it's got stuck,
		// unless it is stuck against the settled crowd at its own destination,
		// then it parks with the crowd instead
		if ((bMultiPlayer || psDroid->player == selectedPlayer || psDroid->lastFrustratedTime == gameTime)
		    && psDroid->sMove.pathIndex != (int)psDroid->sMove.asPath.size()
		    && !moveSettledPackAtDestination(psDroid))
		{
			objTrace(psDroid->id, "Trying to reroute to (%d,%d)", psDroid->sMove.destination.x, psDroid->sMove.destination.y);
			moveDroidTo(psDroid, psDroid->sMove.destination.x, psDroid->sMove.destination.y);
			if (g_moveMetrics)
			{
				g_moveMetrics->repaths++;
			}
			return false;
		}

		if (g_moveMetrics)
		{
			g_moveMetrics->giveUps++;
		}
		return true;
	}

	return false;
}


// Calculate the actual movement to slide around
static void moveCalcSlideVector(DROID *psDroid, int32_t objX, int32_t objY, int32_t *pMx, int32_t *pMy)
{
	int32_t dirX, dirY, dirMagSq, dotRes;
	const int32_t mx = *pMx;
	const int32_t my = *pMy;
	// Calculate the vector to the obstruction
	const int32_t obstX = psDroid->pos.x - objX;
	const int32_t obstY = psDroid->pos.y - objY;

	// if the target dir is the same, don't need to slide
	if (obstX * mx + obstY * my >= 0)
	{
		return;
	}

	// Choose the tangent vector to this on the same side as the target
	dotRes = obstY * mx - obstX * my;
	if (dotRes >= 0)
	{
		dirX = obstY;
		dirY = -obstX;
	}
	else
	{
		dirX = -obstY;
		dirY = obstX;
		dotRes = -dotRes;
	}
	dirMagSq = MAX(1, dirX * dirX + dirY * dirY);

	// Calculate the component of the movement in the direction of the tangent vector
	*pMx = (int64_t)dirX * dotRes / dirMagSq;
	*pMy = (int64_t)dirY * dotRes / dirMagSq;
}


static void moveOpenGates(DROID *psDroid, Vector2i tile)
{
	// is the new tile a gate?
	if (!worldOnMap(gameWorld.map, tile.x, tile.y))
	{
		return;
	}
	MAPTILE *psTile = mapTile(gameWorld.map, tile);
	if (!psDroid->isFlying() && !psDroid->isFlightBasedTransporter() && psTile && psTile->psObject && psTile->psObject->type == OBJ_STRUCTURE && aiCheckAlliances(psTile->psObject->player, psDroid->player))
	{
		requestOpenGate((STRUCTURE *)psTile->psObject);  // If it's a friendly gate, open it. (It would be impolite to open an enemy gate.)
	}
}

static void moveOpenGates(DROID *psDroid)
{
	Vector2i pos = psDroid->pos.xy() + iSinCosR(psDroid->sMove.moveDir, psDroid->sMove.speed * SAS_OPEN_SPEED / GAME_TICKS_PER_SEC);
	moveOpenGates(psDroid, map_coord(pos));
}

// see if a droid has run into a blocking tile
// TODO See if this function can be simplified.
static void moveCalcBlockingSlide(DROID *psDroid, int32_t *pmx, int32_t *pmy, uint16_t tarDir, uint16_t *pSlideDir)
{
	PROPULSION_TYPE	propulsion = modlayer::effectivePropulsion(psDroid, psDroid->getPropulsionStats()->propulsionType);   // MOD: Ebenen
	// MOD (17.11.): schwere Kettenpanzer ueberfahren Graeben/Gruben (modfort)
	const bool heavy = modfort::heavyCrosser(psDroid);
	const auto slideBlocked = [heavy](int x, int y, PROPULSION_TYPE prop) {
		return fpathBlockingTile(gameWorld.map, x, y, prop) && !(heavy && modfort::fortTile(x, y));
	};
	SDWORD	horizX, horizY, vertX, vertY;
	uint16_t slideDir;
	// calculate the new coords and see if they are on a different tile
	const int32_t mx = gameTimeAdjustedAverage(*pmx, EXTRA_PRECISION);
	const int32_t my = gameTimeAdjustedAverage(*pmy, EXTRA_PRECISION);
	const int32_t tx = map_coord(psDroid->pos.x);
	const int32_t ty = map_coord(psDroid->pos.y);
	const int32_t nx = psDroid->pos.x + mx;
	const int32_t ny = psDroid->pos.y + my;
	const int32_t ntx = map_coord(nx);
	const int32_t nty = map_coord(ny);
	const int32_t blkCX = world_coord(ntx) + TILE_UNITS / 2;
	const int32_t blkCY = world_coord(nty) + TILE_UNITS / 2;

	CHECK_DROID(psDroid);

	// is the new tile a gate?
	moveOpenGates(psDroid, Vector2i(ntx, nty));

	// is the new tile blocking?
	if (!slideBlocked(ntx, nty, propulsion))
	{
		// not blocking, don't change the move vector
		return;
	}

	// if the droid is shuffling - just stop
	if (psDroid->sMove.Status == MOVESHUFFLE)
	{
		objTrace(psDroid->id, "Was shuffling, now stopped");
		psDroid->sMove.Status = MOVEINACTIVE;
	}

	// note the bump time and position if necessary
	if (!psDroid->isVtol() &&
	    psDroid->sMove.bumpTime == 0)
	{
		psDroid->sMove.bumpTime = gameTime;
		psDroid->sMove.lastBump = 0;
		psDroid->sMove.pauseTime = 0;
		psDroid->sMove.bumpPos = psDroid->pos;
		psDroid->sMove.bumpDir = psDroid->rot.direction;
	}

	if (tx != ntx && ty != nty)
	{
		// moved diagonally

		// figure out where the other two possible blocking tiles are
		horizX = mx < 0 ? ntx + 1 : ntx - 1;
		horizY = nty;

		vertX = ntx;
		vertY = my < 0 ? nty + 1 : nty - 1;

		if (slideBlocked(horizX, horizY, propulsion) && slideBlocked(vertX, vertY, propulsion))
		{
			// in a corner - choose an arbitrary slide
			if (gameRand(2) == 0)
			{
				*pmx = 0;
				*pmy = -*pmy;
			}
			else
			{
				*pmx = -*pmx;
				*pmy = 0;
			}
		}
		else if (slideBlocked(horizX, horizY, propulsion))
		{
			*pmy = 0;
		}
		else if (slideBlocked(vertX, vertY, propulsion))
		{
			*pmx = 0;
		}
		else
		{
			moveCalcSlideVector(psDroid, blkCX, blkCY, pmx, pmy);
		}
	}
	else if (tx != ntx)
	{
		// moved horizontally - see which half of the tile were in
		if ((psDroid->pos.y & TILE_MASK) > TILE_UNITS / 2)
		{
			// top half
			if (slideBlocked(ntx, nty + 1, propulsion))
			{
				*pmx = 0;
			}
			else
			{
				moveCalcSlideVector(psDroid, blkCX, blkCY, pmx, pmy);
			}
		}
		else
		{
			// bottom half
			if (slideBlocked(ntx, nty - 1, propulsion))
			{
				*pmx = 0;
			}
			else
			{
				moveCalcSlideVector(psDroid, blkCX, blkCY, pmx, pmy);
			}
		}
	}
	else if (ty != nty)
	{
		// moved vertically
		if ((psDroid->pos.x & TILE_MASK) > TILE_UNITS / 2)
		{
			// top half
			if (slideBlocked(ntx + 1, nty, propulsion))
			{
				*pmy = 0;
			}
			else
			{
				moveCalcSlideVector(psDroid, blkCX, blkCY, pmx, pmy);
			}
		}
		else
		{
			// bottom half
			if (slideBlocked(ntx - 1, nty, propulsion))
			{
				*pmy = 0;
			}
			else
			{
				moveCalcSlideVector(psDroid, blkCX, blkCY, pmx, pmy);
			}
		}
	}
	else // if (tx == ntx && ty == nty)
	{
		// on a blocking tile - see if we need to jump off
		int	intx = psDroid->pos.x & TILE_MASK;
		int	inty = psDroid->pos.y & TILE_MASK;
		bool	bJumped = false;
		int	jumpx = psDroid->pos.x;
		int	jumpy = psDroid->pos.y;

		if (intx < TILE_UNITS / 2)
		{
			if (inty < TILE_UNITS / 2)
			{
				// top left
				if ((mx < 0) && slideBlocked(tx - 1, ty, propulsion))
				{
					bJumped = true;
					jumpy = (jumpy & ~TILE_MASK) - 1;
				}
				if ((my < 0) && slideBlocked(tx, ty - 1, propulsion))
				{
					bJumped = true;
					jumpx = (jumpx & ~TILE_MASK) - 1;
				}
			}
			else
			{
				// bottom left
				if ((mx < 0) && slideBlocked(tx - 1, ty, propulsion))
				{
					bJumped = true;
					jumpy = (jumpy & ~TILE_MASK) + TILE_UNITS;
				}
				if ((my >= 0) && slideBlocked(tx, ty + 1, propulsion))
				{
					bJumped = true;
					jumpx = (jumpx & ~TILE_MASK) - 1;
				}
			}
		}
		else
		{
			if (inty < TILE_UNITS / 2)
			{
				// top right
				if ((mx >= 0) && slideBlocked(tx + 1, ty, propulsion))
				{
					bJumped = true;
					jumpy = (jumpy & ~TILE_MASK) - 1;
				}
				if ((my < 0) && slideBlocked(tx, ty - 1, propulsion))
				{
					bJumped = true;
					jumpx = (jumpx & ~TILE_MASK) + TILE_UNITS;
				}
			}
			else
			{
				// bottom right
				if ((mx >= 0) && slideBlocked(tx + 1, ty, propulsion))
				{
					bJumped = true;
					jumpy = (jumpy & ~TILE_MASK) + TILE_UNITS;
				}
				if ((my >= 0) && slideBlocked(tx, ty + 1, propulsion))
				{
					bJumped = true;
					jumpx = (jumpx & ~TILE_MASK) + TILE_UNITS;
				}
			}
		}

		if (bJumped)
		{
			psDroid->pos.x = MAX(0, jumpx);
			psDroid->pos.y = MAX(0, jumpy);
			*pmx = 0;
			*pmy = 0;
		}
		else
		{
			moveCalcSlideVector(psDroid, blkCX, blkCY, pmx, pmy);
		}
	}

	slideDir = iAtan2(*pmx, *pmy);
	if (ntx != tx)
	{
		// hit a horizontal block
		if ((tarDir < DEG(90) || tarDir > DEG(270)) &&
		    (slideDir >= DEG(90) && slideDir <= DEG(270)))
		{
			slideDir = tarDir;
		}
		else if ((tarDir >= DEG(90) && tarDir <= DEG(270)) &&
		         (slideDir < DEG(90) || slideDir > DEG(270)))
		{
			slideDir = tarDir;
		}
	}
	if (nty != ty)
	{
		// hit a vertical block
		if ((tarDir < DEG(180)) &&
		    (slideDir >= DEG(180)))
		{
			slideDir = tarDir;
		}
		else if ((tarDir >= DEG(180)) &&
		         (slideDir < DEG(180)))
		{
			slideDir = tarDir;
		}
	}
	*pSlideDir = slideDir;

	CHECK_DROID(psDroid);
}


// True when two droids in plain transit are headed the same way, so they may
// brush past each other on a reduced footprint. Both must be mid-move on a
// bare move action - anything stopped, targeting or firing keeps the full
// radius, so softened collision cannot pack units into shared space.
static bool moveSoftPass(const DROID *self, const DROID *other)
{
	if (self->action != DACTION_MOVE || other->action != DACTION_MOVE
	    || self->sMove.Status == MOVEINACTIVE || other->sMove.Status == MOVEINACTIVE)
	{
		return false;
	}
	const int32_t diff = static_cast<int16_t>(other->sMove.moveDir - self->sMove.moveDir);
	return abs(diff) < DEG(60);
}

// see if a droid has run into another droid
// Only consider stationery droids
static void moveCalcDroidSlide(DROID *psDroid, int *pmx, int *pmy)
{
	WZ_PERF_SCOPE(T_moveCalcDroidSlide);
	int32_t		droidR, rad, radSq, objR, xdiff, ydiff, distSq, spmx, spmy;
	bool            bLegs;
	ASSERT_OR_RETURN(, psDroid != nullptr, "Bad droid");
	CHECK_DROID(psDroid);

	bLegs = false;
	if (psDroid->droidType == DROID_PERSON || psDroid->isCyborg())
	{
		bLegs = true;
	}
	spmx = gameTimeAdjustedAverage(*pmx, EXTRA_PRECISION);
	spmy = gameTimeAdjustedAverage(*pmy, EXTRA_PRECISION);

	droidR = moveObjRadius((BASE_OBJECT *)psDroid);

	// Everything the loop needs that does not vary with the neighbor.
	// The body writes psDroid->sMove bump fields and shuffles other droids, so none of these can change under it.
	const bool selfFlying = psDroid->isFlying();
	const bool softCollision = pathfindingSoftCollisionEnabled();
	const bool frustrated = psDroid->lastFrustratedTime > 0
	                        && gameTime - psDroid->lastFrustratedTime < FRUSTRATED_TIME;
	const int32_t selfZ = psDroid->pos.z;
	const int32_t steppedX = psDroid->pos.x + spmx;
	const int32_t steppedY = psDroid->pos.y + spmy;

	BASE_OBJECT *psObst = nullptr;
	for (BASE_OBJECT *psObj : gridStartIterate(psDroid->pos.x, psDroid->pos.y, OBJ_MAXRADIUS))
	{
		if (psObj->died)
		{
			ASSERT(psObj->type < OBJ_NUM_TYPES, "Bad pointer! type=%u", psObj->type);
			continue;
		}
		if (psObj->type == OBJ_DROID)
		{
			DROID * psObjcast = static_cast<DROID*> (psObj);
			if (psObjcast->isFlightBasedTransporter())
			{
				// ignore transporters
				continue;
			}
			if (!modlayer::canInteract(psDroid, psObjcast))
			{
				continue;  // MOD: Einheiten anderer Ebenen behindern sich nicht
			}
			objR = moveObjRadius(psObj);
			const bool objFlying = psObjcast->isFlying();
			if ((!selfFlying && objFlying && psObjcast->pos.z > (selfZ + droidR)) ||
			    (!objFlying && selfFlying && selfZ > (psObjcast->pos.z + objR)))
			{
				// ground unit can't bump into a flying saucer..
				continue;

			}
			if (!bLegs && (psObjcast)->droidType == DROID_PERSON)
			{
				// everything else doesn't avoid people
				continue;
			}
			if (frustrated && psObjcast->player == psDroid->player)
			{
				continue; // clip straight through own units when sufficient frustrated -- using cheat codes!
			}
		}
		else
		{
			// ignore anything that isn't a droid
			continue;
		}

		rad = droidR + objR;
		if (softCollision)
		{
			const bool allied = psObj->player == psDroid->player || aiCheckAlliances(psObj->player, psDroid->player);
			if (allied && moveSoftPass(psDroid, static_cast<const DROID *>(psObj)))
			{
				rad /= 2;
			}
		}
		radSq = rad * rad;

		xdiff = steppedX - psObj->pos.x;
		ydiff = steppedY - psObj->pos.y;
		distSq = xdiff * xdiff + ydiff * ydiff;
		if (xdiff * spmx + ydiff * spmy >= 0)
		{
			// object behind
			continue;
		}

		if (radSq > distSq)
		{
			if (psObst != nullptr)
			{
				// hit more than one droid - stop
				*pmx = 0;
				*pmy = 0;
				psObst = nullptr;
				if (g_moveMetrics)
				{
					g_moveMetrics->hardStops++;
					g_moveMetrics->hardStopsByDroid[psDroid->id]++;
					// Split by where the stop happened, measured against the
					// destination at the moment it stops, so a unit shoved back
					// out of the crowd counts as transiting again.
					const int32_t toGoal = iHypot(psDroid->sMove.destination - psDroid->pos.xy());
					if (toGoal > MOVEBENCH_NEAR_RADIUS)
					{
						g_moveMetrics->hardStopsTransit++;
					}
					else
					{
						g_moveMetrics->hardStopsNear++;
					}
				}
				break;
			}
			else
			{
				psObst = psObj;

				// note the bump time and position if necessary
				if (psDroid->sMove.bumpTime == 0)
				{
					psDroid->sMove.bumpTime = gameTime;
					psDroid->sMove.lastBump = 0;
					psDroid->sMove.pauseTime = 0;
					psDroid->sMove.bumpPos = psDroid->pos;
					psDroid->sMove.bumpDir = psDroid->rot.direction;
					if (g_moveMetrics)
					{
						g_moveMetrics->bumps++;
					}
				}
				else
				{
					psDroid->sMove.lastBump = (UWORD)(gameTime - psDroid->sMove.bumpTime);
					if (g_moveMetrics)
					{
						g_moveMetrics->bumpsRepeat++;
					}
				}

				// tell inactive droids to get out the way
				if (psObst && psObst->type == OBJ_DROID)
				{
					DROID *psShuffleDroid = (DROID *)psObst;

					const bool sameSide = psObst->player == psDroid->player || aiCheckAlliances(psObst->player, psDroid->player);

					// MOD (Wunsch 17.11. 15:46): kein Wegschieben mehr - stehende Einheiten (auch bewegungsunfaehige Panzer) bleiben, wo sie
					// sind, und koennen eine Strasse blockieren ("Das ist der Sinn der Sache. Es soll Blockierung moeglich sein.")
					if (modAllowShuffle() && sameSide
					    && psShuffleDroid->action != DACTION_WAITDURINGREARM
					    && psShuffleDroid->sMove.Status == MOVEINACTIVE)
					{
						moveShuffleDroid(psShuffleDroid, psDroid->sMove.target - psDroid->pos.xy());
					}
				}
			}
		}
	}

	if (psObst != nullptr)
	{
		// Try to slide round it
		moveCalcSlideVector(psDroid, psObst->pos.x, psObst->pos.y, pmx, pmy);
	}
	CHECK_DROID(psDroid);
}

// A plain mover that has gained no real ground for the stall limit is backed away from whatever is holding it
// (since collision resolution always permits movement away from contacts).
// Uses a high enough limit to try to avoid impacting productive turn-taking waits when streams cross, but so that
// a press that has stopped draining retreats. Jittered by id so that a jammed crowd peels off in rolling waves.
const uint32_t BACKOFF_STALL_BASE = 40000;
const uint32_t BACKOFF_STALL_JITTER = 8000;
const uint32_t BACKOFF_TIME = 4000;
const int32_t BACKOFF_DEST_EXEMPT = 6 * DIST_TILE;

static bool moveBackoffActive(DROID *psDroid)
{
	MOVE_CONTROL &m = psDroid->sMove;
	// The stall clock only runs while the droid is a plain mover the mechanism may act on.
	// Anything else - fighting (DACTION_MOVEFIRE and the attack actions never reach here),
	// held by the gate, packing at its destination - clears the state, so time spent in
	// those states never counts toward a retreat.
	if (!pathfindingBackoffEnabled() || psDroid->action != DACTION_MOVE
	    || m.Status == MOVEINACTIVE
	    || (pathfindingCorridorLanesEnabled() && corridorHold(gameWorld, psDroid) != CORRIDOR_HOLD_NONE))
	{
		m.backoffTime = 0;
		m.backoffUntil = 0;
		return false;
	}
	const Vector2i toDest = m.destination - psDroid->pos.xy();
	if (static_cast<int64_t>(toDest.x) * toDest.x + static_cast<int64_t>(toDest.y) * toDest.y
	    < static_cast<int64_t>(BACKOFF_DEST_EXEMPT) * BACKOFF_DEST_EXEMPT)
	{
		// packing at the destination is the settle machinery's job to handle
		m.backoffTime = 0;
		m.backoffUntil = 0;
		return false;
	}
	if (gameTime < m.backoffUntil)
	{
		return true;
	}
	const Vector2i d = psDroid->pos.xy() - m.backoffPos;
	if (m.backoffTime == 0 || m.backoffUntil != 0
	    || static_cast<int64_t>(d.x) * d.x + static_cast<int64_t>(d.y) * d.y
	       > static_cast<int64_t>(BLOCK_DIST) * BLOCK_DIST)
	{
		m.backoffPos = psDroid->pos.xy();
		m.backoffTime = gameTime;
		m.backoffUntil = 0;
		return false;
	}
	const uint32_t stallLimit = BACKOFF_STALL_BASE + (psDroid->id * 2654435761u >> 16) % BACKOFF_STALL_JITTER;
	if (gameTime - m.backoffTime > stallLimit)
	{
		m.backoffUntil = gameTime + BACKOFF_TIME;
		return true;
	}
	return false;
}

// The gap between re-requests widens with each failure in a row, in game time so that every client paces
// it the same way, and is capped short because the gap is also how long a droid waits before a better
// route can reach it.
const unsigned ROUTE_RETRY_BASE = 200;
const unsigned ROUTE_RETRY_MAX_SHIFT = 2;

static bool moveRouteRetryDue(DROID *psDroid)
{
	MOVE_CONTROL &m = psDroid->sMove;
	if (m.routeRetryUntil != 0 && gameTime < m.routeRetryUntil)
	{
		return false;
	}
	m.routeRetryUntil = gameTime + (ROUTE_RETRY_BASE << std::min<unsigned>(m.routeRetryStreak, ROUTE_RETRY_MAX_SHIFT));
	if (m.routeRetryStreak < ROUTE_RETRY_MAX_SHIFT)
	{
		++m.routeRetryStreak;
	}
	return true;
}

/*!
 * Get a direction for a droid to avoid obstacles etc.
 * \param psDroid Which droid to examine
 * \return The normalised direction vector
 */
static uint16_t moveGetDirection(DROID *psDroid)
{
	// Build steering context
	steering::SteeringContext ctx;
	ctx.droid = psDroid;
	ctx.currentPos = psDroid->pos.xy();
	ctx.targetPos = psDroid->sMove.target;
	// Inside a corridor, aim at the droid's lane instead of straight at the
	// waypoint, so opposing flows split into two passing lanes. The waypoint and
	// the route are unchanged, only where the steering points.
	Vector2i laneTarget;
	if (pathfindingCorridorLanesEnabled() && corridorLaneTarget(gameWorld, psDroid, laneTarget))
	{
		ctx.targetPos = laneTarget;
	}
	if (moveBackoffActive(psDroid))
	{
		// Retreat: aim directly away from the waypoint, two tiles back.
		// A steering aim only, so blocked ground clips or slides the motion like any other target.
		Vector2i away = psDroid->pos.xy() - psDroid->sMove.target;
		if (away.x == 0 && away.y == 0)
		{
			away = iSinCosR(static_cast<uint16_t>(psDroid->sMove.moveDir + DEG(180)), DIST_TILE);
		}
		const int32_t len = std::max(iHypot(away), 1);
		ctx.targetPos = psDroid->pos.xy() + Vector2i(away.x * 2 * DIST_TILE / len, away.y * 2 * DIST_TILE / len);
	}
	ctx.velocity = iSinCosR(psDroid->sMove.moveDir, psDroid->sMove.speed);
	ctx.moveDir = psDroid->sMove.moveDir;
	ctx.speed = psDroid->sMove.speed;
	ctx.maxSpeed = psDroid->getPropulsionStats()->maxSpeed;
	ctx.radius = moveObjRadius(psDroid);

	// Calculate steering direction
	return moveSteeringManager().calculateSteeringDirection(ctx);
}

// Check if a droid has got to a way point
// How long a droid at the end of its route may go without closing on its
// destination before it counts as having stopped closing, how much closer it
// has to get for that to read as progress rather than as jitter, and how much
// ground it has to lose before its best is taken as stale.
const uint32_t SETTLE_STALL_TIME = 3000;
const int32_t SETTLE_STALL_SLACK = DIST_TILE / 4;
const int32_t SETTLE_STALL_RESET = 4 * DIST_TILE;

/// Updates the droid's progress record and reports whether it has stopped
/// closing on its destination. Measured against the destination, not the
/// waypoint, so a waypoint changing underneath reads as neither progress nor
/// its absence.
static bool moveSettleStalled(DROID *psDroid)
{
	const int32_t dist = iHypot(psDroid->sMove.destination - psDroid->pos.xy());
	if (psDroid->sMove.settleBest == 0 || dist > psDroid->sMove.settleBest + SETTLE_STALL_RESET
	    || dist + SETTLE_STALL_SLACK < psDroid->sMove.settleBest)
	{
		psDroid->sMove.settleBest = std::max(dist, 1);
		psDroid->sMove.settleTime = gameTime;
		return false;
	}
	return gameTime - psDroid->sMove.settleTime > SETTLE_STALL_TIME;
}

static bool moveReachedWayPoint(DROID *psDroid)
{
	// Calculate the vector to the droid
	const Vector2i dist = Vector2i(psDroid->pos.xy()) - psDroid->sMove.target;
	const unsigned int sqDist = dot(dist, dist);
	const bool last = psDroid->sMove.pathIndex == (int)psDroid->sMove.asPath.size();
	const unsigned int toleranceDist = 3 * (DIST_TILE / 4);
	unsigned int sqprecision = last ? ((DIST_TILE / 4) * (DIST_TILE / 4)) : ((DIST_TILE / 2) * (DIST_TILE / 2));

	// At the end of a route, how long a droid has been trying counts even when
	// it is not yet close: the count below only runs within three quarters of a
	// tile of the target, which a droid packed into a crowd at a shared
	// destination never reaches, and the bump clock restarts on every fresh
	// bump. Only once it has stopped closing, though - a droid still making
	// ground has not settled for less, and widening its acceptance while it is
	// still closing would loosen every crowd, not only the ones that cannot pack.
	if (last && pathfindingSettleTimeEnabled()
	    && psDroid->sMove.Status != MOVEINACTIVE
	    && moveSettleStalled(psDroid))
	{
		psDroid->sMove.tolerance += 1;
	}

	// Start the process of potentially increasing the distance threshold when very close to the waypoint.
	if (sqDist < (toleranceDist * toleranceDist))
	{
		if (psDroid->sMove.Status != MOVEPOINTTOPOINT)
		{
			psDroid->sMove.tolerance = 0; // If suddenly shuffling or paused, retry later.
		}
		else
		{
			psDroid->sMove.tolerance += 1;
		}
	}

	if (last && psDroid->sMove.bumpTime != 0)
	{
		// Make waypoint tolerance 1 tile after 0 seconds, 2 tiles after 3 seconds, X tiles after (X + 1)² seconds.
		sqprecision = (gameTime - psDroid->sMove.bumpTime + GAME_TICKS_PER_SEC) * (DIST_TILE * DIST_TILE / GAME_TICKS_PER_SEC);
	}
	else if (psDroid->sMove.tolerance >= toleranceDist)
	{
		sqprecision = psDroid->sMove.tolerance * psDroid->sMove.tolerance;
	}

	// Else check current waypoint
	if (sqDist < sqprecision)
	{
		psDroid->sMove.tolerance = 0; // Reset threshold tolerance counter when successful.
		return true;
	}
	return false;
}

#define MAX_SPEED_PITCH  60

/** Calculate the new speed for a droid based on factors like pitch.
 *  @todo Remove hack for steep slopes not properly marked as blocking on some maps.
 */
SDWORD moveCalcDroidSpeed(DROID *psDroid)
{
	const uint16_t		maxPitch = DEG(MAX_SPEED_PITCH);
	UDWORD			mapX, mapY;
	int			speed, pitch;
	WEAPON_STATS		*psWStats;

	CHECK_DROID(psDroid);

	if (modparts::immobile(psDroid)) { return 0; }   // MOD: Laufwerk zerstoert
	if (modburrow::frozen(psDroid)) { return 0; }    // MOD (11.12.): Grabepanzer graebt sich ein/aus oder ist eingegraben

	// NOTE: This screws up since the transporter is offscreen still (on a mission!), and we are trying to find terrainType of a tile (that is offscreen!)
	if (psDroid->droidType == DROID_SUPERTRANSPORTER && missionIsOffworld())
	{
		PROPULSION_STATS	*propulsion = psDroid->getPropulsionStats();
		speed = propulsion->maxSpeed;
	}
	else
	{
		mapX = map_coord(psDroid->pos.x);
		mapY = map_coord(psDroid->pos.y);
		const unsigned ter = terrainType(mapTile(gameWorld.map, mapX, mapY));
		speed = calcDroidSpeed(psDroid->baseSpeed, ter, psDroid->asBits[COMP_PROPULSION], getDroidEffectiveLevel(psDroid, false));
		// MOD (Wunsch 12.12. 14:08 Schneeschieber): auf Schnee und Eis nicht langsamer als auf neutralem Boden
		if (modextparts::plowsSnow(psDroid, ter))
		{
			const UDWORD lvl = getDroidEffectiveLevel(psDroid, false);
			const PROPULSION_STATS *pr = psDroid->getPropulsionStats();
			UDWORD neutral = std::min<UDWORD>(psDroid->baseSpeed, pr->maxSpeed);
			neutral = neutral * (100 + EXP_SPEED_BONUS * lvl) / 100;
			speed = std::max<SDWORD>(speed, static_cast<SDWORD>(neutral));
		}
	}


	// now offset the speed for the slope of the droid
	pitch = angleDelta(psDroid->rot.pitch);
	speed = (maxPitch - pitch) * speed / maxPitch;
	if (!bMultiPlayer && getCamTweakOption_heavilyDamagedPenalty() && objectBelowHealthLevel(psDroid, HEAVY_DAMAGE_LEVEL))
	{
		speed = 2 * speed / 3; // slow down damaged droids.
	}
	speed = speed * modfuel::speedPercent(psDroid) / 100;   // MOD: leerer Tank -> Mindesttempo
	speed = speed * modcybpower::speedPercent(psDroid) / 100;   // MOD (06.12.): leere Cyborg-Batterie -> Mindesttempo
	speed = speed * modterrain::craterSpeedPercent(psDroid) / 100;   // MOD (Wunsch 01.12. 20:24): Krater bremsen statt sperren
	if (psDroid->isFlying() == false && psDroid->getPropulsionStats() != nullptr && psDroid->getPropulsionStats()->propulsionType == PROPULSION_TYPE_LEGGED
	    && modfacing::isDriving(psDroid))
	{
		speed = speed * 125 / 100;   // MOD (20:24): per Tasten gefuehrter Soldat ist flinker (nur im WASD-Modus)
	}
	if (speed <= 10)
	{
		// Very nasty hack to deal with buggy maps, where some cliffs are
		// not properly marked as being cliffs, but too steep to drive over.
		// This confuses the heck out of the path-finding code! - Per
		speed = 10;
	}

	// stop droids that have just fired a no fire while moving weapon
	if (psDroid->numWeaps > 0)
	{
		if (psDroid->asWeaps[0].nStat > 0 && psDroid->asWeaps[0].lastFired + FOM_MOVEPAUSE > gameTime)
		{
			psWStats = psDroid->getWeaponStats(0);
			if (!psWStats->fireOnMove)
			{
				speed = 0;
			}
		}
	}

	/* adjust speed for formation */
	if(!psDroid->isVtol()
		&& moveFormationSpeedLimitingOn(psDroid->player) && psDroid->sMove.psFormation
		&& !psDroid->isRetreatingForRepair() && !psDroid->isReturningToBase())
	{
		SDWORD FrmSpeed = (SDWORD)psDroid->sMove.psFormation->iSpeed;
		// MOD (06.12.): als Block fahren - Vorauseilende nehmen Tempo heraus, Nachzuegler duerfen schneller als der Verband (bis zum eigenen Hoechsttempo)
		FrmSpeed = FrmSpeed * formationModCohesion(psDroid->sMove.psFormation, psDroid) / 100;

		if ( speed > FrmSpeed )
		{
			speed = FrmSpeed;
		}
	}

	// slow down shuffling VTOLs
	if (psDroid->isVtol() &&
	    (psDroid->sMove.Status == MOVESHUFFLE) &&
	    (speed > MIN_END_SPEED))
	{
		speed = MIN_END_SPEED;
	}

	CHECK_DROID(psDroid);

	return speed;
}

/** Determine whether a droid has stopped moving.
 *  @return true if the droid doesn't move, false if it's moving.
 */
static bool moveDroidStopped(DROID *psDroid, SDWORD speed)
{
	if (psDroid->sMove.Status == MOVEINACTIVE && speed == 0 && psDroid->sMove.speed == 0)
	{
		return true;
	}
	else
	{
		return false;
	}
}

// Direction is target direction.
static void moveUpdateDroidDirection(DROID *psDroid, SDWORD *pSpeed, uint16_t direction,
                                     uint16_t iSpinAngle, int iSpinSpeed, int iTurnSpeed, uint16_t *pDroidDir)
{
	*pDroidDir = psDroid->rot.direction;

	// don't move if in MOVEPAUSE state
	if (psDroid->sMove.Status == MOVEPAUSE)
	{
		return;
	}

	int diff = angleDelta(direction - *pDroidDir);
	// Turn while moving - slow down speed depending on target angle so that we can turn faster
	*pSpeed = std::max<int>(*pSpeed * (iSpinAngle - abs(diff)) / iSpinAngle, 0);

	// iTurnSpeed is turn speed at max velocity, increase turn speed up to iSpinSpeed when slowing down
	int turnSpeed = std::min<int>(iTurnSpeed + int64_t(iSpinSpeed - iTurnSpeed) * abs(diff) / iSpinAngle, iSpinSpeed);

	// Calculate the maximum change in direction
	int maxChange = gameTimeAdjustedAverage(turnSpeed);

	// Move *pDroidDir towards target, by at most maxChange.
	*pDroidDir += clip(diff, -maxChange, maxChange);
}


// Calculate current speed perpendicular to droids direction
static int moveCalcPerpSpeed(DROID *psDroid, uint16_t iDroidDir, SDWORD iSkidDecel)
{
	int adiff = angleDelta(iDroidDir - psDroid->sMove.moveDir);
	int perpSpeed = iSinR(abs(adiff), psDroid->sMove.speed);

	// decelerate the perpendicular speed
	perpSpeed = MAX(0, perpSpeed - gameTimeAdjustedAverage(iSkidDecel));

	return perpSpeed;
}


static void moveCombineNormalAndPerpSpeeds(DROID *psDroid, int fNormalSpeed, int fPerpSpeed, uint16_t iDroidDir)
{
	int16_t         adiff;
	int		relDir;
	int		finalSpeed;

	/* set current direction */
	psDroid->rot.direction = iDroidDir;

	/* set normal speed and direction if perpendicular speed is zero */
	if (fPerpSpeed == 0)
	{
		psDroid->sMove.speed = fNormalSpeed;
		psDroid->sMove.moveDir = iDroidDir;
		return;
	}

	finalSpeed = iHypot(fNormalSpeed, fPerpSpeed);

	// calculate the angle between the droid facing and movement direction
	relDir = iAtan2(fPerpSpeed, fNormalSpeed);

	// choose the finalDir on the same side as the old movement direction
	adiff = angleDelta(iDroidDir - psDroid->sMove.moveDir);

	psDroid->sMove.moveDir = adiff < 0 ? iDroidDir + relDir : iDroidDir - relDir;  // Cast wrapping intended.
	psDroid->sMove.speed = finalSpeed;
}


// Calculate the current speed in the droids normal direction
static int moveCalcNormalSpeed(DROID *psDroid, int fSpeed, uint16_t iDroidDir, SDWORD iAccel, SDWORD iDecel)
{
	uint16_t        adiff;
	int		normalSpeed;

	adiff = (uint16_t)(iDroidDir - psDroid->sMove.moveDir);  // Cast wrapping intended.
	normalSpeed = iCosR(adiff, psDroid->sMove.speed);

	if (normalSpeed < fSpeed)
	{
		// accelerate
		normalSpeed += gameTimeAdjustedAverage(iAccel);
		if (normalSpeed > fSpeed)
		{
			normalSpeed = fSpeed;
		}
	}
	else
	{
		// decelerate
		normalSpeed -= gameTimeAdjustedAverage(iDecel);
		if (normalSpeed < fSpeed)
		{
			normalSpeed = fSpeed;
		}
	}

	return normalSpeed;
}

static void moveGetDroidPosDiffs(DROID *psDroid, int32_t *pDX, int32_t *pDY)
{
	int32_t move = psDroid->sMove.speed * EXTRA_PRECISION;  // high precision

	*pDX = iSinR(psDroid->sMove.moveDir, move);
	*pDY = iCosR(psDroid->sMove.moveDir, move);
}

// see if the droid is close to the final way point
static void moveCheckFinalWaypoint(DROID *psDroid, SDWORD *pSpeed)
{
	int minEndSpeed = (*pSpeed + 2) / 3;
	minEndSpeed = std::min(minEndSpeed, MIN_END_SPEED);

	// don't do this for VTOLs doing attack runs
	if (psDroid->isVtol() && (psDroid->action == DACTION_VTOLATTACK))
	{
		return;
	}

	if (psDroid->sMove.Status != MOVESHUFFLE &&
	    psDroid->sMove.pathIndex == (int)psDroid->sMove.asPath.size())
	{
		Vector2i diff = psDroid->pos.xy() - psDroid->sMove.target;
		int distSq = dot(diff, diff);
		if (distSq < END_SPEED_RANGE * END_SPEED_RANGE)
		{
			*pSpeed = (*pSpeed - minEndSpeed) * distSq / (END_SPEED_RANGE * END_SPEED_RANGE) + minEndSpeed;
		}
	}
}

static void moveUpdateDroidPos(DROID *psDroid, int32_t dx, int32_t dy)
{
	CHECK_DROID(psDroid);

	if (psDroid->sMove.Status == MOVEPAUSE || isDead((BASE_OBJECT *)psDroid))
	{
		// don't actually move if the move is paused
		return;
	}

	const int modOldX = psDroid->pos.x, modOldY = psDroid->pos.y;
	psDroid->pos.x += gameTimeAdjustedAverage(dx, EXTRA_PRECISION);
	psDroid->pos.y += gameTimeAdjustedAverage(dy, EXTRA_PRECISION);
	// MOD (18.11. 13:17): Infanterie bleibt in Stellungen im freien Gang/Innenraum - keine Bewegung durch die Waende (modfort)
	if (psDroid->droidType == DROID_PERSON || psDroid->isCyborg())
	{
		int nx = psDroid->pos.x, ny = psDroid->pos.y;
		if (modfort::clampInfantry(psDroid, modOldX, modOldY, nx, ny))
		{
			psDroid->pos.x = nx;
			psDroid->pos.y = ny;
			modfort::noteClamped(psDroid, modOldX, modOldY);   // (20.11.) kein Fortschritt an der Wand -> sofort neuer Weg
		}
	}

	/* impact if about to go off map else update coordinates */
	if (worldOnMap(gameWorld.map, psDroid->pos.x, psDroid->pos.y) == false)
	{
		/* transporter going off-world will trigger next map, and is ok */
		ASSERT(psDroid->isTransporter(), "droid trying to move off the map!");
		if (!psDroid->isTransporter())
		{
			/* dreadful last-ditch crash-avoiding hack - sort this! - GJ */
			destroyDroid(psDroid, gameTime, gameWorld);
			return;
		}
	}

	// lovely hack to keep transporters just on the map
	// two weeks to go and the hacks just get better !!!
	if (psDroid->isTransporter())
	{
		if (psDroid->pos.x == 0)
		{
			psDroid->pos.x = 1;
		}
		if (psDroid->pos.y == 0)
		{
			psDroid->pos.y = 1;
		}
	}
	CHECK_DROID(psDroid);
}

// MOD (Wunsch 17.11. 15:34): "Einheiten wie alle Kettenfahrzeuge (und Bagger) sollen auf der Stelle drehen koennen."
// Kettenfahrzeuge und Bagger (Kettenmodell, auch wenn der Antrieb als Raeder gefuehrt wird) halten bei einer Richtungsaenderung ueber 25 Grad
// an und drehen auf der Stelle (gegenlaeufige Ketten), statt einen weiten Bogen zu fahren; Drehtempo mindestens 40 Grad/s.
static bool modPivotTurn(const DROID *psDroid, const PROPULSION_STATS *psPropStats)
{
	if (psPropStats != nullptr && psPropStats->propulsionType == PROPULSION_TYPE_TRACKED)
	{
		return true;
	}
	const BODY_STATS *psBody = psDroid->getBodyStats();
	return psBody != nullptr && psBody->id.startsWith("B2crane");
}

/* Update a tracked droids position and speed given target values */
// MOD (Wunsch 18.11. 13:34 "Rueckwaertsgang fuer alle Einheiten moeglich machen und intelligent einsetzen lassen"):
// Fahrzeuge (Rad, Kette, Halbkette, Luftkissen, Boote) setzen zurueck, statt umstaendlich zu wenden, wenn
//  - das Ziel kurz hinter ihnen liegt (bis 4,5 Felder, hoechstens 2 Wegpunkte) - z. B. etwas zurueck rangieren, Platz machen;
//  - sie im Gefecht sind (Ziel vor sich oder gerade beschossen) und sich zurueckziehen: dann bis 9 Felder, die starke Front und
//    die Waffe bleiben zum Feind gerichtet.
// Mit Nachlauf (kein Flattern zwischen vorwaerts/rueckwaerts); rueckwaerts geht es nur mit etwa halbem Tempo.
static bool modReverseEligible(const DROID *psDroid, const PROPULSION_STATS *psPropStats)
{
	if (psDroid->droidType == DROID_PERSON || psDroid->isCyborg() || psDroid->isTransporter() || psDroid->isVtol())
	{
		return false;
	}
	switch (psPropStats->propulsionType)
	{
	case PROPULSION_TYPE_WHEELED: case PROPULSION_TYPE_TRACKED: case PROPULSION_TYPE_HALF_TRACKED:
	case PROPULSION_TYPE_HOVER: case PROPULSION_TYPE_PROPELLOR:
		return true;
	default:
		return false;
	}
}

// MOD (Wunsch 22.11. 15:59 "Bagger sehr viel beweglicher machen. Sie sind quaelend langsam im Rueckwaertsgang. Und im Drehen auch. Auch
// vorwaerts soll schneller sein. Sie sollen sich auf der Stelle drehen koennen."): Bagger (Rumpf B2crane...) fahren schneller, setzen fast so
// schnell zurueck wie sie vorwaerts fahren, drehen sehr flink auf der Stelle und beschleunigen rasch
static bool modIsBagger(const DROID *psDroid)
{
	const BODY_STATS *psBody = psDroid->getBodyStats();
	return psBody != nullptr && psBody->id.startsWith("B2crane");
}

static int modReversePercent(const PROPULSION_STATS *psPropStats, bool bagger = false)
{
	if (bagger) { return 100; }   // (Wunsch 26.11. "Rueckwaertsgang der Bagger schneller, sofort Maximalgeschwindigkeit")
	switch (psPropStats->propulsionType)
	{
	case PROPULSION_TYPE_TRACKED: return 55;
	case PROPULSION_TYPE_HOVER: return 40;
	case PROPULSION_TYPE_PROPELLOR: return 35;
	default: return 50;
	}
}

static bool modDecideReverse(DROID *psDroid, uint16_t direction)
{
	MOVE_CONTROL &mv = psDroid->sMove;
	if (mv.Status == MOVEPAUSE || mv.Status == MOVETURN || mv.Status == MOVETURNTOTARGET || mv.Status == MOVEHOVER || mv.Status == MOVEINACTIVE)
	{
		mv.modReverse = false;
		return false;
	}
	const Vector2i dest = mv.destination;
	const int dist = iHypot(dest - psDroid->pos.xy());
	const int left = static_cast<int>(mv.asPath.size()) - mv.pathIndex;
	const int dNext = abs(angleDelta(direction - psDroid->rot.direction));
	const int dDest = (dist > 8) ? abs(angleDelta(iAtan2(dest - psDroid->pos.xy()) - psDroid->rot.direction)) : dNext;
	// Gefecht: Waffe hat ein Ziel ungefaehr vor dem Bug, oder die Einheit wurde eben getroffen
	bool combat = false;
	if (psDroid->numWeaps > 0)
	{
		const BASE_OBJECT *t = psDroid->psActionTarget[0];
		if (t != nullptr && !t->died)
		{
			const int dT = abs(angleDelta(iAtan2(t->pos.xy() - psDroid->pos.xy()) - psDroid->rot.direction));
			combat = dT < DEG(70);
		}
		if (!combat && psDroid->timeLastHit != 0 && psDroid->timeLastHit != UDWORD_MAX && gameTime >= psDroid->timeLastHit && gameTime - psDroid->timeLastHit < 6000)
		{
			combat = true;
		}
	}
	const int limit = combat ? 9 * TILE_UNITS : TILE_UNITS * 9 / 2;
	const int maxLeft = combat ? 4 : 2;
	if (mv.modReverse)
	{
		// weiter zuruecksetzen, solange das Ziel noch grob hinten liegt (kleine Kurven beim Zuruecksetzen erlaubt)
		mv.modReverse = dNext > DEG(70) && dDest > DEG(80) && dist <= limit + TILE_UNITS && left <= maxLeft + 1;
	}
	else
	{
		// nur aus langsamer Fahrt heraus in den Rueckwaertsgang (erst bremsen, dann zurueck)
		const bool slow = modIsBagger(psDroid) || abs(mv.speed) <= std::max<int>(psDroid->baseSpeed / 3, 1);   // (26.11.) Bagger sofort
		mv.modReverse = slow && dNext > DEG(115) && dDest > DEG(115) && dist <= limit && left <= maxLeft;
	}
	return mv.modReverse;
}

static void moveUpdateGroundModel(DROID *psDroid, SDWORD speed, uint16_t direction)
{
	int			fPerpSpeed, fNormalSpeed;
	uint16_t                iDroidDir;
	uint16_t                slideDir;
	PROPULSION_STATS	*psPropStats;
	int32_t                 spinSpeed, spinAngle, turnSpeed, dx, dy, bx, by;

	CHECK_DROID(psDroid);

	// nothing to do if the droid is stopped
	if (moveDroidStopped(psDroid, speed) == true)
	{
		return;
	}

	psPropStats = psDroid->getPropulsionStats();
	spinSpeed = psDroid->baseSpeed * psPropStats->spinSpeed;
	turnSpeed = psDroid->baseSpeed * psPropStats->turnSpeed;
	spinAngle = DEG(psPropStats->spinAngle);
	const bool modPivot = modPivotTurn(psDroid, psPropStats);
	const bool modBagger = modIsBagger(psDroid);
	if (modPivot)   // MOD: auf der Stelle drehen
	{
		// (Wunsch 21.11. 18:31 "mach sie einfach wieder so wie vorher"): Bagger wie Kettenfahrzeuge - mindestens 40 Grad/s
		spinAngle = std::min<int32_t>(spinAngle, DEG(25));
		spinSpeed = std::max<int32_t>(spinSpeed, DEG(40));
		turnSpeed = std::min<int32_t>(turnSpeed, spinSpeed);
	}
	if (modBagger)   // (22.11.) Bagger: flink auf der Stelle drehen (170 Grad/s), schon ab 20 Grad Richtungsaenderung
	{
		spinAngle = std::min<int32_t>(spinAngle, DEG(20));
		spinSpeed = std::max<int32_t>(spinSpeed, DEG(170));
		turnSpeed = std::max<int32_t>(turnSpeed, DEG(120));
		speed = speed * 165 / 100;   // vorwaerts deutlich schneller (die Obergrenze des Antriebs gilt fuer Bagger nicht)
	}
	// MOD (Wunsch 01.12. 20:24 "Das Scav-Trike hat einen quaelend langsamen Drehradius WAEHREND der Fahrt ... WASD-Steuerung sollte sich eher wie
	// ein Third-Person-Shooter anfuehlen - NUR im WASD-Modus, die Werte im Strategiemodus bleiben"): per Tasten gefahrene Einheit lenkt
	// waehrend der Fahrt schnell und verliert dabei kaum Tempo
	if (modfacing::isDriving(psDroid))
	{
		spinAngle = std::max<int32_t>(spinAngle, DEG(110));
		spinSpeed = std::max<int32_t>(spinSpeed, DEG(220));
		turnSpeed = std::max<int32_t>(turnSpeed, DEG(150));
	}

	moveCheckFinalWaypoint(psDroid, &speed);

	// MOD Rueckwaertsgang: die Einheit wird fuer die Lenk- und Fahrrechnung gedanklich umgedreht (das Heck ist "vorne"), am Ende
	// wieder zurueck - so lenkt sie mit dem Heck ins Ziel und faehrt rueckwaerts, die echte Blickrichtung bleibt erhalten.
	const bool modRev = modReverseEligible(psDroid, psPropStats) && modDecideReverse(psDroid, direction);
	if (modRev)
	{
		psDroid->rot.direction += 0x8000;   // Cast wrapping intended.
		speed = speed * modReversePercent(psPropStats, modBagger) / 100;
	}

	// MOD (Wunsch 18.11. 12:44 "Lkw/Trucks drehen seltsam - das sind keine Kettenfahrzeuge, und die Drehung ist nicht mittig"):
	// Radfahrzeuge drehen nicht mehr auf der Stelle, sondern lenken wie ein Auto - sie fahren beim Wenden weiter und beschreiben einen
	// Bogen (Wenderadius ~1,3 Felder, Drehtempo = Fahrtempo / Radius). Nur wenn der naechste Wegpunkt so nah und so weit seitlich liegt,
	// dass der Bogen ihn nicht erreicht, drehen sie langsam (wie Rangieren) wie bisher.
	bool carDone = false;
	// (21.11. 18:01) NICHT fuer Bagger: sie fahren auf Ketten (Antrieb nur als Raeder gefuehrt) - die Auto-Lenkung hatte seit 18.11. das
	// Drehen auf der Stelle verdraengt (weite, langsame Boegen)
	if (psPropStats->propulsionType == PROPULSION_TYPE_WHEELED && !modPivot && psDroid->droidType != DROID_PERSON && !psDroid->isCyborg()
	    && psDroid->sMove.Status != MOVEPAUSE && speed > 0)
	{
		constexpr int R = 165;
		const int diff = angleDelta(direction - psDroid->rot.direction);
		const int distT = iHypot((psDroid->sMove.target - psDroid->pos.xy()));
		const bool unreachable = abs(diff) > DEG(70) && distT < 2 * R;
		if (!unreachable)
		{
			const int carSpeed = std::max<int>(speed * 45 / 100, speed - static_cast<int>(int64_t(speed) * abs(diff) / DEG(200)));
			const int vNow = std::max<int>(psDroid->sMove.speed, carSpeed / 2);
			const int turnRate = static_cast<int>(int64_t(vNow) * 10430 / R);   // Winkel-Einheiten je Sekunde
			const int maxChange = std::max(1, gameTimeAdjustedAverage(turnRate));
			iDroidDir = psDroid->rot.direction + clip(diff, -maxChange, maxChange);
			speed = carSpeed;
			carDone = true;
		}
	}
	if (!carDone)
	{
		moveUpdateDroidDirection(psDroid, &speed, direction, spinAngle, spinSpeed, turnSpeed, &iDroidDir);
	}

	// MOD (17.11. 19:45): Traegheit - mittlere Panzer beschleunigen/bremsen etwas, schwere deutlich langsamer
	// (Wunsch 26.11.) Bagger: sofort volle Fahrt - vorwaerts fast ohne Anlauf, rueckwaerts ohne jeden Anlauf
	const int modBaggerK = modBagger ? (modRev ? 60 : 12) : 1;
	const SDWORD modAccel = std::max<SDWORD>(1, psPropStats->acceleration * modinertia::accelPercent(psDroid) / 100 * modBaggerK);
	const SDWORD modDecel = std::max<SDWORD>(1, psPropStats->deceleration * modinertia::decelPercent(psDroid) / 100 * (modBagger ? 6 : 1));
	fNormalSpeed = moveCalcNormalSpeed(psDroid, speed, iDroidDir, modAccel, modDecel);
	fPerpSpeed   = moveCalcPerpSpeed(psDroid, iDroidDir, psPropStats->skidDeceleration);

	moveCombineNormalAndPerpSpeeds(psDroid, fNormalSpeed, fPerpSpeed, iDroidDir);
	moveGetDroidPosDiffs(psDroid, &dx, &dy);
	moveOpenGates(psDroid);
	if (gridLivePersonCount() > 0)
	{
		moveCheckSquished(psDroid, dx, dy);
	}
	moveCalcDroidSlide(psDroid, &dx, &dy);
	if (pathfindingCorridorLanesEnabled())
	{
		corridorClampSlide(gameWorld, psDroid, &dx, &dy);
	}
	bx = dx;
	by = dy;
	moveCalcBlockingSlide(psDroid, &bx, &by, direction, &slideDir);
	if (bx != dx || by != dy)
	{
		moveUpdateDroidDirection(psDroid, &speed, slideDir, spinAngle, psDroid->baseSpeed * DEG(1), psDroid->baseSpeed * DEG(1) / 3, &iDroidDir);
		psDroid->rot.direction = iDroidDir;
	}
	if (modRev)
	{
		psDroid->rot.direction += 0x8000;   // wieder echte Blickrichtung (Cast wrapping intended.)
		if (psDroid->sMove.speed < 0)       // Tempo nie negativ fuehren: gleiche Bewegung, umgekehrte Richtung
		{
			psDroid->sMove.speed = -psDroid->sMove.speed;
			psDroid->sMove.moveDir += 0x8000;
		}
	}

	moveUpdateDroidPos(psDroid, bx, by);

	//set the droid height here so other routines can use it
	psDroid->pos.z = map_Height(gameWorld.map, psDroid->pos.x, psDroid->pos.y);//jps 21july96
	psDroid->pos.z = std::max(psDroid->pos.z, modbridge::deckHeight(psDroid->pos.x, psDroid->pos.y));   // MOD (22.11.): auf der Bruecke
	updateDroidOrientation(psDroid, gameWorld.map);
}

/* Update a persons position and speed given target values */
static void moveUpdatePersonModel(DROID *psDroid, SDWORD speed, uint16_t direction)
{
	int			fPerpSpeed, fNormalSpeed;
	int32_t                 spinSpeed, turnSpeed, dx, dy;
	uint16_t                iDroidDir;
	uint16_t                slideDir;
	PROPULSION_STATS	*psPropStats;

	CHECK_DROID(psDroid);

	// if the droid is stopped, only make sure animations are set correctly
	if (moveDroidStopped(psDroid, speed))
	{
		if (psDroid->droidType == DROID_PERSON &&
			(psDroid->action == DACTION_ATTACK ||
			psDroid->action == DACTION_ROTATETOATTACK)
			&& psDroid->animationEvent != ANIM_EVENT_DYING
			&& psDroid->animationEvent != ANIM_EVENT_FIRING)
		{
			psDroid->timeAnimationStarted = gameTime;
			psDroid->animationEvent = ANIM_EVENT_FIRING;
		}
		else if (psDroid->animationEvent == ANIM_EVENT_ACTIVE)
		{
			resetObjectAnimationState(psDroid);
		}
		return;
	}

	psPropStats = psDroid->getPropulsionStats();
	spinSpeed = psDroid->baseSpeed * psPropStats->spinSpeed;
	turnSpeed = psDroid->baseSpeed * psPropStats->turnSpeed;
	int32_t personSpinAngle = DEG(psPropStats->spinAngle);
	// MOD (Wunsch 01.12. 20:24 "Infanterie besonders reaktionsfreudig ... das Gefuehl, einen schnellen und flexiblen Soldaten zu steuern"):
	// per Tasten gefuehrt dreht der Soldat praktisch sofort und rennt ohne abzubremsen in die neue Richtung (nur im WASD-Modus)
	if (modfacing::isDriving(psDroid))
	{
		personSpinAngle = std::max<int32_t>(personSpinAngle, DEG(150));
		spinSpeed = std::max<int32_t>(spinSpeed, DEG(540));
		turnSpeed = std::max<int32_t>(turnSpeed, DEG(420));
	}

	moveUpdateDroidDirection(psDroid, &speed, direction, static_cast<uint16_t>(personSpinAngle), spinSpeed, turnSpeed, &iDroidDir);

	fNormalSpeed = moveCalcNormalSpeed(psDroid, speed, iDroidDir, psPropStats->acceleration, psPropStats->deceleration);

	/* people don't skid at the moment so set zero perpendicular speed */
	fPerpSpeed = 0;

	moveCombineNormalAndPerpSpeeds(psDroid, fNormalSpeed, fPerpSpeed, iDroidDir);
	moveGetDroidPosDiffs(psDroid, &dx, &dy);
	moveOpenGates(psDroid);
	moveCalcDroidSlide(psDroid, &dx, &dy);
	if (pathfindingCorridorLanesEnabled())
	{
		corridorClampSlide(gameWorld, psDroid, &dx, &dy);
	}
	moveCalcBlockingSlide(psDroid, &dx, &dy, direction, &slideDir);
	moveUpdateDroidPos(psDroid, dx, dy);

	//set the droid height here so other routines can use it
	psDroid->pos.z = map_Height(gameWorld.map, psDroid->pos.x, psDroid->pos.y);//jps 21july96
	psDroid->pos.z = std::max(psDroid->pos.z, modbridge::deckHeight(psDroid->pos.x, psDroid->pos.y));   // MOD (22.11.): auf der Bruecke
	psDroid->pos.z += modoil::roofHeight(psDroid);   // MOD (17.11.): Infanterie auf dem Containerdach

	/* update anim if moving */
	if (psDroid->droidType == DROID_PERSON && speed != 0 && (psDroid->animationEvent != ANIM_EVENT_ACTIVE && psDroid->animationEvent != ANIM_EVENT_DYING))
	{
		psDroid->timeAnimationStarted = gameTime;
		psDroid->animationEvent = ANIM_EVENT_ACTIVE;
	}

	CHECK_DROID(psDroid);
}

#define	VTOL_VERTICAL_SPEED_OLD		(((psDroid->baseSpeed / 4) > 60) ? ((SDWORD)psDroid->baseSpeed / 4) : 60)
//Slower VTOLs need to increase height faster than the above or else they hover too close to the ground
//during flight paths that feature increasing terrain height. Resulting in poor attack angles in some cases.
#define	VTOL_VERTICAL_SPEED		(((psDroid->baseSpeed / 4) > 160) ? ((SDWORD)psDroid->baseSpeed / 4) : 160)

/* primitive 'bang-bang' vtol height controller */
static void moveAdjustVtolHeight(DROID *psDroid, int32_t iMapHeight)
{
	int32_t	iMinHeight, iMaxHeight, iLevelHeight;
	if (psDroid->isTransporter() && !transporterFreeControl(psDroid))
	{
		iMinHeight   = 2 * VTOL_HEIGHT_MIN;
		iLevelHeight = 2 * VTOL_HEIGHT_LEVEL;
		iMaxHeight   = 2 * VTOL_HEIGHT_MAX;
	}
	else
	{
		iMinHeight   = VTOL_HEIGHT_MIN;
		iLevelHeight = VTOL_HEIGHT_LEVEL;
		iMaxHeight   = VTOL_HEIGHT_MAX;
	}
	// MOD (Nutzer 10.12. 22:26 "nur mit Untergrundflugzeugen passierbar (fliegen im Untergrund viel weniger hoch als auf der Oberflaeche, und
	// bis kurz unter die Decke)"): im Untergrund fliegen Flieger tief in den Gaengen - ueber dem Hoehlenboden (nicht ueber den Felsdecken)
	// zwischen 70 und 215 (Felsdecke bei etwa 262)
	if (modlayer::layerOf(psDroid) == modlayer::UNDERGROUND && !psDroid->isTransporter())
	{
		iMapHeight   = std::min<int32_t>(iMapHeight, 8);
		iMinHeight   = 70;
		iLevelHeight = 140;
		iMaxHeight   = 215;
	}
	else if (const int off = modpilot::flightOffset(psDroid))
	{
		// MOD (Nutzer 11.12. 19:02 "Komplett frei im 3 Dimensionalen Raum"): eigene Flughoehe aus dem Pilot-Modus (Q/E)
		iMinHeight   = std::max(40, iMinHeight + off);
		iLevelHeight = std::max(60, iLevelHeight + off);
		iMaxHeight   = std::max(90, iMaxHeight + off);
	}

	if (psDroid->pos.z >= (iMapHeight + iMaxHeight))
	{
		psDroid->sMove.iVertSpeed = (SWORD) - VTOL_VERTICAL_SPEED_OLD;
	}
	else if (psDroid->pos.z < (iMapHeight + iMinHeight))
	{
		if (psDroid->isTransporter())
		{
			psDroid->sMove.iVertSpeed = (SWORD)VTOL_VERTICAL_SPEED_OLD;
		}
		else
		{
			psDroid->sMove.iVertSpeed = (SWORD)VTOL_VERTICAL_SPEED;
		}
	}
	else if ((psDroid->pos.z < iLevelHeight) &&
	         (psDroid->sMove.iVertSpeed < 0))
	{
		psDroid->sMove.iVertSpeed = 0;
	}
	else if ((psDroid->pos.z > iLevelHeight) &&
	         (psDroid->sMove.iVertSpeed > 0))
	{
		psDroid->sMove.iVertSpeed = 0;
	}
}

static void moveUpdateVtolModel(DROID *psDroid, SDWORD speed, uint16_t direction)
{
	int fPerpSpeed, fNormalSpeed;
	uint16_t   iDroidDir;
	uint16_t   slideDir;
	int32_t spinSpeed, turnSpeed, iMapZ, iSpinSpeed, iTurnSpeed, dx, dy;
	uint16_t targetRoll;
	PROPULSION_STATS	*psPropStats;

	CHECK_DROID(psDroid);

	// nothing to do if the droid is stopped
	if (moveDroidStopped(psDroid, speed) == true)
	{
		return;
	}

	psPropStats = psDroid->getPropulsionStats();
	spinSpeed = DEG(psPropStats->spinSpeed);
	turnSpeed = DEG(psPropStats->turnSpeed);

	moveCheckFinalWaypoint(psDroid, &speed);

	if (psDroid->isTransporter())
	{
		moveUpdateDroidDirection(psDroid, &speed, direction, DEG(psPropStats->spinAngle), spinSpeed, turnSpeed, &iDroidDir);
	}
	else
	{
		iSpinSpeed = std::max<int>(psDroid->baseSpeed * DEG(1) / 2, spinSpeed);
		iTurnSpeed = std::max<int>(psDroid->baseSpeed * DEG(1) / 8, turnSpeed);
		moveUpdateDroidDirection(psDroid, &speed, direction, DEG(psPropStats->spinAngle), iSpinSpeed, iTurnSpeed, &iDroidDir);
	}

	fNormalSpeed = moveCalcNormalSpeed(psDroid, speed, iDroidDir, psPropStats->acceleration, psPropStats->deceleration);
	fPerpSpeed   = moveCalcPerpSpeed(psDroid, iDroidDir, psPropStats->skidDeceleration);

	moveCombineNormalAndPerpSpeeds(psDroid, fNormalSpeed, fPerpSpeed, iDroidDir);

	moveGetDroidPosDiffs(psDroid, &dx, &dy);

	/* set slide blocking tile for map edge */
	if (!psDroid->isTransporter())
	{
		moveCalcBlockingSlide(psDroid, &dx, &dy, direction, &slideDir);
	}

	moveUpdateDroidPos(psDroid, dx, dy);

	/* update vtol orientation */
	targetRoll = clip(4 * angleDelta(psDroid->sMove.moveDir - psDroid->rot.direction), -DEG(60), DEG(60));
	psDroid->rot.roll = psDroid->rot.roll + (uint16_t)gameTimeAdjustedIncrement(3 * angleDelta(targetRoll - psDroid->rot.roll));

	/* do vertical movement - only if on the map */
	if (worldOnMap(gameWorld.map, psDroid->pos.x, psDroid->pos.y))
	{
		iMapZ = map_Height(gameWorld.map, psDroid->pos.x, psDroid->pos.y);
		psDroid->pos.z = MAX(iMapZ, psDroid->pos.z + gameTimeAdjustedIncrement(psDroid->sMove.iVertSpeed));
		moveAdjustVtolHeight(psDroid, iMapZ);
		psDroid->heightAboveMap = psDroid->pos.z - iMapZ;
	}
}

// MOD (Wunsch 19.11. 22:33 "eine Traegheit einbauen, die die ersten Schritte langsamer machen laesst"): Laeufer mit gaitStride (Battle Mechs)
// laufen mit rund 30 % an und erreichen die volle Geschwindigkeit nach gut 2 s; bremsen sofort (Wegpunkte/Ziel genau treffen).
// Spiellogik (gameTime, fuer alle gleich); Zustand nur im Speicher (nach dem Laden laeuft ein Mech einfach neu an).
namespace
{
struct ModGaitAccel { int32_t cur16 = 0; uint32_t t = 0; };
std::unordered_map<uint32_t, ModGaitAccel> s_modGaitAccel;
}
static void modMoveClearGaitAccel() { s_modGaitAccel.clear(); }

// MOD (Runde 4): Spielstand - Ausweich-Versuche und Anlauf der Laeufer je Einheit (Tripel tag, id, wert)
void modMoveSaveFull(std::vector<int64_t> &out)
{
	std::vector<uint32_t> ids;
	for (const auto &kv : s_modDetour) { ids.push_back(kv.first); }
	std::sort(ids.begin(), ids.end());
	for (const uint32_t id : ids)
	{
		out.push_back(10); out.push_back(id); out.push_back(s_modDetour[id].last);
		out.push_back(11); out.push_back(id); out.push_back(s_modDetour[id].count);
	}
	ids.clear();
	for (const auto &kv : s_modGaitAccel) { ids.push_back(kv.first); }
	std::sort(ids.begin(), ids.end());
	for (const uint32_t id : ids)
	{
		out.push_back(20); out.push_back(id); out.push_back(s_modGaitAccel[id].cur16);
		out.push_back(21); out.push_back(id); out.push_back(s_modGaitAccel[id].t);
	}
}

void modMoveClearState()
{
	s_modDetour.clear();
	s_modGaitAccel.clear();
}

void modMoveLoadFull(const std::vector<int64_t> &in)
{
	for (size_t i = 0; i + 3 <= in.size(); i += 3)
	{
		const uint32_t id = static_cast<uint32_t>(in[i + 1]);
		const int64_t v = in[i + 2];
		switch (in[i])
		{
		case 10: s_modDetour[id].last = static_cast<UDWORD>(std::max<int64_t>(0, v)); break;
		case 11: s_modDetour[id].count = static_cast<int>(v); break;
		case 20: s_modGaitAccel[id].cur16 = static_cast<int32_t>(v); break;
		case 21: s_modGaitAccel[id].t = static_cast<uint32_t>(std::max<int64_t>(0, v)); break;
		default: break;
		}
	}
}
static SDWORD modGaitAccel(const DROID *psDroid, SDWORD moveSpeed)
{
	const BODY_STATS *body = psDroid->getBodyStats();
	if (body == nullptr || body->gaitStride <= 0) { return moveSpeed; }
	if (s_modGaitAccel.size() > 4096) { s_modGaitAccel.clear(); }
	ModGaitAccel &a = s_modGaitAccel[psDroid->id];
	const int32_t vmax16 = std::max<int32_t>(16, static_cast<int32_t>(psDroid->baseSpeed) * 16);
	const int32_t want16 = std::max<int32_t>(0, moveSpeed) * 16;
	if (a.t == 0 || gameTime - a.t > 1000 || want16 == 0)
	{
		a.cur16 = std::min(want16, vmax16 * 30 / 100);
	}
	else if (want16 > a.cur16)
	{
		const int32_t dt = static_cast<int32_t>(std::min<uint32_t>(gameTime - a.t, 1000));
		a.cur16 = std::min(want16, a.cur16 + std::max<int32_t>(1, vmax16 * dt / 2200));
	}
	else
	{
		a.cur16 = want16;
	}
	a.t = gameTime;
	return a.cur16 / 16;
}

static void moveUpdateCyborgModel(DROID *psDroid, SDWORD moveSpeed, uint16_t moveDir, UBYTE oldStatus)
{
	CHECK_DROID(psDroid);

	// nothing to do if the droid is stopped
	if (moveDroidStopped(psDroid, moveSpeed))
	{
		if (psDroid->animationEvent == ANIM_EVENT_ACTIVE)
		{
			resetObjectAnimationState(psDroid);
		}
		return;
	}

	if (psDroid->animationEvent == ANIM_EVENT_NONE)
	{
		psDroid->timeAnimationStarted = gameTime;
		psDroid->animationEvent = ANIM_EVENT_ACTIVE;
	}

	/* use baba person movement */
	moveUpdatePersonModel(psDroid, modGaitAccel(psDroid, moveSpeed), moveDir);   // MOD (22:33): Mechs laufen langsam an

	psDroid->rot.pitch = 0;
	psDroid->rot.roll  = 0;
}

static void moveDescending(DROID *psDroid)
{
	int32_t iMapHeight = map_Height(gameWorld.map, psDroid->pos.x, psDroid->pos.y);

	psDroid->sMove.speed = 0;

	if (psDroid->pos.z > iMapHeight)
	{
		/* descending */
		psDroid->sMove.iVertSpeed = (SWORD) - VTOL_VERTICAL_SPEED_OLD;
	}
	else
	{
		/* on floor - stop */
		psDroid->pos.z = iMapHeight;
		psDroid->sMove.iVertSpeed = 0;

		/* reset move state */
		psDroid->sMove.Status = MOVEINACTIVE;

		/* conform to terrain */
		updateDroidOrientation(psDroid, gameWorld.map);
	}
}


bool moveCheckDroidMovingAndVisible(void *psObj)
{
	DROID	*psDroid = (DROID *)psObj;

	if (psDroid == nullptr)
	{
		return false;
	}

	/* check for dead, not moving or invisible to player */
	if (psDroid->died || moveDroidStopped(psDroid, 0) ||
	    (psDroid->isTransporter() && psDroid->order.type == DORDER_NONE) ||
	    !(psDroid->visibleForLocalDisplay()))
	{
		psDroid->iAudioID = NO_SOUND;
		return false;
	}

	return true;
}


// MOD (Wunsch 17.11. 15:34): "Motor- und Kettengeraeusche bei mittleren und schweren Panzern ... gilt fuer alle mittleren und schweren
// Ruempfe." Ketten-/Halbkettenfahrzeuge mit mittlerem oder schwerem Rumpf spielen statt des duennen tread.ogg eigene Toene (tanksnd.py:
// Diesel aus echten Aufnahmen + Kettenrasseln): Anlassen, Fahrschleife, Auslaufen. Fehlen die Dateien, bleibt alles wie im Original.
enum ModTankSnd { MTS_MOVE, MTS_START, MTS_STOP };
static int modTankTrack(const DROID *psDroid, ModTankSnd kind)
{
	const PROPULSION_STATS *psProp = psDroid->getPropulsionStats();
	const BODY_STATS *psBody = psDroid->getBodyStats();
	if (psProp == nullptr || psBody == nullptr || psDroid->isTransporter() || psDroid->isVtol() || psDroid->isCyborg()
	    || psDroid->droidType == DROID_PERSON || psBody->size < SIZE_MEDIUM || psBody->size >= SIZE_NUM)
	{
		return NO_SOUND;
	}
	const bool trk = psProp->propulsionType == PROPULSION_TYPE_TRACKED;
	if (!trk && psProp->propulsionType != PROPULSION_TYPE_HALF_TRACKED)
	{
		return NO_SOUND;
	}
	const int heavy = psBody->size >= SIZE_HEAVY ? 1 : 0;
	static int s_ids[2][4] = {{-2, -2, -2, -2}, {-2, -2, -2, -2}};   // [mittel/schwer][Fahrt Ketten, Fahrt Halbketten, Start, Stopp]
	const int slot = kind == MTS_MOVE ? (trk ? 0 : 1) : (kind == MTS_START ? 2 : 3);
	int &id = s_ids[heavy][slot];
	if (id == -2)
	{
		static const char *const kSuffix[4] = {"trk_move", "ht_move", "start", "stop"};
		char fn[40];
		snprintf(fn, sizeof(fn), "tank_%s_%s.ogg", heavy ? "h" : "m", kSuffix[slot]);
		id = audio_GetTrackID(fn);
		if (id < 0)
		{
			id = -1;
		}
	}
	return id >= 0 ? id : NO_SOUND;
}

static void movePlayDroidMoveAudio(DROID *psDroid)
{
	SDWORD				iAudioID = NO_SOUND;
	PROPULSION_TYPES	*psPropType;
	UBYTE				iPropType = 0;

	ASSERT_OR_RETURN(, psDroid != nullptr, "Unit pointer invalid");

	if ((psDroid != nullptr) &&
	    (psDroid->visibleForLocalDisplay()))
	{
		PROPULSION_STATS *psPropStats = psDroid->getPropulsionStats();
		ASSERT_OR_RETURN(, psPropStats != nullptr, "Invalid propulsion stats pointer");
		iPropType = psPropStats->propulsionType;
		psPropType = &asPropulsionTypes[iPropType];

		/* play specific wheeled and transporter or stats-specified noises */
		if (modTankTrack(psDroid, MTS_MOVE) != NO_SOUND)   // MOD: Motor + Ketten (mittlere/schwere Ruempfe)
		{
			iAudioID = modTankTrack(psDroid, MTS_MOVE);
		}
		else if (iPropType == PROPULSION_TYPE_WHEELED && psDroid->droidType != DROID_CONSTRUCT)
		{
			iAudioID = ID_SOUND_TREAD;
		}
		else if (psDroid->isTransporter())
		{
			iAudioID = ID_SOUND_BLIMP_FLIGHT;
		}
		else if (iPropType == PROPULSION_TYPE_LEGGED && psDroid->isCyborg() && psPropType->moveID == NO_SOUND)
		{
			iAudioID = ID_SOUND_CYBORG_MOVE;
		}
		else
		{
			iAudioID = psPropType->moveID;
		}

		if (iAudioID != NO_SOUND)
		{
			if (audio_PlayObjDynamicTrack(psDroid, iAudioID,
			                              moveCheckDroidMovingAndVisible))
			{
				psDroid->iAudioID = iAudioID;
			}
		}
	}
}


static bool moveDroidStartCallback(void *psObj)
{
	DROID *psDroid = (DROID *)psObj;

	if (psDroid == nullptr)
	{
		return false;
	}

	movePlayDroidMoveAudio(psDroid);

	return true;
}


static void movePlayAudio(DROID *psDroid, bool bStarted, bool bStoppedBefore, SDWORD iMoveSpeed)
{
	UBYTE				propType;
	PROPULSION_STATS	*psPropStats;
	PROPULSION_TYPES	*psPropType;
	bool				bStoppedNow;
	SDWORD				iAudioID = NO_SOUND;
	AUDIO_CALLBACK		pAudioCallback = nullptr;

	/* get prop stats */
	psPropStats = psDroid->getPropulsionStats();
	ASSERT_OR_RETURN(, psPropStats != nullptr, "Invalid propulsion stats pointer");
	propType = psPropStats->propulsionType;
	psPropType = &asPropulsionTypes[propType];

	/* get current droid motion status */
	bStoppedNow = moveDroidStopped(psDroid, iMoveSpeed);

	if (bStarted && modTankTrack(psDroid, MTS_START) != NO_SOUND)
	{
		// MOD: Panzer lassen den Motor an, danach laeuft die Fahrschleife (Rueckruf wie bei den Original-Starttoenen)
		iAudioID = modTankTrack(psDroid, MTS_START);
		pAudioCallback = moveDroidStartCallback;
	}
	else if (!bStarted && !bStoppedBefore && bStoppedNow && modTankTrack(psDroid, MTS_STOP) != NO_SOUND)
	{
		iAudioID = modTankTrack(psDroid, MTS_STOP);   // MOD: Motor laeuft aus
	}
	else if (bStarted)
	{
		/* play start audio */
		if ((propType == PROPULSION_TYPE_WHEELED && psDroid->droidType != DROID_CONSTRUCT)
		    || psPropType->startID == NO_SOUND)
		{
			movePlayDroidMoveAudio(psDroid);
			return;
		}
		else if (psDroid->isTransporter())
		{
			iAudioID = ID_SOUND_BLIMP_TAKE_OFF;
		}
		else
		{
			iAudioID = psPropType->startID;
		}

		pAudioCallback = moveDroidStartCallback;
	}
	else if (!bStoppedBefore && bStoppedNow &&
	         (psPropType->shutDownID != NO_SOUND))
	{
		/* play stop audio */
		if (psDroid->isTransporter())
		{
			iAudioID = ID_SOUND_BLIMP_LAND;
		}
		else if (propType != PROPULSION_TYPE_WHEELED || psDroid->droidType == DROID_CONSTRUCT)
		{
			iAudioID = psPropType->shutDownID;
		}
	}
	else if (!bStoppedBefore && !bStoppedNow && psDroid->iAudioID == NO_SOUND)
	{
		/* play move audio */
		movePlayDroidMoveAudio(psDroid);
		return;
	}

	if ((iAudioID != NO_SOUND) &&
	    (psDroid->visibleForLocalDisplay()))
	{
		if (audio_PlayObjDynamicTrack(psDroid, iAudioID,
		                              pAudioCallback))
		{
			psDroid->iAudioID = iAudioID;
		}
	}
}


static bool pickupOilDrum(int toPlayer, int fromPlayer)
{
	unsigned int power = OILDRUM_POWER;

	if (!bMultiPlayer && !bInTutorial)
	{
		// Let Beta and Gamma campaign oil drums give a little more power
		if (getCampaignNumber() == 2)
		{
			power = OILDRUM_POWER + (OILDRUM_POWER / 2);
		}
		else if (getCampaignNumber() == 3)
		{
			power = OILDRUM_POWER * 2;
		}
	}

	addPower(toPlayer, power);  // give power

	if (toPlayer == selectedPlayer)
	{
		CONPRINTF(_("You found %u power in an oil drum."), power);
	}

	return true;
}

// called when a droid moves to a new tile.
// use to pick up oil, etc..
static void checkLocalFeatures(DROID *psDroid)
{
	// NOTE: Why not do this for AI units also?
	if ((!isHumanPlayer(psDroid->player) && psDroid->order.type != DORDER_RECOVER) || psDroid->isVtol() || psDroid->isTransporter())  // VTOLs or transporters can't pick up features!
	{
		return;
	}

	// scan the neighbours
#define DROIDDIST ((DIST_TILE*5)/2)
	constexpr int MAX_PICKUP_DISTANCE = (DIST_TILE / 2);
	for (BASE_OBJECT *psObj : gridStartIterate(psDroid->pos.x, psDroid->pos.y, DROIDDIST))
	{
		bool pickedUp = false;

		if (psObj->type == OBJ_FEATURE && !psObj->died)
		{
			if (std::abs(psDroid->pos.z - psObj->pos.z) > MAX_PICKUP_DISTANCE)
			{
				continue; // Don't pickup if height difference is more than half of a tile.
			}
			if (modrecover::blocksPickup(static_cast<FEATURE *>(psObj), psDroid))
			{
				continue; // MOD: Turm-Teile nehmen nur Bergungseinheiten (Bau-/Reparaturfahrzeuge) mit
			}

			switch (((FEATURE *)psObj)->psStats->subType)
			{
			case FEAT_OIL_DRUM:
				pickedUp = modrecover::onPickup(static_cast<FEATURE *>(psObj), psDroid)   // MOD (16.11.): geborgener Turm
				           || modsalvage::onPickup(static_cast<FEATURE *>(psObj), psDroid->player)   // MOD: Beute-Teile (Combots) statt Oelfass-Energie
				           || pickupOilDrum(psDroid->player, psObj->player);
				triggerEventPickup((FEATURE *)psObj, psDroid);
				break;
			case FEAT_GEN_ARTE:
				pickedUp = pickupArtefact(psDroid->player, psObj->player);
				triggerEventPickup((FEATURE *)psObj, psDroid);
				break;
			default:
				break;
			}
		}

		if (!pickedUp)
		{
			// Object is not a living oil drum or artefact.
			continue;
		}

		turnOffMultiMsg(true);
		removeFeature((FEATURE *)psObj, gameWorld);  // remove artifact+.
		turnOffMultiMsg(false);
	}
}


static bool droidMovingToWork(const DROID *psDroid)
{
	switch (psDroid->action)
	{
	case DACTION_MOVETOBUILD:
	case DACTION_MOVETODEMOLISH:
	case DACTION_MOVETOREPAIR:
	case DACTION_MOVETORESTORE:
	case DACTION_MOVETODROIDREPAIR:
		return true;
	default:
		return false;
	}
}


/* Frame update for the movement of a tracked droid */
void moveUpdateDroid(DROID *psDroid)
{
	WZ_PERF_SCOPE(T_moveUpdateDroid);
	UDWORD				oldx, oldy;
	UBYTE				oldStatus = psDroid->sMove.Status;
	SDWORD				moveSpeed;
	uint16_t			moveDir;
	PROPULSION_STATS	*psPropStats;
	Vector3i 			pos(0, 0, 0);
	bool				bStarted = false, bStopped;

	CHECK_DROID(psDroid);

	psPropStats = psDroid->getPropulsionStats();
	ASSERT_OR_RETURN(, psPropStats != nullptr, "Invalid propulsion stats pointer");

	// If the droid has been attacked by an EMP weapon, it is temporarily disabled
	if (psDroid->lastHitWeapon == WSC_EMP)
	{
		if (gameTime - psDroid->timeLastHit < EMP_DISABLE_TIME)
		{
			// Get out without updating
			return;
		}
	}

	if (modrail::isTrain(psDroid))
	{
		modrail::updateTrain(psDroid);   // MOD (21.11.): Zug faehrt entlang der Schienen (Lok bewegt den ganzen Zug)
		return;
	}
	if (modburrow::tunnelDrive(psDroid))
	{
		return;   // MOD (11.12.): Grabepanzer graebt frei durchs Blockvolumen (Lage setzt modburrow)
	}

	// Run the blocked watchdog before this update's movement as well as after it, so a block whose time
	// has already run out reroutes the droid before it moves.
	// NOTE: gameTime is fixed for the whole update, so this call is the first to see the block time run
	// out, and its timeout clears the bump clock (the check at the end of the update then sees no bump).
	if (psPropStats->propulsionType != PROPULSION_TYPE_LIFT && moveBlocked(psDroid))
	{
		objTrace(psDroid->id, "status: id %d blocked", (int)psDroid->id);
		psDroid->sMove.Status = MOVETURN;
		if (g_moveMetrics)
		{
			g_moveMetrics->giveUpsApplied++;
		}
	}

	/* save current motion status of droid */
	bStopped = moveDroidStopped(psDroid, 0);

	moveSpeed = 0;
	moveDir = psDroid->rot.direction;

	switch (psDroid->sMove.Status)
	{
	case MOVEINACTIVE:
		if (psDroid->animationEvent == ANIM_EVENT_ACTIVE)
		{
			resetObjectAnimationState(psDroid);
		}
		if (bStopped)
		{
			if (psDroid->sMove.psFormation && (psDroid->sMove.pathIndex == (int)psDroid->sMove.asPath.size()))
			{
				// Remove from formation - NOTE: This differs from the original formation logic
				formationLeave(psDroid->sMove.psFormation, psDroid);
				psDroid->sMove.psFormation = nullptr;
			}
		}
		break;
	case MOVESHUFFLE:
		if (moveReachedWayPoint(psDroid) || (psDroid->sMove.shuffleStart + MOVE_SHUFFLETIME) < gameTime)
		{
			if (psPropStats->propulsionType == PROPULSION_TYPE_LIFT)
			{
				psDroid->sMove.Status = MOVEHOVER;
			}
			else
			{
				psDroid->sMove.Status = MOVEINACTIVE;
			}
		}
		else
		{
			// Calculate a target vector
			moveDir = moveGetDirection(psDroid);

			moveSpeed = moveCalcDroidSpeed(psDroid);
		}
		break;
	case MOVEWAITROUTE:
		moveDroidTo(psDroid, psDroid->sMove.destination.x, psDroid->sMove.destination.y);
		moveSpeed = MAX(0, psDroid->sMove.speed - 1);
		if (psDroid->sMove.Status != MOVENAVIGATE)
		{
			break;
		}
		// fallthrough
	case MOVENAVIGATE:
		// Get the next control point
		if (!moveNextTarget(psDroid))
		{
			// No more waypoints - finish
			if (psPropStats->propulsionType == PROPULSION_TYPE_LIFT)
			{
				psDroid->sMove.Status = MOVEHOVER;
			}
			else
			{
				psDroid->sMove.Status = MOVEINACTIVE;
			}
			break;
		}

		if (psDroid->isVtol())
		{
			psDroid->rot.pitch = 0;
		}

		psDroid->sMove.Status = MOVEPOINTTOPOINT;
		psDroid->sMove.bumpTime = 0;
		moveSpeed = MAX(0, psDroid->sMove.speed - 1);

		/* save started status for movePlayAudio */
		if (psDroid->sMove.speed == 0)
		{
			bStarted = true;
		}
		// fallthrough
	case MOVEPOINTTOPOINT:
	case MOVEPAUSE:
		// moving between two way points
		if (psDroid->sMove.asPath.size() == 0)
		{
			debug(LOG_WARNING, "No path to follow, but psDroid->sMove.Status = %d", psDroid->sMove.Status);
		}

		// Get the best control point.
		if (psDroid->sMove.asPath.size() == 0 || !moveBestTarget(psDroid))
		{
			// Got stuck somewhere, can't find the path.
			if (moveRouteRetryDue(psDroid))
			{
				moveDroidTo(psDroid, psDroid->sMove.destination.x, psDroid->sMove.destination.y);
			}
		}
		else
		{
			// The droid is moving again, so the next failure starts a fresh episode.
			psDroid->sMove.routeRetryUntil = 0;
			psDroid->sMove.routeRetryStreak = 0;
		}

		// See if the target point has been reached
		if (moveReachedWayPoint(psDroid))
		{
			// Got there - move onto the next waypoint
			if (!moveNextTarget(psDroid))
			{
				// No more waypoints - finish
				if (psPropStats->propulsionType == PROPULSION_TYPE_LIFT)
				{
					// check the location for vtols
					Vector2i tar = psDroid->pos.xy();
					if (psDroid->order.type != DORDER_PATROL && psDroid->order.type != DORDER_CIRCLE  // Not doing an order which means we never land (which means we might want to land).
					    && psDroid->action != DACTION_MOVETOREARM && psDroid->action != DACTION_MOVETOREARMPOINT
					    && actionVTOLLandingPos(psDroid, &tar)  // Can find a sensible place to land.
					    && map_coord(tar) != map_coord(psDroid->sMove.destination))  // We're not at the right place to land.
					{
						psDroid->sMove.destination = tar;
						moveDroidTo(psDroid, psDroid->sMove.destination.x, psDroid->sMove.destination.y);
					}
					else
					{
						psDroid->sMove.Status = MOVEHOVER;
					}
				}
				else
				{
					psDroid->sMove.Status = MOVETURN;
				}
				objTrace(psDroid->id, "Arrived at destination!");
				break;
			}
		}

		if (psDroid->sMove.psFormation && (psDroid->sMove.pathIndex == (int)psDroid->sMove.asPath.size()))
		{
			// TODO: What this *used* to do was essentially:
//			SDWORD	fx, fy;
//			if (formationGetPos(psDroid->sMove.psFormation, psDroid, &fx,&fy,true))
//			{
//				psDroid->sMove.target = Vector2i(fx, fy);
//				moveCalcBoundary(psDroid);
//				// See: https://github.com/Warzone2100/warzone2100/commit/4bbd0e9b5fb972d4049456a9c89c3caf2829c4a0#diff-a3ba5fb329c14069f6d815e17db0ac6144cc42aca71effe59d026ddc9278d800
//				// which removed boundary vectors (which would have picked up this target change via moveCalcBoundary?)
//			}
		}

		moveDir = moveGetDirection(psDroid);
		moveSpeed = moveCalcDroidSpeed(psDroid);

		// A droid held by the corridor layer keeps its bump clock running for
		// the watchdog grace, but must not pause-shuffle off it, that would
		// stop-start the whole waiting queue or pocket in lockstep.
		if (psDroid->sMove.bumpTime != 0 && pathfindingCorridorLanesEnabled()
		    && corridorHold(gameWorld, psDroid) != CORRIDOR_HOLD_NONE)
		{
			if (psDroid->sMove.Status == MOVEPAUSE)
			{
				psDroid->sMove.Status = MOVEPOINTTOPOINT;
			}
		}
		else if ((psDroid->sMove.bumpTime != 0) &&
		    (psDroid->sMove.pauseTime + psDroid->sMove.bumpTime + BLOCK_PAUSETIME < gameTime))
		{
			if (psDroid->sMove.Status == MOVEPOINTTOPOINT)
			{
				psDroid->sMove.Status = MOVEPAUSE;
			}
			else
			{
				psDroid->sMove.Status = MOVEPOINTTOPOINT;
			}
			psDroid->sMove.pauseTime = (UWORD)(gameTime - psDroid->sMove.bumpTime);
		}

		// MOD (21.11.): Pause ohne laufende Uhr = niemand weckt die Einheit mehr -> weiterfahren
		if (psDroid->sMove.Status == MOVEPAUSE && psDroid->sMove.bumpTime == 0)
		{
			psDroid->sMove.Status = MOVEPOINTTOPOINT;
		}
		if ((psDroid->sMove.Status == MOVEPAUSE) &&
		    (psDroid->sMove.bumpTime != 0) &&
		    (psDroid->sMove.lastBump > psDroid->sMove.pauseTime) &&
		    (psDroid->sMove.lastBump + psDroid->sMove.bumpTime + BLOCK_PAUSERELEASE < gameTime))
		{
			psDroid->sMove.Status = MOVEPOINTTOPOINT;
		}

		break;
	case MOVETURN:
		// Turn the droid to it's final facing
		// MOD (06.12.): Verbandsbefehl - Front-Richtung aus dem Befehl (auch fuer eine einzelne Einheit, Rechtsklick-Ziehen)
		if ((psDroid->order.type == DORDER_MOVE || psDroid->order.type == DORDER_SCOUT) && psDroid->order.pos2 != Vector2i(0, 0)
		    && psDroid->rot.direction != psDroid->order.direction)
		{
			moveSpeed = 0;
			moveDir = psDroid->order.direction;
		}
		else if (psDroid->sMove.psFormation
					&& psDroid->sMove.psFormation->refCount > 1
					&& psDroid->rot.direction != psDroid->sMove.psFormation->direction)
		{
			moveSpeed = 0;
			moveDir = psDroid->sMove.psFormation->direction;
		}
		else
		{
			if (psPropStats->propulsionType == PROPULSION_TYPE_LIFT)
			{
				psDroid->sMove.Status = MOVEPOINTTOPOINT;
			}
			else
			{
				psDroid->sMove.Status = MOVEINACTIVE;
			}
		}
		break;
	case MOVETURNTOTARGET:
		moveSpeed = 0;
		moveDir = iAtan2(psDroid->sMove.target - psDroid->pos.xy());
		break;
	case MOVEHOVER:
		moveDescending(psDroid);
		break;

	default:
		ASSERT(false, "unknown move state");
		return;
		break;
	}

	// A droid queued at a corridor slows into its place in the file and waits
	// there, resuming on its own as the queue rolls forward. It keeps its
	// facing throughout.
	if (pathfindingCorridorLanesEnabled())
	{
		moveSpeed = corridorQueueSpeed(gameWorld, psDroid, moveSpeed);
	}

	// MOD (17.11. 19:45): Panzer lassen erst den Motor an (Startgeraeusch, Rumpf schuettelt sich) und fahren dann los
	bool modEngineStarting = false;
	if (psDroid->droidType != DROID_PERSON && !psDroid->isCyborg() && psPropStats->propulsionType != PROPULSION_TYPE_LIFT
	    && !modfacing::isDriving(psDroid)   // (27.11.) per Tasten gefahren: sofort los, kein Anlassen
	    && modinertia::holdStart(psDroid, bStarted))
	{
		modEngineStarting = true;
		moveSpeed = 0;
	}

	// The blocked watchdog only runs from a bump, which a droid held still by the turn-rate limiter never
	// gets. Start a bump clock for a droid moving to work that has made no progress for STILL_BUMP_TIME.
	if (pathfindingStillBumpEnabled() && psDroid->sMove.Status == MOVEPOINTTOPOINT && moveSpeed > 0
	    && psDroid->sMove.bumpTime == 0 && droidMovingToWork(psDroid)
	    && psPropStats->propulsionType != PROPULSION_TYPE_LIFT)
	{
		const Vector2i d = psDroid->pos.xy() - psDroid->sMove.stillPos;
		if (psDroid->sMove.stillSince == 0 || dot(d, d) > STILL_DIST * STILL_DIST)
		{
			psDroid->sMove.stillPos = psDroid->pos.xy();
			psDroid->sMove.stillSince = gameTime;
		}
		else if (gameTime - psDroid->sMove.stillSince > STILL_BUMP_TIME)
		{
			objTrace(psDroid->id, "standing still with no bump clock, starting one");
			psDroid->sMove.bumpTime = gameTime;
			psDroid->sMove.lastBump = 0;
			psDroid->sMove.pauseTime = 0;
			psDroid->sMove.bumpPos = psDroid->pos;
			psDroid->sMove.bumpDir = psDroid->rot.direction;
			psDroid->sMove.stillSince = 0;
			if (g_moveMetrics)
			{
				g_moveMetrics->stillBumps++;
			}
		}
	}
	else
	{
		psDroid->sMove.stillSince = 0;
	}

	// Update the movement model for the droid
	oldx = psDroid->pos.x;
	oldy = psDroid->pos.y;

	if (psDroid->droidType == DROID_PERSON)
	{
		moveUpdatePersonModel(psDroid, modarty::halted(psDroid) ? 0 : moveSpeed, moveDir);   // MOD (22:33): Steilfeuer - steht
	}
	else if (psDroid->isCyborg())
	{
		if (modgdiart::halted(psDroid) || modarty::halted(psDroid))
		{
			// MOD (18.11.): GDI Juggernaut verankert / faehrt ein - steht still, Beine in Ruhe (kein Laufen auf der Stelle)
			// (19.11. 22:04) ebenso der Battle Mech im Steilfeuermodus
			psDroid->sMove.speed = 0;
			if (psDroid->animationEvent == ANIM_EVENT_ACTIVE) { resetObjectAnimationState(psDroid); }
		}
		else
		{
			moveUpdateCyborgModel(psDroid, moveSpeed, moveDir, oldStatus);
		}
	}
	else if (psPropStats->propulsionType == PROPULSION_TYPE_LIFT)
	{
		moveUpdateVtolModel(psDroid, moveSpeed, moveDir);
	}
	else
	{
		if (modtankguns::halted(psDroid)) { moveSpeed = 0; }   // MOD (17.11.): Feuerhalt der Panzer
		if (modarty::halted(psDroid)) { moveSpeed = 0; psDroid->sMove.speed = 0; }   // MOD (19.11. 19:43): im Steilfeuermodus steht der Panzer
		if (modicbm::telHalted(psDroid)) { moveSpeed = 0; psDroid->sMove.speed = 0; }   // MOD (18.11.): Atomraketen-Werfer steht auf Stuetzen
		if (modmines::flailing(psDroid)) { moveSpeed = moveSpeed * 7 / 10; }   // MOD (17.11. 20:06): mit drehender Walze nur langsam
		if (!modEngineStarting) { moveUpdateGroundModel(psDroid, moveSpeed, moveDir); }   // MOD: waehrend des Anlassens steht er still
		if (!modEngineStarting && psPropStats->hoverHeight > 0) { psDroid->pos.z += psPropStats->hoverHeight; }   // MOD: Schwebe-Antrieb (MF-Hoverjet) schwebt ueber dem Boden
		if (psPropStats->propulsionType == PROPULSION_TYPE_LEGGED) { modduel::updateLeggedAnimation(psDroid, moveSpeed); } // MOD
	}

	const bool movedTile = map_coord(oldx) != map_coord(psDroid->pos.x) || map_coord(oldy) != map_coord(psDroid->pos.y);
	// The tile coverage depends on the tile, and for lift propulsion on the height band (see visTilesUpdate)
	if (movedTile || (psPropStats->propulsionType == PROPULSION_TYPE_LIFT && visLiftHeightBand(psDroid) != psDroid->visOriginBand))
	{
		visTilesUpdate((BASE_OBJECT *)psDroid, gameWorld.map);
	}
	if (movedTile)
	{
		// object moved from one tile to next, check to see if droid is near stuff.(oil)
		checkLocalFeatures(psDroid);

		triggerEventDroidMoved(psDroid, oldx, oldy);
	}

	// See if it's got blocked
	if ((psPropStats->propulsionType != PROPULSION_TYPE_LIFT) && moveBlocked(psDroid))
	{
		objTrace(psDroid->id, "status: id %d blocked", (int)psDroid->id);
		psDroid->sMove.Status = MOVETURN;
		if (g_moveMetrics)
		{
			g_moveMetrics->giveUpsApplied++;
		}
	}

//	// If were in drive mode and the droid is a follower then stop it when it gets within
//	// range of the driver.
//	if(driveIsFollower(psDroid)) {
//		if(DoFollowRangeCheck) {
//			if(driveInDriverRange(psDroid)) {
//				psDroid->sMove.Status = MOVEINACTIVE;
////				ClearFollowRangeCheck = true;
//			} else {
//				AllInRange = false;
//			}
//		}
//	}

	/* If it's sitting in water then it's got to go with the flow! */
	if (worldOnMap(gameWorld.map, psDroid->pos.x, psDroid->pos.y) && terrainType(mapTile(gameWorld.map, map_coord(psDroid->pos.x), map_coord(psDroid->pos.y))) == TER_WATER)
	{
		updateDroidOrientation(psDroid, gameWorld.map);
	}

	if (psDroid->sMove.Status == MOVETURNTOTARGET && psDroid->rot.direction == moveDir)
	{
		if (psPropStats->propulsionType == PROPULSION_TYPE_LIFT)
		{
			psDroid->sMove.Status = MOVEPOINTTOPOINT;
		}
		else
		{
			psDroid->sMove.Status = MOVEINACTIVE;
		}
		objTrace(psDroid->id, "MOVETURNTOTARGET complete");
	}

	if (psDroid->periodicalDamageStart != 0 && psDroid->droidType != DROID_PERSON && psDroid->visibleForLocalDisplay()) // display-only check for adding effect
	{
		pos.x = psDroid->pos.x + (18 - rand() % 36);
		pos.z = psDroid->pos.y + (18 - rand() % 36);
		pos.y = psDroid->pos.z + (psDroid->sDisplay.imd->max.y / 3);
		addEffect(&pos, EFFECT_EXPLOSION, EXPLOSION_TYPE_SMALL, false, nullptr, 0, gameTime - deltaGameTime + 1);
	}

	movePlayAudio(psDroid, bStarted, bStopped, moveSpeed);
	ASSERT(droidOnMap(psDroid), "%s moved off map (%u, %u)->(%u, %u)", droidGetName(psDroid), oldx, oldy, (UDWORD)psDroid->pos.x, (UDWORD)psDroid->pos.y);
	CHECK_DROID(psDroid);
}
