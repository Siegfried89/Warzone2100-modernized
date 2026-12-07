// MOD (07.12.): gemeinsamer Teil der Boden-Decals (GL und Vulkan)
vec4 modDecalShade(vec4 c, vec3 nmap, vec2 texUv, vec3 pw, vec3 pv)
{
	// Tangentenraum aus den Ableitungen (die Decals sind gedreht und folgen dem Gelaende); entartete Faelle abgefangen (sonst NaN = schwarz)
	vec3 dp1 = dFdx(pw), dp2 = dFdy(pw);
	vec2 du1 = dFdx(texUv), du2 = dFdy(texUv);
	vec3 c12 = cross(dp1, dp2);
	float lc = length(c12);
	vec3 ng = lc > 1e-8 ? c12 / lc : vec3(0.0, 1.0, 0.0);
	if (ng.y < 0.0) { ng = -ng; }
	vec3 dp2perp = cross(dp2, ng), dp1perp = cross(ng, dp1);
	vec3 T = dp2perp * du1.x + dp1perp * du2.x;
	vec3 B = dp2perp * du1.y + dp1perp * du2.y;
	float tb = max(dot(T, T), dot(B, B));
	vec3 n = nmap * 2.0 - 1.0;
	vec3 N = ng;
	if (tb > 1e-20)
	{
		float invmax = inversesqrt(tb);
		vec3 nr = T * invmax * n.x - B * invmax * n.y + ng * n.z;
		float ln = length(nr);
		if (ln > 1e-6) { N = nr / ln; }
	}
	vec3 L = normalize(sunDir.xyz);
	float relief = dot(N, L) - dot(ng, L);
	float shade = clamp(1.0 + sunDir.w * relief, 0.35, 1.0);
	float dist = length(pv);
	float fade = 1.0 - smoothstep(params.x, params.y, dist);
	float a = clamp(c.a * fade * params.z, 0.0, 1.0);
	vec3 f = clamp(c.rgb * shade, 0.0, 1.0);
	return vec4(f * a, a);
}
