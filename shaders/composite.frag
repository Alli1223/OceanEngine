#version 460
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"
#include "water.glsl"

// Water and fog over the opaque scene, in HDR:
//  1. Open ocean (analytic wave surface) everywhere outside the particle domain.
//  2. Particle water: the screen-space fluid surface, cross-faded with the
//     ocean across the domain edge.
//  3. Foam/spray, then volumetric fog (bilaterally upsampled from half res).
layout(set = 0, binding = 4) uniform sampler2D sceneColor;
layout(set = 0, binding = 5) uniform sampler2D sceneDepth;
layout(set = 0, binding = 6) uniform sampler2D oceanNormal;
layout(set = 0, binding = 7) uniform sampler2D oceanDepth;
layout(set = 0, binding = 8) uniform sampler2D fluidDepth;
layout(set = 0, binding = 9) uniform sampler2D fluidThickness;
layout(set = 0, binding = 10) uniform sampler2D fogTex;
layout(set = 0, binding = 11) uniform sampler2D fogDepthTex;

layout(push_constant) uniform Push { FrameRef frame; } pc;
layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outColor;

const int kViewFinal = 0, kViewParticles = 1, kViewNormals = 2, kViewThickness = 3, kViewFoam = 4;

vec3 viewPosAt(vec2 uv, vec4 projParams) {
    float d = textureLod(fluidDepth, uv, 0.0).r;
    return d > 0.0 ? viewPositionFromDepth(uv, d, projParams) : vec3(0.0);
}

// Background seen through a water surface, offset along the surface normal.
vec3 refractedScene(vec2 uv, vec2 offset, float surfaceDepth, float near) {
    vec2 refrUV = clamp(uv + offset, vec2(0.0), vec2(1.0));
    // Reject offsets that land on geometry in front of the water surface.
    if (linearizeDepth(textureLod(sceneDepth, refrUV, 0.0).r, near) < surfaceDepth) refrUV = uv;
    return textureLod(sceneColor, refrUV, 0.0).rgb;
}

// Shallow, clear and still: what lives in it is to be seen. At night it gives off a light of its own.
vec3 shadePool(vec3 N, vec3 V, vec3 P, vec3 behind, float film, float shadow, float dist, FrameData f) {
    float t = f.cameraPos.w, night = f.moonDir.w;
    vec3 sun = mainLight(f) * max(f.lightDir.y, 0.0) * mix(0.35, 1.0, shadow), light = 0.36 * sun + 0.55 * ambientLight(vec3(0, 1, 0), f);
    float deep = 1.0 - exp(-2.3 * film);
    vec3 color = behind * mix(vec3(1.0), vec3(0.56, 0.92, 0.97), deep) + vec3(0.01, 0.26, 0.31) * light * 0.16 * deep;
    // Sky, with clear spots in it: more of it from far away
    float fresnel = 0.02 + 0.62 * pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 4.0);
    vec3 R = reflect(-V, N);
    R.y = abs(R.y);
    color = mix(color, skyRadiance(R, f), clamp(fresnel, 0.0, 0.62));
    float glint = dot(R, f.lightDir.xyz);
    color += mainLight(f) * shadow * (0.55 * smoothstep(0.9978, 0.9985, glint));
    // Bright lines that wander over it, and a thin one where it meets the rock
    float footprint = dist * 2.0 / (abs(f.projParams.z) * f.resolution.y);
    float lines = cellLines(P.xz * 2.1 + 3.0 * N.xz, 0.8 * t, 0.040, footprint * 2.1) * (1.0 - smoothstep(0.02, 0.08, footprint));
    float edge = 1.0 - smoothstep(0.030, 0.042, film + 0.012 * sin(1.6 * t + 7.0 * P.x + 5.0 * P.z));
    vec3 white = vec3(0.86, 0.97, 0.96) * (light * 1.5 + 0.1 * night * vec3(0.2, 0.8, 0.8));
    color = mix(color, white, clamp(0.16 * lines * deep + 0.55 * edge, 0.0, 0.8) * f.style.x);
    vec3 lamps = pointLightsSpecular(P, N, V, f, 90.0) * night;
    color += min(lamps, vec3(1.0)) * 0.10;
    // Tiny things that glow when the ripples stir them
    if (night > 0.01) {
        vec2 q = P.xz * 16.0 + 6.0 * N.xz + 0.35 * vec2(sin(0.31 * t), cos(0.27 * t));
        vec2 cell = floor(q);
        float seed = hash12(cell), size = 0.10 + 0.13 * hash12(cell + 9.0), near = length(fract(q) - 0.25 - 0.5 * vec2(hash12(cell + 3.0), hash12(cell + 5.0)));
        float spark = step(0.80, seed) * (1.0 - smoothstep(0.6 * size, size, near)) * pow(0.5 + 0.5 * sin(1.7 * t + 40.0 * seed), 3.0) * (1.0 - smoothstep(0.01, 0.03, footprint));
        float swirl = smoothstep(0.40, 0.85, valueNoise(P.xz * 1.9 + vec2(0.10 * t, -0.07 * t) + 2.5 * N.xz));
        color += night * deep * (vec3(0.02, 0.22, 0.26) * (0.05 + 0.17 * swirl) + vec3(0.35, 1.0, 0.92) * 1.3 * spark);
    }
    return color;
}

