// Version directive is set by Warzone when loading the shader
// (This shader supports GLSL 1.20 - 1.50 core.)

layout(std140) uniform cbuffer {
	mat4 ModelViewProjectionMatrix;
	mat4 ViewMatrix;
	mat4 ModelUVLightmapMatrix;   // MOD (01.12.): Pfuetzenkarte (Lage wie die Lichtkarte)
	vec4 modWet;                  // MOD (01.12.): x Naesse, y Pfuetzen, z Zeit, w Regenstaerke
};

#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
#define NEWGL
#endif

uniform sampler2D modWetTex;

#ifdef NEWGL
in vec3 viewNormal;
in vec2 uvLightmap;
in vec3 posModelSpace;
out vec4 FragColor;
#include "modwet.glsl"
#else
varying vec3 viewNormal;
varying vec2 uvLightmap;
varying vec3 posModelSpace;
#endif

void main()
{
	vec3 n = normalize(viewNormal);
	// Alpha = SSAO application weight (1.0 = full terrain AO); SSR uses (1 - A) as the reflector mask.
	float alpha = 1.0;
	#ifdef NEWGL
	// MOD (01.12.): Pfuetzen spiegeln echt (SSR); das Wasser liegt eben, bei Regen mit Ringen
	if (!modwDry())
	{
		float wetAmt, rim, deep;
		vec4 wm = texture(modWetTex, uvLightmap);
		float puddle = modwPuddle(wm, posModelSpace, wetAmt, rim, deep);
		// Spiegel sind die Pfuetzen und (Wunsch 16:20) nasse Strassen und Beton; nasse Erde glaenzt nur im Gelaende-Shader
		float hardW = wm.a * wetAmt;
		float refl = clamp(max(puddle * 0.9, hardW * 0.75), 0.0, 1.0);
		if (refl > 0.004)
		{
			vec3 wn = (puddle > 0.02) ? normalize(mix(modwWaterNormal(posModelSpace), vec3(0.0, 1.0, 0.0), 0.5)) : vec3(0.0, 1.0, 0.0);
			n = normalize(mix(n, normalize(mat3(ViewMatrix) * wn), clamp(max(puddle * 1.5, hardW), 0.0, 1.0)));
			alpha = 1.0 - refl;
		}
	}
	FragColor = vec4(n * 0.5 + 0.5, alpha);
	#else
	gl_FragColor = vec4(n * 0.5 + 0.5, alpha);
	#endif
}
