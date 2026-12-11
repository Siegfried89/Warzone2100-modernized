# gen_camo.py: Tarnmuster-Spielerfarben (Nutzer 05.12. 11:39/11:41) -> data/base/shaders/modcamo.glsl (+ vk) und C++-Tabelle
# Art: 0 digital, 1 Flecken (Woodland), 2 Tigerstreifen, 3 Flecktarn, 4 Splitter, 5 Schokoladenflecken, 6 Punkte (M/84)
import sys, os
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
ROT = [[0.732, -0.358, 0.58], [0.62, 0.702, -0.349], [-0.282, 0.616, 0.736]]   # Drehung: Muster nicht am Modellgitter ausgerichtet
S = [
    # Name, Art, Massstab, Grundton, Ton 2, Ton 3, Ton 4
    ("Woodland",         1, 1.00, (92, 107, 64),  (102, 77, 51),  (30, 30, 26),   (153, 143, 102)),
    ("Desert tiger",     2, 1.00, (189, 163, 117), (133, 97, 61),  (77, 56, 38),   (217, 199, 158)),
    ("Urban",            0, 1.00, (168, 168, 168), (120, 120, 122), (72, 72, 74),   (31, 31, 33)),
    ("Night",            1, 1.10, (51, 51, 54),   (20, 20, 23),   (77, 79, 69),   (97, 97, 102)),
    ("Rust",             1, 1.30, (140, 77, 46),  (77, 46, 31),   (36, 28, 23),   (179, 115, 64)),
    ("Navy",             0, 1.00, (51, 66, 97),   (89, 102, 128), (26, 31, 46),   (128, 133, 143)),
    ("Flecktarn",        3, 1.40, (133, 148, 84), (84, 110, 56),  (107, 77, 51),  (36, 38, 28)),
    ("Splinter",         4, 1.00, (140, 143, 115), (115, 84, 59), (77, 97, 61),   (51, 61, 41)),
    ("Chocolate chip",   5, 1.20, (204, 184, 143), (140, 107, 71), (89, 64, 43),  (28, 26, 24)),
    ("Tiger stripes",    2, 1.00, (97, 112, 66),  (128, 128, 82), (69, 51, 36),   (26, 26, 20)),
    ("Snow",             0, 1.00, (230, 232, 235), (189, 194, 199), (140, 145, 153), (77, 79, 84)),
    ("Sky grey",         4, 1.10, (158, 173, 189), (122, 133, 143), (199, 207, 214), (82, 92, 107)),
    ("Digital woodland", 0, 0.90, (92, 102, 66),  (107, 87, 61),  (148, 138, 102), (33, 33, 28)),
    ("Danish dots",      6, 1.30, (140, 158, 77), (92, 115, 51),  (51, 71, 36),   (20, 23, 18)),
    ("Multi-terrain",    1, 0.80, (158, 145, 110), (107, 112, 77), (115, 87, 61), (199, 189, 158)),
    ("Autumn",           1, 1.00, (115, 84, 56),  (71, 51, 36),   (158, 138, 97), (31, 28, 23)),
    ("Desert camo",      0, 1.00, (205, 187, 149), (171, 149, 113), (128, 106, 77), (225, 214, 184)),
    # (Nutzer 06.12. 17:06 "solche Alien-Camo-Patterns als Farben hinzufuegen - passt perfekt fuer das Kollektiv"): Tuerkis/Schwarz.
    # Tabelle 17..20 = Spielerfarben 33..36 (18..32 sind die klassischen WZ-Farben, 17 = keine Spielerfarbe)
    ("Alien splinter",   1, 0.85, (24, 26, 28),   (0, 214, 232),  (64, 68, 72),   (128, 134, 138)),
    ("Teal camo",        1, 1.15, (18, 150, 148), (10, 12, 13),   (12, 84, 90),   (96, 196, 190)),
    ("Alien hex",        7, 1.00, (26, 32, 34),   (62, 196, 186), (18, 82, 84),   (6, 7, 8)),
    ("Teal digital",     0, 1.00, (0, 132, 132),  (232, 238, 236), (8, 10, 10),   (0, 86, 88)),
    # (Nutzer 11.12. 03:54 "Neue Camo pattern Tiger stripes weiss schwarz"): Spielerfarbe 37
    ("Tiger stripes white", 2, 1.00, (226, 228, 226), (196, 198, 198), (18, 18, 20), (60, 62, 64)),
]
ALIEN_FIRST = 33   # Spielerfarbe der ersten Tabellenzeile nach "Desert camo" (Tabelle 17)
WEIGHT = {0: (0.52, 0.26, 0.20, 0.02), 1: (0.45, 0.25, 0.12, 0.18), 2: (0.55, 0.20, 0.17, 0.08), 3: (0.60, 0.18, 0.14, 0.08),
          4: (0.50, 0.25, 0.20, 0.05), 5: (0.62, 0.22, 0.12, 0.04), 6: (0.55, 0.22, 0.15, 0.08), 7: (0.50, 0.20, 0.18, 0.12)}