// Ink lines on the near side of silhouettes, fainter along sharp ridges. Reverse-Z depth is an
// affine function of the pixel on any plane, so its second difference shows only true edges.
float inkLine(FrameData f) {
    ivec2 px = ivec2(gl_FragCoord.xy), last = textureSize(sceneDepth, 0) - 1;
    float centre = texelFetch(sceneDepth, px, 0).r;
    if (centre <= 0.0) return 0.0;
    float distance = f.projParams.x / centre;
    int w = max(int(round(f.resolution.y / (distance < 30.0 ? 600.0 : 1080.0))), 1); // bolder close by
    float bend = 0.0;
    const ivec2 kAxes[4] = ivec2[](ivec2(1, 0), ivec2(0, 1), ivec2(1, 1), ivec2(1, -1));
    for (int i = 0; i < 4; ++i) {
        float a = texelFetch(sceneDepth, clamp(px + kAxes[i] * w, ivec2(0), last), 0).r, b = texelFetch(sceneDepth, clamp(px - kAxes[i] * w, ivec2(0), last), 0).r;
        bend = max(bend, (2.0 * centre - a - b) / centre);
    }
    float pixel = 2.0 / (abs(f.projParams.z) * f.resolution.y) * float(w);
    float outline = smoothstep(0.05, 0.14, bend) * (1.0 - smoothstep(60.0, 260.0, distance));
    float ridge = 0.45 * smoothstep(1.5, 3.0, bend / pixel) * (1.0 - smoothstep(12.0, 40.0, distance));
    return max(outline, ridge) * f.style.y * f.style.x;
}

// Depth-aware upsampling of the half-resolution fog: a 4x4 tent (which also
// smooths the ray-march noise) with weights that reject other surfaces.
vec4 sampleFog(float depth) {
    vec2 halfSize = vec2(textureSize(fogTex, 0));
    vec2 pos = inUV * halfSize - 0.5;
    ivec2 base = ivec2(floor(pos));
    vec2 fr = pos - vec2(base);
    vec4 sum = vec4(0.0);
    float wsum = 0.0;
    for (int y = -1; y <= 2; ++y)
        for (int x = -1; x <= 2; ++x) {
            ivec2 q = clamp(base + ivec2(x, y), ivec2(0), ivec2(halfSize) - 1);
            vec2 d = abs(vec2(x, y) - fr);
            vec2 tent = max(1.5 - d, 0.0);
            float bw = tent.x * tent.y;
            float dq = texelFetch(fogDepthTex, q, 0).r;
            float w = bw / (1e-3 + abs(dq - depth) / max(depth, 1e-3));
            sum += texelFetch(fogTex, q, 0) * w;
            wsum += w;
        }
    return sum / max(wsum, 1e-6);
}

// ---- Below the surface --------------------------------------------------------------------------
// The colour of open water along a ray: light from above, dark from below and further down.
vec3 waterGlow(vec3 dir, vec3 from, FrameData f) {
    float deep = max(f.seaHere.x - from.y, 0.0), up = dir.y;
    vec3 sun = mainLight(f) * max(f.lightDir.y, 0.0), light = 0.40 * sun + 0.60 * ambientLight(vec3(0, 1, 0), f);
    float bright = 0.62 + 0.55 * smoothstep(-0.5, 0.9, up);
    vec3 night = f.moonDir.w * vec3(0.005, 0.032, 0.050) / max(f.projParams.w, 1e-3); // never quite dark: one has to find the way
    return (f.waterScatter.rgb * vec3(1.3, 1.25, 1.25) * light + night) * bright * exp(-vec3(0.075, 0.030, 0.022) * deep);
}

