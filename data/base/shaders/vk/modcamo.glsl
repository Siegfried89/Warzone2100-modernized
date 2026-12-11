// MOD: Tarnmuster als Spielerfarben.
// (18.11. 19:20) Spielerfarbe 16 "Wuestentarn" = digitales Muster wie die Hosen der NP-Soldaten.
// (Nutzer 05.12. 11:39 "Die Spielerfarben ab jetzt ausschliesslich die Camo-Varianten ... total unrealistische Farben wie Magenta weg ...
// Woodland, Tiger stripes"; 11:41 Daenisches Punktmuster M/84): JEDE Spielerfarbe 0..16 ist ein Tarnmuster (Tabelle: gen_camo.py).
// Die Engine meldet es mit Teamfarbe-Alpha 1/255, die Nummer des Musters steht im Rotanteil (iIMDShape::getTeamColourForModel).
// Das Muster haengt am Modell (Punkt vor der Modell-Matrix): es faehrt mit, flimmert nicht und hat auf allen Fahrzeugen und Gebaeuden
// dieselbe Groesse. Arten: 0 digital, 1 Flecken (Woodland), 2 Tigerstreifen, 3 Flecktarn, 4 Splitter, 5 Schokoladenflecken, 6 Punkte,
// 7 Waben (Chamaeleon-Schuppen). (06.12.) Spielerfarben 33..36 = Alien-Muster (Tabelle 17..20).
// ERZEUGT von gen_camo.py - nicht von Hand aendern.

