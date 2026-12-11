// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 10.12. 22:26, Vorbild-Bilder 11.12. 03:56 w/ref/1112_0357/fabrik_supcom_*.png): Projekt-Fabrik im Supreme-Commander-Stil.
//   "Die Fabrik soll wie bei supreme commander mit laserstrahlen das Fahrzeug direkt vor der Fabrik bauen. Dazu eine Rampe ... am besten die
//    fabrik auch auf die Rampe setzen ... Das Tor soll sich oeffnen wenn sie arbeitet, und das Fahrzeug soll bis zum vor dem Tor herausfahren
//    (alles noch waehrend des Produktionsprozesses). Dabei schimmert es mit diesen Netzgittern wie im supreme commander Stil."
// Die umgebaute Halle (gestaucht, nach hinten, auf der Plattform, Rolltor als eigenes Modell) kommt aus der AR-Grafik (lokales Paket,
// w/ar/arfactory.py: graphics_overrides/curr/structs/blfact_door0..2.pie). Nur wenn dieses Tor-Modell da ist, zeichnet die Engine dazu:
//   - Plattform mit Deck und Rampen links und rechts (structs/modfac_ramp.pie, eigenes Modell),
//   - Halle innen hinter dem Rolltor, das Rolltor rollt beim Bauen hoch und schliesst danach wieder,
//   - zwei Laserduesen ueber dem Tor; das Fahrzeug im Bau faehrt aus dem Tor auf das Deck und entsteht dabei von unten nach oben als
//     leuchtendes Netz (Shader modBuildShade, Teamfarben-Alpha 9/255), die Duesen schweissen mit flimmernden Baulasern daran.
// Nur Anzeige (kein Spielzustand); die fertige Einheit erscheint wie bisher vor der Fabrik.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/glm.hpp>

#include "lib/ivis_opengl/pietypes.h"

struct STRUCTURE;
struct iIMDShape;

namespace modfactorysc
{
/// SupCom-Fabrik fuer dieses Bauwerk mit diesem Anzeige-Modell (Projekt-Fabrik der AR-Grafik mit umgebauter Halle)?
bool active(const STRUCTURE *psStruct, const iIMDShape *strImd);
/// Plattform/Rampe (auch beim Bau, dann hoehengestaucht wie das Gebaeude: pieFlag/pieFlagData wie fuer das Gebaeude)
void drawRamp(const STRUCTURE *psStruct, int colour, PIELIGHT brightness, int pieFlag, int pieFlagData, const glm::mat4 &modelMatrix,
              const glm::mat4 &viewMatrix);
/// fertige Fabrik: Halle innen, Rolltor, Laserduesen, Einheit im Bau, Baulaser (nach dem Gebaeude)
void drawExtras(const STRUCTURE *psStruct, const iIMDShape *strImd, int colour, PIELIGHT brightness, const glm::mat4 &modelMatrix,
                const glm::mat4 &viewMatrix);
void reset();
}
