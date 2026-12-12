// MOD (Nutzer 11.12. 19:02 "Die das weltraumebenen umgebende Weltraum Skybox(sphäre) muss eine deutlich vielfach schärfere Textur
// bekommen. AAA+ Qualität. Außerdem wieder mehr Nebulae, schönere ... Wenn man in die Sonne schaut wird es deutlich heller und mit den
// typischen sun glare effekten."): Sternenhimmel des Hochorbits je Bildpunkt gerechnet statt aus einer Textur - jeder Stern ist so scharf
// wie die Bildschirmaufloesung (Groesse nach dem Winkel je Bildpunkt), dazu Milchstrassen-Band, farbige Nebel mit Fasern und dunklen
// Staubbahnen, Sonnenblendung (heller Kern, Strahlen, waagrechter Linsenstreifen, Aufhellung beim Blick in die Sonne).
// Braucht modCloudNoise3 / modCloudHash3 aus mod_clouds.glsl (vorher eingebunden).

const vec3 MOD_SPACE_SUN = vec3(-0.9448, 0.2080, 0.2530);   // wie kSpaceLight (piefunc.cpp), normiert

float modSpaceFbm(vec3 p, int oct)
{
	float s = 0.0, a = 0.5;
	for (int i = 0; i < 6; ++i)
	{
		if (i >= oct) { break; }
		s += a * modCloudNoise3(p);
		p = p * 2.03 + vec3(17.1, 9.7, 3.3);
		a *= 0.5;
	}
	return s;
}

// eine Sternlage: Wuerfelseiten-Gitter (n Zellen je Seite), je Zelle hoechstens ein Stern
vec3 modSpaceStarLayer(vec3 d, float n, float prob, float seed, float pxAng, float t, float bright)
{
	vec3 a = abs(d);
	vec2 uv;
	float face;
	if (a.x >= a.y && a.x >= a.z) { uv = d.yz / a.x; face = d.x > 0.0 ? 0.0 : 1.0; }
	else if (a.y >= a.z) { uv = d.xz / a.y; face = d.y > 0.0 ? 2.0 : 3.0; }
	else { uv = d.xy / a.z; face = d.z > 0.0 ? 4.0 : 5.0; }
	vec2 g = (uv * 0.5 + 0.5) * n;
	vec2 cell = floor(g);
	vec2 f = g - cell;
	float h0 = modCloudHash3(vec3(cell, face * 37.0 + seed));
	if (h0 > prob) { return vec3(0.0); }
	float h1 = modCloudHash3(vec3(cell + 11.3, face * 37.0 + seed + 5.0));
	float h2 = modCloudHash3(vec3(cell + 29.7, face * 37.0 + seed + 9.0));
	float h3 = modCloudHash3(vec3(cell + 47.1, face * 37.0 + seed + 13.0));
	vec2 pos = 0.22 + 0.56 * vec2(h1, h2);
	float cellAng = 2.0 / n;                          // Winkel einer Zelle (nahe der Seitenmitte)
	float dist = length(f - pos) * cellAng;
	float mag = pow(h3, 8.0);                          // wenige helle, viele schwache Sterne
	float size = pxAng * (0.55 + 1.2 * mag);           // nie kleiner als ein halber Bildpunkt: scharf, ohne Flimmern
	float tw = 1.0 + 0.18 * mag * sin(t * (2.0 + 5.0 * h1) + h2 * 40.0);   // helle Sterne funkeln leicht
	// zum Zellrand weich auf null (der Schein darf nicht an der Zellkante abreissen - sonst eckige Flecken)
	vec2 e = min(f, 1.0 - f);
	float win = smoothstep(0.0, 0.18, min(e.x, e.y));
	float core = exp(-(dist * dist) / (size * size)) * (0.06 + 2.8 * mag) * tw * bright * win;
	// Farbe nach Temperatur: rot-orange .. gelbweiss .. blauweiss
	vec3 col = h2 < 0.25 ? vec3(1.0, 0.72, 0.52) : (h2 < 0.6 ? vec3(1.0, 0.95, 0.86) : vec3(0.74, 0.84, 1.0));
	// Lichthof der hellsten Sterne
	float hs = pxAng * 2.6;
	float halo = mag > 0.3 ? exp(-(dist * dist) / (hs * hs)) * mag * 0.22 * bright * win : 0.0;
	return col * (core + halo);
}

