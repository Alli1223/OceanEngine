#version 460
#extension GL_GOOGLE_include_directive : require
#include "fluid_sprite.glsl"

// One camera-facing quad per particle (instanced triangle strip).
layout(location = 0) out vec2 outCorner;
layout(location = 1) out vec3 outViewCenter;
layout(location = 2) out float outRadius;
layout(location = 3) out float outFoam;
layout(location = 4) out float outSpray;
layout(location = 5) out vec3 outVelocity;

const vec2 kCorners[4] = vec2[](vec2(-1, -1), vec2(1, -1), vec2(-1, 1), vec2(1, 1));

void main() {
    vec4 p = pc.positions.data[gl_InstanceIndex];
    vec4 v = pc.velocities.data[gl_InstanceIndex];
    // Isolated particles (low density) are spray: drawn as foam, not as surface.
    float spray = (p.w < pc.frame.f.fluidParams.z && dot(v.xyz, v.xyz) > 1.5) ? 1.0 : 0.0;
    float radius = pc.frame.f.fluidParams.x * (spray > 0.5 && pc.mode != 2u ? 0.6 : 1.0);

    vec2 corner = kCorners[gl_VertexIndex];
    vec3 viewCenter = (pc.frame.f.view * vec4(p.xyz, 1.0)).xyz;
    gl_Position = pc.frame.f.proj * vec4(viewCenter + vec3(corner * radius, 0.0), 1.0);
    if (pc.mode == 1u && spray > 0.5) gl_Position = vec4(0.0, 0.0, -1.0, 1.0); // clipped
    // Spray in the band where the particle water fades into the open ocean comes
    // from the domain moving (walls disappearing), not from breaking waves.
    FrameData f = pc.frame.f;
    vec2 toEdge = min(p.xz - f.simRegionMin.xz, f.simRegionMax.xz - p.xz);
    if (spray > 0.5 && pc.mode != 2u && min(toEdge.x, toEdge.y) < f.simRegionMin.w)
        gl_Position = vec4(0.0, 0.0, -1.0, 1.0);

    outCorner = corner;
    outViewCenter = viewCenter;
    outRadius = radius;
    outFoam = v.w;
    outSpray = spray;
    outVelocity = v.xyz;
}
