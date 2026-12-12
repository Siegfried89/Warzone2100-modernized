#version 450
//#pragma debug(on)

layout(std140, set = 0, binding = 0) uniform globaluniforms
{
	mat4 ProjectionMatrix;
	mat4 ViewMatrix;
};

//layout(location = 0) out vec4 FragColor;

layout(set = 1, binding = 0) uniform sampler2D Texture; // MOD (12.12.): Farbtextur fuer den Alpha-Ausschnitt
layout(location = 0) in vec3 cutoutUV;

void modCutout()
{
	// wie tcmask_instanced.frag: Alpha-Test-Modelle (Laub-Karten, Zaeune, Aufsteller) werfen nur dort Schatten / Tiefe, wo sie sichtbar sind
	if (cutoutUV.z > 0.f && texture(Texture, cutoutUV.xy).a <= 0.5)
	{
		discard;
	}
}

void main()
{
	modCutout();
//	FragColor = fragColour;
}
