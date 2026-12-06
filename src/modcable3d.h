// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 06.12. 23:04 "die Kabel waren nur 2D - ich brauche richtige 3D-Modelle, AAA High Quality"; 23:03 "das eine Ende soll sich
// mit dem Ruecken des Cyborgs verbinden und einrasten, mit richtiger Animation und Physik"): Stromkabel als 3D-Modelle.
// Ein Kabel ist eine Kette aus Rippen-Segmenten (modcableseg.pie) entlang eines Seils mit Verlet-Physik (haengt durch, liegt auf dem
// Boden, schwingt nach); das Ladekabel hat einen 3D-Stecker (modcableplug.pie), der aus dem Kasten zum Ruecken des Cyborgs fliegt, sich
// ausrichtet, einrastet (Rueckfedern, LED rot -> gruen) und beim Losgehen ausgeworfen und eingerollt wird. Reine Anzeige.
#pragma once

#include "lib/framework/vector.h"

#include <cstdint>
#include <glm/fwd.hpp>

namespace modcable3d
{
/// Ladekabel Kasten -> Cyborg: in jedem Bild melden, solange der Cyborg dort lädt (sonst wird der Stecker ausgeworfen)
void wantCyborg(uint32_t droidId, unsigned player, const Vector3i &boxPos, int layer);
/// liegendes Kabel von a nach b (Zaun-Stromkasten -> Quelle): in jedem Bild melden
void wantGround(uint64_t key, const Vector3i &a, const Vector3i &b, unsigned seed, int layer);
/// rechnet die Seile und reiht die Modelle in den 3D-Durchgang ein (nach allen wantX() des Bildes)
void draw(const glm::mat4 &viewMatrix);
void reset();
}
