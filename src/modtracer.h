// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54 "Alle Projektile bekommen jetzt Tracer. Geschuetzkanonen, MGs, Flak... alle sollen schoen mit leuchtenden
// Tracern leuchten. ... Alle Tracer erhellen die Umgebung im 3D Raum (das heisst auch oben und unten wie eine Sphaere)"):
// Leuchtspuren (warm-weisser Kopf, langer Schweif, Vorbild ref/1112_0357/tracer_flak_himmel.png) fuer Maschinengewehre (jede dritte Kugel,
// wie echte Leuchtspurmunition), Kanonen, Flak, Gauss, Moerser und Artillerie, je mit Punktlicht (Kugel-Licht, beleuchtet auch Unterseiten).
// Abpraller ("wenn ein Panzer direkt von vorne von einem anderen Panzer beschossen wird, besteht die Chance dass er davon abprallt mit einem
// Abprallton der es in sich hat ... Der Tracer soll sichtbar den Flugvektor aendern"): Kanonentreffer frontal auf Kettenfahrzeuge/Panzer
// prallen mit einer Chance ab (Spiellogik in projectile.cpp, gameRand) - hier nur die Anzeige: die abgeprallte Granate fliegt als Leuchtspur in
// der neuen Richtung weiter (mit Schwerkraft), dazu Funken und der Abprallton.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>

struct WEAPON_STATS;
struct PROJECTILE;
struct LightingData;

namespace modtracer
{
/// zieht diese Waffe Leuchtspuren?
bool hasTracer(const WEAPON_STATS *psStats);
/// ist dieses Geschoss eine Leuchtspur-Kugel (MG: jede dritte)?
bool isTracerRound(const PROJECTILE *psProj);
/// Punktlichter der Leuchtspuren und Abpraller (aus display3d, Licht-Durchgang)
void emitLights(LightingData &lightData, int budget);
/// Schweife aller sichtbaren Leuchtspuren und der Abpraller (Modell-Durchgang)
void draw(const glm::mat4 &viewMatrix);
/// Abpraller anzeigen: Ort (Karte x, y, Hoehe z), neue Flugrichtung (Karte x, y, z), Geschwindigkeit (Welt-Einheiten/s)
void ricochet(const Vector3i &pos, const Vector3f &dir, float speed, uint32_t seed);
void reset();
}
