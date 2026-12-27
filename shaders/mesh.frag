#version 460
#extension GL_GOOGLE_include_directive : require
#include "mesh.glsl"
#include "scene.glsl"
#include "underwater.glsl"
#include "hull.glsl"

layout(location = 0) in vec3 inWorldPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec3 inColor;
layout(location = 3) flat in uint inMaterial;
layout(location = 4) flat in vec4 inParams;
layout(location = 5) in vec3 inLocalPos;
layout(location = 6) flat in float inGrain;
layout(location = 0) out vec4 outColor;

// Timber: long streaks and the dark lines of the year rings, drawn out along the plank.
vec3 woodGrain(vec3 color, vec3 p, float grain) {
    vec3 q = grain < 1.0 ? p.xyz : grain < 2.0 ? p.yzx : p.zxy; // x runs along the grain
    vec3 seed = fract(grain) * vec3(61.0, 37.0, 83.0);
    float pixel = length(fwidth(q));                          // detail fades before it can shimmer
    float bend = valueNoise3(vec3(q.x * 0.9, q.yz * 3.0) + seed) - 0.5;
    float rings = valueNoise3(vec3(q.x * 0.55, q.yz * 13.0 + 1.6 * bend) + seed.yzx);
    float line = 1.0 - smoothstep(0.03, 0.11, abs(fract(rings * 5.0) - 0.5));
    float fibre = valueNoise3(vec3(q.x * 5.0, q.yz * 95.0) + seed.zxy);
    float broad = valueNoise3(vec3(q.x * 0.45, q.yz * 2.2) + seed * 1.7); // sun-bleached and damp patches
    color *= 0.80 + 0.40 * broad;
    color *= 1.0 - 0.34 * line * (1.0 - smoothstep(0.008, 0.035, pixel));
    color *= 1.0 + 0.30 * (fibre - 0.5) * (1.0 - smoothstep(0.002, 0.009, pixel));
    return mix(color, vec3(dot(color, vec3(0.3, 0.55, 0.15))) * vec3(1.06, 1.0, 0.92), 0.22 * broad);
}

vec3 tintPalette(float t) {
    // Reef fish colours.
    vec3 a = vec3(0.9, 0.55, 0.15), b = vec3(0.25, 0.55, 0.9), c = vec3(0.95, 0.85, 0.3), d = vec3(0.8, 0.3, 0.5);
    return t < 0.25 ? a : t < 0.5 ? b : t < 0.75 ? c : d;
}

