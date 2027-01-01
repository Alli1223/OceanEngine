// People: skinned meshes, many bodies to a draw. Must match CharacterVertex
// (characters/PartBuilder.hpp) and Body (render/CharacterRenderer.cpp).
#ifndef CHARACTER_GLSL
#define CHARACTER_GLSL

#include "frame.glsl"

struct CharacterVertex {
    vec3 position;
    uint normal;  // octahedral
    uint paint;   // Paint, shade, Weave, blush
    uint joints;
    uint weights;
    uint pad;
};
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer CharacterVertices { CharacterVertex v[]; };

struct Body {
    vec4 originScale;
    vec4 rotation; // quaternion
    vec4 extra;    // x seed
    vec4 paints[16];
    vec4 joints[36 * 3]; // three rows of a matrix each
};
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer Bodies { Body b[]; };
layout(buffer_reference, std430, buffer_reference_align = 4) readonly buffer Order { uint i[]; }; // which body an instance is

layout(push_constant) uniform Push {
    FrameRef frame;
    CharacterVertices vertices;
    Bodies bodies;
    Order order;
    uint cascade;
    uint pad;
} pc;

const uint kPaintSkin = 0u, kPaintHair = 1u, kPaintWhite = 8u, kPaintInk = 9u, kPaintIris = 12u;
const uint kJointHead = 4u, kJointEye = 5u, kJointLid = 7u, kJointBrow = 9u; // characters/Skeleton.hpp
const uint kWeavePlain = 0u, kWeaveSkin = 1u, kWeaveHair = 2u, kWeaveCloth = 3u, kWeaveStripes = 4u, kWeaveKnit = 5u, kWeaveLeather = 6u, kWeaveMetal = 7u, kWeaveStraw = 9u, kWeaveChecks = 10u;

vec3 turnBy(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }

vec3 unpackNormal(uint packed) {
    vec2 e = unpackSnorm2x16(packed);
    vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
    if (n.z < 0.0) n.xy = (1.0 - abs(n.yx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
    return normalize(n);
}

vec3 skinned(CharacterVertex v, uint body, vec3 n, out vec3 normal) {
    vec4 w = unpackUnorm4x8(v.weights);
    vec4 r0 = vec4(0.0), r1 = vec4(0.0), r2 = vec4(0.0);
    for (uint k = 0u; k < 4u; ++k) {
        if (w[k] <= 0.0) continue;
        uint j = 3u * ((v.joints >> (8u * k)) & 0xffu);
        r0 += w[k] * pc.bodies.b[body].joints[j], r1 += w[k] * pc.bodies.b[body].joints[j + 1u], r2 += w[k] * pc.bodies.b[body].joints[j + 2u];
    }
    vec4 p = vec4(v.position, 1.0), q = pc.bodies.b[body].rotation, at = pc.bodies.b[body].originScale;
    normal = normalize(turnBy(q, vec3(dot(r0.xyz, n), dot(r1.xyz, n), dot(r2.xyz, n))));
    return at.xyz + turnBy(q, vec3(dot(r0, p), dot(r1, p), dot(r2, p)) * at.w);
}

#endif
