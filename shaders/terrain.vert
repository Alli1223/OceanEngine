#version 460
#extension GL_GOOGLE_include_directive : require
#include "frame.glsl"

layout(push_constant) uniform Push {
    FrameRef frame;
    Vec4Buffer vertices; // per vertex: position, normal
} pc;

layout(location = 0) out vec3 outWorldPos;
layout(location = 1) out vec3 outNormal;
layout(location = 2) out float outCover;
layout(location = 3) flat out uint outType;

void main() {
    vec4 position = pc.vertices.data[gl_VertexIndex * 2]; // w = island type
    vec4 normal = pc.vertices.data[gl_VertexIndex * 2 + 1]; // w = ground cover
    vec3 pos = position.xyz;
    outNormal = normal.xyz;
    outCover = normal.w;
    outType = uint(position.w + 0.5);
    outWorldPos = pos;
    gl_Position = pc.frame.f.viewProj * vec4(pos, 1.0);
}