void main() {
    FrameData f = pc.frame.f;
    vec3 P = inWorldPos;
    vec3 N = normalize(inNormal);
    vec3 V = normalize(f.cameraPos.xyz - P);
    vec3 albedo = inColor * (0.85 + 0.3 * fract(inParams.x));
    if (inMaterial == kMatFish && inParams.y > 0.0) albedo = mix(albedo, albedo * tintPalette(fract(inParams.y)) * 2.0, 0.6);

    if (inMaterial == kMatWing && inParams.z > 0.0) albedo *= tintPalette(fract(inParams.z));

    if (inMaterial == kMatHouseWall) { // lime with a little earth in it, a different one on every house
        const vec3 kWash[7] = vec3[](vec3(1.0), vec3(1.10, 1.09, 1.10), vec3(1.05, 0.86, 0.62), vec3(1.0, 0.76, 0.66), vec3(0.78, 0.86, 0.72), vec3(0.72, 0.82, 0.90), vec3(0.86, 0.80, 0.74));
        albedo *= kWash[int(fract(inParams.y) * 6.999)];
    }
    if (inMaterial == kMatHouseTrim) {
        const vec3 kPaint[7] = vec3[](vec3(0.085, 0.13, 0.18), vec3(0.27, 0.085, 0.05), vec3(0.09, 0.17, 0.10), vec3(0.09, 0.20, 0.19), vec3(0.24, 0.15, 0.075), vec3(0.17, 0.10, 0.14), vec3(0.30, 0.29, 0.24));
        float shade = dot(albedo, vec3(0.3, 0.55, 0.15));
        vec3 paint = kPaint[int(fract(inParams.y * 7.0) * 6.999)];
        albedo = paint * clamp(shade / 0.15, 0.6, 1.2);
    }
    if (inMaterial == kMatWood) albedo = woodGrain(albedo, inLocalPos, inGrain);
    if (inMaterial == kMatCloth) {
        // Players: bright, so that crews can be told apart. Villagers (1 and up): what madder, woad, weld and walnut give.
        const vec3 kDyes[7] = vec3[](vec3(0.38, 0.13, 0.09), vec3(0.12, 0.20, 0.29), vec3(0.48, 0.34, 0.12), vec3(0.17, 0.23, 0.12), vec3(0.55, 0.47, 0.34), vec3(0.24, 0.15, 0.10), vec3(0.15, 0.27, 0.27));
        albedo *= inParams.z >= 1.0 ? kDyes[int(fract(inParams.z) * 6.999)] : 0.56 + 0.42 * cos(6.2831853 * (inParams.z + vec3(0.0, 0.33, 0.67)));
    }

    if (inMaterial == kMatBilge) { // like the sea outside: dark, with drifting lines of foam
        float t = f.cameraPos.w;
        float pattern = foamPattern(1.1 * inLocalPos.xz + vec2(0.12 * t, 0.07 * t));
        albedo = mix(inColor * (0.8 + 0.5 * pattern), vec3(0.42, 0.62, 0.62), 0.6 * smoothstep(0.76, 0.80, pattern));
    }

    if (inMaterial == kMatFlame) {
        float flick = 0.85 + 0.15 * sin(f.cameraPos.w * 17.0 + inParams.w + P.y * 9.0);
        outColor = vec4(inColor * 14.0 * flick, 1.0);
        return;
    }
    if (inMaterial == kMatGlow) {
        float pulse = 0.5 + 0.5 * sin(f.cameraPos.w * 3.0 + inParams.w * 6.0);
        outColor = vec4(inColor * 60.0 * pulse * pulse * inParams.z, 1.0);
        return;
    }

    bool foliage = inMaterial == kMatFoliage || inMaterial == kMatSail; // thin: light shines through
    if (foliage && dot(N, V) < 0.0) N = -N; // two-sided leaves
    if (!gl_FrontFacing && !foliage) N = -N;

    float viewDepth = -(f.view * vec4(P, 1.0)).z;
    vec3 L = f.lightDir.xyz;
    float shadow = shadowFactor(pc.frame, f, P, N, viewDepth);
    float wrap = foliage ? 0.35 : 0.0;
    float NoL = clamp((dot(N, L) + wrap) / (1.0 + wrap), 0.0, 1.0);
    float direct = NoL * shadow;
    if (foliage) {
        // Light through thin leaves.
        float trans = pow(clamp(dot(-V, L), 0.0, 1.0), 3.0) * 0.6 + 0.15;
        direct += shadow * trans * max(-dot(N, L), 0.0) * 1.2;
    }
    vec3 sun = mainLight(f) * celLight(direct, f);
    vec3 ambient = ambientLight(N, f) * mix(0.8, 1.0, shadow);
    float depth = waterDepth(P, f);
    if (depth > 0.0) {
        sun *= underwaterLight(P, depth, f);
        ambient *= underwaterAmbient(depth, f);
    }
    gRoom = indoors(P, f) ? 1 : inMaterial == kMatFoliage ? 0 : houseRoom(P, f);
    vec3 lamps = celLamps(pointLightsDiffuse(P, N, f, wrap), f);
    ambient += mainLight(f) * (depth > 0.0 ? 0.0 : 0.05 + 0.02 * N.y); // sunlight scattered back by the surroundings
    // Light bounces between leaves instead of leaving their undersides black.
    if (foliage) ambient = max(ambient, 0.55 * ambientLight(vec3(0.0, 1.0, 0.0), f) * (depth > 0.0 ? 0.0 : 1.0));
    if (gRoom == 1) ambient *= 0.30;
    if (gRoom >= 2) ambient *= 0.42; // daylight from the windows
    vec3 color = albedo * (sun + ambient + lamps);

    // Simple specular for non-foliage (wet rocks, glossy feathers).
    if (!foliage) {
        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), 40.0);
        color += mainLight(f) * shadow * mix(spec, 0.7 * smoothstep(0.5, 0.6, spec), f.style.x) * 0.08;
        // A bright rim on the lit side lifts shapes off the background.
        float rim = smoothstep(0.62, 0.70, (1.0 - max(dot(N, V), 0.0)) * (0.5 + 0.5 * dot(N, L)));
        color += albedo * mainLight(f) * shadow * rim * 0.30 * f.style.x * (depth > 0.0 ? 0.0 : 1.0);
    }
    if (inMaterial == kMatLamp) color += inColor * 4.5 * f.moonDir.w * inParams.z;
    outColor = vec4(color, 1.0);
}
