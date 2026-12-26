#version 460
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"

// Adds soft droplets to the foam channel of the thickness target.
layout(set = 0, binding = 4) uniform sampler2D sceneDepth;
layout(set = 0, binding = 5) uniform sampler2D oceanDepth;
layout(push_constant) uniform Push { FrameRef frame; } pc;

layout(location = 0) in vec2 inCorner;
layout(location = 1) in float inAlpha;
layout(location = 2) in float inLinearDepth;
layout(location = 3) in float inMist;
layout(location = 0) out vec2 outThicknessFoam;

void main() {
    float falloff = 1.0 - dot(inCorner, inCorner);
    if (falloff <= 0.0) discard;
    ivec2 px = ivec2(gl_FragCoord.xy);
    if (linearizeDepth(texelFetch(sceneDepth, px, 0).r, pc.frame.f.projParams.x) < inLinearDepth) discard;
    float water = texelFetch(oceanDepth, px, 0).r;
    if (water > 0.0 && water < inLinearDepth) discard;
    float density = falloff;
    if (inMist > 0.0) { // no visible sprite outline: soft edge, broken up by noise
        float n = valueNoise(inCorner * 1.7 + inMist) * 0.65 + valueNoise(inCorner * 4.3 - inMist) * 0.35;
        density = falloff * falloff * smoothstep(0.25, 0.8, n);
    }
    outThicknessFoam = vec2(0.0, 0.05 * inAlpha * density);
}
