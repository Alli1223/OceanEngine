// Boats in the water. Hull must match HullWater in engine/render/HullWater.hpp.
#ifndef HULL_GLSL
#define HULL_GLSL

#include "surf.glsl"

// The hulls are read where they lie (hulls.h[i].field), never copied whole: a Hull is 1.4 kB,
// and a copy indexed at run time (sections[i], wake[k]) would sit in slow local memory.
vec2 hullLocalXZ(HullBuffer hulls, uint i, vec3 P, out float y) {
    vec4 rotation = hulls.h[i].rotation;
    vec3 v = P - hulls.h[i].position.xyz, q = -rotation.xyz;
    vec3 l = v + 2.0 * cross(q, cross(q, v) + rotation.w * v);
    y = l.y;
    return l.xz;
}

// Half width of the hull at a point along it; negative where there is no hull.
float hullHalfWidth(HullBuffer hulls, uint hull, float z, float y) {
    vec4 extent = hulls.h[hull].extent;
    float t = (z - extent.x) / (extent.y - extent.x) * 31.0;
    if (t < 0.0 || t > 31.0) return -1.0;
    int i = min(int(t), 30);
    vec3 s = mix(hulls.h[hull].sections[i].xyz, hulls.h[hull].sections[i + 1].xyz, t - float(i));
    if (y < s.y || y > s.z) return -1.0;
    return s.x * pow((y - s.y) / (s.z - s.y), extent.z);
}

// Inside a cabin or below deck?
bool indoors(vec3 P, FrameData f) {
    for (uint i = 0u; i < f.counts.z; ++i) {
        vec3 d = P - f.hulls.h[i].position.xyz;
        float reach = f.hulls.h[i].extent.y + 2.0;
        if (f.hulls.h[i].rooms[0].y <= f.hulls.h[i].rooms[0].x || dot(d, d) > reach * reach) continue;
        float y;
        vec2 l = hullLocalXZ(f.hulls, i, P, y);
        for (int k = 0; k < 4; ++k) {
            vec4 r = f.hulls.h[i].rooms[k];
            if (l.y > r.x && l.y < r.y && y > r.z && y < r.w) return abs(l.x) < hullHalfWidth(f.hulls, i, l.y, y) - 0.05;
        }
    }
    return false;
}

// How far below the water a point on a solid object is. The sea level will do for the sea floor,
// but a ship in the trough of a storm wave is far below it and still dry.
float waterDepth(vec3 P, FrameData f) {
    float depth = f.fogParams.z - P.y;
    if (depth <= 0.0) return depth;
    for (uint i = 0u; i < f.counts.z; ++i) {
        vec4 extent = f.hulls.h[i].extent;
        vec3 d = P - f.hulls.h[i].position.xyz;
        float reach = extent.y + 5.0;
        if (dot(d, d) > reach * reach) continue;
        float y;
        vec2 l = hullLocalXZ(f.hulls, i, P, y);
        if (abs(l.x) < hullHalfWidth(f.hulls, i, l.y, y) - 0.05) return -1.0; // the inside is dry
        if (abs(l.x) < max(7.0, f.hulls.h[i].sections[16].x + 2.4) && l.y > extent.x - 2.0 && l.y < extent.y + 4.0) return min(depth, -y);
    }
    return depth;
}

vec4 hullSection(HullBuffer hulls, uint hull, float z) {
    vec4 extent = hulls.h[hull].extent;
    float t = clamp((z - extent.x) / (extent.y - extent.x), 0.0, 1.0) * 31.0;
    int i = min(int(t), 30);
    return mix(hulls.h[hull].sections[i], hulls.h[hull].sections[i + 1], t - float(i));
}

