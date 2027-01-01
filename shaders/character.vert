#version 460
#extension GL_GOOGLE_include_directive : require
#include "character.glsl"

layout(location = 0) out vec3 outWorldPos;
layout(location = 1) out vec3 outNormal;
layout(location = 2) out vec3 outBindPos;
layout(location = 3) out vec3 outBindNormal;
layout(location = 4) out vec2 outShade; // and blush
layout(location = 5) flat out uvec3 outKind; // body, paint, weave
layout(location = 6) flat out vec4 outFace;  // where the eyes look, how far they are shut, brows up (1) or drawn together (-1)

vec3 axisOf(uint body, uint joint, uint k) { // where a bone's own x, y or z points
    return normalize(vec3(pc.bodies.b[body].joints[3u * joint][k], pc.bodies.b[body].joints[3u * joint + 1u][k], pc.bodies.b[body].joints[3u * joint + 2u][k]));
}
vec4 faceOf(uint body) { // the bones of the face against that of the head; see solve() in characters/Rig.cpp
    vec3 x = axisOf(body, kJointHead, 0u), y = axisOf(body, kJointHead, 1u);
    vec3 eye = axisOf(body, kJointEye, 2u), lid = axisOf(body, kJointLid, 2u), brow = axisOf(body, kJointBrow, 0u);
    vec2 gaze = vec2(dot(eye, x), dot(eye, y));
    float shut = (asin(clamp(-dot(lid, y), -1.0, 1.0)) + 0.35 * gaze.y) / radians(62.0);
    float brows = asin(clamp(dot(brow, y), -1.0, 1.0));
    return vec4(gaze, clamp(shut, 0.0, 1.0), clamp(brows / radians(brows > 0.0 ? 9.0 : 16.0), -1.0, 1.0));
}

void main() {
    FrameData f = pc.frame.f;
    CharacterVertex v = pc.vertices.v[gl_VertexIndex];
    uint body = pc.order.i[gl_InstanceIndex];
    outBindPos = v.position;
    outBindNormal = unpackNormal(v.normal);
    outWorldPos = skinned(v, body, outBindNormal, outNormal);
    outShade = vec2(float((v.paint >> 8u) & 0xffu) / 128.0, float(v.paint >> 24u) / 255.0);
    outKind = uvec3(body, v.paint & 0xffu, (v.paint >> 16u) & 0xffu);
    outFace = outKind.z == kWeaveSkin ? faceOf(body) : vec4(0.0);
    gl_Position = f.viewProj * vec4(outWorldPos, 1.0);
}
