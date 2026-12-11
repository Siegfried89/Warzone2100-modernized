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
// MOD (10.12.) Hoehlen-Decke (Teamfarben-Alpha 8/255): fast kein Grund-/Sonnenlicht - hell nur dort, wo Punktlichter sie treffen
bool modCaveActive(vec4 teamColour)
{
	return teamColour.a >= 0.0295 && teamColour.a < 0.0335;
}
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

// MOD (11.12., Nutzer 10.12. 22:26 "Die Fabrik soll wie bei supreme commander mit laserstrahlen das Fahrzeug direkt vor der Fabrik bauen
// ... Dabei schimmert es mit diesen Netzgittern wie im supreme commander Stil", Bilder ref/1112_0357/fabrik_supcom_*.png): Einheit im Bau -
// Teamfarben-Alpha 9/255. Rot*256+Gruen = Bauhoehe in der Welt (x16), Blau = Staerke des Netzes. Ueber der Bauhoehe nur das leuchtende
// weiss-blaue Netz (Rest verworfen), an der Baugrenze eine helle Kante, darunter das fertige Modell mit schwach schimmerndem Netz.
bool modBuildActive(vec4 teamColour)
{
	return teamColour.a >= 0.0335 && teamColour.a < 0.0375;
}
vec4 modBuildShade(vec4 lit, vec3 P, vec3 Nw, vec4 tc, float cyc)
{
	float cut = (floor(tc.r * 255.0 + 0.5) * 256.0 + floor(tc.g * 255.0 + 0.5)) / 16.0;
	float k = tc.b;
	vec3 f = abs(fract(P / 5.0) - 0.5);                 // 0.5 auf den Netzebenen (alle 5 Einheiten)
	vec3 w = 1.0 - abs(Nw);                             // Ebenen fast parallel zur Flaeche ergeben keine Linie
	float lx = smoothstep(0.40, 0.47, f.x) * step(0.25, w.x);
	float ly = smoothstep(0.40, 0.47, f.y) * step(0.25, w.y);
	float lz = smoothstep(0.40, 0.47, f.z) * step(0.25, w.z);
	float grid = max(max(lx, ly), lz);
	float shimmer = 0.7 + 0.3 * sin(cyc * 6.2831853 * 4.0 + (P.x - P.z) * 0.07 + P.y * 0.15);
	vec3 holo = vec3(0.55, 0.82, 1.0);
	float d = P.y - cut;
	if (d > 0.0)
	{
		// (11.12.) noch nicht gebaut: durchscheinende blaue Huelle mit hellen Netzlinien (auch aus der Ferne als Hologramm zu erkennen)
		float fade = 1.0 - smoothstep(0.0, 60.0, d) * 0.5;
		float a = (0.22 + 0.78 * grid) * fade * max(k, 0.35);
		return vec4(holo * (0.9 + 0.9 * shimmer) * (0.6 + 1.2 * grid), a);
	}
	float front = 1.0 - smoothstep(0.0, 2.5, -d);
	return vec4(lit.rgb + holo * (grid * 0.22 * shimmer * k + front * 1.8), 1.0);
}

// MOD (Nutzer 11.12. 03:54 "ein Schimmern fliegt quer und schraeg ueber das ganze Modell. Wie ein gruener Strahl/Linie, wie wenn das
// Schiff/Fahrzeug gescannt wuerde. Wie in Star Trek ... An den Raendern der Scanlinie schimmert es extrem kurz nach"): Scan-Linie, eigener
// additiver Durchgang. Teamfarbe = Kennung 10/255; r*256+g = Lage der Linie entlang der schraegen Achse (/16 - 512), b = Staerke.
bool modScanActive(vec4 teamColour)
{
	return teamColour.a >= 0.0375 && teamColour.a < 0.0415;
}
float modScanHash(vec3 p)
{
	return fract(sin(dot(floor(p), vec3(12.9898, 78.233, 37.719))) * 43758.5453);
}
// liefert den Faktor der Scanfarbe (0 = nichts zeichnen)
float modScanShade(vec3 P, vec4 tc, float cyc)
{
	float at = (floor(tc.r * 255.0 + 0.5) * 256.0 + floor(tc.g * 255.0 + 0.5)) / 16.0 - 512.0;
	float s = dot(P, normalize(vec3(0.42, 1.0, 0.30)));      // schraeg quer ueber das Modell
	float d = s - at;                                        // > 0: Linie noch nicht da, < 0: schon ueberstrichen
	float line = exp(-d * d / 1.6);                          // scharfer heller Kern
	float halo = exp(-d * d / 26.0) * 0.35;                  // weicher Saum
	// Nachschimmern: hinter der Linie flackern feine Zellen kurz auf und verloeschen schnell
	float behind = clamp(-d / 14.0, 0.0, 1.0);
	float cell = modScanHash(P * 0.55 + vec3(floor(cyc * 40.0)));
	float trail = (d < 0.0) ? step(0.72, cell) * (1.0 - behind) * (1.0 - behind) * 0.9 : 0.0;
	return (line * 2.2 + halo + trail) * tc.b;
}
