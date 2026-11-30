// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 17.11. 13:11): Infanterie schnell in Deckung bringen.
//
// - Shift-Klick der gewaehlten Infanterie auf einen eigenen Graben/eine Grube: die Gruppe verteilt sich auf das ganze
//   zusammenhaengende Grabennetz (alle angrenzenden Graben-/Grubenfelder), statt sich auf ein Feld zu draengen.
//   Erst bekommt jedes Feld einen Mann, dann einen zweiten; jeder Infanterist geht zum naechsten freien Platz.
// - Knopf "Take cover" (Schlachtplan): die gewaehlte Infanterie - oder, wenn keine gewaehlt ist, alle eigene Infanterie - bemannt
//   von selbst die naechsten Graeben, Gruben, Sandsackstellungen und besetzbaren Haeuser in der Umgebung (je Feld zwei Mann).
// Die Befehle gehen wie normale Spielerbefehle ueber das Netz (gleiches Ergebnis auf allen Rechnern).
#pragma once

#include <vector>

struct BASE_OBJECT;
struct DROID;
struct STRUCTURE;

namespace modcover
{
/// Shift-Klick auf einen Graben: gewaehlte Infanterie aufs Grabennetz verteilen. false = nichts zu tun (normaler Befehl).
bool distributeOnNetwork(unsigned player, const STRUCTURE *start);
/// (Wunsch 30.11.) ist das eine eigene/verbuendete Sandsackmauer, hinter der die gewaehlte Infanterie Deckung nehmen kann? (Zeiger "Deckung")
bool isCoverWall(const BASE_OBJECT *obj, const DROID *dominant);
/// (Wunsch 30.11. "ein Bewegungsbefehl fuer Infanterie auf Sandsaecke ... wird zum Take-Cover-Befehl"): die gewaehlte Infanterie stellt
/// sich so nah wie moeglich an die Langseite der Mauer (samt angrenzender Sandsack-Abschnitte), auf die vom Gegner abgewandte Seite.
/// false = keine Infanterie gewaehlt / keine Mauer (normaler Befehl).
bool coverAtWall(unsigned player, const STRUCTURE *wall, bool queued);
/// Knopf "Take cover": Infanterie bemannt die naechsten Stellungen. Gibt die Zahl der losgeschickten Infanteristen zurueck.
int takeCover(unsigned player);
/// (17.11.) "Raus aus der Deckung": die gewaehlte Infanterie (sonst alle eigene Infanterie in Deckung) verlaesst Graeben, Gruben,
/// Krater und Haeuser und sammelt sich gut zwei Felder dahinter (zur eigenen Basis hin). Gibt die Zahl der Infanteristen zurueck.
int leaveCover(unsigned player);
/// (Wunsch "Schussrichtung", 17.11.) jeden Spielschritt: Infanterie, die ruhig in einem Graben, einer Grube oder einem Krater liegt, dreht sich
/// nach aussen (weg von der eigenen Basis) - mit Blick auf einen sichtbaren Gegner in der Naehe, wenn es einen gibt. Hoechstens 60 Grad je
/// Sekunde, nur gameTime, feste Reihenfolge (auf allen Rechnern gleich).
void tick();
}
