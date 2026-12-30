#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// What can be gathered ashore (foraging/), and where the honey comes from. They stand on y = 0, a
// little larger than life: they have to be found in the grass.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard, kLeafy = MeshMaterial::Foliage;
const vec3 kLeaf{0.09f, 0.24f, 0.05f}, kStem{0.20f, 0.26f, 0.09f};

vec3 around(float a, float r = 1.0f, float y = 0.0f) { return {r * std::cos(a), y, r * std::sin(a)}; }
std::function<vec3(vec3)> plain(vec3 c) { return [c](vec3) { return c; }; }

void ball(MeshBuilder& b, vec3 at, vec3 radii, vec3 color, int detail = 2) { b.sphere(at, radii, detail, plain(color), kStd); }
void stalk(MeshBuilder& b, std::vector<vec3> spine, float r0, float r1, vec3 color, int sides = 6) {
    std::vector<float> radius;
    for (size_t i = 0; i < spine.size(); ++i) radius.push_back(glm::mix(r0, r1, static_cast<float>(i) / static_cast<float>(spine.size() - 1)));
    b.tube(spine, radius, sides, [&](int, int) { return color; }, kStd, true, true);
}
// A pointed leaf, folded along its middle.
void leaf(MeshBuilder& b, vec3 from, vec3 to, float width, vec3 color, float fold = 0.25f) {
    const vec3 way = to - from, side = glm::normalize(glm::cross(way, vec3(0, 1, 0)) + vec3(1e-5f, 0, 0)) * width;
    const vec3 mid = from + 0.45f * way, up = vec3(0, 1, 0) * (fold * width);
    b.flatTri(from, mid + side + up, mid, color, kLeafy, {0, 0.6f, 0}), b.flatTri(mid, mid + side + up, to, color, kLeafy, {0, 0.6f, 0});
    b.flatTri(from, mid, mid - side + up, color * 0.86f, kLeafy, {0, 0.6f, 0}), b.flatTri(mid, to, mid - side + up, color * 0.86f, kLeafy, {0, 0.6f, 0});
}
void leaves(MeshBuilder& b, int count, vec3 at, float length, float rise, float width, vec3 color, float turn = 0.0f) {
    for (int i = 0; i < count; ++i) {
        const float a = turn + 2.0f * kPi * static_cast<float>(i) / static_cast<float>(count) + b.rng().range(-0.15f, 0.15f);
        leaf(b, at, at + around(a, length, rise * b.rng().range(0.8f, 1.2f)), width, jitterColor(b.rng(), color, 0.15f));
    }
}
// Petals about a line that leans out of the plant.
void flower(MeshBuilder& b, vec3 at, vec3 axis, int petals, float radius, float width, vec3 color, vec3 heart, float cup = 0.25f) {
    axis = glm::normalize(axis);
    const vec3 u = anyPerpendicular(axis), v = glm::cross(axis, u);
    for (int i = 0; i < petals; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(petals);
        const vec3 out = u * std::cos(a) + v * std::sin(a), side = glm::cross(axis, out) * width, lift = axis * (cup * radius);
        const vec3 c = color * (i % 2 ? 0.92f : 1.05f), tip = at + out * radius + lift, wide = at + out * (0.62f * radius) + 0.8f * lift;
        b.flatTri(at, wide - side, wide + side, glm::mix(c, heart, 0.25f), kLeafy, axis), b.flatTri(wide - side, tip - 0.55f * side, tip + 0.55f * side, c, kLeafy, axis), b.flatTri(wide - side, tip + 0.55f * side, wide + side, c, kLeafy, axis);
    }
}
void mushroom(MeshBuilder& b, vec3 at, float s, vec3 cap, vec3 stem) {
    stalk(b, {at, at + vec3(0, 0.05f, 0) * s, at + vec3(0, 0.11f, 0) * s}, 0.036f * s, 0.024f * s, stem, 8);
    b.sphere(at + vec3(0, 0.115f, 0) * s, vec3(0.078f, 0.055f, 0.078f) * s, 2, [=](vec3 d) { return d.y > -0.12f ? cap * (0.82f + 0.35f * std::max(d.y, 0.0f)) : stem * 0.9f; }, kStd, [](vec3 d) { return d.y < 0.0f ? 1.0f - 0.55f * -d.y : 1.0f; });
}
void sway(MeshBuilder& b, float amount) { b.setSway(0, [=](vec3 p) { return std::max(p.y, 0.0f) * amount; }); }

