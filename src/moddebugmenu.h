// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Collapse Protocol, Nutzer 05.12. 23:03/23:04 "Das Debug-/Cheat-Menue muss deutlich einfacher werden ... nur die noetigsten Sachen
// ... viel kleiner, am Rand und uebersichtlicher"): schmale Test-Leiste am rechten Rand statt des grossen WZ-Skript-Debuggers
// (Skript-Konsole, Kontexte, Trigger, Nachrichten, Labels, KI-Zuweisung, Rohdaten und eigener Grafik-Reiter sind weg).
//   Spawnen: Einheiten / Gebaeude / Objekte (nach Fraktion: Scav, Project, N. Paradigm, Kollektiv, Nexus, Metal Fatigue, Sonstige),
//            fuer Spieler N, Auswahl loeschen
//   Spiel:   Alles erforschen, Karte aufdecken, Unverwundbar, Sofort bauen, Strom +10.000, Tempo 1/2x 1x 2x 4x
//   Ansicht: Tageszeit Tag/Daemmerung/Nacht, Sonne drehen, Schatten/Nebel/Wetter, Modelle neu laden
#pragma once

#include <cstdint>

struct FACTION;
struct STRUCTURE;

namespace moddebugmenu
{
/// Taste fuer das Debug-Menue: oeffnen bzw. schliessen
void toggle();
void close();
bool isOpen();
/// jedes Bild (hci intRunWidgets): Setz-Modus der Spawn-Liste nachfuehren
void tick();
/// (23:40) eigene Objekte nehmen keinen Schaden (combat.cpp objDamage)
bool invincible(unsigned player);
/// (23:40) Einheiten und Gebaeude des Spielers werden sofort fertig (Fabrik, Bautrupp)
bool instantBuild(unsigned player);
/// (06.12.) hci: ein Gebaeude wurde aus der Spawn-Liste gesetzt - mit gewaehlter WZ-Fraktion bekommt es deren Aussehen
void notePlacedStructure(uint32_t structId);
/// display3d: Fraktions-Aussehen eines Gebaeudes (gesetzt mit Fraktions-Knopf, sonst das des Besitzers) - nur Anzeige
const FACTION *displayFaction(const STRUCTURE *psStructure);
/// Spielbeginn: gemerkte Fraktions-Aussehen vergessen
void reset();
}
