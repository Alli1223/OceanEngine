#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// Stove-in planks, what mends them, and the tools for it.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard;
const vec3 kIron{0.050f, 0.052f, 0.058f}, kFresh{0.50f, 0.33f, 0.17f}, kOld{0.20f, 0.115f, 0.055f};
} // namespace

// Faces +Z, about 0.6 m across: darkness with broken plank ends around it.
void meshLeakHole(MeshBuilder& b) {
    constexpr int kEdge = 11;
    std::vector<vec3> rim;
    for (int i = 0; i < kEdge; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / kEdge, r = (i % 2 ? 0.20f : 0.29f) * b.rng().range(0.85f, 1.12f);
        rim.push_back({1.15f * r * std::cos(a), 0.85f * r * std::sin(a), 0.012f});
    }
    for (int i = 0; i < kEdge; ++i) b.flatTri({0, 0, 0.012f}, rim[static_cast<size_t>(i)], rim[static_cast<size_t>((i + 1) % kEdge)], vec3(0.008f, 0.020f, 0.026f), kStd);
    const uint32_t index = b.indexCount();
    for (int i = 0; i < 13; ++i) { // splinters, bent inwards
        const float a = 2.0f * kPi * (static_cast<float>(i) + b.rng().range(-0.3f, 0.3f)) / 13.0f;
        const vec3 out{std::cos(a), 0.8f * std::sin(a), 0}, root = out * b.rng().range(0.27f, 0.35f) + vec3(0, 0, 0.006f);
        const vec3 tip = root - out * b.rng().range(0.05f, 0.16f) + vec3(0, 0, b.rng().range(0.04f, 0.14f)), side = glm::normalize(vec3(-out.y, out.x, 0)) * b.rng().range(0.025f, 0.05f);
        const vec3 c = jitterColor(b.rng(), i % 3 ? kOld * 1.6f : kFresh, 0.15f);
        b.flatTri(root - side, root + side, tip, c, kStd);
        b.flatTri(root + side, root - side, tip, c * 0.6f, kStd);
    }
    b.grainWood(index);
}

// Three odd boards nailed across.
void meshLeakPatch(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    const std::array<std::tuple<float, float, float>, 3> boards{{{0.14f, 0.08f, 0.43f}, {-0.05f, -0.05f, 0.47f}, {-0.21f, 0.05f, 0.40f}}};
    for (const auto& [y, tilt, half] : boards) b.box({0.02f * y, y, 0.030f}, {half, 0.082f, 0.020f}, jitterColor(b.rng(), kFresh, 0.18f), kStd, {1, tilt, 0});
    b.box({0.05f, -0.03f, 0.066f}, {0.075f, 0.36f, 0.017f}, jitterColor(b.rng(), kFresh * 0.85f, 0.1f), kStd, {1, 0.12f, 0}, {-0.12f, 1, 0});
    b.grainWood(index);
    for (const auto& [y, tilt, half] : boards)
        for (const float s : {-1.0f, 1.0f})
            for (const float e : {-0.03f, 0.03f}) b.sphere({s * (half - 0.05f), y + s * tilt * half + e, 0.052f}, {0.012f, 0.012f, 0.007f}, 1, [](vec3) { return kIron * 2.2f; }, kStd);
}

// Over three times as long as thick, along Z; scale 1 = 1 m thick.
void meshWaterDrop(MeshBuilder& b) {
    b.sphere({0, 0, 0}, {0.5f, 0.5f, 1.7f}, 1, [](vec3 d) { return d.y > 0.6f ? vec3(0.50f, 0.74f, 0.76f) : glm::mix(vec3(0.03f, 0.22f, 0.27f), vec3(0.09f, 0.38f, 0.42f), 0.5f * d.y + 0.5f); }, kStd);
}

// Unit sheet: x across -1..1, z along 0..1. mesh.vert fits it into the hull.
void meshBilgeWater(MeshBuilder& b) {
    constexpr int kAcross = 10, kAlong = 48;
    const uint32_t first = b.vertexCount();
    for (int j = 0; j <= kAlong; ++j)
        for (int i = 0; i <= kAcross; ++i) b.vertex({2.0f * static_cast<float>(i) / kAcross - 1.0f, 0.0f, static_cast<float>(j) / kAlong}, {0, 1, 0}, vec3(0.03f, 0.17f, 0.19f), MeshMaterial::Bilge);
    for (uint32_t j = 0; j < kAlong; ++j)
        for (uint32_t i = 0; i < kAcross; ++i) {
            const uint32_t a = first + j * (kAcross + 1) + i;
            b.quad(a, a + kAcross + 1, a + kAcross + 2, a + 1);
        }
}

