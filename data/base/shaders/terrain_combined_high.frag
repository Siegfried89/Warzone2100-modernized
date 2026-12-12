// Version directive is set by Warzone when loading the shader
// (This shader supports GLSL 1.20 - 1.50 core.)

// Texture arrays are supported in:
// 1. core OpenGL 3.0+ (and earlier with EXT_texture_array)
//#if (!defined(GL_ES) && (__VERSION__ < 130))
//#extension GL_EXT_texture_array : require // only enable this on OpenGL < 3.0
//#endif
// 2. OpenGL ES 3.0+
#if (defined(GL_ES) && (__VERSION__ < 300))
#error Unsupported version of GLES
#endif

#include "terrain_combined.glsl"
#include "srgb.glsl"

// constants overridden by WZ when loading shaders (do not modify here in the shader source!)
#define WZ_SHADOW_MODE 1
#define WZ_SHADOW_FILTER_SIZE 3
#define WZ_SHADOW_CASCADES_COUNT 3
#define WZ_POINT_LIGHT_ENABLED 0
//


#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
#define NEWGL
#define texture2DArray(tex,coord,bias) texture(tex,coord,bias)
#else
#define texture(tex,uv,bias) texture2D(tex,uv,bias)
#endif

uniform sampler2D lightmap_tex;

// ground texture arrays. layer = ground type
uniform sampler2DArray groundTex;
uniform sampler2DArray groundNormal;
uniform sampler2DArray groundSpecular;
uniform sampler2DArray groundHeight;

// array of scales for ground textures, encoded in mat4. scale_i = groundScale[i/4][i%4]

// decal texture arrays. layer = decal tile
uniform sampler2DArray decalTex;
uniform sampler2DArray decalNormal;
uniform sampler2DArray decalSpecular;
uniform sampler2DArray decalHeight;

// shadow map
uniform sampler2DArrayShadow shadowMap;
uniform sampler2D modMacroTex;   // MOD (07.12.): Makrokarte des Gelaendes


// sun light colors/intensity:



// fog

in vec2 uvLightmap;
in vec2 uvDecal;
in vec2 uvGround;
flat in int tile;
flat in uvec4 fgrounds;
in vec4 fgroundWeights;
// Light in tangent space:
in vec3 groundLightDir;
in vec3 groundHalfVec;
in mat2 decal2groundMat2;


in mat3 ModelTangentMatrix;
// For Shadows
in vec3 posModelSpace;
in vec3 posViewSpace;

#ifdef NEWGL
out vec4 FragColor;
#else
// Uses gl_FragColor
#endif

#include "shadow_mapping.glsl"
#include "light.glsl"
#ifdef NEWGL

// MOD: Orbit wie in Metal Fatigue (17.11.): die Inseln sind die echten MF-Asteroiden-Modelle (Engine, display3d); unter der
// Leere-Kachel (256) liegt tief unten verschwommen die echte Planetenoberflaeche. Ihre Farbe je Feld (Oberflaechenkarte mit Relief)
// steht im Orbit in lightmap.rgb (src/terrain.cpp updateLightMap, modlayermap::orbitFloorColour) und wird hier am Bodenpunkt
// bilinear gelesen und weichgezeichnet - durchgehend, ohne Kachelraender.
const int MODV_TILE = 256;
const float MODV_DEPTH = 4600.0;         // so tief liegt der Boden unter den Inseln

vec3 modvLight()
{
	return clamp(ambientLight.rgb * 0.55 + diffuseLight.rgb * 0.55, vec3(0.3), vec3(1.2));
}

// Planetenboden am Punkt g (Modellkoordinaten), weichgezeichnet ueber etwa 'spread' Felder
// (17.11.) ausserhalb der Karte: gespiegelt fortgesetzt (keine Streifen vom Kartenrand), zunehmend weich; w = wie weit draussen (0..)
vec3 modvFloor(vec3 g, float spread, out float outside)
{
	vec2 uv = (ModelUVLightmapMatrix * vec4(g, 1.0)).xy;
	vec2 o = max(max(-uv, uv - 1.0), vec2(0.0));
	outside = max(o.x, o.y);
	uv = 1.0 - abs(1.0 - mod(uv, 2.0));
	spread *= 1.0 + outside * 60.0;
	vec2 px = spread / vec2(textureSize(lightmap_tex, 0));
	vec3 c = texture(lightmap_tex, uv).rgb * 0.36;
	c += texture(lightmap_tex, uv + vec2( 0.8,  0.3) * px).rgb * 0.16;
	c += texture(lightmap_tex, uv + vec2(-0.8, -0.3) * px).rgb * 0.16;
	c += texture(lightmap_tex, uv + vec2(-0.3,  0.8) * px).rgb * 0.16;
	c += texture(lightmap_tex, uv + vec2( 0.3, -0.8) * px).rgb * 0.16;
	if (linearLighting != 0) { c = wzSrgbToLinear(c); }
	return c;
}

vec3 modvColor(vec3 P)
{
	vec3 V = P - cameraPos.xyz;
	float lenV = max(length(V), 1.0);
	float down = max(-V.y, 0.02 * lenV);
	vec3 dir = V / down;                 // Weg je Einheit Abstieg
	vec3 lightC = modvLight();
	vec3 g = P + dir * MODV_DEPTH;
	float distG = lenV + length(dir) * MODV_DEPTH;
	float outside;
	vec3 col = modvFloor(g, 1.6, outside);
	// (Nutzer 06.12. 21:30 "rund gestalten statt viereckig"): der verschwommene Planetenboden laeuft kreisfoermig um die Kartenmitte in den
	// Dunst aus (vorher nach dem Abstand zum quadratischen Kartenrand)
	float rad = length((ModelUVLightmapMatrix * vec4(g, 1.0)).xy - 0.5) * 2.0;
	vec3 haze = mix(modvFloor(g, 9.0, outside), vec3(0.70, 0.72, 0.76), 0.45) * lightC;
	// ausserhalb der Karte geht der Boden weich in den Dunst ueber
	vec3 c = mix(col * lightC, haze, max(0.15 + 0.85 * smoothstep(9000.0, 32000.0, distG), smoothstep(0.95, 1.40, rad)));
	// (Wunsch 05.12. 15:12 "muesste dieses Graue nicht viel groesser sein und nicht ploetzlich aufhoeren?"): zum Kartenrand und in die Ferne
	// genau der Dunst des Orbit-Bodens jenseits der Karte und des Horizonts (display3d: hazeTint * lightC) - keine Kante mehr am Kartenrand
	vec3 skyHaze = min(vec3(0.62, 0.66, 0.72) * lightC, vec3(1.0));
	return mix(c, skyHaze, max(smoothstep(1.05, 1.45, rad), smoothstep(20000.0, 60000.0, distG)));
}
#endif
#include "pointlights.frag"

