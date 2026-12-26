#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// Things people carry and use: chests, a bottle, a shovel, a map, and the hole the shovel leaves.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard;
const vec3 kIron{0.050f, 0.052f, 0.058f}, kBrass{0.60f, 0.39f, 0.10f}, kRope{0.44f, 0.34f, 0.20f};
} // namespace

// Stands on y = 0, the lock faces +Z. 0 = plain and roped, 1 = iron-bound, 2 = dark wood and brass.
void meshChest(MeshBuilder& b, int tier) {
    const float s = tier == 0 ? 0.78f : tier == 1 ? 1.0f : 1.2f;
    const vec3 wood = tier == 0 ? vec3(0.40f, 0.25f, 0.13f) : tier == 1 ? vec3(0.29f, 0.17f, 0.08f) : vec3(0.17f, 0.095f, 0.047f);
    const vec3 metal = tier == 2 ? kBrass : kIron;
    const float w = 0.36f, d = 0.225f, h = 0.255f; // half width and depth, height of the box
    const uint32_t first = b.vertexCount(), index = b.indexCount();
    // Planked box
    for (int i = 0; i < 3; ++i) {
        const float y = h * (static_cast<float>(i) + 0.5f) / 3.0f;
        const vec3 c = jitterColor(b.rng(), wood, 0.13f);
        for (const float side : {1.0f, -1.0f}) {
            b.box({0, y, side * (d - 0.012f)}, {w, h / 6.0f - 0.003f, 0.012f}, c, kStd);
            b.box({side * (w - 0.012f), y, 0}, {0.012f, h / 6.0f - 0.003f, d - 0.02f}, c * 0.94f, kStd);
        }
    }
    b.box({0, 0.45f * h, 0}, {w - 0.02f, 0.45f * h, d - 0.02f}, wood * 0.35f, kStd); // dark behind the gaps
    // Barrel lid
    constexpr int kStaves = 7;
    const float base = h + 0.012f, r = d + 0.006f, lift = 0.72f;
    auto rim = [&](float a, float grow) { return vec3(0, base + std::sin(a) * (r + grow) * lift, std::cos(a) * (r + grow)); };
    for (int i = 0; i < kStaves; ++i) {
        const float a = kPi * static_cast<float>(i) / kStaves, e = kPi * static_cast<float>(i + 1) / kStaves;
        const vec3 p = rim(a, 0), q = rim(e, 0), c = jitterColor(b.rng(), wood, 0.13f), x{w + 0.004f, 0, 0};
        b.flatQuad(p - x, p + x, q + x, q - x, c, kStd);
        for (const float side : {1.0f, -1.0f}) {
            const vec3 m{side * w, base, 0}, u = p + side * x, v = q + side * x;
            if (side > 0) b.flatTri(m, v, u, wood * 0.85f, kStd);
            else b.flatTri(m, u, v, wood * 0.85f, kStd);
        }
    }
    b.grainWood(index);
    // Bands
    const bool roped = tier == 0;
    for (const float x : {-0.62f * w, 0.62f * w}) {
        const float half = roped ? 0.014f : 0.027f;
        const vec3 c = roped ? kRope : metal;
        for (int i = 0; i < kStaves; ++i) {
            const vec3 p = rim(kPi * static_cast<float>(i) / kStaves, 0.012f), q = rim(kPi * static_cast<float>(i + 1) / kStaves, 0.012f);
            b.box(0.5f * (p + q) + vec3(x, 0, 0), {half, 0.5f * glm::length(q - p) + 0.004f, 0.010f}, c, kStd, {1, 0, 0}, q - p);
        }
        for (const float side : {1.0f, -1.0f}) b.box({x, 0.5f * h, side * (d + 0.006f)}, {half, 0.5f * h + 0.012f, 0.010f}, c, kStd);
        if (!roped)
            for (const float y : {0.06f, 0.18f}) b.sphere({x, y, d + 0.018f}, vec3(0.010f), 1, [&](vec3) { return metal * 1.7f; }, kStd);
    }
    if (!roped) {
        for (const float x : {-1.0f, 1.0f}) // corners
            for (const float z : {-1.0f, 1.0f}) b.box({x * w, 0.5f * h, z * d}, {0.020f, 0.5f * h + 0.004f, 0.020f}, metal, kStd);
        b.box({0, base, 0}, {w + 0.010f, 0.012f, d + 0.012f}, metal, kStd);
    }
    // Lock and handles
    const vec3 plate = tier == 0 ? kIron : kBrass;
    b.box({0, h - 0.035f, d + 0.014f}, {0.045f, 0.055f, 0.012f}, plate, kStd);
    b.box({0, h - 0.045f, d + 0.027f}, {0.010f, 0.020f, 0.004f}, vec3(0.01f), kStd);
    for (const float side : {1.0f, -1.0f}) {
        std::vector<vec3> loop;
        for (int i = 0; i <= 8; ++i) {
            const float a = kPi * static_cast<float>(i) / 8.0f;
            loop.push_back({side * (w + 0.012f + 0.035f * std::sin(a)), 0.62f * h - 0.045f * std::sin(a), 0.075f * std::cos(a)});
        }
        b.tube(loop, std::vector<float>(loop.size(), 0.011f), 6, [&](int, int) { return roped ? kRope : metal * 1.2f; }, kStd);
    }
    if (tier == 2) { // a jewel on the lid
        b.sphere({0, base + 0.95f * r * lift, 0.30f * r}, {0.045f, 0.030f, 0.045f}, 1, [](vec3) { return vec3(0.45f, 0.03f, 0.04f); }, kStd, nullptr, true);
        b.sphere({0, base + 0.93f * r * lift, 0.28f * r}, {0.060f, 0.020f, 0.060f}, 1, [&](vec3) { return kBrass; }, kStd);
    }
    b.place(first, {0, 0, 0}, 0.0f, s);
}

