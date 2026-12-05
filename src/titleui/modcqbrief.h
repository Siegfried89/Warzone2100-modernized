// MOD (Wunsch 05.12. 01:11 "In Mayday Conflict Earth gibt es vor jeder Mission in der Missionsbesprechung immer so ein gruenes
// Gelaendegitternetz das das Gelaende zeigt, und darauf diverse Symbole von Einheiten, Gebaeuden und anderen Dingen. Das bitte auch
// uebernehmen und in den Conquest-Modus am linken Rand oben anzeigen lassen, je nach Gelaendeart huegelig oder flach. Und die
// Einheitensymbole etc. je nach Besetzung des jeweiligen Feldes draufsetzen."):
// Lagebild des Sektors unter der Maus (sonst des gewaehlten / des Hauptquartiers) als gruenes Drahtgitter mit taktischen Zeichen.
#pragma once

#include "lib/ivis_opengl/pietypes.h"

#include <string>
#include <vector>

namespace modcqbrief
{
enum Glyph
{
	G_INF = 0, G_ARMOUR, G_ARTY, G_AA, G_MIXED, G_AIR, G_SHIP, G_UNKNOWN,  // Verbaende / Besatzung (G_SHIP Flotte)
	G_BASE, G_SENSOR, G_FIRE, G_AIRBASE, G_TOWN, G_NUKE, G_SAT, G_HQ, G_LAB, G_CITY, G_PORT,   // Anlagen (G_TOWN Huetten, G_CITY Hochhaeuser, G_PORT Marinebasis)
	G_RESCUE, G_CONVOY, G_PILOT,                                            // Sondermissionen
	G_OIL, G_CRATER                                                         // am Boden, ohne Rahmen
};
enum Frame { F_FRIEND = 0, F_HOSTILE, F_NONE };

struct Symbol
{
	Glyph glyph = G_UNKNOWN;
	Frame frame = F_NONE;
	PIELIGHT colour = PIELIGHT();
	bool installation = false;     // Anlage: Balken auf dem Rahmen
	bool unconfirmed = false;      // nicht aufgeklaert: gestrichelter Rahmen
	int echelon = 0;               // 1 Kompanie (I), 2 Regiment (III), 3 Brigade (X), 4 Division (XX)
	int strength = 100;            // unter 100: Balken unter dem Rahmen
	int count = 1;                 // Bohrtuerme / Krater
	float edgeDx = 0.f, edgeDy = 0.f;   // ungleich 0: Verband am Rand (Richtung des Nachbarsektors, Spalte/Zeile) mit Pfeil
	bool outward = false;          // Pfeil nach aussen (Abmarsch), sonst nach innen (Anmarsch)
};

struct View
{
	int sector = -1, col = 0, row = 0;
	std::string title, subtitle;
	std::string terrain;           // "Mountains", "Plateau", "Desert", "Forest" ... (huegelig oder flach)
	float land = 1.f;
	std::vector<Symbol> symbols;
};

/// Hoehenbild der Region (Graustufen, Meer = 0), Sektor-Raster cols x rows
void setHeightImage(const std::string &path, int cols, int rows);
/// zeichnet das Lagebild in das Rechteck
void draw(float x0, float y0, float x1, float y1, const View &v);
void shutdown();
}
