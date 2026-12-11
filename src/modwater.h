// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 07.12. 00:34 "Wasser wie Supreme Commander ... wir brauchen mehrere Wasservarianten"): Wassersorte der Karte fuer den Wasser-
// Shader (Farbe nach Tiefe: flach -> tief, Himmel im Glanz). 0 Ozean (SupCom-Blau, tuerkises Flachwasser), 1 Tropen (Urlaubs-Tuerkisgruen),
// 2 Nordsee, 3 Gebirgssee, 4 Sumpf, 5 Arktis. Reine Anzeige.
#pragma once

namespace modwater
{
// (11.12., Nutzer 10.12. 22:26 "wunderschoene Untergrundshader fuer das Wasser verwenden damit sie schoen leuchten"): 6 = Untergrund-See
// (leuchtet tuerkis von innen, funkelnde Kristalle am Grund) - automatisch, wenn der Untergrund angezeigt wird
enum Style { OCEAN = 0, TROPICAL = 1, NORTHSEA = 2, MOUNTAINLAKE = 3, SWAMP = 4, ARCTIC = 5, UNDERGROUND_LAKE = 6, STYLE_COUNT = 7 };
/// Sorte der geladenen Karte (nach Kachelsatz und Karte gewaehlt; Testumgebung: WZ_WATER_STYLE=0..5)
int style();
/// fest vorgeben (-1 = wieder automatisch)
void setStyle(int s);
}
