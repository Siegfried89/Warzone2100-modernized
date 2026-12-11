// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54 "Wenn ein Fahrzeug sehr viele Waffen hat (zum Beispiel 30 wie das Raumschiff), sollen da keine 30 Ladebalken
// erscheinen. Ausserdem sollen sie im Falle eines sehr grossen Modells direkt bei der Waffe sein, und nicht im Zentrum des Modells. Bei kleinen
// Einheiten jedoch, die viele Waffen haben, geht das ja nicht. Da habe ich aber die Loesung, dass nur maximal die verschiedenen Waffenarten
// angezeigt werden (... fuer jede Waffenart ein Icon ...) und aus den Waffenkategorien ein Mittelwert gemittelt wird"):
//  - Einheiten mit mehr als 3 Waffen: ein Balken je Waffenart (Mittelwert aller Waffen dieser Art) mit dem Symbol der Art davor.
//  - Sehr gross auf dem Bildschirm (Raumschiff, Titan, Schlachtschiff): kleiner Balken direkt an jeder Waffe (am Turmfuss), mit Symbol.
//  - Bis 3 Waffen bleibt alles wie bisher.
// Symbole: data/base/images/modweapicons (tools/collapse/weapon_icons_gen.py).
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>

struct DROID;
struct WEAPON_STATS;

namespace modreloadbars
{
enum Category { CAT_MG = 0, CAT_CANNON, CAT_ROCKET, CAT_MISSILE, CAT_ARTILLERY, CAT_FLAME, CAT_LASER, CAT_EMP, CAT_AA, CAT_GAUSS, CAT_OTHER, CAT_COUNT };
Category categoryOf(const WEAPON_STATS *psStats);
/// Symbol einer Waffenart zeichnen (auch fuer Menues/Editor), Bildschirm-Pixel
void drawIcon(Category c, int x, int y, int size, unsigned char alpha = 255);
/// uebernimmt diese Einheit die Ladebalken selbst (mehr als 3 Waffen)?
bool handles(const DROID *psDroid);
/// Einheit fuer dieses Bild vormerken (statt der Einzelbalken)
void note(DROID *psDroid);
/// alle vorgemerkten zeichnen (2D, nach den Auswahl-Balken)
void drawAll(const glm::mat4 &perspectiveViewMatrix);
void shutdown();
}
