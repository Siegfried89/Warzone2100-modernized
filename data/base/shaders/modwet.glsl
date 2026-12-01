// MOD (Wunsch 01.12. 14:22): Naesse, Pfuetzen und Spiegelungen bei Regen - gemeinsame Rechnung fuer den Klassik-Gelaende-Shader und den
// Tiefen-/Normalen-Vordurchgang (dort markieren die Pfuetzen die Flaechen fuer die echten Spiegelungen, SSR).
// Erwartet vor dem Einbinden: vec4 modWet (x Naesse, y Pfuetzen, z Zeit in s, w Regenstaerke; src/modwet.cpp) und sampler2D modWetTex
// (ein Texel je Feld, Lage wie die Lichtkarte: r Tiefe der Senke - Mulde, Krater, Grabensohle -, g wie nass der Boden wird (0 Wasser),
// b Graben, a harte glatte Flaeche: Strasse, Beton). Alles billig: trockener Boden kostet einen Vergleich, die Ringe nur dort, wo Pfuetzen sind.

float modwHash(vec2 p) { return fract(sin(dot(p, vec2(41.3, 289.1))) * 43758.5453); }
float modwNoise(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(modwHash(i), modwHash(i + vec2(1.0, 0.0)), f.x), mix(modwHash(i + vec2(0.0, 1.0)), modwHash(i + vec2(1.0, 1.0)), f.x), f.y);
}
// Regenringe: je Zelle ein Tropfen, dessen Ring sich ausbreitet und vergeht (zwei versetzte Raster); liefert die Neigung des Wassers
vec2 modwRipples(vec2 p, float t, float rain)
{
	vec2 g = vec2(0.0);
	for (int k = 0; k < 2; k++)
	{
		vec2 q = (k == 0) ? p : p * 1.37 + vec2(0.5, 0.31);
		vec2 cell = floor(q);
		float cyc = t * 0.85 + modwHash(cell + 7.7 * float(k));
		float life = fract(cyc);
		float gen = floor(cyc);
		if (modwHash(cell + gen * 3.17) > 0.25 + 0.6 * clamp(rain, 0.0, 1.0)) { continue; }
		vec2 c = cell + 0.25 + 0.5 * vec2(modwHash(cell + gen + 1.3), modwHash(cell - gen + 5.9));
		vec2 d = q - c;
		float r = length(d);
		float x = (r - life * 0.42) * 30.0;
		float env = (1.0 - life) * (1.0 - life) * exp(-x * x * 0.18);
		g += (d / max(r, 0.001)) * cos(x) * env * 1.4;
	}
	return g;
}
bool modwDry()
{
	return modWet.x + modWet.y < 0.003;
}
// Pfuetzen-Anteil (0..1) am Punkt P (Modellkoordinaten, y oben); wetAmt = wie nass der Boden dort ist (0..1);
// rim = vollgesogener, dunkler Rand um die Pfuetze (0..1); deep = wie tief die Stelle in der Pfuetze liegt (Mitte 1, Ufer 0)
float modwPuddle(vec4 wm, vec3 P, out float wetAmt, out float rim, out float deep)
{
	wetAmt = modWet.x * wm.g;
	vec2 w = P.xz;
	// nur auf ebenem Grund (Dreiecksnormale): in Kratern unten, nicht an den Waenden
	vec3 gn = normalize(cross(dFdx(P), dFdy(P)));
	float flatG = smoothstep(0.90, 0.985, abs(gn.y));
	float h = wm.r + (modwNoise(w / 170.0) - 0.5) * 0.45 + (modwNoise(w / 47.0 + 13.1) - 0.5) * 0.2;
	float edge = 1.04 - modWet.y * 0.84;
	// scharfes Ufer (ein bis zwei Bildpunkte weich, unabhaengig vom Zoom)
	float hw = max(fwidth(h), 0.002);
	float fill = wm.g * smoothstep(0.0, 0.08, modWet.y);
	float puddle = smoothstep(edge - hw, edge + hw, h) * flatG * fill;
	rim = smoothstep(edge - 0.16, edge, h) * fill * (1.0 - puddle);
	deep = smoothstep(edge, edge + 0.22, h);
	if (wm.b > 0.5)
	{
		// Schuetzengraben: hat eine Entwaesserung - auf der Sohle nur flache Flecken, er laeuft nie voll
		float keep = smoothstep(0.60, 0.68, modwNoise(w / 55.0 + 3.7));
		puddle *= 0.85 * keep;
		rim *= keep;
		deep *= 0.4;
	}
	return puddle;
}
// Himmel in der Pfuetze: grauer Regenhimmel (nur die Helligkeit der Nebelfarbe - sonst wirken Pfuetzen wie blaue Farbe), zum Horizont hin
// heller, mit ziehenden Wolken (zwei Rauschwerte auf der Himmelsebene in Spiegelrichtung R)
vec3 modwSkyReflection(vec3 R, vec3 P, vec3 skyCol, float t)
{
	float up = clamp(R.y, 0.0, 1.0);
	vec2 s = R.xz / (up + 0.15) + P.xz / 700.0;   // Wolkenbild wandert mit dem Ort (sonst ist eine Pfuetze gleichmaessig gefaerbt)
	float c = modwNoise(s * 1.6 + vec2(t * 0.03, t * 0.011)) * 0.65 + modwNoise(s * 4.1 - vec2(t * 0.02, 0.0)) * 0.35;
	float g = dot(skyCol, vec3(0.299, 0.587, 0.114));
	// Regenhimmel ist viel heller als der Boden (sonst saehe man aus der Draufsicht keine Spiegelung)
	// (Wunsch 17:35 "das Blau bei den Pfuetzen ganz raus, besser grau transparent"): reines Grau
	vec3 col = vec3(g) * (2.0 + 1.2 * (1.0 - up));
	return col * mix(0.6, 1.4, c);
}
// (Wunsch 01.12. 16:20 "richtiges Glitzern, wie nasse Erde eben"; 17:12/17:16 "das sieht nicht wie Glitzern aus, sondern einfach wie
// weisse Pixel"): ein Funkeln ist kein harter Bildpunkt, sondern ein weicher Lichtpunkt mit feinem Strahlenkreuz, der aufleuchtet und
// wieder vergeht. Der Wasserfilm besteht aus vielen leicht geneigten Flaechen (Zellen); eine Zelle leuchtet nur, wenn sie das Licht L
// fast genau zum Betrachter spiegelt - deshalb funkelt es nur in der Zone, in der sich die Lichtquelle im Boden spiegelt, und das
// Funkeln wandert mit Kamera und Licht. Die Zellen sind etwa 7 Bildpunkte gross (zwei weltfeste Stufen, beim Zoomen weich
// ineinander), damit jeder Lichtpunkt gross genug fuer einen weichen Rand und das Kreuz ist.
float modwSpark(vec2 w, float s, vec3 V, vec3 L, float density, float t)
{
	vec2 q = w / s;
	vec2 c = floor(q);
	if (modwHash(c + 41.9) > density) { return 0.0; }
	// Neigungen meist klein, wenige stark (Produkt zweier Zufallszahlen): dichtes Funkeln in der Spiegelzone der Lichtquelle,
	// vereinzeltes daneben
	float k = 1.5 * modwHash(c + 23.7);
	vec3 n = normalize(vec3((modwHash(c) - 0.5) * k, 1.0, (modwHash(c + 17.3) - 0.5) * k));
	float a = pow(max(dot(n, normalize(L + V)), 0.0), 300.0);
	if (a < 0.002) { return 0.0; }
	vec2 d = (q - (c + 0.25 + 0.5 * vec2(modwHash(c + 3.1), modwHash(c + 7.7)))) * s;   // Abstand zur Mitte (Weltmass)
	float r = s * 0.2;
	float blob = exp(-dot(d, d) / (r * r));
	vec2 ad = abs(d) / r;
	float rays = exp(-ad.x * 3.0 - ad.y * 0.45) + exp(-ad.y * 3.0 - ad.x * 0.45);
	float tw = 0.6 + 0.4 * sin(t * (1.5 + 2.5 * modwHash(c + 9.3)) + 6.2832 * modwHash(c + 5.5));
	return a * tw * (blob + 0.3 * rays);
}
float modwGlitter(vec3 P, vec3 V, vec3 L, float density)
{
	vec2 w = P.xz;
	float px = max(length(dFdx(w)), length(dFdy(w)));   // Welteinheiten je Bildpunkt
	float lv = log2(max(px * 7.0, 1.0));
	float l0 = floor(lv);
	float s0 = exp2(l0);
	return mix(modwSpark(w, s0, V, L, density, modWet.z), modwSpark(w + 0.37 * s0, s0 * 2.0, V, L, density, modWet.z), lv - l0);
}
// Wasseroberflaeche (Modellraum, y oben): eben, bei Regen mit Ringen
vec3 modwWaterNormal(vec3 P)
{
	float rain = modWet.w;
	if (rain <= 0.02) { return vec3(0.0, 1.0, 0.0); }
	vec2 g = modwRipples(P.xz / 22.0, modWet.z, rain) * min(rain, 1.0);
	return normalize(vec3(-g.x * 0.35, 1.0, -g.y * 0.35));
}
