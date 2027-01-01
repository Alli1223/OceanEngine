#include "engine/homestead/Livestock.hpp"
#include "engine/world/meshes/Loft.hpp"
#include "engine/world/meshes/Meshes.hpp"

// The animals of one's own island, facing +Z, their pens, and what they give.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard;
const vec3 kPine{0.42f, 0.28f, 0.145f}, kOld{0.33f, 0.23f, 0.135f}, kStraw{0.62f, 0.47f, 0.19f}, kDark{0.018f, 0.016f, 0.015f}, kHoof{0.05f, 0.04f, 0.035f}, kPink{0.62f, 0.30f, 0.26f}, kHorn{0.62f, 0.54f, 0.40f};

// Four of them, stepping in diagonal pairs. `at`: of the front right hip; the hind ones are at `back`
void legs(MeshBuilder& b, vec3 at, float back, float r, const std::function<vec3(float height)>& color) {
    for (const float s : {-1.0f, 1.0f})
        for (const float e : {-1.0f, 1.0f}) {
            const vec3 hip{s * at.x, at.y, e > 0.0f ? at.z : back};
            const uint32_t first = b.vertexCount();
            const float knee = e > 0.0f ? 0.010f : -0.045f * at.y / 0.6f;
            loft(b, {{hip + vec3(0, 0.02f, 0), r * 1.9f}, {hip * vec3(1, 0.72f, 1) + vec3(0, 0, 0.4f * knee), r * 1.45f}, {hip * vec3(1, 0.42f, 1) + vec3(0, 0, knee), r * 0.95f}, {hip * vec3(1, 0.13f, 1), r * 0.92f}, {hip * vec3(1, 0.10f, 1) + vec3(0, 0, 0.006f), r * 1.12f}, {hip * vec3(1, 0, 1) + vec3(0, 0, 0.012f), r * 1.2f}},
                 12, 9, [&](vec3 p, float) { return p.y < 0.115f * at.y ? kHoof : color(p.y); }, MeshMaterial::Leg);
            b.setSway(first, [&](vec3 p) { return (s * e > 0 ? 1.0f : -1.0f) * std::max(hip.y - p.y, 0.0f); });
        }
}
void eyes(MeshBuilder& b, vec3 at, float r, vec3 lid) { // sleepy ones, under a lid
    for (const float s : {-1.0f, 1.0f}) {
        const vec3 p{s * at.x, at.y, at.z};
        b.sphere(p, {r * 0.55f, r, r}, 2, [](vec3) { return kDark; }, kStd);
        b.sphere(p + vec3(s * 0.30f * r, 0.34f * r, 0.42f * r), vec3(0.26f * r), 1, [](vec3) { return vec3(0.85f); }, kStd);
        b.sphere(p + vec3(-s * 0.05f * r, 0.42f * r, -0.1f * r), {r * 0.62f, r * 0.80f, r * 1.12f}, 2, [=](vec3) { return lid; }, kStd);
    }
}
void ears(MeshBuilder& b, vec3 root, vec3 tip, float wide, vec3 outer, vec3 inner) { // leaves, hollow at the front
    for (const float s : {-1.0f, 1.0f}) {
        const vec3 a = root * vec3(s, 1, 1), c = tip * vec3(s, 1, 1), way = glm::normalize(c - a);
        const vec3 across = glm::normalize(glm::cross(way, vec3(0, 0, 1)));
        for (const float side : {-1.0f, 1.0f}) {
            const vec3 m = glm::mix(a, c, 0.45f) + side * wide * across + vec3(0, 0, 0.012f), back = glm::mix(a, c, 0.45f) - vec3(0, 0, 0.35f * wide);
            b.flatTri(a, m, c, inner, kStd), b.flatTri(a, c, m, inner, kStd);
            b.flatTri(a, back, m, outer, kStd), b.flatTri(a, m, back, outer, kStd);
            b.flatTri(back, c, m, outer * 0.9f, kStd), b.flatTri(back, m, c, outer * 0.9f, kStd);
        }
    }
}
// Upright posts with rails between them, along X or Z
void rails(MeshBuilder& b, vec3 from, vec3 to, float height, std::initializer_list<float> at, vec3 wood) {
    const vec3 way = to - from;
    const float length = glm::length(way);
    const int spans = std::max(static_cast<int>(std::lround(length / 1.45f)), 1);
    const vec3 dir = way / length;
    for (int i = 0; i <= spans; ++i) {
        const vec3 p = from + way * (static_cast<float>(i) / static_cast<float>(spans));
        const float tall = height + b.rng().range(-0.03f, 0.05f);
        b.box(p + vec3(0, 0.5f * tall - 0.1f, 0), {0.058f, 0.5f * tall + 0.1f, 0.058f}, jitterColor(b.rng(), wood * 0.85f, 0.12f), kStd, dir);
        b.cone(p + vec3(0, tall, 0), p + vec3(0, tall + 0.05f, 0), 0.080f, 4, wood * 1.05f, kStd);
        if (i == spans) break;
        const vec3 q = from + way * (static_cast<float>(i + 1) / static_cast<float>(spans));
        for (const float y : at) {
            const vec3 a = p + vec3(0, y * height + b.rng().range(-0.02f, 0.02f), 0), c = q + vec3(0, y * height + b.rng().range(-0.02f, 0.02f), 0);
            b.box(0.5f * (a + c), {0.5f * glm::length(c - a) + 0.03f, 0.052f, 0.022f}, jitterColor(b.rng(), wood, 0.14f), kStd, c - a);
        }
    }
}
void straw(MeshBuilder& b, vec3 lo, vec3 hi, int count) {
    for (int i = 0; i < count; ++i) {
        const float a = b.rng().range(0.0f, kPi);
        b.box({b.rng().range(lo.x, hi.x), b.rng().range(lo.y, hi.y), b.rng().range(lo.z, hi.z)}, {b.rng().range(0.05f, 0.12f), 0.004f, 0.006f}, jitterColor(b.rng(), kStraw, 0.25f), kStd, {std::cos(a), b.rng().range(-0.2f, 0.2f), std::sin(a)});
    }
}
void gateway(MeshBuilder& b, float from, float to, float z, float height, vec3 wood) { // open, and swung inwards
    const float wide = to - from;
    const vec3 hinge{to - 0.04f, 0.0f, z - 0.05f}, way = glm::normalize(vec3(-0.22f, 0.0f, -1.0f));
    for (const float y : {0.22f, 0.52f, 0.82f}) b.box(hinge + 0.46f * wide * way + vec3(0, y * height, 0), {0.46f * wide, 0.045f, 0.020f}, jitterColor(b.rng(), wood * 1.1f, 0.12f), kStd, way);
    for (const float u : {0.04f, 0.88f}) b.box(hinge + u * wide * way + vec3(0, 0.52f * height, 0), {0.035f, 0.40f * height, 0.028f}, wood, kStd, way);
    const vec3 a = hinge + 0.06f * wide * way + vec3(0, 0.24f * height, 0), c = hinge + 0.86f * wide * way + vec3(0, 0.80f * height, 0);
    b.box(0.5f * (a + c), {0.5f * glm::length(c - a), 0.035f, 0.014f}, wood * 0.9f, kStd, c - a);
}
} // namespace

