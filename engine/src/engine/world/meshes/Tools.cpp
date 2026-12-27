#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// What villagers have in their hands. The origin is in the hand; long things run along Y or Z.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard;
const vec3 kAsh{0.42f, 0.27f, 0.14f}, kTin{0.27f, 0.30f, 0.31f}, kWicker{0.44f, 0.28f, 0.12f}, kBrassy{0.55f, 0.35f, 0.10f};

void rod(MeshBuilder& b, vec3 from, vec3 to, float r0, float r1, vec3 color, int segments = 8) {
    b.tube({from, to}, {r0, r1}, segments, [&](int, int) { return color; }, kStd);
}
void turned(MeshBuilder& b, const std::vector<std::pair<float, float>>& profile, int segments, const std::function<vec3(int, int)>& color) { // radius, height
    std::vector<vec3> spine;
    std::vector<float> radius;
    for (const auto& [r, y] : profile) spine.emplace_back(0.0f, y, 0.0f), radius.push_back(r);
    b.tube(spine, radius, segments, color, kStd);
}
} // namespace

void meshBroom(MeshBuilder& b) { // twigs down
    rod(b, {0, -0.45f, 0}, {0, 0.62f, 0}, 0.014f, 0.013f, kAsh);
    for (int i = 0; i < 22; ++i) {
        const float a = 2.399963f * static_cast<float>(i), r = 0.105f * std::sqrt(static_cast<float>(i) / 22.0f);
        rod(b, {0.25f * r * std::cos(a), -0.40f, 0.25f * r * std::sin(a)}, {r * std::cos(a), -0.80f + 0.03f * static_cast<float>(i % 3), 0.6f * r * std::sin(a)}, 0.012f, 0.007f, jitterColor(b.rng(), vec3(0.30f, 0.18f, 0.08f), 0.2f), 5);
    }
    for (const float y : {-0.44f, -0.50f}) turned(b, {{0.026f, y}, {0.036f, y + 0.005f}, {0.036f, y + 0.02f}, {0.026f, y + 0.025f}}, 10, [](int, int) { return vec3(0.48f, 0.36f, 0.18f); });
}

void meshWateringCan(MeshBuilder& b) { // held by the handle on top, the spout to +Z
    turned(b, {{0.090f, -0.27f}, {0.100f, -0.265f}, {0.092f, -0.12f}, {0.075f, -0.10f}, {0.055f, -0.095f}}, 16, [](int, int) { return kTin; });
    rod(b, {0, -0.22f, 0.085f}, {0, -0.07f, 0.265f}, 0.018f, 0.012f, kTin * 0.9f);
    b.cone({0, -0.045f, 0.295f}, {0, -0.085f, 0.250f}, 0.034f, 10, kTin * 1.1f, kStd, true);
    std::vector<vec3> grip;
    for (int i = 0; i <= 8; ++i) grip.emplace_back(0.0f, -0.115f + 0.115f * std::sin(static_cast<float>(i) / 8.0f * kPi), -0.075f + 0.15f * static_cast<float>(i) / 8.0f);
    b.tube(grip, std::vector<float>(grip.size(), 0.009f), 7, [](int, int) { return kTin * 0.7f; }, kStd);
}

void meshFishingRod(MeshBuilder& b) { // butt at the hand, the tip out along +Z; the line hangs from it
    b.tube({{0, -0.06f, -0.30f}, {0, 0.0f, 0.0f}, {0, 0.32f, 0.90f}, {0, 0.52f, 1.70f}, {0, 0.55f, 2.30f}}, {0.016f, 0.015f, 0.010f, 0.006f, 0.003f}, 8, [](int ring, int) { return ring < 2 ? vec3(0.16f, 0.08f, 0.04f) : vec3(0.46f, 0.30f, 0.13f); }, kStd);
    b.tube({{-0.024f, -0.045f, 0.05f}, {0.024f, -0.045f, 0.05f}}, {0.034f, 0.034f}, 12, [](int, int) { return kBrassy; }, kStd);
    b.tube({{0, 0.55f, 2.30f}, {0.01f, -0.40f, 2.36f}, {0, -1.62f, 2.40f}}, {0.0022f, 0.0022f, 0.0022f}, 4, [](int, int) { return vec3(0.6f, 0.58f, 0.5f); }, kStd);
    b.sphere({0, -1.62f, 2.40f}, {0.032f, 0.045f, 0.032f}, 2, [](vec3 d) { return d.y > 0.0f ? vec3(0.62f, 0.07f, 0.04f) : vec3(0.78f, 0.72f, 0.60f); }, kStd);
}

