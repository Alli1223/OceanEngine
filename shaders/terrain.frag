#version 460
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"
#include "underwater.glsl"
#include "surf.glsl"

struct Palette { // ground colours of an island type (TerrainRenderer.cpp)
    vec4 sand, grassDark, grassLight, forestFloor, bare, rock, seabed;
};
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer PaletteBuffer { Palette p[]; };

layout(push_constant) uniform Push {
    FrameRef frame;
    Vec4Buffer vertices;
    uint cascade, pad;
    PaletteBuffer palettes;
} pc;

layout(location = 0) in vec3 inWorldPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in float inCover; // 0 = bare, 1 = grass, 2 = forest floor
layout(location = 3) flat in uint inType;
layout(location = 0) out vec4 outColor;

void main() {
    FrameData f = pc.frame.f;
    vec3 N = normalize(inNormal);
    vec3 P = inWorldPos;
    float seaLevel = f.fogParams.z;

    // Material layers by height and slope, broken up with noise.
    float n1 = valueNoise(P.xz * 0.35);
    float n2 = valueNoise(P.xz * 2.7);
    float n3 = valueNoise(P.xz * 0.05);
    float edge = 1.0 - 0.75 * f.style.x; // width of the borders between materials
    n2 = mix(n2, celNoise(valueNoise(P.xz * 0.9), f), f.style.x); // broad flat patches instead of grain
    float slope = 1.0 - N.y;
    float h = P.y - seaLevel + (n1 - 0.5) * 0.5;

    Palette pal = pc.palettes.p[inType];
    vec3 sand = pal.sand.rgb * mix(0.92, 1.08, n2);
    vec3 wetSand = sand * vec3(0.55, 0.52, 0.48);
    vec3 seabed = pal.seabed.rgb * mix(vec3(1.1), vec3(0.86, 0.89, 0.9), n1);
    seabed = mix(seabed, vec3(0.22, 0.27, 0.2), smoothstep(-6.0, -14.0, h)); // weed in deeper water, the same everywhere
    vec3 grass = mix(pal.grassDark.rgb, pal.grassLight.rgb, 0.65 * n2 * n1 + 0.45 * n3);
    vec3 bare = pal.bare.rgb * mix(0.8, 1.15, n2 * 0.6 + n1 * 0.4);
    vec3 litter = pal.forestFloor.rgb * mix(0.7, 1.3, n2);
    vec3 rock = pal.rock.rgb * mix(0.8, 1.2, n2) * mix(0.85, 1.1, valueNoise(vec2(P.y * 1.7, n1 * 3.0))); // strata

    vec3 albedo = seabed;
    float wetness = sandWetness(vec3(P.x, P.y - seaLevel, P.z), f);
    albedo = mix(albedo, mix(sand, wetSand, wetness), smoothstep(-0.6, -0.1, h));
    float inland = smoothstep(1.275 - 0.325 * edge, 1.275 + 0.325 * edge, h + (n2 - 0.5) * 0.6);
    float cover = inCover + (n1 - 0.5) * 0.5 * step(0.02, inCover);
    vec3 ground = mix(bare, grass, smoothstep(0.475 - 0.225 * edge, 0.475 + 0.225 * edge, cover) * smoothstep(0.435 + 0.115 * edge, 0.435 - 0.115 * edge, slope));
    ground = mix(ground, mix(litter, grass, 0.35 * n1), smoothstep(1.3, 1.8, cover));
    albedo = mix(albedo, ground, inland);
    albedo = mix(albedo, rock, smoothstep(0.355 - 0.095 * edge, 0.355 + 0.095 * edge, slope + (n2 - 0.5) * 0.1) * smoothstep(-0.5, 0.5, h));

    float viewDepth = -(f.view * vec4(P, 1.0)).z;
    vec3 L = f.lightDir.xyz;
    float shadow = shadowFactor(pc.frame, f, P, N, viewDepth);
    float NoL = max(dot(N, L), 0.0);
    vec3 sun = mainLight(f) * celLight(NoL * shadow, f);
    vec3 ambient = ambientLight(N, f) * mix(0.8, 1.0, shadow);

    float depth = seaLevel - P.y;
    if (depth <= 0.0) ambient += mainLight(f) * 0.06; // sunlight scattered back by the surroundings
    if (depth > 0.0) {
        sun *= underwaterLight(P, depth, f);
        ambient = ambient * underwaterAmbient(depth, f) + underwaterGlow(depth, f);
    }
    vec3 lamps = celLamps(pointLightsDiffuse(P, N, f, 0.0), f);
    vec3 color = albedo * (sun + ambient + lamps);
    if (wetness > 0.0 && depth <= 0.0) { // sheen of the water film on freshly washed sand
        vec3 V = normalize(f.cameraPos.xyz - P);
        float fresnel = 0.02 + 0.98 * pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 5.0);
        vec3 R = reflect(-V, N);
        R.y = abs(R.y);
        color = mix(color, skyRadiance(R, f), fresnel * wetness * wetness * 0.6);
    }
    if (inCover < -0.02 && depth <= 0.0) { // lava: a dark crust that cracks and closes again, over a glow
        float t = f.cameraPos.w;
        vec2 q = P.xz * 0.42 + 0.35 * vec2(valueNoise(P.xz * 0.23 + 0.05 * t), valueNoise(P.xz * 0.23 + 31.0 - 0.04 * t));
        float a = abs(valueNoise(q + vec2(0.03, -0.05) * t) - 0.5), b = abs(valueNoise(q * 2.1 - vec2(0.06, 0.04) * t + 17.0) - 0.5);
        float crack = 1.0 - smoothstep(0.03, 0.16, min(a, 0.7 * b + 0.03));
        float hot = clamp(crack + 0.45 * smoothstep(0.45, 0.75, valueNoise(P.xz * 0.16 - 0.03 * t)), 0.0, 1.0);
        hot = mix(hot, smoothstep(0.18, 0.24, hot) * 0.45 + smoothstep(0.58, 0.64, hot) * 0.55, f.style.x); // in flat tones
        vec3 crust = vec3(0.055, 0.030, 0.026) * (sun + ambient + lamps) + vec3(0.30, 0.028, 0.004);
        vec3 melt = mix(crust, mix(vec3(1.9, 0.27, 0.025), vec3(4.2, 1.35, 0.16), smoothstep(0.5, 1.0, hot)), smoothstep(0.02, 0.35, hot));
        float inside = smoothstep(0.22, 0.50, -inCover);
        color = mix(color * mix(1.0, 0.35, smoothstep(0.02, 0.2, -inCover)), melt, inside); // scorched along its edge
    }
    outColor = vec4(color, 1.0);
}
