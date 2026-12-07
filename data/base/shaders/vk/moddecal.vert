#version 450
// MOD (07.12.): Boden-Decals wie Supreme Commander (siehe ../moddecal.frag)

layout(std140, set = 0, binding = 0) uniform cbuffer {
	mat4 ModelViewProjectionMatrix;
	mat4 ModelViewMatrix;
	vec4 sunDir;
	vec4 params;
};

layout(location = 0) in vec4 vertex;
layout(location = 1) in vec2 vertexTexCoord;

layout(location = 0) out vec2 uv;
layout(location = 1) out vec3 posWorld;
layout(location = 2) out vec3 posViewSpace;

void main()
{
	uv = vertexTexCoord;
	posWorld = vertex.xyz;
	gl_Position = ModelViewProjectionMatrix * vertex;
	posViewSpace = (ModelViewMatrix * vertex).xyz;
	gl_Position.y *= -1.;
	gl_Position.z = (gl_Position.z + gl_Position.w) / 2.0;
}
