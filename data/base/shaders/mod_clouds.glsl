// MOD (Nutzer 07.12. 13:55 "die dynamisch selbst generierenden Wolken aus den OpenMW-Shadern"; 14:47 mit Morrowind-Bildern "100%
// realistisch ... sie sind selbst entstanden. Man konnte die schnelligkeit der bewegung, die dichte, die hoehe, entstehungsgeschwindigkeit
// einstellen ... komplett unterschiedliche Muster der Wolken. niemals gleich"): volumetrische Wolken nach dem Vorbild von Zesterers
// "Volumetric Clouds & Mist" fuer OpenMW. Eigene Umsetzung der Technik (das Vorbild hat keine Lizenz, daraus ist kein Code uebernommen):
//  - Bedeckung: 3D-Rauschen (Ort + Entstehungszeit) - Wolken ziehen mit dem Wind, entstehen und vergehen laufend, nie dasselbe Muster
//    (dieselbe Formel wirft die Wolkenschatten auf Gelaende und Modelle)
//  - Form: Haufenwolken, oben und unten gerundet und ausgefranst; drei Lagen Detail-Rauschen, die mit dem Wind ziehen und dabei
//    aufquellen (Entstehungszeit), ein langsames Wirbelfeld verbiegt die Abtastorte; Raender werden ausgefranst (Erosion), der Kern bleibt dicht
//  - Licht: Strahlenmarsch zur Sonne (Selbstschatten, drei Schritte), Vorwaerts-/Rueckstreuung (heller Rand im Gegenlicht), "Puder" an
//    den Raendern, Himmelslicht oben hell, Unterseiten blaugrau
//  - Bodennebel (Mist) bei Regen in tiefen Lagen, verwirbelt
//  - einstellbar im Grafik-Menue (modclouds): Tempo, Dichte, Hoehe, Entstehung
//  - Abtast-Versatz je Pixel (Interleaved Gradient Noise) gegen Streifen
// Sichtbar ab mittlerer Zoomstufe (Deckkraft nach Kamerahoehe ueber der Schicht), nah an den Einheiten bleibt die Sicht frei.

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
// MOD (Nutzer 07.12. 14:47 "sie sind selbst entstanden ... komplett unterschiedliche Muster der Wolken. niemals gleich"): Bedeckung -
// zieht mit dem Wind (tw = Windzeit) und entsteht/vergeht laufend (te = Entstehungszeit als dritte Rausch-Achse): nie zweimal dasselbe Muster.
// Gleiche Formel in mod_clouds.glsl (Wolkenschicht), terrain_combined_high.frag und tcmask_instanced.frag (Wolkenschatten).
float modCloudCoverage(vec2 xz, float tw, float te)
{
	vec2 q = xz / 2400.0 + tw * vec2(0.0065, 0.0035);
	float e = te * 0.010;
	// (Test 07.12.) Gebietsverzerrung und gedrehte Oktaven: keine Gitterkanten (Wertrauschen zeigte eckige Wolken)
	vec2 w = vec2(modCloudNoise3(vec3(q * 0.7 + vec2(5.1, 1.7), e * 0.7)), modCloudNoise3(vec3(q * 0.7 + vec2(-3.3, 8.2), e * 0.7 + 4.0))) - 0.5;
	q += w * 0.9;
	const mat2 ROT = mat2(0.8, 0.6, -0.6, 0.8);
	return modCloudNoise3(vec3(q, e)) * 0.55
	     + modCloudNoise3(vec3(ROT * q * 2.13 + vec2(17.3, 9.1), e * 1.6 + 3.1)) * 0.3
	     + modCloudNoise3(vec3(ROT * ROT * q * 4.37 + vec2(3.7, 41.2), e * 2.7 + 7.9)) * 0.15;
}
// MOD (Nutzer 12.12. "die Wolken ... sehen immer noch nicht annaehernd wie in den Morrowind-Screenshots aus"): Haufenwolken-Lappen -
// "Billow"-Rauschen |2n-1| gibt runde Buckel mit scharfen Falten dazwischen (Blumenkohl-Kuppen wie auf den Bildern 15:00), statt
// verschmierter Rauchschwaden
float modCloudBillow(vec3 p)
{
	return abs(modCloudNoise3(p) * 2.0 - 1.0);
}
// Dichte an p (Welt-Anzeige: x, Hoehe, -y); h = Hoehe in der Schicht 0..1
float modCloudDensity(vec3 p, float h, float tw, float te, float cover, bool detail)
{
	float c = modCloudCoverage(p.xz, tw, te) - cover;
	if (c < -0.05)
	{
		return 0.0;
	}
	// Kuppelform (Nutzer 15:01 "die sollen unten natuerlich nicht abgeschnitten sein"): je dichter die Bedeckung, desto hoeher die Kuppe
	// und tiefer der Bauch; oben und unten gerundet - kleine Wolken schweben als flache Linsen, grosse tuermen sich auf
	float s = clamp(c / 0.2, 0.0, 1.0);
	float bottom = mix(0.34, 0.04, s);
	float crown = mix(0.44, 1.0, sqrt(s));
	float topness = smoothstep(crown - 0.4 * (crown - bottom), crown, h);
	float prof = smoothstep(bottom, bottom + 0.14, h) * (1.0 - topness);
	float d = smoothstep(-0.05, 0.12, c) * prof;
	if (!detail || d <= 0.0)
	{
		return d;
	}
	// mit dem Wind (wie die Bedeckung), dazu ein langsames Wirbelfeld (schwaecher als vorher: keine langgezogenen Schlieren)
	vec3 q = p + vec3(tw * 15.6, 0.0, tw * 8.4);
	vec3 w = vec3(modCloudNoise3(q / 700.0 + vec3(0.0, te * 0.015, 0.0)), modCloudNoise3(q / 700.0 + vec3(5.2, 1.3 - te * 0.012, 7.7)), 0.0) - 0.5;
	q += vec3(w.x, 0.0, w.y) * 260.0;
	const mat3 ROT3 = mat3(0.8, 0.0, 0.6, 0.36, 0.8, -0.48, -0.48, 0.6, 0.64);   // gedrehte Lagen gegen Gitterkanten
	// Lappen: grosse Buckel (~300), mittlere (~110), feine Fransen (~40) - quellen mit der Entstehungszeit nach oben auf
	float lobes = modCloudBillow(q / 300.0 + vec3(0.0, -te * 0.03, te * 0.011)) * 0.55
	            + modCloudBillow(ROT3 * q / 110.0 + vec3(te * 0.04, -te * 0.06, 0.0)) * 0.3
	            + modCloudNoise3(ROT3 * ROT3 * q / 40.0 + vec3(0.0, -te * 0.1, te * 0.03)) * 0.15;
	// Erosion: am Rand und an der Unterseite staerker (ausgefranst), oben formt sie die Blumenkohl-Buckel der Kuppe (Relief statt glatter
	// Haube), im Kern wenig (Kuppen bleiben dicht)
	float er = (1.0 - lobes) * mix(0.8, 0.38, s) * (1.0 + 0.45 * (1.0 - smoothstep(0.0, 0.3, h - bottom)) + 1.3 * topness);
	return clamp((d - er) / max(1.0 - er, 0.1), 0.0, 1.0) * 1.6;
}
float modCloudIgn(vec2 fragXY)
{
	return fract(52.9829189 * fract(dot(fragXY, vec2(0.06711056, 0.00583715))));
}

