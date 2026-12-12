// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Hochorbit (Nutzer 03.12. "Mach den eigenen Weltraum-Modus raus ... je Planet 4 Ebenen ... Hochorbit"; vorher eigene Weltraumkarten):
// Die Hochorbit-Ebene jedes Planeten (modlayermap::genHighOrbit) besteht aus
//   - Plattform-Feldern (MF-Asteroiden-Kachel) - darunter haengt je Plattform ein MF-Asteroiden-Modell,
//   - Gitter-Stegen (MOD_TILE_SPACEBRIDGE) mit Gelaender zur Leere hin,
//   - Leere (MOD_TILE_SPACEVOID: gesperrt wie Fels, nicht gezeichnet - dahinter die Himmelskugel mit Gasriese und Sonne).
// active() erkennt die Hochorbit-Karte an der Leere in den Kacheln der Karte, die gerade in gameWorld.map liegt (Spielschleife: die Ebene
// des Objekts; Zeichnen: die angezeigte Ebene).
#pragma once

#include <string>
#include <vector>
#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>
#include "modlayermap.h"

struct DROID_TEMPLATE;
struct STRUCTURE_STATS;

namespace modspacemap
{
/// liegt gerade eine Hochorbit-Karte in gameWorld.map? (Leere in den Kacheln)
bool active();
/// (Wunsch 02.12. 02:23 "in den Weltraum duerfen keine Panzer oder andere Sachen. Nur spezielle dafuer geeignete Fahrzeuge (muss ich noch
/// entscheiden, wahrscheinlich MF Hover?) und Cyborgs ... und natuerlich Raumschiffe"): darf diese Bauvorlage auf einer Weltraumkarte gebaut
/// werden? Bisher Cyborgs (Fahrzeuge folgen nach der Entscheidung des Nutzers, Raumschiffe mit der Raumschiff-Werft)
bool allowedInSpace(const DROID_TEMPLATE *t);
/// gibt es dieses Bauwerk auf einer Weltraumkarte? (keine Panzer- und VTOL-Fabriken; Cyborgfabriken ja)
bool structureAllowed(const STRUCTURE_STATS *s);
/// aus der Spielschleife: Raumschiff-Werft und -Antrieb freischalten, wenn die Partie einen Hochorbit hat
void tick();
/// Gitter-Stege mit Gelaender auf den Steg-Feldern zeichnen (Anzeige, aus display3d)
void drawGrates(const glm::mat4 &viewMatrix);
/// MOD (12.12.): Asteroidenfelder in mittlerer Entfernung (ziehen langsam, Brocken taumeln)
void drawAsteroidFields(const glm::mat4 &viewMatrix);
/// MOD (12.12.): ferne Raumstationen (Hochorbit) und Satelliten (Hochorbit und Orbit)
void drawOrbitals(const glm::mat4 &viewMatrix);
/// Asteroiden-Modelle unter den Plattformen (Anzeige)
const std::vector<modlayermap::IslandModel> &rocks();
/// Spielende / neue Partie
void reset();
}
