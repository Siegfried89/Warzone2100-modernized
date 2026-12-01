// Version directive is set by Warzone when loading the shader
// (This shader supports GLSL 1.20 - 1.50 core.)

layout(std140) uniform cbuffer {
	mat4 ModelViewProjectionMatrix;
	mat4 ViewMatrix;
	mat4 ModelUVLightmapMatrix;   // MOD (01.12.): Pfuetzenkarte (Lage wie die Lichtkarte)
	vec4 modWet;                  // MOD (01.12.): x Naesse, y Pfuetzen, z Zeit, w Regenstaerke
};

#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
in vec4 vertex;
in vec3 vertexNormal;
out vec3 viewNormal;
out vec2 uvLightmap;
out vec3 posModelSpace;
#else
attribute vec4 vertex;
attribute vec3 vertexNormal;
varying vec3 viewNormal;
varying vec2 uvLightmap;
varying vec3 posModelSpace;
#endif

void main()
{
	vec4 position = ModelViewProjectionMatrix * vertex;
	gl_Position = position;
	viewNormal = mat3(ViewMatrix) * vertexNormal;
	uvLightmap = (ModelUVLightmapMatrix * vertex).xy;
	posModelSpace = vertex.xyz;
}
