/*
	This file is part of Warzone 2100.
	Copyright (C) 1999-2004  Eidos Interactive
	Copyright (C) 2005-2020  Warzone 2100 Project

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
/***************************************************************************/
/*
 * piedef.h
 *
 * type defines for all pumpkin image library functions.
 *
 */
/***************************************************************************/

#ifndef _piedef_h
#define _piedef_h

/***************************************************************************/

#include "lib/framework/frame.h"
#include "lib/framework/vector.h"
#include <glm/fwd.hpp>
#include "pietypes.h"

#include <nonstd/optional.hpp>
using nonstd::optional;
using nonstd::nullopt;

struct iIMDShape;

/***************************************************************************/
/*
 *	Global ProtoTypes
 */
/***************************************************************************/
bool pie_Draw3DShape(const iIMDShape *shape, int frame, int team, PIELIGHT colour, int pieFlag, int pieFlagData, const glm::mat4 &modelMatrix, const glm::mat4 &viewMatrix, float stretchDepth = 0.f, bool onlySingleLevel = false);
// MOD (20.11.): genaue Trefferflaeche der Einheiten - solange ein Rekorder gesetzt ist, meldet pie_Draw3DShape jede gezeichnete
// Modellebene (ohne Leucht-/Schild-Effekte) mit ihrer Lage. nullptr schaltet ihn ab.
typedef void (*PiePickRecorder)(const iIMDShape *shape, const glm::mat4 &modelMatrix, void *user);
void pie_SetPickRecorder(PiePickRecorder recorder, void *user);
/// MOD (Wunsch 22.11. 22:54 "Glowmaps"): Leucht-Ebenen. Eine Modell-Ebene mit eigenem TYPE-Flag iV_IMD_ADDITIVE wird ueber diesen
/// Rueckruf gefragt: -1 = keine Leucht-Ebene (normal zeichnen), sonst Deckkraft 0..255 (additiv, unbeleuchtet; 0 = diesmal nicht zeichnen).
typedef int (*PieGlowLevelHook)(const iIMDShape *level, int pieFlag, const glm::mat4 &modelMatrix, const glm::mat4 &viewMatrix);
void pie_SetGlowLevelHook(PieGlowLevelHook hook);
void pie_Draw3DButton(const iIMDShape *shape, PIELIGHT teamcolour, const glm::mat4 &modelMatrix, const glm::mat4 &viewMatrix);
/// MOD (06.12., Hull-Forge-Effekte): folgende Modelle mit innerem Leuchten (glowAlpha 0..255 in glowColour) und/oder Durchsicht
/// (glassAlpha 255 = undurchsichtig) zeichnen, bis pie_ClearModelFx
void pie_SetModelFx(PIELIGHT glowColour, int glowAlpha, int glassAlpha, int glassMode = 0);
/// MOD (11.12.): zeichnet gerade eine Einheit im Bau (SupCom-Fabrik)? - dann kein Fern-Sprite/Symbol statt des Modells
bool pie_ModelFxIsBuildGhost();
/// MOD (Nutzer 06.12. 18:00 "die Glowmaps sollen an- und abgeschaltet werden koennen"): Leuchtkarten (<Textur>_glow.png) zeichnen
void pie_SetGlowMapsEnabled(bool enabled);
bool pie_GetGlowMapsEnabled();   ///< glassMode: 0 normal, 1 Kristall, 2 Klarglas
void pie_ClearModelFx();

void pie_GetResetCounts(size_t *pPieCount, size_t *pPolyCount);

/** Setup shadows and OpenGL lighting. */
void pie_BeginLighting(const Vector3f &light);
void pie_setShadows(bool drawShadows);

/** Set light parameters (display values, as scripts and saved games provide them) */
void pie_InitLighting();
void pie_Lighting0(LIGHTING_TYPE entry, const float value[4]);
glm::vec4 pie_GetLighting0(LIGHTING_TYPE entry);
/// MOD: Wetter/Nacht - Umgebungs- und Sonnenlicht nur fuer die Anzeige abdunkeln/faerben (1,1,1 = unveraendert)
void pie_SetLightingScale(const glm::vec3 &ambientScale, const glm::vec3 &diffuseScale);
/// MOD (05.12.): Tageslicht-Verstaerkung der Modelle (1 = keine) - piedraw bringt damit jede Texturseite auf dasselbe Niveau
void pie_SetModelDayBoost(float boost);
/// A light parameter in the form a scene shader needs it: decoded to linear while linear lighting is on
glm::vec4 pie_GetSceneLighting0(LIGHTING_TYPE entry);
/// MOD (27.11.): zusaetzliche Skalierung nur fuer den Boden (Gelaende und Wasser) - das helle Tageslicht soll nur das Gelaende treffen
void pie_SetTerrainLightingScale(const glm::vec3 &ambientScale, const glm::vec3 &diffuseScale);
/// wie pie_GetSceneLighting0, dazu die Boden-Skalierung
glm::vec4 pie_GetTerrainSceneLighting0(LIGHTING_TYPE entry);

void pie_InitializeInstancedRenderer();
/// Frees the mesh batch storage the renderer keeps across frames. For ending a match, so a finished
/// game's peak batch memory is not held for the rest of the session. Leaves the GPU buffers alone.
void pie_ReleaseMeshBatchMemory();
void pie_CleanUp();

enum class ShadowMode
{
	Fallback_Stencil_Shadows,
	Shadow_Mapping
};
bool pie_setShadowMode(ShadowMode mode);
ShadowMode pie_getShadowMode();
bool pie_setShadowCascades(uint32_t newValue);
uint32_t pie_getShadowCascades();

optional<bool> pie_supportsShadowMapping();
bool pie_setShadowMapResolution(uint32_t resolution);
uint32_t pie_getShadowMapResolution();

#endif // _piedef_h