vec3 modSpaceSky(vec3 d, float pxAng, float t)
{
	// Milchstrassen-Band (schraeg stehender Grosskreis)
	const vec3 MW = vec3(0.32, 0.86, -0.40);
	float b = dot(d, normalize(MW));
	float band = exp(-(b * b) / (0.16 * 0.16));
	float bandWide = exp(-(b * b) / (0.38 * 0.38));
	// Staubbahnen (dunkel) - im Band kraeftig, sonst vereinzelt
	float dustN = modSpaceFbm(d * 7.0 + vec3(3.1, 7.7, 1.9), 5);
	float dust = smoothstep(0.50, 0.68, dustN) * (0.35 + 0.6 * band);
	// Nebel: wo die grosse Maske es zulaesst, zwei Farbfelder mit Fasern
	float mask = smoothstep(0.50, 0.72, modSpaceFbm(d * 1.6 + vec3(9.1, 2.3, 5.5), 4));
	float mask2 = smoothstep(0.55, 0.75, modSpaceFbm(d * 1.9 + vec3(-4.2, 6.6, 1.1), 4));
	float fil = modSpaceFbm(d * 5.5 + vec3(1.3, 4.4, 8.8), 6);
	float ridge = 1.0 - abs(2.0 * modSpaceFbm(d * 11.0 + vec3(5.0, 1.0, 2.0), 4) - 1.0);   // feine leuchtende Faeden
	float hueN = modSpaceFbm(d * 2.4 + vec3(2.2, 0.4, 7.3), 3);
	vec3 nebA = mix(vec3(0.62, 0.10, 0.42), vec3(0.12, 0.30, 0.70), smoothstep(0.35, 0.65, hueN));   // Magenta .. Blau
	vec3 nebB = mix(vec3(0.85, 0.38, 0.12), vec3(0.10, 0.55, 0.55), smoothstep(0.35, 0.65, hueN));   // Orange .. Tuerkis
	// Fasern statt flacher Farbflaeche: hohe Potenzen der Struktur, dazwischen fast dunkel
	vec3 neb = nebA * mask * (0.10 * fil + 0.9 * fil * fil * fil + 0.45 * pow(ridge, 5.0))
	         + nebB * mask2 * (0.08 * fil + 0.7 * fil * fil * fil + 0.5 * pow(ridge, 7.0));
	neb *= 0.6;
	// Milchstrasse: weiches Leuchten mit Koernung
	vec3 mw = vec3(0.55, 0.52, 0.62) * band * (0.04 + 0.10 * modSpaceFbm(d * 14.0, 4)) + vec3(0.18, 0.2, 0.3) * bandWide * 0.025;
	// Sterne: drei Lagen, im Band dichter
	vec3 stars = modSpaceStarLayer(d, 60.0, 0.75, 1.0, pxAng, t, 1.3)
	           + modSpaceStarLayer(d, 190.0, 0.40 + 0.4 * band, 2.0, pxAng, t, 0.7)
	           + modSpaceStarLayer(d, 560.0, 0.10 + 0.45 * band, 3.0, pxAng, t, 0.38);
	vec3 col = (neb + mw) * (1.0 - 0.8 * dust) + stars * (1.0 - 0.75 * dust);
	return col;
}

// Sonnenblendung: rd = Blickrichtung des Bildpunkts (Welt), fwd = Blickrichtung der Kamera, sunScr/pixScr = Lage in der Bildebene
// (Ansichtsraum x/y durch -z), vis = Sonne sichtbar (0..1)
vec3 modSpaceGlare(vec3 rd, vec3 fwd, vec2 pixScr, vec2 sunScr, bool sunFront, float vis)
{
	if (vis <= 0.0) { return vec3(0.0); }
	vec3 sun = MOD_SPACE_SUN;
	float c = clamp(dot(rd, sun), -1.0, 1.0);
	float ang = acos(c);
	vec3 warm = vec3(1.0, 0.86, 0.66);
	vec3 g = warm * (0.55 * exp(-ang / 0.012) + 0.22 * exp(-ang / 0.06) + 0.07 * exp(-ang / 0.25));
	if (sunFront)
	{
		vec2 dv = pixScr - sunScr;
		// Strahlenkranz (8 Strahlen, langsam drehend) und waagrechter Linsenstreifen
		float phi = atan(dv.y, dv.x);
		float r = length(dv);
		float rays = pow(abs(cos(phi * 4.0)), 24.0) * exp(-r / 0.22) * 0.18;
		float streak = exp(-abs(dv.y) * 110.0) * exp(-abs(dv.x) * 1.2) * 0.38;
		g += warm * rays + vec3(0.55, 0.75, 1.0) * streak;
		// Lichtflecken auf der Linie Sonne -> Bildmitte
		for (int k = 1; k <= 3; ++k)
		{
			vec2 gp = sunScr * (1.0 - 0.7 * float(k));
			float rr = length(pixScr - gp);
			float sz = 0.025 + 0.02 * float(k);
			g += mix(vec3(0.4, 0.7, 1.0), vec3(1.0, 0.6, 0.3), float(k) / 3.0) * smoothstep(sz, sz * 0.6, rr) * 0.035;
		}
	}
	// Blick in die Sonne: alles wird deutlich heller
	float look = smoothstep(0.80, 0.995, dot(fwd, sun));
	g += vec3(1.0, 0.93, 0.82) * look * 0.12;
	return g * vis;
}
