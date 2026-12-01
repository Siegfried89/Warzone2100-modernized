// SPDX-License-Identifier: GPL-2.0-or-later
//
// MOD (Wunsch 01.12. 14:22): Naesse und Pfuetzen bei Regen.
// - Naesse steigt waehrend des Regens (Boden dunkler, glaenzt, Scheinwerfer und Sonne spiegeln sich) und trocknet danach langsam ab.
// - Pfuetzen sammeln sich in Senken, Kratern und am Boden der Schuetzengraeben (dort nur in Flecken - die Graeben haben eine
//   Entwaesserung und laufen nicht voll).
// Die Karte (eine Texel je Kachel, gleiche Lage wie die Lightmap) traegt: r = Tiefe der Senke, g = wie stark der Boden nass wird,
// b = Graben, a = harte, glatte Flaeche (Strasse, Beton - spiegelt nass). Der Gelaende-Shader (Klassik) rechnet daraus Pfuetzen, Glanz, Himmelsspiegelung und Regenringe.

#ifndef __INCLUDED_SRC_MODWET_H__
#define __INCLUDED_SRC_MODWET_H__

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/glm.hpp>

namespace gfx_api
{
struct abstract_texture;
}
struct WorldMapState;
struct iIMDShape;

namespace modwet
{
/// je Bild: Naesse/Pfuetzen dem Wetter nachfuehren, Karte bei Bedarf neu rechnen
void tick(const WorldMapState &mapState);
/// Uniform-Werte (x Naesse, y Pfuetzen, z Zeit, w Regenstaerke) und Himmelsfarbe (rgb, a Staerke)
glm::vec4 uniform();
glm::vec4 sky();
/// Textur fuer den Gelaende-Shader (nie nullptr, solange das Gelaende geladen ist)
gfx_api::abstract_texture *texture();
/// beim (Neu-)Aufbau des Gelaendes: Groesse wie die Lightmap
void init(const WorldMapState &mapState, size_t texW, size_t texH);
void shutdown();
/// Karte zur Neuberechnung vormerken (Krater, Graben, Hoehenaenderung)
void markDirty();
/// Spielstand/neue Partie: trocken beginnen
void reset();
/// wie stark spiegelt der Boden an diesem Weltpunkt (0 trocken .. 1 Pfuetze; nasse Erde ca. 0,3) - fuer die Lichtspiegelungen der Lampen
float reflectAt(int worldX, int worldY);
/// Spiegelbild einer Lampe (Lichtpunkt-Modell, Bild-Koordinaten) im nassen Boden zeichnen - nichts, wenn es dort trocken ist
void drawLampReflection(const iIMDShape *shape, const glm::vec3 &lamp, const glm::vec3 &cam, float scale, int alpha, const glm::mat4 &viewMatrix);
/// sollen die Pfuetzen gerade echt spiegeln (SSR)? Aendert sich nur in applyPending()
bool reflectionsActive();
/// einmal je Bild ausserhalb des Zeichnens (intRunWidgets): schaltet die Spiegelungen (Szenen-Durchgaenge) um, wenn noetig
void applyPending();
}

#endif // __INCLUDED_SRC_MODWET_H__
