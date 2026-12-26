#version 460
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"

layout(set = 0, binding = 4) uniform sampler2D sceneDepth;
layout(set = 0, binding = 5) uniform sampler2D oceanDepth;
layout(push_constant) uniform Push { FrameRef frame; } pc;
layout(location = 0) in float inAcross;
layout(location = 1) in float inAlpha;
layout(location = 2) in float inLinearDepth;
layout(location = 0) out vec4 outColor;

void main() {
    FrameData f = pc.frame.f;
    ivec2 px = ivec2(gl_FragCoord.xy);
    if (linearizeDepth(texelFetch(sceneDepth, px, 0).r, f.projParams.x) < inLinearDepth) discard;
    float water = texelFetch(oceanDepth, px, 0).r;
    if (water > 0.0 && water < inLinearDepth) discard;
    AmbientData a = f.ambient.a;
    vec3 light = (a.skyUp.rgb + a.skyHorizon.rgb) * 0.85 + mainLight(f) * 0.15;
    // Drops flash up as they fall past a lantern.
    vec3 P = (f.invView * vec4(viewPositionFromDepth(gl_FragCoord.xy * f.resolution.zw, inLinearDepth, f.projParams), 1.0)).xyz;
    light += pointLightsDiffuse(P, vec3(0, 1, 0), f, 1.0) * 0.6;
    outColor = vec4(light, inAlpha * (1.0 - inAcross * inAcross));
}
