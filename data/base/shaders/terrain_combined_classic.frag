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
uniform sampler2D modMacroTex;   // MOD (11.12.): Makrokarte (Einstiegsloecher)

// MOD (01.12.): Pfuetzen-/Naessekarte (src/modwet.cpp)
uniform sampler2D modWetTex;


// sun light colors/intensity:


// fog

in vec2 uvLightmap;
in vec2 uvDecal;
in vec2 uvGround;
flat in int tile;
flat in uvec4 fgrounds;
flat in ivec4 fdiag;   // MOD (26.11.): Klassik - diagonale Nachbarkacheln (siehe modtApply)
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
#define MODC_TEXGRAD(tex, coord, dx, dy) textureGrad(tex, coord, dx, dy)
#else
#define MODC_TEXGRAD(tex, coord, dx, dy) texture2DArray(tex, coord, 0.0)
#endif
// MOD (17.11., "Die Betontexturen laufen nirgends weich aus"): Klassik-Grafik - weicher Betonrand und Wasserflaeche.
// Die Engine (src/modconcrete.cpp classicDecal) kodiert in der Kachelnummer: 1048576 * k + 4096 * Randmaske + eigene Kachel (4095 = keine).
// k = 1: reines Wasserfeld -> Wasserkachel 17 weltfest gezeichnet (darunter scheint der Wasserdurchgang leicht durch).
// k >= 2: Feld neben Beton -> der Beton (Kachel (k-2)/2, Feinraster (k-2)%2) laeuft von den markierten Raendern/Ecken aus weich und
// unregelmaessig (Rauschen) etwa 0,4 Feld weit auf dieses Feld aus. Nur ganzzahlige Grundrechenarten (keine Bit-Operatoren).
const int MODC_BASE = 1048576;
int modcLayer(int t)
{
	if (t < MODC_BASE) { return t; }
	int r = t - (t / 4096) * 4096;
	return (r == 4095) ? -1 : r;
}
float modcHash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float modcNoise(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(modcHash(i), modcHash(i + vec2(1.0, 0.0)), f.x), mix(modcHash(i + vec2(0.0, 1.0)), modcHash(i + vec2(1.0, 1.0)), f.x), f.y);
}
bool modcBit(int m, int b) { int q = m / b; return (q - (q / 2) * 2) == 1; }
#ifdef NEWGL
// ===== MOD (Wunsch 26.11.) Uebergaenge zwischen den Kacheln - (Nutzer 06.12. 22:08 "die verpixelten Transitions waren eine schlechte
// Idee ... nicht mehr der Pixellook") seit dem 06.12. weich ineinander laufend statt gepixelt =====
// Abstand (in Feldern) vom Punkt f (0..1 im Feld) zum Nachbarfeld k: 0 N, 1 O, 2 S, 3 W, 4 NO, 5 SO, 6 SW, 7 NW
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
#endif
vec4 modcSample(float layer, vec2 uv)
{
	// weltfeste UV (gekachelt), Ableitungen der ungebrochenen UV -> keine Mip-Naht an den Kachelgrenzen
	return MODC_TEXGRAD(decalTex, vec3(fract(uv), layer), dFdx(uv), dFdy(uv));
}
vec4 modcApply(vec4 decal, int t, vec3 P)
{
	if (t < MODC_BASE) { return decal; }
	int k = t / MODC_BASE;
	vec2 w = vec2(P.x, -P.z);
	if (k == 1)
	{
		vec4 wc = modcSample(17.0, w / 512.0);   // (06.12.) Wasser unter dem weichen Uebergang der Nachbarfelder (modtApply)
		return vec4(mix(wc.rgb, decal.rgb, decal.a), max(0.85, decal.a));
	}
	int hi = k - 2;
	int lay = hi / 2;
	int fine = hi - lay * 2;
	int m = (t - k * MODC_BASE) / 4096;
	float size = (fine == 1) ? 64.0 : 128.0;
	vec2 f = fract(w / size);
	float d = 9.0;
	if (modcBit(m, 1)) { d = min(d, f.y); }
	if (modcBit(m, 2)) { d = min(d, 1.0 - f.x); }
	if (modcBit(m, 4)) { d = min(d, 1.0 - f.y); }
	if (modcBit(m, 8)) { d = min(d, f.x); }
	if (modcBit(m, 16)) { d = min(d, length(vec2(1.0 - f.x, f.y))); }
	if (modcBit(m, 32)) { d = min(d, length(vec2(1.0 - f.x, 1.0 - f.y))); }
	if (modcBit(m, 64)) { d = min(d, length(vec2(f.x, 1.0 - f.y))); }
	if (modcBit(m, 128)) { d = min(d, length(vec2(f.x, f.y))); }
	d *= size;   // Weltmass
	float n = ((modcNoise(w / 37.0) - 0.5) * 34.0 + (modcNoise(w / 11.0) - 0.5) * 14.0) * smoothstep(0.0, 14.0, d);
	// (18.11. 02:44 "genauso wie bei der LZ ... maximal die Haelfte (einer Kachel), wenn ueberhaupt"): Beton unter Gebaeuden laeuft genau so
	// weit aus wie der Karten-Beton der LZ (etwa 0,4 Feld)
	float reach = 54.0;
	float a = 1.0 - smoothstep(0.0, reach, d + n * (reach / 54.0));
	if (a <= 0.001) { return decal; }
	vec4 c = modcSample(float(lay), w / 128.0);
	return vec4(mix(decal.rgb, c.rgb, a), max(decal.a, a));
}


