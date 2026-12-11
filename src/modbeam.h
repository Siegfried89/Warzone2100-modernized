// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 03.12. 15:44 "Die Laserstrahlen aus Supreme Commander und Command and Conquer 3 nehmen. Von nun an sollen die WZ-Laserstrahlen
// nicht mehr wie ein Strich sein, sondern ein kontinuierlicher Strahl, der sofort durchgeht bis zum Ziel"):
// Energiewaffen (Laser) treffen sofort (Paket lasers.py: sehr hohe Fluggeschwindigkeit); gezeichnet wird statt des Geschosses ein
// durchgehender leuchtender Strahl von der Muendung bis zum Ziel (heller Kern + farbiger Schein), der der Muendung und dem Ziel folgt und
// nach dem Schuss kurz nachglueht. Nur Anzeige (kein Spielzustand).
// (05.12.) Mit dem lokalen Mod-Paket: Strahlen aus den Supreme-Commander-BeamBlueprints (fliessende Strahl-Texturen) samt SupCom-
// Muendungsfeuer und Einschlag (modscfx::templateFor), Traktorstrahl = UEF-Transportstrahl; ohne Paket der eigene Flimmerstrahl.
// Sichttest: Umgebungsvariable WZ_MOD_BEAMTEST (jede Sekunde alle Strahl-Arten an der Blickmitte).
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/glm.hpp>
#include <cstdint>

struct PROJECTILE;
struct WEAPON_STATS;
struct SIMPLE_OBJECT;
struct BASE_OBJECT;
struct DROID;

namespace modbeam
{
/// zeichnet diese Waffe einen Strahl statt eines Geschosses? (Energiewaffen ausser Lasersatellit)
bool isBeamWeapon(const WEAPON_STATS *psStats);
/// beim Abfeuern (projectile.cpp)
void onFired(const PROJECTILE *psProj, const WEAPON_STATS *psStats, const SIMPLE_OBJECT *psAttacker, const BASE_OBJECT *psTarget, int weaponSlot = -1);
/// Strahlen zeichnen (display3d, nach den Geschossen)
void draw(const glm::mat4 &viewMatrix);
/// (03.12.) Traktorstrahl des Lufttransports von top nach bottom (k = Staerke 0..1)
void drawTractor(const glm::vec3 &top, const glm::vec3 &bottom, float radius, float k, uint32_t key, const glm::mat4 &viewMatrix);
void reset();
/// (Nutzer 10.12. 22:26) Minenlaser beim Bohren: ein Puls (drei schnell verblassende Zuckungen) von der Muendung der Waffe slot auf hit
/// (Weltlage x, y, Hoehe z), mit scharfen Funken an Muendung und Einschlag. Nur Anzeige.
void miningPulse(const DROID *psDroid, int weaponSlot, const Vector3i &hit);
/// (Nutzer 10.12. 22:26 "Traktorstrahl ... mit allen Partikeleffekten") leuchtende Teilchen, die sich spiralfoermig am Strahl entlang zum
/// oberen Ende (top) ziehen
void drawTractorParticles(const glm::vec3 &top, const glm::vec3 &bottom, float radius, float k, uint32_t key, const glm::mat4 &viewMatrix);
/// (11.12., SupCom-Fabrik) duenner flimmernder Baulaser von a nach z (Zeichenkoordinaten), k = Staerke 0..1, key fest je Strahl
void drawBuildLaser(const glm::vec3 &a, const glm::vec3 &z, float k, uint32_t key, const glm::mat4 &viewMatrix);
/// (Wunsch 06.12. 14:44) Antennenspitze einer Einheit im Commander-Verband in diesem Bild (Zeichenkoordinaten) - Ende des Verbindungslasers
void noteAntennaTip(uint32_t droidId, const glm::vec3 &renderPos);
}
