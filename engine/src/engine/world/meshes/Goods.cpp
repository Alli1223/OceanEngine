#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

#include <tuple>

// Merchandise and parcels, all standing on y = 0, and the board the merchant pins jobs to.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard;
const vec3 kIron{0.050f, 0.052f, 0.058f}, kBrass{0.60f, 0.39f, 0.10f}, kRope{0.44f, 0.34f, 0.20f}, kPine{0.42f, 0.28f, 0.145f}, kDark{0.21f, 0.12f, 0.06f}, kStraw{0.62f, 0.47f, 0.19f}, kPaper{0.72f, 0.62f, 0.44f};

void ball(MeshBuilder& b, vec3 at, vec3 r, vec3 color, int detail = 2) {
    b.sphere(at, r, detail, [=](vec3 d) { return color * (0.86f + 0.16f * d.y); }, kStd);
}
// Slatted, open at the top: half width and depth, height
void crate(MeshBuilder& b, float w, float d, float h, vec3 wood) {
    const uint32_t index = b.indexCount();
    b.box({0, 0.015f, 0}, {w, 0.015f, d}, wood * 0.7f, kStd);
    constexpr int kSlats = 3;
    for (int i = 0; i < kSlats; ++i) {
        const float y = h * (static_cast<float>(i) + 0.55f) / kSlats, half = 0.38f * h / kSlats;
        for (const float s : {-1.0f, 1.0f}) {
            b.box({0, y, s * (d - 0.010f)}, {w, half, 0.010f}, jitterColor(b.rng(), wood, 0.14f), kStd);
            b.box({s * (w - 0.010f), y, 0}, {0.010f, half, d - 0.02f}, jitterColor(b.rng(), wood, 0.14f), kStd);
        }
    }
    for (const float x : {-1.0f, 1.0f})
        for (const float z : {-1.0f, 1.0f}) b.box({x * (w - 0.028f), 0.5f * h, z * (d - 0.028f)}, {0.018f, 0.5f * h, 0.018f}, wood * 0.8f, kStd);
    b.grainWood(index);
}
} // namespace

void meshRumKeg(MeshBuilder& b) { // on its side, in a cradle
    const uint32_t index = b.indexCount();
    std::vector<vec3> spine;
    for (const float x : {-0.29f, -0.18f, 0.0f, 0.18f, 0.29f}) spine.push_back({x, 0.235f, 0});
    b.tube({{-0.291f, 0.235f, 0}, {-0.285f, 0.235f, 0}}, {0.001f, 0.150f}, 12, [](int, int) { return kDark; }, kStd, false);
    b.tube(spine, {0.155f, 0.185f, 0.198f, 0.185f, 0.155f}, 14, [](int, int s) { return kDark * (s % 2 ? 1.45f : 1.75f); }, kStd);
    for (const float x : {-0.17f, 0.17f}) b.box({x, 0.035f, 0}, {0.03f, 0.035f, 0.18f}, kPine, kStd);
    b.grainWood(index);
    for (const float x : {-0.22f, -0.10f, 0.10f, 0.22f}) {
        const float r = std::abs(x) > 0.2f ? 0.181f : 0.198f;
        b.tube({{x - 0.012f, 0.235f, 0}, {x + 0.012f, 0.235f, 0}}, {r, r}, 16, [](int, int) { return kIron * 1.8f; }, kStd, false);
    }
    b.tube({{0, 0.42f, 0}, {0, 0.455f, 0}}, {0.030f, 0.026f}, 8, [](int, int) { return kPine; }, kStd); // the bung
    for (const float e : {-1.0f, 1.0f}) b.box({0.296f, 0.235f, 0}, {0.003f, 0.010f, 0.055f}, vec3(0.55f, 0.10f, 0.05f), kStd, {1, 0, 0}, {0, 1, e}); // XX
}

void meshFruitCrate(MeshBuilder& b) {
    crate(b, 0.33f, 0.235f, 0.25f, kPine);
    const std::array<vec3, 3> kColors{{{0.78f, 0.33f, 0.04f}, {0.70f, 0.46f, 0.06f}, {0.40f, 0.44f, 0.08f}}};
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 3; ++j) ball(b, {0.115f * static_cast<float>(i - 2) + b.rng().range(-0.01f, 0.01f), 0.215f + b.rng().range(0.0f, 0.03f), 0.13f * static_cast<float>(j - 1)}, vec3(0.063f), jitterColor(b.rng(), kColors[static_cast<size_t>((i * 2 + j) % 3)], 0.1f));
    for (int i = 0; i < 6; ++i) { // bananas on top
        std::vector<vec3> bend;
        for (int k = 0; k <= 5; ++k) { const float t = static_cast<float>(k) / 5.0f; bend.push_back({-0.10f + 0.036f * static_cast<float>(i), 0.285f + 0.05f * std::sin(kPi * t), -0.10f + 0.2f * t}); }
        b.tube(bend, {0.008f, 0.019f, 0.022f, 0.022f, 0.018f, 0.007f}, 7, [](int r, int) { return r == 5 ? vec3(0.16f, 0.10f, 0.03f) : vec3(0.76f, 0.54f, 0.07f); }, kStd);
    }
}

