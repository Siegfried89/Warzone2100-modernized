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
/** @file fog_pass.cpp
 * Deferred distance-fog fullscreen pass.
 */

#include "fog_pass.h"

#include "display3d.h"
#include "display3d_render_graph.h"
#include "display3d_render_internal.h"

#include "lib/framework/frame.h"
#include "lib/ivis_opengl/gfx_api.h"
#include "lib/ivis_opengl/piestate.h"

#include "modclouds.h"   // MOD (07.12. 14:47)
#include "modspacemap.h"   // MOD (12.12.): Hochorbit-Himmel
#include "modheadlights.h"   // MOD (12.12.): Scheinwerferkegel als Lichtvolumen
#include "modwet.h"
#include "lighting.h"
#include "modlayer.h"

#include <glm/gtc/matrix_inverse.hpp>
#include <algorithm>

namespace fog_pass
{

namespace
{
bool s_depthOfField = false;   // (Nutzer 07.12. 12:34) Standard aus
}

void setDepthOfField(bool enabled) { s_depthOfField = enabled; }
bool depthOfFieldEnabled() { return s_depthOfField; }

void recordApply(const gfx_api::RenderPassContext& passCtx)
{
	ASSERT(passCtx.readCount() == 2, "FogApply: 0 color, 1 prepass depth");
	gfx_api::abstract_texture* scene = passCtx.getRead(0);
	gfx_api::abstract_texture* depth = passCtx.getRead(1);
	if (scene == nullptr || depth == nullptr
		|| !pie_IsInGame3DFrameContextReady())
	{
		return;
	}

	const RENDER_STATE renderState = getCurrentRenderState();
	const auto& fc = pie_GetInGame3DFrameContext();

	gfx_api::constant_buffer_type<SHADER_SCENE_FOG> constants {};
	constants.fogColor = pie_SceneColourToVec4(pie_GetFogColour());
	constants.invProjectionMatrix = glm::inverse(fc.perspectiveMatrix);
	display3d_fillPassReadUvScaleClamp(passCtx, 1, constants.uvScaleClamp);
	constants.fogBegin = renderState.fogBegin;
	constants.fogEnd = renderState.fogEnd;
	if (pie_GetFogSuppressed() || !pie_GetFogEnabled())   // (07.12.) Durchgang laeuft auch ohne Nebel (Wolken, Schaerfentiefe)
	{
		// MOD (30.11.): kein Nebel im Untergrund - der Durchgang bleibt (Schaerfentiefe), der Nebel beginnt erst weit hinter allem
		constants.fogBegin = 1.0e9f;
		constants.fogEnd = 2.0e9f;
	}
	constants.linearLighting = gfx_api::context::get().linearLightingEnabled() ? 1.f : 0.f;

	// MOD: Schaerfentiefe (reine Bildschirmdarstellung, hat mit dem Spielablauf nichts zu tun):
	// Fokus = Kameraabstand zum Blickpunkt; scharf von 55 % bis 160 % davon, dahinter/davor weicher Uebergang bis zum groessten Radius.
	{
		const float focus = std::max(getViewDistance(), 300.f);
		const auto dims = gfx_api::context::get().getRenderTargetDimensions(scene)
			.value_or(std::pair<uint32_t, uint32_t>{1, 1});
		const float w = static_cast<float>(std::max<uint32_t>(dims.first, 1));
		const float h = static_cast<float>(std::max<uint32_t>(dims.second, 1));
		const float viewportHeight = h * constants.uvScaleClamp.y;
		constants.dofParams = glm::vec4(focus, focus * 0.55f, focus * 1.6f, focus * 1.2f);
		constants.dofTexel = glm::vec4(1.f / w, 1.f / h, 2.6f * viewportHeight / 1080.f, s_depthOfField ? 1.f : 0.f);   // w = 0: aus
	}
	// MOD (07.12.): Wolkenschicht (mod_clouds.glsl) - gleiches Muster und gleiche Zeit wie die Wolkenschatten (modwet::uniform),
	// sichtbar erst beim Herauszoomen (Kamerahoehe), nicht im Untergrund/Orbit (dort kein Regen-/Wolkenwetter: Deckkraft 0)
	{
		constants.invViewMatrix = glm::inverse(fc.viewMatrix);
		constants.cameraPos = glm::vec4(fc.cameraPos, 1.f);
		const glm::vec4 wet = modwet::uniform();
		const bool sky = modlayer::current() == modlayer::SURFACE && !pie_GetFogSuppressed();
		const float camH = fc.cameraPos.y;
		// Kamera: nah ~600-900, ganz herausgezoomt ~1900 Hoehe - die Schicht liegt dazwischen (Hoehe einstellbar, modclouds) und blendet
		// ein, sobald die Kamera ueber ihre Unterkante steigt
		const float base = modclouds::baseHeight();
		const float opacity = sky ? std::clamp((camH - (base + 200.f)) / 500.f, 0.f, 1.f) * 0.95f : 0.f;   // (12.12.) dichter, wie die Morrowind-Bilder
		constants.cloudParams = glm::vec4(modclouds::windTime(), wet.w, opacity, base);
		// z = Hochorbit (Sternenhimmel + Sonnenblendung in mod_space.glsl), w = Zeit fuers Funkeln (s)
		constants.cloudCtl = glm::vec4(modclouds::evolveTime(), modclouds::coverThreshold(), modspacemap::active() ? 1.f : 0.f,
		                               static_cast<float>(realTime % 600000u) / 1000.f);
		// (12.12.) Richtung ZUR Sonne: getTheSun() zeigt die Lichtrichtung (von der Sonne nach unten, y < 0) - vorher falsch herum, damit kam
		// das Licht der Wolken von unten (flache, gleichmaessig weisse Kuppen ohne Relief)
		glm::vec3 sun = -getTheSun();
		if (glm::length(sun) < 1e-3f) { sun = glm::vec3(0.f, 1.f, 0.f); }
		sun = glm::normalize(sun);
		constants.cloudShape = glm::vec4(modclouds::thickness(), sun.x, sun.y, sun.z);   // x = Dicke, yzw = zur Sonne
	}
	// MOD (12.12.): sichtbare Scheinwerferkegel als Lichtvolumen (scene_fog.frag modBeamIntegral)
	constants.beamCtl = glm::vec4(static_cast<float>(modheadlights::fogBeams(constants.beamA, constants.beamB, 48)), 0.f, 0.f, 0.f);
	display3d_drawFullscreenTriangle<gfx_api::SceneFogPSO>(constants, scene, depth);
}

} // namespace fog_pass
