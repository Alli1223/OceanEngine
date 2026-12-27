#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// The cannons, what they fire, and what flies about when they do.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard;
const vec3 kIron{0.036f, 0.038f, 0.044f}, kBrass{0.60f, 0.36f, 0.08f}, kOak{0.27f, 0.055f, 0.035f}, kWheel{0.20f, 0.115f, 0.055f};
} // namespace

void meshGunCarriage(MeshBuilder& b) {
    // Two stepped cheeks on two axles, as every ship's gun has
    const uint32_t wood = b.indexCount();
    for (const float x : {-0.205f, 0.205f}) {
        constexpr float kSteps[][3] = {{0.02f, 0.30f, 0.52f}, {-0.24f, -0.02f, 0.43f}, {-0.46f, -0.24f, 0.34f}, {-0.66f, -0.46f, 0.26f}}; // from, to, top
        for (const auto& s : kSteps) b.box({x, 0.5f * (0.13f + s[2]), 0.5f * (s[0] + s[1])}, {0.042f, 0.5f * (s[2] - 0.13f), 0.5f * (s[1] - s[0]) + 0.002f}, kOak, kStd);
    }
    b.box({0, 0.20f, 0.18f}, {0.17f, 0.05f, 0.05f}, kOak * 0.8f, kStd);
    b.box({0, 0.27f, -0.42f}, {0.17f, 0.03f, 0.12f}, kOak * 0.8f, kStd); // bed for the quoin
    b.box({0, 0.345f, -0.42f}, {0.07f, 0.045f, 0.11f}, kWheel * 1.4f, kStd, {1, 0, 0}, {0, 1, 0.25f});
    for (const float z : {0.17f, -0.50f}) b.box({0, 0.125f, z}, {0.30f, 0.035f, 0.045f}, kWheel, kStd);
    b.grainWood(wood);
    for (const float z : {0.17f, -0.50f})
        for (const float x : {-0.295f, 0.295f}) {
            const float r = z > 0.0f ? 0.125f : 0.105f;
            b.tube({{x - 0.036f, r, z}, {x - 0.035f, r, z}, {x + 0.035f, r, z}, {x + 0.036f, r, z}}, {0.02f, r, r, 0.02f}, 16, [](int, int s) { return kWheel * (s % 4 ? 1.0f : 0.7f); }, kStd);
            b.tube({{x - 0.055f, r, z}, {x + 0.055f, r, z}}, {0.028f, 0.028f}, 8, [](int, int) { return kIron * 1.8f; }, kStd);
        }
    for (const float x : {-0.205f, 0.205f}) { // straps over the trunnions
        b.box({x, 0.60f, 0.0f}, {0.046f, 0.014f, 0.085f}, kIron * 1.8f, kStd);
        b.box({x, 0.53f, 0.075f}, {0.046f, 0.075f, 0.012f}, kIron * 1.8f, kStd);
        b.box({x, 0.50f, -0.075f}, {0.046f, 0.10f, 0.012f}, kIron * 1.8f, kStd);
        b.tube({{x * 1.24f, 0.22f, -0.30f}, {x * 1.42f, 0.22f, -0.30f}}, {0.03f, 0.03f}, 8, [](int, int) { return kIron * 2.0f; }, kStd);
    }
}

