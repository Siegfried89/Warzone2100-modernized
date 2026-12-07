// SPDX-License-Identifier: GPL-2.0-or-later

/*
	This file is part of Warzone 2100.
	Copyright (C) 2026  Warzone 2100 Project (https://github.com/Warzone2100)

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
/** @file planar_reflection.h
 * MOD (07.12., Supreme-Commander-Wasser): Spiegelkarte fuer Wasser und Pfuetzen. Die Szene (Gelaende + Modelle) wird an der
 * Wasserebene gespiegelt in ein eigenes Ziel gezeichnet und danach auf die spiegelnden Flaechen gesetzt. Ersetzt die
 * frueheren Bildschirm-Spiegelungen (SSR), die nur zeigen konnten, was schon im Bild war, und stark pixelten.
 */

#pragma once

#include "lib/ivis_opengl/gfx_api.h"
#include "warzoneconfig.h"

namespace reflection
{

/// Stufe der Spiegelkarte (Einstellung "ssr" bleibt der Schluessel in der Konfiguration)
struct ReflectionSettings
{
	bool enabled = false;
	uint32_t divisor = 2;   // 1 = volle Aufloesung, 2 = halbe
	bool models = true;     // Einheiten und Gebaeude mitspiegeln
};

ReflectionSettings settingsFor(SSR_MODE mode);
/// settingsFor(war_getSsrMode()); bei Naesse (modwet) immer an, damit die Pfuetzen spiegeln.
ReflectionSettings activeSettings();
/// Spiegelt das Wasser (Einstellung an, Normal Mapping, Karte hat Wasser)? Sonst spiegeln nur die Pfuetzen.
bool waterReflections();

void recordGenerate(const gfx_api::RenderPassContext& passCtx);
void recordCompose(const gfx_api::RenderPassContext& passCtx);

} // namespace reflection
