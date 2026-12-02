// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Weltraumkarten (Wunsch 01.12. 23:46 "Ich meinte dass der Space genauso funktioniert wie Orbit. Mit Plattformen wie im MF Orbit ...
// fuer die space maps soll keine normale map rein. Sondern auch Asteroiden zuerst. freihaengend und umgeben von der Space sphere";
// 02.12. 02:09 "Mach das bitte eher als eigenen Modus. Nicht als Variante von normalen Maps"):
// Weltraum ist eine eigene Spielwelt mit eigenen Karten (Paket: Sk-Weltraum-*.addon.lev, erzeugt von spacemaps.py) - keine normale
// Karte wird umgebaut. Eine Weltraumkarte besteht aus
//   - Plattform-Feldern (MF-Asteroiden-Kacheln ab MOD_TILE_ISLAND0) - darunter haengt je Plattform ein MF-Asteroiden-Modell,
//   - Gitter-Stegen (MOD_TILE_SPACEBRIDGE) mit Gelaender zur Leere hin,
//   - Leere (MOD_TILE_SPACEVOID: gesperrt wie Fels, nicht gezeichnet - dahinter die Himmelskugel).
// Die Engine erkennt eine Weltraumkarte an der Leere in ihren Kacheln (auch alte Spielstaende). Weltraumkarten haben keine
// Untergrund-/Orbit-Ebene (sie sind selbst der Weltraum). Spaeter (PLAN-offen E8): "Hochorbit" als vierte Ebene auf Planetenkarten,
// andere Planeten (Mars) mit "Orbitplattformen".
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
/// Gefechtsmenue: ist diese Stufe eine Weltraumkarte? (Weltraumkarten heissen "Sk-Weltraum-...")
bool isSpaceLevel(const std::string &levelName);
/// laufende Partie auf einer Weltraumkarte? (Leere in den Kacheln der aktiven Karte; nur Gefecht)
bool active();
/// (Wunsch 02.12. 02:23 "in den Weltraum duerfen keine Panzer oder andere Sachen. Nur spezielle dafuer geeignete Fahrzeuge (muss ich noch
/// entscheiden, wahrscheinlich MF Hover?) und Cyborgs ... und natuerlich Raumschiffe"): darf diese Bauvorlage auf einer Weltraumkarte gebaut
/// werden? Bisher Cyborgs (Fahrzeuge folgen nach der Entscheidung des Nutzers, Raumschiffe mit der Raumschiff-Werft)
bool allowedInSpace(const DROID_TEMPLATE *t);
/// gibt es dieses Bauwerk auf einer Weltraumkarte? (keine Panzer- und VTOL-Fabriken; Cyborgfabriken ja)
bool structureAllowed(const STRUCTURE_STATS *s);
/// aus der Spielschleife: Startregeln der Weltraumkarte (Cyborgfabrik ab Start baubar - es gibt dort keine andere Fabrik)
void tick();
/// Gitter-Stege mit Gelaender auf den Steg-Feldern zeichnen (Anzeige, aus display3d)
void drawGrates(const glm::mat4 &viewMatrix);
/// Asteroiden-Modelle unter den Plattformen (Anzeige)
const std::vector<modlayermap::IslandModel> &rocks();
/// Spielende / neue Partie
void reset();
}
