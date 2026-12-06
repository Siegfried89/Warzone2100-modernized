// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Engine-Plan Schritt 1, Nachbearbeitung wie C&C3 "Farb-Lookup-Tabelle"): leichte Farbabstimmung des ganzen Bildes in der letzten
// Bildstufe - je Gelaende (Wueste warm, Gruen frisch, Mayday-Wueste kuehler-staubig): etwas mehr Saettigung, sanfte S-Kurve, Schatten und
// Lichter leicht getoent. Ohne Textur (C&C3-Tabellen sind nicht freigegeben). Effekte-Stufe "Niedrig": aus.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/glm.hpp>

namespace modcolorgrade
{
/// fuer die Tonemap-Stufe: grade = (Saettigung, Kontrast, Waerme -1..1, an 0/1)
void uniform(glm::vec4 &grade);
}
