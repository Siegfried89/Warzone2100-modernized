// Version directive is set by Warzone when loading the shader.
// MOD (07.12., Nutzer "den Decals-Teil wie Supreme Commander - DER laesst es so fantastisch aussehen"): Boden-Decals (moddecals.cpp)

layout(std140) uniform cbuffer {
	mat4 ModelViewProjectionMatrix;
	mat4 ModelViewMatrix;
	vec4 sunDir;     // xyz = Richtung zur Sonne (Anzeige-Koordinaten), w = Relief-Staerke
	vec4 params;     // x = Ausblend-Beginn, y = Ausblend-Ende (Blickabstand), z = Deckkraft, w = linearLighting
};

#if (!defined(GL_ES) && (__VERSION__ >= 130)) || (defined(GL_ES) && (__VERSION__ >= 300))
in vec4 vertex;
in vec2 vertexTexCoord;
out vec2 uv;
out vec3 posWorld;
out vec3 posViewSpace;
#else
attribute vec4 vertex;
attribute vec2 vertexTexCoord;
varying vec2 uv;
varying vec3 posWorld;
varying vec3 posViewSpace;
#endif

void main()
{
	uv = vertexTexCoord;
	posWorld = vertex.xyz;
	gl_Position = ModelViewProjectionMatrix * vertex;
	posViewSpace = (ModelViewMatrix * vertex).xyz;
}
