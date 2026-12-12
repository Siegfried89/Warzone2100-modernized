#version 450

// Depth-only scene prepass fragment stage for meshes (tcmask_depth_prepass_depthonly_instanced.vert).
// MOD (12.12.): with the alpha cutout of the colour pass - card foliage must not write depth where it is transparent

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
}
