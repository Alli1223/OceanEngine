#version 460
#extension GL_GOOGLE_include_directive : require
#include "ui.glsl"

// The interface: letters, and boxes of wood, paper and brass. Everything is
// worked out here from distances, so that it is sharp at any size.
layout(location = 0) in vec2 inUv;
layout(location = 1) in vec4 inColor;
layout(location = 2) flat in uint inShape;
layout(location = 0) out vec4 outColor;
layout(set = 0, binding = 0) uniform sampler2D uFont;

// ocean::ui::Material
const uint kFlat = 0, kText = 1, kBox = 2, kShadow = 3, kWood = 4, kPaper = 5, kBrass = 6, kRope = 7;

vec3 toLinear(vec3 c) { return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(0.04045, c)); }
vec4 colorOf(uint packed) { return unpackUnorm4x8(packed); }

float hash(vec2 p) {
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float cloud(vec2 p) { return 0.5 * noise(p) + 0.3 * noise(p * 2.1 + 17.0) + 0.2 * noise(p * 4.3 + 41.0); }

float boxDistance(vec2 p, vec2 b, float r) {
    vec2 q = abs(p) - b + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}
float inside(float d) { return clamp(0.5 - d / pc.pixel, 0.0, 1.0); }

// Boards with a drawn grain: flat tones and a few dark lines, like the ships'.
vec3 wood(UiShape s, vec2 p, vec3 base) {
    float height = s.plank > 0.0 ? s.plank : 2.0 * s.halfSize.y;
    float y = p.y + s.halfSize.y, row = floor(y / height), v = y - row * height;
    float own = hash(vec2(row + 3.0, s.seed * 7.13 + 1.7));
    vec2 g = vec2(p.x * 0.011 + own * 91.0 + s.seed * 13.0, v * 0.13 + own * 37.0);
    float bend = 1.6 * noise(g * vec2(1.0, 0.45));
    // A knot here and there, with the grain running round it
    vec2 cell = vec2(floor(p.x / 170.0), row + s.seed * 11.0);
    vec2 knot = vec2((cell.x + 0.2 + 0.6 * hash(cell + 5.0)) * 170.0, height * (0.3 + 0.4 * hash(cell + 9.0)));
    float has = step(0.72, hash(cell + 2.0));
    vec2 k = (vec2(p.x, v) - knot) * vec2(0.42, 1.0);
    float round_ = has * exp(-dot(k, k) / 60.0);
    float line = (g.y + bend + 0.9 * round_) * 3.1;
    float grain = abs(fract(line) - 0.5) * 2.0;
    float broken = smoothstep(0.35, 0.62, noise(vec2(p.x * 0.02 + own * 7.0, floor(line) * 3.7)));
    vec3 c = base * (0.86 + 0.24 * own);
    c *= 1.0 + 0.10 * (smoothstep(0.45, 0.55, noise(g * vec2(2.0, 1.4) + 9.0)) - 0.5);
    c *= 1.0 - 0.22 * broken * smoothstep(0.72, 0.95, grain);
    c *= 1.0 - 0.45 * has * smoothstep(5.5, 3.0, length(k));
    if (s.plank > 0.0) { // the gaps between boards
        float gap = min(v, height - v);
        if (s.halfSize.y * 2.0 - y < 2.0 || y < 2.0) gap = 9.0;
        c *= mix(0.45, 1.0, smoothstep(0.6, 1.8, gap));
        c *= 1.0 + 0.12 * (1.0 - smoothstep(0.0, 1.5, abs(v - 3.0)));
    }
    return c;
}

vec3 paper(UiShape s, vec2 p, float d, vec3 base) {
    vec2 q = p + s.seed * 53.0;
    vec3 c = base * (0.93 + 0.12 * cloud(q * 0.012));
    c *= 1.0 - 0.05 * smoothstep(0.62, 0.75, noise(q * vec2(0.35, 0.05))) - 0.03 * noise(q * 0.9);
    float stain = smoothstep(0.60, 0.72, cloud(q * 0.007 + 70.0));
    c *= mix(vec3(1.0), vec3(0.95, 0.90, 0.80), stain);
    // Darker towards the edge
    float rim = 14.0 + 26.0 * cloud(q * 0.02 + 9.0);
    c *= mix(vec3(0.76, 0.62, 0.42), vec3(1.0), smoothstep(0.0, rim, -d));
    return c;
}

void main() {
    if (inShape == 0) {
        outColor = vec4(toLinear(inColor.rgb), inColor.a);
        return;
    }
    UiShape s = pc.shapes.s[inShape];
    vec4 fill = colorOf(s.fill), edge = colorOf(s.edge);

    if (s.material == kText) { // radius: how far the field reaches
        float d = (texture(uFont, inUv).r * 255.0 - 128.0) / 128.0 * s.radius;
        float blur = max(pc.pixel, 2.0 * s.soft);
        float letter = clamp(d / blur + 0.5, 0.0, 1.0);
        if (s.border <= 0.0) {
            outColor = vec4(toLinear(fill.rgb), fill.a * letter);
            return;
        }
        float all = clamp((d + s.border) / blur + 0.5, 0.0, 1.0);
        outColor = vec4(mix(toLinear(edge.rgb), toLinear(fill.rgb), letter), mix(edge.a, fill.a, letter) * all);
        return;
    }

    vec2 p = inUv;
    float d = boxDistance(p, s.halfSize, s.radius);
    if (s.material == kShadow) {
        float t = clamp(0.5 - 0.5 * d / max(s.soft, 0.001), 0.0, 1.0);
        outColor = vec4(toLinear(fill.rgb), fill.a * t * t * (3.0 - 2.0 * t));
        return;
    }
    if (s.material == kRope) {
        float across = p.y / s.halfSize.y;
        float strand = fract((p.x + p.y * 1.1) / (3.2 * s.halfSize.y));
        vec3 c = toLinear(fill.rgb) * (1.0 - 0.55 * across * across) * mix(0.35, 1.0, smoothstep(0.0, 0.22, min(strand, 1.0 - strand)));
        outColor = vec4(c, fill.a * inside(d));
        return;
    }
    if (s.material == kPaper) d += s.soft * (0.25 + 1.5 * max(cloud(p * 0.055 + s.seed * 31.0) - 0.38, 0.0) + 0.5 * noise(p * 0.4 + s.seed));

    float t = clamp(0.5 + 0.5 * p.y / s.halfSize.y, 0.0, 1.0);
    vec3 c = toLinear(mix(fill.rgb, colorOf(s.lower).rgb, t));
    float a = mix(fill.a, colorOf(s.lower).a, t);
    if (s.material == kWood) {
        c = wood(s, p, c);
        // Worn edges: light from above, dark below
        float bevel = smoothstep(-4.5, -1.0, d + s.border);
        c *= 1.0 + bevel * mix(0.35, -0.38, smoothstep(0.25, 0.75, t));
    } else if (s.material == kPaper) {
        c = paper(s, p, d, c);
    } else if (s.material == kBrass) {
        float shine = exp(-pow((t - 0.28) * 7.0, 2.0)) + 0.35 * exp(-pow((t - 0.80) * 9.0, 2.0));
        c = c * (1.12 - 0.62 * t) + vec3(0.55, 0.42, 0.20) * shine * 0.55;
        c *= 0.94 + 0.10 * noise(p * 0.35 + s.seed);
    }
    if (s.glow > 0.0) { // a lamp held to it
        float lamp = exp(-dot(p / vec2(s.halfSize.x, s.halfSize.y * 1.5), p / vec2(s.halfSize.x, s.halfSize.y * 1.5)) * 0.9);
        c += s.glow * lamp * (c * vec3(1.3, 0.85, 0.40) + vec3(0.050, 0.026, 0.006));
    }
    float rim = s.border > 0.0 ? 1.0 - inside(d + s.border) : 0.0;
    float alpha = mix(a, edge.a, rim);
    vec3 mixed = alpha > 0.0 ? mix(c * a, toLinear(edge.rgb) * edge.a, rim) / alpha : c;
    outColor = vec4(mixed, alpha * inside(d));
}