#ifdef NEWGL
// MOD (Nutzer 06.12. 22:08 "die verpixelten Transitions, die ich mal gefordert hatte, waren eine schlechte Idee ... nicht mehr der Pixellook"):
// wieder weiche Uebergaenge - die Boeden mischen sich nach den Ecken-Gewichten, Decals behalten ihre eigene Deckkraft. Decals (Strassen,
// Krater, Klippen, Beton ...) enden an Feldern ohne passendes Decal nicht mit hartem Schnitt, sondern blenden weich aus
// (Kanten N, O, S, W = Bits 24-27, Ecken NO, SO, SW, NW = Bits 16-19 der Decal-Nummer, terrain.cpp).
float modtDist(vec2 f, int k)
{
	if (k == 0) { return f.y; }
	if (k == 1) { return 1.0 - f.x; }
	if (k == 2) { return 1.0 - f.y; }
	if (k == 3) { return f.x; }
	if (k == 4) { return length(vec2(1.0 - f.x, f.y)); }
	if (k == 5) { return length(vec2(1.0 - f.x, 1.0 - f.y)); }
	if (k == 6) { return length(vec2(f.x, 1.0 - f.y)); }
	return length(f);
}
vec4 modtW = vec4(0.25);   // Boden-Gewichte
vec2 modtF = vec2(0.5);    // Lage im Feld (0..1)
void modtSetup()
{
	vec4 w = fgroundWeights;
	modtF = clamp(vec2(w.z + w.w, w.y + w.z), 0.0, 1.0);   // Lage im Feld, genau aus den Ecken-Gewichten
	modtW = w;
}
float modtDecalKeep(int tileNo)   // 1 = Decal zeigen, zur Kante ohne passendes Decal weich auf 0
{
	int flags = ((tileNo >> 24) & 15) | (((tileNo >> 16) & 15) << 4);
	if (flags == 0) { return 1.0; }
	float d = 9.0;
	for (int k = 0; k < 8; k++) { if ((flags & (1 << k)) != 0) { d = min(d, modtDist(modtF, k)); } }
	return smoothstep(0.0, 0.45, d);
}
// MOD (06.12., Engine-Plan wie C&C3 "eigene Texturierung fuer Klippen"): steile Haenge werden von der Seite texturiert statt von oben
// (keine senkrecht gestreckten Texturen mehr); Uebergang ab etwa 37 Grad.
bool modcSide = false;            // dieser Bildpunkt seitlich projiziert
vec2 modcSideUv = vec2(0.0);      // Welt-Einheiten (wie uvGround)
vec2 modcGx = vec2(0.0), modcGy = vec2(0.0);   // Ableitungen der seitlichen Decal-UV (ausserhalb jeder Verzweigung)
void modcSetup()
{
	vec3 n = transpose(ModelTangentMatrix)[2];
	n *= inversesqrt(max(dot(n, n), 1e-8));
	float steep = smoothstep(0.80, 0.55, n.y);
	vec2 a = vec2(-posModelSpace.z, -posModelSpace.y), b = vec2(posModelSpace.x, -posModelSpace.y);
	modcSideUv = (abs(n.x) > abs(n.z)) ? a : b;
	vec2 su = modcSideUv / 128.0;   // Ableitungen fuer die gespiegelte Decal-UV (Mass 1/128 je Einheit)
	modcGx = dFdx(su); modcGy = dFdy(su);
	// (06.12.) weiche, unregelmaessige Grenzlinie statt gepixelter Aufloesung
	float wob = fract(sin(dot(floor(posModelSpace.xz / 96.0), vec2(127.1, 311.7))) * 43758.5453);
	modcSide = steep > 0.35 + 0.3 * wob;
}
// MOD (07.12., Supreme-Commander-Studie "Upper Albedo" + Gelaendenormale): je Karte gebackene Makrokarte (src/modterrainmacro.cpp),
// bikubisch gelesen (B-Spline aus vier bilinearen Abtastungen). R = Helligkeit (0,5 = 1), G = kuehl/feucht .. warm/trocken,
// B/A = Normale x/z der geglaetteten Gelaendehoehe. Ersetzt das fruehere prozedurale Rauschen.
// (10.12.) Die Textur ist doppelt breit: links die Makrokarte, rechts die Stranddaten (off = 0 / 0,5). Abtastpunkte bleiben in
// ihrer Haelfte (keine Mischung an der Naht).
vec4 modmSampleAt(vec2 uv, float off)
{
	vec2 texSize = vec2(textureSize(modMacroTex, 0)) * vec2(0.5, 1.0);
	vec2 st = uv * texSize - 0.5;
	vec2 i = floor(st);
	vec2 f = st - i;
	vec2 f2 = f * f, f3 = f2 * f;
	vec2 wm1 = (1.0 - 3.0 * f + 3.0 * f2 - f3) / 6.0;
	vec2 w0 = (3.0 * f3 - 6.0 * f2 + 4.0) / 6.0;
	vec2 w1 = (-3.0 * f3 + 3.0 * f2 + 3.0 * f + 1.0) / 6.0;
	vec2 w2 = f3 / 6.0;
	vec2 g0 = wm1 + w0, g1 = w1 + w2;
	vec2 p0 = (i - 1.0 + w0 / g0 + 0.5) / texSize;
	vec2 p1 = (i + 1.0 + w2 / g1 + 0.5) / texSize;
	float lo = 0.5 / texSize.x, hi = 1.0 - 0.5 / texSize.x;
	p0.x = clamp(p0.x, lo, hi) * 0.5 + off; p1.x = clamp(p1.x, lo, hi) * 0.5 + off;
	return g0.y * (g0.x * textureLod(modMacroTex, p0, 0.0) + g1.x * textureLod(modMacroTex, vec2(p1.x, p0.y), 0.0))
	     + g1.y * (g0.x * textureLod(modMacroTex, vec2(p0.x, p1.y), 0.0) + g1.x * textureLod(modMacroTex, p1, 0.0));
}
vec4 modmSample(vec2 uv) { return modmSampleAt(uv, 0.0); }
// Wertrauschen fuer die Strandkante (wild hin und her, klar statt verschwommen)
float modbHash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float modbNoise(vec2 p)
{
	vec2 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(modbHash(i), modbHash(i + vec2(1.0, 0.0)), f.x), mix(modbHash(i + vec2(0.0, 1.0)), modbHash(i + vec2(1.0, 1.0)), f.x), f.y);
}
#endif