// From one's own fields (homestead/Crop.hpp)
void meshCarrotCrate(MeshBuilder& b) {
    crate(b, 0.33f, 0.235f, 0.22f, kPine);
    b.box({0, 0.10f, 0}, {0.31f, 0.08f, 0.215f}, {0.42f, 0.15f, 0.02f}, kStd);
    for (int i = 0; i < 16; ++i) { // side by side, their greens over the edge
        const float x = -0.27f + 0.077f * static_cast<float>(i % 8), y = 0.195f + 0.045f * static_cast<float>(i / 8) + b.rng().range(0.0f, 0.012f), lean = b.rng().range(-0.03f, 0.03f);
        const vec3 c = jitterColor(b.rng(), vec3(0.78f, 0.27f, 0.03f), 0.12f);
        b.tube({{x, y, 0.13f}, {x + 0.5f * lean, y + 0.01f, 0.0f}, {x + lean, y, -0.17f}}, {0.034f, 0.026f, 0.004f}, 7, [=](int r, int) { return c * (r % 2 ? 0.92f : 1.05f); }, kStd, true, true);
        for (int k = 0; k < 4; ++k) {
            const vec3 foot{x, y + 0.01f, 0.14f}, tip = foot + vec3(b.rng().range(-0.05f, 0.05f), b.rng().range(-0.05f, 0.04f), b.rng().range(0.10f, 0.17f));
            b.flatTri(foot - vec3(0.010f, 0, 0), foot + vec3(0.010f, 0, 0), tip, jitterColor(b.rng(), vec3(0.15f, 0.34f, 0.07f), 0.15f), MeshMaterial::Foliage);
        }
    }
}
void meshCabbageCrate(MeshBuilder& b) {
    crate(b, 0.33f, 0.235f, 0.22f, kPine);
    for (int i = 0; i < 6; ++i) {
        const vec3 at{0.195f * static_cast<float>(i % 3 - 1), 0.185f, 0.10f * (i < 3 ? 1.0f : -1.0f)}, c = jitterColor(b.rng(), vec3(0.34f, 0.52f, 0.21f), 0.1f);
        b.sphere(at, {0.098f, 0.092f, 0.098f}, 2, [=](vec3 d) { return c * (0.80f + 0.24f * d.y + 0.10f * std::sin(5.0f * std::atan2(d.z, d.x))); }, kStd, [](vec3 d) { return 1.0f + 0.06f * std::sin(5.0f * std::atan2(d.z, d.x) + 3.0f * d.y); }, true);
    }
}
void meshWheatSheaf(MeshBuilder& b) { // lying along X, bound in the middle
    for (int i = 0; i < 46; ++i) {
        const float a = 2.4f * static_cast<float>(i), r = 0.0155f * std::sqrt(static_cast<float>(i)) * 1.35f;
        const vec3 at{0.0f, 0.15f + r * std::sin(a), r * std::cos(a)}, out{0.0f, 0.55f * (at.y - 0.15f), 0.75f * at.z}, c = jitterColor(b.rng(), vec3(0.70f, 0.49f, 0.15f), 0.13f);
        const float far = b.rng().range(0.32f, 0.40f);
        b.tube({{-0.36f, std::max(at.y + 1.1f * out.y, 0.012f), at.z + 1.1f * out.z}, at, {far, std::max(at.y + 1.5f * out.y, 0.02f), at.z + 1.5f * out.z}}, {0.009f, 0.008f, 0.007f}, 4, [=](int, int s) { return c * (s % 2 ? 0.82f : 1.08f); }, kStd, false, true);
        const vec3 ear{far, std::max(at.y + 1.5f * out.y, 0.02f), at.z + 1.5f * out.z};
        b.tube({ear, ear + vec3(0.05f, 0.4f * out.y, 0.4f * out.z), ear + vec3(0.12f, 0.6f * out.y, 0.6f * out.z)}, {0.008f, 0.018f, 0.003f}, 5, [=](int, int s) { return c * (s % 2 ? 1.0f : 1.3f); }, kStd, true, true);
    }
    for (const float x : {-0.022f, 0.022f}) b.tube({{x - 0.018f, 0.15f, 0}, {x + 0.018f, 0.15f, 0}}, {0.152f, 0.152f}, 16, [](int, int s) { return kRope * (s % 2 ? 0.85f : 1.1f); }, kStd, false, true);
}
void meshSunflowerPail(MeshBuilder& b) {
    const vec3 tin{0.30f, 0.34f, 0.36f};
    b.tube({{0, 0.0f, 0}, {0, 0.02f, 0}, {0, 0.30f, 0}}, {0.13f, 0.135f, 0.175f}, 16, [=](int, int s) { return tin * (s % 2 ? 0.92f : 1.06f); }, kStd, false, true);
    b.tube({{0, 0.285f, 0}, {0, 0.31f, 0}}, {0.182f, 0.182f}, 16, [=](int, int) { return tin * 1.3f; }, kStd, true, true);
    for (int i = 0; i < 8; ++i) {
        const float a = 2.4f * static_cast<float>(i), r = 0.055f * std::sqrt(static_cast<float>(i)), h = 0.50f - 0.35f * r + 0.03f * static_cast<float>(i % 3);
        const vec3 head{1.5f * r * std::cos(a), h, 1.5f * r * std::sin(a)}, out = glm::normalize(vec3(2.2f * r * std::cos(a), 0.55f, 2.2f * r * std::sin(a))), x = anyPerpendicular(out), y = glm::cross(out, x);
        b.tube({{0.5f * r * std::cos(a), 0.25f, 0.5f * r * std::sin(a)}, head - 0.02f * out}, {0.011f, 0.010f}, 5, [](int, int) { return vec3(0.15f, 0.32f, 0.07f); }, kStd, false, true);
        for (int k = 0; k < 12; ++k) {
            const float t = 0.5236f * static_cast<float>(k);
            const auto on = [&](float angle, float reach) { return head + x * (reach * std::cos(angle)) + y * (reach * std::sin(angle)); };
            b.flatTri(on(t - 0.22f, 0.040f), on(t + 0.22f, 0.040f), on(t, 0.105f) + 0.012f * out, jitterColor(b.rng(), vec3(0.90f, 0.55f, 0.04f), 0.1f), MeshMaterial::Foliage);
        }
        b.tube({head - 0.012f * out, head + 0.014f * out}, {0.050f, 0.040f}, 9, [](int, int) { return vec3(0.17f, 0.085f, 0.03f); }, kStd, true, true);
    }
}
void meshTomatoCrate(MeshBuilder& b) {
    crate(b, 0.33f, 0.235f, 0.20f, kPine);
    b.box({0, 0.09f, 0}, {0.31f, 0.075f, 0.215f}, {0.36f, 0.03f, 0.02f}, kStd);
    for (int i = 0; i < 28; ++i) {
        const vec3 at{0.088f * static_cast<float>(i % 7 - 3) + b.rng().range(-0.01f, 0.01f), 0.185f + b.rng().range(0.0f, 0.03f), 0.105f * (static_cast<float>(i / 7) - 1.5f)};
        ball(b, at, {0.050f, 0.043f, 0.050f}, jitterColor(b.rng(), i % 6 == 4 ? vec3(0.74f, 0.25f, 0.03f) : vec3(0.68f, 0.045f, 0.022f), 0.08f));
        for (int k = 0; k < 4; ++k) {
            const float a = 1.57f * static_cast<float>(k) + static_cast<float>(i);
            b.flatTri(at + vec3(0, 0.045f, 0), at + vec3(0.026f * std::cos(a), 0.041f, 0.026f * std::sin(a)), at + vec3(0.010f * std::cos(a + 0.9f), 0.046f, 0.010f * std::sin(a + 0.9f)), {0.12f, 0.30f, 0.06f}, MeshMaterial::Foliage);
        }
    }
}
void meshPumpkinCrate(MeshBuilder& b) {
    crate(b, 0.33f, 0.235f, 0.20f, kPine);
    b.box({0, 0.05f, 0}, {0.31f, 0.04f, 0.215f}, kStraw, kStd);
    for (const auto& [x, z, r] : {std::tuple(-0.165f, 0.03f, 0.150f), {0.150f, -0.02f, 0.165f}, {0.0f, 0.12f, 0.085f}}) {
        const vec3 at{x, 0.09f + 0.78f * r, z};
        b.sphere(at, {r, 0.80f * r, r}, 3, [](vec3 d) { return vec3(0.76f, 0.27f, 0.025f) * (0.72f + 0.20f * d.y + 0.16f * std::abs(std::cos(4.5f * std::atan2(d.z, d.x)))); }, kStd,
                 [](vec3 d) { return (0.90f + 0.12f * std::abs(std::cos(4.5f * std::atan2(d.z, d.x)))) * (1.0f - 0.16f * std::pow(std::abs(d.y), 6.0f)); });
        b.tube({at + vec3(0, 0.60f * r, 0), at + vec3(0.012f, 0.95f * r, 0.01f), at + vec3(0.04f, 1.12f * r, 0.02f)}, {0.14f * r, 0.10f * r, 0.11f * r}, 6, [](int, int s) { return vec3(0.17f, 0.27f, 0.07f) * (s % 2 ? 0.7f : 1.0f); }, kStd, true, true);
    }
}

void meshSpiceBox(MeshBuilder& b) { // small, dark and well made
    const uint32_t index = b.indexCount();
    b.box({0, 0.125f, 0}, {0.25f, 0.115f, 0.175f}, vec3(0.25f, 0.075f, 0.045f), kStd);
    b.box({0, 0.262f, 0}, {0.258f, 0.020f, 0.183f}, vec3(0.20f, 0.058f, 0.035f), kStd);
    b.box({0, 0.290f, 0}, {0.205f, 0.010f, 0.135f}, vec3(0.25f, 0.075f, 0.045f), kStd);
    b.grainWood(index);
    for (const float x : {-1.0f, 1.0f})
        for (const float z : {-1.0f, 1.0f})
            for (const float y : {0.03f, 0.22f}) b.box({x * 0.238f, y, z * 0.163f}, {0.018f, 0.022f, 0.018f}, kBrass, kStd);
    b.box({0, 0.235f, 0.178f}, {0.028f, 0.038f, 0.008f}, kBrass, kStd);
    for (const float x : {-0.12f, 0.12f}) for (const float t : {0.0f, 1.0f}) b.box({x, 0.13f, 0.177f}, {0.038f, 0.038f, 0.003f}, kBrass * (0.65f + 0.2f * t), kStd, {1, 1, 0}, {-1, 1, 0});
}

void meshWoolBale(MeshBuilder& b) {
    b.box({0, 0.20f, 0}, {0.31f, 0.18f, 0.20f}, vec3(0.62f, 0.55f, 0.42f), kStd);
    for (int i = 0; i < 26; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 26.0f * 5.0f, y = 0.09f + 0.23f * b.rng().uniform();
        const vec3 at = i < 10 ? vec3(0.068f * static_cast<float>(i % 5 - 2) * 2.0f, 0.355f, i < 5 ? -0.09f : 0.09f) : vec3(0.29f * std::cos(a), y, 0.185f * std::sin(a));
        ball(b, at, vec3(0.095f, 0.075f, 0.075f) * b.rng().range(0.85f, 1.1f), jitterColor(b.rng(), {0.70f, 0.64f, 0.52f}, 0.08f), 1);
    }
    for (const float x : {-0.15f, 0.15f}) b.tube({{x, 0.0f, 0.255f}, {x, 0.41f, 0.225f}, {x, 0.43f, 0.0f}, {x, 0.41f, -0.225f}, {x, 0.0f, -0.255f}}, std::vector<float>(5, 0.014f), 6, [](int, int) { return kRope * 0.7f; }, kStd);
}

