// Version directive is set by Warzone when loading the shader
// (This shader supports GLSL 1.40 - 1.50 core.)

#include "view_position.glsl"
#include "distance_fog.glsl"
#include "srgb.glsl"
#include "mod_clouds.glsl"
#include "mod_space.glsl"

layout(std140) uniform cbuffer {
	vec4 fogColor;
	mat4 invProjectionMatrix;
	vec4 uvScaleClamp;
	float fogBegin;
	float fogEnd;
	float linearLighting;
	float padding1;
	vec4 dofParams;
	vec4 dofTexel;
	mat4 invViewMatrix;   // MOD (07.12.): Wolkenschicht
	vec4 cameraPos;
	vec4 cloudParams;
	vec4 cloudShape;
	vec4 cloudCtl;        // MOD (07.12. 14:47): x = Entstehungszeit, y = Bedeckungsschwelle
};
uniform sampler2D sceneTexture;
uniform sampler2D prepassDepth;

#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
#define NEWGL
#else
#define texture(tex, uv) texture2D(tex, uv)
#endif

#ifdef NEWGL
in vec2 texCoords;
#else
varying vec2 texCoords;
#endif

#ifdef NEWGL
out vec4 FragColor;
#else
// Uses gl_FragColor
#endif

const float SKY_DEPTH_THRESHOLD = 0.9999;

void main()
{
	vec2 uv = clamp(texCoords * uvScaleClamp.xy, vec2(0.0), uvScaleClamp.zw);
	vec3 lit = texture(sceneTexture, uv).rgb;
	vec3 result = lit;
	float depth = texture(prepassDepth, uv).r;
	if (depth < SKY_DEPTH_THRESHOLD)
	{
		float viewDist = length(wzGetViewPosition(texCoords, depth, invProjectionMatrix));
		// MOD: Schaerfentiefe - nur ausserhalb der Fokuszone, wenige Abtastungen (9), Radius waechst mit dem Abstand zur Fokuszone
		if (dofTexel.w > 0.0)
		{
			float farK = clamp((viewDist - dofParams.z) / max(dofParams.w, 1.0), 0.0, 1.0);
			float nearK = clamp((dofParams.y - viewDist) / max(dofParams.y * 0.5, 1.0), 0.0, 1.0);
			float coc = max(farK, nearK) * dofTexel.w;
			if (coc > 0.02)
			{
				float radius = coc * dofTexel.z;
				vec2 stepUv = dofTexel.xy * radius;
				vec2 diagUv = stepUv * 0.7071;
				vec3 sum = lit;
				sum += texture(sceneTexture, clamp(uv + vec2(stepUv.x, 0.0), vec2(0.0), uvScaleClamp.zw)).rgb;
				sum += texture(sceneTexture, clamp(uv - vec2(stepUv.x, 0.0), vec2(0.0), uvScaleClamp.zw)).rgb;
				sum += texture(sceneTexture, clamp(uv + vec2(0.0, stepUv.y), vec2(0.0), uvScaleClamp.zw)).rgb;
				sum += texture(sceneTexture, clamp(uv - vec2(0.0, stepUv.y), vec2(0.0), uvScaleClamp.zw)).rgb;
				sum += texture(sceneTexture, clamp(uv + diagUv, vec2(0.0), uvScaleClamp.zw)).rgb;
				sum += texture(sceneTexture, clamp(uv - diagUv, vec2(0.0), uvScaleClamp.zw)).rgb;
				sum += texture(sceneTexture, clamp(uv + vec2(diagUv.x, -diagUv.y), vec2(0.0), uvScaleClamp.zw)).rgb;
				sum += texture(sceneTexture, clamp(uv + vec2(-diagUv.x, diagUv.y), vec2(0.0), uvScaleClamp.zw)).rgb;
				lit = sum / 9.0;
				result = lit;
			}
		}
		float fogAmount = wzDistanceFogAmount(viewDist, fogBegin, fogEnd);
		if (linearLighting > 0.5)
		{
			// The fog fade was tuned for display values, so the mix runs in display space
			result = wzSrgbToLinear(mix(wzLinearToSrgb(lit), wzLinearToSrgb(fogColor.rgb), fogAmount));
		}
		else
		{
			result = mix(lit, fogColor.rgb, fogAmount);
		}
	}
	// Sky / no prepass geometry: skybox already applied its own fog in ScenePass.

	result = modApplyClouds(result, texCoords, depth, depth >= SKY_DEPTH_THRESHOLD, invProjectionMatrix, invViewMatrix, cameraPos.xyz, cloudParams, cloudShape, cloudCtl);   // MOD (07.12.)
	// MOD (12.12.): Hochorbit (cloudCtl.z > 0,5, Zeit in cloudCtl.w) - gestochen scharfer Sternenhimmel mit Nebeln und Milchstrasse statt
	// der Himmelstextur, Sonnenblendung (mod_space.glsl)
	if (cloudCtl.z > 0.5)
	{
		vec3 vpos = wzGetViewPosition(texCoords, 0.9995, invProjectionMatrix);
		vec3 wdir = normalize(mat3(invViewMatrix) * vpos);
		float pxAng = max(length(fwidth(wdir)), 1.0e-5);
		if (depth >= SKY_DEPTH_THRESHOLD)
		{
			// Planeten, Sonne und Monde liegen schon im Bild: dort keine Sterne
			float lumSky = dot(result, vec3(0.299, 0.587, 0.114));
			result += modSpaceSky(wdir, pxAng, cloudCtl.w) * (1.0 - smoothstep(0.02, 0.2, lumSky));
		}
		mat3 viewRot = transpose(mat3(invViewMatrix));
		vec3 sunV = normalize(viewRot * MOD_SPACE_SUN);
		// Ansichtsraum mit Blick entlang +z (pie_PerspectiveGet: frustum * scale(1, 1, -1))
		vec2 pixScr = vpos.xy / vpos.z;
		bool front = sunV.z > 0.05;
		vec2 sunScr = front ? sunV.xy / sunV.z : vec2(0.0);
		float vis = 0.0;
		if (front)
		{
			// verdeckt eine Plattform oder ein Schiff die Sonne? Tiefe an ihrer Bildstelle nachsehen
			vec3 v1 = wzGetViewPosition(texCoords + vec2(0.01), 0.9995, invProjectionMatrix);
			vec2 dpdt = (v1.xy / v1.z - pixScr) / 0.01;
			vec2 sunTex = texCoords + (sunScr - pixScr) / dpdt;
			if (sunTex.x > 0.0 && sunTex.y > 0.0 && sunTex.x < 1.0 && sunTex.y < 1.0)
			{
				float sd = texture(prepassDepth, clamp(sunTex * uvScaleClamp.xy, vec2(0.0), uvScaleClamp.zw)).r;
				vis = sd >= SKY_DEPTH_THRESHOLD ? 1.0 : 0.0;
			}
			else
			{
				vis = 0.5;   // knapp ausserhalb des Bildes: noch etwas Schein
			}
		}
		vec3 fwd = normalize(mat3(invViewMatrix) * vec3(0.0, 0.0, 1.0));
		result += modSpaceGlare(wdir, fwd, pixScr, sunScr, front, vis);
	}
	#ifdef NEWGL
	FragColor = vec4(result, 1.0);
	#else
	gl_FragColor = vec4(result, 1.0);
	#endif
}
