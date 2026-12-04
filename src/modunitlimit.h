// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Punkt 22, Nutzer 03.12. "Einheiten-Limit je Zone (nach Tests festlegen); SupCom-Dimensionen anstreben"): Einheiten je Spieler als
// Regel im Gefechtsmenue - 150 (WZ), 300 oder 500 (Supreme Commander, Standard). Leistungstest 04.12. (4 Spieler + 3 Nexus-KIs,
// perfzone): 600 Einheiten ~90 ms Rechenzeit je Spielsekunde, 2000 ~400 ms (ein Kern) - 500 je Spieler geht, 1000 waere zu viel.
// Gilt fuer neue Gefechte aus dem Menue (nicht fuer Herausforderungen/Tests); Spielstaende behalten ihre gespeicherte Grenze.
#pragma once

namespace modunitlimit
{
int chosen();
void choose(int units);
/// beim Start aus dem Gefechtsmenue (fromSkirmishMenu = keine Herausforderung)
void startGame(bool fromSkirmishMenu);
/// jeden Spielschritt: nach den Regel-Skripten (die 150 setzen) die gewaehlte Grenze fuer alle Spieler eintragen
void tick();
}
