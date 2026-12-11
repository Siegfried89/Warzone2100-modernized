// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54 "Raketenbatterien im Steilfeuermodus sollen erst hoch schiessen und die Raketen sollen erst nach schraeg oben
// fliegen (an saemtliche Raketen eine AAA Qualitaet Spur ziehen), dann in einem weichen Bogen in der Luft fliegen, bevor sie in der Naehe
// des Ziels wieder runterkommen. Steilfeuer koennen auch: Mini-Raketenbatterie, Ripple, Archangel, Angel. Beim nach oben Richten sollen sie
// einen hochqualitativen Sound abspielen - wie sich eine schwere Batterie anhoert, die von Elektromotoren bewegt wird"):
//  - Flugbahn (nur Anzeige): Raketen im Steilfeuer (Fassung "_ARTY", Bahn im Bogen) steigen erst steil, fliegen oben einen flachen weichen
//    Bogen und stuerzen kurz vor dem Ziel herab - Abschuss- und Einschlagpunkt und Flugzeit bleiben die der Spiellogik.
//  - Rauchspur aller Raketen: weiche, sich ausbreitende Rauchwolken, die lange stehen bleiben und verwehen, am Duesenende warm angeleuchtet,
//    dazu ein heller Duesenstrahl mit Licht.
//  - Hochrichten: Elektromotor-/Getriebe-Klang, wenn eine Einheit in den Steilfeuermodus geht.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>

struct PROJECTILE;
struct Spacetime;
struct DROID;
struct LightingData;

namespace modrocketfx
{
/// angezeigte Lage eines Geschosses (Steilfeuer-Raketen: Raketenbahn statt Wurfparabel; sonst unveraendert)
Spacetime displaySpacetime(const PROJECTILE *psProj, const Spacetime &st);
/// Flugkoerper-Modell einer Rakete zeichnen (statt der Flammen-Bildchen); false: keine Rakete / Modell fehlt -> alte Darstellung
bool drawProjectileModel(const PROJECTILE *psProj, const glm::mat4 &modelMatrix, const glm::mat4 &viewMatrix);
/// Rauchspur-Wolke an der (angezeigten) Stelle - aus der Flug-Effekte-Schleife (Karte x, y, Hoehe z)
void emitSmoke(const Vector3i &mapPos, uint32_t time, uint32_t key);
/// Duesenstrahl und Rauch zeichnen (Modell-Durchgang)
void draw(const glm::mat4 &viewMatrix);
/// Licht der Duesen
void emitLights(LightingData &lightData, int budget);
/// Einheit geht in den Steilfeuermodus (Rohre/Raketenwerfer richten sich auf): Klang
void onElevate(const DROID *psDroid);
void reset();
}
