// Version directive is set by Warzone when loading the shader
// (This shader supports GLSL 1.40 - 1.50 core.)

layout(std140) uniform cbuffer
{
	mat4 posMatrix;
	vec4 color;
	vec4 fog_color;
	int fog_enabled;
	int linearLighting;
};

uniform sampler2D theTexture;

#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
in vec2 uv;
in vec4 fog;
in vec3 skyPos;
#else
varying vec2 uv;
varying vec4 fog;
varying vec3 skyPos;
#endif

#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
out vec4 FragColor;
#else
// Uses gl_FragColor
#endif

#include "srgb.glsl"
#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
#define MODPL_TEX(c) texture(theTexture, c)
#else
#define MODPL_TEX(c) texture2D(theTexture, c)
#endif
#include "mod_planet.glsl"

void main()
{
	// MOD (11.12.) Planeten, Ringe, Sonne mit Licht (mod_planet.glsl)
	if (fog_enabled >= 3)
	{
		int plMode = fog_enabled >= 16 ? fog_enabled - 16 : fog_enabled;
		vec4 plOut = modPlanetShade(plMode, fog_enabled >= 16, uv, skyPos, color, fog_color);
		#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
		FragColor = plOut;
		#else
		gl_FragColor = plOut;
		#endif
		return;
	}
	#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
	vec4 resultingColor = texture(theTexture, uv) * color;
	#else
	vec4 resultingColor = texture2D(theTexture, uv) * color;
	#endif

	// MOD (Nutzer 06.12. 21:30 "Transition im Orbit (graue Ebene zur Himmels-Skybox) nicht gut ... rund statt viereckig"): fog_enabled 2 =
	// Orbit-Dunst je Bildpunkt nach der Hoehe ueber dem Horizont - rund und weich, unabhaengig von den Ecken der Himmelsbox
	vec4 fogv = fog;
	if (fog_enabled == 2)
	{
		float e = skyPos.y * 0.5 / max(length(skyPos.xz), 0.001);
		fogv = vec4(fog_color.xyz, 1.0 - smoothstep(-0.03, 0.22, e));
	}

	if (linearLighting != 0)
	{
		// The sky is drawn first, over cleared black, so its alpha fade reduces to the color times the alpha.
		// This shader applies the fade, tint and fog in display space and writes an opaque result.
		vec3 displayColor = wzLinearToSrgb(resultingColor.rgb);
		float alpha = resultingColor.a;
		if(fog_enabled > 0)
		{
			displayColor = mix(displayColor, fogv.xyz, fogv.w);
			alpha = mix(alpha, 1.0, fogv.w);
		}
		resultingColor = vec4(wzSrgbToLinear(displayColor * alpha), 1.0);
	}
	else if(fog_enabled > 0)
	{
		resultingColor = mix(resultingColor, vec4(fogv.xyz, 1), fogv.w);
	}

	#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
	FragColor = resultingColor;
	#else
	gl_FragColor = resultingColor;
	#endif
}
