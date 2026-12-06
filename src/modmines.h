// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 17.11. 18:13): Minen fuer den Minenfeld-Marker (modpaint).
//
// Bauwerk "A0Mine" (Mod-Paket bunkermine.py: kleiner, in die Erde versunkener Betonbunker, "passable" = ueberfahrbar):
//  - fuer Gegner unsichtbar: nach jeder Sichtberechnung wird die Mine fuer fremde Spieler wieder versteckt - ausser eine ihrer
//    Einheiten steht direkt davor (1,5 Felder) oder ein Sensor-Fahrzeug sucht in 4 Feldern Umkreis (Minensuche);
//  - explodiert, sobald eine feindliche Bodeneinheit darueberfaehrt: grosse Explosion, schwerer Schaden in knapp einem Feld Umkreis
//    (nur Bodeneinheiten und Bauwerke), die Mine ist danach weg.
// Alles in der Spielzeit (gameTime, Spielobjekt-Reihenfolge) und damit im Mehrspieler synchron.
#pragma once

#include <cstdint>
#include <vector>

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>

struct DROID;
struct LightingData;

namespace modmines
{
/// jeden Spielschritt direkt nach processVisibility(): Minen verstecken, Ausloeser pruefen
void tick();
/// (Wunsch 17.11. 18:48) "Mit Shift sieht man alle Minen besser, weil sie ein gelbes Icon bekommen" - nur Anzeige
void drawOverlay(const glm::mat4 &perspectiveViewMatrix);
/// (Wunsch 06.12. 03:13 "Minen-Icons sollen ab jetzt so aussehen - kleiner und diese Farben", Bild MechCommander): kleiner orange
/// leuchtender Punkt mit hellem Kern und dunkelbraunem Rand; r = Radius in Bildpunkten, alpha 0..1 (Shift-Anzeige und Minenfeld-Planung)
void drawMineDot(float x, float y, float r, float alpha);
/// (Wunsch 06.12. 03:46 "Das Leuchten soll auch einen langsamen, soften Pulseffekt haben, der auch einen kleinen Minibereich des Bodens
/// beleuchtet"): solange die Minen-Zeichen zu sehen sind, wirft jede sichtbare Mine ein kleines, langsam pulsierendes oranges Licht auf den Boden
void emitLights(LightingData &lightData);
/// gemeinsamer weicher Puls (0..1, Periode gut 3 s) fuer Zeichen und Bodenlicht
float glowPulse();
void reset();
/// (Wunsch 17.11. 19:36) Faehigkeit "Minen raeumen": gewaehlte Infanterie (sonst alle) geht zu den bekannten feindlichen Minen und
/// entschaerft sie (Befehle laufen ueber ModeQueue = Mehrspieler-synchron); Rueckgabe: Anzahl losgeschickter Infanteristen
/// (20:06) gewaehlte Minenraeumer schalten dabei ihre Walze an/aus (Zweitbefehl DSO_MINECLEAR)
int clearMines(unsigned player);
/// Einheit traegt den Systemturm "MineFlail" (Minenraeumer-Walze vor dem Bug)
bool isFlail(const DROID *psDroid);
/// Minenraeumer mit drehender Walze (synchron: Zweitbefehl DSO_MINECLEAR) - schlaegt Minen vor dem Bug ab, faehrt langsamer
bool flailing(const DROID *psDroid);
/// (Runde 4) Spielstand: Zustand je Einheit (Tripel tag, id, wert)
void saveFull(std::vector<int64_t> &out);
void loadFull(const std::vector<int64_t> &in);
}