#ifdef NEWGL
// Klassik: Kachel-Uebergaenge. Daten je Feld (terrain.cpp getTileDecalInfo), Kachelnummern 9 Bit (511 kein Uebergang, 510 reines Wasserfeld):
//   grounds = untere 8 Bit der Nachbarn N, O, S, W; groundWeights-Bytes = Lage (Bit 0/1 Ursprung u/v gespiegelt, Bit 2 Achsen getauscht),
//     Bit 3 schmaler Saum, Bit 4 = Bit 8 der Kachelnummer, Bit 7 immer
//   diag (Tangente) = NO, SO, SW, NW: x = NO + 512 SO, y = SW + 512 NW, z = deren Lage/Saum je 4 Bit,
//     w = 1 + 2 * eigene Lage + 16 * Ufer + 32 * Feinraster (Kachel-Viertelung: ein Feld zeigt ein Viertel der Kacheltextur)
// Je Bildpunkt gilt der naechste abweichende Nachbar; an der Kante mischen sich beide Seiten halb/halb, nach innen immer weniger (weich,
// beide Seiten treffen sich genau). Der Nachbar wird an der Kante gespiegelt gelesen (mit seiner Drehung), Ecken punktgespiegelt.
// Saum: andere Bodenart 0,6 Kachel, gleiche Bodenart / Strasse / Klippe / Wasser 0,3 Kachel (Feinraster: hoechstens ein Feld).
vec4 modtApply(vec4 decal, int ownKey, vec2 gx, vec2 gy, vec2 wuv, vec2 wgx, vec2 wgy)
{
	uvec4 nbs = fgrounds;
	ivec4 dg = fdiag;
	if (dg.w < 1) { return decal; }
	ivec4 code = ivec4(floor(fgroundWeights * 255.0 + 0.5));
	int lay[8];
	int cd[8];
	lay[0] = int(nbs.x) | ((code.x & 16) << 4); lay[1] = int(nbs.y) | ((code.y & 16) << 4);
	lay[2] = int(nbs.z) | ((code.z & 16) << 4); lay[3] = int(nbs.w) | ((code.w & 16) << 4);
	cd[0] = code.x & 15; cd[1] = code.y & 15; cd[2] = code.z & 15; cd[3] = code.w & 15;
	lay[4] = dg.x & 511; lay[5] = (dg.x >> 9) & 511; lay[6] = dg.y & 511; lay[7] = (dg.y >> 9) & 511;
	cd[4] = dg.z & 15; cd[5] = (dg.z >> 4) & 15; cd[6] = (dg.z >> 8) & 15; cd[7] = (dg.z >> 12) & 15;
	bool any = false;
	for (int k = 0; k < 8; k++) { any = any || lay[k] != 511; }
	if (!any) { return decal; }
	int own = (dg.w >> 1) & 7;
	bool fineGrid = (dg.w & 32) != 0;
	float S = fineGrid ? 2.0 : 1.0;                          // Felder je Kacheltextur
	// Lage in der Kacheltextur genau aus der Kachel-UV (die Weltlage ist an den Feldkanten nicht genau genug), dann im Feld
	vec2 ab0 = vec2((own & 1) != 0 ? 1.0 - uvDecal.x : uvDecal.x, (own & 2) != 0 ? 1.0 - uvDecal.y : uvDecal.y);
	vec2 ft = clamp((own & 4) != 0 ? ab0.yx : ab0, 0.0, 1.0);
	vec2 par = fineGrid ? min(floor(ft * 2.0), vec2(1.0)) : vec2(0.0);   // welches Viertel (Feinraster)
	vec2 f = ft * S - par;
	vec2 tc = uvLightmap * vec2(textureSize(lightmap_tex, 0)) - 0.5;   // Weltlage in Feldern (ein Lichtkarten-Texel ist ein Feld)
	ivec2 tileO = ivec2(floor(tc - f + 0.5));
	float wide = fineGrid ? 1.0 : 0.6, narrow = fineGrid ? 0.6 : 0.3;
	float best = 9.0;
	int k = -1;
	for (int q = 0; q < 8; q++)
	{
		if (lay[q] == 511) { continue; }
		float dn = modtDist(f, q) / (((cd[q] & 8) != 0) ? narrow : wide);
		if (dn < best) { best = dn; k = q; }
	}
	if (k < 0 || best >= 1.0) { return decal; }
	float wob = (modcNoise((vec2(tileO) + f) * 3.0 / S) - 0.5) * 0.22;   // Saum nicht ueberall gleich breit (weich)
	float p = clamp(0.5 * (1.0 - best - wob), 0.0, 0.5);   // an der Kante halb/halb, nach innen weniger - beide Seiten treffen sich genau
	if (p <= 0.0) { return decal; }
	int c = cd[k];
	int layer = lay[k];
	vec4 n;
	if (layer == 510)
	{
		n = textureGrad(decalTex, vec3(fract(wuv), 17.0), wgx, wgy);   // Wasser wie das reine Wasserfeld (modcApply)
		n.a = 1.0;
	}
	else
	{
		// Spiegelpunkt im Nachbarfeld (Kanten: an der Kante gespiegelt, Ecken: an der Ecke), dann sein Viertel und seine Drehung
		vec2 m = (k >= 4) ? vec2(1.0) - f : ((k == 0 || k == 2) ? vec2(f.x, 1.0 - f.y) : vec2(1.0 - f.x, f.y));
		const ivec2 DXY[8] = ivec2[8](ivec2(0, -1), ivec2(1, 0), ivec2(0, 1), ivec2(-1, 0), ivec2(1, -1), ivec2(1, 1), ivec2(-1, 1), ivec2(-1, -1));
		vec2 npar = fineGrid ? vec2((ivec2(par) + DXY[k] + ivec2(2)) & ivec2(1)) : vec2(0.0);
		vec2 mt = (npar + m) / S;
		vec2 ab = (c & 4) != 0 ? mt.yx : mt;
		vec2 uv = vec2((c & 1) != 0 ? 1.0 - ab.x : ab.x, (c & 2) != 0 ? 1.0 - ab.y : ab.y);
		float g = exp2(WZ_MIP_LOAD_BIAS);
		n = textureGrad(decalTex, vec3(uv, float(layer)), gx * g, gy * g);
	}
	float a = p * smoothstep(0.3, 0.7, n.a);   // durchsichtige Stellen des Nachbarn (Ufer, Krater, Gleise) nicht einmischen
	return vec4(mix(decal.rgb, n.rgb, a), max(decal.a, a));
}
// Ufer-Felder (Wasser-Art): ihre durchsichtigen Stellen bekommen dasselbe Wasser wie die reinen Wasserfelder (keine Kante zwischen beiden)
vec4 modtShore(vec4 decal, vec2 wuv, vec2 wgx, vec2 wgy)
{
	if ((fdiag.w & 16) == 0 || decal.a >= 0.999) { return decal; }
	vec4 wc = textureGrad(decalTex, vec3(fract(wuv), 17.0), wgx, wgy);
	return vec4(mix(wc.rgb, decal.rgb, decal.a), max(decal.a, 0.85));
}
#endif