// Beams that the waves let through, wandering slowly.
float sunBeams(vec3 dir, float reach, vec3 from, FrameData f) {
    vec3 L = normalize(vec3(f.lightDir.x, max(f.lightDir.y, 0.35), f.lightDir.z));
    float sum = 0.0, t = f.cameraPos.w;
    for (int i = 0; i < 5; ++i) {
        float s = 2.0 + 3.6 * float(i);
        if (s > reach) break;
        vec3 p = from + dir * s;
        vec2 q = p.xz - L.xz / L.y * (p.y - f.seaHere.x);
        float n = valueNoise(q * 0.55 + vec2(0.16, 0.11) * t) * valueNoise(q * 0.23 - vec2(0.05, 0.08) * t + 7.0);
        sum += smoothstep(0.36, 0.52, n) * exp(-0.10 * max(f.seaHere.x - p.y, 0.0)) * step(p.y, f.seaHere.x);
    }
    return sum / 5.0;
}

// The waves from below: through them one sees out only steeply upwards, elsewhere they mirror the water.
vec3 surfaceFromBelow(vec3 color, vec3 dir, vec3 P, float od, float foam, FrameData f, float footprint) {
    vec3 N = normalize(textureLod(oceanNormal, inUV, 0.0).xyz);
    float dist = length(P - f.cameraPos.xyz);
    vec2 slope = rippleSlope(P.xz, f.cameraPos.w, dist * footprint / max(dir.y, 0.05), 0.05);
    N = normalize(N + vec3(-slope.x, 0.0, -slope.y));
    float c = dot(dir, N);
    float window = smoothstep(0.62, 0.70, c), rim = smoothstep(0.56, 0.60, c) * (1.0 - smoothstep(0.70, 0.76, c));
    vec3 light = mainLight(f) * max(f.lightDir.y, 0.0) * 0.4 + ambientLight(vec3(0, 1, 0), f) * 0.6;
    vec3 nView = (f.view * vec4(N, 0.0)).xyz;
    vec3 outside = refractedScene(inUV, nView.xy * vec2(1.0, -1.0) * 0.05, od, f.projParams.x) * vec3(0.72, 0.96, 0.98) + 0.05 * light * vec3(0.2, 0.9, 1.0);
    vec3 mirrored = waterGlow(vec3(dir.x, -0.15, dir.z), P, f) * (1.0 + 0.35 * smoothstep(0.02, 0.05, dot(N.xz, normalize(f.lightDir.xz + 1e-3))));
    vec3 result = mix(mirrored, outside, window) + 0.22 * rim * light * vec3(0.55, 0.95, 1.0);
    return mix(result, light * vec3(0.55, 0.78, 0.80), 0.55 * foam);
}

