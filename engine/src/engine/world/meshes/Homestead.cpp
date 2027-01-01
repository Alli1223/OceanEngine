#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// An island of one's own: the yard where materials are kept, its board, the materials
// themselves, and the tools one gets them with. What stands, stands on y = 0.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard;
const vec3 kIron{0.050f, 0.052f, 0.058f}, kSteel{0.30f, 0.31f, 0.33f}, kRope{0.44f, 0.34f, 0.20f}, kPine{0.42f, 0.28f, 0.145f}, kDark{0.21f, 0.12f, 0.06f}, kBark{0.20f, 0.125f, 0.07f}, kCut{0.60f, 0.42f, 0.23f};

void post(MeshBuilder& b, float x, float z, float height, float r, vec3 color) {
    b.tube({{x, -0.6f, z}, {x, height - 0.05f, z}, {x, height, z}}, {r, r, 0.82f * r}, 8, [=](int, int s) { return color * (s % 2 ? 0.92f : 1.05f); }, kStd);
}
void coil(MeshBuilder& b, vec3 at, float radius) { // of rope round something along X
    std::vector<vec3> ring;
    for (int i = 0; i <= 14; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 14.0f;
        ring.push_back(at + vec3(0.0f, radius * std::cos(a), radius * std::sin(a)));
    }
    b.tube(ring, std::vector<float>(ring.size(), 0.017f), 6, [](int r, int) { return kRope * (r % 2 ? 0.9f : 1.08f); }, kStd, false);
}
} // namespace

// A floor of planks, 7 m by 5 m, posts with a rope between them on three sides, open to +Z. The boards reach down into uneven ground.
void meshStockyard(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    constexpr float kX = 3.5f, kZ = 2.5f, kTop = 0.16f;
    for (const float z : {-2.1f, 0.0f, 2.1f}) b.box({0, kTop - 0.42f, z}, {kX - 0.1f, 0.36f, 0.09f}, kDark * 0.9f, kStd);
    for (int i = 0; i < 20; ++i) {
        const float w = kX / 20.0f, x = -kX + w * (2.0f * static_cast<float>(i) + 1.0f);
        b.box({x, kTop - 0.03f, b.rng().range(-0.05f, 0.05f)}, {w - 0.008f, 0.03f, kZ}, jitterColor(b.rng(), kPine * 0.85f, 0.16f), kStd);
    }
    for (const float x : {-kX + 0.12f, -kX / 3.0f, kX / 3.0f, kX - 0.12f}) post(b, x, -kZ + 0.1f, 1.05f, 0.075f, kDark * 1.5f);
    for (const float x : {-kX + 0.12f, kX - 0.12f})
        for (const float z : {0.0f, kZ - 0.12f}) post(b, x, z, 1.05f, 0.075f, kDark * 1.5f);
    b.grainWood(index);
    const auto rope = [&](vec3 from, vec3 to) {
        std::vector<vec3> line;
        for (int i = 0; i <= 8; ++i) {
            const float t = static_cast<float>(i) / 8.0f;
            line.push_back(glm::mix(from, to, t) - vec3(0.0f, 0.62f * t * (1.0f - t), 0.0f));
        }
        b.tube(line, std::vector<float>(line.size(), 0.022f), 6, [](int r, int) { return kRope * (r % 2 ? 0.92f : 1.06f); }, kStd);
    };
    const std::array<float, 4> along{-kX + 0.12f, -kX / 3.0f, kX / 3.0f, kX - 0.12f};
    for (size_t i = 0; i + 1 < along.size(); ++i) rope({along[i], 0.94f, -kZ + 0.1f}, {along[i + 1], 0.94f, -kZ + 0.1f});
    for (const float x : {-kX + 0.12f, kX - 0.12f}) rope({x, 0.94f, -kZ + 0.1f}, {x, 0.94f, 0.0f}), rope({x, 0.94f, 0.0f}, {x, 0.94f, kZ - 0.12f});
}

