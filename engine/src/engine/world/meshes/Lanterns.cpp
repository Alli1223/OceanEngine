#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// Lanterns to hold (items/Lantern.hpp). They hang from a ring at the origin; the front is +Z.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard;
const vec3 kIron{0.06f, 0.055f, 0.05f}, kBrass{0.55f, 0.35f, 0.10f}, kFlame{1.0f, 0.62f, 0.25f};

void rod(MeshBuilder& b, vec3 from, vec3 to, float r, vec3 color, int segments = 6) { b.tube({from, to}, {r, r}, segments, [&](int, int) { return color; }, kStd); }
void turned(MeshBuilder& b, const std::vector<std::pair<float, float>>& profile, int segments, vec3 color, MeshMaterial mat = kStd) { // radius, height; from below
    std::vector<vec3> spine;
    std::vector<float> radius;
    for (const auto& [r, y] : profile) spine.emplace_back(0.0f, y, 0.0f), radius.push_back(r);
    b.tube(spine, radius, segments, [&](int, int) { return color; }, mat, true, true);
}
void bail(MeshBuilder& b, float wide, float foot, float r, vec3 color) { // a handle, its top at the origin
    std::vector<vec3> arc;
    for (int i = 0; i <= 12; ++i) {
        const float a = static_cast<float>(i) / 12.0f * kPi;
        arc.emplace_back(-wide * std::cos(a), foot * (1.0f - std::sin(a)), 0.0f);
    }
    b.tube(arc, std::vector<float>(arc.size(), r), 6, [&](int, int) { return color; }, kStd);
}
} // namespace

void meshCandleLantern(MeshBuilder& b) { // tin, with a stub of candle in the open
    const vec3 tin{0.27f, 0.30f, 0.31f};
    bail(b, 0.045f, -0.075f, 0.004f, kIron);
    b.cone({0, -0.110f, 0}, {0, -0.060f, 0}, 0.056f, 6, tin, kStd, true);
    for (int i = 0; i < 6; ++i) {
        const float a = (static_cast<float>(i) + 0.5f) / 3.0f * kPi;
        rod(b, {0.046f * std::cos(a), -0.235f, 0.046f * std::sin(a)}, {0.046f * std::cos(a), -0.108f, 0.046f * std::sin(a)}, 0.0035f, tin * 0.8f, 5);
    }
    turned(b, {{0.052f, -0.250f}, {0.056f, -0.246f}, {0.054f, -0.232f}, {0.046f, -0.230f}}, 12, tin);
    turned(b, {{0.019f, -0.232f}, {0.019f, -0.182f}, {0.015f, -0.178f}}, 9, {0.82f, 0.74f, 0.56f});
    turned(b, {{0.003f, -0.178f}, {0.013f, -0.160f}, {0.008f, -0.140f}, {0.001f, -0.124f}}, 7, {1.0f, 0.66f, 0.26f}, MeshMaterial::Lamp);
}

void meshPaperLantern(MeshBuilder& b) { // on a bamboo stick, which the hand holds
    const vec3 dark{0.030f, 0.026f, 0.024f}, paper{1.0f, 0.42f, 0.30f}, bamboo{0.46f, 0.36f, 0.14f};
    b.tube({{0, -0.06f, -0.16f}, {0, 0.0f, 0.0f}, {0, 0.055f, 0.20f}, {0, 0.060f, 0.34f}}, {0.012f, 0.012f, 0.010f, 0.007f}, 7, [&](int ring, int) { return bamboo * (ring % 2 ? 0.8f : 1.1f); }, kStd);
    constexpr float kOut = 0.33f, r = 0.115f, kMiddle = -0.19f;
    rod(b, {0, 0.058f, kOut}, {0, kMiddle + 1.1f * r, kOut}, 0.0025f, dark, 4);
    constexpr int kHoops = 7;
    std::vector<vec3> spine;
    std::vector<float> radius;
    for (int i = 0; i <= 2 * kHoops; ++i) {
        const float v = static_cast<float>(i) / kHoops - 1.0f;
        spine.emplace_back(0.0f, kMiddle + 1.12f * r * v, kOut);
        radius.push_back(r * std::pow(1.0f - 0.82f * std::pow(std::abs(v), 2.6f), 0.5f) * (i % 2 ? 0.965f : 1.0f));
    }
    b.tube(spine, radius, 14, [&](int i, int) { return paper * (i % 2 ? 1.0f : 0.82f); }, MeshMaterial::Lantern, false, true);
    for (const float s : {-1.0f, 1.0f}) b.tube({{0, kMiddle + (s * 1.16f - 0.06f) * r, kOut}, {0, kMiddle + (s * 1.16f + 0.06f) * r, kOut}}, {0.5f * r, 0.5f * r}, 12, [&](int, int) { return dark; }, kStd, true, true);
    b.tube({{0, kMiddle - 1.2f * r, kOut}, {0, kMiddle - 1.95f * r, kOut}}, {0.10f * r, 0.07f * r}, 5, [](int, int) { return vec3(0.42f, 0.07f, 0.045f); }, kStd);
}

