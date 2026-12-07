// Version directive is set by Warzone when loading the shader.
// MOD (07.12.): Boden-Decals wie Supreme Commander - multiplikativ ueber den fertig beleuchteten Boden (Schatten, Wolken, Tageslicht
// bleiben), Relief der Normalenkarte je nach Sonnenstand als Hell-Dunkel. Ausgabe fuer REND_MULTIPLICATIVE: Boden * (rgb + 1 - a).

uniform sampler2D tex;      // RGB = Faktor auf die Bodenfarbe, A = Deckung
uniform sampler2D tex1;     // Normalenkarte

layout(std140) uniform cbuffer {
	mat4 ModelViewProjectionMatrix;
	mat4 ModelViewMatrix;
	vec4 sunDir;
	vec4 params;
};

#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
in vec2 uv;
in vec3 posWorld;
in vec3 posViewSpace;
out vec4 FragColor;
#define texture2D(tex,uv) texture(tex,uv)
#else
varying vec2 uv;
varying vec3 posWorld;
varying vec3 posViewSpace;
#define FragColor gl_FragColor
#endif

#include "moddecal_common.glsl"

void main()
{
	FragColor = modDecalShade(texture2D(tex, uv), texture2D(tex1, uv).xyz, uv, posWorld, posViewSpace);
}