// --- Goat

void meshGoat(MeshBuilder& b) {
    const vec3 coat{0.60f, 0.54f, 0.44f}, saddle{0.25f, 0.145f, 0.075f};
    const auto hide = [=](vec3 p, float) { return glm::mix(coat, saddle, glm::smoothstep(-0.05f, 0.15f, patches(p, 0.34f, 2.3f)) * glm::smoothstep(0.36f, 0.50f, p.y)); };
    loft(b, {{{0, 0.56f, -0.42f}, 0.03f}, {{0, 0.55f, -0.38f}, 0.12f, 1.1f}, {{0, 0.52f, -0.18f}, 0.175f, 1.08f}, {{0, 0.51f, 0.05f}, 0.185f, 1.06f}, {{0, 0.54f, 0.24f}, 0.155f, 1.15f}, {{0, 0.58f, 0.34f}, 0.09f, 1.1f}, {{0, 0.59f, 0.38f}, 0.02f}}, 26, 18, hide);
    legs(b, {0.095f, 0.44f, 0.24f}, -0.26f, 0.026f, [=](float y) { return y > 0.22f ? coat : saddle; });
    loft(b, {{{0, 0.62f, -0.38f}, 0.030f}, {{0, 0.70f, -0.43f}, 0.040f, 0.6f}, {{0, 0.76f, -0.42f}, 0.006f}}, 6, 8, [=](vec3, float) { return coat * 1.1f; }); // the tail stands up
    b.sphere({0, 0.355f, -0.20f}, {0.070f, 0.062f, 0.080f}, 2, [](vec3) { return kPink; }, kStd);
}
void meshGoatHead(MeshBuilder& b) {
    const vec3 coat{0.60f, 0.54f, 0.44f}, dark{0.25f, 0.145f, 0.075f};
    loft(b, {{{0, -0.03f, -0.06f}, 0.05f}, {{0, 0.0f, 0.02f}, 0.095f, 1.2f}, {{0, 0.11f, 0.12f}, 0.072f, 1.15f}, {{0, 0.22f, 0.19f}, 0.060f, 1.1f}, {{0, 0.27f, 0.22f}, 0.03f}}, 14, 12, [=](vec3, float) { return coat; });
    loft(b, {{{0, 0.265f, 0.13f}, 0.02f}, {{0, 0.268f, 0.16f}, 0.068f, 1.05f}, {{0, 0.255f, 0.23f}, 0.072f, 1.06f}, {{0, 0.215f, 0.33f}, 0.048f, 1.0f}, {{0, 0.185f, 0.40f}, 0.044f, 0.92f}, {{0, 0.175f, 0.435f}, 0.016f}}, 20, 14,
         [=](vec3 p, float u) { return u > 0.93f ? kPink * 0.5f : std::abs(p.x) < 0.022f + 0.02f * u && p.y > 0.2f ? coat * 1.15f : glm::mix(dark, coat, glm::smoothstep(0.30f, 0.40f, p.z)); });
    eyes(b, {0.062f, 0.275f, 0.245f}, 0.019f, dark);
    ears(b, {0.055f, 0.285f, 0.165f}, {0.190f, 0.235f, 0.150f}, 0.030f, dark, kPink * 0.8f);
    for (const float s : {-1.0f, 1.0f}) {
        loft(b, {{{s * 0.028f, 0.315f, 0.185f}, 0.021f}, {{s * 0.040f, 0.395f, 0.155f}, 0.017f}, {{s * 0.058f, 0.445f, 0.085f}, 0.012f}, {{s * 0.075f, 0.455f, 0.015f}, 0.003f}}, 14, 8, [](vec3, float u) { return kHorn * (0.62f + 0.35f * u + (static_cast<int>(u * 14.0f) % 2 ? 0.08f : 0.0f)); });
        b.box({s * 0.017f, 0.187f, 0.432f}, {0.006f, 0.005f, 0.006f}, kDark, kStd);
    }
    loft(b, {{{0, 0.160f, 0.365f}, 0.026f}, {{0, 0.105f, 0.355f}, 0.020f, 0.7f}, {{0, 0.050f, 0.345f}, 0.003f}}, 7, 8, [=](vec3, float) { return coat * 1.12f; }); // the beard
}

// --- Cow

namespace {
const vec3 kCream{0.72f, 0.64f, 0.52f}, kBrown{0.30f, 0.125f, 0.050f};
vec3 cowHide(vec3 p) { return glm::mix(kCream, kBrown, glm::smoothstep(-0.10f, 0.10f, patches(p, 0.52f, 5.1f))); }
} // namespace