#ifdef NEWGL
#include "modwet.glsl"
// ===== MOD (Wunsch 01.12. 14:22): Naesse, Pfuetzen und Spiegelungen bei Regen (Rechnung in modwet.glsl) =====
// col: fertig beleuchtete Bodenfarbe (Anzeige); P: Modellkoordinaten; uvL: Lichtkarten-UV; lightD: Licht (Anzeige);
// lm: Effektlicht der Lichtkarte (Scheinwerfer, Feuer, Muendungsfeuer); vis: Sonnen-Sichtbarkeit (Schatten);
// tb: Kachelhelligkeit (0 = unerkundet/schwarz) - Spiegelungen und Glanzlichter gibt es nur, wo man den Boden sieht
vec3 modwShade(vec3 col, vec3 P, vec2 uvL, vec3 lightD, vec3 lm, float vis, float tb)
{
	if (modwDry()) { return col; }
	vec4 wm = texture(modWetTex, uvL);
	float wetAmt, rim, deep;
	float puddle = modwPuddle(wm, P, wetAmt, rim, deep);
	if (wetAmt < 0.003 && puddle < 0.003) { return col; }
	vec3 V = normalize(cameraPos.xyz - P);
	vec3 N = (puddle > 0.02) ? modwWaterNormal(P) : vec3(0.0, 1.0, 0.0);
	// harte Flaechen (Strasse, Beton): ein glatter Wasserfilm - dunkler nur wenig, dafuer ein Spiegel
	float hardW = wm.a * wetAmt;
	// nasse Erde: dunkler und satter, am Pfuetzenrand vollgesogen noch dunkler; unter dem Wasser dunkel (die Spiegelung uebernimmt)
	vec3 base = col * mix(1.0, 0.62, wetAmt * (1.0 - 0.6 * wm.a)) * (1.0 - 0.22 * rim);
	float l = dot(base, vec3(0.299, 0.587, 0.114));
	base = mix(vec3(l), base, 1.0 + 0.2 * wetAmt);
	// (17:12) Wasser ist durchsichtig: aus der Draufsicht sieht man vor allem den nassen, dunklen Boden darunter (tiefer = dunkler,
	// ohne Blaustich - Wunsch 17:35); der Himmel spiegelt sich nur schwach (Fresnel), die Gegenstaende spiegelt die echte Spiegelung (SSR) darueber
	vec3 under = base * mix(0.62, 0.38, deep);
	base = mix(base, under, puddle);
	float NdV = clamp(dot(N, V), 0.0, 1.0);
	float fr = pow(1.0 - NdV, 5.0);
	float F = mix((0.02 + 0.25 * fr) * wetAmt + (0.03 + 0.45 * fr) * hardW, 0.22 + 0.60 * fr, puddle);
	vec3 R = reflect(-V, N);
	float lum = clamp(dot(lightD, vec3(0.3333)), 0.06, 1.0);
	vec3 sky = modwSkyReflection(R, P, modWetSky.rgb, modWet.z) * lum * tb;
	// am Ufer spiegelt sich die dunkle Umgebung (Boden, Grasrand, Kraterwand), zur Mitte hin der helle, wolkige Himmel
	sky = mix(sky, mix(sky, base * 0.55, 1.0 - smoothstep(0.0, 0.6, deep)), puddle);
	vec3 res = mix(base, sky, F);
	// Sonnenglanz: Pfuetze scharf und hell, nasse Erde breit und schwach
	vec3 Ls = normalize(sunPos.xyz);
	float NdH = max(dot(N, normalize(Ls + V)), 0.0);
	float sunUp = smoothstep(-0.02, 0.12, Ls.y);
	// nasse Erde glitzert in der Sonne - waehrend es regnet, ist die Sonne hinter den Wolken (kaum Funkeln), danach umso mehr;
	// der Wasserfilm auf Strasse/Beton glaenzt glatt und scharf
	float soil = wetAmt * (1.0 - puddle) * (1.0 - wm.a);
	float sunGlit = 1.0 - 0.85 * clamp(modWet.w, 0.0, 1.0);
	// Das Funkeln sieht man nur gegen das Licht - in WZ steht die Sonne aber immer im Ruecken der Kamera. Fuer das Glitzern gilt deshalb
	// ein gedachtes Gegenlicht: die Sonne vor der Kamera, so hoch, wie die Kamera schaut (dichtes Funkeln in der Bildmitte, zu den
	// Raendern weniger) - auch wenn die Kamera gedreht wird
	vec3 camF = vec3(ViewMatrix[0][2], ViewMatrix[1][2], ViewMatrix[2][2]);
	camF = (camF.y > 0.0) ? -camF : camF;   // Blickrichtung (nach unten)
	vec3 Lg = normalize(vec3(camF.x, max(-camF.y, 0.2), camF.z));
	float glitS = (soil > 0.01 && sunGlit > 0.05) ? modwGlitter(P, V, Lg, 0.5) : 0.0;
	res += diffuseLight.rgb * (vis * sunUp * tb) * (pow(NdH, 400.0) * 2.5 * (puddle + hardW * (1.0 - puddle))
		+ pow(NdH, 40.0) * 0.22 * wetAmt * (1.0 - puddle) + glitS * 1.8 * soil * sunGlit);
	// Scheinwerfer, Feuer und andere Lichter: die Lichtkarte kennt nur ihre Helligkeit je Feld - die Richtung zur Lichtquelle zeigt ihr
	// Anstieg (zwei Nachbar-Texel). Damit blitzt das Licht auf dem Wasser genau dort auf, wo es gespiegelt zum Betrachter faellt
	// (mit den Regenringen funkelt es), statt die ganze Pfuetze gleichmaessig aufzuhellen; nasse Erde glaenzt breiter und schwaecher.
	float lmL = dot(lm, vec3(0.3333));
	if (lmL > 0.01)
	{
		vec2 ts = 1.0 / vec2(textureSize(lightmap_tex, 0));
		float gx = dot(texture(lightmap_tex, uvL + vec2(ts.x, 0.0)).rgb, vec3(0.3333)) - lmL;
		float gy = dot(texture(lightmap_tex, uvL + vec2(0.0, ts.y)).rgb, vec3(0.3333)) - lmL;
		vec2 toLight = vec2(gx, -gy);   // Lichtkarte: u laeuft mit x, v gegen z
		float gl = length(toLight);
		// je heller, desto naeher die Lampe, desto steiler faellt ihr Licht ein - so erfuellt nur ein schmales Band die Spiegelbedingung
		// (ein Lichtstreifen zum Betrachter hin) statt der ganzen Pfuetze
		float elev = mix(0.22, 0.97, clamp(lmL * 1.6, 0.0, 1.0));
		vec3 Lp = (gl > 0.002) ? normalize(vec3(toLight / gl * sqrt(1.0 - elev * elev), elev)) : vec3(0.0, 1.0, 0.0);
		float NdHp = max(dot(N, normalize(Lp + V)), 0.0);
		// Scheinwerfer im Regen: nasse Erde funkelt im Lichtkegel, Strasse/Beton spiegeln den Lichtfleck
		float glitL = (soil > 0.01) ? modwGlitter(P, V, Lp, 0.5) : 0.0;
		res += lm * tb * (puddle * (pow(NdHp, 160.0) * 3.0 + 0.05) + wetAmt * (1.0 - puddle) * (pow(NdHp, 18.0) * 0.5 + 0.03)
			+ hardW * (1.0 - puddle) * (pow(NdHp, 120.0) * 2.4 + 0.04) + glitL * 2.2 * soil);
	}
	return res;
}

