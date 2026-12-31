#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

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

} // namespace ocean
