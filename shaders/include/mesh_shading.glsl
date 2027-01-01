// How everything made of meshes looks: mesh.frag, and with CUT mesh_cut.frag.
#include "mesh.glsl"
#include "scene.glsl"
#include "underwater.glsl"
#include "hull.glsl"
#include "surface.glsl"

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

const float kInPool = 32.0; // world/Props.hpp

// Same order as paints() in boats/Shipyard.cpp
const vec3 kPaints[12] = vec3[](vec3(0.70, 0.64, 0.51), vec3(0.80, 0.79, 0.75), vec3(0.46, 0.035, 0.03), vec3(0.42, 0.13, 0.05), vec3(0.74, 0.40, 0.05), vec3(0.05, 0.19, 0.07),
                                vec3(0.03, 0.28, 0.28), vec3(0.20, 0.45, 0.68), vec3(0.025, 0.06, 0.20), vec3(0.21, 0.05, 0.24), vec3(0.75, 0.27, 0.36), vec3(0.025, 0.025, 0.03));

// Dyed cloth: colour + 16 * colour of the pattern + 256 * pattern. The seams stay to be seen.
vec3 dyed(vec3 cloth, vec3 p, int code) {
    int base = code & 15, second = code >> 4 & 15, pattern = code >> 8 & 7;
    float shade = clamp(dot(cloth, vec3(0.3, 0.55, 0.15)) / 0.62, 0.55, 1.15);
    vec3 a = base == 0 ? cloth : kPaints[min(base, 11)] * shade, b = kPaints[min(second, 11)] * shade;
    float d; // to the edge of the pattern, positive inside
    const float kWide = 1.1;
    if (pattern == 0) return a;
    if (pattern == 1) d = 0.5 * kWide - abs(mod(p.x + 0.5 * kWide, 2.0 * kWide) - 0.5 * kWide);
    else if (pattern == 2) d = 0.5 * kWide - abs(mod(p.y, 2.0 * kWide) - 0.5 * kWide);
    else if (pattern == 3) d = 0.5 * kWide - abs(mod(0.707 * (p.x + p.y), 2.0 * kWide) - 0.5 * kWide);
    else if (pattern == 4) {
        vec2 q = mod(p.xy, 2.0 * kWide) - kWide;
        d = min(abs(q.x), abs(q.y));
        d = min(d, min(kWide - abs(q.x), kWide - abs(q.y))) * sign(q.x * q.y);
    } else {
        vec2 cell = floor(p.xy / 1.5);
        d = 0.42 - length(p.xy - 1.5 * (cell + 0.5) - vec2(0.0));
    }
    return mix(a, b, smoothstep(-0.5, 0.5, d / max(fwidth(d), 1e-4)));
}

