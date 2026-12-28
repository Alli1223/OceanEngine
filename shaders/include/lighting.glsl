// Sky, shadows, point lights and tone mapping shared by all lit passes.
// Requires the scene textures (scene.glsl).
#ifndef LIGHTING_GLSL
#define LIGHTING_GLSL

#include "house.glsl"
#include "toon.glsl"

const float PI = 3.14159265359;

// ---- Sky ---------------------------------------------------------------------------------

vec2 skyLutUV(vec3 dir) {
    float u = atan(dir.z, dir.x) / (2.0 * PI) + 0.5;
    float el = asin(clamp(dir.y, -1.0, 1.0));
    float v = 0.5 + 0.5 * sign(el) * sqrt(abs(el) / (0.5 * PI));
    vec2 size = vec2(textureSize(skyLut, 0));
    return vec2(u, clamp(v, 0.5 / size.y, 1.0 - 0.5 / size.y));
}

// Single-scattering sky radiance (sun + moon), from the per-frame LUT.
vec3 skyRadiance(vec3 dir, FrameData f) { return textureLod(skyLut, skyLutUV(dir), 0.0).rgb; }

float starField(vec3 dir, float time) {
    vec3 p = dir * 280.0;
    vec3 cell = floor(p);
    float h = hash13(cell);
    if (h < 0.965) return 0.0;
    vec3 centre = cell + 0.5 + (vec3(hash13(cell + 7.1), hash13(cell + 3.3), hash13(cell + 9.7)) - 0.5) * 0.6;
    float d = length(p - centre);
    float brightness = pow((h - 0.965) / 0.035, 3.0);
    float twinkle = 0.75 + 0.25 * sin(time * (2.0 + h * 7.0) + h * 40.0);
    return brightness * twinkle * smoothstep(0.35, 0.0, d);
}

// Celestial bodies on top of the scattered sky: sun disk, moon disk, stars.
vec3 skyBodies(vec3 dir, FrameData f, bool includeStars) {
    vec3 c = vec3(0.0);
    if (f.weatherHere.w > 0.98) return c;
    float muSun = dot(dir, f.sunDir.xyz);
    c += f.sunColor.rgb * 40.0 * smoothstep(0.99985, 0.99993, muSun);
    float muMoon = dot(dir, f.moonDir.xyz);
    if (muMoon > 0.9995) {
        // Lit fraction from the phase: shade the disk by the sun direction projected onto it.
        vec3 toMoon = f.moonDir.xyz;
        vec3 local = normalize(dir - toMoon * muMoon);
        float lit = smoothstep(-0.2, 0.2, dot(local, normalize(f.sunDir.xyz - toMoon * dot(f.sunDir.xyz, toMoon))) + (f.sunColor.w * 2.0 - 1.0));
        float disk = smoothstep(0.99955, 0.99965, muMoon);
        float craters = 0.8 + 0.2 * valueNoise(local.xy * 900.0);
        c += vec3(0.85, 0.88, 0.95) * disk * craters * mix(0.04, 1.0, lit) * 2.2 * smoothstep(-0.02, 0.05, toMoon.y);
    }
    if (includeStars && f.sunDir.w > 0.0 && dir.y > 0.0)
        c += vec3(0.85, 0.9, 1.0) * starField(dir, f.cameraPos.w) * f.sunDir.w * 0.35 * smoothstep(0.0, 0.15, dir.y);
    return c * pow(1.0 - f.weatherHere.w, 3.0);
}

vec3 ambientLight(vec3 n, FrameData f) {
    AmbientData a = f.ambient.a;
    vec3 up = a.skyUp.rgb, ground = a.ground.rgb;
    float t = n.y * 0.5 + 0.5;
    return mix(ground, up, t * t * (3.0 - 2.0 * t));
}

// ---- Shadows -----------------------------------------------------------------------------

// Cascaded shadow map lookup with 3x3 hardware PCF (one tap when shadowParams.w is 0). viewDepth: positive linear depth.
// frame: where f was copied from. The cascade's matrix is read from there: indexing the shader's
// copy of the array at run time makes some compilers (NVIDIA's) keep the whole array in slow local memory.
float shadowFactor(FrameRef frame, FrameData f, vec3 worldPos, vec3 normal, float viewDepth) {
    float shadowDistance = f.shadowParams.z;
    if (viewDepth >= shadowDistance) return 1.0;
    int cascade = 3;
    for (int i = 0; i < 3; ++i)
        if (viewDepth < f.cascadeSplits[i]) {
            cascade = i;
            break;
        }
    vec3 L = f.lightDir.xyz;
    float NoL = clamp(dot(normal, L), 0.0, 1.0);
    // Normal offset grows at grazing angles, where acne is worst.
    vec3 p = worldPos + normal * f.cascadeTexel[cascade] * (1.0 + 2.0 * (1.0 - NoL));
    vec4 c = frame.f.shadowMatrices[cascade] * vec4(p, 1.0);
    vec3 uvz = vec3(c.xy * 0.5 + 0.5, c.z);
    if (any(lessThan(uvz.xy, vec2(0.0))) || any(greaterThan(uvz.xy, vec2(1.0)))) return 1.0;
    float shadow;
    if (f.shadowParams.w > 0.5) { // soft
        float texel = f.shadowParams.x;
        float sum = 0.0;
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x)
                sum += texture(shadowMap, vec4(uvz.xy + vec2(x, y) * texel, float(cascade), uvz.z));
        shadow = sum / 9.0;
    } else {
        shadow = texture(shadowMap, vec4(uvz.xy, float(cascade), uvz.z)); // one tap, still filtered 2x2 by the sampler
    }
    shadow = mix(shadow, 1.0, smoothstep(shadowDistance * 0.85, shadowDistance, viewDepth));
    return mix(1.0, shadow, f.shadowParams.y);
}