vec3 getGroundUv(int i) {
	uint groundNo = fgrounds[i];
#ifdef NEWGL
	if (modcSide) { return vec3(modcSideUv * groundScale[groundNo/4u][groundNo%4u], float(groundNo)); }   // MOD (06.12.): Klippen seitlich
#endif
	return vec3(uvGround * groundScale[groundNo/4u][groundNo%4u], float(groundNo));
}

struct BumpData {
	vec4 color;
	vec3 N;
	float gloss;
};

// MOD (11.12., Regel "keine Pixeloptik"): die alte Untergrund-Kachel ist grobe Pixelkunst - auf dem Boden etwas weicher abgetastet
// (die Koernung kommt in modugApply fein und scharf zurueck); Waende bleiben wie sie waren
float modUgBias = 0.0;
// MOD (11.12., Nutzer 10.12. 22:26 "neue Bodenart: Lavafelder/Fluesse"): Lava im Untergrund - Anteil aus der Makrokarte (zweite Haelfte .r,
// je Feldecke weich), fliessende Kruste mit gluehenden Rissen; das Gluehen kommt nach dem Licht dazu (leuchtet selbst)
vec3 modLavaEmit = vec3(0.0);
void getGroundBM(int i, inout BumpData res) {
	vec3 uv = getGroundUv(i);
#ifdef NEWGL
	float w = modtW[i];   // MOD (06.12.): weich nach den Ecken-Gewichten
#else
	float w = fgroundWeights[i];
#endif
	vec4 color = texture2DArray(groundTex, uv, WZ_MIP_LOAD_BIAS + modUgBias);
	if (linearLighting != 0)
	{
		// The layer blend was tuned for display values, so re-encode each layer before the weighted sum
		color.rgb = wzLinearToSrgb(color.rgb);
	}
	res.color += color * w;
	vec3 N = texture2DArray(groundNormal, uv, WZ_MIP_LOAD_BIAS).xyz;
	N = mix(normalize(N * 2.f - 1.f), vec3(0.f,0.f,1.f), vec3(float(N == vec3(0.f,0.f,0.f))));
	res.N += N * w;
	res.gloss += texture2DArray(groundSpecular, uv, WZ_MIP_LOAD_BIAS).r * w;
}

vec3 blendAddEffectLighting(vec3 a, vec3 b) {
	return a + b;
}

// MOD (06.12., Engine-Plan wie C&C3 "wandernde Wolkenschatten"): grosse, weiche Wolkenschatten ziehen langsam ueber die Karte - sie
// daempfen nur das Sonnenlicht (hoechstens um ein Viertel), bei Regen dichter. Zeit kommt aus modWet.z.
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

// MOD (Nutzer 06.12. 16:34 "Glanzkarten fuer den Boden auch ohne Regen ein kleines bisschen merkbar, aber nicht zu viel"):
// Gewicht des Glanzes - vorher gloss^2 (bei typischem trockenem Boden 0,3 nur 9 %), jetzt etwa doppelt so viel, bei glaenzenden
// Stellen (Fels, Metall, Nasses) nur wenig mehr als vorher
float modGroundGlossWeight(float gloss)
{
	return min(gloss * (0.35 + 0.65 * gloss) * 1.2, 1.0);
}