void meshCow(MeshBuilder& b) {
    loft(b, {{{0, 0.98f, -0.80f}, 0.05f}, {{0, 0.94f, -0.74f}, 0.22f, 1.05f}, {{0, 0.88f, -0.45f}, 0.31f, 1.08f}, {{0, 0.84f, -0.08f}, 0.345f, 1.02f}, {{0, 0.86f, 0.30f}, 0.315f, 1.08f}, {{0, 0.93f, 0.55f}, 0.22f, 1.18f}, {{0, 0.96f, 0.66f}, 0.05f}}, 36, 22,
         [](vec3 p, float) { return p.y < 0.56f ? kCream : cowHide(p); });
    legs(b, {0.185f, 0.66f, 0.42f}, -0.52f, 0.050f, [](float y) { return y > 0.42f ? cowHide({0.2f, y, 0.3f}) : kCream; });
    b.sphere({0, 0.545f, -0.38f}, {0.155f, 0.115f, 0.175f}, 3, [](vec3) { return kPink; }, kStd);
    for (const float x : {-0.06f, 0.06f})
        for (const float z : {-0.46f, -0.32f}) b.tube({{x, 0.46f, z}, {x, 0.385f, z}}, {0.018f, 0.013f}, 7, [](int, int) { return kPink * 0.85f; }, kStd, true, true);
    loft(b, {{{0, 1.06f, -0.77f}, 0.030f}, {{0, 0.98f, -0.86f}, 0.022f}, {{0, 0.74f, -0.88f}, 0.016f}, {{0, 0.56f, -0.87f}, 0.013f}, {{0, 0.52f, -0.87f}, 0.038f}, {{0, 0.42f, -0.86f}, 0.030f}, {{0, 0.36f, -0.86f}, 0.004f}}, 20, 8, [](vec3 p, float) { return p.y < 0.545f ? kBrown * 0.55f : kCream; });
}
void meshCowHead(MeshBuilder& b) {
    loft(b, {{{0, -0.06f, -0.10f}, 0.10f}, {{0, -0.02f, 0.02f}, 0.205f, 1.22f}, {{0, 0.05f, 0.16f}, 0.150f, 1.25f}, {{0, 0.13f, 0.28f}, 0.115f, 1.2f}, {{0, 0.16f, 0.33f}, 0.05f}}, 16, 16, [](vec3 p, float) { return cowHide(p + vec3(0, 0.95f, 0.52f)); });
    loft(b, {{{0, 0.19f, 0.21f}, 0.04f}, {{0, 0.19f, 0.25f}, 0.118f, 1.05f}, {{0, 0.165f, 0.36f}, 0.125f, 1.06f}, {{0, 0.115f, 0.50f}, 0.090f, 1.0f}, {{0, 0.080f, 0.60f}, 0.100f, 0.86f}, {{0, 0.066f, 0.665f}, 0.082f, 0.80f}, {{0, 0.062f, 0.69f}, 0.03f}}, 26, 18,
         [](vec3 p, float u) { return u > 0.76f ? kPink * 1.05f : std::abs(p.x) < 0.045f && p.y > 0.12f ? kCream : kBrown; });
    eyes(b, {0.113f, 0.205f, 0.385f}, 0.030f, kBrown);
    ears(b, {0.105f, 0.235f, 0.255f}, {0.315f, 0.215f, 0.235f}, 0.055f, kBrown, kPink * 0.85f);
    for (const float s : {-1.0f, 1.0f}) {
        loft(b, {{{s * 0.075f, 0.285f, 0.245f}, 0.030f}, {{s * 0.145f, 0.335f, 0.235f}, 0.025f}, {{s * 0.185f, 0.415f, 0.250f}, 0.015f}, {{s * 0.175f, 0.470f, 0.275f}, 0.003f}}, 12, 9, [](vec3, float u) { return glm::mix(kHorn, vec3(0.20f, 0.16f, 0.12f), glm::smoothstep(0.6f, 1.0f, u)); });
        b.sphere({s * 0.045f, 0.090f, 0.672f}, {0.016f, 0.012f, 0.012f}, 1, [](vec3) { return kPink * 0.25f; }, kStd);
    }
    b.sphere({0, 0.300f, 0.275f}, {0.070f, 0.040f, 0.060f}, 2, [](vec3) { return kCream; }, kStd, [](vec3 d) { return 1.0f + 0.18f * std::sin(9.0f * d.x + 7.0f * d.z); }); // the tuft
    // A collar and its bell
    std::vector<vec3> collar;
    for (int i = 0; i <= 20; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 20.0f;
        collar.push_back(vec3(0, 0.055f, 0.165f) + 0.158f * vec3(std::cos(a), 1.16f * std::sin(a) * 0.86f, -1.16f * std::sin(a) * 0.5f));
    }
    b.tube(collar, std::vector<float>(collar.size(), 0.020f), 7, [](int, int) { return vec3(0.42f, 0.045f, 0.030f); }, kStd, false, true);
    b.tube({{0, -0.105f, 0.265f}, {0, -0.115f, 0.265f}, {0, -0.175f, 0.265f}, {0, -0.195f, 0.265f}}, {0.018f, 0.036f, 0.046f, 0.058f}, 14, [](int, int) { return vec3(0.66f, 0.42f, 0.09f); }, MeshMaterial::Metal, true, true);
}

// --- Sheep