void meshBasket(MeshBuilder& b) { // hangs from the hand
    turned(b, {{0.100f, -0.36f}, {0.125f, -0.355f}, {0.150f, -0.26f}, {0.160f, -0.19f}, {0.148f, -0.185f}}, 18, [](int ring, int k) { return kWicker * ((ring + k) % 2 ? 0.78f : 1.12f); });
    std::vector<vec3> grip;
    for (int i = 0; i <= 10; ++i) grip.emplace_back(-0.150f * std::cos(static_cast<float>(i) / 10.0f * kPi), -0.20f + 0.20f * std::sin(static_cast<float>(i) / 10.0f * kPi), 0.0f);
    b.tube(grip, std::vector<float>(grip.size(), 0.011f), 6, [](int k, int) { return kWicker * (k % 2 ? 0.8f : 1.1f); }, kStd);
    const std::array<vec3, 4> things{vec3(0.52f, 0.08f, 0.04f), vec3(0.62f, 0.40f, 0.14f), vec3(0.20f, 0.30f, 0.07f), vec3(0.58f, 0.24f, 0.05f)};
    for (int i = 0; i < 7; ++i) {
        const float a = 2.4f * static_cast<float>(i), r = 0.088f * std::sqrt(static_cast<float>(i) / 6.0f);
        b.sphere({r * std::cos(a), -0.185f + 0.012f * static_cast<float>(i % 3), r * std::sin(a)}, vec3(0.044f), 1, [&](vec3) { return things[static_cast<size_t>(i) % things.size()]; }, kStd);
    }
}

void meshMug(MeshBuilder& b) {
    turned(b, {{0.044f, -0.055f}, {0.050f, -0.050f}, {0.046f, 0.045f}, {0.050f, 0.060f}, {0.040f, 0.060f}, {0.038f, 0.045f}}, 14, [](int ring, int k) { return ring == 1 || ring == 3 ? kBrassy * 0.6f : ring >= 4 ? vec3(0.80f, 0.74f, 0.58f) : kAsh * (k % 2 ? 0.8f : 1.0f); });
    b.tube({{0, 0.035f, 0.045f}, {0, 0.03f, 0.080f}, {0, -0.025f, 0.080f}, {0, -0.035f, 0.045f}}, {0.008f, 0.009f, 0.009f, 0.008f}, 6, [](int, int) { return kAsh * 0.8f; }, kStd);
    b.sphere({0, 0.058f, 0}, {0.042f, 0.018f, 0.042f}, 1, [](vec3) { return vec3(0.82f, 0.76f, 0.60f); }, kStd); // froth
}