vec4 doBumpMapping(BumpData b, vec3 groundLightDir, vec3 groundHalfVec) {
	vec3 L = normalize(groundLightDir);
	float diffuseFactor = lambertTerm(b.N, L); // diffuse lighting
	diffuseFactor *= modCloudShade(posModelSpace);   // MOD (06.12.): Wolkenschatten
	float visibility = getShadowVisibility(posModelSpace, posViewSpace, diffuseFactor, 0.001f);
	diffuseFactor = min(diffuseFactor, visibility*diffuseFactor);

	float specularFactor = blinnTerm(b.N, normalize(groundHalfVec), b.gloss, 16.f);

	vec4 lightmap_vec4 = texture(lightmap_tex, uvLightmap, 0.f);
	float adjustedTileBrightness = pow(lightmap_vec4.a, 2.f-lightmap_vec4.a); // ... * tile brightness / ambient occlusion (stored in lightmap.a)
	vec4 res;
	vec4 albedoLinear = b.color;
	float pointLightGloss = b.gloss;
	if (linearLighting != 0)
	{
		// The tier's lighting was tuned for display values, so it is evaluated in display space
		vec3 ambientD = wzLinearToSrgb(ambientLight.rgb);
		vec3 diffuseD = wzLinearToSrgb(diffuseLight.rgb);
		vec3 specularD = wzLinearToSrgb(specularLight.rgb);
		vec3 lightD = ambientD * adjustedTileBrightness + diffuseD * diffuseFactor + lightmap_vec4.rgb / 1.4f;
		vec3 specD = (specularD * specularFactor * diffuseFactor + lightmap_vec4.rgb / 2.5f) * modGroundGlossWeight(b.gloss);
		res = vec4(wzSrgbToLinear(b.color.rgb * lightD + specD), b.color.a);
		albedoLinear.rgb = wzSrgbToLinear(b.color.rgb);
		// Like the albedo, the gloss map scales display values, so convert it to linear the same way
		pointLightGloss = wzSrgbToLinear(vec3(b.gloss)).r;
	}
	else
	{
		vec4 adjustedAmbientLight = ambientLight * adjustedTileBrightness;
		vec4 light = adjustedAmbientLight + diffuseLight * diffuseFactor;
		light.rgb = blendAddEffectLighting(light.rgb, lightmap_vec4.rgb / 1.4f); // additive color (from environmental point lights / effects)

		vec4 light_spec = specularLight * specularFactor * diffuseFactor;
		light_spec.rgb = blendAddEffectLighting(light_spec.rgb, lightmap_vec4.rgb / 2.5f); // additive color (from environmental point lights / effects)
		light_spec *= modGroundGlossWeight(b.gloss);

		res = (b.color*light) + light_spec;
	}

#if WZ_POINT_LIGHT_ENABLED == 1
	// point lights
	vec2 clipSpaceCoord = gl_FragCoord.xy / vec2(float(viewportWidth), float(viewportHeight));
	// The light loop works in world space, so the tangent frame is inverted once here.
	// The frame is built orthonormal, so its transpose stands in for its inverse, and the third column of that is the vertex normal.
	mat3 tangentToWorld = transpose(ModelTangentMatrix);
	res += iterateOverAllPointLights(clipSpaceCoord, posModelSpace, tangentToWorld * b.N, tangentToWorld[2], tangentToWorld * normalize(groundHalfVec - groundLightDir), albedoLinear, pointLightGloss);
#endif

	// Calculate water murkiness based on non-constant-density-fog, see https://iquilezles.org/articles/fog/
	vec3 c2p = normalize(posModelSpace - cameraPos.xyz); // camera to point vector
	vec3 c = normalize(cameraPos.xyz);
	float inscatter = 0.007; // in-scattering
	float extinction = 0.001; // extinction
	float murkyFactor = exp(-c.y * extinction) * (1.0 - exp( -(posModelSpace.y+40.0) * c2p.y * extinction)) / (-c2p.y * extinction);
	float murkiness = inscatter * murkyFactor;
	float waterDeep = 0.003 * murkyFactor;
	murkiness = clamp(murkiness, 0.0, 1.0);
	waterDeep = clamp(waterDeep, 0.0, 1.0);
	// The murk color, its depth fade and the tile attenuation in lightmap.a were tuned for display values,
	// so under linear lighting they apply in display space
	vec3 murkColor = vec3(0.315,0.425,0.475)*vec3(1.0-waterDeep);
	if (linearLighting != 0)
	{
		vec3 display = mix(wzLinearToSrgb(res.rgb), murkColor, murkiness) * lightmap_vec4.a;
		return vec4(wzSrgbToLinear(display), b.color.a);
	}
	res.rgb = mix(res.rgb, murkColor, murkiness);
	return vec4(res.rgb * lightmap_vec4.a, b.color.a);
}

// MOD (Wunsch 07.12. 15:38 "unregelmaessige Grabenwaende", 10.12.): im Untergrund laeuft die Felswand nach oben ins Schwarze - nach der
// Hoehe des (verformten) Wandpunkts mit gezackter Grenze statt nach der kachelgeraden Lichtkarte; Boden bleibt voll, Felsdecke schwarz
float modugHash(vec2 p) { return fract(sin(dot(p, vec2(41.3, 289.1))) * 43758.5453); }
float modugNoise(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(modugHash(i), modugHash(i + vec2(1.0, 0.0)), f.x), mix(modugHash(i + vec2(0.0, 1.0)), modugHash(i + vec2(1.0, 1.0)), f.x), f.y);
}
float modugFade(vec3 P)
{
	if (modMacro.w > -0.5) { return 1.0; }
	vec2 w = vec2(P.x, -P.z);
	float n = modugNoise(w / 170.0) * 0.6 + modugNoise(w / 47.0) * 0.3 + modugNoise(w / 13.0) * 0.1;
	float top = 190.0 + (n - 0.5) * 130.0;   // dunkle Felswaende (Wunschbild): unten vom Boden beleuchtet, ab halber Hoehe schwarz
	return 1.0 - smoothstep(max(top - 165.0, 16.0), top, P.y);
}

