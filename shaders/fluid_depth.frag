#version 460
#extension GL_GOOGLE_include_directive : require
#include "fluid_sprite.glsl"

// Nearest fluid surface as positive linear view depth (spheres, not quads).
layout(set = 0, binding = 0) uniform sampler2D sceneDepth;

layout(location = 0) in vec2 inCorner;
layout(location = 1) in vec3 inViewCenter;
layout(location = 2) in float inRadius;
layout(location = 0) out float outLinearDepth;

// Sphere surfaces are always nearer than the quad, i.e. larger in reverse-Z, which
// keeps early depth rejection working despite writing gl_FragDepth.
layout(depth_greater) out float gl_FragDepth;

void main() {
    float r2 = dot(inCorner, inCorner);
    if (r2 > 1.0) discard;
    vec3 viewPos = inViewCenter + vec3(inCorner * inRadius, sqrt(1.0 - r2) * inRadius);
    float depth = pc.frame.f.projParams.x / -viewPos.z;
    if (texelFetch(sceneDepth, ivec2(gl_FragCoord.xy), 0).r > depth) discard;
    gl_FragDepth = depth;
    outLinearDepth = -viewPos.z;
}