float modCamoHash(vec3 q)
{
	return fract(sin(dot(q, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
}

float modCamoNoise(vec3 p)
{
	vec3 i = floor(p);
	vec3 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float x0 = mix(modCamoHash(i), modCamoHash(i + vec3(1.0, 0.0, 0.0)), f.x);
	float x1 = mix(modCamoHash(i + vec3(0.0, 1.0, 0.0)), modCamoHash(i + vec3(1.0, 1.0, 0.0)), f.x);
	float x2 = mix(modCamoHash(i + vec3(0.0, 0.0, 1.0)), modCamoHash(i + vec3(1.0, 0.0, 1.0)), f.x);
	float x3 = mix(modCamoHash(i + vec3(0.0, 1.0, 1.0)), modCamoHash(i + vec3(1.0, 1.0, 1.0)), f.x);
	return mix(mix(x0, x1, f.y), mix(x2, x3, f.y), f.z);
}

bool modCamoActive(vec4 teamColour)
{
	return teamColour.a < 0.02;
}

// (Wunsch 05.12. 16:02 "warum sind die Scav- und anderen Gebaeude so dunkel ... ich brauche sie hell und farbig wie normal"): Gebaeude melden
// ihr Tarnmuster mit Alpha 2/255 (Einheiten 1/255) - dort wird das Muster nur als Farbton bei gleicher Helligkeit aufgelegt
bool modCamoStructure(vec4 teamColour)
{
	return teamColour.a > 0.006 && teamColour.a < 0.02;
}

// Palette (4 Toene), Musterart und Massstab je Spielerfarbe
void modCamoScheme(float s, out vec3 c0, out vec3 c1, out vec3 c2, out vec3 c3, out float style, out float scale)
{
	if (s > 32.5) { s -= 16.0; }   // (06.12.) Alien-Muster: Spielerfarben 33.. = Tabelle 17..
	if (s < 0.5)   // 0 Woodland
	{
		c0 = vec3(0.361, 0.420, 0.251); c1 = vec3(0.400, 0.302, 0.200); c2 = vec3(0.118, 0.118, 0.102); c3 = vec3(0.600, 0.561, 0.400); style = 1.0; scale = 1.00;
	}
	else if (s < 1.5)   // 1 Desert tiger
	{
		c0 = vec3(0.741, 0.639, 0.459); c1 = vec3(0.522, 0.380, 0.239); c2 = vec3(0.302, 0.220, 0.149); c3 = vec3(0.851, 0.780, 0.620); style = 2.0; scale = 1.00;
	}
	else if (s < 2.5)   // 2 Urban
	{
		c0 = vec3(0.659, 0.659, 0.659); c1 = vec3(0.471, 0.471, 0.478); c2 = vec3(0.282, 0.282, 0.290); c3 = vec3(0.122, 0.122, 0.129); style = 0.0; scale = 1.00;
	}
	else if (s < 3.5)   // 3 Night
	{
		c0 = vec3(0.200, 0.200, 0.212); c1 = vec3(0.078, 0.078, 0.090); c2 = vec3(0.302, 0.310, 0.271); c3 = vec3(0.380, 0.380, 0.400); style = 1.0; scale = 1.10;
	}
	else if (s < 4.5)   // 4 Rust
	{
		c0 = vec3(0.549, 0.302, 0.180); c1 = vec3(0.302, 0.180, 0.122); c2 = vec3(0.141, 0.110, 0.090); c3 = vec3(0.702, 0.451, 0.251); style = 1.0; scale = 1.30;
	}
	else if (s < 5.5)   // 5 Navy
	{
		c0 = vec3(0.200, 0.259, 0.380); c1 = vec3(0.349, 0.400, 0.502); c2 = vec3(0.102, 0.122, 0.180); c3 = vec3(0.502, 0.522, 0.561); style = 0.0; scale = 1.00;
	}
	else if (s < 6.5)   // 6 Flecktarn
	{
		c0 = vec3(0.522, 0.580, 0.329); c1 = vec3(0.329, 0.431, 0.220); c2 = vec3(0.420, 0.302, 0.200); c3 = vec3(0.141, 0.149, 0.110); style = 3.0; scale = 1.40;
	}
	else if (s < 7.5)   // 7 Splinter
	{
		c0 = vec3(0.549, 0.561, 0.451); c1 = vec3(0.451, 0.329, 0.231); c2 = vec3(0.302, 0.380, 0.239); c3 = vec3(0.200, 0.239, 0.161); style = 4.0; scale = 1.00;
	}
	else if (s < 8.5)   // 8 Chocolate chip
	{
		c0 = vec3(0.800, 0.722, 0.561); c1 = vec3(0.549, 0.420, 0.278); c2 = vec3(0.349, 0.251, 0.169); c3 = vec3(0.110, 0.102, 0.094); style = 5.0; scale = 1.20;
	}
	else if (s < 9.5)   // 9 Tiger stripes
	{
		c0 = vec3(0.380, 0.439, 0.259); c1 = vec3(0.502, 0.502, 0.322); c2 = vec3(0.271, 0.200, 0.141); c3 = vec3(0.102, 0.102, 0.078); style = 2.0; scale = 1.00;
	}
	else if (s < 10.5)   // 10 Snow
	{
		c0 = vec3(0.902, 0.910, 0.922); c1 = vec3(0.741, 0.761, 0.780); c2 = vec3(0.549, 0.569, 0.600); c3 = vec3(0.302, 0.310, 0.329); style = 0.0; scale = 1.00;
	}
	else if (s < 11.5)   // 11 Sky grey
	{
		c0 = vec3(0.620, 0.678, 0.741); c1 = vec3(0.478, 0.522, 0.561); c2 = vec3(0.780, 0.812, 0.839); c3 = vec3(0.322, 0.361, 0.420); style = 4.0; scale = 1.10;
	}
	else if (s < 12.5)   // 12 Digital woodland
	{
		c0 = vec3(0.361, 0.400, 0.259); c1 = vec3(0.420, 0.341, 0.239); c2 = vec3(0.580, 0.541, 0.400); c3 = vec3(0.129, 0.129, 0.110); style = 0.0; scale = 0.90;
	}
	else if (s < 13.5)   // 13 Danish dots
	{
		c0 = vec3(0.549, 0.620, 0.302); c1 = vec3(0.361, 0.451, 0.200); c2 = vec3(0.200, 0.278, 0.141); c3 = vec3(0.078, 0.090, 0.071); style = 6.0; scale = 1.30;
	}
	else if (s < 14.5)   // 14 Multi-terrain
	{
		c0 = vec3(0.620, 0.569, 0.431); c1 = vec3(0.420, 0.439, 0.302); c2 = vec3(0.451, 0.341, 0.239); c3 = vec3(0.780, 0.741, 0.620); style = 1.0; scale = 0.80;
	}
	else if (s < 15.5)   // 15 Autumn
	{
		c0 = vec3(0.451, 0.329, 0.220); c1 = vec3(0.278, 0.200, 0.141); c2 = vec3(0.620, 0.541, 0.380); c3 = vec3(0.122, 0.110, 0.090); style = 1.0; scale = 1.00;
	}
	else if (s < 16.5)   // 16 Desert camo
	{
		c0 = vec3(0.804, 0.733, 0.584); c1 = vec3(0.671, 0.584, 0.443); c2 = vec3(0.502, 0.416, 0.302); c3 = vec3(0.882, 0.839, 0.722); style = 0.0; scale = 1.00;
	}
	else if (s < 17.5)   // 17 Alien splinter
	{
		c0 = vec3(0.094, 0.102, 0.110); c1 = vec3(0.000, 0.839, 0.910); c2 = vec3(0.251, 0.267, 0.282); c3 = vec3(0.502, 0.525, 0.541); style = 1.0; scale = 0.85;
	}
	else if (s < 18.5)   // 18 Teal camo
	{
		c0 = vec3(0.071, 0.588, 0.580); c1 = vec3(0.039, 0.047, 0.051); c2 = vec3(0.047, 0.329, 0.353); c3 = vec3(0.376, 0.769, 0.745); style = 1.0; scale = 1.15;
	}
	else if (s < 19.5)   // 19 Alien hex
	{
		c0 = vec3(0.102, 0.125, 0.133); c1 = vec3(0.243, 0.769, 0.729); c2 = vec3(0.071, 0.322, 0.329); c3 = vec3(0.024, 0.027, 0.031); style = 7.0; scale = 1.00;
	}
	else if (s < 20.5)   // 20 Teal digital
	{
		c0 = vec3(0.000, 0.518, 0.518); c1 = vec3(0.910, 0.933, 0.925); c2 = vec3(0.031, 0.039, 0.039); c3 = vec3(0.000, 0.337, 0.345); style = 0.0; scale = 1.00;
	}
	else   // 21 Tiger stripes white
	{
		c0 = vec3(0.886, 0.894, 0.886); c1 = vec3(0.769, 0.776, 0.776); c2 = vec3(0.071, 0.071, 0.078); c3 = vec3(0.235, 0.243, 0.251); style = 2.0; scale = 1.00;
	}
}

// Ton 0..3 des Musters am Punkt p (Modell-Einheiten)
float modCamoIndex(vec3 p, float style, float scale)
{
	float idx = 0.0;
	// gedreht: Flecken nicht am Gitter des Modells ausgerichtet (sonst wirken sie auf ebenen Flaechen kastig)
	vec3 rp = vec3(dot(vec3(0.732, -0.358, 0.580), p), dot(vec3(0.620, 0.702, -0.349), p), dot(vec3(-0.282, 0.616, 0.736), p));
	if (style < 0.5)
	{
		// digital: Tarn-Pixel 1,8 Einheiten, grosse Flecken mit ausgefransten Raendern, einzelne helle Pixel
		vec3 q = floor(p / (1.8 * scale));
		float big = modCamoNoise(q / 4.5 + 17.0);
		float mid = modCamoNoise(q / 1.9 + 3.0);
		float px = modCamoHash(q);
		float v = 0.60 * big + 0.30 * mid + 0.10 * px;
		if (v > 0.595) { idx = 2.0; }
		else if (v > 0.50) { idx = 1.0; }
		else if (px > 0.93) { idx = 3.0; }
	}
	else if (style < 1.5 || (style > 4.5 && style < 5.5))
	{
		// Flecken (Woodland): weiche, unregelmaessige Flaechen; Schokoladenflecken: dazu kleine schwarze und helle Tupfer
		vec3 r = rp / (9.0 * scale);
		r += 0.45 * vec3(modCamoNoise(r * 1.7 + 40.0), modCamoNoise(r * 1.7 + 50.0), modCamoNoise(r * 1.7 + 60.0));   // ausgefranste Raender
		float n1 = 0.70 * modCamoNoise(r + 5.3) + 0.30 * modCamoNoise(r * 2.3 + 1.7);
		float n2 = 0.70 * modCamoNoise(r * 1.3 + 11.1) + 0.30 * modCamoNoise(r * 2.9 + 7.7);
		if (n1 > 0.57) { idx = 1.0; }
		if (n2 > 0.63) { idx = 2.0; }
		if (n1 < 0.34 && n2 < 0.46) { idx = 3.0; }
		if (style > 4.5)
		{
			idx = (n1 > 0.55) ? 1.0 : 0.0;
			if (n2 > 0.66) { idx = 2.0; }
			float h = modCamoHash(floor(rp / (1.3 * scale)));
			float cl = modCamoNoise(rp / (5.0 * scale) + 31.0);
			if (h > 0.90 && cl > 0.55) { idx = 3.0; }
			else if (h < 0.06 && cl > 0.5) { idx = 0.0; }
		}
	}
	else if (style < 2.5)
	{
		// Tigerstreifen: waagerecht gestreckte, verbogene Streifen mit dunklem Kern auf leicht wolkigem Grund
		vec3 r = vec3(p.x / (14.0 * scale), p.y / (2.4 * scale), p.z / (14.0 * scale));
		float warp = modCamoNoise(vec3(r.x, r.y * 0.25, r.z) + 3.1) * 2.4;
		float stripe = modCamoNoise(vec3(r.x * 0.9 + 4.0, r.y + warp, r.z * 0.9 - 2.0));
		float big = modCamoNoise(p / (12.0 * scale) + 21.0);
		if (big > 0.60) { idx = 1.0; }
		if (stripe > 0.60) { idx = 2.0; }
		if (stripe > 0.73) { idx = 3.0; }
	}
	else if (style < 3.5)
	{
		// Flecktarn: gehaeufte kleine runde Flecken in drei Toenen
		float m = modCamoNoise(rp / (7.0 * scale) + 8.0);
		float a = modCamoNoise(rp / (2.0 * scale) + 2.0);
		float b = modCamoNoise(rp / (2.0 * scale) + 31.0);
		float c = modCamoNoise(rp / (1.6 * scale) + 57.0);
		if (a > 0.62 && m > 0.40) { idx = 1.0; }
		if (b > 0.66 && m < 0.62) { idx = 2.0; }
		if (c > 0.74 && m > 0.52) { idx = 3.0; }
	}
	else if (style < 4.5)
	{
		// Splitter: schraeg geschnittene, kantige Felder, dazu feine senkrechte Regenstriche
		float ca = 0.819, sa = 0.574;
		vec3 sp = vec3(ca * p.x - sa * p.z, p.y, sa * p.x + ca * p.z);
		vec3 g = floor(vec3((sp.x + 0.45 * sp.y) / (6.0 * scale), sp.y / (4.5 * scale), (sp.z - 0.30 * sp.x) / (6.0 * scale)));
		float v = 0.65 * modCamoNoise(g * 0.6 + 1.0) + 0.35 * modCamoHash(g);
		if (v > 0.60) { idx = 1.0; }
		else if (v < 0.32) { idx = 2.0; }
		float rain = fract(p.x / (1.1 * scale) + 0.31 * floor(p.z / (1.1 * scale)));
		if (rain < 0.10 && modCamoNoise(vec3(p.x, p.y * 0.4, p.z) / (3.0 * scale) + 9.0) > 0.62) { idx = 3.0; }
	}
	else if (style > 6.5)
	{
		// Waben (Chamaeleon, Nutzer 06.12. 17:06): Sechseck-Schuppen mit schwarzen Fugen, Zellen gruppenweise in Aqua/Dunkeltuerkis
		vec2 h = vec2(rp.x + 0.35 * rp.y, rp.z - 0.25 * rp.y) / (2.4 * scale);
		vec2 hr = vec2(1.0, 1.7320508);
		vec2 ha = mod(h, hr) - 0.5 * hr;
		vec2 hb = mod(h - 0.5 * hr, hr) - 0.5 * hr;
		vec2 g = dot(ha, ha) < dot(hb, hb) ? ha : hb;
		vec2 cell = h - g;
		float d = max(abs(g.x), dot(abs(g), vec2(0.5, 0.8660254)));
		float n = 0.65 * modCamoNoise(vec3(cell * 0.32, 3.7)) + 0.35 * modCamoHash(vec3(floor(cell * 4.0 + 0.5), 1.3));
		float m = modCamoNoise(rp / (10.0 * scale) + 13.0);
		if (n > 0.66 - 0.18 * m) { idx = 1.0; }
		else if (n > 0.46) { idx = 2.0; }
		if (d > 0.43) { idx = 3.0; }
	}
	else
	{
		// Punkte (daenisches M/84): dichte kleine Punkte in Dunkelgruen und Schwarz auf hellem Gruen, leicht gehaeuft
		float m = modCamoNoise(rp / (6.0 * scale) + 4.0);
		float a = modCamoNoise(rp / (1.7 * scale) + 1.3);
		float b = modCamoNoise(rp / (1.7 * scale) + 23.7);
		float c = modCamoNoise(rp / (1.3 * scale) + 51.1);
		if (a > 0.60 - 0.10 * m) { idx = 1.0; }
		if (b > 0.68 - 0.08 * m) { idx = 2.0; }
		if (c > 0.76 && m > 0.35) { idx = 3.0; }
	}
	return idx;
}

// Teamfarbe auf die Textur legen (base: Licht x Textur in Anzeige-Farben). Feste Teamfarbe: Grain Merge wie im Grundspiel. Tarnmuster
// (05.12. "Kanonentuerme zu dunkel"): Musterfarbe, schattiert mit der Helligkeit der Textur (mittleres Grau = Musterfarbe) - mit Grain Merge
// machten die dunklen Tarntoene (alle unter 50 % Grau) die Teamfarben-Flaechen fast schwarz
// Gebaeude (structure): Musterfarbe geteilt durch die mittlere Helligkeit des Musters (tc.a) - die Textur behaelt ihre Helligkeit und
// Farbe, das Muster faerbt sie nur ein (helle/dunkle Flecken um 1 herum)
vec4 modCamoBlend(vec4 base, vec4 tc, float mask, bool camo, bool structure)
{
	if (!camo)
	{
		return base + (tc - 0.5) * mask;
	}
	if (structure)
	{
		vec3 rel = tc.rgb / max(tc.a, 0.05);
		return vec4(mix(base.rgb, base.rgb * mix(vec3(1.0), rel, 0.8), mask), base.a);
	}
	float lum = dot(base.rgb, vec3(0.299, 0.587, 0.114));
	vec3 lit = tc.rgb * clamp(lum * 2.2, 0.25, 1.6);
	return vec4(mix(base.rgb, lit, mask), base.a);
}

// p = Punkt im Modell (Modell-Einheiten), teamColour = gemeldete Teamfarbe (Rotanteil = Nummer des Musters)
vec4 modCamoColour(vec3 p, vec4 teamColour)
{
	vec3 c0; vec3 c1; vec3 c2; vec3 c3; float style; float scale;
	modCamoScheme(floor(teamColour.r * 255.0 + 0.5), c0, c1, c2, c3, style, scale);
	float idx = modCamoIndex(p, style, scale);
	vec3 c = c0;
	if (idx > 2.5) { c = c3; }
	else if (idx > 1.5) { c = c2; }
	else if (idx > 0.5) { c = c1; }
	// Alpha = mittlere Helligkeit der vier Mustertoene (fuer Gebaeude, siehe modCamoBlend)
	vec3 W = vec3(0.299, 0.587, 0.114);
	return vec4(c, 0.25 * (dot(c0, W) + dot(c1, W) + dot(c2, W) + dot(c3, W)));
}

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
