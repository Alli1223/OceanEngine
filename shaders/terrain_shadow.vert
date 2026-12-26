#version 460
#extension GL_GOOGLE_include_directive : require
#include "frame.glsl"

layout(push_constant) uniform Push {
    FrameRef frame;
    Vec4Buffer vertices;
    uint cascade;
} pc;

void main() {
    vec3 pos = pc.vertices.data[gl_VertexIndex * 2].xyz;
    gl_Position = pc.frame.f.shadowMatrices[pc.cascade] * vec4(pos, 1.0);
}
