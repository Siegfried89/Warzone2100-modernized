// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 06.12. 02:34): Cyborgs laufen mit STROM statt Oel. Gleicher blauer Balken wie der Tank der Fahrzeuge, bei wenig Ladung
// zusaetzlich ein kleiner blauer Blitz. Verbraucht wird beim Laufen (eine volle Ladung reicht fuer CHARGE_RANGE Kacheln Fussweg); mit
// leerer Batterie laeuft der Cyborg nur noch langsam und geht von selbst zur naechsten Ladestelle:
//  - Umspannwerk daheim (A0Substation...): unbegrenzt
//  - kleiner weisser Stromkasten (A0CybPowerBox): begrenzter Vorrat; der Cyborgtransporter setzt bis zu 2 davon ab (Knopf in der Rosette)
//  - im Cyborgtransporter (Rumpf "CybTransport..."): aus dessen Batterie (begrenzt; laedt am Umspannwerk wieder auf, dort bekommt er auch
//    neue Kaesten)
// Beim Laden liegt ein schwarzes Kabel geschlungen auf dem Boden (Kasten/Umspannwerk -> Cyborg). Alles im Spielschritt, deterministisch;
// das Kabel ist reine Anzeige.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>
#include <vector>

struct DROID;
struct GameWorld;
struct STRUCTURE;
struct STRUCTURE_STATS;

namespace modcybpower
{
/// laeuft diese Einheit mit Strom? (Cyborgs aller Spieler; keine Combots, keine Infanterie)
bool usesCharge(const DROID *psDroid);
/// Ladung 0..1000 (Promille); -1, wenn die Einheit keinen Strom braucht
int permille(const DROID *psDroid);
/// Tempo-Faktor in Prozent (100 = normal, Mindesttempo bei leerer Batterie)
int speedPercent(const DROID *psDroid);
/// wenig Ladung (Blitz anzeigen)?
bool low(const DROID *psDroid);
/// Stromkasten fuer Cyborgs?
bool isBox(const STRUCTURE_STATS *psStats);
/// Cyborgtransporter?
bool isCybTransport(const DROID *psDroid);
/// Batterie des Cyborgtransporters 0..1000; Kaesten, die er noch absetzen kann
int batteryPermille(const DROID *psTransport);
int boxesLeft(const DROID *psTransport);
/// Vorrat eines Stromkastens 0..1000
int boxPermille(const STRUCTURE *psBox);
/// Spielschritt (alle 500 ms): Verbrauch, Laden, Selbstversorgung, Kaesten absetzen (Zweitbefehl DSO_ARTILLERY am Transporter)
void tick(GameWorld &world);
/// Ladekabel als 3D-Kabel melden (modcable3d, in jedem Bild vor dessen draw)
void reportCables();
void reset();
/// Spielstand
void saveState(std::vector<int> &out);
void loadState(const std::vector<int> &in);
}