void honeycomb(MeshBuilder& b) { // a slab of cells, dripping
    const vec3 wax{0.78f, 0.47f, 0.09f}, honey{0.72f, 0.27f, 0.02f};
    const float r = 0.034f;
    for (int row = -2; row <= 2; ++row)
        for (int i = -2; i <= 2; ++i) {
            const float x = (static_cast<float>(i) + (row & 1 ? 0.5f : 0.0f)) * 1.75f * r, y = 0.13f + 1.52f * r * static_cast<float>(row);
            if (std::hypot(x, 1.2f * (y - 0.13f)) > 0.115f) continue;
            const bool full = b.rng().chance(0.65f);
            for (const float side : {1.0f, -1.0f}) {
                const vec3 c{x, y, side * 0.028f};
                for (int k = 0; k < 6; ++k) {
                    const float a = kPi / 3.0f * (static_cast<float>(k) + 0.5f), e = a + kPi / 3.0f;
                    const vec3 p{std::cos(a), std::sin(a), 0}, q{std::cos(e), std::sin(e), 0};
                    const vec3 in = c - vec3(0, 0, side * (full ? 0.004f : 0.018f));
                    if (side > 0) b.flatQuad(c + p * r, c + q * r, c + q * r * 0.78f, c + p * r * 0.78f, wax, kStd), b.flatTri(in + p * r * 0.8f, in + q * r * 0.8f, in, full ? honey : wax * 0.45f, kStd);
                    else b.flatQuad(c + q * r, c + p * r, c + p * r * 0.78f, c + q * r * 0.78f, wax, kStd), b.flatTri(in + q * r * 0.8f, in + p * r * 0.8f, in, full ? honey : wax * 0.45f, kStd);
                    if (side > 0) b.flatQuad(c + q * r, c + p * r, c + p * r - vec3(0, 0, 0.056f), c + q * r - vec3(0, 0, 0.056f), wax * 0.8f, kStd);
                }
            }
        }
    for (const float x : {-0.045f, 0.03f}) ball(b, {x, 0.022f, 0.012f}, {0.011f, 0.026f, 0.011f}, honey * 1.2f, 1);
}
void blackberries(MeshBuilder& b) {
    for (int i = 0; i < 9; ++i) {
        const float a = 2.4f * static_cast<float>(i), r = b.rng().range(0.16f, 0.36f), h = b.rng().range(0.16f, 0.36f);
        stalk(b, {{0, 0, 0}, around(a, 0.55f * r, h), around(a, r, 0.75f * h)}, 0.009f, 0.005f, {0.24f, 0.12f, 0.10f}, 4);
        for (int k = 0; k < 3; ++k) leaf(b, around(a, 0.5f * r, 0.95f * h), around(a + 0.9f * static_cast<float>(k - 1), 0.5f * r + 0.13f, h + 0.02f), 0.045f, jitterColor(b.rng(), kLeaf, 0.2f));
        const vec3 at = around(a, r, 0.75f * h - 0.02f);
        const vec3 ink = i % 4 == 3 ? vec3(0.42f, 0.03f, 0.05f) : vec3(0.055f, 0.02f, 0.09f); // some are not ripe
        for (int k = 0; k < 7; ++k) ball(b, at + (k ? around(1.05f * static_cast<float>(k), 0.017f, k % 2 ? 0.008f : -0.010f) : vec3(0, -0.022f, 0)), vec3(0.016f), ink * (k % 2 ? 1.0f : 1.7f), 1);
    }
    sway(b, 0.2f);
}
void apple(MeshBuilder& b) {
    b.sphere({0, 0.075f, 0}, vec3(0.082f, 0.075f, 0.082f), 3, [](vec3 d) { return glm::mix(vec3(0.62f, 0.05f, 0.03f), vec3(0.60f, 0.52f, 0.08f), glm::smoothstep(0.1f, 0.9f, 0.5f + 0.5f * std::sin(2.0f * d.x + 1.0f) - 0.3f * d.y)); }, kStd, [](vec3 d) { return 1.0f - 0.26f * std::exp(-14.0f * (1.0f - std::abs(d.y))); });
    stalk(b, {{0, 0.12f, 0}, {0.012f, 0.18f, 0}}, 0.006f, 0.005f, {0.16f, 0.09f, 0.04f}, 5);
    leaf(b, {0.006f, 0.155f, 0}, {0.095f, 0.185f, 0.03f}, 0.028f, kLeaf * 1.4f);
}
void hazelnuts(MeshBuilder& b) {
    for (int i = 0; i < 4; ++i) {
        const vec3 at = i < 3 ? around(2.1f * static_cast<float>(i), 0.050f, 0.045f) : vec3(0, 0.105f, 0);
        b.sphere(at, vec3(0.044f, 0.050f, 0.044f), 2, [](vec3 d) { return d.y > 0.55f ? vec3(0.50f, 0.36f, 0.20f) : vec3(0.36f, 0.17f, 0.06f); }, kStd, [](vec3 d) { return 1.0f + 0.14f * std::max(-d.y, 0.0f); });
        leaves(b, 5, at - vec3(0, 0.05f, 0), 0.055f, 0.045f, 0.018f, {0.30f, 0.42f, 0.12f}, static_cast<float>(i));
    }
    leaf(b, {0, 0.02f, 0}, {0.17f, 0.05f, 0.08f}, 0.065f, kLeaf * 1.3f), leaf(b, {0, 0.02f, 0}, {-0.10f, 0.04f, 0.15f}, 0.060f, kLeaf * 1.2f);
}
void lavender(MeshBuilder& b) {
    for (int i = 0; i < 11; ++i) {
        const float a = 2.4f * static_cast<float>(i), lean = b.rng().range(0.03f, 0.14f), h = b.rng().range(0.24f, 0.36f);
        const vec3 top = around(a, lean, h);
        stalk(b, {{0, 0, 0}, around(a, 0.35f * lean, 0.6f * h), top}, 0.007f, 0.005f, {0.24f, 0.34f, 0.17f}, 4);
        for (int k = 0; k < 6; ++k) ball(b, top + vec3(0, 0.019f * static_cast<float>(k), 0) + around(2.0f * static_cast<float>(k), 0.006f), vec3(0.019f - 0.0018f * static_cast<float>(k)), jitterColor(b.rng(), {0.34f, 0.17f, 0.62f}, 0.2f), 1);
    }
    leaves(b, 9, {0, 0, 0}, 0.13f, 0.11f, 0.014f, {0.26f, 0.36f, 0.20f});
    sway(b, 0.5f);
}
void clover(MeshBuilder& b) {
    for (int plant = 0; plant < 6; ++plant) {
        const bool lucky = plant == 0;
        const vec3 foot = lucky ? vec3(0) : around(1.26f * static_cast<float>(plant), 0.11f), top = foot + vec3(0, lucky ? 0.17f : 0.09f, 0);
        const float size = lucky ? 0.066f : 0.036f;
        stalk(b, {foot, 0.5f * (foot + top) + vec3(0.008f, 0, 0), top}, 0.006f, 0.005f, kStem, 4);
        for (int i = 0; i < (lucky ? 4 : 3); ++i) { // hearts
            const float a = 2.0f * kPi * static_cast<float>(i) / (lucky ? 4.0f : 3.0f);
            const vec3 out = around(a), side = around(a + 0.5f * kPi), c = (lucky ? vec3(0.13f, 0.42f, 0.10f) : vec3(0.10f, 0.27f, 0.07f)) * (i % 2 ? 0.9f : 1.05f), up{0, 0.25f * size, 0};
            const vec3 dip = top + out * (0.92f * size) + up;
            for (const float s : {1.0f, -1.0f}) {
                const vec3 lobe = top + out * (1.25f * size) + side * (s * 0.42f * size) + up, wide = top + out * (0.75f * size) + side * (s * 0.72f * size) + up;
                b.flatTri(top, wide, dip, c, kLeafy, {0, 2, 0}), b.flatTri(wide, lobe, dip, c * 1.12f, kLeafy, {0, 2, 0});
            }
        }
    }
    sway(b, 0.3f);
}
void amber(MeshBuilder& b) {
    b.sphere({0, 0.055f, 0}, {0.090f, 0.062f, 0.068f}, 2, [](vec3 d) { return glm::mix(vec3(0.70f, 0.24f, 0.02f), vec3(0.95f, 0.55f, 0.10f), 0.5f + 0.5f * d.y); }, MeshMaterial::Metal, [](vec3 d) { return 1.0f + 0.13f * std::sin(5.0f * d.x + 2.0f) * std::cos(4.0f * d.z); }, true);
}
void coconut(MeshBuilder& b) {
    b.sphere({0, 0.105f, 0}, {0.108f, 0.105f, 0.118f}, 3, [](vec3 d) { return vec3(0.22f, 0.115f, 0.045f) * (0.85f + 0.3f * std::abs(std::sin(9.0f * std::atan2(d.y, d.x)))); }, kStd);
    for (int i = 0; i < 3; ++i) ball(b, vec3(0, 0.125f, 0.112f) + vec3(0.030f * std::sin(2.1f * static_cast<float>(i)), 0.030f * std::cos(2.1f * static_cast<float>(i)), 0), {0.013f, 0.013f, 0.007f}, vec3(0.025f, 0.012f, 0.006f), 1);
    for (int i = 0; i < 9; ++i) leaf(b, vec3(0, 0.20f, -0.03f), vec3(0, 0.215f, -0.03f) + around(0.7f * static_cast<float>(i), 0.055f, 0.02f), 0.007f, {0.36f, 0.22f, 0.10f}); // husk
}
void mango(MeshBuilder& b) {
    b.sphere({0, 0.072f, 0}, {0.072f, 0.070f, 0.098f}, 3, [](vec3 d) { return glm::mix(glm::mix(vec3(0.85f, 0.42f, 0.04f), vec3(0.72f, 0.08f, 0.05f), glm::smoothstep(0.0f, 0.9f, d.y + 0.3f * d.x)), vec3(0.25f, 0.42f, 0.08f), glm::smoothstep(0.45f, 1.0f, d.z)); }, kStd, [](vec3 d) { return 1.0f + 0.10f * d.z * d.x; });
    stalk(b, {{0, 0.09f, 0.09f}, {0, 0.12f, 0.13f}}, 0.007f, 0.005f, {0.20f, 0.13f, 0.06f}, 5);
    leaf(b, {0, 0.115f, 0.12f}, {0.11f, 0.12f, 0.21f}, 0.026f, kLeaf * 1.3f), leaf(b, {0, 0.115f, 0.12f}, {-0.10f, 0.13f, 0.20f}, 0.026f, kLeaf * 1.1f);
}
void pineapple(MeshBuilder& b) {
    leaves(b, 11, {0, 0.01f, 0}, 0.36f, 0.20f, 0.028f, {0.17f, 0.32f, 0.14f});
    leaves(b, 8, {0, 0.03f, 0}, 0.26f, 0.28f, 0.026f, {0.20f, 0.36f, 0.16f}, 0.3f);
    for (int ring = 0; ring < 6; ++ring)
        for (int i = 0; i < 9; ++i) { // eyes
            const float y = 0.13f + 0.037f * static_cast<float>(ring), r = 0.080f * std::sqrt(1.0f - std::pow((static_cast<float>(ring) - 2.4f) / 4.4f, 2.0f)), a = 2.0f * kPi * (static_cast<float>(i) + (ring % 2 ? 0.5f : 0.0f)) / 9.0f;
            b.cone(around(a, 0.80f * r, y), around(a, 1.22f * r, y + 0.008f), 0.031f, 5, jitterColor(b.rng(), {0.72f, 0.38f, 0.05f}, 0.18f), kStd);
        }
    ball(b, {0, 0.22f, 0}, {0.072f, 0.125f, 0.072f}, {0.45f, 0.24f, 0.05f}, 2);
    for (int i = 0; i < 14; ++i) leaf(b, {0, 0.32f, 0}, vec3(0, 0.32f, 0) + around(2.4f * static_cast<float>(i), 0.03f + 0.007f * static_cast<float>(i), 0.19f - 0.007f * static_cast<float>(i)), 0.018f, jitterColor(b.rng(), {0.14f, 0.36f, 0.14f}, 0.2f));
}
void bananas(MeshBuilder& b) {
    const vec3 yellow{0.85f, 0.58f, 0.05f}, tip{0.10f, 0.06f, 0.03f};
    for (int i = 0; i < 5; ++i) {
        const float a = 0.42f * static_cast<float>(i - 2);
        std::vector<vec3> spine;
        for (int k = 0; k <= 8; ++k) {
            const float t = 2.35f * static_cast<float>(k) / 8.0f + 0.12f, out = 0.15f * std::sin(t);
            spine.push_back({std::sin(a) * out * 1.1f, 0.035f + 0.075f * (1.0f + std::cos(t)), std::cos(a) * out - 0.02f});
        }
        b.tube(spine, {0.010f, 0.020f, 0.027f, 0.031f, 0.032f, 0.031f, 0.027f, 0.018f, 0.008f}, 6, [&](int ring, int) { return ring == 0 ? vec3(0.42f, 0.42f, 0.08f) : ring >= 8 ? tip : yellow * (i % 2 ? 0.93f : 1.05f); }, kStd, true, true);
    }
    stalk(b, {{0, 0.17f, 0.0f}, {0, 0.215f, -0.03f}}, 0.024f, 0.015f, {0.30f, 0.30f, 0.08f});
}
void hibiscus(MeshBuilder& b) {
    leaves(b, 9, {0, 0.02f, 0}, 0.22f, 0.13f, 0.052f, kLeaf * 1.15f);
    for (int i = 0; i < 3; ++i) {
        const float a = 2.1f * static_cast<float>(i) + 0.4f;
        const vec3 at = around(a, 0.09f, 0.22f + 0.055f * static_cast<float>(i)), axis = around(a, 0.8f, 0.8f);
        stalk(b, {{0, 0, 0}, around(a, 0.05f, 0.12f), at}, 0.010f, 0.007f, kStem, 5);
        flower(b, at, axis, 5, 0.105f, 0.046f, i == 1 ? vec3(0.90f, 0.30f, 0.42f) : vec3(0.80f, 0.045f, 0.08f), {0.30f, 0.0f, 0.05f});
        const vec3 end = at + glm::normalize(axis) * 0.095f;
        stalk(b, {at, end}, 0.006f, 0.005f, {0.90f, 0.62f, 0.12f}, 5), ball(b, end, vec3(0.012f), {0.95f, 0.72f, 0.15f}, 1);
    }
    sway(b, 0.3f);
}
void orchid(MeshBuilder& b) {
    leaves(b, 5, {0, 0.01f, 0}, 0.20f, 0.05f, 0.050f, {0.10f, 0.28f, 0.10f});
    for (const float side : {1.0f, -1.0f}) {
        std::vector<vec3> spine;
        for (int i = 0; i <= 7; ++i) {
            const float t = static_cast<float>(i) / 7.0f;
            spine.push_back({side * (0.02f + 0.20f * t * t), 0.40f * std::sin(1.9f * t), 0.04f * t});
        }
        stalk(b, spine, 0.007f, 0.004f, {0.22f, 0.28f, 0.10f}, 5);
        for (size_t i = 3; i < spine.size(); ++i) {
            const vec3 at = spine[i] + vec3(0, 0.005f, 0.015f), axis = vec3(0.25f * side, 0.15f, 1.0f);
            flower(b, at, axis, 5, 0.062f, 0.025f, {0.88f, 0.84f, 0.95f}, {0.55f, 0.10f, 0.50f}, 0.12f);
            ball(b, at + glm::normalize(axis) * 0.012f, {0.012f, 0.015f, 0.012f}, {0.62f, 0.08f, 0.45f}, 1);
        }
    }
    sway(b, 0.35f);
}
void conch(MeshBuilder& b) {
    const vec3 shell{0.52f, 0.29f, 0.15f}, lip{0.75f, 0.22f, 0.22f};
    std::vector<vec3> spine;
    std::vector<float> radius;
    for (int i = 0; i <= 44; ++i) { // wound about Z, towards the point
        const float t = static_cast<float>(i) / 44.0f, a = 4.2f * 2.0f * kPi * t, r = 0.058f * std::pow(1.0f - t, 1.25f);
        spine.push_back({r * std::cos(a), 0.085f + r * std::sin(a), -0.05f + 0.20f * std::pow(t, 0.8f)});
        radius.push_back(0.052f * std::pow(1.0f - t, 0.95f) + 0.004f);
    }
    b.tube(spine, radius, 8, [&](int ring, int s) { return shell * (ring % 5 < 2 ? 0.80f : 1.05f) * (s % 2 ? 0.96f : 1.03f); }, kStd, true, true);
    for (int i = 0; i < 6; ++i) { // knobs on the widest turn
        const float a = 1.05f * static_cast<float>(i);
        const vec3 at{0.088f * std::cos(a), 0.085f + 0.088f * std::sin(a), -0.03f};
        b.cone(at, at + vec3(0.038f * std::cos(a), 0.038f * std::sin(a), -0.012f), 0.022f, 5, shell * 1.08f, kStd);
    }
    b.sphere({0.045f, 0.075f, -0.095f}, {0.062f, 0.070f, 0.050f}, 2, [&](vec3 d) { return d.x > 0.1f ? lip : shell; }, kStd);
    ball(b, {0.092f, 0.078f, -0.098f}, {0.018f, 0.044f, 0.030f}, lip * 0.45f, 1);
}
void scallop(MeshBuilder& b, vec3 hinge, float size, float lift, bool inside, vec3 light, vec3 dark) { // a fan with ribs, from its hinge along +Z
    constexpr int kRibs = 18;
    const auto rim = [&](int i, float share) {
        const float a = glm::mix(-1.25f, 1.25f, static_cast<float>(i) / kRibs), r = size * (1.0f - 0.10f * a * a) * share * (share > 0.95f && i % 2 ? 0.965f : 1.0f);
        const float height = 0.30f * size * std::sin(kPi * std::min(share, 1.0f) * 0.86f) * (1.0f - 0.35f * a * a) + (i % 2 ? 0.0f : 0.016f * share * size / 0.13f);
        const vec3 p{r * std::sin(a), inside ? -height : height, r * std::cos(a)};
        return hinge + vec3(p.x, p.y * std::cos(lift) + p.z * std::sin(lift), p.z * std::cos(lift) - p.y * std::sin(lift));
    };
    constexpr std::array<float, 6> kShares{0.04f, 0.25f, 0.47f, 0.68f, 0.86f, 1.0f};
    for (int i = 0; i < kRibs; ++i)
        for (size_t k = 0; k + 1 < kShares.size(); ++k) b.flatQuad(rim(i, kShares[k]), rim(i, kShares[k + 1]), rim(i + 1, kShares[k + 1]), rim(i + 1, kShares[k]), (k % 2 ? dark : light) * (i % 2 ? 0.92f : 1.04f), kLeafy);
}
void pearlOyster(MeshBuilder& b) {
    const vec3 nacre{0.52f, 0.40f, 0.58f}, crust{0.20f, 0.19f, 0.20f};
    scallop(b, {0, 0.05f, -0.09f}, 0.18f, 0.0f, true, nacre, nacre * 0.93f);
    scallop(b, {0, 0.045f, -0.093f}, 0.187f, 0.0f, true, crust, crust * 0.8f);
    scallop(b, {0, 0.055f, -0.09f}, 0.18f, 0.95f, false, nacre, nacre * 0.95f);
    scallop(b, {0, 0.060f, -0.096f}, 0.187f, 0.97f, false, crust * 1.15f, crust * 0.85f);
    b.sphere({0, 0.045f, 0.0f}, vec3(0.034f), 3, plain({0.96f, 0.93f, 0.90f}), MeshMaterial::Metal);
}
// A crystal or a splinter, with flat sides
void shard(MeshBuilder& b, vec3 foot, vec3 tip, float r, vec3 color, int sides = 5) {
    const vec3 axis = glm::normalize(tip - foot), u = anyPerpendicular(axis), v = glm::cross(axis, u), neck = glm::mix(foot, tip, 0.68f);
    const auto ring = [&](vec3 c, int i, float s) { const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(sides); return c + (u * std::cos(a) + v * std::sin(a)) * (r * s); };
    for (int i = 0; i < sides; ++i) {
        const vec3 c = color * (i % 2 ? 0.75f : 1.15f);
        b.flatQuad(ring(foot, i, 0.8f), ring(foot, i + 1, 0.8f), ring(neck, i + 1, 1.0f), ring(neck, i, 1.0f), c, MeshMaterial::Metal);
        b.flatTri(ring(neck, i, 1.0f), ring(neck, i + 1, 1.0f), tip, c * 1.25f, MeshMaterial::Metal);
    }
}
void lump(MeshBuilder& b, vec3 at, vec3 radii, vec3 low, vec3 high, float rough, MeshMaterial mat = kStd) {
    b.sphere(at, radii, 2, [=](vec3 d) { return glm::mix(low, high, 0.5f + 0.5f * std::sin(6.0f * d.x + 4.0f * d.y) * std::cos(5.0f * d.z)); }, mat, [=](vec3 d) { return 1.0f + rough * std::sin(7.0f * d.x + 2.0f) * std::cos(6.0f * d.z + 3.0f * d.y); }, true);
}
void ashLily(MeshBuilder& b) {
    leaves(b, 8, {0, 0.01f, 0}, 0.20f, 0.13f, 0.022f, {0.15f, 0.22f, 0.15f});
    for (int i = 0; i < 3; ++i) {
        const float a = 2.1f * static_cast<float>(i) + 0.8f;
        const vec3 at = around(a, 0.08f, 0.25f + 0.05f * static_cast<float>(i));
        stalk(b, {{0, 0, 0}, around(a, 0.03f, 0.15f), at}, 0.009f, 0.007f, {0.17f, 0.24f, 0.13f}, 5);
        flower(b, at, around(a, 0.5f, 1.0f), 6, 0.105f, 0.030f, {0.62f, 0.58f, 0.66f}, {0.85f, 0.16f, 0.02f}, 0.75f);
        for (int k = 0; k < 4; ++k) stalk(b, {at, at + around(1.6f * static_cast<float>(k), 0.022f, 0.07f)}, 0.004f, 0.005f, {0.95f, 0.42f, 0.04f}, 4);
    }
    sway(b, 0.35f);
}
void dragonFruit(MeshBuilder& b) {
    b.sphere({0, 0.095f, 0}, {0.080f, 0.095f, 0.080f}, 3, plain({0.78f, 0.05f, 0.24f}), kStd);
    for (int ring = 0; ring < 5; ++ring)
        for (int i = 0; i < 6; ++i) { // scales, green at their tips
            const float a = kPi / 3.0f * (static_cast<float>(i) + 0.5f * static_cast<float>(ring % 2)), y = 0.035f + 0.034f * static_cast<float>(ring), r = 0.080f * std::sqrt(std::max(1.0f - std::pow((y - 0.095f) / 0.097f, 2.0f), 0.1f));
            const vec3 at = around(a, 0.95f * r, y), out = around(a, r + 0.035f, y + 0.045f), side = around(a + 0.5f * kPi, 0.021f);
            b.flatTri(at - side, at + side, glm::mix(at, out, 0.7f), {0.82f, 0.10f, 0.26f}, kLeafy), b.flatTri(glm::mix(at, out, 0.5f) - 0.5f * side, glm::mix(at, out, 0.5f) + 0.5f * side, out, {0.32f, 0.50f, 0.12f}, kLeafy);
        }
    leaves(b, 7, {0, 0.18f, 0}, 0.035f, 0.07f, 0.014f, {0.34f, 0.52f, 0.14f});
}
void berries(MeshBuilder& b, vec3 color, vec3 green, float reach, int count, bool clumps) { // low, with the fruit on top
    for (int i = 0; i < count; ++i) {
        const float a = 2.4f * static_cast<float>(i), r = reach * std::sqrt((static_cast<float>(i) + 0.3f) / static_cast<float>(count)), h = b.rng().range(0.09f, 0.16f);
        const vec3 top = around(a, r, h);
        stalk(b, {around(a, 0.7f * r), top}, 0.006f, 0.004f, {0.28f, 0.17f, 0.09f}, 4);
        for (int k = 0; k < 4; ++k) leaf(b, top - vec3(0, 0.025f, 0), top + around(a + 1.6f * static_cast<float>(k), 0.062f, clumps ? -0.005f : 0.012f), clumps ? 0.036f : 0.020f, jitterColor(b.rng(), green, 0.2f));
        if (i % 3 == 2) continue;
        if (clumps)
            for (int k = 0; k < 7; ++k) ball(b, top + vec3(0, 0.022f, 0) + (k ? around(1.05f * static_cast<float>(k), 0.017f, -0.004f) : vec3(0, 0.011f, 0)), vec3(0.015f), color * (k % 2 ? 0.92f : 1.1f), 1);
        else
            for (int k = 0; k < 4; ++k) ball(b, top + around(a + 1.7f * static_cast<float>(k), 0.019f, 0.006f * static_cast<float>(k % 2)), vec3(0.016f), color * (k % 2 ? 0.9f : 1.1f), 1);
    }
    sway(b, 0.2f);
}
void snowdrops(MeshBuilder& b) {
    leaves(b, 10, {0, 0, 0}, 0.075f, 0.13f, 0.012f, {0.14f, 0.32f, 0.16f});
    for (int i = 0; i < 6; ++i) {
        const float a = 1.05f * static_cast<float>(i), h = b.rng().range(0.15f, 0.21f);
        const vec3 foot = around(a, 0.02f), bend = around(a, 0.055f, h), end = around(a, 0.092f, h - 0.018f);
        stalk(b, {foot, around(a, 0.030f, 0.6f * h), bend, end}, 0.0055f, 0.004f, {0.20f, 0.38f, 0.16f}, 4);
        for (int k = 0; k < 4; ++k) {
            const vec3 out = around(1.57f * static_cast<float>(k) + a, 0.026f, -0.052f), side = around(1.57f * (static_cast<float>(k) + 1.0f) + a, 0.016f, -0.030f);
            b.flatTri(end, end + 0.55f * out + side, end + out, vec3(0.92f, 0.95f, 0.98f), kLeafy, {0, 1, 0}), b.flatTri(end, end + out, end + 0.55f * out - side, vec3(0.80f, 0.86f, 0.92f), kLeafy, {0, 1, 0});
        }
        ball(b, end, vec3(0.009f), {0.24f, 0.46f, 0.16f}, 1);
    }
    sway(b, 0.4f);
}
void pineCone(MeshBuilder& b) {
    ball(b, {0, 0.09f, 0}, {0.040f, 0.075f, 0.040f}, {0.16f, 0.085f, 0.04f}, 1);
    for (int ring = 0; ring < 8; ++ring)
        for (int i = 0; i < 8; ++i) {
            const float t = static_cast<float>(ring) / 7.0f, a = kPi / 4.0f * (static_cast<float>(i) + 0.5f * static_cast<float>(ring % 2)), y = 0.025f + 0.135f * t, r = 0.075f * std::sin(0.55f + 2.35f * t);
            const vec3 at = around(a, 0.3f * r, y), out = around(a, r, y + 0.010f), side = around(a + 0.5f * kPi, 0.36f * r + 0.004f);
            b.flatTri(at, out + side, out - side, jitterColor(b.rng(), {0.30f, 0.165f, 0.075f}, 0.15f), kLeafy, {0, 1, 0}), b.flatTri(out - side, out + side, out + around(a, 0.010f, 0.006f), {0.80f, 0.86f, 0.94f}, kLeafy, {0, 1, 0}); // frost
        }
    for (int i = 0; i < 9; ++i) stalk(b, {{0.03f, 0.02f, 0.03f}, vec3(0.03f, 0.03f, 0.03f) + around(0.3f + 0.16f * static_cast<float>(i), 0.13f, 0.01f * static_cast<float>(i % 3))}, 0.004f, 0.002f, {0.07f, 0.20f, 0.09f}, 3);
}
void mitten(MeshBuilder& b) {
    const vec3 wool{0.66f, 0.07f, 0.06f}, white{0.85f, 0.83f, 0.78f};
    b.sphere({0, 0.050f, 0.02f}, {0.068f, 0.045f, 0.098f}, 3, [=](vec3 d) { return std::abs(d.z - 0.15f) < 0.16f && std::fmod(std::abs(d.x) * 5.0f + 0.5f, 1.0f) < 0.55f ? white : wool; }, kStd, [](vec3 d) { return 1.0f + 0.025f * std::sin(38.0f * d.x); });
    b.sphere({0.080f, 0.045f, 0.0f}, {0.030f, 0.028f, 0.052f}, 2, plain(wool * 0.93f), kStd);
    b.tube({{0, 0.048f, -0.06f}, {0, 0.048f, -0.075f}, {0, 0.050f, -0.120f}, {0, 0.050f, -0.128f}}, {0.045f, 0.060f, 0.062f, 0.050f}, 14, [=](int, int s) { return s % 2 ? white : white * 0.86f; }, kStd, true, true);
    ball(b, {0, 0.050f, -0.1285f}, {0.045f, 0.045f, 0.003f}, wool * 0.25f, 1);
}
void blossomSprig(MeshBuilder& b) {
    const vec3 bark{0.13f, 0.075f, 0.060f};
    const std::vector<vec3> spine{{-0.05f, 0.0f, 0}, {-0.02f, 0.10f, 0.01f}, {0.04f, 0.20f, 0.0f}, {0.06f, 0.31f, 0.02f}};
    stalk(b, spine, 0.014f, 0.006f, bark, 6), stalk(b, {spine[1], {-0.12f, 0.20f, 0.05f}}, 0.009f, 0.005f, bark, 5), stalk(b, {spine[2], {0.15f, 0.25f, -0.04f}}, 0.008f, 0.005f, bark, 5);
    const std::array<vec3, 9> at{{{-0.12f, 0.205f, 0.05f}, {-0.075f, 0.165f, 0.045f}, {-0.02f, 0.12f, 0.03f}, {0.03f, 0.20f, 0.03f}, {0.15f, 0.255f, -0.03f}, {0.10f, 0.235f, 0.01f}, {0.06f, 0.315f, 0.03f}, {0.04f, 0.27f, -0.02f}, {-0.13f, 0.17f, 0.01f}}};
    for (size_t i = 0; i < at.size(); ++i) flower(b, at[i], vec3(0.6f * std::sin(2.0f * static_cast<float>(i)), 0.5f, i % 3 == 2 ? -0.7f : 0.9f), 5, 0.046f, 0.021f, {0.95f, 0.52f, 0.66f}, {0.72f, 0.06f, 0.22f}), ball(b, at[i], vec3(0.008f), {0.92f, 0.68f, 0.18f}, 1);
    sway(b, 0.3f);
}
void teaPlant(MeshBuilder& b) {
    b.sphere({0, 0.10f, 0}, {0.17f, 0.11f, 0.17f}, 2, plain({0.045f, 0.13f, 0.035f}), kLeafy);
    for (int i = 0; i < 46; ++i) {
        const float a = 2.4f * static_cast<float>(i), t = (static_cast<float>(i) + 0.5f) / 46.0f, r = 0.175f * std::sqrt(t), y = 0.10f + 0.115f * std::sqrt(1.0f - 0.85f * t);
        const bool young = i % 4 == 0;
        leaf(b, around(a, r, y), around(a, r + 0.045f, y + (young ? 0.055f : 0.020f)), 0.017f, jitterColor(b.rng(), young ? vec3(0.36f, 0.56f, 0.10f) : vec3(0.07f, 0.24f, 0.05f), 0.15f));
    }
    sway(b, 0.15f);
}
void bambooShoot(MeshBuilder& b) {
    for (const auto& [at, s] : {std::pair(vec3(0), 1.0f), std::pair(vec3(0.10f, 0, 0.05f), 0.6f), std::pair(vec3(-0.07f, 0, 0.08f), 0.45f)}) {
        b.cone(at, at + vec3(0, 0.26f * s, 0), 0.056f * s, 9, {0.52f, 0.46f, 0.20f}, kStd);
        for (int ring = 0; ring < 6; ++ring)
            for (int i = 0; i < 3; ++i) { // sheaths
                const float a = 2.1f * static_cast<float>(i) + 0.8f * static_cast<float>(ring), y = 0.036f * static_cast<float>(ring) * s, r = (0.060f - 0.0083f * static_cast<float>(ring)) * s;
                const vec3 foot = at + around(a, r, y), side = around(a + 0.5f * kPi, 0.85f * r);
                b.flatTri(foot - side, foot + side, at + around(a, 0.75f * r, y + 0.085f * s), jitterColor(b.rng(), {0.36f, 0.225f, 0.10f}, 0.18f), kLeafy, around(a));
            }
        ball(b, at + vec3(0, 0.255f * s, 0), vec3(0.008f, 0.022f, 0.008f) * s, {0.38f, 0.55f, 0.14f}, 1);
    }
}
void fruit(MeshBuilder& b, float r, float flat, vec3 low, vec3 high) {
    b.sphere({0, r * flat, 0}, vec3(r, r * flat, r), 3, [=](vec3 d) { return glm::mix(low, high, 0.5f + 0.5f * std::sin(2.2f * d.x + 1.5f * d.y)); }, kStd, [](vec3 d) { return 1.0f - 0.16f * std::exp(-16.0f * (1.0f - d.y)); });
}
} // namespace

