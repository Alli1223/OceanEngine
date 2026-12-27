#version 460
#extension GL_GOOGLE_include_directive : require
#include "ui.glsl"

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outColor;
layout(location = 2) flat out uint outShape;

void main() {
    UiVertex v = pc.vertices.v[gl_VertexIndex];
    outUv = v.uv;
    outColor = unpackUnorm4x8(v.color);
    outShape = v.shape;
    gl_Position = vec4(v.position / pc.screen * 2.0 - 1.0, 0.0, 1.0);
}
