// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 19:02 "Was spricht eigentlich dagegen einen 3 xy Z Punkt anzulegen? Du machst das ... volkommener umbau falls noetig
// ... Man soll sich wirklich (z.B. mit dem Bohrepanzer) mit WASD 3rd Person selbst durch den Boden graben koennen (schraeg), wie in
// Minecraft bis man im Untergrund ankommt!"; 19:08 "vielleicht machst du daraus einfach die ganze geometrie in kleine Bloecke? oder normale
// tilegrosse Bloecke? aber mit abgerundeten ecken. Sie sollen nicht kantig sein."; 19:09 "... und unregelmaessig auch"):
//
// Blockvolumen unter der Oberflaeche. Jede Ebene hat ein Raster aus Bloecken (BLOCK = halbe Kachel); unter dem Gelaende ist alles Fels,
// darueber Luft. Graben legt Luft frei (Kugeln um den Bohrkopf). Gezeichnet wird die Grenze Fels/Luft als glatt vernetzte Flaeche
// (Surface Nets ueber einem stetigen Feld): runde Ecken, weiche Uebergaenge, durch 3D-Rauschen unregelmaessig (gewachsener Fels).
// Wo eine Grabung die Oberflaeche durchbricht, wird die Gelaendekachel nicht mehr gezeichnet ("Loch") - dort zeigt das Blockvolumen den
// Felsrand und den Gang hinab.
// Spielzustand: die Grabungen (Luftwerte je Gitterpunkt, deterministisch); Anzeige: die Netze (je Brocken 16 x 16 x 16 Bloecke).
#pragma once

#include <cstdint>
#include <vector>

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include "modlayer.h"

namespace modvoxel
{
constexpr int BLOCK = 16;   // Blockkante in Welt-Einheiten (Nutzer 11.12. 20:11 "mach die bloecke doch kleiner (viertel so gross)": 64 -> 16)
constexpr int CHUNK = 16;   // Bloecke je Brocken-Kante

/// Kugel freigraben; p = (Welt-x, Welt-y, Hoehe), r in Welt-Einheiten. Spielzustand.
void dig(modlayer::Layer l, const glm::vec3 &p, float r);
/// Luftanteil 0..1 (gegraben oder ueber dem Gelaende) an einem Weltpunkt, ohne Rauschen (Spielzustand)
float openness(modlayer::Layer l, const glm::vec3 &p);
/// (11.12. 23:12) Oberflaeche: Oeffnung des Einstiegslochs an einem Weltpunkt (0 = Gelaende geschlossen .. 1 offen), mit derselben
/// Unregelmaessigkeit wie die Felswand. Fuer die Makrokarte (Abstandsfeld, das die Gelaende-Shader verwerfen lassen).
float surfaceOpen(modlayer::Layer l, float worldX, float worldY);
/// gibt es in der Ebene Einstiegsloecher an der Oberflaeche?
bool anySurfaceHoles(modlayer::Layer l);
/// Untergrund-Ansicht: dieses Feld der Hoehlendecke ist durchbrochen (modceiling laesst es aus, das Blockvolumen zeichnet den Rand)
bool ceilingHole(int tileX, int tileY);
/// Geroell auf dem Tunnelboden (p = Welt-x, Welt-y, Hoehe der Auflage)
void addRubble(modlayer::Layer l, const glm::vec3 &p, float scale, uint32_t seed);
/// gibt es in der Ebene Grabungen?
bool any(modlayer::Layer l);
/// einmal je Bild: Netze der angezeigten Ebene bauen (hoechstens einige je Bild) und zeichnen
void draw(const glm::mat4 &viewMatrix);
/// neues Spiel
void reset();
/// Spielstand
void saveFull(std::vector<int64_t> &out);
void loadFull(const std::vector<int64_t> &in);
}
