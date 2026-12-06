// Version directive is set by Warzone when loading the shader
// (This shader supports GLSL 1.20 - 1.50 core.)

//#pragma debug(on)

// constants overridden by WZ when loading shaders (do not modify here in the shader source!)
layout(std140) uniform globaluniforms {
	mat4 ProjectionMatrix;
	mat4 ViewMatrix;
	mat4 ShadowMapMVPMatrix;
	vec4 cameraPos;
	vec4 lightPosition;
	vec4 sceneColor;
	vec4 ambient;
	vec4 diffuse;
	vec4 specular;
	vec4 fogColor;
	vec4 fogRange;
	float graphicsCycle;
	float WZ_MIP_LOAD_BIAS;
	float pad0;
	float pad1;
};

layout(std140) uniform meshuniforms {
	int tcmask;
	int normalmap;
	int specularmap;
	int hasTangents;
	int fogOutput;
	int encodeOutput;
	int linearLighting;
};

layout(std140) uniform instanceuniforms {
	mat4 ModelMatrix;
	mat4 NormalMatrix;
	vec4 colour;
	vec4 teamcolour;
	float stretch;
	float animFrameNumber;
	int ecmEffect;
	int alphaTest;
};
//

uniform sampler2D Texture; // diffuse map
uniform sampler2D TextureTcmask; // tcmask
uniform sampler2D TextureNormal; // normal map
uniform sampler2D TextureSpecular; // specular map



#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
#define NEWGL
#else
#define texture(tex,uv,bias) texture2D(tex,uv,bias)
#endif

#ifdef NEWGL
in vec3 posViewSpace;
in vec3 normal;
in vec3 lightDir;
in vec3 halfVec;
in vec2 texCoord;
in mat3 TangentSpaceMatrix;
in vec3 posLocal; // MOD: Punkt im Modell (Wuestentarn)
#else
varying vec3 posViewSpace;
varying vec3 normal;
varying vec3 lightDir;
varying vec3 halfVec;
varying vec2 texCoord;
varying mat3 TangentSpaceMatrix;
varying vec3 posLocal;
#endif

#ifdef NEWGL
out vec4 FragColor;
#else
// Uses gl_FragColor
#endif

#include "tangentspace.glsl"
#include "distance_fog.glsl"
#include "srgb.glsl"
#if defined(GL_ES) && (__VERSION__ < 300)
#define MODCAMO_NO_DERIVATIVES
#endif
#include "modcamo.glsl"

