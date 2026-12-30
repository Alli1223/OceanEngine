#include "engine/world/RicePaddy.hpp"
#include "engine/world/RockPool.hpp"
#include "engine/world/meshes/HouseParts.hpp"
#include "engine/world/meshes/Meshes.hpp"

// What stands about on the Japanese islands: lanterns, stalls, gardens, bridges and fields of rice.
namespace ocean {

using namespace housing;

namespace {
const vec3 kCedar{0.27f, 0.155f, 0.088f}, kDarkCedar{0.125f, 0.072f, 0.042f}, kVermilion{0.52f, 0.075f, 0.030f}, kInk{0.035f, 0.032f, 0.036f}, kGranite{0.34f, 0.335f, 0.32f}, kCane{0.42f, 0.35f, 0.14f}, kSlate{0.090f, 0.105f, 0.120f},
    kIndigo{0.045f, 0.075f, 0.155f}, kCotton{0.66f, 0.61f, 0.50f}, kMoss{0.115f, 0.185f, 0.050f}, kMud{0.135f, 0.092f, 0.056f};

struct Yard : Painter {
    explicit Yard(MeshBuilder& b) : Painter(b, paintOf(HousePaint::Japan)), first(indexCount()) {}
    ~Yard() { grainWood(first); }
    Yard(const Yard&) = delete;
    Yard& operator=(const Yard&) = delete;
    uint32_t first;
};
void stick(MeshBuilder& b, vec3 from, vec3 to, float r0, float r1, vec3 color, int sides = 8) { b.tube({from, to}, {r0, r1}, sides, [&](int, int) { return color; }, kStd, true, true); }
void cane(MeshBuilder& b, vec3 from, vec3 to, float r, vec3 color) { // with its joints
    const int joints = std::max(static_cast<int>(glm::length(to - from) / 0.36f), 1);
    std::vector<vec3> spine;
    std::vector<float> radius;
    for (int i = 0; i <= 2 * joints; ++i) spine.push_back(glm::mix(from, to, static_cast<float>(i) / static_cast<float>(2 * joints))), radius.push_back(i % 2 ? r : 1.14f * r);
    b.tube(spine, radius, 7, [&](int i, int) { return color * (i % 2 ? 1.0f : 0.72f); }, kStd, true, true);
}
void stone(MeshBuilder& b, vec3 at, vec3 radii, vec3 color) {
    const uint32_t seed = b.rng().next();
    b.sphere(at, radii, 2, [&](vec3 d) { return d.y > 0.72f ? glm::mix(color, kMoss, 0.6f) : color * (0.80f + 0.22f * d.y); }, kStd,
             [seed](vec3 d) { return 0.92f + 0.16f * std::sin(static_cast<float>(seed & 15u) + 3.1f * d.x) * std::cos(2.7f * d.z + 2.0f * d.y); }, true);
}
} // namespace

void meshBambooPole(MeshBuilder& builder) { // 3.3 m, in place of a festoon pole
    Yard b(builder);
    cane(b, {0, -0.5f, 0}, {0, 3.55f, 0}, 0.055f, kCane);
    for (const float y : {3.20f, 3.27f, 3.34f}) ring(b, {0, y, 0}, kUp, 0.064f, 0.012f, {0.36f, 0.27f, 0.16f}, 10);
    b.box({0, 2.35f, 0.16f}, {0.006f, 0.66f, 0.125f}, kVermilion * 0.9f, kStd); // a tall banner
    for (const float y : {2.72f, 2.35f, 1.98f}) b.box({0, y, 0.16f}, {0.0075f, 0.115f, 0.075f}, kCotton, kStd);
    stick(b, {0, 3.02f, -0.02f}, {0, 3.02f, 0.30f}, 0.010f, 0.010f, kCane * 0.8f, 5);
    for (int i = 0; i < 6; ++i) stone(b, aroundY(1.05f * static_cast<float>(i), 0.17f, 0.04f), {0.12f, 0.11f, 0.12f}, kGranite);
}
void meshLanternLine(MeshBuilder& builder) { // 8 m along +Z, hung at both ends
    Yard b(builder);
    auto at = [](float t) { return vec3(0, -0.50f * 4.0f * t * (1.0f - t), 8.0f * t); };
    std::vector<vec3> line;
    for (int i = 0; i <= 18; ++i) line.push_back(at(static_cast<float>(i) / 18.0f));
    b.tube(line, std::vector<float>(line.size(), 0.009f), 4, [](int, int) { return vec3(0.045f, 0.036f, 0.030f); }, kStd);
    for (int i = 0; i < 9; ++i) {
        const vec3 p = at((static_cast<float>(i) + 0.5f) / 9.0f);
        hoopLantern(b, p - kUp * 0.24f, 0.145f, i % 2 ? kPaperGlow : kRedGlow);
    }
}
void meshWoodenStall(MeshBuilder& builder, int variant) { // the size of a market stall
    Yard b(builder);
    const vec3 cloth = variant ? kIndigo * 1.3f : kVermilion * 0.85f;
    for (const float x : {-1.15f, 1.15f})
        for (const float z : {-0.55f, 0.55f}) b.box({x, 1.16f, z}, {0.045f, 1.22f, 0.045f}, kCedar, kStd);
    for (int i = 0; i < 4; ++i) b.box({0, 0.84f, 0.10f + 0.16f * static_cast<float>(i)}, {1.22f, 0.022f, 0.075f}, jitterColor(b.rng(), kCedar * 1.4f, 0.1f), kStd);
    for (int i = 0; i < 13; ++i) b.box({-1.11f + 0.185f * static_cast<float>(i), 0.42f, 0.62f}, {0.082f, 0.40f, 0.014f}, jitterColor(b.rng(), kCedar * 1.15f, 0.14f), kStd);
    for (const float y : {0.14f, 0.70f}) b.box({0, y, 0.64f}, {1.20f, 0.030f, 0.012f}, kDarkCedar, kStd);
    b.box({0, 1.05f, -0.52f}, {1.12f, 0.022f, 0.14f}, kCedar * 1.25f, kStd); // shelf behind, with jars
    for (int i = 0; i < 6; ++i) lathe(b, {-0.9f + 0.36f * static_cast<float>(i), 1.072f, -0.52f}, {{0.055f, 0.0f}, {0.085f, 0.06f}, {0.075f, 0.15f}, {0.040f, 0.19f}, {0.050f, 0.21f}}, i % 3 == 0 ? vec3(0.13f, 0.22f, 0.30f) : i % 3 == 1 ? vec3(0.50f, 0.46f, 0.36f) : vec3(0.30f, 0.12f, 0.07f), 12);
    for (int i = 0; i < 4; ++i) { // trays: fish on leaves, or peaches, dumplings, radishes and rice cakes
        const vec3 c{-0.87f + 0.58f * static_cast<float>(i), 0.865f, 0.36f};
        b.box(c + kUp * 0.012f, {0.25f, 0.012f, 0.20f}, kCedar * 1.6f, kStd);
        for (const float s : {-1.0f, 1.0f}) b.box(c + vec3(s * 0.25f, 0.035f, 0), {0.010f, 0.035f, 0.20f}, kCedar, kStd), b.box(c + vec3(0, 0.035f, s * 0.20f), {0.25f, 0.035f, 0.010f}, kCedar, kStd);
        for (int x = 0; x < 4; ++x)
            for (int z = 0; z < 3; ++z) {
                const vec3 p = c + vec3(-0.17f + 0.113f * static_cast<float>(x), 0.06f, -0.12f + 0.12f * static_cast<float>(z));
                if (variant && i % 2 == 0) {
                    if (z != 1) continue;
                    ball(b, p, {0.036f, 0.026f, 0.14f}, x % 2 ? vec3(0.55f, 0.20f, 0.15f) : vec3(0.27f, 0.34f, 0.37f), 2);
                    b.cone(p + vec3(0, 0, -0.19f), p + vec3(0, 0, -0.11f), 0.045f, 4, {0.22f, 0.27f, 0.29f}, kStd, true);
                } else if (variant) ball(b, p, {0.050f, 0.030f, 0.046f}, x % 2 ? vec3(0.62f, 0.32f, 0.25f) : vec3(0.44f, 0.40f, 0.34f), 1);
                else if (i == 0) ball(b, p + kUp * 0.012f, vec3(0.052f), {0.78f, 0.38f, 0.28f}, 2);
                else if (i == 1) for (int k = 0; k < 3; ++k) ball(b, p + vec3(0, 0.0f, -0.038f + 0.038f * static_cast<float>(k)), vec3(0.021f), k == 0 ? vec3(0.76f, 0.38f, 0.44f) : k == 1 ? kCotton * 1.2f : vec3(0.36f, 0.46f, 0.18f), 1);
                else if (i == 2) { if (z == 1) stick(b, p + vec3(0, 0.0f, -0.13f), p + vec3(0, 0.0f, 0.10f), 0.012f, 0.034f, kCotton * 1.25f), ball(b, p + vec3(0, 0.02f, 0.14f), {0.045f, 0.028f, 0.055f}, {0.13f, 0.30f, 0.07f}, 1); }
                else { ball(b, p + kUp * 0.01f, {0.046f, 0.040f, 0.030f}, kCotton * 1.3f, 1), b.box(p + vec3(0, -0.004f, 0.026f), {0.018f, 0.024f, 0.006f}, {0.035f, 0.055f, 0.030f}, kStd); }
            }
    }
    tiledGable(b, {0, 2.30f, 0}, {1.48f, 0.98f}, 0.52f, 0.16f, kSlate, 0.17f);
    for (const float x : {-1.15f, 1.15f}) b.flatTri({x, 2.36f, -0.80f}, {x, 2.36f, 0.80f}, {x, 2.82f, 0}, kCedar, kStd), b.flatTri({x, 2.36f, 0.80f}, {x, 2.36f, -0.80f}, {x, 2.82f, 0}, kCedar, kStd);
    b.box({0, 2.33f, 0.55f}, {1.20f, 0.045f, 0.05f}, kDarkCedar, kStd);
    for (int i = 0; i < 6; ++i) { // the valance, in strips
        const uint32_t start = b.vertexCount();
        const float x0 = -1.08f + 0.36f * static_cast<float>(i) + 0.008f, x1 = x0 + 0.344f;
        face(b, {x0, 2.28f, 0.60f}, {x1, 2.28f, 0.60f}, {x1, 1.93f, 0.62f}, {x0, 1.93f, 0.62f}, {0, 0, 1}, cloth * (i % 2 ? 0.93f : 1.0f), MeshMaterial::Foliage);
        disc(b, {0.5f * (x0 + x1), 2.10f, 0.617f}, {0, 0, 1}, 0.050f, 0.075f, kCotton * 1.2f, MeshMaterial::Foliage, 14);
        b.setSway(start, [](vec3 p) { return 0.45f * std::max(2.28f - p.y, 0.0f); });
    }
    for (const float x : {-1.32f, 1.32f}) hoopLantern(b, {x, 1.92f, 0.72f}, 0.135f, variant ? kPaperGlow : kRedGlow), stick(b, {x, 2.10f, 0.72f}, {x, 2.33f, 0.72f}, 0.006f, 0.006f, kInk, 4);
    lathe(b, {1.62f, 0, 0.25f}, {{0.24f, 0.0f}, {0.26f, 0.34f}, {0.27f, 0.36f}, {0.24f, 0.36f}}, kCedar * 1.4f, 16); // a tub beside it
    for (const float y : {0.08f, 0.26f}) ring(b, {1.62f, y, 0.25f}, kUp, 0.262f, 0.012f, kCane, 18);
    for (int i = 0; i < 9; ++i) ball(b, vec3(1.62f, 0.35f, 0.25f) + aroundY(2.4f * static_cast<float>(i), 0.060f * std::sqrt(static_cast<float>(i))), vec3(0.066f), variant ? vec3(0.10f, 0.13f, 0.13f) : vec3(0.60f, 0.24f, 0.035f), 1);
}
void meshRoofedWell(MeshBuilder& builder) {
    Yard b(builder);
    for (int row = 0; row < 3; ++row) { // a square curb of granite
        const float y = 0.02f + 0.23f * static_cast<float>(row), r = 0.80f;
        for (int s = 0; s < 4; ++s) {
            const vec3 out = aroundY(0.5f * kPi * static_cast<float>(s)), along = aroundY(0.5f * kPi * static_cast<float>(s + 1));
            for (const float t : {-0.44f, 0.44f}) b.box(out * r + along * (t + 0.10f * static_cast<float>(row % 2 ? 1 : -1)) + kUp * y, {0.43f, 0.110f, 0.12f}, jitterColor(b.rng(), kGranite, 0.12f), kStd, along);
        }
    }
    b.box({0, 0.34f, 0}, {0.70f, 0.01f, 0.70f}, {0.025f, 0.065f, 0.070f}, MeshMaterial::Metal);
    for (const float x : {-0.98f, 0.98f}) {
        for (const float z : {-0.80f, 0.80f}) stick(b, {x, -0.3f, z}, {0.94f * x, 2.12f, 0.92f * z}, 0.070f, 0.060f, kCedar, 9), stone(b, {x, 0.0f, z}, {0.16f, 0.12f, 0.16f}, kGranite);
        b.box({0.95f * x, 2.10f, 0}, {0.055f, 0.055f, 0.98f}, kDarkCedar, kStd);
        b.flatTri({0.95f * x, 2.16f, -0.8f}, {0.95f * x, 2.16f, 0.8f}, {0.95f * x, 2.72f, 0}, kCotton, kStd), b.flatTri({0.95f * x, 2.16f, 0.8f}, {0.95f * x, 2.16f, -0.8f}, {0.95f * x, 2.72f, 0}, kCotton, kStd);
    }
    for (const float z : {-0.74f, 0.74f}) b.box({0, 2.16f, z}, {1.20f, 0.055f, 0.050f}, kDarkCedar, kStd);
    tiledGable(b, {0, 2.12f, 0}, {1.42f, 1.18f}, 0.72f, 0.20f, kSlate, 0.19f);
    b.box({0, 2.30f, 0}, {0.95f, 0.045f, 0.045f}, kDarkCedar, kStd); // the wheel, a rope and a bucket
    ring(b, {0, 2.06f, 0}, {1, 0, 0}, 0.15f, 0.028f, kCedar, 18);
    stick(b, {0, 2.24f, 0}, {0, 2.06f, 0}, 0.012f, 0.012f, kInk, 5);
    stick(b, {0, 2.06f, 0.15f}, {0, 0.95f, 0.15f}, 0.011f, 0.011f, {0.42f, 0.33f, 0.20f}, 5);
    lathe(b, {0, 0.66f, 0.15f}, {{0.10f, 0.0f}, {0.125f, 0.22f}, {0.115f, 0.22f}, {0.095f, 0.05f}}, kCedar * 1.5f, 14);
    for (const float y : {0.70f, 0.83f}) ring(b, {0, y, 0.15f}, kUp, 0.116f, 0.007f, kCane, 14);
    hoopLantern(b, {0, 1.90f, 0.74f}, 0.13f, kRedGlow);
    b.box({0.55f, 0.735f, 0.80f}, {0.34f, 0.014f, 0.014f}, kCane, kStd); // a dipper laid across
    lathe(b, {0.20f, 0.720f, 0.80f}, {{0.040f, 0.0f}, {0.045f, 0.065f}, {0.040f, 0.065f}}, kCane * 1.1f, 10);
}
void meshZenGarden(MeshBuilder& builder) { // 3 by 2 m of gravel, raked round its stones
    Yard b(builder);
    constexpr float kUpBy = 0.11f; // its frame stands out of uneven ground
    const uint32_t start = b.vertexCount();
    constexpr float hx = 1.45f, hz = 0.95f;
    for (const float s : {-1.0f, 1.0f}) b.box({0, -0.08f, s * (hz + 0.06f)}, {hx + 0.12f, 0.24f, 0.06f}, kDarkCedar * 1.3f, kStd), b.box({s * (hx + 0.06f), -0.08f, 0}, {0.06f, 0.24f, hz}, kDarkCedar * 1.3f, kStd);
    const std::array<vec3, 3> rocks{vec3(-0.72f, 0.34f, 0.18f), vec3(0.50f, 0.26f, -0.30f), vec3(0.88f, 0.17f, 0.10f)}; // x, radius, z
    constexpr int kX = 58, kZ = 38;
    auto height = [&](float x, float z) {
        float near = 1e9f;
        for (const vec3& r : rocks) near = std::min(near, glm::length(glm::vec2(x - r.x, z - r.z)) - r.y);
        const float rings = std::cos(near * 2.0f * kPi / 0.105f), rows = std::cos(z * 2.0f * kPi / 0.105f), blend = glm::smoothstep(0.30f, 0.42f, near);
        return 0.085f + 0.011f * glm::mix(rings, rows, blend);
    };
    for (int i = 0; i < kX; ++i)
        for (int k = 0; k < kZ; ++k) {
            auto at = [&](int x, int z) { const float px = -hx + 2.0f * hx * static_cast<float>(x) / kX, pz = -hz + 2.0f * hz * static_cast<float>(z) / kZ; return vec3(px, height(px, pz), pz); };
            face(b, at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1), kUp, jitterColor(b.rng(), {0.62f, 0.59f, 0.52f}, 0.035f));
        }
    for (size_t i = 0; i < rocks.size(); ++i) {
        const vec3 at{rocks[i].x, 0.12f, rocks[i].z};
        ball(b, at - kUp * 0.02f, {rocks[i].y * 1.12f, 0.035f, rocks[i].y * 1.05f}, kMoss, 2);
        stone(b, at + kUp * 0.02f, {rocks[i].y * 0.78f, rocks[i].y * (i == 0 ? 1.25f : 0.75f), rocks[i].y * 0.70f}, kGranite * 0.85f);
    }
    for (int i = 0; i < 26; ++i) ball(b, vec3(-1.15f, 0.20f, -0.62f) + aroundY(2.4f * static_cast<float>(i), 0.040f * std::sqrt(static_cast<float>(i)), 0.10f * std::cos(0.33f * std::sqrt(static_cast<float>(i)))), vec3(0.060f), jitterColor(b.rng(), {0.085f, 0.19f, 0.055f}, 0.2f), 0); // clipped box
    stick(b, {1.18f, 0.12f, -0.80f}, {0.62f, 0.16f, 0.72f}, 0.013f, 0.013f, kCane, 6); // the rake
    b.box({0.60f, 0.14f, 0.78f}, {0.20f, 0.016f, 0.020f}, kCedar * 1.4f, kStd, {1, 0, 0.36f});
    b.transform(start, [](vec3 v) { return v; }, {0, kUpBy, 0});
}
void meshArchedBridge(MeshBuilder& builder) { // along Z; bridgeHeight() in WorldColliders.cpp
    Yard b(builder);
    constexpr float kHalf = 4.1f, kWide = 0.78f, kRise = 0.95f;
    auto deck = [](float z) { return 0.10f + kRise * (1.0f - z * z / (kHalf * kHalf)); };
    constexpr int kBoards = 40;
    for (int i = 0; i < kBoards; ++i) {
        const float z0 = -kHalf + 2.0f * kHalf * static_cast<float>(i) / kBoards, z1 = z0 + 2.0f * kHalf / kBoards;
        const vec3 a{0, deck(z0), z0}, c{0, deck(z1), z1};
        b.box(0.5f * (a + c) - kUp * 0.025f, {kWide, 0.025f, 0.5f * glm::length(c - a) - 0.006f}, jitterColor(b.rng(), kCedar * 1.35f, 0.10f), kStd, {1, 0, 0}, glm::cross(glm::normalize(c - a), vec3(1, 0, 0)));
    }
    for (const float s : {-1.0f, 1.0f}) {
        std::vector<vec3> beam, rail, mid;
        for (int i = 0; i <= 20; ++i) { const float z = -kHalf + 2.0f * kHalf * static_cast<float>(i) / 20.0f; beam.push_back({s * kWide, deck(z) - 0.12f, z}), rail.push_back({s * kWide, deck(z) + 0.78f, z}), mid.push_back({s * kWide, deck(z) + 0.42f, z}); }
        for (size_t i = 0; i + 1 < beam.size(); ++i) {
            const vec3 d = beam[i + 1] - beam[i];
            b.box(0.5f * (beam[i] + beam[i + 1]), {0.51f * glm::length(d), 0.115f, 0.050f}, kVermilion * 0.95f, kStd, d);
            b.box(0.5f * (mid[i] + mid[i + 1]), {0.51f * glm::length(d), 0.030f, 0.026f}, kVermilion, kStd, d);
        }
        b.tube(rail, std::vector<float>(rail.size(), 0.048f), 9, [](int, int) { return kVermilion * 1.05f; }, kStd, true, true);
        for (int i = 0; i < 7; ++i) {
            const float z = -kHalf + 0.08f + (2.0f * kHalf - 0.16f) * static_cast<float>(i) / 6.0f;
            const bool end = i % 3 == 0;
            const float top = deck(z) + (end ? 0.93f : 0.78f), r = end ? 0.080f : 0.042f;
            stick(b, {s * kWide, deck(z) - (end ? 1.0f : 0.2f), z}, {s * kWide, top, z}, r, r, kVermilion, 11);
            if (!end) continue;
            lathe(b, {s * kWide, top, z}, {{0.092f, 0.0f}, {0.092f, 0.045f}, {0.050f, 0.060f}, {0.082f, 0.105f}, {0.070f, 0.160f}, {0.008f, 0.215f}}, kInk * 1.8f, 12); // onion caps
        }
        for (const float z : {-1.35f, 1.35f}) stick(b, {s * 0.62f, -0.9f, z}, {s * 0.62f, deck(z) - 0.1f, z}, 0.085f, 0.085f, kVermilion * 0.7f, 10);
    }
}

