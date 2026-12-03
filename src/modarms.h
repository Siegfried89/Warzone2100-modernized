// MOD (Nutzer 03.12. 15:23/15:44/19:24 "Cyborgs mit Armen ... die Waffen sollen nicht mehr an den Koerper geklebt sein"): Arme halten die Waffe.
// Waffen mit "armsRig" (weapons.json) werden nicht mehr an den Anschluss der Halterung gesetzt, sondern nach Haltung (Parade im Stand,
// Huefte beim Gehen/Zielen/Schiessen, weich ueberblendet; Zielhoehe; Rueckstoss) vor den Oberkoerper; die Arme (stats/modarms.json:
// Schultern, Laengen, Modelle) werden jedes Bild per Zwei-Gelenk-IK von der Schulter zu Griff (rechte Hand) und Handschutz (linke Hand)
// gestellt. Nur Anzeige - Geschosse starten wie bisher am Anschluss.
#pragma once

#include "lib/framework/vector.h"
#include <glm/mat4x4.hpp>

struct DROID;
struct WEAPON_STATS;
struct iIMDShape;

namespace modarms
{
struct Part
{
	const iIMDShape *shape = nullptr;
	glm::mat4 m{1.f};
};
struct Pose
{
	glm::mat4 gun{1.f};   ///< Waffenmodell im Oberkoerper-Raum (Griff schon abgezogen)
	Part arms[6];         ///< Oberarm/Unterarm/Hand rechts, Oberarm/Unterarm/Hand links
	int nArms = 0;
};

/// Haelt ein Arm-Gestell diese Waffe? Dann die Haltung fuer dieses Bild (pitchDeg = Zielhoehe in Grad, recoil = getRecoil der Waffe).
bool solve(const DROID *psDroid, int slot, const WEAPON_STATS &st, float pitchDeg, int recoil, bool button, Pose &out);
/// Partie-Ende: Ueberblend-Zustaende verwerfen
void reset();
}
