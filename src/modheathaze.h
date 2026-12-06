// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Engine-Plan Schritt 1, Nachbearbeitung wie C&C3 "Hitzeflimmern"): ueber Explosionen und Feuern flimmert die Luft - die letzte
// Bildstufe (Tonemap) verschiebt das Bild dort leicht und laufend (hoechstens wenige Promille der Bildbreite). Statt einer eigenen
// Verschiebungskarte werden bis zu MAX_SOURCES heisse Stellen (Bildschirm-Mitte, Radius, Staerke) als Werte uebergeben. Nur Anzeige.
// Effekte-Stufe "Niedrig": aus.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/glm.hpp>

namespace modheathaze
{
constexpr int MAX_SOURCES = 16;

/// heisse Stelle in der Welt (x, Hoehe, y wie bei addEffect), Radius in Welt-Einheiten, Staerke 0..1, Dauer in ms (Echtzeit)
void note(const Vector3i &pos, float radius, float strength, unsigned lifeMs);
/// einmal je Bild nach der 3D-Szene: Stellen auf den Bildschirm rechnen
void project(const glm::mat4 &perspectiveViewMatrix);
/// fuer die Tonemap-Stufe: params = (Zeit s, Anzahl, Gesamtstaerke, Seitenverhaeltnis); src[i] = (u, v, Radius in v, Staerke)
int uniforms(glm::vec4 &params, glm::vec4 src[MAX_SOURCES]);
void reset();
}
