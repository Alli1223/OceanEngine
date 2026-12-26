#version 460
#extension GL_GOOGLE_include_directive : require
#include "fluid_sprite.glsl"

// Accumulates (additively) how much water and foam each pixel looks through.
layout(set = 0, binding = 0) uniform sampler2D sceneDepth;

layout(location = 0) in vec2 inCorner;
layout(location = 1) in vec3 inViewCenter;
layout(location = 2) in float inRadius;
layout(location = 3) in float inFoam;
layout(location = 4) in float inSpray;
layout(location = 0) out vec2 outThicknessFoam;

void main() {
    float r2 = dot(inCorner, inCorner);
    if (r2 > 1.0) discard;
    float nz = sqrt(1.0 - r2);
    vec3 viewPos = inViewCenter + vec3(inCorner * inRadius, nz * inRadius);
    float depth = pc.frame.f.projParams.x / -viewPos.z;
    if (texelFetch(sceneDepth, ivec2(gl_FragCoord.xy), 0).r > depth) discard; // behind terrain

    float t = 2.0 * nz * inRadius;
    outThicknessFoam = vec2(t * (1.0 - inSpray), t * max(inFoam, inSpray * 0.35));
}