void meshGunBarrel(MeshBuilder& b) {
    // From the button at the breech to the swell of the muzzle, and back in: the bore is dark
    const std::vector<std::pair<float, float>> profile{{-0.67f, 0.012f}, {-0.655f, 0.040f}, {-0.62f, 0.046f}, {-0.59f, 0.034f}, {-0.575f, 0.034f}, {-0.565f, 0.115f}, {-0.545f, 0.150f}, {-0.515f, 0.150f}, {-0.505f, 0.138f}, {-0.28f, 0.134f}, {-0.27f, 0.146f}, {-0.235f, 0.146f}, {-0.225f, 0.128f},
                                                       {0.14f, 0.118f}, {0.15f, 0.130f}, {0.185f, 0.130f}, {0.195f, 0.112f}, {0.88f, 0.088f}, {0.89f, 0.102f}, {0.92f, 0.102f}, {0.93f, 0.088f}, {1.06f, 0.112f}, {1.10f, 0.116f}, {1.12f, 0.106f}, {1.12f, 0.062f}, {0.94f, 0.060f}};
    std::vector<vec3> spine;
    std::vector<float> radius;
    for (const auto& [z, r] : profile) spine.push_back({0, 0, z}), radius.push_back(r);
    // Consecutive rings at one place have no direction of their own
    for (size_t i = 1; i < spine.size(); ++i)
        if (spine[i].z == spine[i - 1].z) spine[i].z += 0.0005f;
    b.tube(spine, radius, 20, [&](int i, int) { return i >= static_cast<int>(spine.size()) - 1 ? vec3(0.004f) : i == 14 || i == 15 || i == 18 || i == 19 ? kBrass : kIron; }, kStd);
    b.tube({{-0.265f, 0, 0}, {-0.264f, 0, 0}, {0.264f, 0, 0}, {0.265f, 0, 0}}, {0.01f, 0.045f, 0.045f, 0.01f}, 12, [](int, int) { return kIron * 1.4f; }, kStd);
    b.box({0, 0.140f, -0.44f}, {0.022f, 0.012f, 0.035f}, kBrass, kStd); // vent and sight
    b.box({0, 0.118f, 1.075f}, {0.008f, 0.018f, 0.012f}, kBrass, kStd);
    for (const float x : {-0.05f, 0.05f}) b.tube({{x, 0.125f, -0.12f}, {x, 0.168f, -0.10f}, {x, 0.172f, -0.02f}, {x, 0.120f, 0.0f}}, {0.012f, 0.012f, 0.012f, 0.012f}, 6, [](int, int) { return kBrass; }, kStd); // dolphins
}

void meshRoundShot(MeshBuilder& b) {
    b.sphere({0, 0, 0}, vec3(0.062f), 2, [](vec3) { return kIron; }, kStd);
}

void meshGunSmoke(MeshBuilder& b, int lod) {
    // A few lobes: round enough from every side, never the same twice when it is turned
    for (int i = 0; i < 6; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 6.0f, y = b.rng().range(-0.14f, 0.18f), r = b.rng().range(0.20f, 0.29f);
        b.sphere({0.23f * std::cos(a), y, 0.23f * std::sin(a)}, vec3(r), 3 - lod, [](vec3 d) { return vec3(0.62f, 0.60f, 0.57f) * (0.86f + 0.14f * d.y); }, kStd);
    }
    b.sphere({0, 0.05f, 0}, vec3(0.33f), 3 - lod, [](vec3 d) { return vec3(0.64f, 0.62f, 0.59f) * (0.86f + 0.14f * d.y); }, kStd);
}

void meshGunFlash(MeshBuilder& b) {
    b.cone({0, 0, 0.12f}, {0, 0, 1.0f}, 0.17f, 9, {1.0f, 0.50f, 0.13f}, MeshMaterial::Flame);
    b.cone({0, 0, 0.12f}, {0, 0, -0.02f}, 0.17f, 9, {1.0f, 0.72f, 0.30f}, MeshMaterial::Flame);
    for (int i = 0; i < 7; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 7.0f, reach = b.rng().range(0.30f, 0.50f);
        const vec3 out{std::cos(a), std::sin(a), 0};
        b.cone(vec3(0, 0, 0.13f), out * reach + vec3(0, 0, 0.30f), 0.07f, 5, {1.0f, 0.40f, 0.08f}, MeshMaterial::Flame);
    }
}

void meshSpark(MeshBuilder& b) {
    b.cone({0, 0, 0}, {0, 0, 0.09f}, 0.012f, 4, {1.0f, 0.55f, 0.15f}, MeshMaterial::Flame);
    b.cone({0, 0, 0}, {0, 0, -0.03f}, 0.012f, 4, {1.0f, 0.70f, 0.30f}, MeshMaterial::Flame);
}

void meshSplinter(MeshBuilder& b) {
    const vec3 pale{0.50f, 0.32f, 0.16f};
    b.flatTri({-0.03f, 0, -0.14f}, {0.035f, 0, -0.10f}, {0.01f, 0.012f, 0.17f}, pale, kStd);
    b.flatTri({0.035f, 0, -0.10f}, {-0.03f, 0, -0.14f}, {0.0f, -0.022f, 0.05f}, pale * 0.5f, kStd);
    b.flatTri({-0.03f, 0, -0.14f}, {0.01f, 0.012f, 0.17f}, {0.0f, -0.022f, 0.05f}, pale * 0.8f, kStd);
    b.flatTri({0.01f, 0.012f, 0.17f}, {0.035f, 0, -0.10f}, {0.0f, -0.022f, 0.05f}, pale * 0.7f, kStd);
}

} // namespace ocean