namespace {
const vec3 kWool{0.76f, 0.71f, 0.60f}, kFace{0.075f, 0.062f, 0.055f};
}
void meshOwnSheep(MeshBuilder& b, bool woolly) {
    const float r = woolly ? 1.0f : 0.70f;
    const vec3 wool = woolly ? kWool : vec3(0.74f, 0.62f, 0.52f);
    loft(b, {{{0, 0.58f, -0.46f * (woolly ? 1.0f : 0.92f)}, 0.06f * r}, {{0, 0.565f, -0.40f}, 0.19f * r, 1.02f}, {{0, 0.55f, -0.18f}, 0.265f * r, 1.0f}, {{0, 0.55f, 0.06f}, 0.275f * r, 1.0f}, {{0, 0.575f, 0.27f}, 0.225f * r, 1.05f}, {{0, 0.60f, 0.39f * (woolly ? 1.0f : 0.95f)}, 0.07f * r}}, 26, 20,
         [=](vec3 p, float) { return wool * (0.86f + 0.16f * glm::smoothstep(0.35f, 0.75f, p.y)) * (woolly ? 1.0f : 0.95f + 0.07f * std::sin(38.0f * p.z)); }); // shorn in stripes
    if (woolly) { // locks of it, in rows, each lying over the next
        for (int ring = 0; ring < 9; ++ring) {
            const float u = (static_cast<float>(ring) + 0.5f) / 9.0f, z = glm::mix(-0.44f, 0.37f, u), around = 0.285f * std::sqrt(std::max(1.0f - std::pow((z + 0.03f) / 0.50f, 2.0f), 0.05f));
            const int count = 11;
            for (int i = 0; i < count; ++i) {
                const float a = 2.0f * kPi * (static_cast<float>(i) + 0.5f * static_cast<float>(ring % 2)) / count;
                if (std::sin(a) < -0.80f) continue;
                const vec3 out{std::cos(a), std::sin(a), 0.0f}, p = vec3(0, 0.565f, z) + around * out;
                b.sphere(p, vec3(0.078f, 0.078f, 0.070f) * b.rng().range(0.9f, 1.12f), 1, [&](vec3 d) { return kWool * (0.90f + 0.13f * d.y); }, kStd, [](vec3 d) { return 1.0f + 0.10f * std::sin(11.0f * d.x + 5.0f * d.y) * std::sin(9.0f * d.z + 3.0f); });
            }
        }
    }
    legs(b, {0.115f, 0.42f, 0.24f}, -0.27f, 0.028f, [](float y) { return y > 0.30f ? kWool * 0.9f : kFace; });
    b.sphere({0, 0.60f, -0.47f}, {0.05f, 0.085f, 0.045f}, 2, [=](vec3) { return wool; }, kStd);
}
void meshOwnSheepHead(MeshBuilder& b) {
    loft(b, {{{0, -0.04f, -0.08f}, 0.07f}, {{0, 0.0f, 0.02f}, 0.125f, 1.1f}, {{0, 0.09f, 0.12f}, 0.092f, 1.1f}, {{0, 0.15f, 0.17f}, 0.04f}}, 12, 12, [](vec3, float) { return kWool * 0.95f; });
    loft(b, {{{0, 0.195f, 0.09f}, 0.02f}, {{0, 0.195f, 0.12f}, 0.074f, 1.05f}, {{0, 0.175f, 0.20f}, 0.078f, 1.08f}, {{0, 0.130f, 0.30f}, 0.055f, 1.05f}, {{0, 0.100f, 0.365f}, 0.046f, 0.9f}, {{0, 0.094f, 0.39f}, 0.015f}}, 20, 14, [](vec3, float u) { return u > 0.93f ? vec3(0.16f, 0.10f, 0.09f) : kFace; });
    eyes(b, {0.069f, 0.190f, 0.225f}, 0.019f, kFace * 1.7f);
    ears(b, {0.060f, 0.205f, 0.130f}, {0.205f, 0.165f, 0.120f}, 0.030f, kFace, vec3(0.24f, 0.14f, 0.12f));
    for (int i = 0; i < 6; ++i) { // the fringe
        const float a = 1.05f * static_cast<float>(i);
        b.sphere(vec3(0.036f * std::cos(a), 0.262f, 0.125f + 0.036f * std::sin(a)), vec3(0.036f, 0.032f, 0.036f), 1, [](vec3 d) { return kWool * (0.92f + 0.1f * d.y); }, kStd);
    }
}

// --- What they live in: as in penTypes()

void meshEgg(MeshBuilder& b) {
    b.sphere({0, 0.028f, 0}, {0.022f, 0.022f, 0.029f}, 2, [](vec3) { return vec3(0.72f, 0.52f, 0.36f); }, kStd);
}