void meshBullseyeLantern(MeshBuilder& b) { // a can with one great lens
    const vec3 black{0.045f, 0.05f, 0.055f};
    bail(b, 0.055f, -0.085f, 0.005f, kBrass);
    turned(b, {{0.066f, -0.300f}, {0.070f, -0.295f}, {0.066f, -0.285f}, {0.064f, -0.125f}, {0.068f, -0.120f}, {0.050f, -0.100f}, {0.030f, -0.085f}, {0.034f, -0.072f}, {0.012f, -0.062f}}, 16, black);
    for (const float y : {-0.283f, -0.127f}) turned(b, {{0.066f, y - 0.006f}, {0.069f, y}, {0.066f, y + 0.006f}}, 16, kBrass);
    b.tube({{0, -0.205f, 0.055f}, {0, -0.205f, 0.092f}}, {0.050f, 0.054f}, 16, [](int, int) { return kBrass; }, kStd, true, true);
    b.sphere({0, -0.205f, 0.086f}, {0.044f, 0.044f, 0.026f}, 2, [](vec3) { return vec3(1.0f, 0.84f, 0.56f); }, MeshMaterial::Lamp);
}

void meshGlowJar(MeshBuilder& b) { // a preserving jar on a cord
    const vec3 cord{0.48f, 0.36f, 0.18f};
    bail(b, 0.046f, -0.080f, 0.004f, cord);
    turned(b, {{0.048f, -0.096f}, {0.050f, -0.090f}, {0.050f, -0.072f}, {0.044f, -0.068f}}, 14, kBrass * 0.8f);
    turned(b, {{0.053f, -0.106f}, {0.054f, -0.101f}, {0.050f, -0.096f}}, 12, cord);
    turned(b, {{0.050f, -0.270f}, {0.064f, -0.262f}, {0.068f, -0.240f}, {0.068f, -0.140f}, {0.058f, -0.115f}, {0.048f, -0.104f}}, 16, {0.16f, 0.80f, 1.0f}, MeshMaterial::Lantern);
    for (int i = 0; i < 16; ++i) { // the brighter ones, against the glass
        const float a = 2.399963f * static_cast<float>(i), y = -0.250f + 0.0078f * static_cast<float>(i);
        b.sphere({0.066f * std::cos(a), y, 0.066f * std::sin(a)}, vec3(0.0045f + 0.002f * static_cast<float>(i % 3)), 1, [](vec3) { return vec3(0.65f, 1.0f, 0.95f); }, MeshMaterial::Lamp);
    }
}

void meshStormLantern(MeshBuilder& b) { // brass, its tall glass in a cage
    bail(b, 0.085f, -0.145f, 0.006f, kBrass);
    turned(b, {{0.080f, -0.440f}, {0.088f, -0.432f}, {0.086f, -0.385f}, {0.060f, -0.365f}, {0.052f, -0.350f}}, 18, kBrass);
    turned(b, {{0.046f, -0.352f}, {0.060f, -0.320f}, {0.064f, -0.285f}, {0.054f, -0.235f}, {0.044f, -0.205f}}, 16, {1.0f, 0.74f, 0.42f}, MeshMaterial::Lamp);
    turned(b, {{0.050f, -0.208f}, {0.070f, -0.198f}, {0.062f, -0.170f}, {0.040f, -0.150f}, {0.040f, -0.125f}, {0.052f, -0.120f}, {0.030f, -0.100f}, {0.008f, -0.094f}}, 16, kBrass);
    for (int i = 0; i < 6; ++i) {
        const float a = static_cast<float>(i) / 3.0f * kPi, x = std::cos(a), z = std::sin(a);
        b.tube({{0.074f * x, -0.378f, 0.074f * z}, {0.082f * x, -0.285f, 0.082f * z}, {0.066f * x, -0.192f, 0.066f * z}}, {0.004f, 0.004f, 0.004f}, 5, [](int, int) { return kBrass * 0.8f; }, kStd);
    }
    std::vector<vec3> hoop;
    for (int i = 0; i <= 18; ++i) hoop.emplace_back(0.082f * std::cos(static_cast<float>(i) / 9.0f * kPi), -0.285f, 0.082f * std::sin(static_cast<float>(i) / 9.0f * kPi));
    b.tube(hoop, std::vector<float>(hoop.size(), 0.004f), 5, [](int, int) { return kBrass * 0.8f; }, kStd, false);
}

} // namespace ocean