// A slate with the tallies of what is in the yard, under a little roof. It faces +Z.
void meshStockBoard(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    for (const float x : {-0.80f, 0.80f}) b.box({x, 0.80f, 0}, {0.06f, 1.20f, 0.06f}, kDark * 1.5f, kStd);
    b.box({0, 1.27f, -0.012f}, {0.78f, 0.52f, 0.022f}, kPine * 0.62f, kStd);
    for (const float y : {0.77f, 1.77f}) b.box({0, y, 0.012f}, {0.78f, 0.045f, 0.032f}, kPine * 0.9f, kStd);
    for (const float x : {-0.735f, 0.735f}) b.box({x, 1.27f, 0.012f}, {0.045f, 0.50f, 0.032f}, kPine * 0.9f, kStd);
    for (const float s : {-1.0f, 1.0f})
        for (int i = 0; i < 9; ++i) b.box({0.215f * static_cast<float>(i - 4), 2.08f, s * 0.15f}, {0.102f, 0.018f, 0.20f}, jitterColor(b.rng(), vec3(0.09f, 0.21f, 0.20f), 0.15f), kStd, {1, 0, 0}, {0, 1, s * 0.55f});
    b.box({0, 0.70f, 0.09f}, {0.46f, 0.016f, 0.08f}, kPine, kStd); // a shelf for the chalk
    b.grainWood(index);
    b.box({0, 1.27f, 0.014f}, {0.70f, 0.46f, 0.008f}, {0.035f, 0.050f, 0.052f}, kStd);
    const vec3 chalk{0.72f, 0.72f, 0.66f};
    for (int row = 0; row < 4; ++row) {
        const float y = 1.60f - 0.21f * static_cast<float>(row);
        b.box({-0.48f, y, 0.024f}, {0.11f + 0.02f * static_cast<float>(row % 3), 0.020f, 0.003f}, chalk * 0.9f, kStd); // a word
        const int strokes = std::array{5, 3, 7, 2}[static_cast<size_t>(row)];
        for (int i = 0; i < strokes; ++i) {
            const float x = -0.20f + 0.062f * static_cast<float>(i) + (i >= 5 ? 0.06f : 0.0f);
            if (i % 5 == 4) b.box({x - 0.155f, y, 0.025f}, {0.145f, 0.007f, 0.003f}, chalk, kStd, {0.94f, 0.34f, 0}, {-0.34f, 0.94f, 0});
            else b.box({x, y, 0.024f}, {0.007f, 0.062f, 0.003f}, chalk, kStd);
        }
    }
    b.box({0.10f, 0.728f, 0.09f}, {0.05f, 0.012f, 0.012f}, chalk, kStd);
}

// Five split logs, bound twice; along X.
void meshTimberBundle(MeshBuilder& b) {
    constexpr float kHalf = 0.62f, r = 0.088f;
    const std::array<glm::vec2, 5> logs{{{-0.172f, r}, {0.0f, r}, {0.172f, r}, {-0.086f, 0.238f}, {0.086f, 0.238f}}};
    for (const glm::vec2 at : logs) {
        const float shift = b.rng().range(-0.05f, 0.05f);
        const vec3 bark = jitterColor(b.rng(), kBark, 0.2f);
        b.tube({{-kHalf + shift, at.y, at.x}, {0.0f, at.y + 0.004f, at.x}, {kHalf + shift, at.y, at.x}}, {r, 0.96f * r, 0.94f * r}, 8, [=](int, int s) { return bark * (s % 2 ? 0.85f : 1.1f); }, kStd, false);
        for (const float s : {-1.0f, 1.0f}) { // cut ends, with a ring
            const vec3 end{s * kHalf + shift, at.y, at.x}, out{s, 0, 0};
            b.tube({end - out * 0.004f, end + out * 0.002f}, {r * 0.93f, 0.90f * r}, 8, [](int, int) { return kCut; }, kStd);
            b.tube({end, end + out * 0.005f}, {r * 0.45f, 0.42f * r}, 8, [](int, int) { return kCut * 0.72f; }, kStd);
        }
    }
    for (const float x : {-0.33f, 0.33f}) coil(b, {x, 0.158f, 0.0f}, 0.205f);
}

