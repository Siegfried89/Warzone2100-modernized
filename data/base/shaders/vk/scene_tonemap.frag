#version 450

layout(std140, set = 0, binding = 0) uniform cbuffer {
	vec4 uvScaleClamp;
	float tonemapKnee;
	float encodeOutput;
	float padding0;
	float padding1;
	vec4 bloomUvScaleClamp; // of bloom level 0
	vec4 bloomParams;       // xy = 1 / bloom level 0 size, z = tent radius, w = bloom strength (0 = no bloom)
	vec4 hazeParams;        // MOD: Hitzeflimmern - x Zeit (s), y Anzahl, z Staerke, w Seitenverhaeltnis
	vec4 hazeSources[16];   // u, v, Radius (in v), Staerke
};

layout(set = 1, binding = 0) uniform sampler2D sceneTexture;
layout(set = 1, binding = 1) uniform sampler2D bloomTexture;

layout(location = 0) in vec2 texCoords;
layout(location = 0) out vec4 FragColor;

#include "srgb.glsl"
#include "bloom_tent.glsl"

// Leaves values below the knee unchanged and rolls values above it off smoothly toward 1
vec3 tonemapShoulder(vec3 color, float knee)
{
	vec3 excess = max(color - vec3(knee), vec3(0.0));
	float headroom = max(1.0 - knee, 1e-4);
	vec3 shoulder = headroom * (vec3(1.0) - exp(-excess / headroom));
	return min(color, vec3(knee)) + shoulder;
}

void main()
{
	// MOD (06.12., wie C&C3): Hitzeflimmern ueber Explosionen und Feuern - das Bild wird dort leicht und laufend verschoben
	vec2 hazeOffset = vec2(0.0);
	int hazeCount = int(hazeParams.y + 0.5);
	for (int i = 0; i < 16; i++)
	{
		if (i >= hazeCount) { break; }
		vec4 hs = hazeSources[i];
		vec2 d = texCoords - hs.xy;
		d.x *= hazeParams.w;
		float dist = length(d) / max(hs.z, 1e-4);
		if (dist >= 1.0) { continue; }
		float fall = (1.0 - dist) * (1.0 - dist) * hs.w;
		float t = hazeParams.x;
		vec2 wob = vec2(sin(texCoords.y * 173.0 + t * 9.1 + float(i) * 1.7) + 0.5 * sin(texCoords.y * 61.0 - t * 5.3),
		                cos(texCoords.x * 151.0 + t * 7.7 + float(i) * 2.3) + 0.5 * cos(texCoords.x * 47.0 + t * 4.1));
		hazeOffset += wob * fall * hs.z * 0.012 * hazeParams.z;
	}
	vec2 uv = clamp((texCoords + hazeOffset) * uvScaleClamp.xy, vec2(0.0), uvScaleClamp.zw);
	vec4 scene = texture(sceneTexture, uv);
	if (bloomParams.w > 0.0)
	{
		vec2 bloomUv = texCoords * bloomUvScaleClamp.xy;
		scene.rgb += bloomTent(bloomTexture, bloomUv, bloomParams.xy, bloomParams.z, bloomUvScaleClamp.zw) * bloomParams.w;
	}

	vec3 result = tonemapShoulder(scene.rgb, tonemapKnee);
	if (encodeOutput > 0.5)
	{
		// Linear lighting is on, so encode the scene for display
		result = wzLinearToSrgb(result);
	}

	FragColor = vec4(result, scene.a);
}
