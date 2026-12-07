// MOD (Nutzer 07.12. 13:55 "die dynamisch selbst generierenden Wolken aus den OpenMW-Shadern"): volumetrische Wolken, die wandern,
// sich verwirbeln und ihre Form laufend selbst veraendern - nach dem Vorbild von Zesterers "Volumetric Clouds & Mist" fuer OpenMW.
// Eigene Umsetzung der Technik (das Vorbild hat keine Lizenz, daraus ist kein Code uebernommen):
//  - Bedeckung: grosses 2D-Muster, das mit dem Wind zieht (dasselbe wie die Wolkenschatten auf Gelaende und Modellen), Regen = dichter
//  - Form: zwei Lagen 3D-Rauschen, die gegen den Wind und nach oben laufen (Quellwolken wachsen, zerfallen, bilden sich neu), dazu ein
//    langsames 3D-Wirbelfeld, das die Abtastorte verbiegt (Verwirbeln)
//  - Licht: kurzer Strahlenmarsch zur Sonne (Selbstschatten), Vorwaerts-/Rueckstreuung (heller Rand im Gegenlicht), "Puder"-Effekt
//    an den Raendern, Himmelslicht von unten grauer
//  - Bodennebel (Mist) bei Regen in tiefen Lagen, ebenfalls verwirbelt
//  - Abtast-Versatz je Pixel (Interleaved Gradient Noise) gegen Streifen
// Nur ab mittlerer Zoomstufe sichtbar (Deckkraft nach Kamerahoehe), nah an den Einheiten bleibt die Sicht frei.

float modCloudVHash(vec2 p)
{
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}
float modCloudVNoise(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(modCloudVHash(i), modCloudVHash(i + vec2(1.0, 0.0)), f.x), mix(modCloudVHash(i + vec2(0.0, 1.0)), modCloudVHash(i + vec2(1.0, 1.0)), f.x), f.y);
}
float modCloudHash3(vec3 p)
{
	p = fract(p * 0.1031);
	p += dot(p, p.zyx + 31.32);
	return fract((p.x + p.y) * p.z);
}
float modCloudNoise3(vec3 p)
{
	vec3 i = floor(p);
	vec3 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = mix(modCloudHash3(i), modCloudHash3(i + vec3(1.0, 0.0, 0.0)), f.x);
	float b = mix(modCloudHash3(i + vec3(0.0, 1.0, 0.0)), modCloudHash3(i + vec3(1.0, 1.0, 0.0)), f.x);
	float c = mix(modCloudHash3(i + vec3(0.0, 0.0, 1.0)), modCloudHash3(i + vec3(1.0, 0.0, 1.0)), f.x);
	float d = mix(modCloudHash3(i + vec3(0.0, 1.0, 1.0)), modCloudHash3(i + vec3(1.0, 1.0, 1.0)), f.x);
	return mix(mix(a, b, f.y), mix(c, d, f.y), f.z);
}
// grosse Bedeckung (wie modCloudShade auf Gelaende/Modellen)
float modCloudCoverage(vec2 xz, float t)
{
	vec2 q = xz / 2400.0 + t * vec2(0.0065, 0.0035);
	return modCloudVNoise(q) * 0.55 + modCloudVNoise(q * 2.13 + vec2(17.3, 9.1)) * 0.3 + modCloudVNoise(q * 4.37 + vec2(3.7, 41.2)) * 0.15;
}
// Dichte an p (Welt-Anzeige: x, Hoehe, -y); h = Hoehe in der Schicht 0..1
float modCloudDensity(vec3 p, float h, float t, float cover, bool detail)
{
	float n = modCloudCoverage(p.xz, t);
	float body = smoothstep(cover - 0.06, cover + 0.2, n);
	if (body <= 0.0)
	{
		return 0.0;
	}
	// Turm-Profil: flache Unterkante, Kronen umso hoeher, je dichter die Bedeckung
	float crown = clamp((n - cover) * 4.0 + 0.25, 0.2, 1.0);
	float profile = smoothstep(0.0, 0.1, h) * (1.0 - smoothstep(crown - 0.3, crown, h));
	float d = body * profile;
	if (!detail || d <= 0.0)
	{
		return d;
	}
	// Verwirbeln: langsames Wirbelfeld verbiegt die Abtastorte
	vec3 w = vec3(modCloudNoise3(p / 900.0 + vec3(0.0, t * 0.015, 0.0)), modCloudNoise3(p / 900.0 + vec3(5.2, 1.3 - t * 0.012, 7.7)), 0.0) - 0.5;
	vec3 q = p + vec3(w.x, 0.0, w.y) * 520.0;
	// Quellen und Zerfallen: zwei Lagen laufen gegen den Wind und nach oben
	float billow = modCloudNoise3(q / 340.0 + vec3(-t * 0.021, t * 0.034, t * 0.013)) * 0.65
	             + modCloudNoise3(q / 120.0 + vec3(t * 0.05, t * 0.07, -t * 0.03)) * 0.35;
	// Raender ausfransen, oben staerker als unten
	return clamp(d - (1.0 - billow) * (0.55 + 0.35 * h), 0.0, 1.0) * 1.6;
}
float modCloudIgn(vec2 fragXY)
{
	return fract(52.9829189 * fract(dot(fragXY, vec2(0.06711056, 0.00583715))));
}

