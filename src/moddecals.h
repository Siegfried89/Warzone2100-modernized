// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 07.12. 00:34, Supreme-Commander-Graphics-Study: "den Decals-Teil - DER laesst es so fantastisch gut aussehen"): frei
// platzierte, gedrehte Boden-Decals wie in Supreme Commander - Risse, Geroell, Felsplatten, Erdflecken, Erosionsrinnen (hangabwaerts),
// Sandwellen, Pflanzenflecken. Je Karte fest verteilt (nach Gelaendeart, Hang und Klippennaehe), als eigenes Netz dem Gelaende
// folgend, multiplikativ ueber den fertig beleuchteten Boden (Schatten, Wolken, Tageslicht bleiben) mit Relief aus einer Normalenkarte.
// Nur im Sichtkegel gezeichnet (Gruppen je 8 x 8 Kacheln). Reine Anzeige.
#pragma once

#include "lib/framework/vector.h"
#include <glm/fwd.hpp>

namespace moddecals
{
/// nach dem Gelaende, vor dem Wasser (display3d_render_graph.cpp)
void draw(const glm::mat4 &perspectiveViewMatrix, const glm::mat4 &viewMatrix, const Vector3f &sunPos);
/// Karte gewechselt / Spiel beendet
void reset();
/// Brandfleck setzen (z. B. nach grossen Explosionen) - reine Anzeige
void addScorch(int worldX, int worldY, float size);
}
