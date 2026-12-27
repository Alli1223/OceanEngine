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
    vec4 params;   // x random, y colour / stride / wing beat strength (>= 2: floats), z lamp brightness / wing colour, w phase
};
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer InstanceBuffer { Instance i[]; };

const uint kMatStandard = 0u, kMatFoliage = 1u, kMatLamp = 2u, kMatFlame = 3u, kMatWing = 4u, kMatFish = 5u, kMatGlow = 6u, kMatLeg = 7u, kMatSail = 8u, kMatCloth = 9u, kMatWood = 10u, kMatSmoke = 11u, kMatBilge = 12u, kMatHouseWall = 13u, kMatHouseTrim = 14u, kMatTurning = 15u;

layout(push_constant) uniform Push {
    FrameRef frame;
    VertexBuffer vertices;
    InstanceBuffer instances;
    uint cascade; // shadow passes
    uint pad;
} pc;

vec3 quatRotate(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }

// How far forward an arm is raised; side = -1 is the right one. Postures: VillageLife.hpp
float armAngle(int posture, float side, float phase, float stride) {
    bool right = side < 0.0;
    switch (posture) {
    case 0: return -side * sin(phase) * stride * 0.9;
    case 1: return 1.25 + 0.10 * side * sin(phase); // both hands at work, or carrying
    case 2: return 0.62; // in the lap
    case 3: return right ? mix(0.95, 1.75, smoothstep(0.75, 1.0, sin(phase * 0.5))) : 0.60; // a sip now and then
    case 4: return right ? 2.75 + 0.22 * sin(phase * 4.0) : 0.05;
    case 5: return 0.95 + 0.22 * sin(phase * 1.5); // sweeping
    case 6: return right ? 1.05 + 0.03 * sin(phase) : 0.12 - sin(phase) * stride * 0.6;
    case 8: return 0.08; // asleep
    default: return 0.35 + 0.55 * max(sin(phase * 0.7 + 1.9 * side), 0.0); // talking with their hands
    }
}
bool isSeated(int posture, float stride) { return posture == 2 || posture == 3 || (posture == 6 && stride < 0.0); }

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
    } else if (abs(vtx.sway) > 5.0 && (material == kMatLeg || material == kMatCloth)) {
        // Arms: sway = +-(10 + distance below the shoulder). They swing against the legs, or are
        // held the way the posture (floor of params.x) wants it.
        float below = abs(vtx.sway) - 10.0, side = sign(vtx.sway);
        float angle = armAngle(int(inst.params.x), side, phase, inst.params.y);
        float c = cos(angle), s = sin(angle);
        p.yz = vec2(p.y + below - below * c + p.z * s, below * s + p.z * c);
        n.yz = vec2(n.y * c + n.z * s, n.z * c - n.y * s);
    } else if (material == kMatLeg && vtx.sway == 3.0) { // eyes: shut, or blinking now and then
        const float kEye = 1.357;
        float blink = fract(t * 0.21 + inst.params.z * 7.31) < 0.028 ? 0.12 : 1.0;
        p.y = kEye + (p.y - kEye) * (int(inst.params.x) == 8 ? 0.12 : blink);
    } else if (material == kMatLeg && isSeated(int(inst.params.x), inst.params.y)) {
        // Sitting: thighs forward from the hip, shins hanging from the knee
        const float kHip = 0.62, kKnee = 0.36;
        if (p.y > kKnee) {
            float bend = smoothstep(kHip + 0.04, kHip - 0.08, p.y);
            vec3 along = vec3(p.x, kHip - 0.02 + p.z, kHip - p.y);
            p = mix(p, along, bend);
            n = normalize(mix(n, vec3(n.x, n.z, -n.y), bend));
        } else {
            p.yz += vec2(kHip - 0.02 - kKnee, kHip - kKnee);
        }
    } else if (material == kMatLeg) {
        p.z += sin(phase) * vtx.sway * inst.params.y;
    } else if (material == kMatSail) {
        p.y *= max(inst.params.y, 0.03);
        p.z = p.z * inst.params.z + (0.05 * sin(t * 5.0 + p.x * 1.7 + p.y * 1.3) + 0.16 * inst.params.w * sin(t * 11.0 + p.x * 2.3 + p.y * 1.9)) * vtx.sway * inst.params.y;
    } else if (material == kMatTurning) {
        float a = t * 0.45 + phase, c = cos(a), s = sin(a);
        p.xy = vec2(c * p.x - s * (p.y - vtx.sway), s * p.x + c * (p.y - vtx.sway) + vtx.sway);
        n.xy = vec2(c * n.x - s * n.y, s * n.x + c * n.y);
    } else if (material == kMatFish) {
        p.x += sin(t * 11.0 + phase - p.z * 14.0) * vtx.sway * vtx.sway * 0.09;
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