void meshCheeseBox(MeshBuilder& b) {
    crate(b, 0.30f, 0.215f, 0.17f, kDark * 1.6f);
    for (int i = 0; i < 4; ++i) {
        const float x = i < 2 ? -0.135f : 0.135f, y = 0.03f + 0.10f * static_cast<float>(i % 2);
        const vec3 c = i % 3 ? vec3(0.74f, 0.47f, 0.10f) : vec3(0.52f, 0.09f, 0.045f); // two in red wax
        b.tube({{x, y, 0}, {x, y + 0.012f, 0}, {x, y + 0.078f, 0}, {x, y + 0.092f, 0}, {x, y + 0.093f, 0}}, {0.115f, 0.128f, 0.128f, 0.112f, 0.001f}, 16, [=](int, int) { return c; }, kStd, false);
    }
    b.flatTri({0.0f, 0.265f, 0.05f}, {0.14f, 0.265f, 0.10f}, {0.11f, 0.265f, -0.05f}, {0.82f, 0.60f, 0.20f}, kStd); // a wedge to taste
    b.box({0.08f, 0.243f, 0.03f}, {0.05f, 0.022f, 0.035f}, {0.82f, 0.60f, 0.20f}, kStd, {1, 0, 0.4f});
}

void meshHoneyCrate(MeshBuilder& b) {
    crate(b, 0.275f, 0.19f, 0.18f, kPine * 0.9f);
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 3; ++j) {
            const vec3 p{0.125f * (static_cast<float>(i) - 1.5f), 0.03f, 0.115f * static_cast<float>(j - 1)};
            b.tube({p, p + vec3(0, 0.02f, 0), p + vec3(0, 0.17f, 0), p + vec3(0, 0.195f, 0)}, {0.040f, 0.050f, 0.050f, 0.036f}, 9, [](int r, int) { return r < 3 ? vec3(0.66f, 0.30f, 0.025f) : vec3(0.80f, 0.55f, 0.18f); }, kStd);
            b.cone(p + vec3(0, 0.192f, 0), p + vec3(0, 0.245f, 0), 0.056f, 8, (i + j) % 2 ? vec3(0.60f, 0.52f, 0.38f) : vec3(0.40f, 0.10f, 0.06f), kStd, true); // cloth lids
        }
}

void meshFishBarrel(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    b.tube({{0, 0, 0}, {0, 0.14f, 0}, {0, 0.26f, 0}, {0, 0.38f, 0}, {0, 0.50f, 0}}, {0.170f, 0.203f, 0.210f, 0.203f, 0.175f}, 14, [](int, int s) { return kPine * (s % 2 ? 0.62f : 0.75f); }, kStd, false);
    b.grainWood(index);
    for (const float y : {0.09f, 0.41f}) b.tube({{0, y - 0.014f, 0}, {0, y + 0.014f, 0}}, {0.202f, 0.202f}, 16, [](int, int) { return kIron * 1.8f; }, kStd, false);
    b.tube({{0, 0.45f, 0}, {0, 0.455f, 0}}, {0.168f, 0.168f}, 14, [](int, int) { return vec3(0.66f, 0.66f, 0.62f); }, kStd); // salt
    for (int i = 0; i < 6; ++i) { // heads and tails
        const float a = 2.0f * kPi * static_cast<float>(i) / 6.0f;
        const vec3 at{0.085f * std::cos(a), 0.47f, 0.085f * std::sin(a)}, c = jitterColor(b.rng(), {0.30f, 0.38f, 0.42f}, 0.12f), out{0.03f * std::cos(a), 0, 0.03f * std::sin(a)};
        if (i % 2) {
            b.sphere(at + vec3(0, 0.035f, 0), {0.030f, 0.075f, 0.030f}, 2, [=](vec3 d) { return d.x * out.x + d.z * out.z > 0.0f ? c * 1.7f : c; }, kStd);
            b.sphere(at + vec3(0, 0.07f, 0) + out * 0.8f, vec3(0.009f), 1, [](vec3) { return vec3(0.02f); }, kStd);
        } else {
            const vec3 side{-std::sin(a), 0, std::cos(a)};
            for (const float s : {-1.0f, 1.0f}) for (const float f : {-1.0f, 1.0f}) b.flatTri(at - side * (f * 0.02f), at + side * (f * 0.02f), at + side * (s * 0.06f) + vec3(0, 0.13f, 0), c * 1.2f, kStd);
        }
    }
}

void meshSailcloth(MeshBuilder& b) { // a bolt of canvas
    const vec3 cloth{0.60f, 0.54f, 0.42f};
    b.tube({{-0.36f, 0.155f, 0}, {-0.35f, 0.155f, 0}, {0.35f, 0.155f, 0}, {0.36f, 0.155f, 0}}, {0.001f, 0.150f, 0.150f, 0.140f}, 16, [=](int, int) { return cloth; }, kStd);
    for (const float x : {-1.0f, 1.0f})
        for (const float r : {0.115f, 0.075f}) b.tube({{x * 0.355f, 0.155f, 0}, {x * 0.364f, 0.155f, 0}}, {r, r}, 14, [=](int, int) { return cloth * (r > 0.1f ? 0.72f : 1.0f); }, kStd);
    b.box({0, 0.012f, 0.13f}, {0.35f, 0.008f, 0.10f}, cloth * 1.05f, kStd, {1, 0, 0}, {0, 1, -0.06f}); // the loose end
    for (const float x : {-0.17f, 0.17f}) b.tube({{x - 0.012f, 0.155f, 0}, {x + 0.012f, 0.155f, 0}}, {0.158f, 0.158f}, 16, [](int, int) { return vec3(0.16f, 0.20f, 0.30f); }, kStd, false);
}

void meshMailSack(MeshBuilder& b) {
    const vec3 sack{0.46f, 0.36f, 0.22f};
    b.sphere({0, 0.18f, 0}, {0.22f, 0.20f, 0.17f}, 3, [=](vec3 d) { return sack * (0.8f + 0.25f * d.y); }, kStd, [](vec3 d) { return 1.0f + 0.05f * std::sin(5.0f * d.x + 2.0f) * std::sin(4.0f * d.z) - (d.y < -0.85f ? 0.08f : 0.0f); });
    b.tube({{0, 0.33f, 0}, {0, 0.39f, 0}, {0.01f, 0.42f, 0}, {0.02f, 0.49f, 0}}, {0.11f, 0.055f, 0.045f, 0.095f}, 10, [=](int r, int s) { return sack * (r == 3 ? 1.15f : s % 2 ? 0.9f : 1.0f); }, kStd);
    b.tube({{0, 0.395f, 0}, {0.005f, 0.42f, 0}}, {0.058f, 0.056f}, 10, [](int, int) { return vec3(0.46f, 0.08f, 0.04f); }, kStd);
    b.box({0, 0.19f, 0.172f}, {0.075f, 0.052f, 0.006f}, kPaper, kStd, {1, 0.08f, 0}); // a letter stitched on
    b.box({0.0f, 0.19f, 0.180f}, {0.016f, 0.016f, 0.004f}, {0.50f, 0.06f, 0.035f}, kStd);
    for (int i = 0; i < 3; ++i) b.box({0.045f * static_cast<float>(i) - 0.03f, 0.495f + 0.012f * static_cast<float>(i % 2), 0.018f * static_cast<float>(i - 1)}, {0.045f, 0.034f, 0.003f}, kPaper * (0.9f + 0.1f * static_cast<float>(i)), kStd, {1, 0.35f - 0.35f * static_cast<float>(i), 0.15f});
}

