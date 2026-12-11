// Version directive is set by Warzone when loading the shader
// (This shader supports GLSL 1.20 - 1.50 core.)

// constants overridden by WZ when loading shaders (do not modify here in the shader source!)
//

uniform sampler2D lightmap_tex;

layout(std140) uniform cbuffer {
	mat4 ModelViewProjectionMatrix;
	vec4 paramx1;
	vec4 paramy1;
	vec4 paramx2;
	vec4 paramy2;
	mat4 textureMatrix1;
	mat4 textureMatrix2;
};

#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
#define NEWGL
#else
#define texture(tex,uv,bias) texture2D(tex,uv,bias)
#endif

#ifdef NEWGL
in vec2 uv2;
in float vertexDistance;
#else
varying vec2 uv2;
varying float vertexDistance;
#endif

#ifdef NEWGL
out vec4 FragColor;
#else
// Uses gl_FragColor
#endif

#ifdef NEWGL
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
#endif
void main()
{
#ifdef NEWGL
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
#endif
	vec4 fragColor = texture(lightmap_tex, uv2, 0.f);

	#ifdef NEWGL
	FragColor = fragColor;
	#else
	gl_FragColor = fragColor;
	#endif
}