// MOD (Wunsch 07.12. 17:47 "braunes gestein", 06.12. "HQ-Steintexturen" fuer den Untergrund): Gestein des Untergrunds direkt im Shader -
// braun-grauer Fels mit Flecken, feinem Korn, Rissen (Zellgrenzen) und auf den Waenden waagerechten Schichten; Relief in der Normalen.
// Ersetzt die verpixelte Untergrund-Kachel (nur Gelaende-Qualitaet "Hoch"; die anderen Stufen behalten die Kachel).
float modugFbm(vec2 p)
{
	float s = 0.0, a = 0.5;
	for (int i = 0; i < 4; ++i) { s += a * modugNoise(p); p = p * 2.03 + vec2(17.1, 9.3); a *= 0.5; }
	return s / 0.9375;
}
float modugCells(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = fract(p);
	float d1 = 8.0, d2 = 8.0;
	for (int y = -1; y <= 1; ++y)
	{
		for (int x = -1; x <= 1; ++x)
		{
			vec2 g = vec2(float(x), float(y));
			vec2 o = vec2(modugHash(i + g), modugHash(i + g + vec2(5.2, 1.3)));
			float d = length(g + o - f);
			if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) { d2 = d; }
		}
	}
	return d2 - d1;
}
// Risse: nur ein Teil der Zellgrenzen (vom Rauschen ausgewaehlt), duenn, mit verbogenem Verlauf - kein gleichmaessiges Pflaster
float modugCrack(vec2 w)
{
	vec2 warp = vec2(modugNoise(w / 40.0), modugNoise(w / 40.0 + 7.3)) * 26.0;
	float e = modugCells((w + warp) / 150.0);
	float sel = smoothstep(0.42, 0.62, modugNoise(w / 110.0 + 2.1));
	return (1.0 - smoothstep(0.012, 0.045, e)) * sel;
}
// (Nutzer 11.12. 21:09, Bild alter_untergrundboden.png: "ich hoffe du hast diesen Boden nicht komplett rausgeworfen. Denn der war gut.
// Meine Idee: Einfach beide benutzen und aufeinander drueberlegen (mit dem neuen). So haette man wie in den Decals von supreme commander
// ein unregelmaessiges Muster"; 21:39 "ich dachte eher dass der gesamte Boden mit beiden ausgelegt wird"): der fruehere Plattenboden -
// ALLE Zellgrenzen als Fugen, kleinere Platten - liegt ueber dem ganzen Boden, darueber das neue Gestein mit seinen wenigen langen
// Rissen und Flecken. Die Fugen sind von Stelle zu Stelle verschieden kraeftig: zusammen ein unregelmaessiges Bild.
float modugPlates(vec2 w)
{
	vec2 warp = vec2(modugNoise(w / 31.0 + 4.1), modugNoise(w / 31.0 + 9.7)) * 14.0;
	float e = modugCells((w + warp) / 62.0);
	return 1.0 - smoothstep(0.02, 0.085, e);
}
float modugHeight(vec2 w)
{
	return modugFbm(w / 60.0 + 3.7) * 0.6 + modugNoise(w / 9.0) * 0.25 - modugCrack(w) * 0.5;
}
// (Nutzer 10.12. 22:26 "Den alten [grauen Boden] bitte aber auch behalten ... Vielleicht den Grauen eher in den Kristallhoehlen verwenden
// (aber nur selten!)"): in seltenen grossen Flecken am Boden (in Kristallhoehlen etwas haeufiger, crystal = Makrokarte zweite Haelfte .a)
// bleibt die alte graue Kachel; die Waende tragen das neue Gestein (Nutzer 11.12. 03:51, frueherer Wunsch "Waende wie sie waren" zurueckgestellt)
void modugApply(inout BumpData b, vec3 P, mat3 MT, float crystal)
{
	vec3 n = transpose(MT)[2];
	n *= inversesqrt(max(dot(n, n), 1e-8));
	vec2 w; vec3 e1; vec3 e2;
	if (abs(n.y) > 0.6) { w = vec2(P.x, -P.z); e1 = vec3(1.0, 0.0, 0.0); e2 = vec3(0.0, 0.0, -1.0); }
	else if (abs(n.x) > abs(n.z)) { w = vec2(-P.z, P.y); e1 = vec3(0.0, 0.0, -1.0); e2 = vec3(0.0, 1.0, 0.0); }
	else { w = vec2(P.x, P.y); e1 = vec3(1.0, 0.0, 0.0); e2 = vec3(0.0, 1.0, 0.0); }
	float big = modugFbm(w / 260.0);
	float mid = modugFbm(w / 60.0 + 3.7);
	float fine = modugNoise(w / 9.0) * 0.6 + modugNoise(w / 3.5) * 0.4;
	float crack = modugCrack(w);
	float plate = 0.0;
	if (abs(n.y) > 0.6)
	{
		plate = modugPlates(w) * (0.50 + 0.50 * smoothstep(0.25, 0.75, modugNoise(w / 240.0 + 17.3)));
		crack = max(crack, plate);
	}
	vec3 dark = vec3(0.25, 0.19, 0.15), light = vec3(0.50, 0.41, 0.32), warm = vec3(0.56, 0.36, 0.21);
	vec3 c = mix(dark, light, smoothstep(0.25, 0.75, mid * 0.7 + big * 0.3));
	c = mix(c, warm, smoothstep(0.55, 0.85, big) * 0.35);
	c *= 0.84 + 0.26 * fine;
	float dust = smoothstep(0.6, 0.85, modugFbm(w / 140.0 + 5.5));
	c = mix(c, vec3(0.46, 0.40, 0.34), dust * 0.35);
	if (abs(n.y) <= 0.6) { c *= 0.9 + 0.1 * sin(P.y / 9.0 + big * 6.0); }
	// kleine Kiesel auf dem Boden
	if (abs(n.y) > 0.6)
	{
		float peb = smoothstep(0.78, 0.86, modugNoise(w / 5.0 + 11.0));
		c = mix(c, light * 1.15, peb * 0.5);
	}
	if (abs(n.y) > 0.6) { c *= 1.06 - 0.10 * plate; }   // Plattenflaechen etwas heller als ihre Fugen
	c *= 1.0 - 0.55 * crack;
	vec2 wf = vec2(P.x, -P.z);
	float grey = max(smoothstep(0.66, 0.74, modugNoise(wf / 900.0 + 31.7)) * 0.9,
	                 crystal * smoothstep(0.64, 0.74, modugNoise(wf / 420.0 + 12.9)));
	// (Nutzer 11.12. 23:12 "Grauer Pixelboden ... Behalt ihn zwar (nicht loeschen), aber benutzt ihn erstmal nicht mehr"): aus
	grey = 0.0;
	// (11.12.) Boden = nahe der Bodenhoehe (8) oder flach: vorher nur das Gefaelle - unebene gebohrte Stellen zeigten die alte Kachel und
	// flachgezogene Gebaeude-Grundflaechen standen als harte Rechtecke darin
	float floorW = max(1.0 - smoothstep(30.0, 70.0, P.y), smoothstep(0.72, 0.9, n.y)) * smoothstep(0.3, 0.5, n.y);
	// (Nutzer 11.12. 03:51 "Waende wieder im alten Look - warte damit. die neuen sehen jetzt super aus. lass die"): die Waende behalten das
	// neue Gestein; nur auf dem Boden bleiben die seltenen grauen Flecken der alten Kachel
	float keep = 1.0 - floorW * grey;   // 1 = neues Gestein, 0 = alte Kachel (graue Flecken am Boden)
	if (floorW > 0.0) { b.color.rgb *= mix(1.0, 0.86 + 0.18 * fine + 0.08 * smoothstep(0.7, 0.9, modugNoise(w / 1.6)), floorW); }
	if (keep <= 0.0) { return; }
	vec3 oldColor = b.color.rgb; float oldGloss = b.gloss; vec3 oldN = b.N;
	b.color.rgb = c;
	b.gloss = (0.06 + 0.10 * fine) * (1.0 - crack);
	// Relief: Gefaelle der Hoehe entlang der Kartenrichtungen
	float h0 = modugHeight(w);
	float gx = (modugHeight(w + vec2(2.5, 0.0)) - h0) / 2.5;
	float gy = (modugHeight(w + vec2(0.0, 2.5)) - h0) / 2.5;
	vec3 np = normalize(n - 9.0 * (gx * e1 + gy * e2));
	b.N = normalize(MT * np);
	b.color.rgb = mix(oldColor, b.color.rgb, keep);
	b.gloss = mix(oldGloss, b.gloss, keep);
	b.N = normalize(mix(oldN, b.N, keep));
}

