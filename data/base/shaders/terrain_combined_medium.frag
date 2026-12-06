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

#ifdef NEWGL
// MOD (Wunsch 26.11. "fehlende Transitions, harte Schnitte bei den Tiles - fuer alles Uebergaenge, aber NICHT blurry, sondern schoen pixelig
// und stark, sodass es den Pixel-Look nicht verliert"; 17:31 "auch einzelne Pixel - fein auslaufen"):
//  - Boden: statt weicher Mischung der vier Ecken-Boeden zeigt jeder Texel (Bildpunkt in Kachel-Aufloesung) genau EINEN Boden - gewaehlt
//    nach dem Ecken-Gewicht plus einer Zufallsschwelle aus 8er-, 4er-, 2er- und 1er-Texel-Bloecken: grobe Klumpen, die zu einzelnen
//    Pixeln ausfransen.
//  - Decals (Strassen, Krater, Klippen, Beton ...): an Feldern ohne Decal oder mit Decal einer anderen Bodenart loesen sie sich zur Kante hin
//    gepixelt auf (Kanten N, O, S, W = Bits 24-27, Ecken NO, SO, SW, NW = Bits 16-19 der Decal-Nummer, terrain.cpp).
uint modtHash(ivec2 p)
{
	uint h = uint(p.x) * 73856093u ^ uint(p.y) * 19349663u;
	h ^= h >> 13u; h *= 0x5bd1e995u; h ^= h >> 15u;
	return h;
}
float modtRand(ivec2 p, int salt)
{
	return float(modtHash(p + ivec2(salt * 7919, salt * 15401)) & 65535u) / 65535.0;
}
float modtThresh(ivec2 tx, int lvMin, int salt)
{
	float t = 0.10 * modtRand(tx >> max(0, lvMin), salt * 4);
	t += 0.15 * modtRand(tx >> max(1, lvMin), salt * 4 + 1);
	t += 0.25 * modtRand(tx >> max(2, lvMin), salt * 4 + 2);
	t += 0.50 * modtRand(tx >> max(3, lvMin), salt * 4 + 3);
	return t;
}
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
int modtLevel(vec2 gx, vec2 gy, float texN)
{
	float texelsPerPixel = max(max(length(gx), length(gy)) * texN, 1e-4);
	return clamp(int(ceil(log2(texelsPerPixel) - 0.25)), 0, 7);
}
// (26.11.) halbdurchsichtige Stellen einer Kachel (Ufer, Krater, Gleise, Decals) nicht weich, sondern gepixelt: je Texelblock ganz oder gar
// nicht, Wahrscheinlichkeit = Deckkraft in der Blockmitte
vec4 modtAlpha(vec4 decal, float layer, vec2 uv, vec2 gx, vec2 gy)
{
	float texN = float(textureSize(decalTex, 0).x);
	int lv = modtLevel(gx, gy, texN);
	float bn = texN / exp2(float(lv));
	vec2 bq = floor(uv * bn);
	float a = textureGrad(decalTex, vec3((bq + 0.5) / bn, layer), gx, gy).a;
	if (a <= 0.004) { return vec4(decal.rgb, 0.0); }
	if (a >= 0.996) { return vec4(decal.rgb, 1.0); }
	float T = modtThresh((ivec2(bq) << lv) + ivec2(int(layer) * 1031, 0), lv, 3);
	return vec4(decal.rgb, T < a ? 1.0 : 0.0);
}
vec4 modtW = vec4(0.25);   // Boden-Gewichte (ein Boden je Texel)
vec2 modtF = vec2(0.5);    // Mitte des Texel-Blocks im Feld (0..1)
ivec2 modtTx = ivec2(0);   // Welt-Texel
int modtLv = 0;            // feinste Stufe (Texel-Block nicht kleiner als ein Bildschirmpixel)
vec2 modtGx = vec2(0.0), modtGy = vec2(0.0);   // Ableitungen der Decal-UV (in modtSetup, ausserhalb jeder Verzweigung)
void modtSetup()
{
	modtGx = dFdx(uvDecal); modtGy = dFdy(uvDecal);
	vec4 w = fgroundWeights;
	vec2 f = clamp(vec2(w.z + w.w, w.y + w.z), 0.0, 1.0);   // Lage im Feld, genau aus den Ecken-Gewichten
	vec2 tc = uvLightmap * vec2(textureSize(lightmap_tex, 0)) - 0.5;   // Weltlage in Feldern
	ivec2 tileO = ivec2(floor(tc - f + 0.5));
	float texN = float(textureSize(decalTex, 0).x);
	vec2 dfx = dFdx(tc), dfy = dFdy(tc);
	modtLv = clamp(int(ceil(log2(max(max(length(dfx), length(dfy)) * texN, 1e-4)) - 0.25)), 0, 7);
	float bn = texN / exp2(float(modtLv));
	vec2 bq = min(floor(f * bn), vec2(bn - 1.0));
	modtF = (bq + 0.5) / bn;
	modtTx = tileO * int(texN) + ivec2(bq) * (1 << modtLv);
	vec2 c = modtF;
	vec4 wc = vec4((1.0 - c.x) * (1.0 - c.y), (1.0 - c.x) * c.y, c.x * c.y, c.x * (1.0 - c.y));
	uvec4 g = fgrounds;
	float bestS = -10.0;
	int bi = 0;
	for (int i = 0; i < 4; i++)
	{
		float tot = 0.0;
		for (int j = 0; j < 4; j++) { if (g[j] == g[i]) { tot += wc[j]; } }
		float sc = tot + (modtThresh(modtTx, modtLv, 20 + int(g[i])) - 0.5) * 1.1;
		if (sc > bestS) { bestS = sc; bi = i; }
	}
	modtW = vec4(0.0);
	modtW[bi] = 1.0;
}
float modtDecalKeep(int tileNo)   // 1 = Decal zeigen, 0 = hier Boden (gepixelte Aufloesung zu Feldern ohne passendes Decal)
{
	int flags = ((tileNo >> 24) & 15) | (((tileNo >> 16) & 15) << 4);
	if (flags == 0) { return 1.0; }
	float d = 9.0;
	for (int k = 0; k < 8; k++) { if ((flags & (1 << k)) != 0) { d = min(d, modtDist(modtF, k)); } }
	const float BAND = 0.45;
	if (d >= BAND) { return 1.0; }
	float wob = (modtRand(ivec2(floor(vec2(modtTx) / 42.0)), 3) - 0.5) * 0.2;
	float p = 1.0 - d / BAND - wob;   // an der Kante fast alles Boden, nach innen immer mehr Decal
	return modtThresh(modtTx, modtLv, 7) < p ? 0.0 : 1.0;
}
#endif

