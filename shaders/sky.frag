#version 460
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"

layout(push_constant) uniform Push { FrameRef frame; } pc;
layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outColor;

float cloudNoise(vec2 p) {
    float v = 0.0, a = 0.5;
    for (int i = 0; i < 5; ++i) {
        v += a * valueNoise(p);
        p = mat2(1.6, 1.2, -1.2, 1.6) * p + 3.7;
        a *= 0.5;
    }
    return v / 0.97;
}

// Forked lightning from the clouds to the sea, on a sheet facing the viewer.
vec3 lightningBolt(vec3 dir, FrameData f) {
    vec2 to = f.lightning.xy - f.cameraPos.xz;
    float distance = length(to);
    vec2 ahead = to / distance;
    float forward = dot(dir.xz, ahead);
    if (forward < 0.05) return vec3(0.0);
    float t = distance / forward;
    float y = f.cameraPos.y + dir.y * t, x = dot(dir.xz, vec2(-ahead.y, ahead.x)) * t;
    if (y < 0.0 || y > 800.0) return vec3(0.0);
    float pixel = t * 2.0 / (abs(f.projParams.z) * f.resolution.y), light = 0.0;
    float seed = f.lightning.w * 97.0;
    for (int i = 0; i < 4; ++i) {
        float s = seed + float(i) * 13.7;
        float top = i == 0 ? 800.0 : 620.0 - 150.0 * float(i) * hash12(vec2(s, 1.0)), end = i == 0 ? 0.0 : top * (0.25 + 0.4 * hash12(vec2(s, 2.0)));
        if (y > top || y < end) continue;
        // Branches start on the main channel and wander off from it.
        float path = (valueNoise(vec2(y * 0.008, seed)) - 0.5) * 190.0 + (valueNoise(vec2(y * 0.035, seed + 5.0)) - 0.5) * 50.0 +
                     (valueNoise(vec2(y * 0.15, seed + 9.0)) - 0.5) * 14.0;
        if (i > 0) path += (top - y) * (hash12(vec2(s, 3.0)) - 0.5) * 1.5 + (valueNoise(vec2(y * 0.05, s)) - 0.5) * 40.0 * min((top - y) / 60.0, 1.0);
        float d = abs(x - path), width = max(i == 0 ? 1.6 : 0.8, pixel);
        light += (i == 0 ? 1.0 : 0.45) * (exp(-d * d / (width * width)) + 0.05 * exp(-d / (14.0 + 4.0 * pixel)));
    }
    return vec3(0.75, 0.83, 1.0) * light * f.lightning.z * 70.0;
}

void main() {
    FrameData f = pc.frame.f;
    vec4 world = f.invViewProj * vec4(inUV * 2.0 - 1.0, 1e-6, 1.0);
    vec3 dir = normalize(world.xyz / world.w - f.cameraPos.xyz);
    vec3 c = skyRadiance(dir, f);
    // Bodies are dimmed towards the horizon by the atmosphere they shine through.
    c += skyBodies(dir, f, true) * smoothstep(-0.02, 0.08, dir.y);
    if (dir.y > -0.05) {
        vec2 deck = cloudDeckPoint(dir, f);
        vec4 weather = weatherOverhead(dir, f);
        // Puffy fair-weather clouds in two tones.
        float puffs = f.style.x * (1.0 - weather.w) * (1.0 - weather.y) * smoothstep(0.07, 0.15, dir.y);
        if (puffs > 0.01) {
            vec2 p = (deck - f.wind.xy * f.cameraPos.w * 10.0) * 0.0016;
            float n = cloudNoise(p), cover = smoothstep(0.585, 0.605, n);
            if (cover > 0.0) {
                float lit = smoothstep(-0.01, 0.015, n - cloudNoise(p + normalize(f.lightDir.xz + 1e-3) * 0.10));
                vec3 light = mainLight(f) * 0.55 + ambientLight(vec3(0, 1, 0), f);
                c = mix(c, light * mix(vec3(0.60, 0.68, 0.82), vec3(0.95), lit), cover * puffs * 0.9);
            }
        }
        if (weather.w > 0.01) {
            vec2 drift = f.wind.xy * f.cameraPos.w;
            float n = cloudNoise((deck - drift * 14.0) * 0.0022 + 0.8 * valueNoise((deck - drift * 9.0) * 0.0011));
            float fine = cloudNoise((deck - drift * 22.0) * 0.0075);
            float shape = mix(n, fine, 0.3);
            float detail = smoothstep(-0.03, 0.12, dir.y);
            shape = mix(shape, 0.36 + 0.10 * smoothstep(0.40, 0.43, shape) + 0.12 * smoothstep(0.50, 0.53, shape) + 0.10 * smoothstep(0.60, 0.63, shape), 0.8 * f.style.x);
            // Ragged dark bellies against brighter gaps, rougher in a storm.
            c *= mix(1.0, mix(1.0, 0.45 + 1.15 * smoothstep(0.25, 0.75, shape), detail), weather.w * mix(0.55, 1.0, weather.x) * (1.0 - 0.8 * weather.y));
        }
    }
    if (f.lightning.z > 0.0) c += lightningBolt(dir, f);
    outColor = vec4(c, 1.0);
}
