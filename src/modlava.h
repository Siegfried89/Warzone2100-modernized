// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Energiewirtschaft nach Metal Fatigue (Plan L): Lavafelder, Hover-Trucks schuerfen, Solarpaneele, Energiebanken (Obergrenze).
//
// - Lavafeld (Feature "A0LavaField", 2x2 Felder): hat 4000 MJ Vorrat. Ein gewaehlter Hover-Truck faehrt per Klick an den Rand (gewoehnlicher, abgeglichener
//   Bewegungsbefehl); steht er dort untaetig, schuerft er 3 MJ je Sekunde aufs Konto, bis das Feld leer ist (dann verschwindet es). Jeder neue Befehl bricht ab.
// - Solarpaneel (Struktur "A0SolarPanel"): +1 MJ je Sekunde (unter Tage nur ein Viertel).
// - Energiebank (Struktur "A0EnergyBank"): +1000 MJ Obergrenze; Grundobergrenze 4000 MJ (nur fuer Spieler mit Fass-Wirtschaft, sonst WZ-ueblich unbegrenzt).
// - Verteilung: einmal zu Spielbeginn werden zufaellig (gameRand, auf allen Rechnern gleich) Lavafelder auf der Oberflaeche verteilt, wenn die Karte keine hat.
// Alles haengt nur von Spielzustand und gameRand ab, rechnet also auf allen Rechnern gleich.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>
#include <cstdint>
#include <vector>
#include "lib/ivis_opengl/pietypes.h"   // PIELIGHT

struct DROID;
struct STRUCTURE_STATS;
struct FEATURE;
struct BASE_OBJECT;
struct GameWorld;

namespace modlava
{
/// ist das Objekt ein Lavafeld?
bool isLava(const BASE_OBJECT *psObj);
/// kann dieses Fahrzeug schuerfen? (Hover-Baufahrzeug, kein Bohrfahrzeug, keine Infanterie)
bool isMiner(const DROID *psDroid);
/// Befehl an alle gewaehlten Hover-Trucks des Spielers: an den Rand des Lavafelds fahren und dort schuerfen. true, wenn mindestens einer ihn bekam
bool orderSelected(unsigned player, FEATURE *psLava);
/// verbleibender Vorrat (MJ) oder -1
int remaining(const FEATURE *psLava);
/// jeden Spielschritt aus der Spielschleife
void tick(GameWorld &world);
/// neues Spiel
void reset();

/// MOD (Wunsch 29.11. 01:35 "Die Faesser erscheinen im Harvester in einem Korb hinten am Fahrzeug. Kann bis zu 4 (jeweils 2
/// uebereinandergestapelt) laden ... Die Faesser werden dann am Uranlager abgeladen. Das Lager soll im Untergrund stehen."):
/// Uranfaesser im Korb des Harvesters (0..BASKET)
constexpr int BASKET = 4;
int basketLoad(const DROID *psDroid);
/// ist das ein Uranlager (A0UraniumStore)?
bool isUraniumStore(const STRUCTURE_STATS *psStats);
/// Korb hinten am Harvester (features/modharvbasket.pie) samt geladener Uranfaesser zeichnen; m = Matrix des Rumpfes. Nur Anzeige.
void drawBasket(const DROID *psDroid, bool button, const glm::mat4 &m, const glm::mat4 &viewMatrix, int team, PIELIGHT brightness, int pieFlag,
                int pieFlagData, float stretchDepth);
/// Spielstand: Korb-Ladungen (Paare Harvester-Id, Faesser)
void saveState(std::vector<int64_t> &out);
void loadState(const std::vector<int64_t> &in);
/// (Runde 2) restlicher Zustand fuer das genaue Weiterlaufen nach dem Laden (Takt, Verteilungen, Lavafelder, Harvester)
void saveFull(std::vector<int64_t> &out);
void loadFull(const std::vector<int64_t> &in);
}