// params: x = Zeit (s), y = Regen 0..1, z = Deckkraft 0..1, w = Unterkante (Welthoehe); shape: x = Dicke, yzw = Richtung zur Sonne
vec3 modApplyClouds(vec3 color, vec2 texCoords, float depth, bool sky, mat4 invProjectionMatrix, mat4 invViewMatrix, vec3 camPos, vec4 params, vec4 shape)
{
	vec3 vpos = wzGetViewPosition(texCoords, sky ? 0.9995 : depth, invProjectionMatrix);   // GL/Vulkan-Unterschiede stecken dort
	vec3 wpos = (invViewMatrix * vec4(vpos, 1.0)).xyz;
	vec3 rd = wpos - camPos;
	float tEnd = sky ? 1.0e7 : length(rd);
	rd = normalize(rd);
	float t = params.x;
	float rain = clamp(params.y, 0.0, 1.0);
	float jitter = modCloudIgn(gl_FragCoord.xy + vec2(mod(t * 61.0, 64.0), 0.0));
	vec3 result = color;

	// Bodennebel bei Regen: tiefe Lagen (unter 140 Welthoehe), verwirbelt, unabhaengig von der Zoomstufe leicht sichtbar
	if (rain > 0.05 && !sky)
	{
		float mistTop = 140.0 + 60.0 * rain;
		float m0 = 0.0, m1 = tEnd;
		if (rd.y < 0.0) { m0 = max(0.0, (mistTop - camPos.y) / rd.y); } else if (camPos.y > mistTop) { m1 = -1.0; }
		if (m1 > m0)
		{
			float acc = 0.0;
			const int MS = 6;
			float dm = (m1 - m0) / float(MS);
			for (int i = 0; i < MS; ++i)
			{
				vec3 p = camPos + rd * (m0 + (float(i) + jitter) * dm);
				float hm = clamp(1.0 - p.y / mistTop, 0.0, 1.0);
				float sw = modCloudNoise3(p / 260.0 + vec3(t * 0.03, 0.0, -t * 0.02));
				acc += hm * hm * smoothstep(0.35, 0.8, sw) * dm;
			}
			float mist = 1.0 - exp(-acc * 0.0016 * rain);
			result = mix(result, vec3(0.72, 0.74, 0.76), clamp(mist, 0.0, 0.6));
		}
	}

	if (params.z <= 0.001 || abs(rd.y) < 1.0e-4)
	{
		return result;
	}
	float base = params.w, top = params.w + shape.x;
	float t0 = (base - camPos.y) / rd.y;
	float t1 = (top - camPos.y) / rd.y;
	if (t0 > t1) { float tt = t0; t0 = t1; t1 = tt; }
	t0 = max(t0, 0.0);
	t1 = min(t1, min(tEnd, t0 + 6000.0));
	if (t1 <= t0)
	{
		return result;
	}
	vec3 sunDir = normalize(shape.yzw);
	float cosA = dot(rd, sunDir);
	// Henyey-Greenstein: kraeftige Vorwaertsstreuung (Gegenlicht-Rand) + etwas Rueckstreuung
	float g = 0.55;
	float hgF = (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * cosA, 1.5);
	float hgB = (1.0 - 0.09) / pow(1.0 + 0.09 + 0.6 * cosA, 1.5);
	float phase = mix(hgB, hgF, 0.7) * 0.25;
	float cover = 0.62 - 0.18 * rain;
	const int STEPS = 16;
	float dt = (t1 - t0) / float(STEPS);
	float T = 1.0;
	vec3 C = vec3(0.0);
	vec3 sunCol = vec3(1.0, 0.97, 0.9);
	vec3 skyCol = vec3(0.55, 0.6, 0.68);
	for (int i = 0; i < STEPS; ++i)
	{
		vec3 p = camPos + rd * (t0 + (float(i) + jitter) * dt);
		float h = clamp((p.y - base) / shape.x, 0.0, 1.0);
		float dens = modCloudDensity(p, h, t, cover, true);
		if (dens <= 0.001) { continue; }
		float sigma = dens * 0.0075;
		// Selbstschatten: zwei Schritte zur Sonne
		float sh = 0.0;
		for (int k = 1; k <= 2; ++k)
		{
			vec3 ps = p + sunDir * (float(k) * 110.0);
			float hs = clamp((ps.y - base) / shape.x, 0.0, 1.0);
			sh += modCloudDensity(ps, hs, t, cover, k == 1) * 110.0;
		}
		float lightT = exp(-sh * 0.0075 * 1.4);
		float powder = 1.0 - exp(-dens * 2.5);
		vec3 lit = sunCol * lightT * (0.35 + 2.4 * phase) * mix(0.6, 1.0, powder) + skyCol * mix(0.55, 0.95, h);
		float a = 1.0 - exp(-sigma * dt);
		C += T * a * lit;
		T *= 1.0 - a;
		if (T < 0.02) { break; }
	}
	vec3 withClouds = result * T + C;
	return mix(result, withClouds, params.z);
}
