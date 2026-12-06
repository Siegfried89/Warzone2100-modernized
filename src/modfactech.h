// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 17.11. 15:46, Punkt 5): "Jede Fraktion nutzt nur ihre eigene Technik (wie StarCraft) - wie in der Original-Kampagne."
// Die vier WZ-Fraktionen bauen nur ihre eigenen Ruempfe (so wie sie in der Original-Kampagne auftreten):
//   Project       Viper, Cobra, Python, Wyvern, Dragon
//   New Paradigm  Bug, Scorpion, Mantis
//   Kollektiv     Leopard, Panther, Tiger
//   Nexus         Retaliation, Retribution, Vengeance
// Scavengers (und Spieler ohne gewaehlte Fraktion, z. B. Kampagnen-Gegner) bleiben unbeschraenkt.
// (22.11. 20:01) Infanterie ist an die Fraktion gebunden, auch fuer die Scavengers: Scav-Infanterie (B1BaBa*) nur Scavengers,
// NP-Soldaten nur New Paradigm, Nexus-/Kollektiv-/Project-Soldaten nur ihre Fraktion; Kampagne: Spieler 0 = Project, Gegner frei.
// Wirkt im Designer (Rumpfliste) und bei allen Vorlagen (Fabrikliste, KI-Bau ueber researchedTemplate) - fuer alle Spieler gleich.
// Dazu (Punkt 6/7): Originalfarben je Fraktion und zufaellige Fraktion fuer Computer-Gegner (multiint.cpp, Spielstart des Hosts).
#pragma once

#include <cstdint>

struct BODY_STATS;
struct DROID_TEMPLATE;

namespace modfactech
{
/// (06.12. Test-Leiste "Einheiten JEDER Fraktion setzbar, nach Fraktions-Knoepfen"): Fraktion einer Vorlage nach Rumpf/Infanterie und
/// Kennung - FACTION_NORMAL = Scavengers, FACTION_PROJECT/NEW_PARADIGM/COLLECTIVE/NEXUS, 100 = Metal Fatigue, -1 = keine Fraktion
int templateFaction(const DROID_TEMPLATE *psTempl);
constexpr int FACTION_GROUP_MF = 100;
/// darf dieser Spieler (nach seiner Fraktion) diesen Rumpf bauen?
bool bodyAllowed(unsigned player, const BODY_STATS *psBody);
/// Originalfarbe der Fraktion (WZ-Farbnummer): Scavengers 1 (orange), Nexus 3 (schwarz), Kollektiv 2 (grau), New Paradigm 8 (gelb), Project 0 (gruen)
int factionColour(int faction);
/// nur der Host, beim Spielstart (multiint.cpp, vor sendOptions): Computer-Gegner ohne gewaehlte Fraktion bekommen zufaellig eine der
/// fuenf Fraktionen (Wunsch Punkt 7); jeder Spieler mit WZ-Fraktion bekommt die Originalfarbe seiner Fraktion, sofern kein anderer
/// Spieler sie schon traegt (Punkt 6). Wird an alle Mitspieler verteilt.
void prepareStart();
/// (30.11.) Gegenstueck eines Rumpfes fuer die Fraktion des Spielers: ein Rumpf derselben Gewichtsklasse aus den eigenen
/// Fraktions-Ruempfen (Index in asBodyStats), oder -1 (Spieler ohne Beschraenkung, Rumpf schon erlaubt, keiner passend).
/// Damit koennen Computer-Gegner, deren Vorlagen nur Project-Ruempfe nennen, auch als Nexus/Kollektiv/New Paradigm bauen.
int equivalentBody(unsigned player, int bodyIndex);
/// (30.11.) jeden Spieltakt (nur Gefechte): hat ein Spieler mit Nexus/Kollektiv/New Paradigm den Project-Rumpf einer Gewichtsklasse
/// (Viper/Cobra/Python, z. B. als Startausruestung), bekommt er den Rumpf seiner Fraktion in dieser Klasse dazu -
/// sonst haetten diese Fraktionen am Anfang gar keinen baubaren Rumpf (auch kein Baufahrzeug).
void tick();
}