void meshHenCrate(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    b.box({0, 0.02f, 0}, {0.29f, 0.02f, 0.205f}, kPine * 0.7f, kStd);
    for (const float s : {-1.0f, 1.0f}) {
        for (const float y : {0.055f, 0.385f}) {
            b.box({0, y, s * 0.195f}, {0.29f, 0.020f, 0.012f}, kPine, kStd);
            b.box({s * 0.28f, y, 0}, {0.012f, 0.020f, 0.19f}, kPine, kStd);
        }
        for (int i = 0; i < 6; ++i) b.tube({{0.105f * (static_cast<float>(i) - 2.5f), 0.04f, s * 0.193f}, {0.105f * (static_cast<float>(i) - 2.5f), 0.40f, s * 0.193f}}, {0.009f, 0.009f}, 6, [](int, int) { return kPine * 1.15f; }, kStd);
        for (int i = 0; i < 3; ++i) b.tube({{s * 0.28f, 0.04f, 0.095f * static_cast<float>(i - 1)}, {s * 0.28f, 0.40f, 0.095f * static_cast<float>(i - 1)}}, {0.009f, 0.009f}, 6, [](int, int) { return kPine * 1.15f; }, kStd);
    }
    for (int i = 0; i < 5; ++i) b.box({0.125f * static_cast<float>(i - 2), 0.412f, 0}, {0.038f, 0.010f, 0.205f}, jitterColor(b.rng(), kPine, 0.12f), kStd);
    b.grainWood(index);
    b.box({0, 0.055f, 0}, {0.26f, 0.018f, 0.17f}, kStraw, kStd);
    // The passenger, looking out to the front
    const vec3 hen{0.50f, 0.20f, 0.07f}, pale{0.72f, 0.48f, 0.24f};
    b.sphere({-0.02f, 0.165f, 0.0f}, {0.135f, 0.100f, 0.105f}, 3, [=](vec3 d) { return glm::mix(hen, pale, glm::smoothstep(0.0f, 0.8f, -d.y)); }, kStd);
    b.tube({{-0.12f, 0.18f, 0}, {-0.17f, 0.25f, 0}, {-0.18f, 0.30f, 0}}, {0.065f, 0.045f, 0.010f}, 8, [=](int, int) { return hen * 0.6f; }, kStd);
    b.tube({{0.07f, 0.19f, 0.02f}, {0.105f, 0.26f, 0.05f}, {0.115f, 0.30f, 0.065f}}, {0.065f, 0.045f, 0.040f}, 9, [=](int, int) { return hen * 1.15f; }, kStd);
    ball(b, {0.115f, 0.305f, 0.068f}, vec3(0.046f), hen * 1.25f);
    b.cone({0.135f, 0.298f, 0.105f}, {0.150f, 0.290f, 0.145f}, 0.014f, 6, {0.75f, 0.45f, 0.08f}, kStd);
    for (int i = 0; i < 3; ++i) ball(b, {0.108f + 0.008f * static_cast<float>(i), 0.352f - 0.004f * static_cast<float>(i * i), 0.050f + 0.018f * static_cast<float>(i)}, vec3(0.012f, 0.020f, 0.014f), {0.60f, 0.05f, 0.03f}, 1);
    ball(b, {0.138f, 0.270f, 0.105f}, vec3(0.010f, 0.018f, 0.010f), {0.60f, 0.05f, 0.03f}, 1);
    for (const float s : {-1.0f, 1.0f}) ball(b, vec3(0.128f, 0.318f, 0.090f) + s * vec3(0.034f, 0, -0.016f), vec3(0.008f), vec3(0.01f), 1);
}

void meshGlassCrate(MeshBuilder& b) {
    crate(b, 0.29f, 0.205f, 0.27f, kPine * 1.1f);
    b.box({0, 0.12f, 0}, {0.27f, 0.10f, 0.185f}, kStraw * 0.75f, kStd);
    for (int i = 0; i < 30; ++i) { // straw
        const vec3 p{b.rng().range(-0.24f, 0.24f), 0.215f, b.rng().range(-0.15f, 0.15f)};
        const float a = b.rng().range(0.0f, 2.0f * kPi);
        b.box(p, {0.055f, 0.004f, 0.006f}, jitterColor(b.rng(), kStraw, 0.2f), kStd, {std::cos(a), b.rng().range(0.0f, 0.5f), std::sin(a)});
    }
    const std::array<vec3, 3> kGlass{{{0.10f, 0.34f, 0.30f}, {0.16f, 0.30f, 0.46f}, {0.42f, 0.16f, 0.22f}}};
    for (int i = 0; i < 5; ++i) {
        const vec3 p{0.105f * static_cast<float>(i - 2), 0.20f, i % 2 ? 0.055f : -0.05f}, c = kGlass[static_cast<size_t>(i % 3)];
        b.tube({p, p + vec3(0, 0.05f, 0), p + vec3(0, 0.08f, 0), p + vec3(0, 0.125f, 0), p + vec3(0, 0.135f, 0)}, {0.040f, 0.040f, 0.015f, 0.013f, 0.019f}, 9, [=](int r, int s) { return c * (r == 4 || s == 2 ? 2.0f : 1.0f); }, kStd);
    }
    // "This side up", in red
    for (const float s : {-1.0f, 1.0f}) {
        b.box({s * 0.045f, 0.13f, 0.207f}, {0.010f, 0.050f, 0.003f}, {0.55f, 0.06f, 0.03f}, kStd);
        for (const float e : {-1.0f, 1.0f}) b.box({s * 0.045f + e * 0.017f, 0.170f, 0.207f}, {0.026f, 0.008f, 0.003f}, {0.55f, 0.06f, 0.03f}, kStd, {1, -e, 0});
    }
}

void meshWeddingCake(MeshBuilder& b) { // three tiers on a board, with two little people on top
    const vec3 icing{1.00f, 0.95f, 0.85f}, pink{0.74f, 0.26f, 0.28f}, leaf{0.20f, 0.36f, 0.14f};
    b.box({0, 0.012f, 0}, {0.28f, 0.012f, 0.205f}, kPine, kStd);
    b.tube({{0, 0.024f, 0}, {0, 0.030f, 0}, {0, 0.040f, 0}}, {0.200f, 0.200f, 0.001f}, 20, [&](int, int) { return kBrass * 1.2f; }, kStd, false);
    float y = 0.036f;
    for (const glm::vec2 tier : {glm::vec2(0.178f, 0.135f), glm::vec2(0.128f, 0.115f), glm::vec2(0.080f, 0.095f)}) { // radius and height
        const float r = tier.x, top = y + tier.y;
        b.tube({{0, y, 0}, {0, top - 0.010f, 0}, {0, top, 0}, {0, top + 0.001f, 0}}, {r, r, r - 0.012f, 0.001f}, 24, [=](int, int) { return icing; }, kStd, false);
        const int swags = static_cast<int>(r * 90.0f);
        for (int i = 0; i < swags; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(swags);
            const vec3 out{std::cos(a), 0, std::sin(a)};
            ball(b, vec3(0, y + 0.010f, 0) + r * out, vec3(0.014f), icing * 1.08f, 1); // piped round the foot
            ball(b, vec3(0, top - 0.018f, 0) + r * out, vec3(0.011f), i % 2 ? pink : icing * 1.08f, 1);
            if (i % 4 == 0) {
                ball(b, vec3(0, top + 0.010f, 0) + (r - 0.022f) * out, vec3(0.016f, 0.012f, 0.016f), pink, 1);
                ball(b, vec3(0, top + 0.004f, 0) + (r - 0.006f) * out, vec3(0.010f, 0.005f, 0.010f), leaf, 1);
            }
        }
        y = top;
    }
    for (const float s : {-1.0f, 1.0f}) {
        const vec3 at{0.024f * s, y, 0}, clothes = s < 0.0f ? icing * 1.1f : vec3(0.06f, 0.09f, 0.17f);
        b.tube({at, at + vec3(0, 0.030f, 0), at + vec3(0, 0.062f, 0), at + vec3(0, 0.064f, 0)}, {s < 0.0f ? 0.026f : 0.015f, 0.014f, 0.013f, 0.001f}, 10, [=](int, int) { return clothes; }, kStd, false);
        ball(b, at + vec3(0, 0.078f, 0), vec3(0.015f), {0.62f, 0.40f, 0.27f}, 1);
        ball(b, at + vec3(0, 0.086f, -0.003f), vec3(0.016f, 0.011f, 0.016f), kDark * 1.4f, 1);
    }
}
void meshStrongbox(MeshBuilder& b) { // the village's savings: iron all over, and two locks
    const float w = 0.29f, h = 0.32f, d = 0.20f;
    const uint32_t index = b.indexCount();
    b.box({0, 0.5f * h, 0}, {w - 0.008f, 0.5f * h - 0.004f, d - 0.008f}, kDark * 1.5f, kStd);
    b.grainWood(index);
    for (const float x : {-0.94f, -0.33f, 0.33f, 0.94f}) { // bands right round it
        for (const float s : {-1.0f, 1.0f}) b.box({x * w, 0.5f * h, s * d}, {0.021f, 0.5f * h, 0.006f}, kIron, kStd);
        b.box({x * w, h, 0}, {0.021f, 0.006f, d + 0.006f}, kIron, kStd);
        for (const float y : {0.05f, 0.16f, 0.27f}) ball(b, {x * w, y, d + 0.007f}, vec3(0.009f), kIron * 2.2f, 1);
    }
    for (const float s : {-1.0f, 1.0f}) {
        b.box({s * w, 0.5f * h, 0}, {0.006f, 0.5f * h, 0.03f}, kIron, kStd);
        b.tube({{s * (w + 0.004f), 0.20f, -0.055f}, {s * (w + 0.035f), 0.17f, -0.045f}, {s * (w + 0.035f), 0.17f, 0.045f}, {s * (w + 0.004f), 0.20f, 0.055f}}, {0.008f, 0.008f, 0.008f, 0.008f}, 6, [](int, int) { return kIron * 1.6f; }, kStd);
        b.box({s * 0.6f * 0.33f * w * 2.4f, 0.235f, d + 0.012f}, {0.030f, 0.036f, 0.012f}, kBrass, kStd); // a lock on either side: two people have to be there
        b.box({s * 0.6f * 0.33f * w * 2.4f, 0.230f, d + 0.025f}, {0.005f, 0.012f, 0.002f}, kDark * 0.4f, kStd);
    }
    b.box({0, 0.245f, d + 0.004f}, {w, 0.006f, 0.004f}, kDark * 0.5f, kStd); // where the lid closes
}

