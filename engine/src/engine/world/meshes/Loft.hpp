#pragma once

#include "engine/world/meshes/MeshBuilder.hpp"

// A body drawn over a spine: for animals, whose shapes are not made of balls.
namespace ocean {

struct Rib {
    vec3 at;
    float r;           // half its width
    float tall = 1.0f; // its height, as a part of that
};
// Smooth between the ribs, closed at both ends. The colour is asked for every point, with where on the spine that is (0..1).
inline void loft(MeshBuilder& b, const std::vector<Rib>& ribs, int rings, int segments, const std::function<vec3(vec3 p, float u)>& color, MeshMaterial mat = MeshMaterial::Standard) {
    const auto n = static_cast<int>(ribs.size());
    const auto at = [&](float u) {
        const float x = std::clamp(u, 0.0f, 1.0f) * static_cast<float>(n - 1);
        const int i = std::min(static_cast<int>(x), n - 2);
        const float t = x - static_cast<float>(i);
        const auto rib = [&](int k) { return ribs[static_cast<size_t>(std::clamp(k, 0, n - 1))]; };
        const Rib p0 = rib(i - 1), p1 = rib(i), p2 = rib(i + 1), p3 = rib(i + 2);
        const auto curve = [t](auto a, auto c, auto d, auto e) { return 0.5f * (2.0f * c + (d - a) * t + (2.0f * a - 5.0f * c + 4.0f * d - e) * (t * t) + (3.0f * c - a - 3.0f * d + e) * (t * t * t)); };
        return Rib{curve(p0.at, p1.at, p2.at, p3.at), std::max(curve(p0.r, p1.r, p2.r, p3.r), 0.001f), curve(p0.tall, p1.tall, p2.tall, p3.tall)};
    };
    const uint32_t base = b.vertexCount();
    const auto ring = static_cast<uint32_t>(segments + 1);
    vec3 side{1, 0, 0};
    for (int i = 0; i <= rings; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(rings), e = 0.5f / static_cast<float>(rings);
        const Rib here = at(u), before = at(u - e), after = at(u + e);
        const vec3 along = after.at - before.at, t = glm::normalize(along);
        side = glm::normalize(side - t * glm::dot(side, t));
        const vec3 up = glm::cross(t, side);
        const float slope = std::clamp((after.r - before.r) / std::max(glm::length(along), 1e-4f), -4.0f, 4.0f);
        for (int s = 0; s <= segments; ++s) {
            const float a = 2.0f * kPi * static_cast<float>(s) / static_cast<float>(segments), c = std::cos(a), d = std::sin(a);
            const vec3 p = here.at + here.r * (side * c + up * (d * here.tall));
            b.vertex(p, side * c + up * (d / std::max(here.tall, 0.2f)) - t * slope, color(p, u), mat);
        }
    }
    for (uint32_t i = 0; i < static_cast<uint32_t>(rings); ++i)
        for (uint32_t s = 0; s < static_cast<uint32_t>(segments); ++s) b.quad(base + i * ring + s, base + i * ring + s + 1, base + (i + 1) * ring + s + 1, base + (i + 1) * ring + s);
    for (const bool end : {false, true}) {
        const Rib tip = at(end ? 1.0f : 0.0f);
        const vec3 t = glm::normalize(at(end ? 1.0f : 0.02f).at - at(end ? 0.98f : 0.0f).at) * (end ? 1.0f : -1.0f);
        const uint32_t centre = b.vertex(tip.at, t, color(tip.at, end ? 1.0f : 0.0f), mat), first = base + (end ? static_cast<uint32_t>(rings) * ring : 0u);
        for (uint32_t s = 0; s < static_cast<uint32_t>(segments); ++s) end ? b.tri(first + s, first + s + 1, centre) : b.tri(first + s + 1, first + s, centre);
    }
}

// Patches with a soft edge, for hides: > 0 inside of one
inline float patches(vec3 p, float size, float seed) {
    const vec3 q = p / size + seed;
    return std::sin(q.x * 2.1f + 1.7f * std::sin(q.z * 1.3f)) + std::sin(q.z * 1.9f + 1.3f * std::sin(q.y * 1.7f + q.x)) + 0.6f * std::sin(q.y * 2.6f + q.z * 0.8f) - 0.35f;
}

} // namespace ocean
