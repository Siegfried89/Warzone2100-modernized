// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 04.12. 03:34 "Die kleinen Marskrater ... nehmen wir anstatt unserer bisherigen 3D-Krater. Die koennen komplett weg mit allem
// was dazu gehoert. ... in seinen verschiedensten Groessen. Die erscheinen dann einfach auf dem Schlachtfeld (ohne das Terrain zu
// beeinflussen)"): Einschlagkrater nur als Bodenbild im Stil der Mars-Krater (marscraters.py: 16 Formen, je vier Viertel-Stuecke). Das
// Gelaende bleibt unveraendert; die Krater sind reine Anzeige (aus den Einschlaegen des Spielschritts, mit dem Spielstand gespeichert),
// gehoeren zu ihrer Ebene, verblassen nach einigen Minuten.
#pragma once
#include <cstdint>
#include <vector>

namespace modcraterdecal
{
struct Item
{
	int x = 0, y = 0;          ///< Weltlage der Mitte
	uint16_t r = 60;           ///< Halbmesser (Welteinheiten)
	uint8_t form = 0;          ///< 0..15
	uint8_t layer = 1;         ///< modlayer::Layer::id
	uint16_t rotDeg = 0;
	uint32_t born = 0;         ///< Spielzeit
};
/// Einschlag (Spielschritt): size 1..3 (leichte Kanone .. Haubitze/Bombe), radius = Wirkungsradius der Waffe
void add(int worldX, int worldY, int size, unsigned radius);
const std::vector<Item> &items();
/// Deckkraft 0..1 nach Alter (Einblenden unter der Staubwolke, spaeter Verblassen)
float alphaOf(const Item &it);
void reset();
void saveFull(std::vector<int64_t> &out);
void loadFull(const std::vector<int64_t> &in);
}