void main() {
    FrameData f = pc.frame.f;
    vec2 texel = f.resolution.zw;
    int debugView = int(f.fluidParams.w);
    float near = f.projParams.x;
    float time = f.cameraPos.w;
    vec3 camPos = f.cameraPos.xyz;
    bool simActive = f.simRegionMin.y > 0.5;

    vec3 color = textureLod(sceneColor, inUV, 0.0).rgb;
    color *= mix(vec3(1.0), vec3(0.16, 0.14, 0.20), inkLine(f));
    float sceneLinear = linearizeDepth(textureLod(sceneDepth, inUV, 0.0).r, near);
    float surfaceDepth = sceneLinear;

    vec3 viewDirV = normalize(viewPositionFromDepth(inUV, 1.0, f.projParams));
    vec3 rayDir = normalize((f.invView * vec4(viewDirV, 0.0)).xyz);
    float rayToDepth = -viewDirV.z;
    vec3 N = vec3(0.0, 1.0, 0.0);
    float surfaceShadow = 1.0;
    float pixelFootprint = 2.0 / (abs(f.projParams.z) * f.resolution.y);

    // ---- 1. Open ocean ------------------------------------------------------------------------
    float planeDepth = 1e9;
    float planeWeight = 0.0;
    vec3 planeColor = color;
    vec3 lens = camPos + rayDir * (near / rayToDepth); // where this pixel looks out from
    bool submerged = lens.y < f.seaHere.x + dot(f.seaHere.yz, lens.xz - camPos.xz);
    float od = textureLod(oceanDepth, inUV, 0.0).r;
    if (submerged && debugView == kViewFinal) {
        float distance = sceneLinear / rayToDepth;
        if (od > 0.0 && od < sceneLinear) {
            distance = od / rayToDepth;
            color = surfaceFromBelow(color, rayDir, camPos + rayDir * distance, od, max(textureLod(oceanNormal, inUV, 0.0).w, 0.0), f, pixelFootprint);
        }
        vec3 veil = waterGlow(rayDir, camPos, f);
        veil += sunBeams(rayDir, distance, camPos, f) * mainLight(f) * max(f.lightDir.y, 0.0) * vec3(0.05, 0.16, 0.17);
        vec3 clear = exp(-vec3(0.075, 0.046, 0.042) * max(min(distance, 1e4) - 1.0, 0.0));
        outColor = vec4(mix(veil, color, clear), 1.0);
        return;
    }
    if (od > 0.0 && od < sceneLinear) {
        vec3 P = (f.invView * vec4(viewPositionFromDepth(inUV, od, f.projParams), 1.0)).xyz;
        float weight = 1.0;
        if (simActive) {
            vec2 toRegion = max(f.simRegionMin.xz - P.xz, P.xz - f.simRegionMax.xz); // > 0 outside
            float outside = max(toRegion.x, toRegion.y);
            weight = smoothstep(-f.simRegionMin.w, 0.5, outside);
        }
        if (weight > 0.0) {
            vec4 nf = textureLod(oceanNormal, inUV, 0.0);
            bool pool = nf.w < -0.5; // of rock: pool.frag
            vec3 V = -rayDir;
            float dist = od / rayToDepth;
            vec3 Np = normalize(nf.xyz);
            vec2 slope = rippleSlope(P.xz, time, dist * pixelFootprint / max(V.y, 0.05), 0.04 + 0.03 * f.weatherHere.z + 0.02 * f.weatherHere.x);
            slope *= pool ? 0.0 : 1.0 - 0.6 * f.style.x;
            Np = normalize(Np + vec3(-slope.x, 0.0, -slope.y));
            float NoV = dot(Np, V);
            if (NoV < 0.1) Np = normalize(Np + V * (0.1 - NoV));
            float pathLength = min((sceneLinear - od) / rayToDepth, 60.0);
            float film = pathLength;
            vec3 nView = (f.view * vec4(Np, 0.0)).xyz;
            vec2 offset = nView.xy * vec2(1.0, -1.0) * f.waterScatter.w * clamp(pathLength, 0.0, 1.5) * (pool ? 0.075 : 0.03);
            vec3 behind = refractedScene(inUV, offset, od, near);
            // Follow the refracted ray to the sea floor and look that point up on screen. The straight
            // view ray would show the edge of the shelf as a hard silhouette in the water.
            vec3 bent = refract(rayDir, normalize(vec3(Np.x, 1.0 + Np.y, Np.z)), 1.0 / 1.33);
            float drop = max(P.y - regionTerrainHeight(P.xz, f), 0.0);
            vec3 floorPos = P + bent * (drop / max(-bent.y, 0.3));
            drop = clamp(P.y - regionTerrainHeight(floorPos.xz, f), 0.0, 2.0 * drop);
            float bentLength = drop / max(-bent.y, 0.3);
            floorPos = P + bent * bentLength;
            float shadow = shadowFactor(pc.frame, f, P, vec3(0, 1, 0), od);
            // Rocks, boats and fish standing clear of the sea floor keep the straight view ray.
            vec3 hitPos = camPos + rayDir * min(sceneLinear / rayToDepth, 1e4);
            float object = smoothstep(0.25, 0.5, hitPos.y - regionTerrainHeight(hitPos.xz, f)) * step(sceneLinear, 1e4);
            if (pool) object = 1.0;
            float bend = (1.0 - object) * smoothstep(0.02, 0.4, film);
            if (bend > 0.0) {
                vec4 clip = f.viewProj * vec4(floorPos, 1.0);
                vec2 uv = clip.xy / max(clip.w, near) * 0.5 + 0.5;
                vec2 border = min(uv, 1.0 - uv);
                float hit = linearizeDepth(textureLod(sceneDepth, clamp(uv, 0.0, 1.0), 0.0).r, near);
                float onScreen = smoothstep(0.0, 0.08, min(border.x, border.y)) *
                                 (1.0 - smoothstep(0.04, 0.12, abs(hit - clip.w) / max(clip.w, 0.1)));
                // Sea floor hidden from the direct view: plain sand under the same light.
                float sunPath = drop * (1.0 + 1.0 / max(f.lightDir.y, 0.2)) * 0.5;
                vec3 seabed = vec3(0.42, 0.38, 0.28) *
                              (mainLight(f) * max(f.lightDir.y, 0.0) * shadow * exp(-f.waterAbsorption.rgb * sunPath) +
                               ambientLight(vec3(0, 1, 0), f) * exp(-f.waterAbsorption.rgb * drop * 1.5));
                if (onScreen > 0.0) seabed = mix(seabed, textureLod(sceneColor, uv, 0.0).rgb, onScreen);
                behind = mix(behind, seabed, bend);
                pathLength = mix(pathLength, min(pathLength, bentLength), bend);
            }
            surfaceShadow = shadow;
            vec3 water = pool ? shadePool(Np, V, P, behind, film, shadow, dist, f) : shadeWater(Np, V, P, behind, pathLength, shadow, f);
            // A line of foam where the water meets hulls, posts and rocks.
            float touch = object * (1.0 - smoothstep(0.28, 0.34, film + 0.16 * sin(time * 1.7 + 2.0 * P.x + 1.3 * P.z))) * f.style.x * (1.0 - smoothstep(40.0, 90.0, dist));
            if (!pool) water = mix(water, shadeFoam(Np, P, shadow, f), max(nf.w, touch) * 0.9);
            planeColor = water;
            // Thin films at the edge of the swash fade out instead of ending in a hard line.
            planeWeight = weight * smoothstep(0.0, pool ? 0.012 : 0.05, film);
            planeDepth = od;
            N = Np;
        }
    }
    color = mix(color, planeColor, planeWeight);
    if (planeWeight > 0.5) surfaceDepth = planeDepth;

    // ---- 2. Particle water ----------------------------------------------------------------------
    vec2 tf = textureLod(fluidThickness, inUV, 0.0).rg * 0.4;
    tf += textureLod(fluidThickness, inUV + vec2(1.5, 0.5) * texel, 0.0).rg * 0.15;
    tf += textureLod(fluidThickness, inUV + vec2(-1.5, -0.5) * texel, 0.0).rg * 0.15;
    tf += textureLod(fluidThickness, inUV + vec2(0.5, -1.5) * texel, 0.0).rg * 0.15;
    tf += textureLod(fluidThickness, inUV + vec2(-0.5, 1.5) * texel, 0.0).rg * 0.15;
    float thickness = tf.r * f.waterAbsorption.w;
    // Foam by the fraction of whitewater along the view ray (a sum would turn
    // every grazing view through many particles white).
    float foamRatio = tf.g / (tf.r + tf.g * 0.5 + 0.08);
    float foam = 1.0 - exp(-foamRatio * f.fluidParams.y);
    foam = mix(foam, 0.5 * smoothstep(0.15, 0.18, foam) + 0.45 * smoothstep(0.44, 0.48, foam), f.style.x);
    vec3 foamPos = camPos + rayDir * (surfaceDepth / rayToDepth);

    float depth = textureLod(fluidDepth, inUV, 0.0).r;
    bool fluidVisible = depth > 0.0 && (depth < planeDepth || planeWeight < 1.0);
    if (fluidVisible && debugView != kViewParticles) {
        vec3 P = viewPositionFromDepth(inUV, depth, f.projParams);

        // Normal from the smoothed depth, using the smaller one-sided difference
        // on each axis so edges don't smear across depth discontinuities.
        // Wider footprint with distance: neighbouring rows at grazing angles are
        // far apart in depth and single-pixel differences turn into streaks.
        vec2 step = texel * clamp(depth * 0.08, 1.0, 4.0);
        vec3 pr = viewPosAt(inUV + vec2(step.x, 0.0), f.projParams);
        vec3 pl = viewPosAt(inUV - vec2(step.x, 0.0), f.projParams);
        vec3 pd = viewPosAt(inUV + vec2(0.0, step.y), f.projParams);
        vec3 pu = viewPosAt(inUV - vec2(0.0, step.y), f.projParams);
        vec3 ddx = pr - P, ddx2 = P - pl;
        if (pr.z == 0.0 || (pl.z != 0.0 && abs(ddx2.z) < abs(ddx.z))) ddx = ddx2;
        vec3 ddy = pd - P, ddy2 = P - pu;
        if (pd.z == 0.0 || (pu.z != 0.0 && abs(ddy2.z) < abs(ddy.z))) ddy = ddy2;
        vec3 nView = normalize(cross(ddy, ddx));
        if (nView.z < 0.0) nView = -nView;

        vec3 worldPos = (f.invView * vec4(P, 1.0)).xyz;
        vec3 V = normalize(camPos - worldPos);
        vec3 Nf = normalize((f.invView * vec4(nView, 0.0)).xyz);
        // In the distance (and towards the domain edge) lean on the analytic wave
        // normal: screen-space reconstruction degrades there, and the particle
        // water has to match the open ocean it fades into.
        vec2 toEdge = min(worldPos.xz - f.simRegionMin.xz, f.simRegionMax.xz - worldPos.xz);
        float edge = 1.0 - smoothstep(0.0, f.simRegionMin.w * 2.0, min(toEdge.x, toEdge.y));
        float far = smoothstep(12.0, 45.0, depth);
        vec3 Nw = normalize(textureLod(oceanNormal, inUV, 0.0).xyz);
        Nf = normalize(mix(Nf, Nw, max(far * 0.7, edge * 0.8)));
        vec2 slope = rippleSlope(worldPos.xz, time, depth * pixelFootprint / max(V.y, 0.1), 0.04);
        Nf = normalize(Nf + vec3(-slope.x, 0.0, -slope.y));
        float NoV = dot(Nf, V);
        if (NoV < 0.1) Nf = normalize(Nf + V * (0.1 - NoV));
        nView = (f.view * vec4(Nf, 0.0)).xyz;

        // Light can't travel through more water than lies between the surface
        // and the ground behind it (keeps shallow shore water clear).
        float behind = (sceneLinear - depth) / rayToDepth;
        float pathLength = min(thickness, max(behind, 0.0) * 1.2);

        vec2 offset = nView.xy * vec2(1.0, -1.0) * f.waterScatter.w * clamp(pathLength, 0.0, 1.5) * 0.03;
        float shadow = shadowFactor(pc.frame, f, worldPos, vec3(0, 1, 0), depth);
        surfaceShadow = mix(surfaceShadow, shadow, fluidVisible ? 1.0 : 0.0);
        vec3 water = shadeWater(Nf, V, worldPos, refractedScene(inUV, offset, depth, near), pathLength, shadow, f);
        float coverage = clamp(tf.r * 3.0, 0.0, 1.0);
        float fluidWeight = depth < planeDepth ? 1.0 - planeWeight : 1.0 - planeWeight * planeWeight;
        color = mix(color, mix(planeColor, water, fluidWeight), coverage);
        if (coverage * fluidWeight > 0.5) surfaceDepth = min(surfaceDepth, depth);
        N = mix(N, Nf, fluidWeight);
        foamPos = worldPos;

        if (debugView == kViewNormals) color = Nf * 0.5 + 0.5;
    }
    if (debugView == kViewThickness) color = vec3(thickness * 0.25);

    // ---- 3. Foam, spray and fog -----------------------------------------------------------------
    if (debugView != kViewParticles && foam > 0.003) {
        color = mix(color, shadeFoam(N, foamPos, surfaceShadow, f), clamp(foam, 0.0, 1.0) * 0.95);
    }
    if (debugView == kViewFoam) color = vec3(foam);
    bool rawView = debugView == kViewNormals || debugView == kViewThickness || debugView == kViewFoam;
    if (!rawView) {
        vec4 fog = sampleFog(min(surfaceDepth, 1e6));
        color = color * fog.a + fog.rgb;
    }
    outColor = vec4(color, 1.0);
}
