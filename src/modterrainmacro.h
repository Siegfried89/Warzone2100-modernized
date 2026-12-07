/*
	This file is part of Warzone 2100.
	Copyright (C) 2026  Warzone 2100 Project

	Warzone 2100 is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 2 of the License, or
	(at your option) any later version.

	Warzone 2100 is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with Warzone 2100; if not, write to the Free Software
	Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA
*/
/** @file modterrainmacro.h
 * MOD (07.12., Supreme-Commander-Studie "Upper Albedo" + "Terrain Normal Map"): je Karte gebackene Makrokarte des Gelaendes,
 * 4 Texel je Feld. R = Helligkeit (0,5 = unveraendert; Senken dunkler, Kuppen heller, nasser Boden am Ufer dunkler,
 * grossflaechige Flecken), G = Farbachse (0 kuehl/feucht .. 1 warm/trocken), B/A = Gelaendenormale x/z aus der bikubisch
 * geglaetteten Hoehe. Der Gelaende-Shader liest sie bikubisch. Ersetzt das fruehere prozedurale Rauschen (modcMacro).
 */

#pragma once

#include "lib/framework/vector.h"
#include <glm/vec4.hpp>

struct WorldMapState;
namespace gfx_api { struct texture; }

namespace modterrainmacro
{

/// Gelaende neu (Karte geladen/entladen): beim naechsten update() vollstaendig backen
void reset();
/// Hoehen im Feldbereich [x0,x1] x [y0,y1] haben sich geaendert (Krater, Planierung)
void markDirty(int x0, int y0, int x1, int y1);
/// backt bei Bedarf (vollstaendig oder den geaenderten Bereich, Teilbereiche hoechstens alle 0,5 s)
void update(const WorldMapState &mapState);
gfx_api::texture *texture();
/// x/y = 1/Kartenbreite/-hoehe (Felder), z = 1 wenn vorhanden
glm::vec4 params();

} // namespace modterrainmacro
