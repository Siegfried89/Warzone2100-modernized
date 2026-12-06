// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Formationsbefehle (Ring, Linie, Keil, Kolonne, Artillerie-Staffel)
#pragma once

#include "lib/framework/vector.h"
#include <cstdint>
#include <vector>

struct DROID;

namespace modformation
{
enum Type { RING = 0, LINE, WEDGE, COLUMN, ARTY, COUNT };

/// Ordnet die ausgewaehlten Einheiten des lokalen Spielers in der Formation an (Bewegungsbefehle).
void apply(Type type);
const char *tip(Type type);

/// (Wunsch 06.12. "Formationen viel besser", Supreme-Commander-Vorbild): Form, in der ein Verband bei Fahrbefehlen ankommt - zuletzt ueber
/// die Rosette gewaehlt (Ring/Artillerie = kompakt). Nur fuer den eigenen Rechner: die Zielplaetze reisen als Befehle uebers Netz.
enum MoveForm { FORM_COMPACT = 0, FORM_LINE, FORM_WEDGE, FORM_COLUMN, FORM_BLOCK };
int moveForm();
/// Zielplaetze eines Verbands (je Eintrag in movers ein Platz, gleiche Reihenfolge): Mitte der Formation am Punkt target, Front in Richtung
/// dir (WZ-Winkel); Panzer vorn/mittig, Artillerie hinten; unpassierbare oder zu enge Plaetze werden in der Naehe ersetzt.
std::vector<Vector2i> layout(const std::vector<DROID *> &movers, Vector2i target, uint16_t dir, int form);
/// Fahrtrichtung des Verbands: von seiner Mitte zum Ziel (schon fast dort: Blickrichtung der ersten Einheit)
uint16_t autoDirection(const std::vector<DROID *> &movers, Vector2i target);
/// Einheiten, die in Formation fahren (keine Flieger, Transporter, Bohrfahrzeuge)
bool formationMover(const DROID *d);
}
