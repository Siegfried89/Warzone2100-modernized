// Version directive is set by Warzone when loading the shader
// (This shader supports GLSL 1.20 - 1.50 core.)

// constants overridden by WZ when loading shaders (do not modify here in the shader source!)
#include "terrain_water_high.glsl"
#include "srgb.glsl"
#define WZ_SHADOW_MODE 1
#define WZ_SHADOW_FILTER_SIZE 3
#define WZ_SHADOW_CASCADES_COUNT 3
#define WZ_POINT_LIGHT_ENABLED 0
//


uniform sampler2DArray tex;
uniform sampler2DArray tex_nm;
uniform sampler2DArray tex_sm;
uniform sampler2D lightmap_tex;

// shadow map
uniform sampler2DArrayShadow shadowMap;
uniform sampler2D bedHeight;   // MOD (07.12.): Bodenhoehe je Feldecke


// light colors/intensity:



#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
#define NEWGL
#define FRAGMENT_INPUT in
#define texture2DArray(tex,coord,bias) texture(tex,coord,bias)
#else
#define texture(tex,uv,bias) texture2D(tex,uv,bias)
#define FRAGMENT_INPUT varying
#endif

FRAGMENT_INPUT vec4 uv1_uv2;
FRAGMENT_INPUT vec2 uvLightmap;
FRAGMENT_INPUT float depth;
// light in modelSpace:
FRAGMENT_INPUT vec3 lightDir;
FRAGMENT_INPUT vec3 eyeVec;
FRAGMENT_INPUT vec3 halfVec;
FRAGMENT_INPUT float fresnel;
FRAGMENT_INPUT float fresnel_alpha;

// For Shadows
FRAGMENT_INPUT vec3 posModelSpace;
FRAGMENT_INPUT vec3 posViewSpace;

#ifdef NEWGL
out vec4 FragColor;
#else
#define FragColor gl_FragColor
#endif

#include "shadow_mapping.glsl"
#include "light.glsl"
#include "pointlights.frag"
#include "water_normals.glsl"

// MOD (12.12.): Wolkenschatten auch auf dem Wasser - gleiche Formel und Projektion wie im Gelaende (terrain_combined_high.frag)
float modCloudHash3(vec3 p)
{
	p = fract(p * 0.1031);
	p += dot(p, p.zyx + 31.32);
	return fract((p.x + p.y) * p.z);
}
float modCloudNoise3(vec3 p)
{
	vec3 i = floor(p);
	vec3 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = mix(modCloudHash3(i), modCloudHash3(i + vec3(1.0, 0.0, 0.0)), f.x);
	float b = mix(modCloudHash3(i + vec3(0.0, 1.0, 0.0)), modCloudHash3(i + vec3(1.0, 1.0, 0.0)), f.x);
	float c = mix(modCloudHash3(i + vec3(0.0, 0.0, 1.0)), modCloudHash3(i + vec3(1.0, 0.0, 1.0)), f.x);
	float d = mix(modCloudHash3(i + vec3(0.0, 1.0, 1.0)), modCloudHash3(i + vec3(1.0, 1.0, 1.0)), f.x);
	return mix(mix(a, b, f.y), mix(c, d, f.y), f.z);
}
// MOD (Nutzer 07.12. 14:47 "sie sind selbst entstanden ... komplett unterschiedliche Muster der Wolken. niemals gleich"): Bedeckung -
// zieht mit dem Wind (tw = Windzeit) und entsteht/vergeht laufend (te = Entstehungszeit als dritte Rausch-Achse): nie zweimal dasselbe Muster.
// Gleiche Formel in mod_clouds.glsl (Wolkenschicht), terrain_combined_high.frag und tcmask_instanced.frag (Wolkenschatten).
float modCloudCoverage(vec2 xz, float tw, float te)
{
	vec2 q = xz / 2400.0 + tw * vec2(0.0065, 0.0035);
	float e = te * 0.010;
	// (Test 07.12.) Gebietsverzerrung und gedrehte Oktaven: keine Gitterkanten (Wertrauschen zeigte eckige Wolken)
	vec2 w = vec2(modCloudNoise3(vec3(q * 0.7 + vec2(5.1, 1.7), e * 0.7)), modCloudNoise3(vec3(q * 0.7 + vec2(-3.3, 8.2), e * 0.7 + 4.0))) - 0.5;
	q += w * 0.9;
	const mat2 ROT = mat2(0.8, 0.6, -0.6, 0.8);
	return modCloudNoise3(vec3(q, e)) * 0.55
	     + modCloudNoise3(vec3(ROT * q * 2.13 + vec2(17.3, 9.1), e * 1.6 + 3.1)) * 0.3
	     + modCloudNoise3(vec3(ROT * ROT * q * 4.37 + vec2(3.7, 41.2), e * 2.7 + 7.9)) * 0.15;
}
float modCloudShade(vec3 worldPos)
{
	if (!(modCloud.w >= 0.0)) { return 1.0; }   // keine Wolken (Untergrund, Orbit)
	float tw = abs(modCloud.x) < 250000.0 ? modCloud.x : 0.0;   // abgesichert gegen unbrauchbare Werte (wie bei den Modellen)
	float te = abs(modCloud.y) < 250000.0 ? modCloud.y : 0.0;
	float dn = (modCloud.z > 0.2 && modCloud.z < 0.95) ? modCloud.z : 0.62;
	// (12.12.) Schatten entlang der Sonne von der Wolkenschicht (~1300 hoch) auf den Boden geworfen - aus der Draufsicht liegt er neben
	// der Wolke statt verdeckt darunter (Tiefe wie in Morrowind); kraeftiger
	vec3 toSun = normalize(sunPos.xyz);
	vec2 xz = worldPos.xz + toSun.xz / max(toSun.y, 0.2) * max(1300.0 - worldPos.y, 0.0);
	float cloud = smoothstep(dn, dn + 0.16, modCloudCoverage(xz, tw, te));
	return (cloud >= 0.0 && cloud <= 1.0) ? 1.0 - 0.42 * cloud : 1.0;
}