// params: x = Windzeit (s), y = Regen 0..1, z = Deckkraft 0..1, w = Unterkante (Welthoehe); shape: x = Dicke, yzw = Richtung zur Sonne;
// ctl: x = Entstehungszeit (s), y = Bedeckungsschwelle (Dichte, Regen eingerechnet)
vec3 modApplyClouds(vec3 color, vec2 texCoords, float depth, bool sky, mat4 invProjectionMatrix, mat4 invViewMatrix, vec3 camPos, vec4 params, vec4 shape, vec4 ctl)
{
	vec3 vpos = wzGetViewPosition(texCoords, sky ? 0.9995 : depth, invProjectionMatrix);   // GL/Vulkan-Unterschiede stecken dort
	vec3 wpos = (invViewMatrix * vec4(vpos, 1.0)).xyz;
	vec3 rd = wpos - camPos;
	float tEnd = sky ? 1.0e7 : length(rd);
	rd = normalize(rd);
	float tw = params.x;
	float te = ctl.x;
	float rain = clamp(params.y, 0.0, 1.0);
	float jitter = modCloudIgn(gl_FragCoord.xy + vec2(mod(te * 61.0, 64.0), 0.0));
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
				float sw = modCloudNoise3(p / 260.0 + vec3(tw * 0.03, te * 0.01, -tw * 0.02));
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
	float cover = ctl.y;
	// (12.12.) mehr und gleichmaessigere Schritte (vorher 16 auf bis zu 6000 Weg: verschmiert), weite Schraegsicht auf 4000 begrenzt
	t1 = min(t1, t0 + 4000.0);
	const int STEPS = 28;
	float dt = (t1 - t0) / float(STEPS);
	float T = 1.0;
	vec3 C = vec3(0.0);
	// (Nutzer 15:00, Bilder: weiche Haufenwolken mit grauen, dunkel verschatteten Baeuchen und hellen Kanten; bei Regen dunkelgraue Decke)
	// Farben (Gemini-Rat 12.12.): Licht #F5F2EB, Schatten #8E9BAE (blaugrau wie in Morrowind)
	vec3 sunCol = vec3(0.96, 0.95, 0.92) * (1.0 - 0.55 * rain);
	vec3 shadeCol = vec3(0.556, 0.608, 0.682) * (1.0 - 0.35 * rain);
	vec3 skyTop = vec3(0.78, 0.84, 0.93) * (1.0 - 0.3 * rain);
	for (int i = 0; i < STEPS; ++i)
	{
		vec3 p = camPos + rd * (t0 + (float(i) + jitter) * dt);
		float h = clamp((p.y - base) / shape.x, 0.0, 1.0);
		float dens = modCloudDensity(p, h, tw, te, cover, true);
		if (dens <= 0.001) { continue; }
		float sigma = dens * 0.016;   // dichte Kerne: deckende Kuppen, Raender durchscheinend
		// Selbstschatten: vier wachsende Schritte zur Sonne (Kegel), die ersten beiden mit Lappen - Falten zwischen den Buckeln liegen im Schatten
		float od = 0.0;
		float sl = 0.0;
		for (int k = 0; k < 4; ++k)
		{
			float stepL = 30.0 * exp2(float(k));
			sl += stepL;
			vec3 ps = p + sunDir * (sl - 0.5 * stepL);
			float hs = clamp((ps.y - base) / shape.x, 0.0, 1.0);
			od += modCloudDensity(ps, hs, tw, te, cover, k < 2) * stepL;
		}
		float lightT = exp(-od * 0.016 * 1.4);
		// Mehrfachstreuung (Naeherung): tiefe Stellen werden nicht schwarz, sondern weich grau
		float ms = lightT + 0.25 * pow(lightT, 0.25) + 0.1 * pow(lightT, 0.08);
		float powder = 1.0 - exp(-dens * 3.0);
		// Himmelslicht: oben hell, unten (Bauch) blaugrau; im dichten Inneren etwas dunkler
		vec3 amb = mix(shadeCol * 0.72, skyTop, smoothstep(0.05, 0.85, h)) * mix(1.0, 0.72, smoothstep(0.4, 1.4, dens));
		// (12.12.) mit richtiger Sonne waren die Kuppen ueberstrahlt (reines Weiss ohne Relief): Sonne gedaempft, Schattenseiten blaugrau
		vec3 lit = sunCol * ms * (0.42 + 1.5 * phase) * mix(0.6, 1.0, powder) + amb * 0.5;
		float a = 1.0 - exp(-sigma * dt);
		C += T * a * lit;
		T *= 1.0 - a;
		if (T < 0.02) { break; }
	}
	vec3 withClouds = result * T + C;
	return mix(result, withClouds, params.z);
}
