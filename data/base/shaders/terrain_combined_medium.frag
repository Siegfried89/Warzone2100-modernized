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
	return color * modtW[i];   // MOD (06.12.): weich nach den Ecken-Gewichten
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
	// MOD (Nutzer 11.12. 18:01 "mach mal diese schwarze Flaeche da weg die die Erde abschneidet. Brauchen wir die im Hochorbit
	// ueberhaupt?"): nein - Weltraum-Leere und Gitter-Steg zeichnen nichts (wie schon im klassischen Gelaende-Shader); vorher malten sie
	// hier schwarz (Lichtkarte 0) und verdeckten Sterne und Planeten unter dem Horizont
	if (tile == MODV_TILE + 1 || tile == 2047) { discard; }
	vec4 fragColor = (tile == MODV_TILE) ? vec4(modvColor(posModelSpace), 1.0) : modGrade(main_medium());   // MOD: Orbit-Leere
#else
	vec4 fragColor = modGrade(main_medium());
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
