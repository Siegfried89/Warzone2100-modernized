// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54 "Neuer Waffenturm wie in Red Alert 2: Biowaffe ... die wie der Flamer schiesst, aber giftgruenen Schleim
// verschiesst ... Es hinterlaesst Pfuetzen aus dieser gruenen Substanz, die noch eine Weile dableiben (gegen Infanterie toedlich)";
// Vorbild ref/1112_0357/biowaffe_gruen.png: giftgruener leuchtender Nebel, gruene Schleim-Klumpen, heller Kern beim Einschlag):
// Bio-Schleimwerfer (Waffe "ModBioSlimer", Flammenwerfer-Klasse, Wirkung Anti-Personal; Pfuetzen = Dauerschaden der Waffe ueber die
// brennenden Felder der Spiellogik). Hier nur die Anzeige: Schleimstrahl (leuchtende Klumpen im Bogen, gruener Nebel), Einschlag (heller
// Kern, Spritzer), Pfuetzen (glaenzende giftgruene Lachen mit Blasen und Dampf, solange das Feld "brennt").
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>

struct WEAPON_STATS;

namespace modbio
{
bool isBio(const WEAPON_STATS *psStats);
/// Schleimstrahl: ein Klumpen an der Stelle (Karte x, y, Hoehe z) zur Zeit (Spielzeit), Fortschritt 0..1 entlang der Reichweite
void emitStream(const Vector3i &mapPos, uint32_t time, uint32_t key, float progress);
/// Einschlag + Pfuetze (Dauer in ms, Radius in Welt-Einheiten)
void impact(const Vector3i &mapPos, unsigned durationMs, int radius, uint32_t seed);
void draw(const glm::mat4 &viewMatrix);
void reset();
}
