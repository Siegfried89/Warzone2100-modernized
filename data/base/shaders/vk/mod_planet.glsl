// MOD (Nutzer 11.12. 03:54 "die saturnringe und alle Planeten unbedingt auf AAA Qualitaet bringen"): Licht fuer Planeten, Ringe und Sonne
// im Himmels-Shader (skybox.frag). Vorher waren die Kugeln ungeleuchtet und die Nachtseite eine feste Schattenkugel darueber.
//
// fog_enabled 3..7, 9, 10, +16 wenn Linear-Licht an ist (bis 11.12. +8; fuer die Erde mehr Arten noetig):
//   3 Felskoerper: Alpha = Hoehe -> Normalen aus dem Hoehenfeld (Krater und Vulkane werfen an der Tag-Nacht-Grenze Schatten)
//   4 Gasriese, 5 Gasriese mit Ringen (Schatten der Ringe auf der Kugel)
//   6 Ring (Schatten des Planeten auf dem Ring, Durchlicht von der Schattenseite, Vorwaertsstreuung)
//   7 Sonne (Randverdunkelung)
//   9 Erde: Alpha 0 = Meer (Sonnenglanz), 0,25..1 = Land mit Stadtlichtern auf der Nachtseite; blaue Lufthuelle
//  10 Wolkenhuelle der Erde (eigene Kugel knapp darueber, dreht etwas schneller): Alpha = Dichte, Kuppen aus dem Dichte-Gefaelle
// Konstanten: color.xyz = Kamera im Modellraum, color.w = Deckkraft; fog_color.xyz = Lichtrichtung im Modellraum,
//             fog_color.w = Dunst/Atmosphaere (3-5) bzw. Planetenradius in Ring-Einheiten (6).
// Erwartet: MODPL_TEX(uv) (Textur lesen), wzSrgbToLinear/wzLinearToSrgb (srgb.glsl).

// Grund-Deckkraft der Ringe nach dem Abstand (Planetenradien) - dieselbe Kurve wie tools/collapse/planetgen.c ring_base
float modplRingOpacity(float r)
{
	float o = 0.16 * smoothstep(1.235, 1.26, r) * (1.0 - smoothstep(1.51, 1.53, r));
	o += 0.86 * smoothstep(1.515, 1.545, r) * (1.0 - smoothstep(1.935, 1.955, r));
	o += 0.09 * smoothstep(1.95, 1.97, r) * (1.0 - smoothstep(2.015, 2.03, r));
	o += 0.58 * smoothstep(2.02, 2.035, r) * (1.0 - smoothstep(2.235, 2.25, r));
	return o;
}

