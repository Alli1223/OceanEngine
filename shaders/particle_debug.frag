#version 460
#extension GL_GOOGLE_include_directive : require
#include "fluid_sprite.glsl"

// Debug view: every particle as a lit sphere coloured by speed (blue -> white)
// with foam in yellow and spray in red.
layout(location = 0) in vec2 inCorner;
layout(location = 1) in vec3 inViewCenter;
layout(location = 2) in float inRadius;
layout(location = 3) in float inFoam;
layout(location = 4) in float inSpray;
layout(location = 5) in vec3 inVelocity;
layout(location = 0) out vec4 outColor;
layout(depth_greater) out float gl_FragDepth;

void main() {
    float r2 = dot(inCorner, inCorner);
    if (r2 > 1.0) discard;
    vec3 nView = vec3(inCorner, sqrt(1.0 - r2));
    vec3 viewPos = inViewCenter + nView * inRadius;
    gl_FragDepth = pc.frame.f.projParams.x / -viewPos.z;

    FrameData f = pc.frame.f;
    vec3 N = normalize((f.invView * vec4(nView, 0.0)).xyz);
    float speed = length(inVelocity);
    vec3 base = mix(vec3(0.05, 0.25, 0.8), vec3(0.9, 0.95, 1.0), clamp(speed / 4.0, 0.0, 1.0));
    base = mix(base, vec3(1.0, 0.85, 0.2), clamp(inFoam * 2.0, 0.0, 1.0));
    base = mix(base, vec3(1.0, 0.2, 0.1), inSpray);
    vec3 light = f.lightColor.rgb * max(dot(N, f.lightDir.xyz), 0.0) + f.ambient.a.skyUp.rgb;
    outColor = vec4(base * light, 1.0);
}
