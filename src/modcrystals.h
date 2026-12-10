// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 07.12. 15:38 mit zwei Bildern - violette Kristallhoehlen): "so in der art soll es auch in den kristallhoehlen aussehen. Es soll
// auch solche Saeulen geben die stehen bleiben." / "beim grabensystem ... ab und zu kristallen in den Waenden":
// Kristallhoehlen im Untergrund - Gebiete, in denen der Boden mit violetten Kristallgruppen bedeckt ist (Rand wild verzahnt, dichte innen,
// vereinzelt nach aussen), an den Felswaenden Kristallflaechen, an den Hoehlenwaenden hohe schraege Kristallsaeulen, die immer stehen
// bleiben (reine Anzeige - kein Ziel, kein Hindernis). Ausserhalb der Hoehlen ab und zu Kristalle in den Waenden. Die Kristalle leuchten
// schwach von innen und tauchen ihre Umgebung in violettes Licht (langsam pulsierend). Modelle: tools/collapse/crystals_gen.py.
#pragma once

#include "lib/framework/vector.h"   // vor glm (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>

struct LightingData;

namespace modcrystals
{
/// violette Punktlichter der sichtbaren Kristalle (vor dem Lichtkarten-Aufbau)
void emitLights(LightingData &lightData);
/// Kristalle zeichnen (nur im Untergrund)
void draw(const glm::mat4 &viewMatrix);
/// neue Karte / Ebene: Verteilung beim naechsten Zeichnen neu
void reset();
}
