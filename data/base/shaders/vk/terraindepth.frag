#version 450

layout(set = 1, binding = 0) uniform sampler2D lightmap_tex;

layout(std140, set = 0, binding = 0) uniform cbuffer {
	mat4 ModelViewProjectionMatrix;
	vec4 paramx1;
	vec4 paramy1;
	vec4 paramx2;
	vec4 paramy2;
	mat4 textureMatrix1;
	mat4 textureMatrix2;
};

layout(location = 2) in vec2 uv2;
layout(location = 3) in float vertexDistance;

layout(location = 0) out vec4 FragColor;

// MOD (11.12.): Einstiegsloecher - gleiche Abtastung und gleiches Rauschen wie die Gelaende-Shader (modHoleA), etwas grosszuegiger
// verworfen (sonst blieben am Rand Bildpunkte mit Gelaende-Tiefe, aber ohne Farbe). lightmap_tex ist dann die Makrokarte, uv2 ihre Lage
// (0..1 ueber die Karte), paramx1.w / paramy1.w = Kartengroesse in Welt-Einheiten (> 0 = an).
float modugHash(vec2 p) { return fract(sin(dot(p, vec2(41.3, 289.1))) * 43758.5453); }
float modugNoise(vec2 p)
{
	vec2 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(modugHash(i), modugHash(i + vec2(1.0, 0.0)), f.x), mix(modugHash(i + vec2(0.0, 1.0)), modugHash(i + vec2(1.0, 1.0)), f.x), f.y);
}
void main()
{
	if (paramx1.w > 0.5)
	{
		vec2 ts = vec2(textureSize(lightmap_tex, 0));
		float hw = ts.x * 0.5;
		float u = clamp(uv2.x, 0.5 / hw, 1.0 - 0.5 / hw) * 0.5 + 0.5;
		float ha = texture(lightmap_tex, vec2(u, uv2.y)).a;
		if (ha < 0.995)
		{
			vec2 hwxy = uv2 * vec2(paramx1.w, paramy1.w);
			float hn = (modugNoise(hwxy / 11.0) - 0.5) * 0.10;
			if (ha + hn < 0.52) { discard; }
		}
	}
	vec4 fragColor = texture(lightmap_tex, uv2);

	// Return fragment color
	FragColor = fragColor;
}