def f(c): return "vec3(%.3f, %.3f, %.3f)" % tuple(x / 255.0 for x in c)

glsl = []
glsl.append('''// MOD: Tarnmuster als Spielerfarben.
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
	if (s > 32.5) { s -= %d.0; }   // (06.12.) Alien-Muster: Spielerfarben 33.. = Tabelle 17..''' % (ALIEN_FIRST - 17))
for i, (n, st, sc, a, b, c, d) in enumerate(S):
    kw = "if" if i == 0 else "else if"
    cond = "(s < %.1f)" % (i + 0.5) if i < len(S) - 1 else None
    if cond:
        glsl.append("\t%s %s   // %d %s" % (kw, cond, i, n))
    else:
        glsl.append("\telse   // %d %s" % (i, n))
    glsl.append("\t{")
    glsl.append("\t\tc0 = %s; c1 = %s; c2 = %s; c3 = %s; style = %.1f; scale = %.2f;" % (f(a), f(b), f(c), f(d), st, sc))
    glsl.append("\t}")
glsl.append('''}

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
''')
out = "\n".join(glsl) + "\n" + open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "glass.glsl")).read()   # (06.12.) Kristall/Klarglas
for path in ("data/base/shaders/modcamo.glsl", "data/base/shaders/vk/modcamo.glsl"):
    open(os.path.join(ROOT, path), "w").write(out)