vec4 main_bumpMapping() {
	BumpData bump;
	bump.color = vec4(0.f);
	bump.N = vec3(0.f);
	bump.gloss = 0.f;
#ifdef NEWGL
	modtSetup();
	modcSetup();   // MOD (06.12.): Klippen seitlich texturieren
#endif
	if (modMacro.w < -0.5) { modUgBias = 1.7 * (1.0 - smoothstep(26.0, 60.0, posModelSpace.y)); }
	getGroundBM(0, bump);
	getGroundBM(1, bump);
	getGroundBM(2, bump);
	getGroundBM(3, bump);

	if (tile >= 0) {
#ifdef NEWGL
		vec3 uv = vec3(uvDecal, float(tile & 0xFFFF));   // MOD (26.11.): Bits 16-27 = Kanten/Ecken ohne passendes Decal
#else
		vec3 uv = vec3(uvDecal, float(tile));
#endif
		vec4 decalColor = texture2DArray(decalTex, uv, WZ_MIP_LOAD_BIAS + modUgBias);
#ifdef NEWGL
		// MOD (Nutzer 06.12. 21:21 "so sollen die Strassen nicht aussehen - die Kanten sind komplett mit Wuestenterrain verpixelt, im Classic Look sahen sie besser aus"): Strassen (Bit 20, terrain.cpp) mit sauberer Kante aus der eigenen Deckkraft statt gepixelter Aufloesung
		if (((tile >> 20) & 1) != 0) { decalColor.a = smoothstep(0.3, 0.7, decalColor.a); }
		decalColor.a *= modtDecalKeep(tile);
		// MOD (06.12.): deckende Decals (Klippen) an steilen Stellen seitlich - die Farbe; Deckkraft, Normale und Glanz bleiben von oben
		if (modcSide && decalColor.a > 0.9)
		{
			vec2 m = modcSideUv / 256.0;   // gespiegelt wiederholt: Decal-Kacheln passen an ihren Raendern nicht nahtlos aneinander
			vec3 suv = vec3(1.0 - abs(fract(m) * 2.0 - 1.0), uv.z);
			decalColor.rgb = textureGrad(decalTex, suv, modcGx, modcGy).rgb;
		}
#endif
		if (linearLighting != 0)
		{
			// The decal mixes over the layers in display space as well
			decalColor.rgb = wzLinearToSrgb(decalColor.rgb);
		}
		float a = decalColor.a;
		// blend color, normal and gloss with ground ones based on alpha
		bump.color = (1.f - a)*bump.color + a*vec4(decalColor.rgb, 1.f);
		vec3 n = texture2DArray(decalNormal, uv, WZ_MIP_LOAD_BIAS).xyz;
		vec3 n_normalized = normalize(n * 2.f - 1.f);
		n = mix(vec3(n_normalized.xy * decal2groundMat2, n_normalized.z), vec3(0.f,0.f,1.f), vec3(float(n == vec3(0.f,0.f,0.f))));
		bump.N = (1.f - a)*bump.N + a*n;
		bump.gloss = (1.f - a)*bump.gloss + a*texture2DArray(decalSpecular, uv, WZ_MIP_LOAD_BIAS).r;
	}
	// Every lighting term below assumes unit length - but a weighted sum of unit normals is shorter than unit when they disagree (so normalize)
	bump.N = normalize(bump.N);
	if (modMacro.w < -0.5)   // MOD (10.12.): Untergrund-Gestein
	{
		float modugCr = 0.0;
#ifdef NEWGL
		if (modMacro.z > 0.5) { modugCr = modmSampleAt(vec2(posModelSpace.x, -posModelSpace.z) / 128.0 * modMacro.xy, 0.5).a; }
#endif
		modugApply(bump, posModelSpace, ModelTangentMatrix, modugCr);
#ifdef NEWGL
		if (modMacro.z > 0.5)
		{
			float lava = modmSampleAt(vec2(posModelSpace.x, -posModelSpace.z) / 128.0 * modMacro.xy, 0.5).r;
			if (lava > 0.02)
			{
				vec2 lw = vec2(posModelSpace.x, -posModelSpace.z);
				float lt = modWet.z;
				vec2 flow = vec2(lt * 1.6, lt * 0.9);
				float warp = modugFbm(lw / 160.0 - flow / 300.0);
				float n = modugFbm(lw / 55.0 + flow / 55.0 + warp * 1.7);
				float crack = modugCrack(lw * 0.9 + flow * 0.4 + warp * 40.0);
				float crust = smoothstep(0.42, 0.66, n) * (1.0 - crack * 0.85);
				float hot = (1.0 - crust) * smoothstep(0.35, 0.85, lava);
				float pulse = 0.82 + 0.18 * sin(lt * 1.7 + n * 9.0);
				vec3 crustCol = mix(vec3(0.10, 0.05, 0.035), vec3(0.20, 0.10, 0.06), modugNoise(lw / 9.0));
				bump.color.rgb = mix(bump.color.rgb, crustCol, smoothstep(0.25, 0.75, lava));
				bump.gloss = mix(bump.gloss, 0.25 * crust, smoothstep(0.25, 0.75, lava));
				vec3 hotCol = mix(vec3(0.95, 0.22, 0.03), vec3(1.0, 0.78, 0.30), hot * hot);
				modLavaEmit = hotCol * hot * 1.5 * pulse;
				// Hitzeschein am Rand der Lava (auf dem Gestein daneben)
				modLavaEmit += vec3(1.0, 0.32, 0.06) * 0.22 * smoothstep(0.02, 0.45, lava) * (1.0 - smoothstep(0.45, 0.8, lava));
			}
		}
#endif
	}
#ifdef NEWGL
	vec3 modLight = groundLightDir, modHalf = groundHalfVec;
	if (modMacro.z > 0.5)
	{
		vec2 modmUv = vec2(posModelSpace.x, -posModelSpace.z) / 128.0 * modMacro.xy;
		vec4 m = modmSample(modmUv);
		bump.color.rgb *= m.r * 2.0 * mix(vec3(0.965, 1.0, 1.035), vec3(1.035, 1.0, 0.965), m.g);
		// (Wunsch 07.12. 17:47 "den strandbereich so nah wie moeglich an den screenshot heranzubekommen" - Supreme Commander 1):
		// breiter heller Sandstrand am Wasser, zum Bewuchs eine gezackte, klare Kante mit dunklem Saum, an der Wasserlinie nasser Sand;
		// unter Wasser bleibt der Sand (schimmert tuerkis durch)
		if (mod(max(modMacro.w, 0.0), 10.0) > 0.5)   // (11.12.) Strandsorte = w mod 10 (w enthaelt auch die Jahreszeit)
		{
			vec4 e = modmSampleAt(modmUv, 0.5);
			vec2 wp = vec2(posModelSpace.x, -posModelSpace.z);
			float nz = modbNoise(wp / 150.0) * 0.55 + modbNoise(wp / 46.0) * 0.30 + modbNoise(wp / 14.0) * 0.15;
			float edge = e.r + (nz - 0.5) * 0.55;
			float sand = smoothstep(0.48, 0.52, edge);
			float lip = smoothstep(0.38, 0.47, edge) * (1.0 - smoothstep(0.47, 0.50, edge));
			float grain = modbNoise(wp / 6.0) * 0.6 + modbNoise(wp / 23.0) * 0.4;
			vec3 sandCol = mod(max(modMacro.w, 0.0), 10.0) < 1.5 ? vec3(0.74, 0.68, 0.56) : vec3(0.56, 0.56, 0.54);
			sandCol *= 0.92 + 0.14 * grain;
			vec3 wetCol = sandCol * (mod(max(modMacro.w, 0.0), 10.0) < 1.5 ? vec3(0.70, 0.66, 0.60) : vec3(0.72, 0.72, 0.74));
			float wet = smoothstep(0.35, 0.85, e.g + (nz - 0.5) * 0.3);
			sandCol = mix(sandCol, wetCol, wet);
			bump.color.rgb = mix(bump.color.rgb * (1.0 - 0.38 * lip), sandCol, sand);
			bump.gloss = mix(bump.gloss, 0.04 + 0.30 * wet, sand);
		}
		// geglaettete Gelaendenormale statt der Eckennormale des Netzes (an Klippen bleibt die scharfe Netznormale)
		vec2 nxz = m.ba * 2.0 - 1.0;
		vec3 nMacro = normalize(vec3(nxz.x, sqrt(max(1.0 - dot(nxz, nxz), 0.0)), nxz.y));
		vec3 nMesh = transpose(ModelTangentMatrix)[2];
		vec3 nG = normalize(mix(nMesh, nMacro, smoothstep(0.45, 0.8, min(nMacro.y, nMesh.y))));
		vec3 tangent = normalize(cross(nG, vec3(1.0, 0.0, 0.0)));
		vec3 bitangent = cross(nG, tangent);
		mat3 tbn = transpose(mat3(tangent, bitangent, nG));
		modLight = tbn * sunPos.xyz;
		modHalf = modLight + tbn * normalize(cameraPos.xyz - posModelSpace);
	}
#else
	vec3 modLight = groundLightDir, modHalf = groundHalfVec;
#endif
	if (modMacro.w > 9.5)   // MOD (11.12., Nutzer 10.12. 22:26): Jahreszeiten-Texturset (modgfxquality::season)
	{
		float season = floor(modMacro.w / 10.0 + 0.01);
		vec3 c = bump.color.rgb;
		float gr = clamp((c.g - max(c.r, c.b)) * 7.0, 0.0, 1.0);   // Bewuchs (gruenliche Bildpunkte)
		vec2 sw = vec2(posModelSpace.x, -posModelSpace.z);
		float l = dot(c, vec3(0.299, 0.587, 0.114));
		if (season < 1.5)
		{
			// Fruehling/Sommer: helleres, frischeres, satteres Gruen, Boden etwas freundlicher
			vec3 fresh = c * vec3(0.86, 1.16, 0.74) * 1.10;
			c = mix(c, fresh, gr * 0.85);
			float l2 = dot(c, vec3(0.299, 0.587, 0.114));
			c = mix(vec3(l2), c, 1.0 + 0.14 * gr) * 1.04;
		}
		else
		{
			// Herbst: Bewuchs braun/orange/gelb, alles etwas grauer, nasser Laubteppich (waechst mit der Zeit)
			float n = modugNoise(sw / 90.0), n2 = modugNoise(sw / 23.0 + 4.1);
			vec3 fall = mix(vec3(0.62, 0.34, 0.10), vec3(0.78, 0.58, 0.20), n) * mix(0.85, 1.1, n2);
			c = mix(c, fall * (l * 2.1 + 0.08), gr * 0.88);
			float l3 = dot(c, vec3(0.299, 0.587, 0.114));
			c = mix(c, vec3(l3) * vec3(0.98, 0.97, 0.95), 0.14);
			vec3 nUp = transpose(ModelTangentMatrix)[2];
			float flatG = smoothstep(0.82, 0.95, nUp.y * inversesqrt(max(dot(nUp, nUp), 1e-8)));
			float dens = clamp(0.3 + modWet.z / 1500.0, 0.3, 0.9) * smoothstep(0.25, 0.6, modugNoise(sw / 140.0 + 9.3) * 0.7 + gr * 0.3) * flatG;
			for (int k = 0; k < 2; k++)
			{
				float sc = k == 0 ? 7.0 : 5.3;
				vec2 sp = sw / sc + float(k) * vec2(0.37, 0.71);
				vec2 cell = floor(sp);
				vec2 f = fract(sp) - 0.5;
				float h = fract(sin(dot(cell, vec2(127.1, 311.7)) + float(k) * 17.0) * 43758.5453);
				float h2 = fract(h * 91.37);
				float ang = h2 * 6.2831853;
				vec2 q = mat2(cos(ang), -sin(ang), sin(ang), cos(ang)) * (f - (vec2(h, h2) - 0.5) * 0.5);
				float leaf = (1.0 - smoothstep(0.82, 1.0, length(q / vec2(0.34, 0.19)))) * step(1.0 - dens, h);
				leaf *= 1.0 - 0.5 * smoothstep(0.0, 0.03, abs(q.y)) * (1.0 - smoothstep(0.03, 0.05, abs(q.y)));   // Blattader
				vec3 leafCol = mix(mix(vec3(0.55, 0.16, 0.06), vec3(0.85, 0.45, 0.08), h2), vec3(0.80, 0.66, 0.18), step(0.72, h));
				c = mix(c, leafCol * (0.8 + 0.3 * n2), leaf);
				bump.gloss = mix(bump.gloss, 0.9, leaf);   // nass glaenzend
			}
		}
		bump.color.rgb = c;
	}
	return doBumpMapping(bump, modLight, modHalf);
}

