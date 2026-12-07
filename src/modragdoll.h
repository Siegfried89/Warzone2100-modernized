// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 06.12./07.12. Punkt 8 "Ragdoll Infanterie/Cyborgs"): gefallene Infanteristen und Cyborgs zerplatzen nicht mehr in
// Einzelteile, sondern werden umgeworfen bzw. von Explosionen weggeschleudert: der Koerper kippt, fliegt im Bogen, ueberschlaegt sich,
// prallt auf, rutscht aus und bleibt am Boden liegen (Cyborg-Beine knicken in der Huefte ein), nach einer Weile versinkt er im Boden.
// Reine Anzeige (Grafikzeit, keine Spielwirkung, nicht gespeichert); hoechstens MAX Koerper gleichzeitig, der aelteste macht Platz.
// Tod durch Hitze behaelt die brennende Todesanimation.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/mat4x4.hpp>
#include <cstdint>

struct DROID;
struct PROJECTILE;

namespace modragdoll
{
/// der toedliche Treffer (aus droidDamage, vor destroyDroid): merkt Richtung und Wucht fuer den Koerper
void noteKill(const DROID *psDroid, unsigned damage, const PROJECTILE *psProjectile, int weaponSubClass, int weaponClass);
/// soll diese Einheit statt Todesanimation/Truemmern als Koerper fallen? (Infanterie/Cyborg, nicht durch Hitze)
bool wants(const DROID *psDroid, int weaponClass);
/// aus removeDroidFX: Koerper anlegen. true = angelegt (dann keine Truemmer/Explosion)
bool spawn(const DROID *psDroid, const Vector3f &moveVelocity);
/// je Bild aus der 3D-Szene
void draw(const glm::mat4 &viewMatrix);
/// beim Spielende / Laden
void reset();
}