void meshHenRun(MeshBuilder& b) {
    const PenType& pen = *penType(PropKind::HenRun);
    const uint32_t index = b.indexCount();
    const float x = pen.half.x - 0.1f, z = pen.half.y - 0.1f, from = 0.95f, to = 2.15f;
    // Pales all round, not all of them equally tall
    const auto pales = [&](vec3 a, vec3 c) {
        const vec3 way = c - a;
        const float length = glm::length(way);
        const vec3 dir = way / length;
        const int count = static_cast<int>(length / 0.165f);
        for (int i = 0; i <= count; ++i) {
            const vec3 p = a + way * (static_cast<float>(i) / static_cast<float>(count));
            const float tall = 0.80f + 0.055f * std::sin(2.6f * static_cast<float>(i)) + b.rng().range(-0.02f, 0.03f);
            const vec3 wood = jitterColor(b.rng(), kPine, 0.16f);
            b.box(p + vec3(0, 0.5f * tall, 0), {0.045f, 0.5f * tall, 0.013f}, wood, kStd, dir);
            b.cone(p + vec3(0, tall, 0), p + vec3(0, tall + 0.055f, 0), 0.045f, 4, wood, kStd);
        }
        for (const float y : {0.22f, 0.60f}) b.box(0.5f * (a + c) + vec3(0, y, 0) - 0.028f * glm::cross(dir, vec3(0, 1, 0)), {0.5f * length, 0.032f, 0.016f}, kOld, kStd, dir);
    };
    pales({-x, 0, -z}, {x, 0, -z}), pales({-x, 0, -z}, {-x, 0, z}), pales({x, 0, -z}, {x, 0, z}), pales({-x, 0, z}, {from, 0, z}), pales({to, 0, z}, {x, 0, z});
    gateway(b, from, to, z, 0.95f, kPine);
    for (const vec3 p : {vec3(-x, 0, -z), vec3(x, 0, -z), vec3(-x, 0, z), vec3(x, 0, z), vec3(from, 0, z), vec3(to, 0, z)}) b.box(p + vec3(0, 0.52f, 0), {0.055f, 0.55f, 0.055f}, kOld, kStd);
    // The house, on legs: x -1.2..0.8, z -2.3..-0.95
    const vec3 lo{-1.2f, 0.45f, -2.28f}, hi{0.80f, 1.35f, -0.96f}, middle = 0.5f * (lo + hi);
    for (const float px : {lo.x + 0.08f, hi.x - 0.08f})
        for (const float pz : {lo.z + 0.08f, hi.z - 0.08f}) b.box({px, 0.25f, pz}, {0.05f, 0.25f, 0.05f}, kOld * 0.9f, kStd);
    b.box({middle.x, lo.y, middle.z}, {1.0f, 0.03f, 0.66f}, kOld, kStd);
    const vec3 paint{0.40f, 0.075f, 0.045f};
    constexpr int kBoards = 6;
    for (int i = 0; i < kBoards; ++i) { // weatherboards, with a hole for the door
        const float h = (hi.y - lo.y) / kBoards, y = lo.y + h * (static_cast<float>(i) + 0.5f);
        const vec3 c = jitterColor(b.rng(), paint, 0.10f);
        b.box({middle.x, y, lo.z}, {1.0f, 0.52f * h, 0.02f}, c, kStd, {1, 0, 0}, {0, 1, -0.12f});
        for (const float s : {-1.0f, 1.0f}) b.box({s > 0 ? hi.x : lo.x, y, middle.z}, {0.02f, 0.52f * h, 0.66f}, c, kStd, {1, s * 0.12f, 0});
        const float a = -0.80f, d = -0.30f; // the door
        const bool open = i < 4;
        if (open) b.box({0.5f * (lo.x + a), y, hi.z}, {0.5f * (a - lo.x), 0.52f * h, 0.02f}, c, kStd), b.box({0.5f * (d + hi.x), y, hi.z}, {0.5f * (hi.x - d), 0.52f * h, 0.02f}, c, kStd);
        else b.box({middle.x, y, hi.z}, {1.0f, 0.52f * h, 0.02f}, c, kStd);
    }
    const vec3 trim{0.70f, 0.64f, 0.50f};
    for (const float px : {lo.x, hi.x}) b.box({px, middle.y, hi.z + 0.012f}, {0.045f, 0.46f, 0.030f}, trim, kStd);
    for (const float px : {-0.83f, -0.27f}) b.box({px, 0.76f, hi.z + 0.028f}, {0.032f, 0.33f, 0.014f}, trim, kStd);
    b.box({-0.55f, 1.08f, hi.z + 0.028f}, {0.31f, 0.034f, 0.014f}, trim, kStd);
    b.box({-0.55f, 0.78f, middle.z}, {0.26f, 0.30f, 0.01f}, vec3(0.03f, 0.02f, 0.015f), kStd); // dark inside
    b.box({0.30f, 0.98f, hi.z + 0.022f}, {0.17f, 0.13f, 0.012f}, trim, kStd), b.box({0.30f, 0.98f, hi.z + 0.032f}, {0.135f, 0.10f, 0.008f}, vec3(0.06f, 0.08f, 0.10f), kStd);
    for (const float px : {0.0f, 0.60f}) b.box({px, 0.98f, hi.z + 0.035f}, {0.10f, 0.15f, 0.014f}, vec3(0.10f, 0.24f, 0.22f), kStd);
    // A roof of shingles
    const float ridge = 1.92f;
    for (const float s : {-1.0f, 1.0f})
        for (int row = 0; row < 5; ++row) {
            const float u = (static_cast<float>(row) + 0.5f) / 5.0f;
            const vec3 eave{0, 1.27f, middle.z + s * 0.86f}, top{0, ridge, middle.z}, at = glm::mix(eave, top, u) + vec3(0, 0.012f * static_cast<float>(5 - row), 0), slope = glm::normalize(top - eave);
            for (int i = 0; i < 9; ++i) b.box({middle.x - 1.14f + 0.285f * (static_cast<float>(i) + 0.25f * static_cast<float>(row % 2)), at.y, at.z}, {0.138f, 0.018f, 0.115f}, jitterColor(b.rng(), vec3(0.20f, 0.145f, 0.10f), 0.22f), kStd, {1, 0, 0}, glm::cross(slope, vec3(1, 0, 0)) * (s > 0 ? 1.0f : -1.0f));
        }
    for (const float px : {lo.x + 0.01f, hi.x - 0.01f}) // the gables
        for (int i = 0; i < 4; ++i) b.box({px, 1.39f + 0.115f * static_cast<float>(i), middle.z}, {0.018f, 0.062f, 0.66f - 0.155f * static_cast<float>(i)}, jitterColor(b.rng(), paint, 0.1f), kStd);
    b.box({middle.x, ridge + 0.035f, middle.z}, {1.20f, 0.030f, 0.055f}, kOld * 0.8f, kStd);
    // The ramp, and the nests at the side under a lid of their own
    const vec3 foot{-0.55f, 0.02f, 0.05f}, door{-0.55f, 0.49f, hi.z};
    b.box(0.5f * (foot + door), {0.20f, 0.018f, 0.5f * glm::length(door - foot)}, kPine, kStd, {1, 0, 0}, glm::cross(glm::normalize(door - foot), vec3(-1, 0, 0)));
    for (int i = 1; i < 7; ++i) b.box(glm::mix(foot, door, static_cast<float>(i) / 7.0f) + vec3(0, 0.026f, 0), {0.19f, 0.012f, 0.014f}, kOld, kStd);
    const vec3 nest{1.12f, 0.0f, -1.35f};
    b.box(nest + vec3(0, 0.50f, 0), {0.31f, 0.02f, 0.40f}, kPine, kStd);
    b.box(nest + vec3(0, 0.62f, -0.39f), {0.31f, 0.13f, 0.015f}, kPine, kStd), b.box(nest + vec3(0.30f, 0.62f, 0), {0.015f, 0.13f, 0.40f}, kPine, kStd), b.box(nest + vec3(0, 0.555f, 0.39f), {0.31f, 0.06f, 0.015f}, kPine, kStd);
    b.box(nest + vec3(0, 0.96f, -0.16f), {0.34f, 0.016f, 0.34f}, kOld, kStd, {1, 0, 0}, {0, 1, 0.75f}); // propped open
    for (const float s : {-1.0f, 1.0f}) b.box(nest + vec3(s * 0.24f, 0.24f, 0.30f), {0.035f, 0.25f, 0.035f}, kOld, kStd);
    // A tray for the grain
    const vec3 tray = pen.trough;
    b.box(tray + vec3(0, 0.05f, 0.07f), {0.60f, 0.02f, 0.13f}, kOld, kStd);
    for (const float s : {-1.0f, 1.0f}) b.box(tray + vec3(0, 0.10f, 0.07f + s * 0.13f), {0.60f, 0.06f, 0.014f}, kPine, kStd), b.box(tray + vec3(s * 0.60f, 0.10f, 0.07f), {0.014f, 0.07f, 0.14f}, kPine, kStd);
    b.grainWood(index);
    b.box(tray + vec3(0, 0.095f, 0.07f), {0.57f, 0.018f, 0.115f}, kStraw * 1.1f, kStd);
    b.box(nest + vec3(0, 0.545f, 0), {0.28f, 0.03f, 0.37f}, kStraw * 0.8f, kStd);
    straw(b, nest + vec3(-0.22f, 0.575f, -0.32f), nest + vec3(0.22f, 0.59f, 0.32f), 40);
    straw(b, {-1.8f, 0.01f, -0.6f}, {1.8f, 0.02f, 1.6f}, 50);
}

