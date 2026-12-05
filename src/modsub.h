// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 05.12. 10:57 "neue Einheit: Submarines. Neue Propulsion fuer submarines"): U-Boote.
//
// Ein U-Boot ist ein Schiff (Antriebstyp Propellor, faehrt nur auf Wasser) mit dem Antrieb "Submarine" (propulsion.json:
// "submarine": 1). Es faehrt getaucht: tiefer im Wasser gezeichnet und fuer Gegner nur aus der Naehe (Sonar-Reichweite) zu sehen.
// Nach eigenem Feuern ist es kurz aufgetaucht und dann fuer alle sichtbar, die es in Sichtweite haben.
#pragma once

#include <cstddef>

struct PROPULSION_STATS;
struct WEAPON_STATS;
struct DROID;
struct BASE_OBJECT;

namespace modsub
{
/// Sonar: so nah muss ein Gegner kommen, um ein getauchtes U-Boot zu sehen (Weltkoordinaten, 3 Felder - Nutzer 05.12. 13:20)
constexpr int DETECT_RANGE = 3 * 128;
/// so lange nach dem letzten Schuss aufgetaucht (Spielzeit, ms)
constexpr unsigned REVEAL_MS = 6000;
/// Tauchtiefe beim Zeichnen (Weltkoordinaten unter der Wasseroberflaeche; normale Schiffe: 9)
constexpr int DEPTH = 24;

/// vom Laden der Antriebe: Merkmal "submarine" je Antrieb (Index in asPropulsionStats)
void resetProps(size_t count);
void setSubmarine(size_t propIndex, bool submarine);

/// Antrieb ist ein U-Boot-Antrieb
bool isSubmarineProp(const PROPULSION_STATS *p);
/// Einheit faehrt mit U-Boot-Antrieb
bool isSubmarine(const DROID *d);
/// U-Boot ist gerade getaucht (nicht kurz nach dem eigenen Feuern)
bool submerged(const DROID *d);

// (Nutzer 05.12. 12:17 "Torpedos ... passend unterbringen"): Torpedo-Waffen (weapons.json "torpedo": 1) treffen nur Schiffe und U-Boote;
// ein getauchtes U-Boot ist umgekehrt nur fuer Torpedos ein Ziel
void resetWeapons(size_t count);
void setTorpedo(size_t weaponIndex, bool torpedo);
bool isTorpedo(const WEAPON_STATS *w);
/// darf diese Waffe dieses Ziel beschiessen? (nur die Torpedo-/U-Boot-Regeln)
bool torpedoRuleAllows(const WEAPON_STATS *w, const BASE_OBJECT *target);
}
