#version 460
#extension GL_GOOGLE_include_directive : require
#include "character.glsl"
#include "scene.glsl"
#include "underwater.glsl"
#include "hull.glsl"
#include "surface.glsl"

layout(location = 0) in vec3 inWorldPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec3 inBindPos;
layout(location = 3) in vec3 inBindNormal;
layout(location = 4) in vec2 inShade;
layout(location = 5) flat in uvec3 inKind;
layout(location = 0) out vec4 outColor;

// Patterns lie on the bind pose, so they stay put on the body. fade: 0 when they get too fine to see.
float fadeFor(float period) { return 1.0 - smoothstep(0.25 * period, 0.6 * period, length(fwidth(inBindPos))); }

vec3 skin(vec3 color, vec4 paint, vec3 p) {
    float pale = clamp(dot(color, vec3(0.4)), 0.0, 1.0);
    vec3 flush = mix(vec3(0.62, 0.20, 0.15), color * vec3(1.25, 0.72, 0.68), 0.55);
    int marks = int(paint.w + 0.5);
    float blush = inShade.y * (marks == 2 ? 1.15 : 0.42);
    color = mix(color, flush, clamp(blush, 0.0, 0.85));
    if (p.y < 1.30 || p.z < 0.06) return color;
    if (marks == 1) { // freckles across the nose and cheeks
        vec2 q = p.xy * 125.0, c = floor(q);
        vec2 jitter = vec2(valueNoise3(vec3(c * 1.7, 3.0)), valueNoise3(vec3(c * 2.3, 9.0)));
        float size = 0.10 + 0.20 * valueNoise3(vec3(c * 3.1, 5.0));
        float dot_ = 1.0 - smoothstep(size, size + 0.12, length(fract(q) - 0.25 - 0.5 * jitter));
        float where = exp(-pow((p.y - 1.418) / 0.026, 2.0)) * smoothstep(0.135, 0.09, abs(p.x));
        color = mix(color, color * vec3(0.56, 0.42, 0.36), 0.85 * dot_ * where * fadeFor(0.008));
    } else if (marks == 3) { // a scar, from the brow to the cheek
        float along = clamp((1.530 - p.y) / 0.150, 0.0, 1.0);
        float x = -0.090 - 0.012 * sin(5.0 * along) - 0.010 * along;
        float inside = smoothstep(0.0, 0.1, along) * smoothstep(1.0, 0.85, along);
        color = mix(color, color * 1.15 + vec3(0.10, 0.035, 0.03) * (0.3 + pale), inside * (1.0 - smoothstep(0.0018, 0.0040, abs(p.x - x))));
    } else if (marks == 4) {
        color = mix(color, vec3(0.05, 0.02, 0.015), 1.0 - smoothstep(0.0028, 0.0042, distance(p.xy, vec2(0.066, 1.366))));
    }
    return color;
}

// An eye looks along +z of its own bones, and turns with them: the iris is painted on the ball
vec3 eye(vec3 iris, vec3 p) {
    vec3 c = vec3(p.x > 0.0 ? 0.062 : -0.062, 1.452, 0.137);
    vec3 d = normalize(p - c);
    float r = length(d.xy) + (d.z < 0.0 ? 2.0 : 0.0), edge = max(fwidth(r), 0.012);
    vec3 white = vec3(0.80, 0.77, 0.72) * (1.0 - 0.25 * smoothstep(0.55, 1.0, r));
    float a = atan(d.y, d.x);
    vec3 lit = iris * (1.35 + 0.9 * smoothstep(0.2, -0.5, d.y)) * (0.92 + 0.12 * sin(a * 23.0) + 0.06 * sin(a * 41.0 + 1.0));
    vec3 color = mix(lit, iris * 0.30, smoothstep(0.44, 0.54, r));
    color = mix(color, vec3(0.006), 1.0 - smoothstep(0.265 - edge, 0.265 + edge, r));
    return mix(color, white, smoothstep(0.545 - edge, 0.545 + edge, r));
}

