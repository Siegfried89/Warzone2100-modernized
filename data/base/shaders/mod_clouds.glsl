// MOD (Nutzer 07.12. 00:47 "volumetrische Wolken vergessen?"): Wolkenschicht ueber dem Schlachtfeld wie Supreme Commander - beim
// Herauszoomen schweben die Wolken zwischen Kamera und Boden. Dasselbe Muster wie die wandernden Wolkenschatten auf Gelaende und
// Modellen (modCloudShade: Welt-xz / 2400, Zeit-Drift, Regen macht dichter), die Schatten liegen also genau unter den Wolken.
// Strahlenmarsch durch eine Schicht (12 Schritte, Zufallsversatz je Pixel gegen Streifen), Beer-Lambert, oben hell, unten grau.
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

// params: x = Zeit (s), y = Regen 0..1, z = Deckkraft 0..1, w = Unterkante (Welthoehe); shape: x = Dicke, y..w frei
vec3 modApplyClouds(vec3 color, vec2 texCoords, float depth, bool sky, mat4 invProjectionMatrix, mat4 invViewMatrix, vec3 camPos, vec4 params, vec4 shape)
{
	if (params.z <= 0.001)
	{
		return color;
	}
	vec3 vpos = wzGetViewPosition(texCoords, sky ? 0.9995 : depth, invProjectionMatrix);   // GL/Vulkan-Unterschiede stecken dort
	vec3 wpos = (invViewMatrix * vec4(vpos, 1.0)).xyz;
	vec3 rd = wpos - camPos;
	float tEnd = sky ? 1.0e7 : length(rd);
	rd = normalize(rd);
	float base = params.w, top = params.w + shape.x;
	if (abs(rd.y) < 1.0e-4)
	{
		return color;
	}
	float t0 = (base - camPos.y) / rd.y;
	float t1 = (top - camPos.y) / rd.y;
	if (t0 > t1) { float tt = t0; t0 = t1; t1 = tt; }
	t0 = max(t0, 0.0);
	t1 = min(t1, min(tEnd, t0 + 6000.0));
	if (t1 <= t0)
	{
		return color;
	}
	const int STEPS = 12;
	float dt = (t1 - t0) / float(STEPS);
	float jitter = modCloudVHash(texCoords * 1733.0 + vec2(params.x * 0.37, 0.0));
	float cover = 0.62 - 0.18 * clamp(params.y, 0.0, 1.0);
	vec2 drift = params.x * vec2(0.0065, 0.0035);
	float T = 1.0;
	vec3 C = vec3(0.0);
	for (int i = 0; i < STEPS; ++i)
	{
		float t = t0 + (float(i) + jitter) * dt;
		vec3 p = camPos + rd * t;
		vec2 q = p.xz / 2400.0 + drift;
		float n = modCloudVNoise(q) * 0.55 + modCloudVNoise(q * 2.13 + vec2(17.3, 9.1)) * 0.3 + modCloudVNoise(q * 4.37 + vec2(3.7, 41.2)) * 0.15;
		float body = smoothstep(cover, cover + 0.16, n);
		if (body <= 0.0) { continue; }
		float h = clamp((p.y - base) / shape.x, 0.0, 1.0);
		// Haufenwolke: dichter Kern wird hoeher, Unterkante flach, oben ausgefranst (feines Rauschen)
		float crown = clamp((n - cover) * 4.5, 0.15, 1.0);
		float fray = modCloudVNoise(p.xz / 310.0 + vec2(h * 3.1, params.x * 0.02)) * 0.35;
		float profile = smoothstep(0.0, 0.12, h) * (1.0 - smoothstep(crown - 0.25 - fray, crown, h));
		float sigma = body * profile * 0.0065;
		if (sigma <= 0.0) { continue; }
		float a = 1.0 - exp(-sigma * dt);
		vec3 lightCol = mix(vec3(0.56, 0.6, 0.67), vec3(1.0, 0.99, 0.96), smoothstep(0.0, 1.0, h / max(crown, 0.2)));
		C += T * a * lightCol;
		T *= 1.0 - a;
		if (T < 0.02) { break; }
	}
	vec3 withClouds = color * T + C;
	return mix(color, withClouds, params.z);
}
