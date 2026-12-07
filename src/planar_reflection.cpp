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
/** @file planar_reflection.cpp
 * MOD (07.12., Nutzer 00:34 "Spiegelungen im Wasser ... extrem pixelig" + Supreme-Commander-Studie): Spiegelkarte.
 *
 * Die Szene wird von der an der Wasserebene gespiegelten Kamera in ein eigenes Ziel gezeichnet (halbe Aufloesung,
 * nur Gelaende und undurchsichtige Modelle - kein Wasser, keine Decals, keine Effekte). Zwei Kniffe halten das billig:
 *  - die Nahebene der Projektion wird schraeg auf die Wasserebene gelegt (Lengyel, "Oblique View Frustum Depth
 *    Projection and Clipping", 2005): alles unter Wasser faellt weg, ohne dass ein Grafikprogramm geaendert wird;
 *  - das Bild wird zusaetzlich waagerecht gespiegelt, damit die Dreiecke ihre Drehrichtung behalten (die Rueckseiten-
 *    Unterdrueckung aller Grafikprogramme bleibt gueltig); die Zusammensetzung liest dafuer bei 1 - u. Flaches Gelaende
 *    zeigt der gespiegelten Kamera seine Rueckseite und faellt weg - wie in echtem Wasser sieht man von oben nur Klippen,
 *    Gebaeude, Einheiten und den Himmel.
 * Die Zusammensetzung (scene_compose_reflection.frag) setzt die Karte nach Fresnel auf Wasser und Pfuetzen.
 * Sie ersetzt die frueheren Bildschirm-Spiegelungen (SSR) vollstaendig.
 */

#include "planar_reflection.h"

#include "display3d.h"
#include "display3d_render_graph.h"
#include "display3d_render_internal.h"
#include "lighting.h"
#include "modwet.h"
#include "terrain.h"

#include "lib/framework/frame.h"
#include "lib/ivis_opengl/gfx_pipelines.h"
#include "lib/ivis_opengl/piedraw.h"
#include "lib/ivis_opengl/piefunc.h"
#include "lib/ivis_opengl/pielight_convert.h"
#include "lib/ivis_opengl/piematrix.h"
#include "lib/ivis_opengl/piestate.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cstdint>

