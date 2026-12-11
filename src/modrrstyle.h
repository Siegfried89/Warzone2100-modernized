/*
	This file is part of Warzone 2100 / Collapse Protocol.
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
/// MOD (Wunsch 07.12. 17:47 "Tiefenbasen ... Diesen Look und diese Farben moechte ich ... Erstelle eine ganze Flotte wie hier, und Gebaeude,
/// die alle denselben stil haben"): im Untergrund zeigen die Gebaeude den Rock-Raiders-Stil (eigene Modelle modrr_*.pie aus
/// tools/collapse/rr_buildings_gen.py). Nur die Anzeige - Werte, Groesse, Anschluesse der Waffen bleiben.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>
#include "lib/ivis_opengl/pietypes.h"   // PIELIGHT

struct STRUCTURE;
struct STRUCTURE_STATS;
struct iIMDShape;

namespace modrrstyle
{
/// Rock-Raiders-Modell fuer dieses Gebaeude (nur im Untergrund und nur fuer passende Arten und Groessen), sonst nullptr
const iIMDShape *displayModel(const STRUCTURE *psStructure);
/// Anzeige-Groesse des Rock-Raiders-Modells (wie die Original-Modelle bzw. nach der Grundflaeche)
float displayScale(const STRUCTURE *psStructure, const iIMDShape *rrModel);
/// farbiges Umgebungslicht des Rock-Raiders-Gebaeudes (Kristalle gruen, Rundumleuchten orange); unveraendert, wenn es keines ist
void ambientLight(const STRUCTURE *psStructure, PIELIGHT &colour, unsigned &rangeTiles);
/// (10.12.) Minenlampe (A0ModMineLamp)?
bool isMineLamp(const STRUCTURE_STATS *st);
/// (10.12.) Minenlampe fuer alle Spieler baubar machen (jeden Spielschritt, billig)
void ensureLampAvailable();
/// farbige Lichtlachen am Boden unter den Rock-Raiders-Gebaeuden (additiv, nach den Gebaeuden im 3D-Bild aufrufen); (10.12.) dazu der
/// Lichtschein der Minenlampen
void drawGlows(const glm::mat4 &viewMatrix);
}
