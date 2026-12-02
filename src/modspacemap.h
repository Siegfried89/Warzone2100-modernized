// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 01.12. 23:46 "Ich meinte dass der Space genauso funktioniert wie Orbit. Mit Plattformen wie im MF Orbit ... fuer die space
// maps soll keine normale map rein. Sondern auch Asteroiden zuerst. freihaengend und umgeben von der Space sphere"):
// Gefecht "Ebene: Weltraum" - beim ersten Spielschritt wird die Karte zu freischwebenden Asteroiden-Plattformen umgebaut:
//   - eine grosse Plattform um jede Startbasis (alle Bauwerke und Einheiten des Spielers liegen darauf),
//   - kleine Plattformen um jedes Oelfeld,
//   - Stege (3 Felder breit) verbinden alle Plattformen (kuerzeste Verbindungen, minimaler Spannbaum) - Bodentruppen kommen ueberall hin,
//   - alles andere wird Leere (Kachel MOD_TILE_VOID wie im Orbit: gesperrt, nicht gezeichnet - dahinter die Himmelskugel); Baeume/Steine
//     in der Leere verschwinden.
// Die Plattformen tragen die Plattform-Kacheln der MF-Asteroiden; darunter haengt je Plattform ein MF-Asteroiden-Modell.
// Deterministisch (auf jedem Rechner gleich). Der umgebaute Boden steht im Spielstand; die Asteroiden darunter werden aus den Kacheln neu
// bestimmt.
#pragma once

#include <vector>
#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>
#include "modlayermap.h"

namespace modspacemap
{
/// aus der Spielschleife (vor modlayermap::ensureWorlds): baut die Karte einmal je Partie um (nur im Weltraum-Gefecht)
void convertIfNeeded();
/// Gitter-Stege mit Gelaender auf den Steg-Feldern zeichnen (Anzeige, aus display3d)
void drawGrates(const glm::mat4 &viewMatrix);
/// Asteroiden-Modelle unter den Plattformen (Anzeige)
const std::vector<modlayermap::IslandModel> &rocks();
/// Spielstand
bool converted();
void setConverted(bool done);
/// Spielende / neue Partie
void reset();
}
