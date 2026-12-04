// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 16.11. 19:28: "Alle Funktionen auch die KI wissen lassen. Alles."): Engine-Helfer, der die Computer-Spieler die
// Mod-Systeme benutzen laesst, die ihre Skripte (Nexus/Cobra/BoneCrusher) nicht kennen. Laeuft im Spielschritt (deterministisch, gameRand),
// nur fuer Computer-Spieler (nicht Scavenger, nicht Menschen). Stufe 1:
//  - Tankstelle bauen, sobald die KI Fahrzeuge mit Treibstoff hat und keine Tankstelle (Reparatureinrichtung)
//  - Befestigungsbau um die Basis (alle paar Minuten ein untaetiger Lkw, Groesse waechst mit der Spielzeit)
//  - Aussenposten an weit entfernten Oeltuermen
//  - Flieger in den Orbit schicken, wenn der Gegner dort etwas hat (Solarpaneele, Flieger), und dort angreifen
// Spaeter dazu: Konzern-Einheiten, Ebenen/Kraftwerke, Angriffsplaner mit Bereitstellungsraum und Tunnel (22.11. 18:27), Eisenbahn
// (22.11. 20:01: Gleisstrecke zum Gegner, Lokschuppen, Zug mit Truppenwaggons bringt Infanterie vor die feindliche Basis),
// Hochorbit (04.12.: Werft, Solarpaneele, Raumschiffe), Luftbruecke (04.12.: Flugkontrollturm, Transporter-Faehre, Evakuierung).
#pragma once

#include <cstdint>
#include <vector>

struct GameWorld;
struct DROID;

namespace modai
{
void tick(GameWorld &world);
/// (04.12.) fest fuer Mod-Aufgaben abgestellte KI-Einheit (Raketen-Mannschaft): die eigene Skript-KI sieht sie nicht (wzapi::enumDroid)
bool reservedForMod(const DROID *d);
void reset();
/// (Runde 4) Spielstand: Zustand (Tripel tag, id, wert)
void saveFull(std::vector<int64_t> &out);
void loadFull(const std::vector<int64_t> &in);
}
