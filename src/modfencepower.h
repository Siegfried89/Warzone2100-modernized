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
/// (06.12.) Bodenkabel als Bildschirm-Linienzug (auf der gezeichneten Oberflaeche) mit seiner Breite in Bildpunkten
struct CablePoly
{
	std::vector<Vector2f> pts;
	float width = 0.f;
};
/// weiches Kabel von (ax, ay) nach (bx, by) (Saat = feste Form); leer, wenn ein Teil nicht im Bild liegt
void groundCable(CablePoly &out, int ax, int ay, int bx, int by, unsigned seed, const glm::mat4 &perspectiveViewMatrix);
/// dick, grauschwarzer Kunststoff mit Glanzlicht
void drawCables(const std::vector<CablePoly> &cables);
/// Kabel vom Stromkasten zur Quelle (nach dem 3D-Bild)
void drawOverlay(const glm::mat4 &perspectiveViewMatrix);
/// beim Spielende / Laden
void reset();
}