void meshHandLantern(MeshBuilder& b) { // hangs from a ring at the origin
    const vec3 iron{0.06f, 0.055f, 0.05f};
    std::vector<vec3> ring;
    for (int i = 0; i <= 10; ++i) ring.emplace_back(0.040f * std::sin(static_cast<float>(i) * 0.2f * kPi), -0.035f + 0.040f * std::cos(static_cast<float>(i) * 0.2f * kPi), 0.0f);
    b.tube(ring, std::vector<float>(ring.size(), 0.006f), 5, [&](int, int) { return iron; }, kStd, false);
    b.cone({0, -0.145f, 0}, {0, -0.070f, 0}, 0.075f, 8, iron * 1.4f, kStd, true);
    b.tube({{0, -0.28f, 0}, {0, -0.15f, 0}}, {0.050f, 0.050f}, 8, [](int, int) { return vec3(1.0f, 0.62f, 0.25f); }, MeshMaterial::Lamp);
    for (int i = 0; i < 4; ++i) {
        const float a = (static_cast<float>(i) + 0.5f) * 0.5f * kPi;
        rod(b, {0.056f * std::cos(a), -0.29f, 0.056f * std::sin(a)}, {0.056f * std::cos(a), -0.145f, 0.056f * std::sin(a)}, 0.006f, 0.006f, iron, 5);
    }
    turned(b, {{0.060f, -0.315f}, {0.068f, -0.31f}, {0.068f, -0.288f}, {0.055f, -0.284f}}, 10, [&](int, int) { return iron * 1.4f; });
}

void meshBlanket(MeshBuilder& b) { // over somebody lying down: feet at z = 0, chin at -1.05
    const vec3 wool{0.30f, 0.09f, 0.06f}, cream{0.60f, 0.52f, 0.38f};
    constexpr int kLong = 20, kWide = 14;
    auto at = [](int i, int k) {
        const float t = static_cast<float>(i) / kLong, a = (static_cast<float>(k) / kWide - 0.5f) * kPi;
        const float w = 0.40f - 0.02f * std::cos(t * 9.0f), h = 0.335f + 0.02f * glm::smoothstep(0.25f, 0.0f, t) + 0.012f * std::sin(t * 17.0f + 2.0f * a);
        const float close = i == 0 ? 0.86f : 1.0f;
        return vec3(w * std::sin(a) * close, h * std::pow(std::max(std::cos(a), 0.0f), 0.7f) * close, 0.13f - 1.13f * t);
    };
    for (int i = 0; i < kLong; ++i)
        for (int k = 0; k < kWide; ++k) b.flatQuad(at(i, k), at(i, k + 1), at(i + 1, k + 1), at(i + 1, k), i >= kLong - 2 ? cream * 1.2f : i % 5 == 2 || k % 5 == 2 ? cream : wool, kStd);
    for (int k = 0; k < kWide; ++k) b.flatTri({0, 0, 0.13f}, at(0, k + 1), at(0, k), wool, kStd);
}

void meshApple(MeshBuilder& b) {
    b.sphere({0, 0, 0}, {0.043f, 0.040f, 0.043f}, 2, [](vec3 d) { return d.x + 0.4f * d.y > 0.55f ? vec3(0.55f, 0.42f, 0.10f) : vec3(0.52f, 0.06f, 0.035f); }, kStd);
    rod(b, {0, 0.034f, 0}, {0.006f, 0.058f, 0}, 0.004f, 0.003f, kAsh * 0.5f, 5);
}

void meshOpenBook(MeshBuilder& b) { // lies open, +Y out of the pages, +Z the top of the page, the spine at the origin
    const vec3 leather{0.22f, 0.07f, 0.05f}, paper{0.74f, 0.66f, 0.50f}, ink{0.12f, 0.09f, 0.07f};
    for (const float s : {-1.0f, 1.0f}) {
        const vec3 along = glm::normalize(vec3(s, 0.22f, 0.0f)), up = glm::normalize(vec3(-0.22f * s, 1.0f, 0.0f));
        b.box(0.075f * along, {0.078f, 0.004f, 0.105f}, leather, kStd, along, up);
        b.box(0.072f * along + 0.011f * up, {0.070f, 0.008f, 0.098f}, paper, kStd, along, up);
        for (int i = 0; i < 7; ++i) b.box(0.072f * along + 0.0195f * up + vec3(0, 0, 0.072f - 0.022f * static_cast<float>(i)), {i % 4 == 3 ? 0.036f : 0.054f, 0.0006f, 0.003f}, ink * 2.0f, kStd, along, up);
    }
}

} // namespace ocean
