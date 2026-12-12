// Version directive is set by Warzone when loading the shader
// (This shader supports GLSL 1.20 - 1.50 core.)

//#pragma debug(on)

#include "tcmask_instanced.glsl"

// constants overridden by WZ when loading shaders (do not modify here in the shader source!)
#define WZ_SHADOW_MODE 1
#define WZ_SHADOW_FILTER_SIZE 3
#define WZ_SHADOW_CASCADES_COUNT 3
#define WZ_POINT_LIGHT_ENABLED 0
//


uniform sampler2D Texture; // diffuse map
uniform sampler2D TextureTcmask; // tcmask
uniform sampler2D TextureNormal; // normal map
uniform sampler2D TextureSpecular; // specular map
uniform sampler2DArrayShadow shadowMap; // shadow map
uniform sampler2D lightmap_tex;







#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
#define NEWGL
#define FRAGMENT_INPUT in
#else
#define texture(tex,uv,bias) texture2D(tex,uv,bias)
#define FRAGMENT_INPUT varying
#endif

FRAGMENT_INPUT vec3 normal;
FRAGMENT_INPUT vec3 lightDir;
FRAGMENT_INPUT vec3 halfVec;
FRAGMENT_INPUT mat3 NormalMatrix;
FRAGMENT_INPUT mat3 TangentSpaceMatrix;
FRAGMENT_INPUT vec4 colour;
FRAGMENT_INPUT vec4 teamcolour;
FRAGMENT_INPUT vec4 packed_ecmState_alphaTest_texCoord;
FRAGMENT_INPUT vec3 uvLightmap; // uvLightmap in .xy, heightAboveTerrain in .z

// For Shadows
FRAGMENT_INPUT vec3 posModelSpace;
FRAGMENT_INPUT vec3 posViewSpace;
FRAGMENT_INPUT vec3 posLocal; // MOD: Punkt im Modell (Wuestentarn)

#ifdef NEWGL
out vec4 FragColor;
#else
// Uses gl_FragColor
#endif

#if WZ_POINT_LIGHT_ENABLED == 1
#include "pointlights.frag"
#endif
#include "shadow_mapping.glsl"
#include "light.glsl"
#include "tangentspace.glsl"
#include "distance_fog.glsl"
#include "srgb.glsl"
#if defined(GL_ES) && (__VERSION__ < 300)
#define MODCAMO_NO_DERIVATIVES
#endif
#include "modcamo.glsl"

float random(vec2 uv)
{
	return fract(sin(dot(uv.xy, vec2(12.9898, 78.233))) * 43758.5453123);
}

vec3 blendAddEffectLighting(vec3 a, vec3 b) {
	return min(a + b, vec3(1.0));
}

vec4 applyShieldFuzzEffect(vec4 color) {
	float cycle = 0.66 + 0.66 * graphicsCycle;
	vec3 col = vec3(random(vec2(posModelSpace.x * cycle, posModelSpace.y * cycle)));
	col.r *= 0.5;
	col.g *= 0.5;
	col.b *= 2.0;
	return vec4(col, color.a / 6.0);
}

// MOD (07.12., Nutzer: Wolkenschatten auch auf Modellen; "der Glanzwert kann bei einem Wolkenschatten weniger werden"): dieselben
// wandernden Wolken wie im Gelaende (modCloudShade in terrain_combined_*), 0 = Sonne .. 1 = voller Wolkenschatten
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
float modCloudAmount(vec3 worldPos)
{
	if (!(modCloudCover >= 0.0)) { return 0.0; }
	// (07.12.) abgesichert: unbrauchbare Werte (Unendlich/NaN) fuehrten zu schwarzen Einheiten - dann ohne Wolke bzw. Standard
	float tw = abs(modCloudTime) < 250000.0 ? modCloudTime : 0.0;
	float te = abs(modCloudEvolve) < 250000.0 ? modCloudEvolve : 0.0;
	float dn = (modCloudDensity > 0.2 && modCloudDensity < 0.95) ? modCloudDensity : 0.62;
	// (12.12.) wie im Gelaende entlang der Sonne von der Wolkenschicht projiziert (lightPosition = Lichtrichtung, zur Sonne = -lightPosition)
	vec3 toSun = -normalize(lightPosition.xyz);
	vec2 xz = worldPos.xz + toSun.xz / max(toSun.y, 0.2) * max(1300.0 - worldPos.y, 0.0);
	float r = smoothstep(dn, dn + 0.16, modCloudCoverage(xz, tw, te));
	return (r >= 0.0 && r <= 1.0) ? r : 0.0;
}