// Lies on its side along Z.
void meshBottle(MeshBuilder& b) {
    const vec3 glass{0.055f, 0.20f, 0.125f}, paper{0.80f, 0.68f, 0.44f};
    const float y = 0.075f;
    b.tube({{0, y, -0.165f}, {0, y, -0.16f}, {0, y, -0.02f}, {0, y, 0.03f}, {0, y, 0.075f}, {0, y, 0.15f}, {0, y, 0.165f}}, {0.045f, 0.072f, 0.074f, 0.066f, 0.030f, 0.026f, 0.033f}, 12,
           [&](int ring, int seg) { return glass * (ring > 4 ? 1.3f : 1.0f) * (seg % 6 == 2 ? 2.6f : 1.0f); }, kStd); // a glint along the side
    b.tube({{0, y, 0.16f}, {0, y, 0.20f}}, {0.024f, 0.027f}, 8, [](int, int) { return vec3(0.42f, 0.27f, 0.14f); }, kStd); // cork
    b.tube({{0.012f, y + 0.045f, -0.13f}, {0.012f, y + 0.045f, 0.0f}}, {0.032f, 0.032f}, 8, [&](int, int) { return paper; }, kStd); // seen through the glass
    b.tube({{0, y, -0.07f}, {0, y, -0.055f}}, {0.078f, 0.078f}, 12, [&](int, int) { return kRope; }, kStd);
}

// Held upright: the grip at y = 0, the blade up at +Y, its face to +Z.
void meshShovel(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    const vec3 wood{0.34f, 0.205f, 0.105f};
    b.tube({{0, 0, 0}, {0, 0.45f, 0}, {0, 0.92f, 0}}, {0.017f, 0.020f, 0.019f}, 8, [&](int, int) { return wood; }, kStd);
    b.box({0, -0.015f, 0}, {0.068f, 0.017f, 0.017f}, wood * 1.1f, kStd);
    b.grainWood(index);
    b.tube({{0, 0.86f, 0}, {0, 0.98f, 0.004f}}, {0.026f, 0.030f}, 8, [&](int, int) { return kIron * 1.5f; }, kStd);
    // Slightly dished blade with a point
    const vec3 steel{0.16f, 0.165f, 0.175f};
    constexpr std::array<std::pair<float, float>, 5> kOutline{{{0.95f, 0.098f}, {1.00f, 0.112f}, {1.12f, 0.108f}, {1.21f, 0.072f}, {1.26f, 0.004f}}};
    for (const float side : {1.0f, -1.0f})
        for (size_t i = 0; i + 1 < kOutline.size(); ++i) {
            const auto [y0, x0] = kOutline[i];
            const auto [y1, x1] = kOutline[i + 1];
            for (const float face : {1.0f, -1.0f}) {
                const vec3 a{0, y0, face * 0.004f - 0.012f}, c{0, y1, face * 0.004f - 0.012f}, e{side * x1, y1, face * 0.004f + 0.012f}, f{side * x0, y0, face * 0.004f + 0.012f};
                if (side * face > 0) b.flatQuad(a, f, e, c, steel * (i == 0 ? 0.8f : 1.1f), kStd);
                else b.flatQuad(a, c, e, f, steel * (i == 0 ? 0.8f : 1.1f), kStd);
            }
        }
}