void meshFind(MeshBuilder& b, FindKind kind) {
    switch (kind) {
    case FindKind::Honeycomb: honeycomb(b); break;
    case FindKind::Mushroom:
        mushroom(b, {0, 0, 0}, 1.35f, {0.42f, 0.20f, 0.08f}, {0.78f, 0.70f, 0.55f});
        mushroom(b, {0.115f, 0, 0.05f}, 0.85f, {0.46f, 0.23f, 0.10f}, {0.78f, 0.70f, 0.55f});
        mushroom(b, {-0.06f, 0, 0.105f}, 0.62f, {0.38f, 0.18f, 0.07f}, {0.78f, 0.70f, 0.55f});
        break;
    case FindKind::Chanterelle:
        for (int i = 0; i < 5; ++i) { // trumpets
            const vec3 at = i ? around(1.4f * static_cast<float>(i), 0.075f) : vec3(0);
            const float s = i ? b.rng().range(0.6f, 0.9f) : 1.15f;
            const vec3 gold{0.92f, 0.52f, 0.05f};
            b.tube({at, at + vec3(0, 0.05f, 0) * s, at + vec3(0, 0.10f, 0) * s, at + vec3(0, 0.135f, 0) * s, at + vec3(0, 0.145f, 0) * s, at + vec3(0, 0.115f, 0) * s},
                   {0.018f * s, 0.020f * s, 0.040f * s, 0.075f * s, 0.066f * s, 0.012f * s}, 9, [&](int ring, int k) { return gold * (ring < 3 ? (k % 2 ? 0.72f : 0.95f) : ring == 5 ? 0.55f : 1.08f); }, kStd, true, true);
        }
        break;
    case FindKind::Blackberries: blackberries(b); break;
    case FindKind::Apple: apple(b); break;
    case FindKind::Hazelnuts: hazelnuts(b); break;
    case FindKind::Lavender: lavender(b); break;
    case FindKind::Clover: clover(b); break;
    case FindKind::Amber: amber(b); break;
    case FindKind::Coconut: coconut(b); break;
    case FindKind::Mango: mango(b); break;
    case FindKind::Pineapple: pineapple(b); break;
    case FindKind::Bananas: bananas(b); break;
    case FindKind::Hibiscus: hibiscus(b); break;
    case FindKind::Orchid: orchid(b); break;
    case FindKind::Conch: conch(b); break;
    case FindKind::Pearl: pearlOyster(b); break;
    case FindKind::Scallop: scallop(b, {0, 0.012f, -0.08f}, 0.165f, 0.0f, false, {0.88f, 0.52f, 0.38f}, {0.92f, 0.76f, 0.62f}); break;
    case FindKind::Obsidian:
        for (int i = 0; i < 6; ++i) {
            const vec3 at = i ? around(1.26f * static_cast<float>(i), 0.055f, 0.01f) : vec3(0);
            shard(b, at, at + (i ? around(1.26f * static_cast<float>(i), 0.06f, b.rng().range(0.07f, 0.13f)) : vec3(0.02f, 0.21f, 0)), i ? 0.032f : 0.050f, {0.045f, 0.032f, 0.065f});
        }
        break;
    case FindKind::Pumice:
        lump(b, {0, 0.055f, 0}, {0.105f, 0.062f, 0.080f}, {0.38f, 0.36f, 0.35f}, {0.56f, 0.54f, 0.51f}, 0.10f);
        for (int i = 0; i < 15; ++i) {
            const float a = 2.4f * static_cast<float>(i), up = 0.15f + 0.055f * static_cast<float>(i), r = std::sqrt(1.0f - up * up);
            ball(b, vec3(0, 0.055f, 0) + vec3(0.105f * r * std::cos(a), 0.062f * up, 0.080f * r * std::sin(a)), vec3(0.011f), {0.17f, 0.155f, 0.15f}, 1);
        }
        break;
    case FindKind::Sulphur:
        lump(b, {0, 0.035f, 0}, {0.115f, 0.045f, 0.095f}, {0.34f, 0.29f, 0.17f}, {0.46f, 0.40f, 0.20f}, 0.10f);
        for (int i = 0; i < 12; ++i) {
            const vec3 at = around(2.4f * static_cast<float>(i), 0.021f * std::sqrt(static_cast<float>(i)) * 1.2f, 0.05f);
            shard(b, at, at + vec3(0.7f * at.x, b.rng().range(0.045f, 0.095f), 0.7f * at.z), 0.020f, jitterColor(b.rng(), {0.88f, 0.70f, 0.05f}, 0.12f), 4);
        }
        break;
    case FindKind::FireOpal:
        lump(b, {0, 0.04f, 0}, {0.105f, 0.048f, 0.085f}, {0.13f, 0.085f, 0.07f}, {0.22f, 0.15f, 0.12f}, 0.09f);
        b.sphere({0.005f, 0.080f, 0.010f}, {0.058f, 0.042f, 0.050f}, 2, [](vec3 d) { return glm::mix(vec3(0.92f, 0.20f, 0.02f), d.x > 0.2f ? vec3(0.15f, 0.62f, 0.38f) : vec3(1.0f, 0.62f, 0.12f), 0.5f + 0.5f * std::sin(9.0f * d.x + 5.0f * d.z)); }, MeshMaterial::Metal, {}, true);
        break;
    case FindKind::AshLily: ashLily(b); break;
    case FindKind::DragonFruit: dragonFruit(b); break;
    case FindKind::Cloudberries: berries(b, {0.92f, 0.42f, 0.05f}, {0.17f, 0.32f, 0.10f}, 0.16f, 13, true); break;
    case FindKind::Lingonberries: berries(b, {0.66f, 0.02f, 0.03f}, {0.06f, 0.21f, 0.06f}, 0.17f, 19, false); break;
    case FindKind::Snowdrops: snowdrops(b); break;
    case FindKind::PineCone: pineCone(b); break;
    case FindKind::IceCrystal:
        for (int i = 0; i < 7; ++i) {
            const float a = 1.05f * static_cast<float>(i);
            shard(b, i ? around(a, 0.025f) : vec3(0), i ? around(a, 0.115f, b.rng().range(0.11f, 0.20f)) : vec3(0, 0.31f, 0), i ? 0.024f : 0.036f, {0.42f, 0.74f, 0.92f}, 6);
        }
        break;
    case FindKind::Mitten: mitten(b); break;
    case FindKind::Blossom: blossomSprig(b); break;
    case FindKind::TeaLeaves: teaPlant(b); break;
    case FindKind::Plum:
        fruit(b, 0.066f, 1.0f, {0.24f, 0.035f, 0.20f}, {0.46f, 0.07f, 0.22f});
        stalk(b, {{0, 0.115f, 0}, {0.01f, 0.165f, 0}}, 0.005f, 0.004f, {0.16f, 0.09f, 0.04f}, 5), leaf(b, {0.008f, 0.150f, 0}, {0.085f, 0.170f, 0.03f}, 0.024f, kLeaf * 1.4f);
        break;
    case FindKind::BambooShoot: bambooShoot(b); break;
    case FindKind::Persimmon:
        fruit(b, 0.082f, 0.80f, {0.86f, 0.24f, 0.02f}, {0.92f, 0.38f, 0.04f});
        leaves(b, 4, {0, 0.112f, 0}, 0.055f, 0.012f, 0.026f, {0.22f, 0.32f, 0.10f}), stalk(b, {{0, 0.108f, 0}, {0.005f, 0.140f, 0}}, 0.008f, 0.006f, {0.18f, 0.11f, 0.05f}, 5);
        break;
    case FindKind::Jade: lump(b, {0, 0.045f, 0}, {0.090f, 0.050f, 0.066f}, {0.06f, 0.36f, 0.20f}, {0.22f, 0.58f, 0.36f}, 0.03f, MeshMaterial::Metal); break;
    default: meshCreature(b, kind); break;
    case FindKind::Count: break;
    }
}

