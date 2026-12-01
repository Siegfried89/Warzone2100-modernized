#version 450

layout(std140, set = 0, binding = 0) uniform cbuffer {
	mat4 ModelViewProjectionMatrix;
	mat4 ViewMatrix;
	mat4 ModelUVLightmapMatrix;   // MOD (01.12.): Pfuetzenkarte (Lage wie die Lichtkarte)
	vec4 modWet;                  // MOD (01.12.): x Naesse, y Pfuetzen, z Zeit, w Regenstaerke
};

layout(location = 0) in vec4 vertex;
layout(location = 3) in vec3 vertexNormal;

layout(location = 0) out vec3 viewNormal;
layout(location = 1) out vec2 uvLightmap;
layout(location = 2) out vec3 posModelSpace;

void main()
{
	vec4 position = ModelViewProjectionMatrix * vertex;
	gl_Position = position;
	gl_Position.y *= -1.;
	gl_Position.z = (gl_Position.z + gl_Position.w) / 2.0;

	viewNormal = mat3(ViewMatrix) * vertexNormal;
	uvLightmap = (ModelUVLightmapMatrix * vertex).xy;
	posModelSpace = vertex.xyz;
}
