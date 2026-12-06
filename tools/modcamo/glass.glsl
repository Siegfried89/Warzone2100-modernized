// MOD (Nutzer 06.12. 15:58 "kristalliner, durchsichtiger Glas-Effekt fuer die Hull Forge"): Kristall - Teamfarben-Alpha 6/255 meldet
// "Kristall", die Farbe ist der Farbton. Facetten: das Modell ist in kleine Zellen geteilt, jede mit eigener leicht verkippter Normale
// (funkelt beim Drehen/Kamerabewegen wie geschliffenes Glas); Kanten deckender (Fresnel), Mitte durchsichtig; scharfe weisse Glanzpunkte,
// innerer Lichtweg im Farbton. Ergebnis im Anzeige-Farbraum, Alpha = Deckkraft.
bool modCrystalActive(vec4 teamColour)
{
	return teamColour.a > 0.021 && teamColour.a < 0.0255;
}
vec3 modCrystalHash(vec3 c)
{
	return fract(sin(vec3(dot(c, vec3(127.1, 311.7, 74.7)), dot(c, vec3(269.5, 183.3, 246.1)), dot(c, vec3(113.5, 271.9, 124.6)))) * 43758.5453) - 0.5;
}
vec4 modCrystalShade(vec3 N, vec3 L, vec3 V, vec3 p, vec3 tint, float baseAlpha)
{
	// grosse, ruhige Facetten (eine Zellebene) + helle Schliffkanten an den Zellgrenzen
	vec3 q = p * 0.055;
	vec3 Nf = normalize(N + modCrystalHash(floor(q)) * 0.7);
	vec3 f = fract(q);
	vec3 d = min(f, 1.0 - f);
	vec3 w = 1.0 - abs(normalize(N));                  // Ebenen fast parallel zur Flaeche ignorieren
	float e = min(min(mix(1.0, d.x, step(0.35, w.x)), mix(1.0, d.y, step(0.35, w.y))), mix(1.0, d.z, step(0.35, w.z)));
	float edge = 1.0 - smoothstep(0.015, 0.06, e);
	float NdV = clamp(abs(dot(Nf, V)), 0.0, 1.0);
	float fres = pow(1.0 - NdV, 2.4);
	float NdL = clamp(dot(Nf, L), 0.0, 1.0);
	float spark = pow(max(dot(Nf, normalize(L + V)), 0.0), 120.0) * 2.6;
	float through = pow(max(dot(-V, L), 0.0), 6.0) * 0.5;               // Gegenlicht scheint hindurch
	float inner = pow(max(dot(reflect(-V, Nf), L), 0.0), 8.0) * 0.45;   // innerer Lichtweg
	vec3 t = clamp(tint, 0.0, 1.0);
	vec3 c = t * (0.3 + 0.35 * NdL + 0.5 * fres + inner + through) + vec3(spark) + vec3(0.85, 0.95, 1.0) * (fres * 0.15 + edge * (0.35 + 0.5 * NdL));
	float a = clamp(baseAlpha * 0.6 + 0.5 * fres + spark * 0.3 + edge * 0.45, 0.1, 1.0);
	return vec4(c, a);
}
// (06.12.) Klarglas (Teamfarben-Alpha 7/255): das beleuchtete Teil bleibt sichtbar, halb durchsichtig; Glanzkanten (Fresnel) und
// Glanzpunkte im Farbton. lit = fertige Farbe im Anzeige-Farbraum.
bool modClearGlassActive(vec4 teamColour)
{
	return teamColour.a >= 0.0255 && teamColour.a < 0.0295;
}
vec4 modClearGlassShade(vec3 N, vec3 L, vec3 V, vec3 lit, vec3 tint, float baseAlpha)
{
	vec3 n = normalize(N);
	float NdV = clamp(abs(dot(n, V)), 0.0, 1.0);
	float fres = pow(1.0 - NdV, 3.0);
	float spec = pow(max(dot(n, normalize(L + V)), 0.0), 90.0) * 1.8;
	vec3 t = clamp(tint, 0.0, 1.0);
	vec3 c = lit * mix(vec3(1.0), vec3(0.55) + 0.45 * t, 0.35) + (t * 0.6 + vec3(0.4)) * fres * 0.5 + vec3(spec);
	float a = clamp(baseAlpha * 0.85 + 0.4 * fres + spec * 0.3, 0.1, 1.0);
	return vec4(c, a);
}