namespace reflection
{

static constexpr ReflectionSettings kPresets[] = {
	/* OFF    */ {false, 2, false},
	/* LOW    */ {true,  2, false},
	/* NORMAL */ {true,  2, true},
	/* HIGH   */ {true,  1, true},
	/* ULTRA  */ {true,  1, true},
};
static_assert(sizeof(kPresets) / sizeof(kPresets[0]) == static_cast<size_t>(SSR_MODE::ULTRA) + 1,
	"SSR_MODE and kPresets must stay in sync");

ReflectionSettings settingsFor(SSR_MODE mode)
{
	const size_t i = static_cast<size_t>(mode);
	ASSERT_OR_RETURN(ReflectionSettings{}, i < sizeof(kPresets) / sizeof(kPresets[0]), "bad SSR_MODE");
	return kPresets[i];
}

bool waterReflections()
{
	return settingsFor(war_getSsrMode()).enabled
		&& getTerrainShaderQuality() == TerrainShaderQuality::NORMAL_MAPPING
		&& terrainHasWater();
}

ReflectionSettings activeSettings()
{
	ReflectionSettings s = settingsFor(war_getSsrMode());
	if (!waterReflections())
	{
		s.enabled = false;
	}
	if (!s.enabled && modwet::reflectionsActive())
	{
		s = ReflectionSettings{true, 2, true};   // nur Pfuetzen: halbe Aufloesung genuegt, sie sind klein und unruhig
	}
	return s;
}

namespace
{

constexpr float INTENSITY = 1.6f;     // Gesamtverstaerkung ueber Fresnel
constexpr float F0_WATER = 0.2f;      // Spiegelanteil beim Blick von oben
constexpr float DISTORTION = 90.f;    // seitliche Verzerrung durch die Wellen-Neigung (Welteinheiten)
constexpr float PLANE_BIAS = 4.f;     // Schnittebene knapp unter dem Wasserspiegel: kein Spalt am Ufer

float s_planeHeight = 0.f;

glm::mat4 mirrorAtHeight(float h)
{
	glm::mat4 m(1.f);
	m[1][1] = -1.f;
	m[3][1] = 2.f * h;
	return m;
}

/// Lengyel: die Nahebene der Projektion P wird die Ebene clipPlane (im Raum, auf den P wirkt; sichtbar wo dot >= 0)
glm::mat4 obliqueNearPlane(glm::mat4 P, const glm::vec4& clipPlane)
{
	const glm::mat4 invP = glm::inverse(P);
	const glm::vec4 planeClip = glm::transpose(invP) * clipPlane;
	const glm::vec4 cornerClip(planeClip.x >= 0.f ? 1.f : -1.f, planeClip.y >= 0.f ? 1.f : -1.f, 1.f, 1.f);
	const glm::vec4 q = invP * cornerClip;
	const glm::vec4 row4(P[0][3], P[1][3], P[2][3], P[3][3]);
	const float denom = glm::dot(clipPlane, q);
	if (std::abs(denom) < 1e-6f)
	{
		return P;
	}
	const glm::vec4 row3 = (2.f * glm::dot(row4, q) / denom) * clipPlane - row4;
	P[0][2] = row3.x;
	P[1][2] = row3.y;
	P[2][2] = row3.z;
	P[3][2] = row3.w;
	return P;
}

} // namespace

void recordGenerate(const gfx_api::RenderPassContext& passCtx)
{
	if (!pie_IsInGame3DFrameContextReady())
	{
		return;
	}
	float h = 0.f;
	const bool waterInView = terrainReflectionPlane(h);
	if (!(waterInView && waterReflections()) && !modwet::reflectionsActive())
	{
		return;   // nichts Spiegelndes im Bild: das Ziel bleibt leer
	}
	s_planeHeight = h;

	gfx_api::abstract_texture* shadowMap = (passCtx.readCount() > 0) ? passCtx.getRead(0) : nullptr;
	const auto& fc = pie_GetInGame3DFrameContext();
	const glm::mat4 mirror = mirrorAtHeight(h);
	const glm::mat4 view = fc.viewMatrix * mirror;
	const glm::vec4 planeWorld(0.f, 1.f, 0.f, -(h - PLANE_BIAS));
	const glm::vec4 planeView = glm::transpose(glm::inverse(view)) * planeWorld;
	const glm::mat4 flipX = glm::scale(glm::mat4(1.f), glm::vec3(-1.f, 1.f, 1.f));
	const glm::mat4 projection = flipX * obliqueNearPlane(fc.perspectiveMatrix, planeView);
	const Vector3f cameraPos(fc.cameraPos.x, 2.f * h - fc.cameraPos.y, fc.cameraPos.z);
	const Vector3f sunPos = -getTheSun();

	pie_SetFogStatus(true);
	drawTerrain(projection * view, view, cameraPos, sunPos, fc.shadowCascadesInfo, shadowMap, fc.pointLights);
	if (activeSettings().models)
	{
		pie_DrawAllMeshes(fc.currentGameFrame, projection, view, cameraPos, fc.shadowCascadesInfo, shadowMap, fc.pointLights,
			MeshDepthPassMode::None, MeshDrawParts::Opaque, MeshFogMode::Disabled);
	}
}

void recordCompose(const gfx_api::RenderPassContext& passCtx)
{
	ASSERT(passCtx.readCount() == 5, "reflection compose: 0 scene, 1 reflection, 2 normals, 3 depth, 4 reflection depth");
	gfx_api::abstract_texture* scene = passCtx.getRead(0);
	gfx_api::abstract_texture* reflTex = passCtx.getRead(1);
	gfx_api::abstract_texture* prepassNormals = passCtx.getRead(2);
	gfx_api::abstract_texture* prepassDepth = passCtx.getRead(3);
	gfx_api::abstract_texture* reflDepth = passCtx.getRead(4);
	if (scene == nullptr || reflTex == nullptr || prepassNormals == nullptr || prepassDepth == nullptr || reflDepth == nullptr
		|| !pie_IsInGame3DFrameContextReady())
	{
		return;
	}

	const auto& fc = pie_GetInGame3DFrameContext();
	gfx_api::constant_buffer_type<SHADER_SCENE_COMPOSE_REFLECTION> constants {};
	constants.invProjectionMatrix = glm::inverse(fc.perspectiveMatrix);
	constants.projectionMatrix = fc.perspectiveMatrix;

	const float skyScale = std::max(getCurrentSkyboxScale(), 1.f);
	const glm::mat3 invViewRot = glm::inverse(glm::mat3(fc.viewMatrix));
	const glm::mat3 invWind = glm::mat3(glm::rotate(glm::mat4(1.f), glm::radians(-getCurrentSkyboxWindAngle()), glm::vec3(0.f, 1.f, 0.f)));
	const glm::mat3 invScale(
		glm::vec3(1.f / skyScale, 0.f, 0.f),
		glm::vec3(0.f, 2.f / skyScale, 0.f),
		glm::vec3(0.f, 0.f, 1.f / skyScale));
	constants.viewToSkyLocal = glm::mat4(invScale * invWind * invViewRot);

	constants.upView = glm::vec4(glm::normalize(glm::mat3(fc.viewMatrix) * glm::vec3(0.f, 1.f, 0.f)), 0.f);
	constants.invViewMatrix = glm::inverse(fc.viewMatrix);
	constants.bedParams = terrainBedHeightParams();
	const auto& renderState = getCurrentRenderState();
	const glm::vec4 fog = pielightToRGBAVec4(renderState.fogColour);
	constants.skyFogColor = glm::vec4(fog.r, fog.g, fog.b, renderState.fogEnabled ? 1.f : 0.f);
	constants.params = glm::vec4(s_planeHeight, DISTORTION, 0.f, 0.f);
	constants.intensity = INTENSITY;
	constants.F0 = F0_WATER;
	constants.linearLighting = gfx_api::context::get().linearLightingEnabled() ? 1.f : 0.f;
	gfx_api::texture* skybox = pie_Skybox_GetTexture();
	constants.skyboxAvailable = (skybox != nullptr) ? 1.f : 0.f;
	display3d_fillPassReadUvScaleClamp(passCtx, 0, constants.sceneUvScaleClamp);
	display3d_fillPassReadUvScaleClamp(passCtx, 1, constants.reflUvScaleClamp);
	display3d_fillPassReadUvScaleClamp(passCtx, 2, constants.normalsUvScaleClamp);
	display3d_fillPassReadUvScaleClamp(passCtx, 3, constants.depthUvScaleClamp);
	display3d_fillPassReadUvScaleClamp(passCtx, 4, constants.reflDepthUvScaleClamp);
	gfx_api::abstract_texture* bed = terrainBedHeightTexture();
	display3d_drawFullscreenTriangle<gfx_api::SceneComposeReflectionPSO>(constants, scene, reflTex, prepassNormals, prepassDepth, reflDepth, skybox,
		bed ? bed : prepassDepth);
}

} // namespace reflection