// Unrolled between two hands, the drawn side towards -Z (the reader).
void meshMapScroll(MeshBuilder& b) {
    const vec3 paper{0.78f, 0.64f, 0.40f}, ink{0.17f, 0.09f, 0.04f};
    const float w = 0.21f, h = 0.145f;
    for (int i = 0; i < 6; ++i) {
        auto at = [&](int k, float y) { const float x = -w + 2.0f * w * static_cast<float>(k) / 6.0f; return vec3(x, y, 0.35f * x * x); };
        const vec3 c = paper * (i % 2 ? 0.96f : 1.03f);
        b.flatQuad(at(i, -h), at(i, h), at(i + 1, h), at(i + 1, -h), c, kStd);
        const vec3 back{0, 0, 0.004f};
        b.flatQuad(at(i, -h) + back, at(i + 1, -h) + back, at(i + 1, h) + back, at(i, h) + back, c * 0.75f, kStd);
    }
    for (const float side : {1.0f, -1.0f}) {
        const float x = side * (w + 0.012f), z = 0.35f * w * w;
        b.tube({{x, -h, z}, {x, h, z}}, {0.018f, 0.018f}, 8, [&](int, int) { return paper * 0.85f; }, kStd);
    }
    for (const auto& [x, y] : {std::pair{-0.08f, 0.03f}, std::pair{-0.04f, 0.0f}, std::pair{0.0f, 0.02f}, std::pair{0.04f, -0.02f}}) b.box({x, y, 0.35f * x * x - 0.003f}, {0.013f, 0.004f, 0.002f}, ink, kStd);
    for (const float a : {0.7f, -0.7f}) b.box({0.095f, -0.05f, -0.001f}, {0.028f, 0.006f, 0.002f}, {0.50f, 0.03f, 0.02f}, kStd, {std::cos(a), std::sin(a), 0});
}

// A pit with its spoil heaped beside it, on level ground at y = 0.
void meshDugHole(MeshBuilder& b) {
    const vec3 sand{0.47f, 0.35f, 0.20f}, dark{0.060f, 0.040f, 0.022f};
    constexpr int kSides = 14;
    std::array<float, kSides> wobble{};
    for (float& v : wobble) v = b.rng().range(0.9f, 1.12f);
    auto ring = [&](int i, float radius, float y) { return aroundY(-2.0f * kPi * static_cast<float>(i) / kSides, radius * wobble[static_cast<size_t>(i % kSides)], y); };
    for (int i = 0; i < kSides; ++i) {
        const vec3 c = jitterColor(b.rng(), sand, 0.1f);
        b.flatQuad(ring(i, 0.80f, -0.05f), ring(i + 1, 0.80f, -0.05f), ring(i + 1, 0.60f, 0.10f), ring(i, 0.60f, 0.10f), c, kStd);
        b.flatQuad(ring(i, 0.60f, 0.10f), ring(i + 1, 0.60f, 0.10f), ring(i + 1, 0.44f, 0.035f), ring(i, 0.44f, 0.035f), c * 0.62f, kStd);
        b.flatTri(ring(i, 0.44f, 0.035f), ring(i + 1, 0.44f, 0.035f), {0, 0.030f, 0}, dark, kStd);
    }
    for (int i = 0; i < 5; ++i) {
        const float a = 0.4f + 0.42f * static_cast<float>(i);
        b.sphere(aroundY(a, b.rng().range(0.78f, 0.95f), 0.0f), vec3(b.rng().range(0.16f, 0.27f)) * vec3(1, 0.75f, 1), 1, [&](vec3) { return jitterColor(b.rng(), sand, 0.09f); }, kStd, nullptr, true);
    }
}

} // namespace ocean