// Three dressed blocks on a pallet
void meshStoneBlocks(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    for (const float z : {-0.17f, 0.17f}) b.box({0, 0.022f, z}, {0.36f, 0.022f, 0.05f}, kPine * 0.8f, kStd);
    b.grainWood(index);
    const vec3 stone{0.40f, 0.385f, 0.35f};
    const auto block = [&](vec3 at, vec3 half, float turned) {
        const vec3 c = jitterColor(b.rng(), stone, 0.12f), x{std::cos(turned), 0, std::sin(turned)};
        b.box(at, half - vec3(0.012f, 0.0f, 0.012f), c, kStd, x);
        b.box(at, half - vec3(0.0f, 0.012f, 0.0f), c * 0.93f, kStd, x); // edges knocked off
    };
    block({-0.172f, 0.145f, 0.0f}, {0.160f, 0.100f, 0.215f}, 0.03f);
    block({0.172f, 0.140f, 0.0f}, {0.158f, 0.095f, 0.210f}, -0.04f);
    block({0.02f, 0.335f, 0.01f}, {0.165f, 0.095f, 0.190f}, 0.22f);
}

// Nails, hinges and bars in a low open chest
void meshIronChest(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    b.box({0, 0.02f, 0}, {0.29f, 0.02f, 0.20f}, kDark, kStd);
    for (const float s : {-1.0f, 1.0f}) {
        b.box({0, 0.135f, s * 0.19f}, {0.30f, 0.105f, 0.014f}, jitterColor(b.rng(), kDark * 1.7f, 0.1f), kStd);
        b.box({s * 0.287f, 0.135f, 0}, {0.014f, 0.105f, 0.18f}, jitterColor(b.rng(), kDark * 1.7f, 0.1f), kStd);
    }
    b.grainWood(index);
    b.box({0, 0.15f, 0}, {0.27f, 0.05f, 0.17f}, kIron * 0.8f, kStd);
    for (int i = 0; i < 16; ++i) {
        const float a = b.rng().range(0.0f, 2.0f * kPi);
        const vec3 at{b.rng().range(-0.22f, 0.22f), 0.205f + b.rng().range(0.0f, 0.035f), b.rng().range(-0.12f, 0.12f)}, way{std::cos(a), b.rng().range(-0.1f, 0.25f), std::sin(a)};
        b.tube({at - way * 0.055f, at + way * 0.055f}, {0.011f, 0.007f}, 5, [](int, int s) { return kSteel * (s % 2 ? 0.8f : 1.25f); }, kStd);
    }
    for (const float z : {-0.09f, 0.02f, 0.10f}) b.box({0.02f, 0.25f, z}, {0.25f, 0.013f, 0.017f}, kSteel * 0.8f, kStd, {1, 0, b.rng().range(-0.12f, 0.12f)});
    for (const float x : {-0.17f, 0.17f}) b.box({x, 0.135f, 0}, {0.020f, 0.108f, 0.207f}, kIron * 1.6f, kStd);
}