#ifdef NEWGL
// MOD (Nutzer 11.12. 20:58 "die Naehte sofort fixen" / 21:39 "wie machen das spiele wie subnautica? da sieht man nirgends naehte"):
// Fels des Blockvolumens (modvoxel; Kennung: Texturkoordinate u < -5) - die Textur wird nach der Weltlage aus drei Richtungen
// aufgetragen und nach der Flaechenneigung weich ueberblendet. Das Felsbild liegt 2 x 2-mal in der Seite (voxrock_gen.py): Abtastung
// in der Mitte mit eigenem Gefaelle, so gibt es auch ohne wiederholende Abtastung keine Kanten.
vec4 modTriSample(sampler2D s, vec2 c)
{
	return textureGrad(s, fract(c) * 0.5 + 0.25, dFdx(c) * 0.5, dFdy(c) * 0.5);
}
#endif
void main()
{
	// unpack inputs
	vec2 texCoord = vec2(packed_ecmState_alphaTest_texCoord.z, packed_ecmState_alphaTest_texCoord.w);
	bool ecmEffect = (packed_ecmState_alphaTest_texCoord.x > 0.f);
	bool alphaTest = (packed_ecmState_alphaTest_texCoord.y > 0.f);

	vec4 diffuseMap;
	bool modTri = false;
	float modDk = 0.0;   // Fels: Abdunkelung nach Tiefe unter der Oberflaeche (Texturkoordinate v)
	vec3 modTriN = vec3(0.0, 1.0, 0.0);
#ifdef NEWGL
	if (texCoord.x < -5.0)
	{
		modTri = true;
		vec3 nw = normalize(normal);
		vec3 tw = pow(abs(nw), vec3(4.0));
		tw /= (tw.x + tw.y + tw.z);
		vec2 cx = posModelSpace.zy / 176.0, cy = posModelSpace.xz / 176.0, cz = posModelSpace.xy / 176.0;
		diffuseMap = tw.x * modTriSample(Texture, cx) + tw.y * modTriSample(Texture, cy) + tw.z * modTriSample(Texture, cz);
		vec3 dx = modTriSample(TextureNormal, cx).xyz * 2.0 - 1.0, dy = modTriSample(TextureNormal, cy).xyz * 2.0 - 1.0, dz = modTriSample(TextureNormal, cz).xyz * 2.0 - 1.0;
		modTriN = normalize(nw + 0.9 * (tw.x * vec3(0.0, dx.y, dx.x) + tw.y * vec3(dy.x, 0.0, dy.y) + tw.z * vec3(dz.x, dz.y, 0.0)));
		modDk = clamp(texCoord.y, 0.0, 0.95);
		texCoord = vec2(0.5, 0.5);   // Glanz/Teamfarbe: fester Wert aus der Bildmitte
	}
	else
#endif
	{
		diffuseMap = texture(Texture, texCoord, WZ_MIP_LOAD_BIAS);
	}

	if (alphaTest && (diffuseMap.a <= 0.5))
	{
		discard;
	}

	// Normal map implementations
	vec3 N = normal;
	if (normalmap != 0)
	{
		vec3 normalFromMap = texture(TextureNormal, texCoord, WZ_MIP_LOAD_BIAS).xyz;

		N = wzDecodeNormalMap(normalFromMap, hasTangents, TangentSpaceMatrix, NormalMatrix);
	}
	if (modTri) { N = modTriN; }
	N = normalize(N);

	// Сalculate and combine final lightning
	vec3 L = normalize(lightDir);
	float diffuseFactor = lambertTerm(N, L); //diffuse light
	float modCloud = modCloudAmount(posModelSpace);
	diffuseFactor *= 1.0 - 0.42 * modCloud;   // MOD (07.12.): Wolkenschatten
	float visibility = getShadowVisibility(posModelSpace, posViewSpace, diffuseFactor, 0.0002f);
	diffuseFactor = min(diffuseFactor, visibility*diffuseFactor);
	visibility = mix(visibility, 1.0, (specularmap == 1) ? 1.0 : 0.0); // MOD (26.11.): 2 = Glanz nur fuer Reflexe (klassisch beleuchtet) // check to exclude double multiply for hq models
	// MOD (Wunsch 06.12. 02:56/02:58 "mir gefallen die hellen Scav-Fabriken sehr gut ... mit den anderen bitte auch - ich meinte die
	// Helligkeit"): klassisch beleuchtete Modelle haben nur Umgebungslicht - mit Schatten wurde es auf allen von der Sonne abgewandten
	// Seiten und im Schatten ganz weggenommen (Gebaeude wirkten dunkel und gruenstichig). Jetzt dunkelt Schatten sie nur noch leicht ab.
	visibility = mix(0.74 + 0.26 * visibility, visibility, (specularmap == 1) ? 1.0 : 0.0);
	// (Nutzer 11.12. 23:12 "man soll quasi durch das loch theoretisch durchsehen koennen"): im Schacht faellt Himmels- und Sonnenlicht
	// mit der Tiefe ab (wie Umgebungsverdeckung) - das Loch wirkt tief; Scheinwerfer und Lampen (Punktlichter) bleiben voll
	if (modTri) { float modSky = 1.0 - modDk; diffuseFactor *= modSky; visibility *= modSky; }
	vec4 lightmap_vec4 = texture(lightmap_tex, uvLightmap.xy, 0.f);
	float distanceAboveTerrain = uvLightmap.z;
	float lightmapFactor = 1.0f - (clamp(distanceAboveTerrain, 0.f, 300.f) / 300.f);
	// ambient light maxed for classic models to keep results similar to original
	float ambientBoost = (specularmap == 1) ? 1.0 : 2.0; // MOD (26.11.): Glanzkarte "_glint" (2) bleibt hell wie ein klassisches Modell

	float specularMapValue = 0.f;
	float gaussianTerm = 0.f;
	float modMirrorTerm = 0.f; // MOD (20.11.): Spiegelglanz (siehe unten)
	float vanillaFactor = 0.0; // Classic models shouldn't use diffuse light
	if (diffuseFactor > 0.0 && specularmap != 0)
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
		// (07.12.) im Wolkenschatten kaum Sonnenglanz und keine Blitzer
		gaussianTerm *= 1.0 - 0.8 * modCloud;
		modMirrorTerm *= 1.0 - 0.92 * modCloud;

		vanillaFactor = (specularmap == 1) ? 1.0 : 0.0; // Neutralize factor for spec map (MOD 26.11.: nicht bei "_glint")
	}

	// Calculate and combine final lighting
	vec4 light;
	float pointLightSpecularMap = specularMapValue;
	if (linearLighting != 0)
	{
		// The model lighting was tuned for display values, so it is evaluated in display space
		vec3 albedoD = wzLinearToSrgb(diffuseMap.rgb);
		vec3 lightD = wzLinearToSrgb(sceneColor.rgb);
		lightD += wzLinearToSrgb(specular.rgb) * gaussianTerm * diffuseFactor * specularMapValue;
		lightD += wzLinearToSrgb(specular.rgb) * modMirrorTerm * diffuseFactor;
		lightD += wzLinearToSrgb(diffuse.rgb) * diffuseFactor * albedoD * vanillaFactor;
		vec3 ambientTermD = blendAddEffectLighting(wzLinearToSrgb(ambient.rgb), ((lightmap_vec4.rgb * lightmapFactor) / 3.f));
		lightD += ambientTermD * albedoD * ambientBoost * visibility;
		light = vec4(wzSrgbToLinear(lightD), 1.0);
		// Like the albedo, the specular map scales display values, so convert it to linear the same way
		pointLightSpecularMap = wzSrgbToLinear(vec3(specularMapValue)).r;
	}
	else
	{
		light = sceneColor;
		light += specular * gaussianTerm * diffuseFactor * vec4(vec3(specularMapValue), 1.0);
		light += specular * modMirrorTerm * diffuseFactor * vec4(1.0, 1.0, 1.0, 0.0);
		light += diffuse * diffuseFactor * diffuseMap * vanillaFactor;
		vec3 ambientTerm = blendAddEffectLighting(ambient.rgb, ((lightmap_vec4.rgb * lightmapFactor) / 3.f));
		vec4 boostedAmbient = vec4(ambientTerm, ambient.a) * diffuseMap;
		boostedAmbient.rgb *= ambientBoost;
		light += boostedAmbient * visibility;
	}

	// MOD (Nutzer 07.12. "Normalenkarten fuer alle Einheiten und Gebaeude"): klassisch helle Modelle (ohne gerichtetes Licht, Glanzkarte
	// "_glint") zeigen das Relief ihrer Normalenkarte als Hell-Dunkel um die gewohnte Helligkeit - Platten, Fugen, Nieten werden plastisch,
	// die Gesamthelligkeit bleibt (nur der Unterschied zwischen Karten- und Flaechennormale zaehlt)
	// klassisch helle Modelle (nur Umgebungslicht): im Wolkenschatten etwas dunkler, wie der Boden darunter
	if (specularmap != 1) { light.rgb *= 1.0 - 0.16 * modCloud; }
	if (normalmap != 0 && specularmap == 2)
	{
		float relief = dot(N, L) - dot(normalize(normal), L);
		light.rgb *= clamp(1.0 + 1.5 * relief, 0.5, 1.6);
	}

	// MOD (Wunsch 01.12. 14:22 "... bei anderen Ruempfen und Metallbauteilen und Bauten genauso machen"): Metall spiegelt den Himmel,
	// bei Regen glaenzen alle Modelle nass (oben liegende Flaechen am staerksten). Wie metallisch: die Glanzkarte (ohne Glanzkarte zaehlt
	// nur die Naesse). Ein Texturzugriff mehr, nur wo es etwas zu spiegeln gibt.
	{
		float metal = 0.0;
		if (specularmap != 0)
		{
			metal = clamp((texture(TextureSpecular, texCoord, WZ_MIP_LOAD_BIAS).r - 0.35) * 1.6, 0.0, 1.0);
		}
		float wetF = modWet * mix(0.35, 1.0, clamp(N.y, 0.0, 1.0));
		if (metal + wetF > 0.002)
		{
			vec3 Vw = normalize(cameraPos.xyz - posModelSpace);
			float NdV = clamp(dot(N, Vw), 0.0, 1.0);
			float fr = pow(1.0 - NdV, 5.0);
			// (04.12. "weisser Schleier bei/nach Regen"): nass heisst dunkler und satter (wie nasse Farbe) - nicht grau ueberblendet.
			// Der Himmel spiegelt sich nur flach streifend (Fresnel) und auf Metall schwach.
			float wl = dot(light.rgb, vec3(0.299, 0.587, 0.114));
			light.rgb = max(mix(vec3(wl), light.rgb, 1.0 + 0.25 * wetF), vec3(0.0)) * (1.0 - 0.22 * wetF);
			float refl = metal * (0.06 + 0.12 * fr) + wetF * 0.35 * fr;
			vec3 R = reflect(-Vw, N);
			float lum = clamp(dot(sceneColor.rgb + ambient.rgb + diffuse.rgb, vec3(0.3333)), 0.08, 1.0);
			vec3 sky = fogColor.rgb * (0.5 + 0.5 * clamp(R.y, 0.0, 1.0)) * lum;
			light.rgb = mix(light.rgb, sky, clamp(refl, 0.0, 0.3));
			// nasser Glanz der Sonne: scharf und hell
			float NdH = max(dot(N, normalize(normalize(lightDir) + Vw)), 0.0);
			light.rgb += specular.rgb * (pow(NdH, 90.0) * 1.4 * wetF * visibility);
		}
	}

	if (modCaveActive(teamcolour)) { light.rgb *= 0.07; }   // MOD (10.12.): Hoehlen-Decke - Grundlicht fast weg, Punktlichter bleiben
