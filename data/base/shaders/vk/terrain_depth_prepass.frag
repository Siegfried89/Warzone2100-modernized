#version 450

layout(std140, set = 0, binding = 0) uniform cbuffer {
	mat4 ModelViewProjectionMatrix;
	mat4 ViewMatrix;
	mat4 ModelUVLightmapMatrix;   // MOD (01.12.): Pfuetzenkarte (Lage wie die Lichtkarte)
	vec4 modWet;                  // MOD (01.12.): x Naesse, y Pfuetzen, z Zeit, w Regenstaerke
};

layout(set = 1, binding = 0) uniform sampler2D modWetTex;

layout(location = 0) in vec3 viewNormal;
layout(location = 1) in vec2 uvLightmap;
layout(location = 2) in vec3 posModelSpace;
layout(location = 0) out vec4 FragColor;

#include "modwet.glsl"

void main()
{
	vec3 n = normalize(viewNormal);
	// Alpha = SSAO application weight (1.0 = full terrain AO); SSR uses (1 - A) as the reflector mask.
	float alpha = 1.0;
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
}
