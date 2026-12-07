#version 450

// MOD (07.12., Supreme-Commander-Wasser): setzt die Spiegelkarte auf Wasser und Pfuetzen.
// Die Spiegelkarte ist die an der Wasserebene gespiegelte Szene (Gelaende + Modelle), gezeichnet von der Spielkamera aus
// (waagerecht gespiegelt, damit die Dreiecke ihre Drehrichtung behalten). Ein Punkt der Wasseroberflaeche liegt in der
// Spiegelkarte an derselben Bildstelle wie im Bild. Liegt der spiegelnde Punkt hoeher oder tiefer als die Ebene (Fluss am
// Hang, Pfuetze), wird das Spiegelbild um die doppelte Hoehendifferenz verschoben; die Wellen-Normale verzerrt es seitlich.
// Wo keine Geometrie gespiegelt wurde (Tiefe der Spiegelkarte 1), spiegelt sich das Himmelsbild.

layout(std140, set = 0, binding = 0) uniform cbuffer {
	mat4 invProjectionMatrix;
	mat4 projectionMatrix;
	mat4 viewToSkyLocal;
	vec4 sceneUvScaleClamp;
	vec4 reflUvScaleClamp;
	vec4 normalsUvScaleClamp;
	vec4 depthUvScaleClamp;
	vec4 reflDepthUvScaleClamp;
	mat4 invViewMatrix; // Blickraum -> Welt
	vec4 upView;        // xyz = Welt-Oben im Blickraum
	vec4 bedParams;     // Bodenhoehen-Textur: x/y = 1/Breite/Hoehe (Feldecken), z = Hoehenskala (0 = keine Textur), w = Versatz
	vec4 skyFogColor;   // rgb, a = Nebel an
	vec4 params;        // x = Spiegelebene (Welthoehe), y = Verzerrung (Welteinheiten)
	float intensity;
	float F0;
	float linearLighting;
	float skyboxAvailable;
};

layout(set = 1, binding = 0) uniform sampler2D sceneTexture;
layout(set = 1, binding = 1) uniform sampler2D reflectionTexture;
layout(set = 1, binding = 2) uniform sampler2D prepassNormals;
layout(set = 1, binding = 3) uniform sampler2D prepassDepth;
layout(set = 1, binding = 4) uniform sampler2D reflectionDepth;
layout(set = 1, binding = 5) uniform sampler2D skyboxTexture;
layout(set = 1, binding = 6) uniform sampler2D bedHeight;

layout(location = 0) in vec2 texCoords;
layout(location = 0) out vec4 FragColor;

#define NEWGL

#include "view_position.glsl"
#include "srgb.glsl"
#include "sky_radiance.glsl"

const float REFLECTOR_EPSILON = 1e-3;
const float SKY_DEPTH = 0.9999;
const float REFL_SKY_DEPTH = 0.999995;   // Spiegelkarte: geleert auf 1, die schraege Nahebene schiebt ferne Geometrie nahe an 1
// Schlick mit Exponent 3: von oben nahe F0, zum flachen Blick hin kraeftiger
const float SCHLICK_EXPONENT = 3.0;

void writeColor(vec4 color)
{
	#ifdef NEWGL
	FragColor = color;
	#else
	gl_FragColor = color;
	#endif
}

vec2 ndcToUv(vec2 ndc)
{
	// Vulkan: Bild-V laeuft von oben nach unten (siehe vk/view_position.glsl)
	return vec2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
}

