// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 10.12. 22:26 "Eine nicht zu hohe Steindecke, die NUR im Untergrund bei WASD-Steuerung ODER bei schraeg gestellter Kamera,
// wenn man die Decke sehen muesste, zu sehen ist. Es soll ein kleines bisschen klaustrophobisch sein. Bitte Clipping vermeiden und die
// 'Decke' Kollision mit der Kamera haben lassen ... dass sich das Hoehlen/Tunnelfeeling einstellt und Beleuchtung und Scheinwerfer
// wichtig werden"): Felsdecke ueber allen offenen Feldern des Untergrunds. Sie zeigt nach unten (von oben gesehen unsichtbar - die
// gewohnte Draufsicht bleibt frei) und ist sehr dunkel; hell wird sie nur von den Lichtern darunter (Fahrzeuge, Gebaeude, Lampen,
// Kristalle, Pilze) - die Punktlichter sind Kugeln und beleuchten sie mit. Die Kamera bleibt bei flacher Neigung und in der
// WASD-Verfolgung unter der Decke (Kollision). Nur Anzeige.
#pragma once

#include "lib/framework/vector.h"
#include <glm/glm.hpp>

namespace modceiling
{
/// gibt es gerade eine Decke (Untergrund-Ansicht)?
bool active();
/// Deckenhoehe (Untergrund) an der Weltlage x, y
float heightAt(float worldX, float worldY);
/// zeichnen (display3d), nur im Untergrund und nur wenn die Kamera darunter sein kann
void draw(const glm::mat4 &viewMatrix);
/// Kamera unter der Decke halten: hoechste erlaubte Kamera-Hoehe ueber dem Blickziel fuer diese Neigung (Grad unter der Waagerechten);
/// < 0 = keine Grenze
float maxCameraHeight(float pitchDownDeg, float targetGround);
void reset();
}