// Held like the hammer: the fist at y = 0, the handle up +Y, the blade towards +Z.
void meshAxe(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    b.tube({{0, -0.16f, -0.012f}, {0, 0.0f, 0}, {0, 0.30f, 0.008f}, {0, 0.60f, 0}}, {0.021f, 0.018f, 0.018f, 0.021f}, 8, [](int, int) { return kPine * 0.85f; }, kStd);
    b.grainWood(index);
    b.box({0, 0.545f, -0.02f}, {0.026f, 0.052f, 0.052f}, kIron * 2.2f, kStd);
    // The blade: a wedge that widens to the edge
    const vec3 a{0.024f, 0.590f, 0.03f}, c{0.024f, 0.500f, 0.03f}, up{0.004f, 0.655f, 0.185f}, down{0.004f, 0.425f, 0.175f}, mirror{-1, 1, 1};
    const vec3 steel = kSteel * 1.05f;
    b.flatQuad(c, down, up, a, steel, kStd);
    b.flatQuad(a * mirror, up * mirror, down * mirror, c * mirror, steel, kStd);
    b.flatQuad(a, up, up * mirror, a * mirror, steel * 1.15f, kStd);
    b.flatQuad(c * mirror, down * mirror, down, c, steel * 0.7f, kStd);
    b.flatQuad(down, down * mirror, up * mirror, up, vec3(0.62f), kStd);
}

void meshPickaxe(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    b.tube({{0, -0.16f, 0}, {0, 0.0f, 0}, {0, 0.32f, 0}, {0, 0.66f, 0}}, {0.021f, 0.018f, 0.018f, 0.023f}, 8, [](int, int) { return kPine * 0.8f; }, kStd);
    b.grainWood(index);
    b.box({0, 0.60f, 0}, {0.030f, 0.038f, 0.042f}, kIron * 2.2f, kStd);
    std::vector<vec3> spine;
    for (int i = 0; i <= 8; ++i) {
        const float t = static_cast<float>(i) / 4.0f - 1.0f;
        spine.push_back({0.0f, 0.615f - 0.085f * t * t, 0.30f * t});
    }
    b.tube(spine, {0.004f, 0.013f, 0.019f, 0.023f, 0.025f, 0.023f, 0.019f, 0.013f, 0.004f}, 6, [](int r, int) { return r < 2 || r > 6 ? kSteel * 1.7f : kSteel * 0.75f; }, kStd);
}

void meshChip(MeshBuilder& b) { b.box({0, 0, 0}, {0.050f, 0.012f, 0.026f}, vec3(0.55f), kStd); }

// Rows of young trees, for timber that grows at home
void meshSaplingBed(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    for (const float s : {-1.0f, 1.0f}) {
        b.box({0, 0.02f, s * 1.75f}, {2.35f, 0.17f, 0.06f}, jitterColor(b.rng(), kDark * 1.6f, 0.1f), kStd);
        b.box({s * 2.35f, 0.02f, 0}, {0.06f, 0.17f, 1.75f}, jitterColor(b.rng(), kDark * 1.6f, 0.1f), kStd);
    }
    b.grainWood(index);
    b.box({0, -0.05f, 0}, {2.30f, 0.17f, 1.70f}, {0.115f, 0.070f, 0.040f}, kStd);
    for (int row = 0; row < 3; ++row)
        for (int i = 0; i < 5; ++i) {
            const vec3 at{-1.80f + 0.90f * static_cast<float>(i) + b.rng().range(-0.08f, 0.08f), 0.10f, -1.10f + 1.10f * static_cast<float>(row) + b.rng().range(-0.08f, 0.08f)};
            const float high = b.rng().range(0.85f, 1.45f);
            b.tube({at, at + vec3(0, 0.45f * high, 0)}, {0.028f, 0.020f}, 6, [](int, int) { return kBark * 1.3f; }, kStd);
            const vec3 leaf = jitterColor(b.rng(), vec3(0.10f, 0.24f, 0.075f), 0.18f);
            for (int k = 0; k < 3; ++k) {
                const float y = high * (0.28f + 0.22f * static_cast<float>(k)), r = 0.30f - 0.075f * static_cast<float>(k);
                b.cone(at + vec3(0, y, 0), at + vec3(0, y + 0.36f * high, 0), r, 9, leaf * (0.85f + 0.14f * static_cast<float>(k)), kStd, true);
            }
        }
}

} // namespace ocean