#endif

vec3 blendAddEffectLighting(vec3 a, vec3 b) {
	return min(a + b, vec3(1.0));
}

vec4 main_classic() {
	int modcBaseTile = modcLayer(tile);
#ifdef NEWGL
	vec2 modtGx = dFdx(uvDecal), modtGy = dFdy(uvDecal);
	vec2 modtW = vec2(posModelSpace.x, -posModelSpace.z) / 512.0;   // Wasser weltfest (wie modcApply)
	vec2 modtWx = dFdx(modtW), modtWy = dFdy(modtW);
#endif
	vec4 decal = modcBaseTile >= 0 ? texture2DArray(decalTex, vec3(uvDecal, float(modcBaseTile)), WZ_MIP_LOAD_BIAS) : vec4(0.f);
#ifdef NEWGL
	// MOD (26.11.): Kachel-Uebergaenge (seit 06.12. weich); reines Wasserfeld (k = 1) zaehlt als Kachel 510 und zeigt zuerst nichts (Wasser folgt)
	bool modtWaterOnly = tile >= MODC_BASE && tile < 2 * MODC_BASE;
	if (modtWaterOnly) { decal = vec4(0.0); }
	vec4 modOwnDecal = decal;
	if (modcBaseTile >= 0) { decal = modtApply(decal, modtWaterOnly ? 510 : modcBaseTile, modtGx, modtGy, modtW, modtWx, modtWy); }
	decal = modtShore(decal, modtW, modtWx, modtWy);
#else
	vec4 modOwnDecal = decal;
#endif
	decal = modcApply(decal, tile, posModelSpace);   // MOD (17.11.): Betonrand (weich) / Wasserflaeche

	vec3 L = normalize(groundLightDir);
	vec3 N = vec3(0.f,0.f,1.f);
	// MOD (Wunsch 01.12. 17:22 "das Reliefartige wie beim MF-Untergrundboden bei jeder Bodentextur, ausserdem immer eine Normalmap"):
	// Normalenkarte der Kachel - nur fuer Bildpunkte der eigenen Kachel (Uebergangs- und Betonpunkte der Nachbarn bleiben eben)
	float modGloss = 0.0;   // (Wunsch 17:45) Glanzkarte der Kachel: wie stark der Bildpunkt glaenzt
	if (modcBaseTile >= 0 && decal == modOwnDecal)
	{
		modGloss = texture2DArray(decalSpecular, vec3(uvDecal, float(modcBaseTile)), WZ_MIP_LOAD_BIAS).r;
		vec3 modN = texture2DArray(decalNormal, vec3(uvDecal, float(modcBaseTile)), WZ_MIP_LOAD_BIAS).xyz;
		if (modN != vec3(0.0))
		{
			modN = normalize(modN * 2.0 - 1.0);
			// Drehung der Kachel (Kachel- -> Bodenraum); die Tangenten der Klassik-Kacheln sind nicht normiert - Spalten normieren
			mat2 modM = decal2groundMat2;
			float modL0 = length(modM[0]), modL1 = length(modM[1]);
			modM[0] = (modL0 > 0.0001) ? modM[0] / modL0 : vec2(1.0, 0.0);
			modM[1] = (modL1 > 0.0001) ? modM[1] / modL1 : vec2(0.0, 1.0);
			N = normalize(vec3(modN.xy * modM, modN.z));
		}
	}
	float diffuseFactor = lambertTerm(N, L); // diffuse lighting
	float visibility = getShadowVisibility(posModelSpace, posViewSpace, diffuseFactor, 0.001f);
	// (Wunsch 17:45 "Specular-Map-Reflexion wie in Warcraft 3"): kraeftiger Glanz auf den Kuppen (Wunsch 18:08: so stark lassen) - glaenzende Stellen mit engerer, hellerer Keule
	// (Wunsch 18:12 "nach dem Regen werden die Wirkungen der Glanzkarten einfach staerker - so bekommt man den Nass-Look"): nass
	// glaenzt jede Stelle kraeftiger und schaerfer (Wasserfilm), auch Erde und etwas das Gras; trocken bleibt es genau wie eingestellt
	float modWetK = 0.0;
#ifdef NEWGL
	if (!modwDry()) { modWetK = modWet.x * texture(modWetTex, uvLightmap).g; }
#endif
	float modGlossW = mix(modGloss, max(modGloss, 0.3) + 0.2, modWetK);
	float modSpec = (modGlossW > 0.004) ? modGlossW * pow(max(dot(N, normalize(groundHalfVec)), 0.0), 10.0 + 50.0 * modGlossW + 40.0 * modWetK) * 1.4 * (1.0 + 1.2 * modWetK) * step(0.0, L.z) : 0.0;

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
	if (linearLighting != 0)
	{
		// The tier's lighting was tuned for display values, so it is evaluated in display space
		vec3 lightD = (visibility * wzLinearToSrgb(diffuseLight.rgb) * diffuseFactor * 0.75 + wzLinearToSrgb(ambientLight.rgb) * 0.25) * tileBrightness;
		lightD = blendAddEffectLighting(lightD, lightmap_vec4.rgb / 1.5f);
		// MOD (01.12. 19:32): Glanz nur, wo der Boden zu sehen ist - vorher funkelte er weiss im unerkundeten (schwarzen) Gelaende
		vec3 litD = lightD * wzLinearToSrgb(decal.rgb) + (wzLinearToSrgb(specularLight.rgb) * visibility + lightmap_vec4.rgb * 0.5) * modSpec * tileBrightness;   // MOD (17:45): Glanz
#ifdef NEWGL
		litD = modwShade(litD, posModelSpace, uvLightmap, lightD, lightmap_vec4.rgb, visibility, tileBrightness);   // MOD (01.12.): Naesse/Pfuetzen
#endif
		return vec4(wzSrgbToLinear(litD), decal.a);
	}
	vec3 diffuseTerm = (visibility*diffuseLight*diffuseFactor).rgb * 0.75;
	vec3 ambientTerm = ambientLight.rgb * 0.25;
	vec4 light = vec4(diffuseTerm + ambientTerm, ambientLight.a) * tileBrightness;
	light.rgb = blendAddEffectLighting(light.rgb, lightmap_vec4.rgb / 1.5f); // additive color (from environmental point lights / effects)
	light.a = 1.f;

	vec4 lit = light * decal;
	lit.rgb += (specularLight.rgb * visibility + lightmap_vec4.rgb * 0.5) * modSpec * tileBrightness;   // MOD (17:45): Glanzlicht der Steine (Sonne, Lichter); nur auf sichtbarem Boden
#ifdef NEWGL
	lit.rgb = modwShade(lit.rgb, posModelSpace, uvLightmap, light.rgb, lightmap_vec4.rgb, visibility, tileBrightness);   // MOD (01.12.): Naesse/Pfuetzen
#endif
	return lit;
}