void meshPaddock(MeshBuilder& b) {
    const PenType& pen = *penType(PropKind::Paddock);
    const uint32_t index = b.indexCount();
    const float x = pen.half.x - 0.1f, z = pen.half.y - 0.1f, from = 1.2f, to = 2.6f;
    const auto fence = {0.30f, 0.60f, 0.90f};
    rails(b, {-x, 0, -z}, {x, 0, -z}, 1.12f, fence, kPine), rails(b, {-x, 0, -z}, {-x, 0, z}, 1.12f, fence, kPine), rails(b, {x, 0, -z}, {x, 0, z}, 1.12f, fence, kPine);
    rails(b, {-x, 0, z}, {from, 0, z}, 1.12f, fence, kPine), rails(b, {to, 0, z}, {x, 0, z}, 1.12f, fence, kPine);
    gateway(b, from, to, z, 1.12f, kPine);
    // The shelter, open to the front
    constexpr float kBack = -3.35f, kFront = -1.45f, kWide = 3.05f, kLow = 1.75f, kHigh = 2.35f;
    for (const float px : {-kWide, 0.0f, kWide}) {
        if (px != 0.0f) b.box({px, 0.5f * kHigh, kFront}, {0.075f, 0.5f * kHigh + 0.05f, 0.075f}, kOld, kStd);
        b.box({px, 0.5f * kLow, kBack}, {0.075f, 0.5f * kLow + 0.05f, 0.075f}, kOld, kStd);
        if (px != 0.0f) b.box({px * 0.90f, kHigh - 0.30f, kFront}, {0.28f, 0.035f, 0.035f}, kOld, kStd, {px > 0 ? -1.0f : 1.0f, 1.0f, 0});
    }
    b.box({0, kHigh, kFront}, {kWide + 0.18f, 0.075f, 0.065f}, kOld, kStd), b.box({0, kLow, kBack}, {kWide + 0.18f, 0.065f, 0.065f}, kOld, kStd);
    for (int i = 0; i < 27; ++i) // boards at the back, and at the sides
        b.box({-kWide + 0.115f + 0.2242f * static_cast<float>(i), 0.5f * kLow, kBack - 0.06f}, {0.106f, 0.5f * kLow, 0.016f}, jitterColor(b.rng(), kPine * 0.9f, 0.16f), kStd);
    for (const float s : {-1.0f, 1.0f})
        for (int i = 0; i < 6; ++i) b.box({s * (kWide + 0.06f), 0.52f, kBack + 0.10f + 0.215f * static_cast<float>(i)}, {0.016f, 0.52f, 0.100f}, jitterColor(b.rng(), kPine * 0.9f, 0.16f), kStd);
    const vec3 low{0, kLow + 0.10f, kBack - 0.30f}, high{0, kHigh + 0.13f, kFront + 0.38f}, slope = glm::normalize(high - low), up = glm::normalize(glm::cross(slope, vec3(1, 0, 0)));
    b.grainWood(index);
    constexpr int kCourses = 7; // thatch, in courses
    for (int i = 0; i < kCourses; ++i) {
        const float u = (static_cast<float>(i) + 0.5f) / kCourses;
        const vec3 at = glm::mix(low, high, u) + up * 0.020f * static_cast<float>(i % 2);
        for (int k = 0; k < 13; ++k)
            b.box(at + vec3(-3.12f + 0.52f * static_cast<float>(k), b.rng().range(-0.012f, 0.018f), b.rng().range(-0.03f, 0.03f)), {0.27f, 0.062f, 0.5f * glm::length(high - low) / kCourses + 0.07f}, jitterColor(b.rng(), vec3(0.47f, 0.35f, 0.16f), 0.16f), kStd, {1, 0, 0}, up + 0.10f * slope);
    }
    b.box({0, 0.018f, -2.42f}, {2.9f, 0.022f, 0.86f}, kStraw * 0.72f, kStd);
    straw(b, {-2.8f, 0.045f, -3.2f}, {2.8f, 0.065f, -1.6f}, 150);
    // The manger inside the front fence, with hay in it, and a tub of water
    const uint32_t timber = b.indexCount();
    const vec3 m = pen.trough + vec3(0, 0, 0.05f);
    b.box(m + vec3(0, 0.24f, 0), {1.18f, 0.025f, 0.17f}, kOld, kStd);
    for (const float s : {-1.0f, 1.0f}) {
        b.box(m + vec3(0, 0.40f, s * 0.215f), {1.20f, 0.17f, 0.020f}, jitterColor(b.rng(), kPine, 0.1f), kStd, {1, 0, 0}, {0, 1, s * 0.28f});
        b.box(m + vec3(s * 1.19f, 0.38f, 0), {0.022f, 0.19f, 0.20f}, kPine, kStd);
        for (const float t : {-1.0f, 1.0f}) b.box(m + vec3(s * 1.02f, 0.13f, t * 0.13f), {0.04f, 0.13f, 0.04f}, kOld, kStd);
    }
    b.grainWood(timber);
    const vec3 tub{3.55f, 0.0f, 2.95f};
    b.tube({tub, tub + vec3(0, 0.02f, 0), tub + vec3(0, 0.42f, 0)}, {0.30f, 0.33f, 0.38f}, 16, [](int, int s) { return kPine * (s % 2 ? 0.8f : 1.05f); }, kStd, false, true);
    for (const float y : {0.10f, 0.34f}) b.tube({tub + vec3(0, y - 0.02f, 0), tub + vec3(0, y + 0.02f, 0)}, {0.345f + 0.1f * y, 0.350f + 0.1f * y}, 16, [](int, int) { return vec3(0.07f); }, MeshMaterial::Metal, false, true);
    b.sphere(tub + vec3(0, 0.36f, 0), {0.35f, 0.006f, 0.35f}, 2, [](vec3) { return vec3(0.05f, 0.17f, 0.21f); }, MeshMaterial::Metal);
}