vec4 modPlanetShade(int mode, bool lin, vec2 tc, vec3 P, vec4 camW, vec4 lightW)
{
	vec4 tx = MODPL_TEX(tc);
	vec3 albedo = lin ? tx.rgb : wzSrgbToLinear(tx.rgb);
	vec3 L = normalize(lightW.xyz);
	vec3 V = normalize(camW.xyz - P);
	float alpha = camW.w;
	vec3 col;

	if (mode == 6)
	{
		// --- Ring: Teilchenwolke in der Ebene y = 0
		float opac = tx.a;
		float R = lightW.w;
		float s = dot(P, L);
		float shadow = 1.0;
		if (s < 0.0)
		{
			float d2 = dot(P, P) - s * s;
			shadow = smoothstep(R * R * 0.93, R * R * 1.05, d2);
		}
		float sunUp = abs(L.y);
		float illum = 0.30 + 0.95 * sqrt(sunUp);
		bool sameSide = (L.y >= 0.0) == (camW.y >= P.y);
		if (sameSide)
		{
			col = albedo * illum;
		}
		else
		{
			// von der unbeleuchteten Seite: dichte Teile dunkel, duenne leuchten im Durchlicht
			col = albedo * illum * (0.10 + 2.4 * opac * (1.0 - opac));
		}
		// Vorwaertsstreuung: Blick zur Sonne hin laesst die duennen Ringe aufleuchten
		float fwd = pow(max(-dot(V, L), 0.0), 6.0);
		col += albedo * fwd * 1.6 * (1.0 - opac) * opac * 4.0;
		col *= shadow;
		col += albedo * 0.004;
		return vec4(lin ? col : wzLinearToSrgb(col), opac * alpha);
	}

	vec3 N = normalize(P);
	float mu = max(dot(N, V), 0.0);
	float ndlGeo = dot(N, L);

	if (mode == 7)
	{
		// --- Sonne: Randverdunkelung, am Rand roetlicher
		float m = 1.0 - mu;
		vec3 limb = vec3(1.0, 0.94 - 0.10 * m, 0.86 - 0.28 * m) * (1.0 - 0.56 * m - 0.18 * m * m);
		col = mix(albedo, vec3(1.0, 0.97, 0.90), 0.45) * limb * 1.5;   // heiss: fast weiss, die Koernung bleibt sichtbar
		return vec4(lin ? col : wzLinearToSrgb(col), alpha);
	}

	if (mode == 9)
	{
		// --- (Nutzer 11.12. 03:54 "Space battles ... mit der Erde oder ein anderer Planet der sich unter ihnen dreht"): Erde
		float sea = 1.0 - smoothstep(0.03, 0.12, tx.a);
		float cities = clamp((tx.a - 0.25) / 0.75, 0.0, 1.0);
		float ndlE = max(ndlGeo, 0.0);
		float dayE = smoothstep(-0.06, 0.10, ndlGeo);
		float termE = smoothstep(0.0, 0.30, ndlGeo);
		vec3 tintE = mix(vec3(1.0, 0.58, 0.36), vec3(1.0), 0.30 + 0.70 * termE);   // Licht durch viel Luft an der Grenze: waermer
		vec3 dcol = albedo * (ndlE * 0.92 + 0.08 * dayE) * tintE * 1.15;
		// Sonnenglanz auf dem Meer (breiter Schimmer + scharfer Kern), flacher Blick spiegelt mehr
		vec3 Hh = normalize(L + V);
		float nh = max(dot(N, Hh), 0.0);
		float spec = pow(nh, 110.0) * 2.4 + pow(nh, 16.0) * 0.12;
		float fres = 0.02 + 0.98 * pow(1.0 - mu, 5.0);
		dcol += vec3(1.0, 0.92, 0.80) * tintE * spec * sea * dayE * (0.35 + fres);
		// Lufthuelle: zum Rand hin blau (Rayleigh) ueber der Tagseite, sonst ein leichter Blauschleier
		float limbE = pow(1.0 - mu, 3.0);
		vec3 skyE = vec3(0.30, 0.55, 1.0);
		dcol = mix(dcol, skyE * (0.22 + 0.85 * termE), clamp(limbE * 0.75, 0.0, 0.75) * dayE);
		dcol += skyE * 0.018 * dayE * (1.0 - limbE);
		// Nachtseite: Lichter der Staedte (warmes Natriumlicht)
		float nightE = 1.0 - smoothstep(-0.10, 0.06, ndlGeo);
		col = dcol + vec3(1.0, 0.70, 0.36) * cities * cities * 1.5 * nightE + albedo * 0.003;
		if (alpha < 0.999) { alpha *= clamp(ndlGeo * 4.0 + 0.15, 0.0, 1.0); }
		return vec4(lin ? col : wzLinearToSrgb(col), alpha);
	}
	if (mode == 10)
	{
		// --- Wolken: Kuppen aus dem Dichte-Gefaelle (wie das Relief der Felskoerper), weiche Grenze, waermer am Terminator
		float lonC = tc.x * 6.2831853;
		float latC = 1.5707963 - tc.y * 3.1415927;
		float clC = max(cos(latC), 0.06);
		vec2 duC = vec2(1.0 / 2048.0, 0.0);
		vec2 dvC = vec2(0.0, 1.0 / 1024.0);
		float gEC = (MODPL_TEX(tc + duC).a - MODPL_TEX(tc - duC).a) / (2.0 * duC.x * 6.2831853 * clC);
		float gNC = (MODPL_TEX(tc - dvC).a - MODPL_TEX(tc + dvC).a) / (2.0 * dvC.y * 3.1415927);
		vec3 eastC = vec3(-sin(lonC), 0.0, cos(lonC));
		vec3 northC = vec3(-sin(latC) * cos(lonC), cos(latC), -sin(latC) * sin(lonC));
		vec3 nC = normalize(N - 0.012 * (gEC * eastC + gNC * northC));
		float wrapC = clamp((dot(nC, L) + 0.06) / 1.06, 0.0, 1.0) * smoothstep(-0.03, 0.08, ndlGeo);
		float termC = smoothstep(0.0, 0.30, ndlGeo);
		vec3 tintC = mix(vec3(1.0, 0.66, 0.46), vec3(1.0), 0.45 + 0.55 * termC);
		col = vec3(1.0) * pow(wrapC, 1.15) * tintC * (0.80 + 0.20 * tx.a) * 1.05 + vec3(0.25, 0.40, 0.70) * 0.05 * wrapC;
		float aC = clamp(tx.a * mix(1.0, 1.3, pow(1.0 - mu, 2.0)), 0.0, 1.0) * alpha;
		if (alpha < 0.999) { aC *= clamp(ndlGeo * 4.0 + 0.15, 0.0, 1.0); }
		return vec4(lin ? col : wzLinearToSrgb(col), aC);
	}

	float atmo = lightW.w;
	vec3 n = N;
	if (mode == 3)
	{
		// --- Relief aus dem Hoehenfeld (Alpha): Gradient nach Ost/Nord, Bogenmass, ueberhoeht
		float lon = tc.x * 6.2831853;
		float lat = 1.5707963 - tc.y * 3.1415927;
		float cl = max(cos(lat), 0.06);
		vec2 du = vec2(1.0 / 2048.0, 0.0);
		vec2 dv = vec2(0.0, 1.0 / 1024.0);
		float hE = MODPL_TEX(tc + du).a, hW = MODPL_TEX(tc - du).a;
		float hN = MODPL_TEX(tc - dv).a, hS = MODPL_TEX(tc + dv).a;
		float gE = (hE - hW) / (2.0 * du.x * 6.2831853 * cl);
		float gN = (hN - hS) / (2.0 * dv.y * 3.1415927);
		vec3 east = vec3(-sin(lon), 0.0, cos(lon));
		vec3 north = vec3(-sin(lat) * cos(lon), cos(lat), -sin(lat) * sin(lon));
		const float relief = 0.030;
		n = normalize(N - relief * (gE * east + gN * north));
	}

	float ndl = max(dot(n, L), 0.0);
	float lightAmt;
	if (mode == 3)
	{
		// Felsen: Lambert gemischt mit Lommel-Seeliger (Regolith - der Rand wird kaum dunkler); weicher Schnitt an der Grenze
		float ndv = max(dot(n, V), 0.0);
		float ls = 2.0 * ndl / (ndl + ndv + 1e-4);
		lightAmt = mix(ndl, ls * 0.55, 0.55) * smoothstep(-0.04, 0.06, ndlGeo);
	}
	else
	{
		// Gasriesen: weiche Grenze (dicke Atmosphaere), Minnaert-Randverdunkelung
		float wrap = clamp((ndlGeo + 0.06) / 1.06, 0.0, 1.0);
		lightAmt = pow(wrap, 0.95) * pow(max(mu, 0.02), 0.08);
	}

	// Ringschatten auf dem Gasriesen (Ringebene y = 0 im Modellraum)
	if (mode == 5 && abs(L.y) > 1e-4)
	{
		float t = -P.y / L.y;
		if (t > 0.0)
		{
			vec3 Q = P + t * L;
			float r = length(Q.xz);
			float o = modplRingOpacity(r) * 0.6 + 0.4 * (modplRingOpacity(r - 0.012) + modplRingOpacity(r + 0.012)) * 0.5;
			lightAmt *= 1.0 - 0.88 * o;
		}
	}

	// Licht an der Tag-Nacht-Grenze geht durch viel Atmosphaere: waermer und dunkler
	float term = smoothstep(0.0, 0.32, ndlGeo);
	vec3 tint = mix(vec3(1.0, 0.62, 0.42), vec3(1.0), 0.35 + 0.65 * term);
	tint = mix(vec3(1.0), tint, clamp(atmo * 1.4, 0.0, 1.0));
	col = albedo * lightAmt * tint * 1.12;

	// Dunst am beleuchteten Rand (Streuung in der oberen Atmosphaere)
	float rim = pow(1.0 - mu, 3.0) * smoothstep(-0.15, 0.45, ndlGeo);
	vec3 haze = mix(albedo, vec3(dot(albedo, vec3(0.33))), 0.2) * 1.6 + vec3(0.02, 0.03, 0.05);
	col += haze * rim * atmo * 0.55;

	// Nachtseite: kaum Restlicht (Sterne); beim Saturn hellt die beleuchtete Ringseite die Nachtseite schwach auf (Ringschein)
	col += albedo * 0.0035;
	if (mode == 5)
	{
		float face = clamp(N.y * sign(L.y), 0.0, 1.0);
		col += albedo * vec3(1.0, 0.92, 0.80) * 0.028 * face * sqrt(abs(L.y)) * (1.0 - clamp(lightAmt * 3.0, 0.0, 1.0));
	}

	// Planeten am Taghimmel: die Nachtseite ist durchsichtig (wie der Mond am Tag)
	if (alpha < 0.999)
	{
		alpha *= clamp(ndlGeo * 4.0 + 0.15, 0.0, 1.0);
	}
	return vec4(lin ? col : wzLinearToSrgb(col), alpha);
}
