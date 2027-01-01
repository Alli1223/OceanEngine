// Instanced procedural meshes (vegetation, props, animals). Must match
// MeshVertex (world/ProceduralMeshes.hpp) and PropInstance (world/Props.hpp).
#ifndef MESH_GLSL
#define MESH_GLSL

#include "frame.glsl"

struct MeshVertex {
    vec3 position;
    float sway;
    vec3 normal;
    uint color; // sRGB rgb + material in alpha
};
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer VertexBuffer { MeshVertex v[]; };

struct Instance {
    vec4 positionScale;
    vec4 rotation; // quaternion
    vec4 params;   // x random, y colour / stride / wing beat strength (>= 2: floats), z lamp brightness / wing colour, w phase. Sails: w = flutter + a whole number for their colours. y < 0: painted (mesh.frag)
};
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer InstanceBuffer { Instance i[]; };

const uint kMatStandard = 0u, kMatFoliage = 1u, kMatLamp = 2u, kMatFlame = 3u, kMatWing = 4u, kMatFish = 5u, kMatGlow = 6u, kMatLeg = 7u, kMatSail = 8u, kMatMetal = 9u, kMatWood = 10u, kMatSmoke = 11u, kMatBilge = 12u, kMatHouseWall = 13u, kMatHouseTrim = 14u, kMatTurning = 15u, kMatCreature = 16u, kMatBending = 17u, kMatStrand = 18u, kMatPoolBed = 19u, kMatTender = 20u, kMatPaper = 21u, kMatLantern = 22u, kMatFluke = 23u;
const float kPoolWater = 0.37; // world/RockPool.hpp

layout(push_constant) uniform Push {
    FrameRef frame;
    VertexBuffer vertices;
    InstanceBuffer instances;
    uint cascade; // shadow passes
    uint pad;
} pc;

vec3 quatRotate(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }

