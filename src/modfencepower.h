// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 05.12. 19:28 "Moeglichkeit fuer Maschendrahtzaun zu elektrifizieren: Rechtsklick (wie bei den Oilrigs): mit Stromnetz
// verbinden (oder so). Dann spawnt ein kleiner weisser Stromkasten in der Naehe. Der hat ein Kabel (auf dem Boden geschlungen liegend)
// bis zur naechsten Powerstation oder Mast."):
// Ist genau ein eigenes Maschendrahtzaun-Stueck (A0ChainFence) gewaehlt, erscheint unten in der Mitte - wie beim Oelturm - der Knopf
// "Mit Stromnetz verbinden". Er schickt eine Bauwerks-Nachricht (STRUCTUREINFO_MOD_FENCEPOWER, auf allen Rechnern gleich); dann steht neben
// dem Zaun, auf der Seite zum naechsten eigenen Kraftwerk / Umspannwerk / Strommast, sofort ein kleiner weisser Stromkasten (A0FenceBox).
// Von ihm laeuft ein Kabel lose geschlungen ueber den Boden zur Stromquelle; solange die steht, ist der ganze zusammenhaengende Zaun unter
// Strom und knistert mit kleinen blauen Funken. Die Anzeige (Kabel, Funken) ist reine Grafik und wird laufend aus den Bauwerken abgeleitet.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>
#include <vector>

struct STRUCTURE;
struct STRUCTURE_STATS;

namespace modfencepower
{
/// Maschendrahtzaun-Stueck?
bool isFence(const STRUCTURE_STATS *psStats);
/// Stromkasten am Zaun?
bool isBox(const STRUCTURE_STATS *psStats);
/// jedes Bild aus intRunWidgets: Knopf am gewaehlten Zaun
void tick();
void shutdown();
/// Spiellogik (aus der Bauwerks-Nachricht, auf allen Rechnern): Stromkasten neben dem Zaun setzen
void connect(STRUCTURE *fence);
/// Anzeige: steht dieses Zaunstueck unter Strom? (zusammenhaengender Zaun mit gespeistem Stromkasten)
bool isElectrified(const STRUCTURE *fence);
/// (06.12.) Kabel vom Stromkasten zur Quelle als 3D-Kabel melden (modcable3d, in jedem Bild vor dessen draw)
void reportCables();
/// beim Spielende / Laden
void reset();
}