// --- What they give, and what is cooked with it

void meshEggBasket(MeshBuilder& b) {
    const vec3 wicker{0.46f, 0.29f, 0.12f};
    b.tube({{0, 0.0f, 0}, {0, 0.02f, 0}, {0, 0.09f, 0}, {0, 0.16f, 0}}, {0.17f, 0.185f, 0.225f, 0.235f}, 20, [=](int r, int s) { return wicker * ((r + s) % 2 ? 0.80f : 1.12f); }, kStd, false, true);
    b.tube({{0, 0.15f, 0}, {0, 0.18f, 0}}, {0.247f, 0.247f}, 20, [=](int, int s) { return wicker * (s % 2 ? 0.9f : 1.25f); }, kStd, true, true);
    b.sphere({0, 0.15f, 0}, {0.22f, 0.045f, 0.22f}, 2, [](vec3) { return kStraw * 0.9f; }, kStd);
    const std::array<vec3, 3> shells{{{0.72f, 0.50f, 0.34f}, {0.80f, 0.74f, 0.64f}, {0.60f, 0.36f, 0.22f}}};
    for (int i = 0; i < 15; ++i) {
        const float a = 2.39996f * static_cast<float>(i), r = 0.048f * std::sqrt(static_cast<float>(i) + 0.3f);
        const vec3 at{r * std::cos(a), 0.222f - 0.65f * r * r, r * std::sin(a)};
        b.sphere(at, {0.033f, 0.030f, 0.041f}, 2, [&](vec3 d) { return shells[static_cast<size_t>(i % 3)] * (0.9f + 0.12f * d.y); }, kStd);
    }
    std::vector<vec3> handle;
    for (int i = 0; i <= 14; ++i) handle.push_back({0.235f * std::cos(kPi * static_cast<float>(i) / 14.0f), 0.165f + 0.235f * std::sin(kPi * static_cast<float>(i) / 14.0f), 0});
    b.tube(handle, std::vector<float>(handle.size(), 0.012f), 7, [=](int r, int) { return wicker * (r % 2 ? 0.85f : 1.2f); }, kStd, false, true);
}
void meshMilkChurn(MeshBuilder& b) {
    const vec3 tin{0.46f, 0.49f, 0.50f};
    b.tube({{0, 0.0f, 0}, {0, 0.02f, 0}, {0, 0.30f, 0}, {0, 0.36f, 0}, {0, 0.43f, 0}, {0, 0.46f, 0}, {0, 0.485f, 0}}, {0.150f, 0.168f, 0.168f, 0.155f, 0.098f, 0.098f, 0.120f}, 22, [=](int, int) { return tin; }, MeshMaterial::Metal, true, true);
    for (const float y : {0.045f, 0.285f}) b.tube({{0, y - 0.012f, 0}, {0, y, 0}, {0, y + 0.012f, 0}}, {0.168f, 0.177f, 0.168f}, 22, [=](int, int) { return tin * 0.8f; }, MeshMaterial::Metal, false, true);
    b.tube({{0, 0.485f, 0}, {0, 0.505f, 0}, {0, 0.520f, 0}, {0, 0.545f, 0}}, {0.126f, 0.126f, 0.050f, 0.040f}, 20, [=](int r, int) { return tin * (r < 2 ? 1.15f : 0.9f); }, MeshMaterial::Metal, true, true);
    for (const float s : {-1.0f, 1.0f}) b.tube({{s * 0.140f, 0.375f, 0}, {s * 0.205f, 0.385f, 0}, {s * 0.205f, 0.300f, 0}, {s * 0.165f, 0.285f, 0}}, {0.012f, 0.012f, 0.012f, 0.012f}, 7, [](int, int) { return vec3(0.10f, 0.10f, 0.11f); }, MeshMaterial::Metal, true, true);
    b.tube({{0, 0.13f, 0}, {0, 0.215f, 0}}, {0.1695f, 0.1695f}, 22, [](int, int) { return vec3(0.09f, 0.22f, 0.36f); }, kStd, false, true); // a painted band
}
void meshPancakes(MeshBuilder& b) {
    b.tube({{0, 0.0f, 0}, {0, 0.018f, 0}, {0, 0.045f, 0}}, {0.12f, 0.15f, 0.275f}, 22, [](int r, int) { return r == 2 ? vec3(0.42f, 0.12f, 0.08f) : vec3(0.62f, 0.62f, 0.58f); }, kStd, true, true);
    const vec3 cake{0.66f, 0.42f, 0.16f};
    float y = 0.045f;
    for (int i = 0; i < 8; ++i) {
        const vec3 at{0.012f * std::sin(2.3f * static_cast<float>(i)), y, 0.012f * std::cos(3.1f * static_cast<float>(i))};
        const float r = 0.195f - 0.004f * static_cast<float>(i);
        b.tube({at, at + vec3(0, 0.007f, 0), at + vec3(0, 0.020f, 0), at + vec3(0, 0.027f, 0)}, {r - 0.012f, r, r, r - 0.014f}, 22, [&](int ring, int) { return ring == 1 || ring == 2 ? cake * 1.25f : cake * 0.72f; }, kStd, true, true);
        y += 0.0275f;
    }
    const vec3 syrup{0.52f, 0.20f, 0.02f};
    b.sphere({0, y, 0}, {0.150f, 0.012f, 0.145f}, 2, [=](vec3) { return syrup; }, kStd, [](vec3 d) { return 1.0f + 0.12f * std::sin(5.0f * std::atan2(d.z, d.x)); });
    for (const float a : {0.4f, 1.9f, 3.3f, 5.0f}) { // it runs over the edge
        const float deep = 0.06f + 0.05f * std::sin(7.0f * a);
        b.tube({{0.13f * std::cos(a), y + 0.004f, 0.13f * std::sin(a)}, {0.185f * std::cos(a), y - 0.004f, 0.185f * std::sin(a)}, {0.196f * std::cos(a), y - deep, 0.196f * std::sin(a)}}, {0.022f, 0.018f, 0.012f}, 8, [=](int, int) { return syrup; }, kStd, true, true);
    }
    b.box({0.01f, y + 0.026f, 0.0f}, {0.034f, 0.016f, 0.030f}, vec3(0.86f, 0.68f, 0.22f), kStd, {1, 0.05f, 0.3f}); // butter
}
void meshOmelette(MeshBuilder& b) {
    const vec3 iron{0.045f, 0.047f, 0.052f}, egg{0.78f, 0.54f, 0.10f};
    b.tube({{0, 0.0f, 0}, {0, 0.012f, 0}, {0, 0.055f, 0}}, {0.20f, 0.215f, 0.262f}, 24, [=](int, int) { return iron; }, MeshMaterial::Metal, false, true);
    b.sphere({0, 0.030f, 0}, {0.235f, 0.010f, 0.235f}, 2, [=](vec3) { return iron * 1.4f; }, kStd);
    b.tube({{0, 0.045f, 0.25f}, {0, 0.070f, 0.34f}, {0, 0.080f, 0.50f}}, {0.016f, 0.017f, 0.020f}, 9, [](int r, int) { return r == 0 ? vec3(0.05f) : vec3(0.26f, 0.15f, 0.08f); }, kStd, true, true);
    loft(b, {{{-0.20f, 0.055f, -0.01f}, 0.02f, 0.5f}, {{-0.13f, 0.066f, 0.02f}, 0.085f, 0.45f}, {{0.0f, 0.075f, 0.035f}, 0.120f, 0.42f}, {{0.13f, 0.066f, 0.02f}, 0.085f, 0.45f}, {{0.20f, 0.055f, -0.01f}, 0.02f, 0.5f}}, 20, 16, [=](vec3 p, float) { return egg * (patches(p, 0.055f, 1.0f) > 0.6f ? 0.72f : 1.05f); });
    for (int i = 0; i < 9; ++i) { // tomatoes, and something green
        const float a = b.rng().range(0.0f, 2.0f * kPi), r = 0.13f + 0.05f * b.rng().uniform();
        b.sphere({r * std::cos(a), 0.052f, -0.05f - 0.6f * r * std::abs(std::sin(a))}, vec3(0.024f, 0.016f, 0.024f), 1, [&](vec3) { return i % 3 ? vec3(0.60f, 0.06f, 0.03f) : vec3(0.12f, 0.30f, 0.05f); }, kStd);
    }
    for (int i = 0; i < 12; ++i) b.box({b.rng().range(-0.12f, 0.12f), 0.124f, b.rng().range(0.0f, 0.07f)}, {0.010f, 0.003f, 0.004f}, vec3(0.12f, 0.32f, 0.06f), kStd, {std::cos(1.7f * static_cast<float>(i)), 0, std::sin(1.7f * static_cast<float>(i))});
}

