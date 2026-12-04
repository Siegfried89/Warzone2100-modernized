// SPDX-License-Identifier: GPL-2.0-or-later
//
// MOD (Wunsch 01.12. 14:01 "Energie neu ausbalancieren, damit alles viel schneller geht, eher wie Supreme Commander"):
// schnelleres Spieltempo im Gefecht (und spaeter im Feldzug). Die Story-Kampagne behaelt ihre Werte (Kanon).
// (04.12. "etwas entschleunigen, verdreifachen war zuviel"): Bautrupps bauen 1,5-mal so schnell (vorher 2), Fabriken und Labore arbeiten
// 1,25-mal so schnell (vorher 1,5), alle Energie-Einnahmen 1,25-mal so hoch (vorher 1,5);
// die Startkasse steht im Regel-Skript (data/mp/.../setup/base.js). Alles deterministisch (gleich auf allen Rechnern).

#ifndef __INCLUDED_SRC_MODTEMPO_H__
#define __INCLUDED_SRC_MODTEMPO_H__

#include "multiplay.h"

namespace modtempo
{
/// gilt das schnelle Tempo? Gefecht/Mehrspieler ja, Story-Kampagne nein
inline bool active()
{
	return bMultiPlayer;
}
/// Bautrupps (Baupunkte je Sekunde)
inline unsigned build(unsigned points)
{
	return active() ? points * 3u / 2u : points;
}
/// Fabriken (Produktionspunkte)
inline int production(int points)
{
	return active() ? points * 5 / 4 : points;
}
/// Labore (Forschungspunkte)
inline unsigned research(unsigned points)
{
	return active() ? points * 5u / 4u : points;
}
/// Energie-Einnahmen: Zaehler/Nenner (Festkomma-Rechnung bleibt ganzzahlig)
constexpr int INCOME_NUM = 5;
constexpr int INCOME_DEN = 4;
/// eine Einnahme (Faesser, Solar, Atom, Bergung) im Gefechts-Tempo
inline int income(int amount)
{
	return active() ? amount * INCOME_NUM / INCOME_DEN : amount;
}
}

#endif // __INCLUDED_SRC_MODTEMPO_H__
