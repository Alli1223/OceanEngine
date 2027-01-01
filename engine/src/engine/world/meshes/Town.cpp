#include "engine/world/meshes/Decor.hpp"
#include "engine/world/meshes/Meshes.hpp"

// Things that stand about in villages: gardens, stalls, strings of lights.
namespace ocean {

using namespace decor;

namespace {
const vec3 kTimber{0.36f, 0.220f, 0.128f}, kOld{0.23f, 0.138f, 0.082f}, kCloth{0.62f, 0.55f, 0.42f}, kMadder{0.30f, 0.085f, 0.055f}, kIndigo{0.075f, 0.13f, 0.17f}, kEarth{0.115f, 0.072f, 0.042f};
const vec3 kUp{0, 1, 0};

struct Town : Painter {
    explicit Town(MeshBuilder& b) : Painter(b, paintOf(HousePaint::Cottage)), first(indexCount()) {}
    ~Town() { grainWood(first); }
    Town(const Town&) = delete;
    Town& operator=(const Town&) = delete;
    uint32_t first;
};

vec3 hanging(float t, float length, float sag) { return {0.0f, -sag * 4.0f * t * (1.0f - t), length * t}; }

void crateOf(Painter& b, vec3 at, float yaw, int goods) { // an open box of fruit, fish or bread
    const uint32_t first = b.vertexCount();
    for (const float s : {-1.0f, 1.0f}) b.box({s * 0.25f, 0.09f, 0}, {0.012f, 0.09f, 0.19f}, kTimber * 1.1f, kStd), b.box({0, 0.09f, s * 0.19f}, {0.25f, 0.09f, 0.012f}, kTimber * 1.2f, kStd);
    b.box({0, 0.06f, 0}, {0.24f, 0.05f, 0.18f}, kOld, kStd);
    for (int x = 0; x < 5; ++x)
        for (int z = 0; z < 4; ++z) {
            const vec3 p{-0.19f + 0.095f * static_cast<float>(x), 0.145f + b.rng().range(0.0f, 0.03f), -0.135f + 0.09f * static_cast<float>(z)};
            switch (goods) {
            case 0: ball(b, p, vec3(0.050f), z % 2 ? vec3(0.42f, 0.075f, 0.045f) : vec3(0.44f, 0.24f, 0.06f), 1); break;
            case 1: ball(b, p, {0.050f, 0.040f, 0.050f}, kLeaf * b.rng().range(0.7f, 1.2f), 1); break;
            case 2: if (x % 2 == 0) ball(b, p, {0.036f, 0.030f, 0.085f}, {0.30f, 0.33f, 0.34f}, 1); break;
            case 3: if (x % 2 == 0 && z % 2 == 0) ball(b, p + vec3(0, 0.01f, 0.04f), {0.055f, 0.050f, 0.085f}, {0.50f, 0.28f, 0.11f}, 1); break;
            default: ball(b, p, vec3(0.047f), {0.50f, 0.24f, 0.045f}, 1); break;
            }
        }
    b.place(first, at, yaw);
}
} // namespace

void meshFestoonPole(MeshBuilder& builder) { // 3.3 m, with hooks at the top
    Town b(builder);
    rod(b, {0, -0.5f, 0}, {0, 3.4f, 0}, 0.065f, 0.050f, kTimber * 0.95f, 8);
    ball(b, {0, 3.44f, 0}, vec3(0.075f), b.c.gold, 1);
    ring(b, {0, 3.25f, 0}, kUp, 0.06f, 0.014f, kIron * 1.6f, 12);
    lathe(b, {0, -0.3f, 0}, {{0.26f, 0.0f}, {0.30f, 0.42f}, {0.33f, 0.44f}, {0.33f, 0.52f}, {0.27f, 0.52f}}, kTimber * 1.1f, 12); // a tub of flowers at its foot
    blossoms(b, {0, 0.30f, 0}, 0.27f, 16, 0.055f);
}
void meshStringLights(MeshBuilder& builder) { // 8 m along +Z, hung at both ends
    Town b(builder);
    std::vector<vec3> line;
    for (int i = 0; i <= 20; ++i) line.push_back(hanging(static_cast<float>(i) / 20.0f, 8.0f, 0.55f));
    b.tube(line, std::vector<float>(line.size(), 0.010f), 4, [](int, int) { return kIron; }, kStd);
    for (int i = 0; i < 13; ++i) {
        const vec3 p = hanging((static_cast<float>(i) + 0.5f) / 13.0f, 8.0f, 0.55f);
        rod(b, p, p - kUp * 0.09f, 0.014f, 0.020f, kIron, 5);
        const vec3 glass = i % 3 == 1 ? vec3(0.92f, 0.36f, 0.12f) : vec3(1.0f, 0.62f, 0.26f);
        b.sphere(p - kUp * 0.15f, {0.060f, 0.072f, 0.060f}, 1, [&](vec3) { return glass; }, MeshMaterial::Lamp);
    }
}
void meshBuntingLine(MeshBuilder& builder) { // 8 m along +Z
    Town b(builder);
    bunting(b, {0, 0, 0}, {0, 0, 8.0f}, 0.45f, 26, 0.26f);
}
void meshMarketStall(MeshBuilder& builder, int variant) {
    Town b(builder);
    const vec3 stripe = variant ? kIndigo : kMadder;
    for (const float x : {-1.15f, 1.15f}) {
        b.box({x, 1.15f, 0.55f}, {0.045f, 1.20f, 0.045f}, kTimber, kStd);
        b.box({x, 1.32f, -0.55f}, {0.045f, 1.37f, 0.045f}, kTimber, kStd);
        rod(b, {x, 1.75f, 0.55f}, {x, 2.05f, -0.50f}, 0.022f, 0.022f, kOld);
    }
    // Counter with a sloping display
    for (int i = 0; i < 4; ++i) b.box({0, 0.84f, 0.10f + 0.16f * static_cast<float>(i)}, {1.22f, 0.022f, 0.075f}, jitterColor(b.rng(), kTimber * 1.2f, 0.1f), kStd);
    for (int i = 0; i < 11; ++i) b.box({-1.10f + 0.22f * static_cast<float>(i), 0.42f, 0.62f}, {0.10f, 0.40f, 0.014f}, jitterColor(b.rng(), kTimber, 0.12f), kStd);
    for (int i = 0; i < 4; ++i) crateOf(b, {-0.87f + 0.58f * static_cast<float>(i), 0.865f, 0.36f}, 0.0f, variant ? (i % 2 ? 2 : 3) : i % 2 ? 1 : i / 2 * 4);
    b.box({0, 1.05f, -0.52f}, {1.12f, 0.022f, 0.14f}, kTimber * 1.1f, kStd); // shelf behind
    for (int i = 0; i < 6; ++i) lathe(b, {-0.9f + 0.36f * static_cast<float>(i), 1.072f, -0.52f}, {{0.055f, 0.0f}, {0.08f, 0.05f}, {0.07f, 0.16f}, {0.045f, 0.20f}, {0.055f, 0.22f}}, i % 2 ? kIndigo * 2.0f : vec3(0.40f, 0.17f, 0.10f), 10);
    // Striped awning with a scalloped edge
    constexpr int kStripes = 10;
    for (int i = 0; i < kStripes; ++i) {
        const float x0 = -1.35f + 2.7f * static_cast<float>(i) / kStripes, x1 = x0 + 2.7f / kStripes;
        const vec3 cloth = i % 2 ? kCloth : stripe;
        auto at = [](float x, float v) { return vec3(x, 2.68f - 0.55f * v - 0.10f * std::sin(v * kPi), -0.72f + 1.70f * v); };
        for (int k = 0; k < 4; ++k) {
            const float v0 = static_cast<float>(k) / 4.0f, v1 = static_cast<float>(k + 1) / 4.0f;
            b.flatQuad(at(x0, v0), at(x0, v1), at(x1, v1), at(x1, v0), cloth, kStd);
            b.flatQuad(at(x1, v0) - kUp * 0.012f, at(x1, v1) - kUp * 0.012f, at(x0, v1) - kUp * 0.012f, at(x0, v0) - kUp * 0.012f, cloth * 0.75f, kStd);
        }
        const vec3 a = at(x0, 1.0f), c = at(x1, 1.0f), m = 0.5f * (a + c) - kUp * 0.22f, q = a - kUp * 0.11f, r = c - kUp * 0.11f;
        for (const float s : {1.0f, -1.0f}) {
            const vec3 o{0, 0, 0.004f * s};
            if (s > 0) b.flatQuad(a + o, q + o, r + o, c + o, cloth, kStd), b.flatTri(q + o, m + o, r + o, cloth, kStd);
            else b.flatQuad(c + o, r + o, q + o, a + o, cloth, kStd), b.flatTri(r + o, m + o, q + o, cloth, kStd);
        }
    }
    shipLantern(b, {0.0f, 1.93f, 0.55f}, 0.9f);
    rod(b, {-1.15f, 2.22f, 0.55f}, {1.15f, 2.22f, 0.55f}, 0.024f, 0.024f, kOld);
    lathe(b, {1.62f, 0, 0.25f}, {{0.22f, 0.0f}, {0.27f, 0.25f}, {0.28f, 0.34f}, {0.24f, 0.34f}}, {0.42f, 0.30f, 0.14f}, 14); // a basket beside it
    for (int i = 0; i < 9; ++i) ball(b, vec3(1.62f, 0.36f, 0.25f) + aroundY(2.4f * static_cast<float>(i), 0.055f * std::sqrt(static_cast<float>(i))), vec3(0.075f), variant ? vec3(0.42f, 0.26f, 0.13f) : vec3(0.47f, 0.18f, 0.03f), 1);
}
void meshTownBench(MeshBuilder& builder) {
    Town b(builder);
    for (const float z : {-0.10f, 0.05f, 0.20f}) b.box({0, 0.45f, z}, {0.80f, 0.024f, 0.066f}, jitterColor(b.rng(), kTimber * 1.15f, 0.08f), kStd);
    for (const float y : {0.68f, 0.85f}) b.box({0, y, -0.22f - 0.05f * (y - 0.6f)}, {0.80f, 0.066f, 0.020f}, jitterColor(b.rng(), kTimber * 1.15f, 0.08f), kStd);
    for (const float x : {-0.66f, 0.66f}) {
        b.box({x, 0.20f, 0.19f}, {0.04f, 0.24f, 0.04f}, kOld, kStd);
        b.box({x, 0.45f, -0.22f}, {0.04f, 0.49f, 0.04f}, kOld, kStd);
        b.box({x, 0.62f, -0.02f}, {0.045f, 0.022f, 0.24f}, kOld * 1.2f, kStd);
    }
}
void meshFlowerBed(MeshBuilder& builder) { // 2 m along X, with a low border
    Town b(builder);
    b.box({0, 0.06f, 0}, {1.0f, 0.10f, 0.32f}, kEarth, kStd);
    for (int i = 0; i < 9; ++i)
        for (const float s : {-1.0f, 1.0f}) b.sphere({-1.0f + 0.25f * static_cast<float>(i), 0.08f, s * 0.36f}, {0.13f, 0.11f, 0.08f}, 1, [&](vec3) { return vec3(0.31f, 0.29f, 0.25f); }, kStd, nullptr, true);
    for (int i = 0; i < 12; ++i) {
        const vec3 p{-0.88f + 0.16f * static_cast<float>(i), 0.20f, b.rng().range(-0.16f, 0.16f)};
        if (i % 4 == 1) { // hollyhocks
            for (int k = 0; k < 6; ++k) ball(b, p + vec3(0, 0.12f + 0.11f * static_cast<float>(k), 0), vec3(0.060f - 0.005f * static_cast<float>(k)), k < 2 ? kLeaf : i % 8 == 1 ? vec3(0.46f, 0.13f, 0.12f) : vec3(0.52f, 0.36f, 0.13f), 1);
            rod(b, p - kUp * 0.1f, p + kUp * 0.7f, 0.014f, 0.010f, kLeaf * 0.8f, 5);
        } else blossoms(b, p, 0.17f, 6, 0.055f);
    }
}
void meshVegetables(MeshBuilder& builder) { // a kitchen garden, 3 x 2 m
    Town b(builder);
    b.box({0, -0.23f, 0}, {1.42f, 0.25f, 0.93f}, kEarth * 0.9f, kStd); // the ground may slope
    for (int row = 0; row < 4; ++row) {
        const float z = -0.75f + 0.5f * static_cast<float>(row);
        b.sphere({0, 0.0f, z}, {1.45f, 0.16f, 0.20f}, 2, [](vec3 d) { return kEarth * (0.8f + 0.4f * d.y); }, kStd, nullptr, true);
        for (int i = 0; i < 7; ++i) {
            const vec3 p{-1.15f + 0.38f * static_cast<float>(i), 0.13f, z};
            if (row == 0) { // cabbages
                for (int k = 0; k < 5; ++k) ball(b, p + aroundY(1.257f * static_cast<float>(k), 0.075f, 0.03f), {0.085f, 0.055f, 0.085f}, kLeaf * 0.9f, 1);
                ball(b, p + kUp * 0.07f, vec3(0.085f), kLeaf * 1.6f, 1);
            } else if (row == 1) { // carrots
                for (int k = 0; k < 5; ++k) b.cone(p, p + aroundY(1.257f * static_cast<float>(k), 0.09f, 0.26f), 0.018f, 4, kLeaf * 1.2f, kStd);
                ball(b, p, {0.035f, 0.045f, 0.035f}, {0.55f, 0.20f, 0.03f}, 1);
            } else if (row == 2) { // beans up their sticks
                rod(b, p - kUp * 0.1f, p + vec3(0, 1.0f, 0.06f), 0.013f, 0.010f, kTimber, 5);
                for (int k = 0; k < 7; ++k) ball(b, p + vec3(0, 0.1f + 0.12f * static_cast<float>(k), 0.03f) + aroundY(2.4f * static_cast<float>(k), 0.05f), {0.07f, 0.045f, 0.06f}, kLeaf * b.rng().range(0.8f, 1.3f), 0);
            } else if (i % 2 == 0) { // pumpkins
                for (int k = 0; k < 7; ++k) ball(b, p + aroundY(0.9f * static_cast<float>(k), 0.075f, 0.09f), {0.085f, 0.105f, 0.085f}, {0.50f, 0.20f, 0.035f}, 1);
                rod(b, p + kUp * 0.17f, p + vec3(0.02f, 0.25f, 0), 0.018f, 0.012f, kLeaf * 0.6f, 5);
            } else ball(b, p + kUp * 0.03f, {0.17f, 0.05f, 0.15f}, kLeaf, 1);
        }
    }
    // Scarecrow
    rod(b, {1.25f, -0.2f, -1.0f}, {1.25f, 1.55f, -1.0f}, 0.03f, 0.03f, kOld);
    rod(b, {0.80f, 1.12f, -1.0f}, {1.70f, 1.12f, -1.0f}, 0.022f, 0.022f, kOld);
    lathe(b, {1.25f, 0.62f, -1.0f}, {{0.23f, 0.0f}, {0.17f, 0.35f}, {0.14f, 0.55f}, {0.06f, 0.60f}}, kMadder * 1.2f, 10);
    for (const float s : {-1.0f, 1.0f}) rod(b, {1.25f + s * 0.08f, 1.12f, -1.0f}, {1.25f + s * 0.40f, 1.11f, -1.0f}, 0.075f, 0.065f, kMadder * 1.2f, 8);
    ball(b, {1.25f, 1.40f, -1.0f}, vec3(0.13f), {0.52f, 0.40f, 0.21f});
    lathe(b, {1.25f, 1.47f, -1.0f}, {{0.25f, 0.0f}, {0.24f, 0.015f}, {0.12f, 0.03f}, {0.06f, 0.20f}}, {0.44f, 0.32f, 0.13f}, 12);
}
void meshPierDeck(MeshBuilder& builder) { // 4 m of a grand pier, 7.5 m wide
    Town b(builder);
    for (int i = 0; i < 14; ++i)
        for (const float s : {-1.0f, 1.0f}) { // planks laid across in two lengths
            const float joint = i % 2 ? 0.55f : -0.55f;
            const float from = s < 0.0f ? -3.75f : joint, to = s < 0.0f ? joint : 3.75f;
            b.box({0.5f * (from + to), -0.05f, -2.0f + 4.0f * (static_cast<float>(i) + 0.5f) / 14.0f}, {0.5f * (to - from) - 0.008f, 0.045f, 0.132f}, jitterColor(b.rng(), kTimber * 1.12f, 0.16f), kStd);
        }
    for (const float s : {-1.0f, 1.0f}) {
        b.box({s * 3.68f, 0.05f, 0}, {0.07f, 0.055f, 2.0f}, kOld, kStd); // kerb
        b.box({s * 3.45f, -0.22f, 0}, {0.10f, 0.13f, 2.0f}, kOld, kStd);
        b.box({s * 1.2f, -0.22f, 0}, {0.10f, 0.13f, 2.0f}, kOld, kStd);
        b.tube({{s * 3.62f, -9.0f, 0}, {s * 3.62f, -2.0f, 0}, {s * 3.62f, 0.42f, 0}}, {0.20f, 0.19f, 0.17f}, 9, [&](int, int k) { return kOld * (k % 2 ? 0.88f : 1.08f); }, kStd);
        b.tube({{s * 1.2f, -9.0f, 0}, {s * 1.2f, -0.3f, 0}}, {0.18f, 0.16f}, 8, [&](int, int k) { return kOld * (k % 2 ? 0.8f : 1.0f); }, kStd);
        for (int i = 0; i < 3; ++i) ring(b, {s * 3.62f, 0.18f + 0.045f * static_cast<float>(i), 0}, kUp, 0.185f, 0.022f, kRope, 12); // rope round the heads of the piles
        rod(b, {s * 3.62f, -2.6f, 0}, {s * 1.2f, -0.4f, 0}, 0.07f, 0.07f, kOld * 0.9f, 6);
    }
    b.box({0, -0.42f, 0}, {3.6f, 0.09f, 0.10f}, kOld * 0.9f, kStd);
}
void meshPierGate(MeshBuilder& builder) { // an arch over a grand pier, name board to the land (-Z)
    Town b(builder);
    for (const float s : {-1.0f, 1.0f}) {
        const float x = s * 3.98f;
        b.box({x, 1.2f, 0}, {0.17f, 2.6f, 0.17f}, kTimber, kStd);
        b.box({x, -0.05f, 0}, {0.25f, 0.42f, 0.25f}, kOld, kStd);
        b.box({x, 3.72f, 0}, {0.26f, 0.05f, 0.26f}, kOld, kStd);
        rod(b, {x, 2.5f, 0}, {x - s * 1.15f, 3.55f, 0}, 0.075f, 0.075f, kOld, 7);
        b.cone({x, 3.77f, 0}, {x, 4.25f, 0}, 0.20f, 4, kMadder * 1.2f, kStd, true);
        ball(b, {x, 4.29f, 0}, vec3(0.07f), b.c.gold, 1);
        for (const float z : {-1.0f, 1.0f}) { // lanterns on both sides
            const vec3 hook{x - s * 0.95f, 2.98f, z * 0.24f};
            rod(b, hook + kUp * 0.20f, hook + kUp * 0.42f, 0.012f, 0.012f, kIron, 5);
            b.box(hook, {0.10f, 0.15f, 0.10f}, {1.0f, 0.72f, 0.38f}, MeshMaterial::Lamp);
            b.box(hook + kUp * 0.175f, {0.13f, 0.025f, 0.13f}, kIron, kStd);
            b.box(hook - kUp * 0.165f, {0.13f, 0.020f, 0.13f}, kIron, kStd);
        }
    }
    b.box({0, 3.55f, 0}, {4.15f, 0.13f, 0.12f}, kTimber * 1.05f, kStd);
    for (int i = 0; i < 12; ++i) { // a shingled roof over the beam
        const float x = -4.05f + 8.1f * (static_cast<float>(i) + 0.5f) / 12.0f;
        for (const float z : {-1.0f, 1.0f}) b.box({x, 3.92f, z * 0.24f}, {0.335f, 0.022f, 0.34f}, jitterColor(b.rng(), kOld * 1.25f, 0.18f), kStd, {1, 0, 0}, {0, 1.0f, z * 0.62f});
    }
    b.box({0, 4.09f, 0}, {4.15f, 0.04f, 0.06f}, kOld, kStd);
    b.box({0, 3.12f, 0}, {1.55f, 0.30f, 0.05f}, kIndigo * 1.5f, kStd); // the board, with an anchor
    for (const float z : {-1.0f, 1.0f}) {
        b.box({0, 3.12f, z * 0.055f}, {1.44f, 0.235f, 0.008f}, kIndigo * 1.1f, kStd);
        const float f = z * 0.075f;
        rod(b, {0, 2.94f, f}, {0, 3.30f, f}, 0.018f, 0.018f, b.c.gold, 6);
        rod(b, {-0.09f, 3.24f, f}, {0.09f, 3.24f, f}, 0.014f, 0.014f, b.c.gold, 6);
        rod(b, {0, 2.94f, f}, {-0.13f, 3.03f, f}, 0.018f, 0.010f, b.c.gold, 6);
        rod(b, {0, 2.94f, f}, {0.13f, 3.03f, f}, 0.018f, 0.010f, b.c.gold, 6);
        for (const float s : {-1.0f, 1.0f})
            for (int k = 0; k < 6; ++k) b.box({s * (0.40f + 0.17f * static_cast<float>(k)), 3.12f, f}, {0.045f, 0.06f + 0.022f * static_cast<float>((k * 5 + 1) % 3), 0.006f}, kCloth, kStd); // painted letters
    }
    for (const float s : {-1.0f, 1.0f}) rod(b, {s * 1.35f, 3.40f, 0}, {s * 1.35f, 3.46f, 0}, 0.02f, 0.02f, kIron, 5);
    bunting(b, {-3.7f, 3.38f, 0.16f}, {3.7f, 3.38f, 0.16f}, 0.25f, 22, 0.20f);
}
void meshHarbourCrane(MeshBuilder& builder) { // its jib reaches out along +Z, a bale on the hook
    Town b(builder);
    b.box({0, 0.12f, 0}, {0.62f, 0.12f, 0.62f}, kOld, kStd);
    b.tube({{0, 0.2f, 0}, {0, 3.3f, 0}}, {0.21f, 0.17f}, 10, [&](int, int k) { return kTimber * (k % 2 ? 0.92f : 1.08f); }, kStd);
    for (const float s : {-1.0f, 1.0f}) rod(b, {s * 0.52f, 0.22f, 0}, {0, 1.35f, 0}, 0.07f, 0.06f, kOld, 6), rod(b, {0, 0.22f, s * 0.52f}, {0, 1.35f, 0}, 0.07f, 0.06f, kOld, 6);
    ring(b, {0, 1.55f, 0}, kUp, 0.215f, 0.035f, kIron, 14);
    ring(b, {0, 3.0f, 0}, kUp, 0.20f, 0.035f, kIron, 14);
    const vec3 tip{0, 4.35f, 2.9f};
    rod(b, {0, 1.75f, 0.12f}, tip, 0.095f, 0.070f, kTimber * 1.05f, 8);
    rod(b, {0, 3.25f, 0}, tip, 0.020f, 0.020f, kRope, 5);
    rod(b, {0, 3.25f, 0}, {0, 1.0f, -0.62f}, 0.020f, 0.020f, kRope, 5);
    for (const float s : {-1.0f, 1.0f}) b.box({s * 0.30f, 0.95f, -0.62f}, {0.035f, 0.32f, 0.10f}, kOld, kStd); // winch
    b.tube({{-0.34f, 1.0f, -0.62f}, {0.34f, 1.0f, -0.62f}}, {0.13f, 0.13f}, 10, [&](int, int) { return kRope; }, kStd);
    b.box({0.42f, 1.0f, -0.62f}, {0.02f, 0.26f, 0.03f}, kIron, kStd);
    rod(b, {0.44f, 1.24f, -0.62f}, {0.60f, 1.24f, -0.62f}, 0.025f, 0.025f, kTimber, 6);
    const vec3 load{0, 1.75f, 2.9f};
    rod(b, tip, load + kUp * 0.95f, 0.016f, 0.016f, kRope, 5);
    ball(b, load + kUp * 0.92f, {0.07f, 0.10f, 0.05f}, kIron, 1);
    for (const float x : {-1.0f, 1.0f})
        for (const float z : {-1.0f, 1.0f}) rod(b, load + kUp * 0.88f, load + vec3(x * 0.36f, 0.30f, z * 0.26f), 0.012f, 0.012f, kRope, 5);
    b.box(load, {0.38f, 0.30f, 0.28f}, kCloth * 0.9f, kStd);
    for (const float x : {-0.2f, 0.2f}) b.box(load + vec3(x, 0, 0), {0.025f, 0.308f, 0.288f}, kRope * 0.8f, kStd);
}
void meshSignPost(MeshBuilder& builder) {
    Town b(builder);
    rod(b, {0, -0.4f, 0}, {0, 2.25f, 0}, 0.065f, 0.055f, kTimber, 8);
    b.cone({0, 2.25f, 0}, {0, 2.38f, 0}, 0.09f, 8, kOld, kStd, true);
    int i = 0;
    for (const float yaw : {0.2f, 2.5f, -1.4f}) {
        const uint32_t first = b.vertexCount();
        const vec3 paint = i == 0 ? kIndigo * 1.6f : i == 1 ? kMadder * 1.2f : vec3(0.13f, 0.17f, 0.08f);
        b.box({0, 0, 0.42f}, {0.018f, 0.095f, 0.36f}, paint, kStd);
        b.cone({0, 0, 0.78f}, {0, 0, 0.94f}, 0.095f, 4, paint, kStd);
        for (int k = 0; k < 5; ++k) for (const float s : {-1.0f, 1.0f}) b.box({s * 0.019f, 0.0f, 0.18f + 0.115f * static_cast<float>(k)}, {0.002f, 0.030f + 0.012f * static_cast<float>((k * 7 + i) % 3), 0.022f}, kCloth, kStd); // painted letters
        b.place(first, {0, 2.02f - 0.25f * static_cast<float>(i++), 0}, yaw);
    }
    blossoms(b, {0.16f, 0.06f, 0.12f}, 0.17f, 7, 0.05f);
}
void meshPavingStones(MeshBuilder& builder) { // 1.5 m of garden path along Z
    Town b(builder);
    for (int i = 0; i < 7; ++i) {
        const vec3 p{(i % 2 ? 0.27f : -0.27f) + b.rng().range(-0.07f, 0.07f), -0.01f, -0.68f + 0.225f * static_cast<float>(i)};
        const vec3 stone = jitterColor(b.rng(), {0.33f, 0.305f, 0.26f}, 0.16f);
        b.tube({p - kUp * 0.28f, p, p + kUp * 0.045f}, {0.27f, 0.265f, 0.235f}, 7, [&](int, int) { return stone; }, kStd);
    }
}
void meshLaundry(MeshBuilder& builder) {
    Town b(builder);
    for (const float x : {-1.9f, 1.9f}) { rod(b, {x, -0.4f, 0}, {x, 2.05f, 0}, 0.05f, 0.045f, kTimber, 7); rod(b, {x, 1.95f, -0.3f}, {x, 1.95f, 0.3f}, 0.028f, 0.028f, kTimber); }
    auto at = [](float x) { return vec3(x, 1.95f - 0.16f * (1.0f - x * x / 3.61f), 0.0f); };
    std::vector<vec3> line;
    for (int i = 0; i <= 12; ++i) line.push_back(at(-1.9f + 3.8f * static_cast<float>(i) / 12.0f));
    b.tube(line, std::vector<float>(line.size(), 0.008f), 4, [](int, int) { return kRope; }, kStd);
    struct Wash { float x, w, h; vec3 color; };
    const std::array<Wash, 6> wash{{{-1.55f, 0.24f, 0.52f, kCloth}, {-0.95f, 0.30f, 0.95f, kIndigo * 2.2f}, {-0.32f, 0.22f, 0.45f, kMadder * 1.4f}, {0.28f, 0.33f, 1.0f, kCloth * 0.92f}, {0.92f, 0.20f, 0.40f, {0.42f, 0.29f, 0.10f}}, {1.45f, 0.24f, 0.60f, kIndigo * 1.6f}}};
    for (const Wash& w : wash) {
        const uint32_t first = b.vertexCount();
        for (int i = 0; i < 4; ++i)
            for (int k = 0; k < 4; ++k) {
                auto p = [&](int u, int v) { const float a = static_cast<float>(u) / 4.0f, c = static_cast<float>(v) / 4.0f; return vec3(w.x + w.w * (2.0f * a - 1.0f), at(w.x).y - w.h * c, 0.035f * std::sin(a * 9.0f + w.x * 5.0f) * (0.4f + c)); };
                const vec3 q = p(i, k), r = p(i, k + 1), s = p(i + 1, k + 1), t = p(i + 1, k), o{0, 0, 0.004f};
                b.flatQuad(q + o, r + o, s + o, t + o, w.color * (i % 2 ? 0.93f : 1.0f), MeshMaterial::Foliage);
            }
        b.setSway(first, [&](vec3 p) { return std::max(at(w.x).y - p.y, 0.0f) * 0.9f; });
        for (const float s : {-0.8f, 0.8f}) b.box(at(w.x + s * w.w) + vec3(0, 0.0f, 0), {0.012f, 0.04f, 0.018f}, kTimber * 1.4f, kStd);
    }
    lathe(b, {0.6f, 0, 0.55f}, {{0.24f, 0.0f}, {0.30f, 0.26f}, {0.31f, 0.28f}, {0.27f, 0.28f}}, {0.42f, 0.30f, 0.14f}, 14);
    cushion(b, {0.6f, 0.30f, 0.55f}, {0.22f, 0.08f, 0.20f}, kCloth, 3.0f, 2);
}
void meshWoodPile(MeshBuilder& builder) {
    Town b(builder);
    for (const float x : {-1.0f, 1.0f}) b.box({x, 0.62f, 0}, {0.045f, 0.75f, 0.045f}, kOld, kStd);
    for (int row = 0; row < 6; ++row)
        for (int i = 0; i < 11 - row % 2; ++i) {
            const float x = -0.87f + 0.174f * static_cast<float>(i) + 0.087f * static_cast<float>(row % 2), y = 0.08f + 0.155f * static_cast<float>(row), r = b.rng().range(0.072f, 0.086f), z = b.rng().range(-0.03f, 0.03f);
            b.tube({{x, y, z - 0.24f}, {x, y, z + 0.24f}}, {r, r}, 7, [&](int, int k) { return kOld * (k % 2 ? 0.75f : 0.95f); }, kStd, false);
            for (const float s : {-1.0f, 1.0f}) disc(b, {x, y, z + s * 0.24f}, {0, 0, s}, 0.0f, r, vec3(0.50f, 0.31f, 0.18f) * b.rng().range(0.85f, 1.1f), kStd, 7);
        }
    for (int i = 0; i < 5; ++i) b.box({0, 1.36f + 0.055f * static_cast<float>(i), 0.40f - 0.18f * static_cast<float>(i)}, {1.2f, 0.018f, 0.11f}, jitterColor(b.rng(), kTimber, 0.1f), kStd, {1, 0, 0}, {0, 1, 0.3f});
    for (const float x : {-1.0f, 1.0f}) b.box({x, 1.45f, -0.05f}, {0.03f, 0.03f, 0.42f}, kOld, kStd, {1, 0, 0}, {0, 1, 0.3f});
    // Chopping block and axe
    rod(b, {1.55f, 0, 0.3f}, {1.55f, 0.42f, 0.3f}, 0.23f, 0.21f, kOld * 1.1f, 11);
    disc(b, {1.55f, 0.425f, 0.3f}, kUp, 0.0f, 0.205f, vec3(0.50f, 0.31f, 0.18f), kStd, 11);
    rod(b, {1.52f, 0.46f, 0.3f}, {1.20f, 0.95f, 0.28f}, 0.020f, 0.017f, kTimber * 1.3f);
    b.box({1.53f, 0.48f, 0.3f}, {0.05f, 0.10f, 0.018f}, b.c.steel, kStd, {0.84f, 0.54f, 0});
}
void meshCart(MeshBuilder& builder) { // with hay and sacks, resting on its shafts
    Town b(builder);
    for (int i = 0; i < 6; ++i) b.box({-0.60f + 0.24f * static_cast<float>(i), 0.72f, 0}, {0.112f, 0.025f, 0.95f}, jitterColor(b.rng(), kTimber, 0.1f), kStd, {1, 0, 0}, {0, 1, 0.10f});
    for (const float s : {-1.0f, 1.0f}) {
        for (const float y : {0.86f, 1.04f}) b.box({s * 0.72f, y, 0}, {0.020f, 0.066f, 0.95f}, jitterColor(b.rng(), kIndigo * 1.9f, 0.08f), kStd, {1, 0, 0}, {0, 1, 0.10f});
        rod(b, {s * 0.50f, 0.62f, 0.8f}, {s * 0.36f, 0.10f, 2.15f}, 0.040f, 0.032f, kTimber);
        const vec3 hub{s * 0.86f, 0.52f, -0.1f};
        ring(b, hub, {1, 0, 0}, 0.50f, 0.045f, kOld * 1.1f, 26);
        for (int k = 0; k < 8; ++k) { const float a = 0.785f * static_cast<float>(k); rod(b, hub, hub + vec3(0, std::sin(a), std::cos(a)) * 0.48f, 0.024f, 0.020f, kTimber, 5); }
        ball(b, hub, {0.10f, 0.085f, 0.085f}, kIron * 2.0f, 1);
    }
    rod(b, {-0.86f, 0.52f, -0.1f}, {0.86f, 0.52f, -0.1f}, 0.035f, 0.035f, kOld);
    for (int i = 0; i < 9; ++i) ball(b, {b.rng().range(-0.42f, 0.42f), 0.93f + 0.07f * static_cast<float>(i % 3), b.rng().range(-0.65f, 0.15f)}, {0.30f, 0.20f, 0.28f}, vec3(0.50f, 0.39f, 0.15f) * b.rng().range(0.85f, 1.1f), 1);
    for (const float x : {-0.28f, 0.26f}) cushion(b, {x, 0.92f, 0.62f}, {0.24f, 0.18f, 0.22f}, vec3(0.44f, 0.35f, 0.22f), 3.0f, 2);
}
void meshSmoke(MeshBuilder& b) { // puffs that climb from the origin (animated in mesh.glsl)
    constexpr int kPuffs = 14;
    for (int i = 0; i < kPuffs; ++i) {
        const uint32_t first = b.vertexCount();
        b.sphere({0, 0, 0}, {0.42f, 0.38f, 0.42f}, 2, [](vec3 d) { return vec3(0.70f, 0.68f, 0.65f) * (0.86f + 0.14f * d.y); }, MeshMaterial::Smoke,
                 [i](vec3 d) { return 1.0f + 0.13f * std::sin(d.x * 5.0f + static_cast<float>(i)) * std::cos(d.z * 4.0f + d.y * 3.0f); });
        b.setSway(first, [i](vec3) { return static_cast<float>(i) / kPuffs; });
    }
}

} // namespace ocean
