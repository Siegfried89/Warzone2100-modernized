// SPDX-License-Identifier: GPL-2.0-or-later
#include "modunitlimit.h"

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "structure.h"

#include <algorithm>

namespace modunitlimit
{
namespace
{
int s_chosen = 500;    // Standard wie Supreme Commander
int s_pending = 0;     // beim naechsten Spielschritt eintragen (0 = nichts)
}

int chosen() { return s_chosen; }
void choose(int units) { s_chosen = std::clamp(units, 50, 1000); }

void startGame(bool fromSkirmishMenu)
{
	s_pending = fromSkirmishMenu ? s_chosen : 0;
}

void tick()
{
	if (s_pending <= 0 || gameTime == 0) { return; }
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		setMaxDroids(p, s_pending);
	}
	debug(LOG_INFO, "MOD: Einheiten je Spieler %d", s_pending);
	s_pending = 0;
}
}