// The merchant's: papers under a little roof, facing +Z, and a pair of crates beside it.
void meshNoticeBoard(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    for (const float x : {-0.72f, 0.72f}) b.box({x, 0.80f, 0}, {0.055f, 1.20f, 0.055f}, kDark * 1.5f, kStd);
    for (int i = 0; i < 5; ++i) b.box({0, 0.86f + 0.19f * static_cast<float>(i), 0}, {0.68f, 0.090f, 0.022f}, jitterColor(b.rng(), kPine * 0.8f, 0.12f), kStd);
    for (const float s : {-1.0f, 1.0f})
        for (int i = 0; i < 9; ++i) b.box({0.20f * static_cast<float>(i - 4), 2.06f, s * 0.15f}, {0.094f, 0.018f, 0.20f}, jitterColor(b.rng(), kDark * 1.8f, 0.14f), kStd, {1, 0, 0}, {0, 1, s * 0.55f});
    b.box({0.98f, 0.26f, 0.10f}, {0.30f, 0.26f, 0.26f}, kPine * 0.85f, kStd, {1, 0, 0.2f});
    b.box({1.02f, 0.70f, 0.06f}, {0.21f, 0.17f, 0.20f}, kPine * 0.7f, kStd, {1, 0, -0.3f});
    b.grainWood(index);
    int n = 0;
    for (const vec3 p : {vec3(-0.45f, 1.52f, 0), vec3(-0.10f, 1.45f, 0), vec3(0.30f, 1.55f, 0), vec3(-0.35f, 1.10f, 0), vec3(0.08f, 1.02f, 0), vec3(0.46f, 1.12f, 0)}) {
        const float tilt = b.rng().range(-0.12f, 0.12f), w = b.rng().range(0.10f, 0.15f), h = b.rng().range(0.14f, 0.18f);
        const vec3 at = p + vec3(0, 0, 0.030f), across = glm::normalize(vec3(1, tilt, 0)), up{-across.y, across.x, 0};
        b.box(at, {w, h, 0.004f}, jitterColor(b.rng(), kPaper, 0.10f), kStd, across, up);
        for (int k = 0; k < 4; ++k) b.box(at + up * (0.55f * h - 0.055f * static_cast<float>(k)) + vec3(0, 0, 0.005f) - across * (k == 3 ? 0.25f * w : 0.0f), {k == 3 ? 0.45f * w : 0.72f * w, 0.008f, 0.001f}, vec3(0.16f, 0.10f, 0.05f), kStd, across, up);
        if (n++ % 2 == 0) b.sphere(at + up * (-0.62f * h) + across * (0.5f * w) + vec3(0, 0, 0.006f), {0.024f, 0.024f, 0.008f}, 1, [](vec3) { return vec3(0.52f, 0.05f, 0.03f); }, kStd);
        b.sphere(at + up * (0.85f * h) + vec3(0, 0, 0.008f), vec3(0.010f), 1, [](vec3) { return kIron * 2.5f; }, kStd);
    }
}

namespace {

// Somebody's face in ink on a sheet of paper, with what they ask for below it. Facing +Z.
void portrait(MeshBuilder& b, vec3 at, float w, float h, vec3 coat) {
    const float tilt = b.rng().range(-0.07f, 0.07f);
    const vec3 across = glm::normalize(vec3(1, tilt, 0)), up{-across.y, across.x, 0}, ink{0.16f, 0.10f, 0.05f};
    const auto on = [&](float x, float y, float z) { return at + across * x * w + up * y * h + vec3(0, 0, z); };
    b.box(at, {w, h, 0.004f}, jitterColor(b.rng(), kPaper, 0.08f), kStd, across, up);
    b.box(on(0, 0.02f, 0.005f), {0.42f * w, 0.20f * h, 0.002f}, coat, kStd, across, up); // shoulders
    b.sphere(on(0, 0.40f, 0.004f), {0.27f * w, 0.23f * h, 0.006f}, 1, [](vec3) { return vec3(0.62f, 0.40f, 0.26f); }, kStd);
    b.box(on(0, 0.62f, 0.009f), {0.40f * w, 0.035f * h, 0.002f}, ink, kStd, across, up); // a hat
    b.box(on(0, 0.72f, 0.009f), {0.22f * w, 0.09f * h, 0.002f}, ink, kStd, across, up);
    for (int k = 0; k < 3; ++k) b.box(on(k == 2 ? -0.2f : 0.0f, -0.38f - 0.17f * static_cast<float>(k), 0.005f), {(k == 2 ? 0.45f : 0.68f) * w, 0.030f * h, 0.001f}, ink, kStd, across, up);
    b.sphere(on(0, 0.90f, 0.008f), vec3(0.012f), 1, [](vec3) { return kIron * 2.5f; }, kStd);
}

} // namespace

// Who is looking for a ship: four faces under a roof, with an anchor on top. Facing +Z.
void meshJobBoard(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    for (const float x : {-0.88f, 0.88f}) b.box({x, 0.85f, 0}, {0.065f, 1.25f, 0.065f}, kDark * 1.5f, kStd);
    for (int i = 0; i < 6; ++i) b.box({0, 0.80f + 0.19f * static_cast<float>(i), 0}, {0.84f, 0.090f, 0.024f}, jitterColor(b.rng(), kPine * 0.72f, 0.12f), kStd);
    b.box({0, 1.92f, 0.035f}, {0.62f, 0.085f, 0.022f}, {0.05f, 0.17f, 0.22f}, kStd); // the painted sign
    for (const float s : {-1.0f, 1.0f})
        for (int i = 0; i < 11; ++i) b.box({0.20f * static_cast<float>(i - 5), 2.18f, s * 0.17f}, {0.094f, 0.018f, 0.22f}, jitterColor(b.rng(), vec3(0.34f, 0.09f, 0.05f), 0.16f), kStd, {1, 0, 0}, {0, 1, s * 0.55f});
    b.grainWood(index);
    for (int i = 0; i < 7; ++i) b.box({0.15f * static_cast<float>(i - 3), 1.92f, 0.058f}, {i % 2 ? 0.045f : 0.030f, 0.040f, 0.003f}, kBrass * 1.2f, kStd); // letters, from afar
    // An anchor on the ridge
    b.tube({{0, 2.26f, 0}, {0, 2.74f, 0}}, {0.022f, 0.022f}, 6, [](int, int) { return kIron * 1.5f; }, kStd);
    b.box({0, 2.66f, 0}, {0.12f, 0.018f, 0.018f}, kIron * 1.5f, kStd);
    b.tube({{-0.19f, 2.46f, 0}, {-0.13f, 2.35f, 0}, {0, 2.30f, 0}, {0.13f, 2.35f, 0}, {0.19f, 2.46f, 0}}, {0.008f, 0.024f, 0.028f, 0.024f, 0.008f}, 6, [](int, int) { return kIron * 1.5f; }, kStd);
    const vec3 coats[]{{0.10f, 0.22f, 0.34f}, {0.45f, 0.10f, 0.07f}, {0.14f, 0.28f, 0.12f}, {0.48f, 0.32f, 0.08f}};
    for (int i = 0; i < 4; ++i) portrait(b, {0.41f * (static_cast<float>(i) - 1.5f), 1.30f + (i % 2 ? 0.05f : -0.04f), 0.032f}, 0.165f, 0.27f, coats[i]);
}

