// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Munition fuer Einheiten (Spieler). Jede Einheit mit Feuerwaffe hat einen Vorrat (in Schuessen, je Waffenart); der Vorrat wird in
// 5 Abschnitten angezeigt (zweiter, gelber Balken). Ohne Munition feuert die Waffe nicht mehr (20.11.; bisher 10-mal so langsam). Nachschub bekommen
// Einheiten in der Naehe eigener Fabriken, des Hauptquartiers, Reparaturanlagen, Aussenposten, Munitionskisten und Munitionsdepots
// (Bauwerke mit "Outpost", "AmmoBox" oder "AmmoDepot" im Namen); Kisten fuellen schneller, das Depot (Radius 6 Felder) am schnellsten.
// Leere Einheiten fahren von selbst zur naechsten Quelle (Depots/Kisten bevorzugt) und danach zu der Stelle zurueck, wo ihnen die
// Munition ausging; ein neuer Befehl des Spielers bricht die Selbstversorgung ab. KI-Spieler, Combots (Energie/Nahkampf) und
// Energiewaffen brauchen keine Munition. Alles im Spielschritt, deterministisch.
#pragma once

#include <cstdint>
#include <vector>

struct DROID;
struct GameWorld;
struct STRUCTURE;
struct WEAPON_STATS;

namespace modammo
{
/// braucht die Einheit Munition? (Spieler, Feuerwaffe mit Munitionsart)
bool usesAmmo(const DROID *psDroid);
/// angezeigte Abschnitte 0..10; -1, wenn die Einheit keine Munition braucht
int segments(const DROID *psDroid);
/// (20.11.) leer? Dann feuert die Einheit nicht mehr (bis Nachschub kommt)
bool outOfAmmo(const DROID *psDroid);
/// ein Schuss wurde abgegeben
void onShot(const DROID *psDroid);
/// ist das Bauwerk eine Munitionsquelle (Depot, Kiste, Kistenhaufen, Fabrik, HQ, Werkstatt, Aussenposten)?
bool isSource(const STRUCTURE *psStructure);
/// Nachschub (alle 500 ms) und Aufraeumen
void tick(GameWorld &world);
void reset();
/// (Runde 4) Spielstand: voller Zustand je Einheit (Tripel tag, id, wert) - geladene Spiele laufen genau gleich weiter
void saveFull(std::vector<int64_t> &out);
void loadFull(const std::vector<int64_t> &in);
}