// Coils of straw on a stool, about a metre high. Its door faces +Z, over a board at kHiveHeight.
void meshBeehive(MeshBuilder& b) {
    const vec3 straw{0.50f, 0.31f, 0.09f}, wood{0.33f, 0.20f, 0.10f};
    const uint32_t index = b.indexCount();
    b.box({0, 0.46f, 0}, {0.36f, 0.025f, 0.34f}, wood, kStd);
    b.box({0, 0.475f, 0.40f}, {0.14f, 0.016f, 0.10f}, wood * 1.15f, kStd);
    for (const float x : {-0.27f, 0.27f})
        for (const float z : {-0.25f, 0.25f}) b.box({1.06f * x, 0.20f, 1.06f * z}, {0.030f, 0.26f, 0.030f}, wood * 0.85f, kStd, {1, 0, 0}, {-0.25f * x, 1, -0.25f * z});
    b.grainWood(index);
    constexpr int kCoils = 9;
    for (int i = 0; i < kCoils; ++i) {
        const float t = static_cast<float>(i) / (kCoils - 1), r = 0.285f * std::sqrt(std::max(1.0f - std::pow(0.97f * t, 2.4f), 0.0f)), y = 0.515f + 0.052f * static_cast<float>(i);
        std::vector<vec3> ring;
        for (int k = 0; k <= 20; ++k) ring.push_back(around(2.0f * kPi * static_cast<float>(k) / 20.0f, std::max(r, 0.012f), y));
        const float shade = b.rng().range(0.90f, 1.08f);
        b.tube(ring, std::vector<float>(ring.size(), 0.036f), 7, [&](int k, int) { return straw * shade * (k % 2 ? 0.88f : 1.06f); }, kStd, false, true);
    }
    b.sphere({0, 0.70f, 0}, {0.27f, 0.25f, 0.27f}, 2, plain(straw * 0.6f), kStd);
    stalk(b, {{0, 0.93f, 0}, {0, 1.00f, 0}}, 0.034f, 0.026f, straw * 1.1f, 7); // to lift it by
    b.sphere({0, 0.545f, 0.300f}, {0.075f, 0.052f, 0.030f}, 2, plain(vec3(0.03f, 0.018f, 0.008f)), kStd); // the door
}
void meshBee(MeshBuilder& b) { // flies along +Z
    b.sphere({0, 0, 0}, {0.016f, 0.015f, 0.024f}, 2, [](vec3 d) { return std::sin(9.0f * d.z + 0.6f) > 0.0f ? vec3(0.88f, 0.52f, 0.03f) : vec3(0.035f, 0.022f, 0.012f); }, kStd);
    ball(b, {0, 0.002f, 0.026f}, vec3(0.011f), {0.04f, 0.025f, 0.015f}, 1);
    for (const float s : {-1.0f, 1.0f}) {
        const uint32_t start = b.vertexCount();
        b.flatQuad({0, 0.012f, 0.008f}, {s * 0.034f, 0.012f, 0.014f}, {s * 0.038f, 0.012f, -0.008f}, {s * 0.006f, 0.012f, -0.006f}, {0.80f, 0.86f, 0.92f}, MeshMaterial::Wing);
        b.setSway(start, [](vec3 p) { return 1.1f * p.x; });
    }
}

void meshGlint(MeshBuilder& b) { // a star with four long points, about the size of a hand
    constexpr float kLong = 0.11f, kThin = 0.011f;
    for (int i = 0; i < 4; ++i) {
        const float a = 0.5f * kPi * static_cast<float>(i), e = a + 0.5f * kPi;
        const vec3 p{kLong * std::cos(a), kLong * std::sin(a), 0}, q{kLong * std::cos(e), kLong * std::sin(e), 0}, m = 0.16f * (p + q);
        for (const float z : {kThin, -kThin}) b.flatTri(z > 0 ? p : m, z > 0 ? m : p, {0, 0, z}, {1.0f, 0.88f, 0.55f}, MeshMaterial::Glow), b.flatTri(z > 0 ? m : q, z > 0 ? q : m, {0, 0, z}, {1.0f, 0.88f, 0.55f}, MeshMaterial::Glow);
    }
}

} // namespace ocean