// Animated world-space vertex. Local-space animation (wings, fins, flames)
// happens before the instance transform; wind is applied in world space.
vec3 animatedWorldPosition(MeshVertex vtx, Instance inst, FrameData f, out vec3 worldNormal) {
    uint material = vtx.color >> 24u;
    float t = f.cameraPos.w;
    float phase = inst.params.w;
    vec3 p = vtx.position, n = vtx.normal;
    if (material == kMatWing) {
        float flap = sin(phase) * inst.params.y + 0.15; // the CPU advances the phase
        p.y += sin(flap) * abs(vtx.sway) * 1.1;
        p.x *= 1.0 - 0.2 * abs(sin(flap));
    } else if (material == kMatLeg) {
        p.z += sin(phase) * vtx.sway * inst.params.y;
    } else if (material == kMatSail) {
        p.y *= max(inst.params.y, 0.03);
        p.z = p.z * inst.params.z + (0.05 * sin(t * 5.0 + p.x * 1.7 + p.y * 1.3) + 0.16 * fract(inst.params.w) * sin(t * 11.0 + p.x * 2.3 + p.y * 1.9)) * vtx.sway * inst.params.y;
    } else if (material == kMatTurning) {
        float a = t * 0.45 + phase, c = cos(a), s = sin(a);
        p.xy = vec2(c * p.x - s * (p.y - vtx.sway), s * p.x + c * (p.y - vtx.sway) + vtx.sway);
        n.xy = vec2(c * n.x - s * n.y, s * n.x + c * n.y);
    } else if (material == kMatFish) {
        p.x += sin(t * 11.0 + phase - p.z * 14.0) * vtx.sway * vtx.sway * 0.09;
    } else if (material == kMatCreature) { // hangs still, swims or flops
        p.x += sin(phase - p.z * 7.0) * vtx.sway * vtx.sway * 0.16 * inst.params.y;
    } else if (material == kMatFluke) { // whales and dolphins
        p.y += sin(phase + 1.6 * vtx.sway) * vtx.sway * vtx.sway * inst.params.y - inst.params.z * p.z * p.z;
    } else if (material == kMatBending) { // rodTip() in fishing/FishingView.cpp does the same
        float bend = inst.params.y, s = vtx.sway * vtx.sway;
        p.y -= bend * s;
        p.z -= 0.25 * bend * bend * s;
    } else if (material == kMatTender) { // to and fro in the swell of the pool
        vec3 at = inst.positionScale.xyz + p;
        float s = vtx.sway * vtx.sway;
        p.x += s * (0.020 * sin(t * 1.4 + 4.0 * at.x + 2.0 * at.z + phase) + 0.007 * sin(t * 3.1 + 9.0 * at.z));
        p.z += s * (0.020 * cos(t * 1.1 + 3.0 * at.z - 2.0 * at.x + phase) + 0.007 * sin(t * 2.7 + 8.0 * at.x));
    } else if (material == kMatStrand) {
        p.z *= inst.params.z;
    } else if (material == kMatFlame) {
        float flick = sin(t * 13.0 + phase + p.y * 6.0) * 0.5 + sin(t * 21.0 + phase * 1.7) * 0.5;
        p.xz *= 1.0 + 0.18 * flick * vtx.sway;
        p.y *= 1.0 + 0.15 * sin(t * 9.0 + phase) * vtx.sway;
    }
    float scale = inst.positionScale.w;
    if (material == kMatSmoke) { // puffs swell, drift off with the wind and thin out
        float age = fract(t * 0.075 + phase + vtx.sway), wander = phase * 7.0 + vtx.sway * 40.0;
        float size = (0.55 + 1.5 * age) * smoothstep(0.0, 0.05, age) * (1.0 - smoothstep(0.45, 1.0, age));
        vec3 climb = vec3(0.30 * sin(wander + age * 5.0), 5.0 * age, 0.30 * cos(wander * 1.3 + age * 4.0));
        worldNormal = n;
        return inst.positionScale.xyz + scale * (p * size + climb) + vec3(f.wind.x, 0.0, f.wind.y) * (f.wind.z * 1.3 * age * age + 0.5 * age);
    }
    vec3 world = inst.positionScale.xyz + quatRotate(inst.rotation, p * scale);
    worldNormal = quatRotate(inst.rotation, n);
    if (inst.params.y >= 2.0) { // moored boats ride the (sheltered) waves
        WaveSample ws = sampleWaves(f.waves, uint(f.oceanParams.y), inst.positionScale.xz, f.oceanParams.x, 2.5, 3.0, vec2(0.3, 0.0), f.waves.w[0].b.z);
        vec2 slope = clamp(-normalize(cross(ws.tz, ws.tx)).xz, -0.15, 0.15) + 0.02 * vec2(sin(t * 0.9 + phase), cos(t * 0.7 + phase));
        vec3 local = world - inst.positionScale.xyz;
        world.y += f.fogParams.z + ws.displacement.y + dot(local.xz, slope);
        world.xz -= slope * local.y; // masts sway
    }

    if ((material == kMatFoliage || material == kMatStandard) && vtx.sway > 0.0) {
        // Wind: slow sway plus gusts travelling across the island, and leaf flutter.
        vec2 dir = f.wind.xy;
        float strength = f.wind.z;
        float gust = sin(dot(world.xz, dir) * 0.08 - t * 1.3 + f.wind.w) * 0.5 + 0.5;
        float sway = sin(t * 1.6 + phase + world.x * 0.07) * 0.35 + gust * 0.8;
        vec3 bend = vec3(dir.x, 0.0, dir.y) * (sway * strength * vtx.sway * 0.12 * scale);
        float flutter = material == kMatFoliage ? sin(t * 9.0 + dot(world, vec3(3.1, 2.3, 1.7))) * 0.025 * strength * vtx.sway : 0.0;
        world += bend + vec3(0.0, flutter - length(bend) * 0.15, 0.0);
    }
    return world;
}

#endif
