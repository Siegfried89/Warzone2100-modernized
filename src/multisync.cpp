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
 * MultiSync.c
 *
 * synching issues
 * This file handles the constant backstream of net info, checking that recvd info
 * is concurrent with the local world, and correcting as required. Magic happens here.
 *
 * All conflicts due to non-guaranteed messaging are detected/resolved here.
 *
 * Alex Lee, pumpkin Studios, bath.
 */

#include "lib/framework/frame.h"
#include "lib/framework/input.h"
#include "lib/gamelib/gtime.h"
#include "lib/netplay/netplay.h"
#include "multiplay.h"
#include "main.h"								// for gamemode
#include "multistat.h"
#include "multirecv.h"
#include "stdinreader.h"
#include "multilobbycommands.h"

#include <array>

#include <nonstd/optional.hpp>
using nonstd::optional;
using nonstd::nullopt;

// ////////////////////////////////////////////////////////////////////////////
// function definitions




// ////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////
// Score
// We use setMultiStats() to broadcast the score when needed.
bool sendScoreCheck()
{
	if (game.blindMode != BLIND_MODE::NONE)
	{
		// no-op in blind mode
		return false;
	}
	// Broadcast any changes in other players, but not in FRONTEND!!!
	// Detection for this no longer uses title mode, but instead game mode, because that makes more sense
	if (GetGameMode() == GS_NORMAL)
	{
		uint8_t			i;

		for (i = 0; i < MAX_CONNECTED_PLAYERS; i++)
		{
			// Host controls AI's scores + his own...
			if (myResponsibility(i))
			{
				// Send score to everyone else
				sendMultiStatsScoreUpdates(i);
			}
		}
	}

	return true;
}

