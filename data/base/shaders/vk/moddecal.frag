#version 450
// MOD (07.12.): Boden-Decals wie Supreme Commander (siehe ../moddecal.frag)

layout(std140, set = 0, binding = 0) uniform cbuffer {
	mat4 ModelViewProjectionMatrix;
	mat4 ModelViewMatrix;
	vec4 sunDir;
	vec4 params;
};

layout(set = 1, binding = 0) uniform sampler2D tex;
layout(set = 1, binding = 1) uniform sampler2D tex1;

layout(location = 0) in vec2 uv;
layout(location = 1) in vec3 posWorld;
layout(location = 2) in vec3 posViewSpace;
layout(location = 0) out vec4 FragColor;

#include "moddecal_common.glsl"

void main()
{
	FragColor = modDecalShade(texture(tex, uv), texture(tex1, uv).xyz, uv, posWorld, posViewSpace);
}