// MOD (Wunsch 16.11.): Terrain strahlender - etwas heller, kraeftigere Farben, leicht mehr Kontrast (im Anzeige-Farbraum)
// (Nutzer 10.12. 22:26 "genau wieder zurueckstellen"): die Entsaettigung vom 06.12. (0,85) ist exakt zurueckgenommen
vec3 modGradeDisplay(vec3 c)
{
	c *= 1.12;
	float l = dot(c, vec3(0.299, 0.587, 0.114));
	c = mix(vec3(l), c, 1.25);
	c = clamp(c, 0.0, 1.0);   // MOD (05.12.): erst begrenzen - die Kontrastkurve faltet Werte ueber 1,5 zurueck (ueberstrahltes Rot wurde tuerkis)
	c = mix(c, c * c * (3.0 - 2.0 * c), 0.18);
	return clamp(c, 0.0, 1.0);
}
vec4 modGrade(vec4 c)
{
	if (linearLighting != 0)
	{
		return vec4(wzSrgbToLinear(modGradeDisplay(wzLinearToSrgb(c.rgb))), c.a);
	}
	return vec4(modGradeDisplay(c.rgb), c.a);
}

#ifdef NEWGL
// MOD (Nutzer 11.12. 23:12 "Lochrand oben ... sieht noch schrecklich aus. bitte unbedingt schoen machen. man soll quasi durch das loch
// theoretisch durchsehen koennen"; Art-Partner Gemini: elliptisches Loch, Ring aus aufgeworfener Erde 0,3-0,5 x Durchmesser, dunkle
// rohe Erde, starke Verdeckung an der Abbruchkante): Einstiegsloecher des Grabepanzers. Die Makrokarte (rechte Haelfte, Alpha) traegt an der
// Oberflaeche ein Abstandsfeld zur Lochkante (0,5 = Kante, 0 innen, 1 ab 96 Einheiten aussen). Innen verwirft das Gelaende jeden Bildpunkt
// (auch im Tiefen-Durchgang, terraindepth.frag - gleiche Abtastung, gleiches Rauschen), so sieht man in die Roehre (modvoxel).
float modHoleA(vec2 wxy)
{
	vec2 ts = vec2(textureSize(modMacroTex, 0));
	vec2 m = wxy / 128.0 * modMacro.xy;
	float hw = ts.x * 0.5;
	float u = clamp(m.x, 0.5 / hw, 1.0 - 0.5 / hw) * 0.5 + 0.5;
	return texture(modMacroTex, vec2(u, m.y)).a;
}
#endif
void main()
{
#ifdef NEWGL
	float modHoleRing = 0.0, modHoleEdge = 0.0;
	if (modMacro.w > -0.5 && modMacro.z > 0.5)
	{
		vec2 hwxy = vec2(posModelSpace.x, -posModelSpace.z);
		float ha = modHoleA(hwxy);
		if (ha < 0.995)
		{
			float hn = (modugNoise(hwxy / 11.0) - 0.5) * 0.10;
			if (ha + hn < 0.5) { discard; }
			modHoleRing = 1.0 - smoothstep(0.5, 0.97, ha + hn * 0.5);
			modHoleEdge = 1.0 - smoothstep(0.5, 0.6, ha + hn);
		}
	}
#else
	float modHoleRing = 0.0, modHoleEdge = 0.0;
#endif
#ifdef NEWGL
	// MOD (Nutzer 11.12. 18:01 "mach mal diese schwarze Flaeche da weg die die Erde abschneidet. Brauchen wir die im Hochorbit
	// ueberhaupt?"): nein - Weltraum-Leere und Gitter-Steg zeichnen nichts (wie schon im klassischen Gelaende-Shader); vorher malten sie
	// hier schwarz (Lichtkarte 0) und verdeckten Sterne und Planeten unter dem Horizont
	if (tile == MODV_TILE + 1 || tile == 2047) { discard; }
	vec4 fragColor = (tile == MODV_TILE) ? vec4(modvColor(posModelSpace), 1.0) : modGrade(main_bumpMapping());   // MOD: Orbit-Leere
#else
	vec4 fragColor = modGrade(main_bumpMapping());
#endif
	if (modHoleRing > 0.0)
	{
		// aufgeworfene, dunklere rohe Erde in Klumpen, Verdeckung an der Abbruchkante
		vec2 hw2 = vec2(posModelSpace.x, -posModelSpace.z);
		float clump = smoothstep(0.35, 0.7, modugNoise(hw2 / 9.0) * 0.6 + modugNoise(hw2 / 3.7) * 0.4);
		vec3 tint = mix(vec3(0.80, 0.72, 0.64), vec3(0.50, 0.40, 0.33), clump);
		fragColor.rgb *= mix(vec3(1.0), tint, modHoleRing);
		fragColor.rgb *= 1.0 - 0.62 * modHoleEdge;
	}
	fragColor.rgb *= modugFade(posModelSpace);   // MOD (10.12.): Untergrund-Wand nach oben ins Schwarze
	fragColor.rgb += (linearLighting != 0) ? wzSrgbToLinear(modLavaEmit) : modLavaEmit;   // MOD (11.12.): Lava leuchtet selbst

	#ifdef NEWGL
	FragColor = fragColor;
	#else
	gl_FragColor = fragColor;
	#endif
}
