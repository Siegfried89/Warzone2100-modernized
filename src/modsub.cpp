// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (05.12.): U-Boote - siehe modsub.h
#include "modsub.h"

#include <vector>
#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "droid.h"
#include "stats.h"

namespace modsub
{
namespace
{
std::vector<bool> s_sub;   // je Antrieb (Index in asPropulsionStats)
}

void resetProps(size_t count) { s_sub.assign(count, false); }

void setSubmarine(size_t propIndex, bool submarine)
{
	if (propIndex >= s_sub.size()) { s_sub.resize(propIndex + 1, false); }
	s_sub[propIndex] = submarine;
}

bool isSubmarineProp(const PROPULSION_STATS *p)
{
	if (p == nullptr || asPropulsionStats.empty() || p < asPropulsionStats.data() || p >= asPropulsionStats.data() + asPropulsionStats.size()) { return false; }
	const size_t i = static_cast<size_t>(p - asPropulsionStats.data());
	return i < s_sub.size() && s_sub[i];
}

bool isSubmarine(const DROID *d)
{
	return d != nullptr && d->asBits[COMP_PROPULSION] != 0 && isSubmarineProp(d->getPropulsionStats());
}

bool submerged(const DROID *d)
{
	if (!isSubmarine(d)) { return false; }
	for (unsigned w = 0; w < d->numWeaps; ++w)
	{
		if (d->asWeaps[w].lastFired != 0 && gameTime - d->asWeaps[w].lastFired < REVEAL_MS) { return false; }
	}
	return true;
}
}