// Cheaper single-tap version for ray marching (volumetric fog).
float shadowFactorFast(FrameRef frame, FrameData f, vec3 worldPos, float viewDepth) {
    if (viewDepth >= f.shadowParams.z) return 1.0;
    int cascade = 3;
    for (int i = 0; i < 3; ++i)
        if (viewDepth < f.cascadeSplits[i]) {
            cascade = i;
            break;
        }
    vec4 c = frame.f.shadowMatrices[cascade] * vec4(worldPos, 1.0);
    vec3 uvz = vec3(c.xy * 0.5 + 0.5, c.z);
    if (any(lessThan(uvz.xy, vec2(0.0))) || any(greaterThan(uvz.xy, vec2(1.0)))) return 1.0;
    return texture(shadowMap, vec4(uvz.xy, float(cascade), uvz.z));
}

vec3 mainLight(FrameData f) { return f.lightColor.rgb; }

// ---- Point lights ------------------------------------------------------------------------

float lightFlicker(PointLight light, float time) {
    float t = time * (7.0 + light.seed * 5.0) + light.seed * 100.0;
    float n = sin(t) * 0.5 + sin(t * 2.31 + 1.7) * 0.3 + sin(t * 5.13 + 0.3) * 0.2;
    return 1.0 + light.flicker * 0.22 * n;
}

float lightIntensity(PointLight light, FrameData f) {
    float on = mix(light.dayFactor, 1.0, f.moonDir.w);
    return light.intensity * on * lightFlicker(light, f.cameraPos.w);
}

// Smooth inverse-square falloff that reaches zero at the light's radius.
float lightAttenuation(float dist, float radius) {
    float x = dist / radius;
    float window = clamp(1.0 - x * x * x * x, 0.0, 1.0);
    return window * window / (dist * dist + 1.0);
}

// Diffuse (and optional wrap for foliage) lighting from all point lights.
int gRoom = 0; // where the point being lit is: 0 = outdoors, 1 = a ship's cabin, from 2 up = a room of a house

vec3 pointLightsDiffuse(vec3 P, vec3 N, FrameData f, float wrap) {
    vec3 sum = vec3(0.0);
    int cell = nearCell(P.xz, f);
    if (cell < 0) return sum;
    for (int word = 0; word < 8; ++word)
    for (uint bits = f.near.w[cell + word]; bits != 0u; bits &= bits - 1u) {
        int i = word * 32 + findLSB(bits);
        vec4 where = vec4(f.lights.l[i].position, f.lights.l[i].radius);
        vec3 d = where.xyz - P;
        float dist = length(d);
        if (dist >= where.w) continue;
        PointLight light = f.lights.l[i];
        float reaches = lampReaches(light, P, gRoom, f);
        if (reaches <= 0.0) continue;
        vec3 L = d / max(dist, 1e-4);
        float NoL = clamp((dot(N, L) + wrap) / (1.0 + wrap), 0.0, 1.0);
        if (gRoom >= 2) NoL = mix(NoL, 1.0, 0.20); // light walls throw it back
        sum += light.color * (lightIntensity(light, f) * lightAttenuation(dist, light.radius) * NoL * reaches);
    }
    return sum;
}

// Specular highlights of point lights on a glossy surface (water).
vec3 pointLightsSpecular(vec3 P, vec3 N, vec3 V, FrameData f, float shininess) {
    vec3 sum = vec3(0.0);
    uint count = f.counts.x;
    for (uint i = 0u; i < count; ++i) {
        PointLight light = f.lights.l[i];
        vec3 d = light.position - P;
        float dist = length(d);
        float reach = light.radius * 3.0; // reflections are visible from further away than the lit area
        if (dist >= reach) continue;
        float reaches = lampReaches(light, P, gRoom, f);
        if (reaches <= 0.0) continue;
        vec3 L = d / max(dist, 1e-4);
        vec3 H = normalize(L + V);
        float spec = pow(clamp(dot(N, H), 0.0, 1.0), shininess) * (shininess + 8.0) / (8.0 * PI);
        float x = dist / reach;
        float window = clamp(1.0 - x * x, 0.0, 1.0);
        sum += light.color * (lightIntensity(light, f) * spec * window * window * reaches / (dist * dist * 0.15 + 1.0));
    }
    return sum;
}

// ---- Misc -------------------------------------------------------------------------------

// Height of the terrain at a world position from the region map (sea floor depth).
float regionTerrainHeight(vec2 xz, FrameData f) {
    if (f.regionInfo.w < 0.5) return -30.0;
    vec2 uv = (xz - f.regionInfo.xy) / f.regionInfo.z;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return -30.0;
    return textureLod(regionMap, uv, 0.0).r;
}

// ACES filmic curve (Narkowicz 2015 fit).
vec3 tonemapACES(vec3 x) {
    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

#endif