CPU = """// Ton 0..3 des Musters am Punkt (x, y, z) - dasselbe Verfahren wie modCamoIndex im Shader (fuer die Farbfelder im Menue)
inline float hash3(float x, float y, float z) { const float v = std::sin(x * 12.9898f + y * 78.233f + z * 37.719f) * 43758.5453f; return v - std::floor(v); }
inline float noise3(float x, float y, float z)
{
	const float ix = std::floor(x), iy = std::floor(y), iz = std::floor(z);
	float fx = x - ix, fy = y - iy, fz = z - iz;
	fx = fx * fx * (3.f - 2.f * fx); fy = fy * fy * (3.f - 2.f * fy); fz = fz * fz * (3.f - 2.f * fz);
	auto H = [&](float a, float b, float c) { return hash3(ix + a, iy + b, iz + c); };
	auto L = [](float a, float b, float t) { return a + (b - a) * t; };
	const float x0 = L(H(0, 0, 0), H(1, 0, 0), fx), x1 = L(H(0, 1, 0), H(1, 1, 0), fx), x2 = L(H(0, 0, 1), H(1, 0, 1), fx), x3 = L(H(0, 1, 1), H(1, 1, 1), fx);
	return L(L(x0, x1, fy), L(x2, x3, fy), fz);
}
inline int sampleIndex(int scheme, float x, float y, float z = 0.f)   // (x, y, z: Punkt im Modell)
{
	if (scheme < 0 || scheme >= NUM_SCHEMES) { return 0; }
	const int style = SCHEMES[scheme].style;
	const float sc = SCHEMES[scheme].scale;
	int idx = 0;
	const float ox = x, oy = y, oz = z;
	if (style == 1 || style == 3 || style == 5 || style == 6 || style == 7)
	{
		x = 0.732f * ox - 0.358f * oy + 0.58f * oz; y = 0.62f * ox + 0.702f * oy - 0.349f * oz; z = -0.282f * ox + 0.616f * oy + 0.736f * oz;
	}
	if (style == 0)
	{
		const float c = 1.8f * sc, qx = std::floor(x / c), qy = std::floor(y / c), qz = std::floor(z / c);
		const float big = noise3(qx / 4.5f + 17.f, qy / 4.5f + 17.f, qz / 4.5f + 17.f), mid = noise3(qx / 1.9f + 3.f, qy / 1.9f + 3.f, qz / 1.9f + 3.f), px = hash3(qx, qy, qz);
		const float v = 0.60f * big + 0.30f * mid + 0.10f * px;
		idx = v > 0.595f ? 2 : (v > 0.50f ? 1 : (px > 0.93f ? 3 : 0));
	}
	else if (style == 1 || style == 5)
	{
		float rx = x / (9.f * sc), ry = y / (9.f * sc), rz = z / (9.f * sc);
		const float wx = noise3(rx * 1.7f + 40.f, ry * 1.7f + 40.f, rz * 1.7f + 40.f), wy = noise3(rx * 1.7f + 50.f, ry * 1.7f + 50.f, rz * 1.7f + 50.f), wz = noise3(rx * 1.7f + 60.f, ry * 1.7f + 60.f, rz * 1.7f + 60.f);
		rx += 0.45f * wx; ry += 0.45f * wy; rz += 0.45f * wz;
		const float n1 = 0.70f * noise3(rx + 5.3f, ry + 5.3f, rz + 5.3f) + 0.30f * noise3(rx * 2.3f + 1.7f, ry * 2.3f + 1.7f, rz * 2.3f + 1.7f);
		const float n2 = 0.70f * noise3(rx * 1.3f + 11.1f, ry * 1.3f + 11.1f, rz * 1.3f + 11.1f) + 0.30f * noise3(rx * 2.9f + 7.7f, ry * 2.9f + 7.7f, rz * 2.9f + 7.7f);
		if (n1 > 0.57f) { idx = 1; }
		if (n2 > 0.63f) { idx = 2; }
		if (n1 < 0.34f && n2 < 0.46f) { idx = 3; }
		if (style == 5)
		{
			idx = n1 > 0.55f ? 1 : 0;
			if (n2 > 0.66f) { idx = 2; }
			const float c = 1.3f * sc, h = hash3(std::floor(x / c), std::floor(y / c), std::floor(z / c));
			const float cl = noise3(x / (5.f * sc) + 31.f, y / (5.f * sc) + 31.f, z / (5.f * sc) + 31.f);
			if (h > 0.90f && cl > 0.55f) { idx = 3; } else if (h < 0.06f && cl > 0.5f) { idx = 0; }
		}
	}
	else if (style == 2)
	{
		const float rx = x / (14.f * sc), ry = y / (2.4f * sc), rz = z / (14.f * sc);
		const float warp = noise3(rx + 3.1f, ry * 0.25f + 3.1f, rz + 3.1f) * 2.4f;
		const float stripe = noise3(rx * 0.9f + 4.f, ry + warp, rz * 0.9f - 2.f);
		const float big = noise3(x / (12.f * sc) + 21.f, y / (12.f * sc) + 21.f, z / (12.f * sc) + 21.f);
		if (big > 0.60f) { idx = 1; }
		if (stripe > 0.60f) { idx = 2; }
		if (stripe > 0.73f) { idx = 3; }
	}
	else if (style == 3)
	{
		const float m = noise3(x / (7.f * sc) + 8.f, y / (7.f * sc) + 8.f, z / (7.f * sc) + 8.f);
		const float a = noise3(x / (2.f * sc) + 2.f, y / (2.f * sc) + 2.f, z / (2.f * sc) + 2.f);
		const float b = noise3(x / (2.f * sc) + 31.f, y / (2.f * sc) + 31.f, z / (2.f * sc) + 31.f);
		const float c = noise3(x / (1.6f * sc) + 57.f, y / (1.6f * sc) + 57.f, z / (1.6f * sc) + 57.f);
		if (a > 0.62f && m > 0.40f) { idx = 1; }
		if (b > 0.66f && m < 0.62f) { idx = 2; }
		if (c > 0.74f && m > 0.52f) { idx = 3; }
	}
	else if (style == 4)
	{
		const float ca = 0.819f, sa = 0.574f, px = ca * x - sa * z, py = y, pz = sa * x + ca * z;
		const float gx = std::floor((px + 0.45f * py) / (6.f * sc)), gy = std::floor(py / (4.5f * sc)), gz = std::floor((pz - 0.30f * px) / (6.f * sc));
		const float v = 0.65f * noise3(gx * 0.6f + 1.f, gy * 0.6f + 1.f, gz * 0.6f + 1.f) + 0.35f * hash3(gx, gy, gz);
		idx = v > 0.60f ? 1 : (v < 0.32f ? 2 : 0);
		float rain = x / (1.1f * sc) + 0.31f * std::floor(z / (1.1f * sc)); rain -= std::floor(rain);
		if (rain < 0.10f && noise3(x / (3.f * sc) + 9.f, y * 0.4f / (3.f * sc) + 9.f, z / (3.f * sc) + 9.f) > 0.62f) { idx = 3; }
	}
	else if (style == 7)
	{
		auto md = [](float a, float b) { return a - b * std::floor(a / b); };
		const float hx = (x + 0.35f * y) / (2.4f * sc), hy = (z - 0.25f * y) / (2.4f * sc);
		const float ax = md(hx, 1.f) - 0.5f, ay = md(hy, 1.7320508f) - 0.8660254f;
		const float bx = md(hx - 0.5f, 1.f) - 0.5f, by = md(hy - 0.8660254f, 1.7320508f) - 0.8660254f;
		const bool useA = ax * ax + ay * ay < bx * bx + by * by;
		const float gx = useA ? ax : bx, gy = useA ? ay : by;
		const float cx = hx - gx, cy = hy - gy;
		const float d = std::max(std::fabs(gx), 0.5f * std::fabs(gx) + 0.8660254f * std::fabs(gy));
		const float n = 0.65f * noise3(cx * 0.32f, cy * 0.32f, 3.7f) + 0.35f * hash3(std::floor(cx * 4.f + 0.5f), std::floor(cy * 4.f + 0.5f), 1.3f);
		const float m = noise3(x / (10.f * sc) + 13.f, y / (10.f * sc) + 13.f, z / (10.f * sc) + 13.f);
		if (n > 0.66f - 0.18f * m) { idx = 1; } else if (n > 0.46f) { idx = 2; }
		if (d > 0.43f) { idx = 3; }
	}
	else
	{
		const float m = noise3(x / (6.f * sc) + 4.f, y / (6.f * sc) + 4.f, z / (6.f * sc) + 4.f);
		const float a = noise3(x / (1.7f * sc) + 1.3f, y / (1.7f * sc) + 1.3f, z / (1.7f * sc) + 1.3f);
		const float b = noise3(x / (1.7f * sc) + 23.7f, y / (1.7f * sc) + 23.7f, z / (1.7f * sc) + 23.7f);
		const float c = noise3(x / (1.3f * sc) + 51.1f, y / (1.3f * sc) + 51.1f, z / (1.3f * sc) + 51.1f);
		if (a > 0.60f - 0.10f * m) { idx = 1; }
		if (b > 0.68f - 0.08f * m) { idx = 2; }
		if (c > 0.76f && m > 0.35f) { idx = 3; }
	}
	return idx;
}"""

