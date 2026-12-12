#version 450

layout(location = 0) in vec3 viewNormal;
layout(location = 0) out vec4 FragColor;
layout(set = 2, binding = 0) uniform sampler2D Texture; // MOD (12.12.): Farbtextur fuer den Alpha-Ausschnitt
layout(location = 1) in vec3 cutoutUV;

void modCutout()
{
	// wie tcmask_instanced.frag: Alpha-Test-Modelle (Laub-Karten, Zaeune, Aufsteller) werfen nur dort Schatten / Tiefe, wo sie sichtbar sind
	if (cutoutUV.z > 0.f && texture(Texture, cutoutUV.xy).a <= 0.5)
	{
		discard;
	}
}

#define MESH_SSAO_WEIGHT 1.0

void main()
{
	modCutout();
	vec3 n = normalize(viewNormal);
	FragColor = vec4(n * 0.5 + 0.5, MESH_SSAO_WEIGHT);
}
