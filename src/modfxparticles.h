// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 06.12. 02:34 "alle Ruempfe/Teile bekommen in der Hull Forge die Option fuer Partikel- und Shader-Effekte, eingebacken"):
// Partikel je Teil, Waffenplatz oder Antrieb - Glimmen (leuchtende Schwebeteilchen in der Leuchtfarbe, steigen langsam auf), Funken
// (kurze helle Spritzer) und Dampf (feine Rauchfahnen). Rein zur Anzeige: kein Einfluss auf das Spielgeschehen.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/glm.hpp>

namespace modcompbody { struct Fx; }

namespace modfxparticles
{
enum Kind { NONE = 0, MOTES = 1, SPARKS = 2, SMOKE = 3, KIND_COUNT = 4 };

/// Anzeigename ("None", "Motes", "Sparks", "Smoke")
const char *kindName(int kind);

/// einmal je Bild vor dem Zeichnen der Einheiten: Teilchen weiterbewegen
void beginFrame();
/// Teil einer Einheit in der Welt: pos = Kartenpunkt (x, y) und Hoehe (z) der Teil-Mitte, radius = Ausdehnung (Welt-Einheiten)
void emitWorld(const modcompbody::Fx &fx, const Vector3i &pos, float radius);
/// Teilchen in der Welt zeichnen (nach der 3D-Szene)
void drawWorld(const glm::mat4 &perspectiveViewMatrix);

/// Vorschau (Hull Forge): Bildschirm-Rechteck des Teils; pxPerUnit = Bildpunkte je Welt-Einheit der Vorschau
void emitScreen(const modcompbody::Fx &fx, int x0, int y0, int x1, int y1, float pxPerUnit);
/// Vorschau-Teilchen zeichnen, nur innerhalb des Rechtecks (Vorschau-Feld)
void drawScreen(int clipX0, int clipY0, int clipX1, int clipY1);

void reset();
}
