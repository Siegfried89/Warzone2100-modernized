// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 01.12. 19:08 "Echtes dynamisch erzeugtes kurzes Gras hinzufuegen. Fuer: Graslandschaft, Wuestengras, Wintergras"):
// kurzes Gras rund um die Kamera, nach Bodenart gestreut (Gras-/Buschboden dicht, Sand duenn), je Biom eigene Halme (gruen, trocken,
// bereift, Stadt-Unkraut), wiegt sich im Wind, leicht in der Farbe der Kachel. Reine Anzeige (keine Spiellogik), Modelle aus w/grass.py.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>

namespace modgrass
{
/// aus display3d (Modell-Durchgang): Gras-Flecken um die Kamera einreihen
void draw(const glm::mat4 &viewMatrix);
}
