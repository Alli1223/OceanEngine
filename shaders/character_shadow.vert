#version 460
#extension GL_GOOGLE_include_directive : require
#include "character.glsl"

void main() {
    CharacterVertex v = pc.vertices.v[gl_VertexIndex];
    vec3 normal;
    gl_Position = pc.frame.f.shadowMatrices[pc.cascade] * vec4(skinned(v, pc.order.i[gl_InstanceIndex], vec3(0.0, 1.0, 0.0), normal), 1.0);
}
