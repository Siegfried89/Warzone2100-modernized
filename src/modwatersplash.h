// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54 "Granateneinschlagseffekte in Wasser. (Spektakulaer und verschiedene Varianten AAA Qualitaet)"):
// Einschlaege ins Wasser - Wassersaeule (schiesst hoch, faellt in sich zusammen), Tropfen-Krone, Schaumringe, Spruehnebel; je nach Waffe
// drei Arten (klein: MG/leichte Kanone, mittel: Kanone/Rakete, schwer: Artillerie/Haubitze/Bombe) mit Zufallsvarianten (Doppelfontaene,
// zweite Saeule, Ringwelle). Nur Anzeige; Texturen und Modelle aus tools/collapse/watersplash_gen.py.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>

namespace modwatersplash
{
/// Einschlag an Weltstelle (x, y = Karte); strength ~ 0.2 (MG) .. 2.5 (schwere Artillerie)
void spawn(int worldX, int worldY, float strength, uint32_t seed);
/// einmal je Bild im Modell-Durchgang
void draw(const glm::mat4 &viewMatrix);
void reset();
}