// MOD (Wunsch 16.11.): Terrain strahlender - etwas heller, kraeftigere Farben, leicht mehr Kontrast (im Anzeige-Farbraum)
// (Nutzer 10.12. 22:26 "genau wieder zurueckstellen"): die Entsaettigung vom 06.12. (0,85) ist exakt zurueckgenommen
vec3 modGradeDisplay(vec3 c)
{
	c *= 1.06;   // Klassik (16.11. 19:07): nur ein kleines bisschen strahlender - nicht uebertreiben
	float l = dot(c, vec3(0.299, 0.587, 0.114));
	c = mix(vec3(l), c, 1.10);
	c = clamp(c, 0.0, 1.0);   // MOD (05.12.): erst begrenzen - die Kontrastkurve faltet Werte ueber 1,5 zurueck (ueberstrahltes Rot wurde tuerkis)
	c = mix(c, c * c * (3.0 - 2.0 * c), 0.06);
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
	if (tile == MODV_TILE + 1 || tile == 2047) { discard; }   // MOD (01.12. 23:46): Weltraum-Leere und Gitter-Steg - nichts zeichnen (Himmelskugel / Steg-Modell)
	vec4 fragColor = (tile == MODV_TILE) ? vec4(modvColor(posModelSpace), 1.0) : modGrade(main_classic());   // MOD: Orbit-Leere
#else
	vec4 fragColor = modGrade(main_classic());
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

	#ifdef NEWGL
	FragColor = fragColor;
	#else
	gl_FragColor = fragColor;
	#endif
}