// --- Rice
void meshPaddy(MeshBuilder& builder, int variant, int lod) {
    Yard b(builder);
    const float hx = kPaddyHalf.x, hz = kPaddyHalf.y, crest = kPaddyCrest;
    const uint32_t bed = b.vertexCount();
    if (lod == 0) { // mud, not quite even
        constexpr int kX = 14, kZ = 10;
        auto at = [&](int x, int z) { const float px = hx * (2.0f * static_cast<float>(x) / kX - 1.0f), pz = hz * (2.0f * static_cast<float>(z) / kZ - 1.0f); return vec3(px, kPaddyMud + 0.022f * std::sin(2.3f * px + 1.1f * pz) * std::cos(2.9f * pz), pz); };
        for (int x = 0; x < kX; ++x) for (int z = 0; z < kZ; ++z) face(b, at(x, z), at(x + 1, z), at(x + 1, z + 1), at(x, z + 1), kUp, jitterColor(b.rng(), kMud, 0.10f), MeshMaterial::PoolBed);
    } else face(b, {-hx, kPaddyMud, -hz}, {hx, kPaddyMud, -hz}, {hx, kPaddyMud, hz}, {-hx, kPaddyMud, hz}, kUp, kMud, MeshMaterial::PoolBed);
    b.setSway(bed, 1.0f); // wet
    // Banks: earth, with grass on top. Down the slope they become a wall
    const uint32_t banks = b.vertexCount(); // PoolBed, but dry: no light of the ripples up here
    for (int s = 0; s < 4; ++s) {
        const bool ends = s < 2;
        const float sign = s % 2 ? 1.0f : -1.0f, reach = (ends ? hz : hx) + crest, off = ends ? hx : hz;
        const vec3 out = ends ? vec3(sign, 0, 0) : vec3(0, 0, sign), along = ends ? vec3(0, 0, 1) : vec3(1, 0, 0);
        const int n = lod == 0 ? 16 : lod == 1 ? 5 : 1;
        auto at = [&](int i, float d, float y) {
            const float t = -reach + 2.0f * reach * static_cast<float>(i) / static_cast<float>(n), wave = lod == 0 && i > 0 && i < n ? 0.030f * std::sin(3.7f * t + static_cast<float>(s)) : 0.0f;
            return along * t + out * (off + d + wave) + kUp * (y + 0.4f * wave);
        };
        const float top = kPaddyBank - (ends ? 0.004f : 0.0f); // where two cross
        for (int i = 0; i < n; ++i) {
            const vec3 grass = jitterColor(b.rng(), {0.150f, 0.255f, 0.065f}, 0.14f), earth = jitterColor(b.rng(), {0.205f, 0.145f, 0.085f}, 0.12f);
            face(b, at(i, -crest, top - 0.03f), at(i + 1, -crest, top - 0.03f), at(i + 1, 0.0f, top), at(i, 0.0f, top), kUp, grass, MeshMaterial::PoolBed);
            face(b, at(i, 0.0f, top), at(i + 1, 0.0f, top), at(i + 1, crest, top - 0.03f), at(i, crest, top - 0.03f), kUp, grass * 1.06f, MeshMaterial::PoolBed);
            face(b, at(i, -crest, top - 0.03f), at(i + 1, -crest, top - 0.03f), at(i + 1, -crest - 0.10f, 0.08f), at(i, -crest - 0.10f, 0.08f), -out, earth * 0.8f, MeshMaterial::PoolBed);
            const vec3 l0 = at(i, crest, top - 0.03f), r0 = at(i + 1, crest, top - 0.03f), l1 = at(i, crest + 0.10f, 0.12f), r1 = at(i + 1, crest + 0.10f, 0.12f), l2 = at(i, crest + 0.26f, kPaddyFoot), r2 = at(i + 1, crest + 0.26f, kPaddyFoot);
            face(b, l0, r0, r1, l1, out, glm::mix(earth, grass, 0.6f), MeshMaterial::PoolBed), face(b, l1, r1, r2, l2, out, earth, MeshMaterial::PoolBed);
        }
    }
    b.setSway(banks, 0.0f);
    const uint32_t leaves = b.vertexCount();
    const float inX = hx - crest - 0.32f, inZ = hz - crest - 0.30f;
    const vec3 low = variant ? vec3(0.075f, 0.190f, 0.035f) : vec3(0.12f, 0.27f, 0.055f), high = variant ? vec3(0.255f, 0.455f, 0.075f) : vec3(0.36f, 0.58f, 0.13f);
    const float tall = variant ? 0.52f : 0.27f;
    const int rows = variant ? 15 : 12, along = lod == 0 ? (variant ? 21 : 17) : 7;
    for (int r = 0; r < rows; ++r) {
        const float z = inZ * (2.0f * (static_cast<float>(r) + 0.5f) / static_cast<float>(rows) - 1.0f);
        if (lod > 0) { // a row seen from afar
            if (lod == 2 && r % 2) continue;
            for (int i = 0; i < along; ++i) {
                const float x0 = inX * (2.0f * static_cast<float>(i) / static_cast<float>(along) - 1.0f), x1 = x0 + 2.0f * inX / static_cast<float>(along) * (variant ? 1.0f : 0.62f), w = lod == 2 ? 0.20f : variant ? 0.10f : 0.06f;
                const vec3 c = jitterColor(b.rng(), high, 0.12f), n = kUp;
                for (const float s : {-1.0f, 1.0f}) {
                    const uint32_t v = b.vertex({x0, kPoolWater - 0.05f, z + s * w}, n, low, MeshMaterial::Foliage);
                    b.vertex({x1, kPoolWater - 0.05f, z + s * w}, n, low, MeshMaterial::Foliage), b.vertex({x1, kPoolWater + 0.75f * tall, z}, n, c, MeshMaterial::Foliage), b.vertex({x0, kPoolWater + 0.75f * tall, z}, n, c, MeshMaterial::Foliage);
                    b.quad(v, v + 1, v + 2, v + 3);
                }
            }
            continue;
        }
        for (int i = 0; i < along; ++i) {
            const vec3 root{inX * (2.0f * (static_cast<float>(i) + 0.5f) / static_cast<float>(along) - 1.0f) + b.rng().range(-0.03f, 0.03f), kPaddyMud, z + b.rng().range(-0.03f, 0.03f)};
            const int blades = variant ? 7 : 5;
            for (int k = 0; k < blades; ++k) {
                const float a = 2.39996f * static_cast<float>(k + i), h = (tall + kPoolWater - kPaddyMud) * b.rng().range(0.78f, 1.12f), w = variant ? 0.017f : 0.012f;
                const vec3 way = aroundY(a), side = aroundY(a + 0.5f * kPi) * w, n = glm::normalize(way * 0.3f + kUp);
                const vec3 m = root + kUp * (0.62f * h) + way * (0.13f * h), tip = root + kUp * (0.94f * h) + way * ((variant ? 0.42f : 0.30f) * h), c = jitterColor(b.rng(), high, 0.16f);
                const uint32_t v = b.vertex(root - side, n, low, MeshMaterial::Foliage);
                b.vertex(root + side, n, low, MeshMaterial::Foliage), b.vertex(m + side, n, glm::mix(low, c, 0.7f), MeshMaterial::Foliage), b.vertex(m - side, n, glm::mix(low, c, 0.7f), MeshMaterial::Foliage), b.vertex(tip, n, c * 1.1f, MeshMaterial::Foliage);
                b.quad(v, v + 1, v + 2, v + 3), b.tri(v + 3, v + 2, v + 4);
            }
        }
    }
    if (lod == 0) // grass hanging over the banks
        for (int i = 0; i < 150; ++i) {
            const bool ends = b.rng().chance(0.43f);
            const float t = b.rng().range(-1.0f, 1.0f), s = b.rng().chance(0.5f) ? 1.0f : -1.0f, d = b.rng().range(-0.9f, 0.9f) * crest;
            const vec3 p = ends ? vec3(s * hx + d, kPaddyBank - 0.03f, t * hz) : vec3(t * hx, kPaddyBank - 0.03f, s * hz + d);
            const float a = b.rng().range(0.0f, 6.28f), h = b.rng().range(0.08f, 0.21f);
            for (int k = 0; k < 3; ++k) { const vec3 q = aroundY(a + 2.1f * static_cast<float>(k), 0.022f); b.flatTri(p - q, p + q, p + kUp * h + aroundY(a + 1.3f * static_cast<float>(k), 0.5f * h), jitterColor(b.rng(), {0.20f, 0.35f, 0.080f}, 0.2f), MeshMaterial::Foliage, {0, 3, 0}); }
        }
    b.setSway(leaves, [](vec3 p) { return 1.1f * std::max(p.y - kPoolWater, 0.0f); });
}
void meshPaddyWater(MeshBuilder& b) {
    const float hx = kPaddyHalf.x - kPaddyCrest - 0.02f, hz = kPaddyHalf.y - kPaddyCrest - 0.02f;
    b.flatQuad({-hx, kPoolWater, hz}, {hx, kPoolWater, hz}, {hx, kPoolWater, -hz}, {-hx, kPoolWater, -hz}, {0.1f, 0.2f, 0.2f}, kStd);
}
void meshScarecrow(MeshBuilder& builder) { // in a straw hat and an old jacket
    Yard b(builder);
    cane(b, {0, -0.5f, 0}, {0, 1.62f, 0}, 0.026f, kCane * 0.8f), cane(b, {-0.62f, 1.18f, 0}, {0.62f, 1.18f, 0}, 0.020f, kCane * 0.8f);
    const vec3 cloth = kIndigo * 1.5f, straw{0.52f, 0.40f, 0.17f};
    const uint32_t coat = b.vertexCount();
    for (const float s : {-1.0f, 1.0f}) {
        b.box({s * 0.115f, 0.98f, 0}, {0.125f, 0.27f, 0.085f}, cloth, kStd);
        b.box({s * 0.36f, 1.13f, 0}, {0.19f, 0.105f, 0.065f}, cloth * 1.1f, kStd);
        b.box({s * 0.06f, 1.08f, 0.088f}, {0.020f, 0.17f, 0.005f}, kCotton, kStd, {1, s * 0.35f, 0});
        for (int i = 0; i < 9; ++i) b.cone({s * 0.54f, 1.13f, 0}, vec3(s * 0.74f, 1.10f, 0) + aroundY(0.7f * static_cast<float>(i), 0.05f), 0.014f, 3, straw, kStd);
    }
    b.box({0, 0.84f, 0}, {0.25f, 0.035f, 0.092f}, kVermilion * 0.8f, kStd);
    b.setSway(coat, 0.05f);
    ball(b, {0, 1.46f, 0}, {0.125f, 0.14f, 0.125f}, kCotton, 2);
    for (const float s : {-1.0f, 1.0f}) { ball(b, {s * 0.045f, 1.475f, 0.116f}, {0.014f, 0.018f, 0.010f}, kInk, 1); b.box({s * 0.045f, 1.520f, 0.112f}, {0.026f, 0.006f, 0.006f}, kInk, kStd, {1, s * 0.3f, 0}); }
    b.box({0, 1.405f, 0.118f}, {0.030f, 0.005f, 0.006f}, kInk, kStd);
    for (int i = 0; i < 26; ++i) { const float a0 = 2.0f * kPi * static_cast<float>(i) / 26.0f, a1 = a0 + 2.0f * kPi / 26.0f; b.flatTri(aroundY(a1, 0.36f, 1.50f), aroundY(a0, 0.36f, 1.50f), {0, 1.75f, 0}, straw * (i % 2 ? 0.86f : 1.06f), kStd), b.flatTri(aroundY(a0, 0.36f, 1.50f), aroundY(a1, 0.36f, 1.50f), {0, 1.68f, 0}, straw * 0.6f, kStd); }
}
void meshCrane(MeshBuilder& b) { // red-crowned, a metre and a half tall
    const vec3 white{0.86f, 0.86f, 0.84f}, black{0.030f, 0.030f, 0.034f};
    for (const float s : {-1.0f, 1.0f}) {
        const uint32_t first = b.vertexCount();
        b.tube({{s * 0.055f, 0.74f, -0.02f}, {s * 0.050f, 0.38f, 0.01f}, {s * 0.050f, 0.02f, -0.02f}}, {0.020f, 0.012f, 0.010f}, 6, [&](int i, int) { return i == 1 ? black * 2.2f : black * 1.5f; }, MeshMaterial::Leg, true, true);
        for (const float t : {-0.5f, 0.0f, 0.5f}) b.tube({{s * 0.050f, 0.015f, -0.02f}, {s * 0.050f + 0.09f * std::sin(t), 0.008f, -0.02f + 0.10f * std::cos(t)}}, {0.008f, 0.004f}, 4, [&](int, int) { return black * 1.5f; }, MeshMaterial::Leg, true, true);
        b.setSway(first, [s](vec3 p) { return s * std::max(0.74f - p.y, 0.0f); });
    }
    b.sphere({0, 0.86f, -0.02f}, {0.150f, 0.155f, 0.310f}, 3, [&](vec3 d) { return white * (0.90f + 0.10f * d.y); }, kStd);
    for (int i = 0; i < 11; ++i) { // the plumes that fall over its tail
        const float t = (static_cast<float>(i) - 5.0f) / 5.0f;
        b.tube({{0.11f * t, 0.93f - 0.05f * std::abs(t), -0.16f}, {0.14f * t, 0.90f - 0.07f * std::abs(t), -0.34f}, {0.13f * t, 0.72f - 0.05f * std::abs(t), -0.46f}}, {0.040f, 0.034f, 0.006f}, 5, [&](int, int) { return black; }, kStd, true, true);
    }
    const std::vector<vec3> neck{{0, 0.93f, 0.22f}, {0, 1.08f, 0.31f}, {0, 1.24f, 0.29f}, {0, 1.38f, 0.25f}, {0, 1.47f, 0.28f}};
    b.tube(neck, {0.075f, 0.050f, 0.036f, 0.032f, 0.034f}, 9, [&](int i, int) { return i == 0 ? white : black; }, kStd, true, true);
    b.sphere({0, 1.485f, 0.305f}, {0.044f, 0.046f, 0.066f}, 2, [&](vec3 d) { return d.y > 0.45f ? vec3(0.62f, 0.045f, 0.025f) : d.z < 0.1f ? white : black; }, kStd);
    b.cone({0, 1.478f, 0.355f}, {0, 1.455f, 0.525f}, 0.019f, 6, {0.33f, 0.32f, 0.22f}, kStd);
    for (const float s : {-1.0f, 1.0f}) b.sphere({s * 0.037f, 1.492f, 0.325f}, vec3(0.007f), 1, [](vec3) { return vec3(0.01f); }, kStd);
}

} // namespace ocean
