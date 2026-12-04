// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 03.12. 15:44, Punkte 13/14/15/18): Lufttransport wie in Supreme Commander.
//  - Kapazitaet je Transporter aus body.json "transportSlots" (Courier 6, Starlifter 14); Platzbedarf im Gefecht: Cyborg/Infanterie/leicht 1,
//    mittel 2, schwer 4 (Kampagne kanonisch: jede Einheit 1, 10 Plaetze).
//  - Selbst laden: bekommen Einheiten den Einsteige-Befehl, fliegt der Transporter zu ihnen; ab 2,5 Kacheln zieht ihn ein Traktorstrahl hoch
//    (die Einheit faehrt nicht bis unter den Rumpf). Geladene Einheiten haengen sichtbar unter dem Rumpf.
//  - Faehre: Knopf "Faehre" am Transporter, Klick = Ziel; Start ist die Lage des Transporters (Markierung am Boden, kein Gebaeude). Einheiten,
//    die beim Start warten, werden automatisch hin- und hergeflogen. Nach dem Abladen dreht der Transporter sofort ab und steigt.
//  - Evakuierung: Knopf "Evakuieren" bei Cyborgs/Infanterie; automatisch, wenn der Reparatur-Rueckzug greift und die Reparatur weit ist.
// Die Flugkontrolltuerme und Transport-Leuchtfeuer (Gebaeude) sind entfallen. Spielzustand synchron in tick(); Animationen nur Anzeige.
#pragma once

#include <cstdint>
#include <vector>

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>

struct DROID;
struct GameWorld;

namespace modairlift
{
/// Plaetze eines Transporters
int capacity(const DROID *transporter);
/// Platzbedarf einer Einheit
int spaceOf(const DROID *droid);
/// ab dieser Entfernung (Weltkoordinaten) zieht der Strahl eine einsteigende Einheit hoch
int beamRange();
/// der Transporter fliegt gerade, um Einheiten abzuholen (ihr Einsteige-Befehl bleibt bestehen)
bool pickingUp(const DROID *transporter);
/// Anzeige: die Einheit wird gerade vom Boden hochgezogen (vor transporterAddDroid aufrufen)
void onBeamPickup(const DROID *unit, const DROID *transporter);
/// Anzeige + Abdrehen: der Transporter hat gerade abgeladen (cargo = Kennungen der abgeladenen Einheiten)
void onUnloaded(const DROID *transporter, const std::vector<uint32_t> &cargo);
/// jeden Spielschritt
void tick(GameWorld &world);

/// Anzeige: haengende Fracht und Traktorstrahlen (im Bild des Transporters)
void drawCarried(const DROID *transporter, const glm::mat4 &modelMatrix, const glm::mat4 &viewMatrix);
/// Anzeige: Hoehe ueber dem Boden, waehrend eine abgeladene Einheit noch am Strahl herabsinkt
float dropHeight(const DROID *droid);

/// Faehre
bool hasFerry(const DROID *transporter);
void beginFerryPick();                  ///< naechster Klick auf den Boden setzt das Ziel fuer die angewaehlten Transporter
bool ferryPicking();
bool ferryClick(const Vector2i &world); ///< true = Klick verbraucht
void cancelFerryPick();
void clearFerry(DROID *transporter);
/// Evakuierung fuer die angewaehlten Cyborgs/Infanterie des Spielers
void requestEvac(unsigned player);
/// (KI) Faehre eines Transporters setzen bzw. versetzen (Weltkoordinaten); laufende Fluege bleiben, die neue Strecke gilt ab dem naechsten
void setFerry(DROID *transporter, const Vector2i &start, const Vector2i &dest);
/// (KI) Evakuierung bestimmter Cyborgs/Infanterie; false = kein freier Transporter
bool evacuate(unsigned player, const std::vector<DROID *> &units);

/// SupCom-Transportpfeil zwischen zwei Weltpunkten (auch fuer den Angriffsplaner)
void drawRoute(const Vector2i &from, const Vector2i &to, const glm::mat4 &perspectiveViewMatrix, bool hot);
void drawOverlay(const glm::mat4 &perspectiveViewMatrix);
void draw3D(const glm::mat4 &viewMatrix);

void reset();
void saveFull(std::vector<int64_t> &out);
void loadFull(const std::vector<int64_t> &in);
}
