// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 04.12. 19:49 "Brauche unter TEST (im Tutorial-Reiter) eine einfache Testmap mit NICHTS drauf, und hell - zum Zeigen, was ich
// fuer Templates fuer dich im Sinn habe (ich setze die mit Cheat)"): Knopf "Test" im Tutorial-Menue startet sofort eine leere, helle,
// ebene Karte (Mod-Paket: Sk-Testleer-T1) - nur der Spieler, kein Gegner, alles aufgedeckt, volle Kasse, alle Technik.
#pragma once

#include <string>

namespace modtestmap
{
/// Partie starten (aus dem Tutorial-Menue); false + err bei einem Fehler
bool launch(std::string &err);
/// einmal true, wenn die Partie gerade vorbereitet wurde (Startknopf im Gefechtsmenue automatisch druecken)
bool consumeAutostart();
/// jedes Bild im Spiel: Karte aufdecken, Kasse fuellen
void tick();
/// nach der Partie: true = zurueck ins Tutorial-Menue
bool titleReturn();
/// beim Verlassen der Partie
void shutdown();
}