void main()
{
	vec2 sceneUv = clamp(texCoords * sceneUvScaleClamp.xy, vec2(0.0), sceneUvScaleClamp.zw);
	vec2 nUv = clamp(texCoords * normalsUvScaleClamp.xy, vec2(0.0), normalsUvScaleClamp.zw);
	vec2 dUv = clamp(texCoords * depthUvScaleClamp.xy, vec2(0.0), depthUvScaleClamp.zw);

	vec3 scene = texture(sceneTexture, sceneUv).rgb;
	vec4 nrm = texture(prepassNormals, nUv);
	float mask = 1.0 - nrm.a;
	float depth = texture(prepassDepth, dUv).r;
	if (mask < REFLECTOR_EPSILON || depth >= SKY_DEPTH)
	{
		writeColor(vec4(scene, 1.0));
		return;
	}

	vec3 viewPos = wzGetViewPosition(texCoords, depth, invProjectionMatrix);
	vec3 N = nrm.xyz * 2.0 - 1.0;
	float nLen = length(N);
	vec3 up = upView.xyz;
	N = (nLen < 1e-5) ? up : (N / nLen);
	vec3 V = normalize(-viewPos);
	float ndotv = clamp(dot(N, V), 0.0, 1.0);

	// Spiegelbild der Ebene auf die Hoehe dieses Punktes schieben, dann mit der Wellen-Neigung verzerren
	vec3 worldPos = (invViewMatrix * vec4(viewPos, 1.0)).xyz;
	float worldY = worldPos.y;
	// Wasser an der Kueste wird duenn und durchsichtig - dort spiegelt es weniger (sonst saeumt das Spiegelbild der Ufer die Wasserlinie)
	bool modWater = nrm.a < 0.02;
	float shoreFade = 1.0;
	if (modWater && bedParams.z > 0.5)
	{
		vec2 bedUv = (vec2(worldPos.x, -worldPos.z) / 128.0 + 0.5) * bedParams.xy;
		float thick = worldY - (texture(bedHeight, bedUv).r * bedParams.z - bedParams.w);
		shoreFade = smoothstep(2.0, 30.0, thick);
	}
	vec3 p = viewPos + up * (2.0 * (params.x - worldY));
	p += (N - up * dot(N, up)) * params.y;

	// MOD (07.12.): Lichtbrechung - der Grund unter dem Wasser wird von den Wellen verschoben (nur von Wasserstellen aus, damit
	// Ufer und Einheiten nicht ins Wasser gezogen werden)
	if (modWater)
	{
		vec2 refrUv = texCoords + (N.xy - up.xy * dot(N, up)) * vec2(-0.010, 0.010);
		vec2 refrNUv = clamp(refrUv * normalsUvScaleClamp.xy, vec2(0.0), normalsUvScaleClamp.zw);
		if (texture(prepassNormals, refrNUv).a < 0.02)
		{
			scene = texture(sceneTexture, clamp(refrUv * sceneUvScaleClamp.xy, vec2(0.0), sceneUvScaleClamp.zw)).rgb;
		}
	}

	vec3 R = reflect(-V, N);
	vec3 sky = (skyboxAvailable > 0.5) ? wzSampleSkyRadiance(R) : skyFogColor.rgb;
	vec3 refl = sky;
	float hit = 0.0;
	vec4 clip = projectionMatrix * vec4(p, 1.0);
	if (clip.w > 1e-3)
	{
		vec2 uv = ndcToUv(clip.xy / clip.w);
		// am Bildrand weich zum Himmel ueberblenden (dort fehlt die gespiegelte Szene)
		vec2 edge = smoothstep(vec2(0.0), vec2(0.035), uv) * smoothstep(vec2(0.0), vec2(0.035), vec2(1.0) - uv);
		vec2 rUv = clamp(vec2(1.0 - uv.x, uv.y) * reflUvScaleClamp.xy, vec2(0.0), reflUvScaleClamp.zw);
		vec4 r = texture(reflectionTexture, rUv);
		vec2 rdUv = clamp(vec2(1.0 - uv.x, uv.y) * reflDepthUvScaleClamp.xy, vec2(0.0), reflDepthUvScaleClamp.zw);
		hit = ((texture(reflectionDepth, rdUv).r < REFL_SKY_DEPTH) ? 1.0 : 0.0) * edge.x * edge.y;
		vec3 rc = (linearLighting > 0.5) ? wzLinearToSrgb(r.rgb) : r.rgb;
		refl = mix(sky, rc, hit);
	}

	// Pfuetzen und nasse Strassen (Prepass-Alpha ueber 0; Wasser schreibt 0): Gegenstaende kraeftig, der Himmel nur schwach und grau
	bool modTerrain = nrm.a > 0.02;
	float modF0 = modTerrain ? mix(0.03, 0.5, hit) : F0;
	if (modTerrain)
	{
		refl = mix(vec3(dot(refl, vec3(0.299, 0.587, 0.114))), refl, hit);
	}
	float F = modF0 + (1.0 - modF0) * pow(1.0 - ndotv, SCHLICK_EXPONENT);
	// der Himmel spiegelt schwaecher als Gegenstaende (von oben 0,3, flach 0,65 - wie zuvor die Fehlschuesse der SSR),
	// damit die Wasserfarbe (Ozeanblau, Tuerkis ...) vorherrscht
	float skyWeight = mix(0.3, 0.65, 1.0 - ndotv);
	float mixAmt = clamp(mask * F * intensity * mix(skyWeight, 1.0, hit) * shoreFade, 0.0, 1.0);
	if (linearLighting > 0.5)
	{
		writeColor(vec4(wzSrgbToLinear(mix(wzLinearToSrgb(scene), refl, mixAmt)), 1.0));
	}
	else
	{
		writeColor(vec4(mix(scene, refl, mixAmt), 1.0));
	}
}