void main()
{
	vec4 diffuseMap = texture(Texture, texCoord, WZ_MIP_LOAD_BIAS);

	if ((alphaTest != 0) && (diffuseMap.a <= 0.5))
	{
		discard;
	}

	// Normal map implementations
	vec3 N = normal;
	if (normalmap != 0)
	{
		vec3 normalFromMap = texture(TextureNormal, texCoord, WZ_MIP_LOAD_BIAS).xyz;

		N = wzDecodeNormalMap(normalFromMap, hasTangents, TangentSpaceMatrix, mat3(NormalMatrix));
	}
	N = normalize(N);

	// Сalculate and combine final lightning
	vec3 L = normalize(lightDir);
	float lambertTerm = max(dot(N, L), 0.0); //diffuse light
	// ambient light maxed for classic models to keep results similar to original
	float ambientBoost = (specularmap == 1) ? 1.0 : 2.0; // MOD (26.11.): Glanzkarte "_glint" (2) bleibt hell wie ein klassisches Modell

	float specularMapValue = 0.f;
	float gaussianTerm = 0.f;
	float modMirrorTerm = 0.f; // MOD (20.11.): Spiegelglanz (siehe unten)
	float vanillaFactor = 0.0; // Classic models shouldn't use diffuse light
	if (lambertTerm > 0.0 && specularmap != 0)
	{
		specularMapValue = texture(TextureSpecular, texCoord, WZ_MIP_LOAD_BIAS).r;

		// Gaussian specular term computation
		vec3 H = normalize(halfVec);
		float exponent = acos(dot(H, N)) / 0.33; //0.33 is shininess
		gaussianTerm = exp(-(exponent * exponent));
		// MOD (Wunsch 20.11. "Die Specularmaps der Solarpanele deutlich kraeftiger machen ..., dass man deutliche Sonnenreflexionen sehen
		// kann"): Glanzkarten-Werte ueber 0,75 sind Spiegelflaechen (Solarzellen, blanker Stahl) - zusaetzlich zum breiten Glanz ein
		// scharfer, heller Sonnenreflex (bis 2,2-fach, Keulenbreite 0,11 statt 0,33). Werte bis 0,75 bleiben wie bisher.
		float mirror = clamp((specularMapValue - 0.75) * 4.0, 0.0, 1.0);
		float mirrorExp = acos(clamp(dot(H, N), -1.0, 1.0)) / 0.11;
		modMirrorTerm = mirror * 2.2 * exp(-(mirrorExp * mirrorExp));
		// MOD (20.11. nachmittags): glatte Spiegelflaechen haben eine ENGERE Glanzkeule - der breite Glanz wird dort schwaecher, sonst
		// werden Solarzellen ueber ~20 Grad Blickwinkel ganz weiss; so blitzen einzelne Zellen (Funkeln), der Rest bleibt blau
		gaussianTerm *= 1.0 - 0.75 * mirror;

		vanillaFactor = (specularmap == 1) ? 1.0 : 0.0; // Neutralize factor for spec map (MOD 26.11.: nicht bei "_glint")
	}

	// Calculate and combine final lighting
	vec4 light;
	if (linearLighting != 0)
	{
		// The model lighting was tuned for display values, so it is evaluated in display space
		vec3 albedoD = wzLinearToSrgb(diffuseMap.rgb);
		vec3 lightD = wzLinearToSrgb(sceneColor.rgb);
		lightD += wzLinearToSrgb(specular.rgb) * gaussianTerm * lambertTerm * specularMapValue;
		lightD += wzLinearToSrgb(specular.rgb) * modMirrorTerm * lambertTerm;
		lightD += wzLinearToSrgb(diffuse.rgb) * lambertTerm * albedoD * vanillaFactor;
		lightD += wzLinearToSrgb(ambient.rgb) * albedoD * ambientBoost;
		light = vec4(wzSrgbToLinear(lightD), 1.0);
	}
	else
	{
		light = sceneColor;
		light += specular * gaussianTerm * lambertTerm * vec4(vec3(specularMapValue), 1.0);
		light += specular * modMirrorTerm * lambertTerm * vec4(1.0, 1.0, 1.0, 0.0);
		light += diffuse * lambertTerm * diffuseMap * vanillaFactor;
		vec4 boostedAmbient = ambient * diffuseMap;
		boostedAmbient.rgb *= ambientBoost;
		light += boostedAmbient;
	}

	vec4 fragColour;
	if (tcmask != 0)
	{
		// Get mask for team colors from texture
		float maskAlpha = texture(TextureTcmask, texCoord, WZ_MIP_LOAD_BIAS).r;
		// MOD (18.11./05.12.): Spielerfarben sind Tarnmuster statt fester Teamfarbe (modcamo.glsl)
		vec4 tc = modCamoActive(teamcolour) ? modCamoColour(posLocal, teamcolour) : teamcolour;

		// Apply color using grain merge with tcmask
		if (linearLighting != 0)
		{
			// Grain merge (neutral at 0.5) and the color multiply also run in display space, as tuned
			vec4 blended = modCamoBlend(vec4(wzLinearToSrgb(light.rgb), light.a), tc, maskAlpha, modCamoActive(teamcolour), modCamoStructure(teamcolour));
			fragColour = vec4(wzSrgbToLinear(max(blended.rgb, vec3(0.0)) * wzLinearToSrgb(colour.rgb)), blended.a * colour.a);
		}
		else
		{
			vec4 blended = modCamoBlend(light, tc, maskAlpha, modCamoActive(teamcolour), modCamoStructure(teamcolour));
			fragColour = blended * colour;
		}
	}
	else
	{
		fragColour = (linearLighting != 0)
			? vec4(wzSrgbToLinear(wzLinearToSrgb(light.rgb) * wzLinearToSrgb(colour.rgb)), light.a * colour.a)
			: light * colour;
	}

	if (modCrystalActive(teamcolour))   // MOD (06.12.): Kristall-Material (Hull Forge; Blickrichtung aus dem Halbvektor angenaehert)
	{
		vec4 cr = modCrystalShade(N, L, normalize(2.0 * normalize(halfVec) - L), posLocal, teamcolour.rgb, colour.a);
		fragColour = vec4((linearLighting != 0) ? wzSrgbToLinear(cr.rgb) : cr.rgb, cr.a);
	}
	else if (modClearGlassActive(teamcolour))   // MOD (06.12.): Klarglas (Hull Forge)
	{
		vec3 litD = (linearLighting != 0) ? wzLinearToSrgb(fragColour.rgb) : fragColour.rgb;
		vec4 cg = modClearGlassShade(N, L, normalize(2.0 * normalize(halfVec) - L), litD, teamcolour.rgb, colour.a);
		fragColour = vec4((linearLighting != 0) ? wzSrgbToLinear(cg.rgb) : cg.rgb, cg.a);
	}

	if (ecmEffect > 0)
	{
		fragColour.a = 0.66 + 0.66 * graphicsCycle;
	}
	if (fogRange.z > 0.5 && fogOutput != WZ_FOG_OUTPUT_DISABLED)
	{
		float fogAmount = wzDistanceFogAmount(length(posViewSpace), fogRange.x, fogRange.y);
		fragColour.rgb = wzApplyForwardFog(fragColour.rgb, fragColour.a, fogAmount, fogColor.rgb, fogOutput, int(fogRange.w));
	}

	if (encodeOutput != 0)
	{
		// Drawn outside the scene, so nothing downstream will encode this for display
		fragColour.rgb = wzLinearToSrgb(fragColour.rgb);
	}

	#ifdef NEWGL
	FragColor = fragColour;
	#else
	gl_FragColor = fragColour;
	#endif
}