vec3 blendAddEffectLighting(vec3 a, vec3 b) {
	return min(a + b, vec3(1.0));
}

// MOD (Nutzer 07.12. 00:34 "das Wasser soll genauso aussehen wie in Supreme Commander, mit dem schoenen Ozeanblau, das nicht zu hell und
// nicht zu dunkel ist, und das schoene Urlaubs-Tuerkisgruen; wir brauchen mehrere Wasservarianten"): Farben je Wassersorte (Anzeige-Farbraum)
// flach / tief / Himmel im Fresnel-Glanz. Sorte aus dem Uniform waterStyle (modwater::style()).
void modWaterStyle(int s, out vec3 shallowCol, out vec3 deepCol, out vec3 skyCol)
{
	if (s == 1) { shallowCol = vec3(0.16, 0.80, 0.74); deepCol = vec3(0.02, 0.44, 0.56); skyCol = vec3(0.72, 0.92, 0.96); }        // Tropen: Urlaubs-Tuerkisgruen
	else if (s == 2) { shallowCol = vec3(0.22, 0.42, 0.44); deepCol = vec3(0.06, 0.18, 0.26); skyCol = vec3(0.62, 0.70, 0.76); }   // Nordsee
	else if (s == 3) { shallowCol = vec3(0.17, 0.56, 0.46); deepCol = vec3(0.04, 0.25, 0.27); skyCol = vec3(0.66, 0.80, 0.86); }   // Gebirgssee
	else if (s == 4) { shallowCol = vec3(0.36, 0.38, 0.20); deepCol = vec3(0.14, 0.17, 0.09); skyCol = vec3(0.60, 0.64, 0.58); }   // Sumpf
	else if (s == 5) { shallowCol = vec3(0.46, 0.68, 0.74); deepCol = vec3(0.12, 0.28, 0.40); skyCol = vec3(0.80, 0.88, 0.94); }   // Arktis
	else if (s == 6) { shallowCol = vec3(0.12, 0.78, 0.72); deepCol = vec3(0.02, 0.26, 0.42); skyCol = vec3(0.45, 0.92, 1.00); }   // Untergrund-See (leuchtet)
	else { shallowCol = vec3(0.10, 0.63, 0.70); deepCol = vec3(0.03, 0.21, 0.43); skyCol = vec3(0.64, 0.80, 0.94); }               // Ozean: SupCom-Blau, tuerkises Flachwasser
}

