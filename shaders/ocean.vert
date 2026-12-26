#version 460
#extension GL_GOOGLE_include_directive : require
#include "ocean_surface.glsl"
#include "scene.glsl"
#include "surf.glsl"
#include "hull.glsl"

layout(location = 0) out vec2 outRestPos;  // undisplaced position (for per-pixel wave evaluation)
layout(location = 1) out vec3 outWorldPos;
layout(location = 2) out vec3 outFreePos;  // where the surface would be without boats

void main() {
    FrameData f = pc.frame.f;
    uint ring = uint(gl_VertexIndex) / (pc.segments + 1u);
    uint seg = uint(gl_VertexIndex) % (pc.segments + 1u);
    float r = pc.radiusScale * (pow(pc.growth, float(ring)) - 1.0);
    float a = float(seg) / float(pc.segments) * 6.2831853;
    vec2 x0 = pc.center + r * vec2(cos(a), sin(a));

    float seaLevel = f.fogParams.z;
    vec3 cam = f.cameraPos.xyz;
    float dist = length(vec3(x0.x, seaLevel, x0.y) - cam);
    float footprint = dist * 2.0 / (f.projParams.z * f.resolution.y);
    // Vertices only carry waves they can resolve (grid spacing grows with distance).
    float spacing = max(pc.radiusScale * pc.growth * (pc.growth - 1.0) * pow(pc.growth, float(ring)), 0.05);
    WaterSurface ws = sampleWater(x0, max(footprint, spacing * 0.5), f);
    vec3 world = vec3(x0.x, seaLevel, x0.y) + ws.displacement;

    outFreePos = world;
    world.y = hullDisplacedHeight(world, f);
    outRestPos = x0;
    outWorldPos = world;
    gl_Position = f.viewProj * vec4(world, 1.0);
}