void main() {
    FrameData f = pc.frame.f;
    vec3 P = inWorldPos, N = normalize(inNormal), V = normalize(f.cameraPos.xyz - P), p = inBindPos;
    // Cloth has two sides; elsewhere normals never look away by much
    bool cloth = inKind.z == kWeaveCloth || inKind.z == kWeaveStripes || inKind.z == kWeaveKnit || inKind.z == kWeaveHair || inKind.z == kWeaveChecks;
    if (dot(N, V) < (cloth ? 0.0 : -0.35)) N = -N;
    vec4 paint = pc.bodies.b[inKind.x].paints[inKind.y];
    vec3 color = paint.rgb;
    float gloss = 0.02, sharp = 24.0;
    vec3 across = abs(normalize(inBindNormal));

    switch (inKind.z) {
    case kWeaveSkin:
        color = skin(color, paint, p), gloss = 0.045, sharp = 18.0;
        break;
    case kWeaveHair: {
        vec2 q = vec2(atan(p.x, p.z + 0.02), p.y);
        float strands = valueNoise3(vec3(q.x * 34.0, q.y * 7.0, 1.0)) * 0.6 + 0.4 * valueNoise3(vec3(q.x * 90.0, q.y * 12.0, 4.0));
        color *= 0.62 + 0.55 * mix(0.5, strands, fadeFor(0.007));
        // The band of light that runs round hair
        float band = smoothstep(0.55, 0.95, 1.0 - abs(dot(normalize(V + f.lightDir.xyz), vec3(0.0, 1.0, 0.0)) - 0.45 - 0.12 * strands));
        color *= 1.0 + 0.28 * band * max(N.y + 0.3, 0.0);
        gloss = 0.05, sharp = 14.0;
        break;
    }
    case kWeaveCloth: {
        float warp = across.x > 0.7 ? p.z : p.x;
        float threads = sin(warp * 1900.0) * sin(p.y * 1900.0);
        color *= 1.0 + 0.10 * threads * fadeFor(0.0033);
        color *= 0.90 + 0.20 * valueNoise3(p * 17.0);
        break;
    }
    case kWeaveStripes: {
        float s = fract(p.y * 22.0 + 0.25), edge = max(fwidth(p.y) * 22.0, 0.03);
        float light = smoothstep(0.5 - edge, 0.5, s) * (1.0 - smoothstep(1.0 - edge, 1.0, s));
        // sleeves: across the arm, which hangs nearly straight
        color = mix(color, pc.bodies.b[inKind.x].paints[kPaintWhite].rgb, light);
        color *= 0.92 + 0.16 * valueNoise3(p * 17.0);
        break;
    }
    case kWeaveKnit: {
        float around = across.x > 0.7 ? p.z : p.x;
        vec2 q = vec2(around, p.y) * vec2(95.0, 120.0);
        float stitch = abs(fract(q.y + 0.5 * abs(fract(q.x) * 2.0 - 1.0)) - 0.5) * 2.0;
        float rib = abs(fract(q.x) - 0.5) * 2.0;
        color *= mix(1.0, 0.70 + 0.34 * stitch + 0.16 * rib, fadeFor(0.0085));
        break;
    }
    case kWeaveLeather:
        color *= 0.80 + 0.40 * valueNoise3(p * 26.0) * (0.85 + 0.3 * valueNoise3(p * 210.0));
        gloss = 0.10, sharp = 26.0;
        break;
    case kWeaveMetal:
        color *= 0.55 + 0.75 * smoothstep(-0.4, 0.9, N.y + 0.5 * dot(reflect(-V, N), f.lightDir.xyz)), gloss = 0.55, sharp = 34.0;
        break;
    case kWeaveEye:
        color = eye(pc.bodies.b[inKind.x].paints[kPaintIris].rgb, p), gloss = 0.0;
        break;
    case kWeaveStraw: {
        vec3 c = p - vec3(0.0, 1.50, 0.0);
        float ring = length(c.xz) + c.y, turn = atan(c.x, c.z);
        float plait = sin(ring * 560.0 + 0.9 * sin(turn * 60.0)) * 0.5 + 0.5;
        color *= mix(0.95, 0.72 + 0.42 * plait, fadeFor(0.011)) * (0.88 + 0.24 * valueNoise3(vec3(turn * 20.0, ring * 60.0, 2.0)));
        break;
    }
    case kWeaveChecks: {
        vec2 q = vec2(across.x > 0.7 ? p.z : p.x, across.y > 0.7 ? p.z : p.y) * 30.0;
        vec2 bars = smoothstep(vec2(0.42), vec2(0.5), abs(fract(q) - 0.5) * 1.6);
        color *= 1.0 - 0.28 * mix(0.4, 0.5 * (bars.x + bars.y), fadeFor(0.033));
        break;
    }
    }
    color *= inKind.z == kWeaveSkin ? mix(1.0, inShade.x, 0.5) : inShade.x;

    vec3 lit = litSurface(pc.frame, f, P, N, V, color, false, false, gloss, sharp, inKind.z == kWeaveSkin || inKind.z == kWeaveEye ? 0.85 : inKind.z == kWeaveHair ? 0.6 : 0.4);
    if (inKind.z == kWeaveSkin) { // light that goes in and comes out redder, where the shade begins
        float edge = dot(N, f.lightDir.xyz);
        lit += color * vec3(0.30, 0.075, 0.035) * mainLight(f) * smoothstep(-0.30, 0.02, edge) * smoothstep(0.38, 0.04, edge) * 0.35 * shadowFactor(pc.frame, f, P, N, -(f.view * vec4(P, 1.0)).z);
    }
    if (inKind.z == kWeaveEye) { // a glint, up and to the side of where the light comes from
        vec3 c = vec3(p.x > 0.0 ? 0.062 : -0.062, 1.452, 0.137), d = normalize(p - c);
        float edge = max(fwidth(d.x), 0.02), glint = 1.0 - smoothstep(0.115 - edge, 0.115 + edge, distance(d.xy, vec2(0.17, 0.21)));
        glint = max(glint, 0.55 * (1.0 - smoothstep(0.055 - edge, 0.055 + edge, distance(d.xy, vec2(-0.17, -0.17)))));
        lit += glint * step(0.0, d.z) * (0.75 * ambientLight(vec3(0.0, 1.0, 0.0), f) + 0.22 * mainLight(f));
    }
    outColor = vec4(lit, 1.0);
}
