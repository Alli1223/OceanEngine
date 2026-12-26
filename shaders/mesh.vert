#version 460
#extension GL_GOOGLE_include_directive : require
#include "mesh.glsl"
#include "scene.glsl"
#include "hull.glsl"

layout(location = 0) out vec3 outWorldPos;
layout(location = 1) out vec3 outNormal;
layout(location = 2) out vec3 outColor;
layout(location = 3) flat out uint outMaterial;
layout(location = 4) flat out vec4 outParams;
layout(location = 5) out vec3 outLocalPos;
layout(location = 6) flat out float outGrain;

// Water in the hull. params: x, z = where it ends aft and forward, w = its height in the middle.
// It stays level as she rolls, mostly, and reaches to between the lining and the skin.
vec3 bilgeWater(vec3 p, Instance inst, FrameData f, out vec3 local, out vec3 normal) {
    uint hull = 0u;
    float nearest = 1e9;
    for (uint i = 0u; i < f.counts.z; ++i) {
        float d = distance(f.hulls.h[i].position.xyz, inst.positionScale.xyz);
        if (d < nearest) nearest = d, hull = i;
    }
    vec4 q = inst.rotation;
    vec3 up = quatRotate(vec4(-q.xyz, q.w), vec3(0.0, 1.0, 0.0));
    vec2 slope = -0.85 * clamp(up.xz / max(up.y, 0.4), -0.5, 0.5);
    float t = f.cameraPos.w, z = mix(inst.params.x, inst.params.z, p.z);
    float y = inst.params.w + slope.y * (z - 0.5 * (inst.params.x + inst.params.z));
    float width = nearest < 1.0 ? max(hullHalfWidth(f.hulls.h[hull], z, y) - 0.13, 0.0) : 0.0; // she is awash: the sea does it
    float x = p.x * width;
    y += slope.x * x + 0.018 * sin(1.9 * x + 2.3 * t) + 0.022 * sin(1.3 * z - 1.7 * t + 0.8 * x);
    normal = quatRotate(q, normalize(vec3(-slope.x - 0.05 * cos(1.9 * x + 2.3 * t), 1.0, -slope.y - 0.045 * cos(1.3 * z - 1.7 * t + 0.8 * x))));
    local = vec3(x, y, z);
    return inst.positionScale.xyz + quatRotate(q, local);
}

void main() {
    FrameData f = pc.frame.f;
    MeshVertex vtx = pc.vertices.v[gl_VertexIndex];
    Instance inst = pc.instances.i[gl_InstanceIndex];
    vec3 normal;
    vec3 world = animatedWorldPosition(vtx, inst, f, normal);
    outWorldPos = world;
    outNormal = normal;
    outColor = srgbToLinear(unpackUnorm4x8(vtx.color).rgb);
    outMaterial = vtx.color >> 24u;
    outParams = inst.params;
    outLocalPos = vtx.position;
    outGrain = vtx.sway;
    if (outMaterial == kMatBilge) {
        world = bilgeWater(vtx.position, inst, f, outLocalPos, outNormal);
        outWorldPos = world;
    }
    gl_Position = f.viewProj * vec4(world, 1.0);
}