// What the ship has in her stores: a long list on paper, a slate with tallies, and a quill. Facing +Z.
void meshManifestBoard(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    for (const float x : {-0.56f, 0.56f}) b.box({x, 0.92f, 0}, {0.045f, 0.92f, 0.045f}, kDark * 1.6f, kStd);
    for (const float x : {-0.56f, 0.56f}) b.box({x, 0.04f, 0}, {0.055f, 0.04f, 0.17f}, kDark * 1.4f, kStd);
    for (int i = 0; i < 5; ++i) b.box({0, 0.88f + 0.18f * static_cast<float>(i), 0}, {0.52f, 0.086f, 0.020f}, jitterColor(b.rng(), kPine * 0.70f, 0.10f), kStd);
    b.box({0, 1.80f, 0.01f}, {0.64f, 0.055f, 0.040f}, kDark * 1.8f, kStd);
    b.box({0, 0.75f, 0.05f}, {0.60f, 0.025f, 0.085f}, kDark * 1.8f, kStd); // a ledge, for the ink
    b.grainWood(index);
    const vec3 paper{0.74f, 0.65f, 0.46f}, ink{0.10f, 0.06f, 0.04f};
    b.box({-0.20f, 1.28f, 0.026f}, {0.27f, 0.42f, 0.005f}, paper, kStd);
    b.box({-0.20f, 1.62f, 0.033f}, {0.15f, 0.018f, 0.002f}, {0.36f, 0.08f, 0.05f}, kStd);
    for (int i = 0; i < 9; ++i) { // what, and how many
        const float y = 1.55f - 0.072f * static_cast<float>(i);
        b.box({-0.31f + 0.02f * static_cast<float>(i % 3), y, 0.033f}, {0.10f + 0.02f * static_cast<float>(i % 3), 0.008f, 0.002f}, ink, kStd);
        b.box({0.00f, y, 0.033f}, {0.025f, 0.010f, 0.002f}, ink, kStd);
    }
    b.box({0.31f, 1.34f, 0.028f}, {0.165f, 0.27f, 0.008f}, kDark * 2.2f, kStd);
    b.box({0.31f, 1.34f, 0.036f}, {0.145f, 0.25f, 0.004f}, {0.045f, 0.055f, 0.060f}, kStd); // the slate
    for (int row = 0; row < 3; ++row) { // five at a time
        const float y = 1.49f - 0.15f * static_cast<float>(row);
        for (int i = 0; i < 4; ++i) b.box({0.22f + 0.042f * static_cast<float>(i), y, 0.042f}, {0.005f, 0.045f, 0.002f}, vec3(0.75f), kStd);
        if (row < 2) b.box({0.283f, y, 0.043f}, {0.005f, 0.095f, 0.002f}, vec3(0.75f), kStd, {1, 0, 0}, glm::normalize(vec3(1.0f, 0.45f, 0.0f)));
    }
    b.sphere({-0.20f, 1.715f, 0.030f}, vec3(0.016f), 1, [](vec3) { return vec3(0.50f, 0.08f, 0.05f); }, kStd);
    b.tube({{0.34f, 0.775f, 0.085f}, {0.34f, 0.82f, 0.085f}, {0.34f, 0.835f, 0.085f}}, {0.036f, 0.032f, 0.016f}, 10, [](int, int) { return vec3(0.05f, 0.10f, 0.16f); }, kStd, true, true);
    b.tube({{0.34f, 0.82f, 0.085f}, {0.38f, 0.93f, 0.070f}, {0.44f, 1.04f, 0.055f}}, {0.004f, 0.016f, 0.003f}, 6, [](int, int) { return vec3(0.80f, 0.77f, 0.70f); }, kStd, true, true);
}

// Everybody's name on a wooden tag, hung under the task they have. Facing +Z.
void meshCrewBoard(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    for (const float x : {-0.56f, 0.56f}) b.box({x, 0.92f, 0}, {0.045f, 0.92f, 0.045f}, kDark * 1.6f, kStd);
    for (const float x : {-0.56f, 0.56f}) b.box({x, 0.04f, 0}, {0.055f, 0.04f, 0.17f}, kDark * 1.4f, kStd);
    for (int i = 0; i < 5; ++i) b.box({0, 0.88f + 0.18f * static_cast<float>(i), 0}, {0.52f, 0.086f, 0.020f}, jitterColor(b.rng(), kPine * 0.85f, 0.10f), kStd);
    b.box({0, 1.80f, 0.01f}, {0.64f, 0.055f, 0.040f}, kDark * 1.8f, kStd);
    b.box({0, 0.75f, 0.01f}, {0.60f, 0.030f, 0.035f}, kDark * 1.8f, kStd);
    b.grainWood(index);
    const vec3 heads[]{{0.09f, 0.24f, 0.36f}, {0.62f, 0.56f, 0.44f}, {0.48f, 0.13f, 0.06f}, {0.50f, 0.34f, 0.07f}, {0.13f, 0.30f, 0.14f}};
    const int tags[]{2, 3, 1, 2, 2};
    for (int i = 0; i < 5; ++i) {
        const float x = 0.200f * static_cast<float>(i - 2);
        b.box({x, 1.63f, 0.024f}, {0.082f, 0.052f, 0.007f}, heads[i], kStd);
        b.sphere({x, 1.63f, 0.030f}, {0.026f, 0.026f, 0.006f}, 1, [](vec3) { return kBrass * 1.3f; }, kStd);
        for (int k = 0; k < 4; ++k) {
            const float y = 1.49f - 0.165f * static_cast<float>(k);
            b.sphere({x, y, 0.030f}, vec3(0.011f), 1, [](vec3) { return kIron * 2.2f; }, kStd); // a nail to hang it on
            if (k >= tags[i]) continue;
            const float tilt = b.rng().range(-0.10f, 0.10f);
            const vec3 across = glm::normalize(vec3(1, tilt, 0)), up{-across.y, across.x, 0}, at{x, y - 0.065f, 0.032f};
            b.box(at, {0.072f, 0.038f, 0.007f}, jitterColor(b.rng(), vec3(0.58f, 0.42f, 0.22f), 0.10f), kStd, across, up);
            b.box(at + vec3(0, 0, 0.008f), {0.048f, 0.006f, 0.001f}, vec3(0.13f, 0.07f, 0.03f), kStd, across, up);
        }
    }
}

// A concertina is two of these with folds between them, as many as show (ItemView). Along X: the bellows are at -X.
void meshConcertinaEnd(MeshBuilder& b) {
    const vec3 wood{0.20f, 0.045f, 0.022f}, strap{0.16f, 0.075f, 0.030f};
    b.tube({{-0.022f, 0, 0}, {-0.018f, 0, 0}, {0.016f, 0, 0}, {0.020f, 0, 0}}, {0.082f, 0.086f, 0.086f, 0.080f}, 6, [&](int ring, int) { return ring == 1 ? kBrass : wood; }, kStd, true, true);
    b.tube({{0.018f, 0, 0}, {0.022f, 0, 0}}, {0.066f, 0.062f}, 6, [](int, int) { return kBrass * 1.2f; }, kStd, true, true);
    for (int row = 0; row < 2; ++row)
        for (int i = 0; i < 4; ++i) b.sphere({0.025f, 0.030f - 0.020f * static_cast<float>(i), 0.012f + 0.020f * static_cast<float>(row)}, vec3(0.006f), 1, [](vec3) { return vec3(0.75f, 0.70f, 0.58f); }, kStd); // buttons
    b.tube({{0.018f, 0.055f, -0.035f}, {0.045f, 0.035f, -0.035f}, {0.052f, 0, -0.035f}, {0.045f, -0.035f, -0.035f}, {0.018f, -0.055f, -0.035f}}, {0.009f, 0.009f, 0.009f, 0.009f, 0.009f}, 6, [&](int, int) { return strap; }, kStd);
}
void meshConcertinaFold(MeshBuilder& b) {
    b.tube({{-0.018f, 0, 0}, {0, 0, 0}, {0.018f, 0, 0}}, {0.062f, 0.080f, 0.062f}, 6, [](int ring, int) { return ring == 1 ? vec3(0.62f, 0.44f, 0.16f) : vec3(0.09f, 0.16f, 0.13f); }, kStd);
}