# C++-Tabelle
cpp = ["// ERZEUGT von gen_camo.py (Tarnmuster-Spielerfarben) - nicht von Hand aendern", "#pragma once", "#include <cmath>", "#include <cstdint>", "",
       "namespace modcamo", "{", "struct Scheme { const char *name; int style; float scale; uint8_t pal[4][3]; uint8_t mid[3]; };",
       "constexpr int NUM_SCHEMES = %d;" % len(S), "const Scheme SCHEMES[NUM_SCHEMES] = {"]
for n, st, sc, a, b, c, d in S:
    w = WEIGHT[st]
    mid = tuple(int(round(w[0] * a[k] + w[1] * b[k] + w[2] * c[k] + w[3] * d[k])) for k in range(3))
    cpp.append('\t{ "%s", %d, %.2ff, { { %d, %d, %d }, { %d, %d, %d }, { %d, %d, %d }, { %d, %d, %d } }, { %d, %d, %d } },' % ((n, st, sc) + a + b + c + d + mid))
cpp += ["};", "",
        "/// Tabellenzeile zu einer Spielerfarbe (0..16 Tarnmuster, %d.. Alien-Muster); -1 = kein Tarnmuster" % ALIEN_FIRST,
        "inline int schemeOf(int colour) { return (colour >= 0 && colour < 17) ? colour : ((colour >= %d && colour < %d) ? colour - %d : -1); }" % (ALIEN_FIRST, ALIEN_FIRST + len(S) - 17, ALIEN_FIRST - 17),
        "", CPU, "}"]
open(os.path.join(ROOT, "lib/ivis_opengl/modcamotable.h"), "w").write("\n".join(cpp) + "\n")
print("ok", len(S))