#if WZ_POINT_LIGHT_ENABLED == 1
	vec2 clipSpaceCoord = gl_FragCoord.xy / vec2(float(viewportWidth), float(viewportHeight));
	light += iterateOverAllPointLights(clipSpaceCoord, posModelSpace, N, normalize(normal), normalize(halfVec - lightDir), diffuseMap, pointLightSpecularMap);
#endif

	light.a = 1.0f;

	vec4 fragColour;
	if (tcmask != 0)
	{
		// Get mask for team colors from texture
		float maskAlpha = texture(TextureTcmask, texCoord, WZ_MIP_LOAD_BIAS).r;
		// MOD (18.11./05.12.): Spielerfarben sind Tarnmuster statt fester Teamfarbe (modcamo.glsl)
		vec4 tc = modCamoActive(teamcolour) ? modCamoColour(posLocal, teamcolour) : teamcolour;
		if (modBuildActive(teamcolour)) { tc = vec4(0.55, 0.56, 0.58, 1.0); }   // MOD (11.12.): im Bau neutral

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

	if (modCrystalActive(teamcolour))   // MOD (06.12.): Kristall-Material (Hull Forge)
	{
		vec4 cr = modCrystalShade(N, L, normalize(cameraPos.xyz - posModelSpace), posLocal, teamcolour.rgb, colour.a);
		fragColour = vec4((linearLighting != 0) ? wzSrgbToLinear(cr.rgb) : cr.rgb, cr.a);
	}
	else if (modClearGlassActive(teamcolour))   // MOD (06.12.): Klarglas (Hull Forge)
	{
		vec3 litD = (linearLighting != 0) ? wzLinearToSrgb(fragColour.rgb) : fragColour.rgb;
		vec4 cg = modClearGlassShade(N, L, normalize(cameraPos.xyz - posModelSpace), litD, teamcolour.rgb, colour.a);
		fragColour = vec4((linearLighting != 0) ? wzSrgbToLinear(cg.rgb) : cg.rgb, cg.a);
	}
	else if (modBuildActive(teamcolour))   // MOD (11.12.): Einheit im Bau (SupCom-Fabrik)
	{
		vec3 modNw = normalize(cross(dFdx(posModelSpace), dFdy(posModelSpace)));
		vec4 bs = modBuildShade(fragColour, posModelSpace, modNw, teamcolour, graphicsCycle);
		if (bs.a < 0.02) { discard; }
		fragColour = vec4(bs.rgb, bs.a);
	}
	else if (modScanActive(teamcolour))   // MOD (11.12.): Scan-Linie (Hull Forge), additiver Durchgang in der Scanfarbe
	{
		float sk = modScanShade(posLocal, teamcolour, graphicsCycle);
		if (sk < 0.01) { discard; }
		vec3 sc = colour.rgb * sk;
		fragColour = vec4((linearLighting != 0) ? wzSrgbToLinear(min(sc, vec3(1.0))) * max(1.0, sk) : sc, 1.0);
	}

	if (ecmEffect)
	{
		fragColour.a = 0.66 + 0.66 * graphicsCycle;
	}

	if (shieldEffect != 0)
	{
		fragColour = applyShieldFuzzEffect(fragColour);
	}
	if (fogRange.z > 0.5 && fogOutput != WZ_FOG_OUTPUT_DISABLED)
	{
		float fogAmount = wzDistanceFogAmount(length(posViewSpace), fogRange.x, fogRange.y);
		fragColour.rgb = wzApplyForwardFog(fragColour.rgb, fragColour.a, fogAmount, fogColor.rgb, fogOutput, int(fogRange.w));
	}

	#ifdef NEWGL
	FragColor = fragColour;
	#else
	gl_FragColor = fragColour;
	#endif
}
