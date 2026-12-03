// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 03.12. 18:51, Punkt 24): "Im WASD-Modus soll man wie in World of Warcraft die einzelnen Waffen selber ausloesen koennen.
// Also Knoepfe mit 1, 2, 3, 4 ... und deren jeweiligen Ladebalken dazu. Dass man quasi selber einen Shooter spielt. Und das bei jeder
// Einheit, die es gibt."
//  - In der Verfolgerkamera (eigene Einheit) feuern die Zifferntasten 1..N die Waffen 1..N der Einheit ab (gehalten: Dauerfeuer, sobald
//    nachgeladen) - auf das Ziel unter dem Mauszeiger, sonst auf den Boden dort (Bodenziel wie "Boden beschiessen").
//  - Die gesteuerte Einheit schiesst dann nicht mehr von selbst (nur auf Tastendruck).
//  - Unten in der Mitte eine Waffenleiste: je Waffe ein Feld mit Taste, Name, Ladebalken (Feuerpause bzw. Nachladen der Salve) und Schuss-
//    anzeige der Salve.
// Die Schuesse laufen im Spielschritt (tick) ueber die normale Feuer-Technik (Reichweite, Sicht, Nachladen, Munition).
#pragma once

struct DROID;

namespace modwasdfire
{
/// eigene Einheit in der Verfolgerkamera (oder nullptr)
DROID *controlled();
/// Zifferntaste n (1..9) gedrueckt: im WASD-Modus Waffe n abfeuern; true = Taste verbraucht (keine Gruppenwahl)
bool handleKey(unsigned n);
/// Spielschritt: anstehende Schuesse
void tick();
/// ai.cpp: die gesteuerte Einheit sucht sich keine Ziele selbst
bool suppressAuto(const DROID *psDroid);
/// 2D-Anzeige: Waffenleiste
void drawBar();
void reset();
}