// What is made on one's own island (homestead/Recipe.hpp)
void meshFlourSack(MeshBuilder& b) {
    const vec3 linen{0.66f, 0.57f, 0.42f};
    b.tube({{0, 0.0f, 0}, {0, 0.05f, 0}, {0.01f, 0.20f, 0}, {0, 0.36f, 0}, {0, 0.44f, 0.01f}, {0, 0.47f, 0.01f}, {0.01f, 0.53f, 0.015f}}, {0.15f, 0.205f, 0.222f, 0.185f, 0.085f, 0.055f, 0.105f}, 14, [=](int r, int s) { return linen * (r == 5 ? 0.7f : s % 3 ? 1.0f : 0.90f); }, kStd, true, true);
    b.tube({{0, 0.455f, 0.01f}, {0, 0.485f, 0.01f}}, {0.066f, 0.066f}, 12, [](int, int s) { return kRope * (s % 2 ? 0.8f : 1.1f); }, kStd, true, true);
    b.box({0, 0.20f, 0.222f}, {0.085f, 0.075f, 0.006f}, linen * 1.12f, kStd); // an ear of wheat on a patch
    const vec3 gold{0.66f, 0.42f, 0.08f};
    b.box({0, 0.19f, 0.230f}, {0.005f, 0.055f, 0.003f}, gold, kStd);
    for (int i = 0; i < 4; ++i)
        for (const float s : {-1.0f, 1.0f}) b.box({0.018f * s, 0.19f + 0.018f * static_cast<float>(i), 0.230f}, {0.015f, 0.007f, 0.003f}, gold, kStd, glm::normalize(vec3(1.0f, 0.8f * s, 0)), glm::normalize(vec3(-0.8f * s, 1.0f, 0)));
}
void meshBreadBasket(MeshBuilder& b) {
    const vec3 wicker{0.46f, 0.29f, 0.12f}, crust{0.60f, 0.31f, 0.09f};
    b.tube({{0, 0.0f, 0}, {0, 0.02f, 0}, {0, 0.10f, 0}, {0, 0.19f, 0}}, {0.21f, 0.225f, 0.265f, 0.285f}, 20, [=](int r, int s) { return wicker * ((r + s) % 2 ? 0.80f : 1.12f); }, kStd, false, true);
    b.tube({{0, 0.18f, 0}, {0, 0.215f, 0}}, {0.297f, 0.297f}, 20, [=](int, int s) { return wicker * (s % 2 ? 0.9f : 1.25f); }, kStd, true, true);
    b.sphere({0, 0.17f, 0}, {0.265f, 0.05f, 0.265f}, 2, [](vec3) { return vec3(0.62f, 0.60f, 0.52f); }, kStd); // a cloth
    for (int i = 0; i < 5; ++i) { // round loaves, cut across the top
        const float a = 1.2566f * static_cast<float>(i) + 0.3f;
        const vec3 at{0.155f * std::cos(a), 0.225f, 0.155f * std::sin(a)}, c = jitterColor(b.rng(), crust, 0.14f);
        ball(b, at, {0.088f, 0.060f, 0.088f}, c);
        for (const float s : {-0.028f, 0.0f, 0.028f}) b.box(at + vec3(s, 0.0575f - 6.0f * s * s, 0), {0.006f, 0.005f, 0.045f}, vec3(0.80f, 0.62f, 0.34f), kStd);
    }
    for (int i = 0; i < 3; ++i) { // long ones standing in the middle
        const float a = 2.09f * static_cast<float>(i);
        const vec3 foot{0.045f * std::cos(a), 0.18f, 0.045f * std::sin(a)}, way = glm::normalize(vec3(0.35f * std::cos(a), 1.0f, 0.35f * std::sin(a)));
        b.tube({foot, foot + 0.05f * way, foot + 0.17f * way, foot + 0.29f * way, foot + 0.32f * way}, {0.030f, 0.043f, 0.045f, 0.036f, 0.010f}, 9, [=](int r, int) { return crust * (r % 2 ? 1.18f : 0.94f); }, kStd, true, true);
    }
}
void meshPieTray(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    b.box({0, 0.018f, 0}, {0.36f, 0.014f, 0.245f}, kPine * 1.05f, kStd);
    for (const float s : {-1.0f, 1.0f}) b.box({0, 0.045f, s * 0.24f}, {0.36f, 0.030f, 0.011f}, kPine * 0.8f, kStd), b.box({s * 0.352f, 0.055f, 0}, {0.011f, 0.040f, 0.24f}, kPine * 0.8f, kStd);
    b.grainWood(index);
    const vec3 crust{0.66f, 0.39f, 0.13f};
    int n = 0;
    for (const vec3 at : {vec3(-0.17f, 0.032f, -0.04f), vec3(0.17f, 0.032f, 0.04f), vec3(0.0f, 0.135f, 0.0f)}) {
        const vec3 filling = n++ == 1 ? vec3(0.34f, 0.03f, 0.05f) : vec3(0.72f, 0.29f, 0.03f);
        b.tube({at, at + vec3(0, 0.055f, 0)}, {0.120f, 0.155f}, 18, [](int, int s) { return vec3(0.33f, 0.35f, 0.37f) * (s % 2 ? 0.92f : 1.08f); }, kStd, false, true);
        b.sphere(at + vec3(0, 0.055f, 0), {0.145f, 0.022f, 0.145f}, 2, [=](vec3) { return filling; }, kStd);
        for (int i = 0; i < 18; ++i) { // the crimped edge
            const float a = 0.349f * static_cast<float>(i);
            ball(b, at + vec3(0.147f * std::cos(a), 0.064f, 0.147f * std::sin(a)), {0.026f, 0.017f, 0.026f}, crust * (i % 2 ? 1.05f : 0.9f), 1);
        }
        for (int k = -2; k <= 2; ++k) { // and the lattice
            const float x = 0.052f * static_cast<float>(k), half = std::sqrt(0.145f * 0.145f - x * x), y = 0.079f - 0.5f * x * x;
            b.box(at + vec3(x, y, 0), {0.012f, 0.004f, half}, crust, kStd), b.box(at + vec3(0, y + 0.005f, x), {half, 0.004f, 0.012f}, crust * 1.12f, kStd);
        }
    }
}
void meshStewPot(MeshBuilder& b, bool fiery) {
    const vec3 pot = fiery ? vec3(0.42f, 0.055f, 0.035f) : vec3(0.065f, 0.070f, 0.080f), stew = fiery ? vec3(0.66f, 0.12f, 0.02f) : vec3(0.42f, 0.22f, 0.06f);
    for (int i = 0; i < 3; ++i) {
        const float a = 2.094f * static_cast<float>(i) + 0.5f;
        b.box({0.15f * std::cos(a), 0.025f, 0.15f * std::sin(a)}, {0.022f, 0.025f, 0.022f}, kIron, kStd);
    }
    b.tube({{0, 0.035f, 0}, {0, 0.06f, 0}, {0, 0.16f, 0}, {0, 0.27f, 0}, {0, 0.31f, 0}}, {0.13f, 0.20f, 0.248f, 0.228f, 0.215f}, 20, [=](int r, int) { return pot * (r > 2 ? 1.35f : 1.0f); }, kStd, false, true);
    b.tube({{0, 0.298f, 0}, {0, 0.325f, 0}}, {0.232f, 0.232f}, 20, [=](int, int) { return pot * 1.6f; }, kStd, true, true);
    b.sphere({0, 0.322f, 0}, {0.208f, 0.014f, 0.208f}, 2, [=](vec3) { return stew; }, kStd);
    for (int i = 0; i < 13; ++i) { // what swims in it
        const float a = 2.4f * static_cast<float>(i), r = 0.050f * std::sqrt(static_cast<float>(i));
        const std::array<vec3, 3> bits{{{0.78f, 0.27f, 0.03f}, {0.20f, 0.38f, 0.08f}, fiery ? vec3(0.80f, 0.04f, 0.02f) : vec3(0.70f, 0.56f, 0.26f)}};
        ball(b, {r * std::cos(a), 0.334f, r * std::sin(a)}, vec3(0.024f, 0.014f, 0.020f), bits[static_cast<size_t>(i % 3)], 1);
    }
    for (const float s : {-1.0f, 1.0f}) b.tube({{s * 0.225f, 0.27f, -0.06f}, {s * 0.29f, 0.285f, -0.05f}, {s * 0.29f, 0.285f, 0.05f}, {s * 0.225f, 0.27f, 0.06f}}, {0.013f, 0.013f, 0.013f, 0.013f}, 7, [=](int, int) { return kIron * 1.4f; }, kStd, true, true);
    b.tube({{0.06f, 0.33f, 0.03f}, {0.16f, 0.41f, 0.09f}, {0.27f, 0.50f, 0.16f}}, {0.012f, 0.012f, 0.015f}, 7, [](int, int) { return kPine; }, kStd, true, true); // the ladle
}
void meshHoneyCakes(MeshBuilder& b) {
    b.tube({{0, 0.0f, 0}, {0, 0.018f, 0}, {0, 0.045f, 0}}, {0.12f, 0.15f, 0.275f}, 22, [](int r, int) { return r == 2 ? vec3(0.13f, 0.26f, 0.42f) : vec3(0.62f, 0.62f, 0.58f); }, kStd, true, true);
    const vec3 cake{0.58f, 0.32f, 0.10f}, honey{0.78f, 0.42f, 0.03f};
    const auto one = [&](vec3 at) {
        b.tube({at, at + vec3(0, 0.012f, 0), at + vec3(0, 0.050f, 0)}, {0.060f, 0.070f, 0.066f}, 12, [=](int, int s) { return cake * (s % 2 ? 0.92f : 1.05f); }, kStd, true, true);
        b.sphere(at + vec3(0, 0.052f, 0), {0.064f, 0.017f, 0.064f}, 2, [=](vec3) { return honey; }, kStd);
        for (int k = 0; k < 4; ++k) { // it runs down the sides
            const float a = 1.57f * static_cast<float>(k) + 11.0f * at.x;
            ball(b, at + vec3(0.066f * std::cos(a), 0.038f, 0.066f * std::sin(a)), {0.012f, 0.020f, 0.012f}, honey, 1);
        }
        ball(b, at + vec3(0, 0.072f, 0), vec3(0.013f), {0.40f, 0.20f, 0.08f}, 1); // a nut
    };
    for (int i = 0; i < 7; ++i) one(i ? vec3(0.150f * std::cos(1.047f * static_cast<float>(i)), 0.045f, 0.150f * std::sin(1.047f * static_cast<float>(i))) : vec3(0, 0.045f, 0));
    for (int i = 0; i < 3; ++i) one({0.080f * std::cos(2.094f * static_cast<float>(i)), 0.112f, 0.080f * std::sin(2.094f * static_cast<float>(i))});
    one({0, 0.180f, 0});
}
void meshPlankStack(MeshBuilder& b) { // along X, as long as the timber it came from
    const uint32_t index = b.indexCount();
    const vec3 fresh{0.60f, 0.40f, 0.20f};
    for (int layer = 0; layer < 5; ++layer)
        for (int i = 0; i < 3; ++i) {
            const float x = b.rng().range(-0.03f, 0.03f), z = 0.150f * static_cast<float>(i - 1);
            b.box({x, 0.030f + 0.052f * static_cast<float>(layer), z}, {0.64f, 0.022f, 0.069f}, jitterColor(b.rng(), fresh, 0.15f), kStd);
        }
    b.grainWood(index);
    for (const float x : {-0.42f, 0.42f}) {
        b.box({x, 0.275f, 0}, {0.022f, 0.006f, 0.238f}, kRope, kStd);
        for (const float s : {-1.0f, 1.0f}) b.box({x, 0.14f, s * 0.234f}, {0.022f, 0.137f, 0.006f}, kRope * 0.9f, kStd);
    }
}
void meshToolCrate(MeshBuilder& b) {
    crate(b, 0.33f, 0.215f, 0.21f, kPine * 0.9f);
    b.box({0, 0.10f, 0}, {0.31f, 0.075f, 0.195f}, kStraw, kStd);
    const vec3 steel{0.36f, 0.38f, 0.41f};
    for (int i = 0; i < 4; ++i) { // hammers, handles up
        const float x = -0.23f + 0.15f * static_cast<float>(i), lean = 0.10f * static_cast<float>(i % 2 ? 1 : -1);
        const vec3 foot{x, 0.16f, 0.06f * static_cast<float>(i % 2 ? 1 : -1)}, top = foot + vec3(lean, 0.27f, 0.02f);
        const uint32_t index = b.indexCount();
        b.tube({foot, top}, {0.015f, 0.013f}, 7, [](int, int) { return kPine * 1.1f; }, kStd, true, true);
        b.grainWood(index);
        const vec3 up = glm::normalize(top - foot), side = glm::normalize(glm::cross(up, vec3(0, 0, 1)));
        if (i % 2) b.box(top, {0.060f, 0.024f, 0.022f}, steel, kStd, side, up);
        else b.box(top + 0.01f * up, {0.026f, 0.038f, 0.010f}, steel * 1.2f, kStd, side, up), b.box(top - 0.03f * side, {0.020f, 0.052f, 0.006f}, steel * 1.5f, kStd, side, up);
    }
    b.box({0.05f, 0.215f, -0.12f}, {0.23f, 0.035f, 0.004f}, steel * 1.25f, kStd, glm::normalize(vec3(1, 0.12f, 0)), glm::normalize(vec3(-0.12f, 1, 0))); // a saw
    b.box({-0.20f, 0.195f, -0.12f}, {0.045f, 0.040f, 0.014f}, kPine * 0.7f, kStd);
    for (int i = 0; i < 6; ++i) b.tube({{-0.10f + 0.05f * static_cast<float>(i), 0.182f, 0.13f}, {-0.07f + 0.05f * static_cast<float>(i), 0.190f, 0.175f}}, {0.007f, 0.004f}, 5, [=](int, int) { return steel * 0.8f; }, kStd, true, true);
}
void meshClothesCrate(MeshBuilder& b) {
    crate(b, 0.33f, 0.235f, 0.22f, kPine);
    const std::array<vec3, 4> dyes{{{0.42f, 0.07f, 0.06f}, {0.075f, 0.16f, 0.32f}, {0.58f, 0.38f, 0.08f}, {0.10f, 0.26f, 0.20f}}};
    for (int i = 0; i < 8; ++i) { // folded, in two piles
        const float x = i % 2 ? 0.155f : -0.155f, y = 0.075f + 0.062f * static_cast<float>(i / 2);
        const vec3 c = dyes[static_cast<size_t>((i * 3 + 1) % 4)];
        b.box({x, y, 0}, {0.142f, 0.027f, 0.205f}, c, kStd);
        b.tube({{x - 0.14f, y, 0.203f}, {x + 0.14f, y, 0.203f}}, {0.027f, 0.027f}, 8, [=](int, int) { return c * 1.12f; }, kStd, true, true);
    }
    for (int i = 0; i < 9; ++i) ball(b, {-0.155f + 0.030f * static_cast<float>(i - 4), 0.305f, 0.05f * std::sin(1.3f * static_cast<float>(i))}, vec3(0.040f), jitterColor(b.rng(), vec3(0.66f, 0.60f, 0.50f), 0.1f), 1); // a fur collar
}
// Two trestles, a log on them, and a saw half through it. One stands at its +Z side.
void meshSawBench(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    for (const float x : {-0.62f, 0.62f}) {
        for (const float s : {-1.0f, 1.0f}) {
            const vec3 way = glm::normalize(vec3(0, 1, s * 0.62f));
            b.box({x, 0.42f, 0.02f * s}, {0.040f, 0.50f, 0.036f}, jitterColor(b.rng(), kPine * 0.9f, 0.1f), kStd, {1, 0, 0}, way);
        }
        b.box({x, 0.16f, 0}, {0.030f, 0.030f, 0.22f}, kPine * 0.7f, kStd);
    }
    b.box({0, 0.16f, 0}, {0.62f, 0.030f, 0.030f}, kPine * 0.75f, kStd);
    b.tube({{-0.98f, 0.70f, 0}, {-0.3f, 0.705f, 0}, {0.4f, 0.70f, 0}, {0.98f, 0.705f, 0}}, {0.128f, 0.134f, 0.130f, 0.124f}, 12, [](int, int s) { return vec3(0.20f, 0.115f, 0.06f) * (s % 2 ? 0.85f : 1.2f); }, kStd, false, true);
    b.grainWood(index);
    for (const float s : {-1.0f, 1.0f})
        for (int ring = 0; ring < 3; ++ring) b.tube({{s * (0.982f + 0.001f * static_cast<float>(ring)), 0.705f, 0}, {s * (0.984f + 0.001f * static_cast<float>(ring)), 0.705f, 0}}, {0.122f - 0.036f * static_cast<float>(ring), 0.122f - 0.036f * static_cast<float>(ring)}, 12, [=](int, int) { return vec3(0.62f, 0.42f, 0.21f) * (ring % 2 ? 0.8f : 1.0f); }, kStd, true, true);
    // The saw: a blade across, a handle at the front
    const vec3 steel{0.42f, 0.44f, 0.47f};
    b.box({0.28f, 0.80f, 0.10f}, {0.004f, 0.075f, 0.40f}, steel, kStd, {1, 0, 0}, glm::normalize(vec3(0, 1, 0.22f)));
    for (int i = 0; i < 15; ++i) b.flatTri(vec3(0.28f, 0.735f - 0.012f * static_cast<float>(i) + 0.075f, -0.26f + 0.05f * static_cast<float>(i)), vec3(0.28f, 0.725f - 0.012f * static_cast<float>(i) + 0.075f, -0.21f + 0.05f * static_cast<float>(i)), vec3(0.28f, 0.700f - 0.012f * static_cast<float>(i) + 0.070f, -0.235f + 0.05f * static_cast<float>(i)), steel * 0.8f, kStd);
    b.tube({{0.28f, 0.63f, 0.50f}, {0.28f, 0.72f, 0.545f}, {0.28f, 0.80f, 0.50f}}, {0.020f, 0.024f, 0.020f}, 8, [](int, int) { return vec3(0.42f, 0.09f, 0.05f); }, kStd, true, true);
    // Boards that are done lean beside it, and what falls down
    const uint32_t boards = b.indexCount();
    for (int i = 0; i < 3; ++i) b.box({-0.30f + 0.035f * static_cast<float>(i), 0.045f + 0.045f * static_cast<float>(i), -0.42f}, {0.72f, 0.019f, 0.10f}, jitterColor(b.rng(), vec3(0.60f, 0.40f, 0.20f), 0.12f), kStd);
    b.grainWood(boards);
    b.sphere({0.28f, 0.0f, 0.10f}, {0.30f, 0.055f, 0.26f}, 2, [](vec3) { return vec3(0.68f, 0.49f, 0.25f); }, kStd);
}

} // namespace ocean