vec4 main_bumpMapping()
{
	vec2 uv1 = uv1_uv2.xy;
	vec2 uv2 = uv1_uv2.zw;

	vec3 N = wzWaterModelNormal(tex_nm, uv1, uv2, timeSec, WZ_MIP_LOAD_BIAS);

	// Textures
	float d = mix(depth * 0.1, depth, 0.5);
	float noise1 = texture2DArray(tex, vec3(uv1, 0.0), WZ_MIP_LOAD_BIAS).r;
	float noise2 = texture2DArray(tex, vec3(uv2, 1.0), WZ_MIP_LOAD_BIAS).r;
	float foam = texture2DArray(tex_sm, vec3(vec2(uv1.x, uv1.y), 0.0), WZ_MIP_LOAD_BIAS).r;
	foam *= texture2DArray(tex_sm, vec3(vec2(uv2.x, uv2.y), 1.0), WZ_MIP_LOAD_BIAS).r;
	foam = (foam+pow(length(N.xz),2.5)*1000.0)*d*d ;
	// Wassertiefe: 0 an der Kueste .. 1 ab 96 Einheiten (depth kommt umgekehrt und um 0,5 verschoben aus dem Vertex-Shader)
	float wdepRaw = (1.0 - depth) * 2.0 - 1.0;
	// MOD (07.12., Supreme-Commander-Wasser): Dicke des Wassers an jedem Bildpunkt aus der Bodenhoehen-Textur - die Kuestenlinie folgt
	// dem Gelaende statt den Feldern (weich auslaufend), Brandung und Tiefenfarbe ebenso; ohne Textur grob je Feld wie bisher
	float thick = wdepRaw * 96.0;
	float modShoreDist = 1e5;
	if (bedParams.z > 0.5)
	{
		vec2 bedUv = (vec2(posModelSpace.x, -posModelSpace.z) / 128.0 + 0.5) * bedParams.xy;
		thick = posModelSpace.y - (texture(bedHeight, bedUv, 0.0).r * bedParams.z - bedParams.w);
		// (Wunsch 07.12. 17:47 "Unser Tuerkiser Wasserstreifen ist ... immer sehr duenn. In supreme commander ist er etwas weiter"):
		// waagerechte Entfernung zur Kueste aus Dicke / Bodengefaelle - der helle Flachwasserstreifen ist so gut zwei Felder breit,
		// auch wo das Bett steil abfaellt (WZ-Ufer fallen innerhalb eines Feldes ab)
		vec2 bts = 1.0 / vec2(textureSize(bedHeight, 0));
		float b0 = texture(bedHeight, bedUv, 0.0).r;
		float bx = texture(bedHeight, bedUv + vec2(bts.x, 0.0), 0.0).r, by = texture(bedHeight, bedUv + vec2(0.0, bts.y), 0.0).r;
		float texelWorld = 128.0 * bts.x / max(bedParams.x, 1e-6);
		float slopeW = length(vec2(bx - b0, by - b0)) * bedParams.z / max(texelWorld, 1.0);
		modShoreDist = max(thick, 0.0) / max(slopeW, 0.03);
	}
	float wdep = clamp(thick / 96.0, 0.0, 1.0);
	// flach: Tiefe ODER Naehe zur Kueste - beides muss "tief" sagen, damit es dunkelblau wird
	float deepness = min(smoothstep(0.04, 0.8, wdep), smoothstep(170.0, 520.0, modShoreDist));
	// Brandung wie die Kuestenwellen in Supreme Commander: Schaumbaender laufen auf die Kueste zu und brechen im flachen Wasser,
	// vom Wellenrauschen zerrissen; direkt an der Wasserlinie ein heller nasser Saum
	float shoreBand = 1.0 - smoothstep(3.0, 46.0, thick);
	float wavePhase = thick * 0.16 - timeSec * 1.9 + (noise1 - noise2) * 3.0;
	float surf = smoothstep(0.62, 0.95, sin(wavePhase) * 0.5 + 0.5) * shoreBand;
	float wetLine = 1.0 - smoothstep(0.0, 6.0, thick);
	foam += surf * smoothstep(0.25, 0.65, noise1 * noise2 * 2.2 + 0.25) * 0.55 + wetLine * 0.30;
	foam = clamp(foam, 0.0, 0.6);
	// Display values, picked by eye
	vec3 shallowCol, deepCol, skyCol;
	modWaterStyle(int(waterStyle + 0.5), shallowCol, deepCol, skyCol);
	vec3 waterColor = mix(shallowCol, deepCol, deepness);
	vec3 fresnelTint = skyCol;
	// Water is a mirror rather than a rough surface, so a point light on it should be mostly highlight.
	// (But capped to keep the broader shape from washing out.)
	const float waterGloss = 0.5f;

	// Light
	float diffuseFactor = lambertTerm(N, lightDir);
	diffuseFactor *= modCloudShade(posModelSpace);   // MOD (12.12.): Wolkenschatten
	float visibility = getShadowVisibility(posModelSpace, posViewSpace, diffuseFactor, 0.0f);
	diffuseFactor = min(diffuseFactor, visibility*diffuseFactor);
	float specularFactor = blinnTerm(N, halfVec, 0.f, 128.f);
	vec3 reflectLight = reflect(-lightDir, N);
	float r = pow(max(dot(reflectLight, halfVec), 0.0), 14.0);
	specularFactor = (specularFactor + r) * 0.5;

	// flach durchsichtig (der Sandboden schimmert tuerkis durch), tief fast deckend; zur Kuestenlinie weich auslaufend
	float alpha = clamp(mix(0.40, 0.93, smoothstep(0.0, 0.75, deepness)) + fresnel_alpha * 0.35, 0.0, 0.97) * smoothstep(0.0, 22.0, thick);
	alpha = max(alpha, clamp(foam * 1.4, 0.0, 0.85) * smoothstep(-1.0, 3.0, thick));   // der Schaum bleibt bis an die Wasserlinie sichtbar
	vec4 lightmap = texture(lightmap_tex, uvLightmap, 0.0);
	vec3 color;
	if (linearLighting != 0)
	{
		// The water was tuned for display values, so it is evaluated in display space
		vec3 ambientD = wzLinearToSrgb(ambientLight.rgb);
		vec3 diffuseD = wzLinearToSrgb(diffuseLight.rgb);
		vec3 specularD = wzLinearToSrgb(specularLight.rgb);
		// The noise pages decode on sample, and the amount was tuned for their encoded values
		float noise = wzLinearToSrgb(vec3(noise1)).r * wzLinearToSrgb(vec3(noise2)).r;
		vec3 display = ambientD * foam + ambientD * waterColor * 0.55 + diffuseD * diffuseFactor * waterColor + vec3(noise*noise*0.5) + specularD * specularFactor * diffuseFactor;   // MOD: Eigenfarbe auch im Schatten
		display = mix(display, (display + fresnelTint) * 0.5, fresnel);
		display = blendAddEffectLighting(display, lightmap.rgb / 1.5);
		display *= lightmap.a;
		color = wzSrgbToLinear(display);
		// The point lights below shade in linear
		waterColor = wzSrgbToLinear(waterColor);
	}
	else
	{
		float noise = noise1 * noise2;
		vec3 display = ambientLight.rgb * foam + ambientLight.rgb * waterColor * 0.55 + diffuseLight.rgb * diffuseFactor * waterColor + vec3(noise*noise*0.5) + specularLight.rgb * specularFactor * diffuseFactor;
		display = mix(display, (display + fresnelTint) * 0.5, fresnel);
		display = blendAddEffectLighting(display, lightmap.rgb / 1.5); // additive color (from environmental point lights / effects)
		display *= lightmap.a; // ... * tile brightness / ambient occlusion (stored in lightmap.a)
		color = display;
	}
	vec4 finalColor = vec4(color, alpha);
	if (int(waterStyle + 0.5) == 6)
	{
		// MOD (11.12.) Untergrund-See: leuchtet von innen (tief tuerkis, langsam atmend), Lichtnetz (Kaustik) und funkelnde Kristalle am Grund
		vec2 wp = posModelSpace.xz;
		float caust = pow(abs(sin(wp.x * 0.045 + timeSec * 0.9 + noise1 * 2.5) * sin(wp.y * 0.05 - timeSec * 0.7 + noise2 * 2.5)), 6.0);
		vec2 cell = floor(wp / 22.0);
		float h = fract(sin(dot(cell, vec2(127.1, 311.7))) * 43758.5453);
		vec2 off = vec2(fract(h * 17.31), fract(h * 41.77)) * 22.0;
		float dSp = length(wp - (cell * 22.0 + off));
		float tw = pow(max(sin(timeSec * (1.6 + 2.4 * h) + h * 40.0), 0.0), 18.0);
		float spark = (1.0 - smoothstep(0.0, 2.6, dSp)) * tw * step(0.55, h);
		float breath = 0.82 + 0.18 * sin(timeSec * 0.45 + wp.x * 0.004);
		vec3 glow = mix(vec3(0.06, 0.55, 0.50), vec3(0.03, 0.22, 0.42), deepness) * breath + vec3(0.25, 0.9, 0.85) * caust * 0.35 * (1.0 - deepness * 0.6);
		glow += vec3(0.75, 1.0, 0.85) * spark * 1.4;
		finalColor.rgb += (linearLighting != 0) ? wzSrgbToLinear(glow) : glow;
		finalColor.a = max(finalColor.a, 0.55 * smoothstep(0.0, 14.0, thick));
	}

#if WZ_POINT_LIGHT_ENABLED == 1
	// Water needs no tangent frame: its normal is already in model space and the surface it sits on is flat,
	// so the geometric normal is just up.
	vec2 clipSpaceCoord = gl_FragCoord.xy / vec2(float(viewportWidth), float(viewportHeight));
	finalColor.rgb += iterateOverAllPointLights(clipSpaceCoord, posModelSpace, N, vec3(0.f, 1.f, 0.f), normalize(eyeVec), vec4(waterColor, 1.f), waterGloss).rgb;
#endif
	return finalColor;
}

void main()
{
	vec4 fragColor = main_bumpMapping();

	FragColor = fragColor;
}