void meshHeart(MeshBuilder& b) { // over what is being stroked
    const auto edge = [](float t) { const float s = std::sin(t); return vec3(s * s * s, (13.0f * std::cos(t) - 5.0f * std::cos(2.0f * t) - 2.0f * std::cos(3.0f * t) - std::cos(4.0f * t)) / 16.0f, 0.0f); };
    constexpr int kRound = 28;
    const vec3 red{0.72f, 0.045f, 0.09f};
    for (const float side : {-1.0f, 1.0f})
        for (int i = 0; i < kRound; ++i) {
            const vec3 p = edge(2.0f * kPi * static_cast<float>(i) / kRound), q = edge(2.0f * kPi * static_cast<float>(i + 1) / kRound), m{0.0f, 0.10f, side * 0.34f};
            const vec3 pi = glm::mix(p, m, 0.35f) + vec3(0, 0, side * 0.10f), qi = glm::mix(q, m, 0.35f) + vec3(0, 0, side * 0.10f);
            const auto both = [&](vec3 a, vec3 c, vec3 d, float light) { side > 0 ? b.flatTri(a, d, c, red * light, kStd) : b.flatTri(a, c, d, red * light, kStd); };
            both(p, q, qi, 0.85f), both(p, qi, pi, 0.85f), both(pi, qi, m, 1.2f);
        }
}
void meshHayHeap(MeshBuilder& b) { // as wide as the manger of a paddock
    b.sphere({0, 0.10f, 0}, {1.12f, 0.15f, 0.17f}, 3, [](vec3 d) { return vec3(0.52f, 0.42f, 0.15f) * (0.85f + 0.2f * d.y); }, kStd, [](vec3 d) { return 1.0f + 0.10f * std::sin(17.0f * d.x) + 0.06f * std::sin(31.0f * d.x + 9.0f * d.z); });
    for (int i = 0; i < 90; ++i) {
        const float x = b.rng().range(-1.05f, 1.05f), z = b.rng().range(-0.17f, 0.17f), a = b.rng().range(0.0f, kPi);
        b.box({x, 0.10f + 0.13f * std::sqrt(std::max(1.0f - x * x / 1.25f - z * z / 0.05f, 0.0f)), z}, {b.rng().range(0.06f, 0.13f), 0.004f, 0.006f}, jitterColor(b.rng(), vec3(0.58f, 0.47f, 0.18f), 0.25f), kStd, {std::cos(a), b.rng().range(-0.6f, 0.6f), std::sin(a)});
    }
}

} // namespace ocean