vec3 getGroundUv(int i) {
	uint groundNo = fgrounds[i];
	return vec3(uvGround * groundScale[groundNo/4u][groundNo%4u], float(groundNo));
}

vec3 getGround(int i) {
	vec3 color = texture2DArray(groundTex, getGroundUv(i), WZ_MIP_LOAD_BIAS).rgb;
	if (linearLighting != 0)
	{
		// The layer blend was tuned for display values, so re-encode each layer before the weighted sum
		color = wzLinearToSrgb(color);
	}
#ifdef NEWGL
	return color * modtW[i];   // MOD (26.11.): ein Boden je Block
#else
	return color * fgroundWeights[i];
#endif
}

vec3 blendAddEffectLighting(vec3 a, vec3 b) {
	return min(a + b, vec3(1.0));
}

vec4 main_medium() {
#ifdef NEWGL
	modtSetup();
#endif
	vec3 ground = getGround(0) + getGround(1) + getGround(2) + getGround(3);
#ifdef NEWGL
	vec4 decal = tile >= 0 ? texture2DArray(decalTex, vec3(uvDecal, float(tile & 0xFFFF)), WZ_MIP_LOAD_BIAS) : vec4(0.f);   // MOD (26.11.)
	// MOD (Nutzer 06.12. 21:21 "so sollen die Strassen nicht aussehen - die Kanten sind komplett mit Wuestenterrain verpixelt, im Classic Look sahen sie besser aus"): Strassen (Bit 20, terrain.cpp) mit sauberer Kante aus der eigenen Deckkraft statt gepixelter Aufloesung
	if (tile >= 0 && ((tile >> 20) & 1) != 0) { decal.a = smoothstep(0.3, 0.7, decal.a); }
	else if (tile >= 0) { decal = modtAlpha(decal, float(tile & 0xFFFF), uvDecal, modtGx, modtGy); }   // (26.11.) gepixelte Deckkraft
	decal.a *= tile >= 0 ? modtDecalKeep(tile) : 1.0;
#else
	vec4 decal = tile >= 0 ? texture2DArray(decalTex, vec3(uvDecal, float(tile)), WZ_MIP_LOAD_BIAS) : vec4(0.f);
#endif
	if (linearLighting != 0)
	{
		// The decal mixes over the layers in display space as well
		decal.rgb = wzLinearToSrgb(decal.rgb);
	}

	vec3 L = normalize(groundLightDir);
	vec3 N = vec3(0.f,0.f,1.f);
	float diffuseFactor = lambertTerm(N, L); // diffuse lighting

	float visibility = getShadowVisibility(posModelSpace, posViewSpace, diffuseFactor, 0.001f);

	vec4 lightmap_vec4 = texture(lightmap_tex, uvLightmap, 0.f);
	float tileBrightness = lightmap_vec4.a; // tile brightness / ambient occlusion
	{
		// MOD (Nutzer 03.12. "nur leicht softer - keine ultrascharfe Kante, aber noch Kante"): Rand von Sicht/Licht (Lichtkarte, ein Texel je
		// Feld) ueber gut ein Feld weich - sonst zeichnet die Lichtkarte Treppenstufen
		vec2 pxB = 0.9 / vec2(textureSize(lightmap_tex, 0));
		float aB = texture(lightmap_tex, uvLightmap + vec2( 0.8,  0.3) * pxB).a + texture(lightmap_tex, uvLightmap + vec2(-0.8, -0.3) * pxB).a
		         + texture(lightmap_tex, uvLightmap + vec2(-0.3,  0.8) * pxB).a + texture(lightmap_tex, uvLightmap + vec2( 0.3, -0.8) * pxB).a;
		tileBrightness = tileBrightness * 0.36 + aB * 0.16;
	}
	vec3 albedo = (1.f - decal.a) * ground + decal.a * decal.rgb;
	if (linearLighting != 0)
	{
		// The tier's lighting was tuned for display values, so it is evaluated in display space
		vec3 diffuseD = wzLinearToSrgb(diffuseLight.rgb);
		vec3 ambientD = wzLinearToSrgb(ambientLight.rgb);
		vec3 lightD = (visibility * diffuseD * (diffuseFactor * diffuseFactor) * 0.8 + ambientD * 0.2) * tileBrightness;
		lightD = blendAddEffectLighting(lightD, lightmap_vec4.rgb / 1.5f);
		return vec4(wzSrgbToLinear(lightD * albedo), 1.f);
	}
	vec3 diffuseTerm = (visibility*diffuseLight*(diffuseFactor*diffuseFactor)).rgb * 0.8;
	vec3 ambientTerm = ambientLight.rgb * 0.2;
	vec4 light = vec4(diffuseTerm + ambientTerm, ambientLight.a) * tileBrightness;
	light.rgb = blendAddEffectLighting(light.rgb, lightmap_vec4.rgb / 1.5f); // additive color (from environmental point lights / effects)
	light.a = 1.f;

	return light * vec4(albedo, 1.f);
}

// MOD (Wunsch 16.11.): Terrain strahlender - etwas heller, kraeftigere Farben, leicht mehr Kontrast (im Anzeige-Farbraum)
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

void main()
{
#ifdef NEWGL
	vec4 fragColor = (tile == MODV_TILE) ? vec4(modvColor(posModelSpace), 1.0) : modGrade(main_medium());   // MOD: Orbit-Leere
#else
	vec4 fragColor = modGrade(main_medium());
#endif

	#ifdef NEWGL
	FragColor = fragColor;
	#else
	gl_FragColor = fragColor;
	#endif
}
