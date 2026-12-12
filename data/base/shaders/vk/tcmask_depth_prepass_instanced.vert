#version 450

layout(std140, set = 0, binding = 0) uniform globaluniforms
{
	mat4 ProjectionMatrix;
	mat4 ViewMatrix;
};

layout(std140, set = 1, binding = 0) uniform meshuniforms
{
	int hasTangents;
	int pad0;
	int pad1;
	int pad2;
};

layout(location = 0) in vec4 vertex;
layout(location = 1) in vec4 vertexTexCoordAndTexAnim;   // MOD (12.12.): Alpha-Ausschnitt auch im Schatten/Tiefen-Vorlauf
layout(location = 3) in vec3 vertexNormal;
layout(location = 5) in mat4 instanceModelMatrix;
layout(location = 9) in vec4 instancePackedValues;
layout(location = 10) in vec4 instanceColour;
layout(location = 11) in vec4 instanceTeamColour;

layout(location = 0) out vec3 viewNormal;

#include "mesh_shading_normal.glsl"

layout(location = 1) out vec3 cutoutUV;

// MOD (12.12.): Texturkoordinate wie in tcmask_instanced.vert (Bildfolgen) + Alpha-Test-Schalter des Exemplars
vec3 modCutoutUV()
{
	vec2 texCoord = vertexTexCoordAndTexAnim.xy;
	int framesPerLine = int(1.f / min(vertexTexCoordAndTexAnim.z, 1.f));
	int frame = int(instancePackedValues.w);
	float uFrame = float(frame % framesPerLine) * vertexTexCoordAndTexAnim.z;
	float vFrame = float(frame / framesPerLine) * vertexTexCoordAndTexAnim.w;
	return vec3(texCoord.x + uFrame, texCoord.y + vFrame, instancePackedValues.z);
}

float when_gt(float x, float y) {
  return max(sign(x - y), 0.0);
}

void main()
{
	mat4 ModelViewMatrix = ViewMatrix * instanceModelMatrix;
	float stretch = instancePackedValues.x;

	vec4 position = vertex;
	if (vertex.y <= 0.0)
	{
		position.y -= (stretch * when_gt(stretch, 0.f));
	}

	mat4 ModelViewProjectionMatrix = ProjectionMatrix * ModelViewMatrix;
	gl_Position = ModelViewProjectionMatrix * position;
	// Match scene mesh / terrain SSAO depth clip conventions on Vulkan.
	gl_Position.y *= -1.;
	gl_Position.z = (gl_Position.z + gl_Position.w) / 2.0;

	mat3 normalMatrix = mat3(transpose(inverse(instanceModelMatrix)));
	viewNormal = wzViewShadingNormal(mat3(ViewMatrix), normalMatrix, vertexNormal, hasTangents);
	cutoutUV = modCutoutUV();
}