void main() {
    FrameData f = pc.frame.f;
    vec3 P = inWorldPos;
#ifdef CUT
    if (P.y > f.cut.z && inParams.x < 64.0) { // what is only planned is always to be seen
        vec2 d = P.xz - f.cut.xy;
        if (abs(f.cutFrame.x * d.x - f.cutFrame.y * d.y) < f.cutFrame.z && abs(f.cutFrame.y * d.x + f.cutFrame.x * d.y) < f.cutFrame.w) discard;
    }
#endif
    vec3 N = normalize(inNormal);
    vec3 V = normalize(f.cameraPos.xyz - P);
    vec3 albedo = inColor * (0.85 + 0.3 * fract(inParams.x));
    if (inMaterial == kMatFish && inParams.y > 0.0) albedo = mix(albedo, albedo * tintPalette(fract(inParams.y)) * 2.0, 0.6);

    if (inMaterial == kMatWing && inParams.z > 0.0) albedo *= tintPalette(fract(inParams.z));

    if (inMaterial == kMatSail && inParams.w >= 1.0) albedo = dyed(albedo, inLocalPos, int(inParams.w));
    if (inParams.y <= -1.0 && (inMaterial == kMatStandard || inMaterial == kMatWood || inMaterial == kMatFish)) { // painted: what is white on a boat or a yard (w = 0), all of a flag. 16: her bottom is coppered
        int code = int(-inParams.y + 0.5), paint = code & 15;
        float light = dot(albedo, vec3(0.3, 0.55, 0.15));
        bool boat = inParams.w == 0.0;
        if (paint > 0) albedo = mix(albedo, kPaints[min(paint, 11)] * clamp(light / (boat ? 0.70 : 0.30), 0.6, 1.15), boat ? smoothstep(0.42, 0.55, light) : 1.0);
        if (code >= 16 && light > 0.42 && inLocalPos.y < 0.12) albedo = vec3(0.50, 0.20, 0.09) * (0.8 + 0.4 * valueNoise3(inLocalPos * 9.0));
    }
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
    if (inMaterial == kMatPaper) albedo *= 0.95 + 0.07 * valueNoise3(P * vec3(23.0, 9.0, 23.0)); // fibres
    if (inMaterial == kMatWood) albedo = woodGrain(albedo, inLocalPos, inGrain);
    if (inMaterial == kMatBilge) { // like the sea outside: dark, with drifting lines of foam
        float t = f.cameraPos.w;
        float pattern = foamPattern(1.1 * inLocalPos.xz + vec2(0.12 * t, 0.07 * t));
        albedo = mix(inColor * (0.8 + 0.5 * pattern), vec3(0.42, 0.62, 0.62), 0.6 * smoothstep(0.76, 0.80, pattern));
    }

    if (inParams.x >= 64.0) {} // kPlanned, kForbidden: see the end
    else if (inParams.x >= kInPool) { // light that the ripples gather, and a wet edge
        float depth = inMaterial == kMatPoolBed ? (inGrain > 0.5 ? kPoolWater - inLocalPos.y : -1.0) : inMaterial == kMatTender || inMaterial == kMatFoliage ? kPoolWater - inLocalPos.y : 0.15;
        if (inMaterial == kMatPoolBed && inGrain > 0.02) albedo *= mix(0.50, 1.0, smoothstep(0.015, 0.075, -depth + 0.02 * (valueNoise3(P * 9.0) - 0.5)));
        if (depth > 0.0) {
            float t = f.cameraPos.w, footprint = length(fwidth(P.xz));
            vec2 q = P.xz + 0.25 * depth * f.lightDir.xz;
            float net = cellLines(q * 5.2, 1.5 * t, 0.17, footprint * 5.2) + 0.45 * cellLines(q * 8.5 + 7.0, 1.9 * t, 0.14, footprint * 8.5);
            net = mix(proceduralCaustics(q * 2.4, t) - 1.0, net * 0.95 - 0.12, f.style.x);
            albedo *= vec3(0.82, 0.92, 0.92) * (1.0 + net * smoothstep(0.0, 0.06, depth) * (0.35 + 0.65 * (1.0 - f.lightColor.w)));
        }
    } else if (inParams.x >= 16.0) albedo *= vec3(0.36, 0.33, 0.34); // kScorched
    else if (inParams.x >= 8.0 && inMaterial != kMatLamp && inMaterial != kMatFlame && inMaterial != kMatGlow && inMaterial != kMatSmoke && inMaterial != kMatBilge) { // kSnowed: it lies wherever it can
        float up = gl_FrontFacing || inMaterial == kMatFoliage ? N.y : -N.y;
        if (inMaterial == kMatFoliage && dot(N, V) < 0.0) up = max(up, 0.0);
        float bed = smoothstep(0.02, 0.10, up - 0.36 - 0.42 * (valueNoise3(P * 1.9) - 0.5));
        if (bed > 0.0 && houseRoom(P, f) == 0) albedo = mix(albedo, vec3(0.74, 0.79, 0.88), bed);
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

    vec3 color = litSurface(pc.frame, f, P, N, V, albedo, foliage, inMaterial == kMatFoliage, inMaterial == kMatMetal ? 0.32 : inMaterial == kMatStandard && inGrain < 0.0 ? 0.0 : 0.08, // < 0: earth, which does not shine
                            inMaterial == kMatMetal ? 24.0 : 40.0, 0.0);
    if (inMaterial == kMatTender) color += inColor * inGrain * inGrain * f.moonDir.w * (0.24 + 0.10 * sin(1.3 * f.cameraPos.w + 5.0 * P.x + 3.0 * P.z));
    if (inMaterial == kMatPaper) { // thin: from outside the lamps shine through by night, from inside the day
        bool inside = houseRoom(P, f) != 0;
        float pool = 0.62 + 0.55 * valueNoise3(P * 0.9 + 7.0 * fract(inParams.x));
        if (inside) color += albedo * (0.22 * mainLight(f) * max(f.lightDir.y, 0.0) + 0.75 * ambientLight(vec3(0.0, 1.0, 0.0), f)) * (1.0 - f.moonDir.w);
        else color += albedo * vec3(1.0, 0.44, 0.13) * 0.36 * pool * f.moonDir.w;
    }
    if (inMaterial == kMatLantern) color = mix(color, inColor * vec3(0.42, 0.29, 0.20), 0.94 * f.moonDir.w * inParams.z); // its own lamp hangs inside: do not light it again
    if (inMaterial == kMatLamp) color += inColor * 4.5 * f.moonDir.w * inParams.z;
    if (inParams.x >= 64.0) { // kPlanned, kForbidden (world/Props.hpp): chalk lines wander over what is not there yet
        bool fits = inParams.x < 128.0;
        vec3 ink = (fits ? vec3(0.16, 0.62, 0.58) : vec3(0.85, 0.12, 0.07)) * (0.25 + 0.75 * (1.0 - f.moonDir.w));
        float line = smoothstep(0.80, 0.92, abs(fract((P.x + P.y + P.z) * 0.9 - 0.25 * f.cameraPos.w) * 2.0 - 1.0));
        float edge = pow(1.0 - abs(dot(N, V)), 2.0);
        color = mix(color, ink * (0.45 + 0.75 * edge + 0.55 * line), fits ? 0.62 : 0.74);
    }
    outColor = vec4(color, 1.0);
}