// Water makes way for hulls: it piles up against them where they push into it, and
// parts instead of running over the rail. Returns the new height of surface point P.
float hullDisplacedHeight(vec3 P, FrameData f) {
    for (uint i = 0u; i < f.counts.z; ++i) {
        vec3 centre = f.hulls.h[i].position.xyz;
        vec4 extent = f.hulls.h[i].extent;
        float reach = max(extent.y, -extent.x) + 8.0;
        vec2 d = P.xz - centre.xz;
        if (dot(d, d) > reach * reach) continue;
        float y;
        vec2 l = hullLocalXZ(f.hulls, i, P, y);
        float z = clamp(l.y, extent.x, extent.y);
        vec4 s = hullSection(f.hulls, i, z);
        float width = s.x * pow(clamp((y - s.y) / (s.z - s.y), 0.05, 1.0), extent.z);
        float away = length(vec2(max(abs(l.x) - width, 0.0), l.y - z));
        // A ridge against the hull, with the trough it was taken from further out.
        float a = 0.7 + 0.8 * s.w, q = (away - 2.6 * a) / (1.1 * a);
        float rise = s.w * (exp(-away * away / (a * a)) - 0.3 * exp(-q * q));
        P.y += rise;
        y += rise;
        // Never higher than just below the rail, rising away from it.
        float limit = s.z - 0.3 + 0.6 * away, k = 0.35;
        float m = clamp(0.5 + 0.5 * (limit - y) / k, 0.0, 1.0);
        P.y += mix(limit, y, m) - k * m * (1.0 - m) - y;
    }
    return P.y;
}

// No sea inside a boat.
bool insideHull(vec3 P, FrameData f) {
    for (uint i = 0u; i < f.counts.z; ++i) {
        vec3 d = P - f.hulls.h[i].position.xyz;
        float bow = f.hulls.h[i].extent.y;
        if (dot(d, d) > bow * bow * 1.6 + 9.0) continue;
        float y;
        vec2 l = hullLocalXZ(f.hulls, i, P, y);
        if (abs(l.x) < hullHalfWidth(f.hulls, i, l.y, y) - 0.03) return true;
    }
    return false;
}

float wakeFoam(vec3 P, float footprint, FrameData f) {
    float cover = 0.0;
    for (uint i = 0u; i < f.counts.z; ++i) {
        if (any(lessThan(P.xz, f.hulls.h[i].bounds.xy)) || any(greaterThan(P.xz, f.hulls.h[i].bounds.zw))) continue;
        vec4 extent = f.hulls.h[i].extent;
        float power = clamp(f.hulls.h[i].position.w / 7.0, 0.0, 1.0);

        // Along the waterline, strongest where the bow cuts the water.
        float y;
        vec2 l = hullLocalXZ(f.hulls, i, P, y);
        float z = clamp(l.y, extent.x + 0.05, extent.y - 0.05);
        float side = length(vec2(max(abs(l.x) - max(hullHalfWidth(f.hulls, i, z, clamp(y, -0.3, 1.0)), 0.0), 0.0), l.y - z));
        float bow = smoothstep(extent.x, extent.y, l.y);
        cover = max(cover, (0.25 + 0.75 * power) * exp(-side / (0.18 + power * (0.35 + 0.8 * (1.0 - bow)))) * (0.4 + 0.6 * bow));

        float piled = hullSection(f.hulls, i, z).w;
        cover = max(cover, smoothstep(0.25, 0.9, piled) * exp(-side / (0.5 + 1.2 * piled)));

        // Churned water behind the stern, with the bow wave spreading to both sides.
        int count = int(extent.w);
        float best = 1e9, age = 0.0, strength = 0.0;
        for (int k = 0; k + 1 < count; ++k) {
            vec4 a = f.hulls.h[i].wake[k], b = f.hulls.h[i].wake[k + 1];
            vec2 ab = b.xy - a.xy;
            float t = clamp(dot(P.xz - a.xy, ab) / max(dot(ab, ab), 1e-4), 0.0, 1.0);
            float dist = length(P.xz - a.xy - ab * t);
            if (dist < best) {
                best = dist;
                age = mix(a.z, b.z, t);
                strength = mix(a.w, b.w, t);
            }
        }
        if (best < 14.0) {
            float beam = f.hulls.h[i].sections[16].x; // a big ship leaves a broad wake
            float core = 0.45 * beam + 0.12 * age;
            cover = max(cover, strength * exp(-age / 7.0) * (1.0 - smoothstep(core * 0.5, core * 1.5, best)));
            float arm = best - (0.8 * beam + 1.15 * age);
            cover = max(cover, 0.55 * strength * exp(-age / 3.0) * exp(-arm * arm / (0.12 + 0.12 * age)));
        }
    }
    if (cover < 0.01) return 0.0;
    float pattern = mix(foamPattern(P.xz), 0.55, smoothstep(0.15, 0.8, footprint));
    float edge = 1.0 - cover;
    return smoothstep(edge, edge + 0.35, pattern + 0.12 * cover) * smoothstep(0.02, 0.15, cover) * mix(0.55, 1.0, smoothstep(0.3, 0.75, pattern));
}

#endif
