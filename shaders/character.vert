#version 460
#extension GL_GOOGLE_include_directive : require
#include "character.glsl"

layout(location = 0) out vec3 outWorldPos;
layout(location = 1) out vec3 outNormal;
layout(location = 2) out vec3 outBindPos;
layout(location = 3) out vec3 outBindNormal;
layout(location = 4) out vec2 outShade; // and blush
layout(location = 5) flat out uvec3 outKind; // body, paint, weave

void main() {
    FrameData f = pc.frame.f;
    CharacterVertex v = pc.vertices.v[gl_VertexIndex];
    uint body = pc.order.i[gl_InstanceIndex];
    outBindPos = v.position;
    outBindNormal = unpackNormal(v.normal);
    outWorldPos = skinned(v, body, outBindNormal, outNormal);
    outShade = vec2(float((v.paint >> 8u) & 0xffu) / 128.0, float(v.paint >> 24u) / 255.0);
    outKind = uvec3(body, v.paint & 0xffu, (v.paint >> 16u) & 0xffu);
    gl_Position = f.viewProj * vec4(outWorldPos, 1.0);
}
