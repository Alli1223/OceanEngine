#include "engine/world/Quay.hpp"
#include "engine/world/meshes/Decor.hpp"
#include "engine/world/meshes/Meshes.hpp"

// What stands round a large harbour: the quay wall, cranes, cargo, nets. Seaward is +Z.
namespace ocean {

using namespace decor;

namespace {
const vec3 kTimber{0.36f, 0.220f, 0.128f}, kOld{0.23f, 0.138f, 0.082f}, kCloth{0.62f, 0.55f, 0.42f}, kMadder{0.30f, 0.085f, 0.055f}, kIndigo{0.075f, 0.13f, 0.17f};
const vec3 kStone{0.33f, 0.305f, 0.26f}, kWeed{0.085f, 0.115f, 0.055f};
const vec3 kUp{0, 1, 0};

struct Harbour : Painter {
    explicit Harbour(MeshBuilder& b) : Painter(b, paintOf(HousePaint::Cottage)), first(indexCount()) {}
    ~Harbour() { grainWood(first); }
    Harbour(const Harbour&) = delete;
    Harbour& operator=(const Harbour&) = delete;
    uint32_t first;
};

vec3 wetStone(Rng& rng, float y) { // weed grows up to where the waves reach; y from the top of the quay
    const float weed = std::clamp((-y - kQuayTop + 0.35f) / 0.5f, 0.0f, 0.75f);
    return jitterColor(rng, glm::mix(kStone * 0.88f, kWeed, weed), 0.16f);
}

void crate(Painter& b, vec3 at, vec3 half, float yaw, vec3 wood) { // stands on `at`, with battens
    const uint32_t first = b.vertexCount();
    b.box({0, half.y, 0}, half, jitterColor(b.rng(), wood, 0.12f), kStd);
    for (const float x : {-1.0f, 1.0f})
        for (const float z : {-1.0f, 1.0f}) {
            b.box({x * (half.x - 0.05f), half.y, z * (half.z + 0.012f)}, {0.05f, half.y, 0.014f}, wood * 0.72f, kStd);
            b.box({x * (half.x + 0.012f), half.y, z * (half.z - 0.05f)}, {0.014f, half.y, 0.05f}, wood * 0.72f, kStd);
        }
    for (const float y : {0.06f, 2.0f * half.y - 0.06f})
        for (const float s : {-1.0f, 1.0f}) b.box({0, y, s * (half.z + 0.014f)}, {half.x, 0.045f, 0.014f}, wood * 0.78f, kStd);
    b.place(first, at, yaw);
}

void cask(Painter& b, vec3 at, float size) {
    lathe(b, at, {{0.25f * size, 0.0f}, {0.31f * size, 0.25f * size}, {0.325f * size, 0.43f * size}, {0.31f * size, 0.61f * size}, {0.25f * size, 0.86f * size}, {0.0f, 0.86f * size}}, jitterColor(b.rng(), kTimber, 0.12f), 14);
    for (const float y : {0.14f, 0.30f, 0.56f, 0.72f}) ring(b, at + kUp * (y * size), kUp, (0.30f + 0.02f * (1.0f - std::abs(y - 0.43f) * 3.0f)) * size, 0.014f * size, kIron, 16);
}
} // namespace

void meshQuayWall(MeshBuilder& builder) { // 4 m of it: the face at z = 0, paved as far back as the land
    Harbour b(builder);
    constexpr float kHalf = 2.13f;
    b.box({0, -3.57f, -0.5f * kQuayDepth}, {kHalf, 3.43f, 0.5f * kQuayDepth - 0.02f}, kStone * 0.45f, kStd);
    constexpr int kRows = 8;
    const float deep = (kQuayDepth - 1.0f) / kRows;
    for (int row = 0; row < kRows; ++row) { // flagstones
        const float z = -1.0f - deep * (static_cast<float>(row) + 0.5f);
        for (float x = -kHalf; x < kHalf - 0.01f;) {
            float w = b.rng().range(0.85f, 1.5f);
            if (kHalf - x - w < 0.6f) w = kHalf - x;
            b.box({x + 0.5f * w, -0.09f - b.rng().range(0.0f, 0.010f), z}, {0.5f * w - 0.014f, 0.09f, 0.5f * deep - 0.014f}, jitterColor(b.rng(), kStone, 0.15f), kStd);
            x += w;
        }
    }
    for (const float s : {-1.0f, 1.0f}) b.box({s * 0.5f * kHalf, -0.12f, -0.44f}, {0.5f * kHalf - 0.010f, 0.15f, 0.55f}, jitterColor(b.rng(), kStone * 1.12f, 0.07f), kStd); // coping
    constexpr float kCourse = 0.42f;
    for (int row = 0; row < 8; ++row) { // the face, in courses
        const float y = -0.28f - kCourse * (static_cast<float>(row) + 0.5f);
        for (float x = -kHalf; x < kHalf - 0.01f;) {
            float w = b.rng().range(0.55f, 1.0f);
            if (kHalf - x - w < 0.4f) w = kHalf - x;
            b.box({x + 0.5f * w, y, -0.05f}, {0.5f * w - 0.012f, 0.5f * kCourse - 0.012f, b.rng().range(0.055f, 0.085f)}, wetStone(b.rng(), y), kStd);
            x += w;
        }
    }
    for (const float s : {-1.0f, 1.0f}) { // fenders
        b.box({s * 1.35f, -1.15f, 0.11f}, {0.11f, 1.05f, 0.09f}, kOld, kStd);
        for (const float y : {-0.45f, -1.5f}) b.box({s * 1.35f, y, 0.205f}, {0.15f, 0.03f, 0.012f}, kIron, kStd);
    }
    ring(b, {0, -0.70f, 0.08f}, {0, 0.25f, 1.0f}, 0.13f, 0.022f, kIron, 16);
    ball(b, {0, -0.56f, 0.05f}, vec3(0.05f), kIron, 1);
}

void meshQuayStairs(MeshBuilder& builder) {
    Harbour b(builder);
    for (int i = 0; i < kQuaySteps; ++i) {
        const float top = -kQuayRise * static_cast<float>(i + 1);
        b.box({quayStep(i), 0.5f * (top - 7.0f), 0.5f * kQuayStairs - 0.02f}, {0.5f * kQuayRun, 0.5f * (top + 7.0f), 0.5f * kQuayStairs}, wetStone(b.rng(), top - 0.1f), kStd);
        b.box({quayStep(i), top - 0.04f, 0.5f * kQuayStairs}, {0.5f * kQuayRun + 0.015f, 0.042f, 0.5f * kQuayStairs + 0.02f}, wetStone(b.rng(), top) * 1.12f, kStd);
    }
    // A chain to hold on to
    const auto rail = [](float t) { return vec3(quayStep(0) + (quayStep(kQuaySteps - 1) - quayStep(0)) * t, 0.62f - kQuayRise * kQuaySteps * t, 0.10f); };
    for (const float t : {0.0f, 0.34f, 0.68f}) rod(b, rail(t) - kUp * 0.95f, rail(t), 0.028f, 0.024f, kIron, 7), ball(b, rail(t), vec3(0.045f), kIron, 1);
    for (const float t : {0.0f, 0.34f}) {
        std::vector<vec3> line;
        for (int k = 0; k <= 8; ++k) {
            const float u = static_cast<float>(k) / 8.0f;
            line.push_back(rail(t + 0.34f * u) - kUp * (0.05f + 0.7f * u * (1.0f - u)));
        }
        b.tube(line, std::vector<float>(line.size(), 0.017f), 5, [](int, int) { return kIron; }, kStd);
    }
}

void meshQuayCrane(MeshBuilder& builder) { // worked by somebody walking in the wheel; its jib reaches out over the water
    Harbour b(builder);
    lathe(b, {0, -0.1f, 0}, {{1.0f, 0.0f}, {1.0f, 0.42f}, {0.92f, 0.48f}, {0.0f, 0.48f}}, kStone * 0.95f, 18);
    b.tube({{0, 0.3f, 0}, {0, 5.4f, 0}}, {0.27f, 0.20f}, 12, [&](int, int k) { return kTimber * (k % 2 ? 0.92f : 1.08f); }, kStd);
    for (const float y : {0.75f, 2.9f, 5.1f}) ring(b, {0, y, 0}, kUp, 0.27f - 0.014f * y, 0.045f, kIron, 16);
    // Jib, with its struts and stays
    const vec3 tip{0, 7.0f, 5.9f};
    for (const float x : {-1.0f, 1.0f}) {
        rod(b, {x * 0.24f, 2.7f, 0.15f}, tip + vec3(x * 0.09f, 0, 0), 0.12f, 0.085f, kTimber * 1.05f, 8);
        rod(b, {x * 0.14f, 5.3f, 0}, tip + vec3(x * 0.09f, 0.05f, 0), 0.028f, 0.028f, kRope, 5);
        rod(b, {x * 0.14f, 5.3f, 0}, {x * 0.62f, 0.45f, -2.35f}, 0.028f, 0.028f, kRope, 5);
        rod(b, {x * 0.85f, 0.35f, 0.1f}, {0, 2.3f, 0}, 0.085f, 0.075f, kOld, 7);
    }
    for (int i = 1; i < 6; ++i) {
        const vec3 p = glm::mix(vec3(0, 2.7f, 0.15f), tip, static_cast<float>(i) / 6.0f);
        const float w = std::lerp(0.24f, 0.09f, static_cast<float>(i) / 6.0f);
        rod(b, p - vec3(w, 0, 0), p + vec3(w, 0, 0), 0.05f, 0.05f, kOld, 6);
    }
    rod(b, {0, 4.7f, 0}, glm::mix(vec3(0, 2.7f, 0.15f), tip, 0.62f), 0.08f, 0.07f, kOld, 7);
    // The wheel, in its frame
    const vec3 hub{0, 1.75f, -1.35f};
    for (const float x : {-1.0f, 1.0f}) {
        ring(b, hub + vec3(x * 0.42f, 0, 0), {1, 0, 0}, 1.22f, 0.055f, kTimber, 28);
        for (int i = 0; i < 4; ++i) {
            const float a = kPi * static_cast<float>(i) / 4.0f;
            const vec3 d{0, 1.2f * std::sin(a), 1.2f * std::cos(a)};
            rod(b, hub + vec3(x * 0.42f, 0, 0) - d, hub + vec3(x * 0.42f, 0, 0) + d, 0.035f, 0.035f, kOld, 6);
        }
        rod(b, {x * 0.62f, -0.05f, -2.35f}, {x * 0.62f, hub.y + 0.1f, hub.z}, 0.075f, 0.070f, kOld, 7);
        rod(b, {x * 0.62f, -0.05f, -0.45f}, {x * 0.62f, hub.y + 0.1f, hub.z}, 0.075f, 0.070f, kOld, 7);
    }
    for (int i = 0; i < 22; ++i) { // the boards one treads on
        const float a = 2.0f * kPi * static_cast<float>(i) / 22.0f;
        b.box(hub + vec3(0, 1.20f * std::sin(a), 1.20f * std::cos(a)), {0.42f, 0.018f, 0.15f}, jitterColor(b.rng(), kTimber * 1.1f, 0.12f), kStd, {1, 0, 0}, {0, std::sin(a), std::cos(a)});
    }
    rod(b, hub - vec3(0.70f, 0, 0), hub + vec3(0.70f, 0, 0), 0.085f, 0.085f, kTimber, 10);
    rod(b, hub + vec3(0, 0.09f, 0), {0, 5.25f, -0.1f}, 0.020f, 0.020f, kRope, 5);
    rod(b, {0, 5.25f, -0.1f}, tip, 0.020f, 0.020f, kRope, 5);
    b.cone({0, 5.4f, 0}, {0, 6.15f, 0}, 0.52f, 10, kMadder * 1.1f, kStd, true);
    // On the hook, a net with a crate in it
    const vec3 load{0, 2.35f, tip.z};
    rod(b, tip, load + kUp * 1.45f, 0.020f, 0.020f, kRope, 5);
    ring(b, tip - vec3(0, 0.05f, 0), {1, 0, 0}, 0.13f, 0.045f, kIron, 14);
    ball(b, load + kUp * 1.40f, {0.09f, 0.13f, 0.07f}, kIron, 1);
    crate(b, load - kUp * 0.35f, {0.52f, 0.36f, 0.42f}, 0.4f, kTimber * 1.1f);
    for (int i = 0; i < 8; ++i) {
        const vec3 side = load + kUp * 0.36f + aroundY(kPi * 0.25f * static_cast<float>(i), 0.68f);
        rod(b, load + kUp * 1.35f, side, 0.012f, 0.012f, kRope, 4), rod(b, side, load - kUp * 0.40f, 0.012f, 0.012f, kRope, 4);
    }
}

void meshCargoStack(MeshBuilder& builder) {
    Harbour b(builder);
    crate(b, {-0.95f, -0.05f, -0.25f}, {0.48f, 0.40f, 0.45f}, 0.05f, kTimber);
    crate(b, {0.06f, -0.05f, -0.30f}, {0.46f, 0.34f, 0.42f}, -0.08f, kTimber * 1.15f);
    crate(b, {-0.52f, 0.74f, -0.28f}, {0.42f, 0.30f, 0.38f}, 0.22f, kTimber * 0.9f);
    cask(b, {1.02f, -0.05f, -0.30f}, 1.0f);
    cask(b, {1.08f, -0.05f, 0.42f}, 0.95f);
    for (const vec3 p : {vec3(-1.0f, 0.13f, 0.55f), vec3(-0.35f, 0.13f, 0.60f), vec3(0.35f, 0.13f, 0.50f), vec3(-0.68f, 0.37f, 0.55f)}) { // sacks
        cushion(b, p, {0.36f, 0.16f, 0.24f}, jitterColor(b.rng(), kCloth * 0.85f, 0.12f), 3.0f, 2);
        ring(b, p + vec3(0.31f, 0.02f, 0), {1, 0, 0}, 0.07f, 0.014f, kRope, 10);
    }
    for (int i = 0; i < 4; ++i) ring(b, {0.12f, 0.67f + 0.05f * static_cast<float>(i), -0.30f}, kUp, 0.22f - 0.012f * static_cast<float>(i), 0.028f, kRope, 18); // a coil of rope
}

void meshNetRack(MeshBuilder& builder) { // nets hung up to dry, 3.4 m along X
    Harbour b(builder);
    for (const float x : {-1.65f, 1.65f}) {
        rod(b, {x, -0.5f, 0}, {x, 2.05f, 0}, 0.065f, 0.055f, kOld, 7);
        rod(b, {x, -0.1f, 0.55f}, {x, 1.3f, 0}, 0.045f, 0.040f, kOld, 6);
    }
    rod(b, {-1.95f, 1.95f, 0}, {1.95f, 1.95f, 0}, 0.050f, 0.050f, kTimber, 7);
    const vec3 twine{0.20f, 0.155f, 0.10f};
    const auto net = [](float u, float v) { // over the pole, in folds
        const float drop = 1.35f + 0.22f * std::sin(5.0f * u) + 0.12f * std::sin(11.0f * u);
        return vec3(-1.5f + 3.0f * u, 1.98f - drop * v, 0.07f + 0.09f * std::sin(19.0f * u) * v + 0.10f * v);
    };
    constexpr int kAcross = 17, kDown = 8;
    for (int i = 0; i < kAcross; ++i)
        for (int k = 0; k < kDown; ++k) {
            const auto at = [&](int x, int y) { return net(static_cast<float>(x) / kAcross, static_cast<float>(y) / kDown); };
            rod(b, at(i, k), at(i + 1, k + 1), 0.007f, 0.007f, twine, 3), rod(b, at(i + 1, k), at(i, k + 1), 0.007f, 0.007f, twine, 3);
        }
    for (int i = 0; i <= 9; ++i) ball(b, net(static_cast<float>(i) / 9.0f, 1.0f), vec3(0.060f), i % 3 ? vec3(0.42f, 0.24f, 0.09f) : kMadder * 1.6f, 1); // floats
    for (int i = 0; i < 4; ++i) ring(b, {-1.0f, 0.05f + 0.05f * static_cast<float>(i), 0.45f}, kUp, 0.26f - 0.015f * static_cast<float>(i), 0.030f, kRope, 18);
}

void meshAnchorPile(MeshBuilder& builder) { // an old anchor lying on its chain
    Harbour b(builder);
    const vec3 rust{0.16f, 0.085f, 0.050f};
    for (int i = 0; i < 5; ++i) ring(b, {0.15f, 0.04f + 0.075f * static_cast<float>(i), 0.05f}, kUp, 0.48f - 0.05f * static_cast<float>(i), 0.050f, i % 2 ? kIron : rust, 20);
    const vec3 crown{-0.85f, 0.12f, 0.0f}, head{0.85f, 0.72f, 0.0f};
    rod(b, crown, head, 0.085f, 0.060f, kIron, 8);
    ring(b, head + vec3(0.10f, 0.05f, 0), {0, 0, 1}, 0.12f, 0.028f, kIron, 14);
    rod(b, {0.62f, 0.62f, -0.62f}, {0.62f, 0.62f, 0.62f}, 0.055f, 0.055f, kOld, 7);
    for (const float s : {-1.0f, 1.0f}) {
        rod(b, crown, crown + vec3(0.14f, 0.03f, s * 0.36f), 0.080f, 0.065f, kIron, 7);
        rod(b, crown + vec3(0.14f, 0.03f, s * 0.36f), crown + vec3(0.42f, 0.10f, s * 0.60f), 0.065f, 0.030f, kIron, 7);
        b.box(crown + vec3(0.36f, 0.12f, s * 0.54f), {0.15f, 0.025f, 0.11f}, kIron, kStd, {0.9f, 0.2f, s * 0.5f});
    }
}

void meshPierLadder(MeshBuilder& builder) { // hangs on the edge of a deck at y = 0, down into the water
    Harbour b(builder);
    for (const float x : {-0.27f, 0.27f}) {
        b.tube({{x, -3.5f, 0.13f}, {x, 0.02f, 0.13f}, {x, 0.62f, 0.10f}, {x, 0.78f, -0.04f}, {x, 0.74f, -0.22f}, {x, 0.0f, -0.26f}}, {0.042f, 0.042f, 0.036f, 0.034f, 0.034f, 0.036f}, 8,
               [&](int i, int) { return i ? kTimber * 1.1f : glm::mix(kTimber, kWeed, 0.7f); }, kStd);
        for (const float y : {-0.10f, -1.95f}) b.box({x, y, 0.06f}, {0.055f, 0.035f, 0.10f}, kIron, kStd);
    }
    for (int i = 0; i < 12; ++i) {
        const float y = -0.14f - 0.30f * static_cast<float>(i);
        rod(b, {-0.31f, y, 0.13f}, {0.31f, y, 0.13f}, 0.030f, 0.030f, y < -1.9f ? glm::mix(kTimber, kWeed, 0.6f) : kTimber * 1.25f, 7);
    }
}

void meshPierSteps(MeshBuilder& builder) { // from the beach up to the end of a pier at y = 0, which lies towards +Z
    Harbour b(builder);
    for (int i = 0; i < kPierSteps; ++i) {
        const float y = -kPierStepRise * static_cast<float>(i + 1), z = -kPierStepRun * (static_cast<float>(i) + 0.5f);
        b.box({0, y - 0.035f, z}, {1.12f, 0.035f, 0.5f * kPierStepRun + 0.02f}, jitterColor(b.rng(), kTimber * 1.1f, 0.14f), kStd);
        b.box({0, y - 0.13f, z + 0.5f * kPierStepRun - 0.03f}, {1.05f, 0.10f, 0.02f}, kOld * 0.9f, kStd);
    }
    const vec3 foot{0, -kPierStepRise * kPierSteps, -kPierStepRun * kPierSteps};
    for (const float x : {-1.14f, 1.14f}) {
        b.box(0.5f * foot + vec3(x, -0.16f, 0), {0.05f, 0.14f, 0.5f * glm::length(foot) + 0.1f}, kOld, kStd, {1, 0, 0}, {0, foot.z, -foot.y});
        for (const float t : {0.12f, 0.9f}) b.box(foot * t + vec3(x, 0.05f, 0), {0.06f, 0.95f, 0.06f}, kOld, kStd);
        rod(b, foot * 0.05f + vec3(x, 0.98f, 0), foot * 0.97f + vec3(x, 0.98f, 0), 0.04f, 0.04f, kTimber, 7);
    }
}

void meshHarbourBeacon(MeshBuilder& builder) { // at the ends of the quay, to find the way in by night
    Harbour b(builder);
    lathe(b, {0, -0.4f, 0}, {{1.30f, 0.0f}, {1.30f, 0.62f}, {1.05f, 0.72f}, {0.94f, 2.0f}}, kStone * 1.05f, 18);
    lathe(b, {0, 1.6f, 0}, {{0.94f, 0.0f}, {0.86f, 1.0f}}, kMadder * 1.35f, 18);
    lathe(b, {0, 2.6f, 0}, {{0.86f, 0.0f}, {0.78f, 1.0f}, {1.05f, 1.12f}, {1.05f, 1.24f}, {0.0f, 1.24f}}, kWhite * 0.92f, 18);
    b.box({0, 0.98f, 1.0f}, {0.36f, 0.78f, 0.06f}, kIndigo * 1.6f, kStd);
    b.box({0, 1.80f, 1.0f}, {0.44f, 0.07f, 0.09f}, kStone * 1.1f, kStd);
    for (int i = 0; i < 10; ++i) {
        const vec3 p = vec3(0, 3.84f, 0) + aroundY(2.0f * kPi * static_cast<float>(i) / 10.0f, 0.98f);
        rod(b, p, p + kUp * 0.5f, 0.016f, 0.016f, kIron, 5);
    }
    ring(b, {0, 4.34f, 0}, kUp, 0.98f, 0.022f, kIron, 24);
    lathe(b, {0, 3.84f, 0}, {{0.40f, 0.0f}, {0.40f, 0.85f}, {0.0f, 0.85f}}, {1.0f, 0.62f, 0.26f}, 10, MeshMaterial::Lamp);
    for (int i = 0; i < 5; ++i) {
        const vec3 p = vec3(0, 3.84f, 0) + aroundY(2.0f * kPi * static_cast<float>(i) / 5.0f, 0.44f);
        rod(b, p, p + kUp * 0.88f, 0.025f, 0.025f, kIron, 5);
    }
    b.cone({0, 4.70f, 0}, {0, 5.35f, 0}, 0.66f, 12, kMadder * 1.2f, kStd, true);
    ball(b, {0, 5.40f, 0}, vec3(0.08f), b.c.gold, 1);
}

} // namespace ocean
