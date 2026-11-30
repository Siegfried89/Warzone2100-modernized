// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: "Boden beschiessen" - Einheiten feuern auf einen Punkt im Gelaende (Strg + Rechtsklick auf freien Boden).
//
// Umsetzung: Der Befehl DORDER_ATTACKGROUND (Ort) wird beim Ausfuehren in einen gewoehnlichen Angriffsbefehl auf ein unsichtbares
// Ziel-Feature ("ModGroundTarget") umgewandelt. Dadurch laufen Anfahrt, Reichweite, Zielen und Feuern ueber die vorhandene Technik
// (auch im Netzwerk, da der Befehl wie jeder Ortsbefehl synchron uebertragen wird). Beim Schuss wird nicht auf das Feature
// gezielt, sondern auf einen Zufallspunkt im Streukreis um den Zielpunkt (Artillerie streut weit, direkte Waffen kaum).
// Zielpunkte, die kein Befehl mehr braucht, werden entfernt.
#pragma once

#include <cstdint>
#include <vector>

#include "lib/framework/vector.h"
#include <glm/fwd.hpp>

struct BASE_OBJECT;
struct DROID;
struct FEATURE;
struct FEATURE_STATS;
struct GameWorld;
struct STRUCTURE;
struct WEAPON_STATS;

namespace modgroundfire
{
/// ist das die Ziel-Feature-Art der Mod? (Name "ModGroundTarget")
bool isMarkerStats(const FEATURE_STATS *stats);
/// ist das Objekt ein Zielpunkt?
bool isMarker(const BASE_OBJECT *obj);

/// Zielpunkt bei pos (Weltkoordinaten) fuer den Spieler suchen oder anlegen; fuer den Spieler als sichtbar markiert. nullptr, wenn nicht moeglich.
/// layer = Ebene der feuernden Einheit (0 Untergrund, 1 Oberflaeche, 2 Orbit); der Zielpunkt liegt in dieser Ebene, damit die Einheit ihn anvisieren darf
FEATURE *markerAt(const Vector2i &pos, unsigned player, int layer = 1);

/// kann die Einheit auf Boden feuern?
bool canFireOnGround(const DROID *psDroid);
/// (Wunsch 30.11. "manche versuchen auf diesen Punkt zu gehen, statt auf ihn zu schiessen"): Anfahrt zu einem Bodenziel-Punkt - nicht auf
/// den Punkt selbst, sondern bis etwa 80 % der Reichweite davor (auf der Linie vom Punkt zur Einheit). false = kein Bodenziel / schon nah genug.
bool approachPoint(const DROID *psDroid, const BASE_OBJECT *target, Vector2i &out);

/// Streuradius (Weltmasseinheiten) einer Waffe auf Bodenziele
int scatterRadius(const WEAPON_STATS &stats);
/// Zufallspunkt im Streukreis (synchroner Zufall)
Vector2i scatterPoint(const Vector2i &center, int radius);

/// Befehl an alle gewaehlten Einheiten, die Boden beschiessen koennen. true, wenn mindestens eine Einheit den Befehl bekam.
bool orderSelected(unsigned player, int worldX, int worldY);

/// Strg (ohne Umschalt) gehalten?
bool keysForGroundFire();
/// jedes Bild: Vorschau bei worldPos zeigen (wanted) bzw. ausblenden: rotes Fadenkreuz fuer alle, die Boden beschiessen koennen;
/// dazu der rote Streukreis (groesster Streuradius) nur fuer Fahrzeuge/Panzer und Splash-Waffen (nicht Infanterie/Cyborgs ohne Splash)
void updatePreview(bool wanted, const Vector2i &worldPos);
/// (Wunsch 27.11. 22:05) rote Fadenkreuze: Vorschau am Mauszeiger + schon befohlene Bodenziele der gewaehlten Einheiten/Tuerme
void drawOverlay(const glm::mat4 &viewMatrix);

/// Beschriftung am Mauszeiger, solange der rote Streukreis zu sehen ist (sonst nullptr): "Area Bombardment: Attack Area"
const char *activeLabel();

/// (Wunsch 13.11. "Gebaeude mit Waffen sollen auch gezielt auf Boden feuern"): Turm/Stellung beschiesst 40 s lang einen Punkt
/// (aus der Netzwerk-Nachricht STRUCTUREINFO_MOD_GROUNDFIRE, also auf allen Rechnern gleich)
void structureFireAt(STRUCTURE *psStruct, const Vector2i &pos);
/// aktueller Bodenziel-Punkt des Bauwerks (nullptr = keiner/abgelaufen) - aiUpdateStructure nimmt dann diesen statt eines Gegners
BASE_OBJECT *structureGroundTarget(const STRUCTURE *psStruct);
/// kann das Bauwerk auf Boden feuern (Waffe, die Bodenziele trifft, kein Laser-Satellit)?
bool canStructureFireOnGround(const STRUCTURE *psStruct);
/// jeden Spielschritt: nicht mehr gebrauchte Zielpunkte entfernen
void tick(GameWorld &world);
/// bei neuem Spiel
void reset();
/// (Runde 4) Spielstand: Zustand (Tripel tag, id, wert)
void saveFull(std::vector<int64_t> &out);
void loadFull(const std::vector<int64_t> &in);
}
