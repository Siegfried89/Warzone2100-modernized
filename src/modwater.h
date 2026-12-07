// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 07.12. 00:34 "Wasser wie Supreme Commander ... wir brauchen mehrere Wasservarianten"): Wassersorte der Karte fuer den Wasser-
// Shader (Farbe nach Tiefe: flach -> tief, Himmel im Glanz). 0 Ozean (SupCom-Blau, tuerkises Flachwasser), 1 Tropen (Urlaubs-Tuerkisgruen),
// 2 Nordsee, 3 Gebirgssee, 4 Sumpf, 5 Arktis. Reine Anzeige.
#pragma once

namespace modwater
{
enum Style { OCEAN = 0, TROPICAL = 1, NORTHSEA = 2, MOUNTAINLAKE = 3, SWAMP = 4, ARCTIC = 5, STYLE_COUNT = 6 };
/// Sorte der geladenen Karte (nach Kachelsatz und Karte gewaehlt; Testumgebung: WZ_WATER_STYLE=0..5)
int style();
/// fest vorgeben (-1 = wieder automatisch)
void setStyle(int s);
}
