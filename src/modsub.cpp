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
std::vector<bool> s_torp;  // je Waffe (Index in asWeaponStats)
}

void resetWeapons(size_t count) { s_torp.assign(count, false); }

void setTorpedo(size_t weaponIndex, bool torpedo)
{
	if (weaponIndex >= s_torp.size()) { s_torp.resize(weaponIndex + 1, false); }
	s_torp[weaponIndex] = torpedo;
}

bool isTorpedo(const WEAPON_STATS *w)
{
	if (w == nullptr || asWeaponStats.empty() || w < asWeaponStats.data() || w >= asWeaponStats.data() + asWeaponStats.size()) { return false; }
	const size_t i = static_cast<size_t>(w - asWeaponStats.data());
	return i < s_torp.size() && s_torp[i];
}

bool torpedoRuleAllows(const WEAPON_STATS *w, const BASE_OBJECT *target)
{
	if (target == nullptr) { return true; }
	const DROID *td = target->type == OBJ_DROID ? static_cast<const DROID *>(target) : nullptr;
	const bool naval = td != nullptr && td->asBits[COMP_PROPULSION] != 0 && td->getPropulsionStats()->propulsionType == PROPULSION_TYPE_PROPELLOR;
	if (isTorpedo(w)) { return naval; }            // Torpedo: nur Schiffe und U-Boote
	return !(td != nullptr && submerged(td));       // getauchtes U-Boot: nur Torpedos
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
