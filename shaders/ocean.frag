#version 460
#extension GL_GOOGLE_include_directive : require
#include "ocean_surface.glsl"
#include "scene.glsl"
#include "surf.glsl"
#include "hull.glsl"

// Writes the open-ocean surface (normal, whitecaps, depth) for the composite pass.
layout(set = 0, binding = 4) uniform sampler2D sceneDepth;
layout(location = 0) in vec2 inRestPos;
layout(location = 1) in vec3 inWorldPos;
layout(location = 2) in vec3 inFreePos;
layout(location = 0) out vec4 outNormalFoam;
layout(location = 1) out float outLinearDepth;

void main() {
    FrameData f = pc.frame.f;
    if (texelFetch(sceneDepth, ivec2(gl_FragCoord.xy), 0).r > gl_FragCoord.z) discard; // behind terrain
    if (insideHull(inWorldPos, f)) discard;
    vec3 cam = f.cameraPos.xyz;
    float dist = length(inWorldPos - cam);
    vec3 V = (cam - inWorldPos) / max(dist, 1e-4);
    // Pixels are stretched along the view at grazing angles. Use the geometric mean of
    // both axes: the long axis alone would flatten the sea a short way from the camera.
    float footprint = 0.7 * dist * 2.0 / (abs(f.projParams.z) * f.resolution.y) / sqrt(max(abs(V.y), 0.03));
    WaterSurface ws = sampleWater(inRestPos, footprint, f);

    // Slope of the water a boat has pushed up or aside.
    if (f.counts.z > 0u && ws.normal.y > 0.2) {
        const float e = 0.12;
        vec2 slope = -ws.normal.xz / ws.normal.y;
        float push = hullDisplacedHeight(inFreePos, f) - inFreePos.y;
        vec2 change = vec2(hullDisplacedHeight(inFreePos + vec3(e, slope.x * e, 0.0), f) - inFreePos.y - slope.x * e,
                           hullDisplacedHeight(inFreePos + vec3(0.0, slope.y * e, e), f) - inFreePos.y - slope.y * e) - push;
        if (any(greaterThan(abs(change), vec2(1e-5)))) {
            slope = clamp(slope + change / e, vec2(-2.0), vec2(2.0));
            ws.normal = normalize(vec3(-slope.x, 1.0, -slope.y));
        }
    }

    // Whitecaps where the surface is strongly compressed (crests about to break),
    // broken up with noise and fading in shallow water.
    float storm = ws.weather.x, caps = f.oceanParams.z + 0.35 * storm;
    float crest = smoothstep(0.58 + 0.25 * caps, 0.45 + 0.1 * caps, ws.jacobian) * step(0.001, f.oceanParams.z);
    float breakup = valueNoise(inRestPos * 0.6 + f.cameraPos.w * 0.15) * valueNoise(inRestPos * 2.3);
    float foam = clamp(crest * (0.4 + 1.6 * breakup), 0.0, 1.0) * smoothstep(0.5, 3.0, f.fogParams.z - regionTerrainHeight(inRestPos, f));
    // A storm tears the foam into long streaks along the wind.
    if (storm > 0.05 && f.oceanParams.z > 0.0) {
        vec2 w = vec2(dot(inRestPos, f.wind.xy), dot(inRestPos, vec2(-f.wind.y, f.wind.x)));
        w.y += 3.0 * valueNoise(w * vec2(0.035, 0.05)) + 0.5 * valueNoise(w * vec2(0.3, 0.5) + 5.0);
        float a = 1.0 - abs(2.0 * valueNoise(w * vec2(0.10, 0.8)) - 1.0), b = 1.0 - abs(2.0 * valueNoise(w * vec2(0.25, 2.1) + 7.0) - 1.0);
        float gaps = smoothstep(0.35, 0.7, valueNoise(w * vec2(0.14, 0.5) + 3.0)), lace = mix(foamPattern(inRestPos), 0.5, smoothstep(0.15, 0.8, footprint));
        float lines = max(smoothstep(0.70, 1.0, a) * gaps, 0.8 * smoothstep(0.66, 1.0, b) * (1.0 - 0.6 * gaps));
        float patches = smoothstep(0.35, 0.95, valueNoise(inRestPos * 0.03 + 3.0) * 0.8 + 0.7 * smoothstep(0.95, 0.6, ws.jacobian));
        foam = max(foam, smoothstep(0.30, 0.85, lines * (0.1 + 1.45 * lace)) * patches * 0.75 * smoothstep(0.05, 0.6, storm));
        // The tops of the biggest waves break and leave a field of foam down their backs.
        float top = ws.displacement.y / f.waves.w[uint(f.oceanParams.y) - 1u].b.w;
        float broken = smoothstep(0.16, 0.42, top + 0.16 * (valueNoise(inRestPos * 0.05 + 21.0) - 0.5) + 0.12 * (0.8 - ws.jacobian)) * storm;
        foam = max(foam, smoothstep(1.0 - broken, 1.35 - broken, lace + 0.15 * broken) * min(broken * 2.0, 1.0) * 0.95);
    }
    foam = max(foam, surfFoam(ws.surf, inRestPos, footprint, f.surfParams.x));
    foam = max(foam, wakeFoam(inWorldPos, footprint, f));

    // Cartoon foam: a solid shape inside a paler one, and thin lines drifting over open water.
    if (f.style.x > 0.0) {
        float solid = 0.45 * smoothstep(0.16, 0.22, foam) + 0.55 * smoothstep(0.46, 0.54, foam);
        const float cell = 2.1;
        vec2 along = vec2(dot(inRestPos, f.wind.xy) * 1.35, dot(inRestPos, vec2(-f.wind.y, f.wind.x)) * 0.8) / cell; // longer across the wind, like the waves
        float open = smoothstep(0.8, 2.5, f.fogParams.z - regionTerrainHeight(inRestPos, f)) * (1.0 - smoothstep(0.1, 0.5, storm));
        float patches = smoothstep(0.50, 0.62, valueNoise(inRestPos * 0.045 + f.cameraPos.w * 0.02) * 0.7 + valueNoise(inRestPos * 0.17) * 0.3);
        float lines = cellLines(along, f.cameraPos.w, 0.045, footprint / cell) * mix(0.35, 1.0, patches) * open * (1.0 - smoothstep(0.10, 0.45, footprint)) * step(0.001, f.oceanParams.z);
        foam = mix(foam, max(solid, 0.5 * lines), f.style.x);
    }

    // Seen from behind (the hollow of a plunging lip): face the camera.
    vec3 N = dot(ws.normal, V) < 0.0 && ws.normal.y < 0.2 ? -ws.normal : ws.normal;
    if (foam > 0.02 && footprint < 0.25) { // foam is lumpy: shade its relief
        const float e = 0.06;
        float p0 = foamPattern(inRestPos);
        vec2 slope = vec2(foamPattern(inRestPos + vec2(e, 0)) - p0, foamPattern(inRestPos + vec2(0, e)) - p0) / e;
        N = normalize(N - vec3(slope.x, 0.0, slope.y) * 0.35 * foam * (1.0 - 0.85 * f.style.x) * (1.0 - smoothstep(0.08, 0.25, footprint)));
    }
    outNormalFoam = vec4(N, foam);
    outLinearDepth = -(f.view * vec4(inWorldPos, 1.0)).z;
}