// An oak trunk with iron hoops, a spout to port and a bracket for the handle; stands on y = 0.
void meshBilgePump(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    b.box({0, 0.04f, 0}, {0.27f, 0.04f, 0.27f}, kOld * 1.5f, kStd);
    b.tube({{0, 0.08f, 0}, {0, 0.45f, 0}, {0, 0.86f, 0}}, {0.165f, 0.155f, 0.160f}, 12, [&](int, int s) { return kOld * (s % 2 ? 1.7f : 2.0f); }, kStd);
    b.grainWood(index);
    for (const float y : {0.16f, 0.50f, 0.80f}) b.tube({{0, y - 0.022f, 0}, {0, y + 0.022f, 0}}, {0.176f, 0.176f}, 14, [](int, int) { return kIron * 1.8f; }, kStd);
    b.tube({{0.10f, 0.66f, 0}, {0.28f, 0.66f, 0}, {0.36f, 0.62f, 0}}, {0.050f, 0.046f, 0.050f}, 10, [](int, int) { return vec3(0.42f, 0.20f, 0.09f); }, kStd);
    b.tube({{0, 0.84f, 0}, {0, 0.88f, 0}}, {0.12f, 0.12f}, 12, [](int, int) { return vec3(0.02f); }, kStd);
    for (const float x : {-0.055f, 0.055f}) b.box({x, 0.92f, 0.10f}, {0.014f, 0.11f, 0.035f}, kIron * 2.0f, kStd);
}
// Turns about the origin (X); the long end towards -Z, where the sailor stands.
void meshPumpHandle(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    b.box({0, 0.0f, -0.20f}, {0.024f, 0.030f, 0.34f}, kFresh * 0.8f, kStd);
    b.box({0, 0.0f, -0.55f}, {0.17f, 0.022f, 0.022f}, kFresh, kStd);
    b.grainWood(index);
    b.tube({{-0.07f, 0, 0}, {0.07f, 0, 0}}, {0.018f, 0.018f}, 8, [](int, int) { return kIron * 2.4f; }, kStd);
    b.box({0, -0.13f, -0.10f}, {0.012f, 0.14f, 0.012f}, kIron * 2.2f, kStd); // the rod
}

// Open at the top, stands on y = 0.
void meshBucket(MeshBuilder& b, bool full) {
    constexpr int kStaves = 12;
    const uint32_t index = b.indexCount();
    auto at = [](int i, float r, float y) { const float a = 2.0f * kPi * static_cast<float>(i) / kStaves; return vec3(r * std::cos(a), y, r * std::sin(a)); };
    for (int i = 0; i < kStaves; ++i) {
        const vec3 c = jitterColor(b.rng(), kFresh * 0.75f, 0.14f);
        b.flatQuad(at(i, 0.115f, 0), at(i, 0.150f, 0.27f), at(i + 1, 0.150f, 0.27f), at(i + 1, 0.115f, 0), c, kStd);
        b.flatQuad(at(i, 0.103f, 0.02f), at(i + 1, 0.103f, 0.02f), at(i + 1, 0.137f, 0.27f), at(i, 0.137f, 0.27f), c * 0.6f, kStd);
        b.flatQuad(at(i, 0.137f, 0.27f), at(i + 1, 0.137f, 0.27f), at(i + 1, 0.150f, 0.27f), at(i, 0.150f, 0.27f), c * 1.2f, kStd);
        b.flatTri({0, 0.02f, 0}, at(i + 1, 0.105f, 0.02f), at(i, 0.105f, 0.02f), kOld, kStd);
        b.flatTri({0, 0, 0}, at(i, 0.115f, 0), at(i + 1, 0.115f, 0), kOld, kStd);
    }
    b.grainWood(index);
    for (const float y : {0.06f, 0.20f}) b.tube({{0, y - 0.012f, 0}, {0, y + 0.012f, 0}}, {0.119f + 0.13f * y, 0.122f + 0.13f * y}, 16, [](int, int) { return kIron * 2.0f; }, kStd, false);
    std::vector<vec3> grip;
    for (int i = 0; i <= 10; ++i) { const float a = kPi * static_cast<float>(i) / 10.0f; grip.push_back({0.150f * std::cos(a), 0.255f + 0.15f * std::sin(a), 0}); }
    b.tube(grip, std::vector<float>(grip.size(), 0.009f), 6, [](int, int) { return vec3(0.44f, 0.34f, 0.20f); }, kStd);
    if (!full) return;
    for (int i = 0; i < kStaves; ++i) b.flatTri({0, 0.238f, 0}, at(i + 1, 0.133f, 0.23f), at(i, 0.133f, 0.23f), i % 4 ? vec3(0.10f, 0.36f, 0.42f) : vec3(0.45f, 0.70f, 0.72f), kStd);
}

// Held like the shovel: the grip at y = 0, the head up at +Y, striking towards +Z.
void meshHammer(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    b.tube({{0, -0.04f, 0}, {0, 0.10f, 0}, {0, 0.34f, 0}}, {0.019f, 0.021f, 0.015f}, 8, [](int, int) { return kFresh * 0.8f; }, kStd);
    b.grainWood(index);
    const vec3 steel{0.17f, 0.175f, 0.185f};
    b.box({0, 0.345f, 0.0f}, {0.026f, 0.028f, 0.045f}, steel, kStd);
    b.tube({{0, 0.345f, 0.03f}, {0, 0.345f, 0.075f}, {0, 0.345f, 0.095f}}, {0.022f, 0.022f, 0.030f}, 10, [&](int, int) { return steel * 1.4f; }, kStd);
    for (const float x : {-0.013f, 0.013f}) b.box({x, 0.335f, -0.075f}, {0.008f, 0.010f, 0.042f}, steel * 1.2f, kStd, {1, 0, 0}, {0, 1, -0.35f}); // claw
}

} // namespace ocean
