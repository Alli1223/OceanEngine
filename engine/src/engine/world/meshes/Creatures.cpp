#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// Small creatures to catch, on land and in rock pools. They face +Z and are a good deal larger than
// life, with eyes to match. Fliers and swimmers are made around y = 0, the others stand on it.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard, kShiny = MeshMaterial::Metal, kGlowing = MeshMaterial::Tender;
std::function<vec3(vec3)> plain(vec3 c) { return [c](vec3) { return c; }; }
void ball(MeshBuilder& b, vec3 at, vec3 radii, vec3 color, MeshMaterial mat = kStd, int detail = 2) { b.sphere(at, radii, detail, plain(color), mat); }
void line(MeshBuilder& b, const std::vector<vec3>& way, float r0, float r1, vec3 color, MeshMaterial mat = kStd) {
    std::vector<float> radius;
    for (size_t i = 0; i < way.size(); ++i) radius.push_back(glm::mix(r0, r1, static_cast<float>(i) / static_cast<float>(way.size() - 1)));
    b.tube(way, radius, 5, [&](int, int) { return color; }, mat, true, true);
}
void eyes(MeshBuilder& b, vec3 at, float r, MeshMaterial mat = kStd) { // at: the left one
    for (const float s : {1.0f, -1.0f}) {
        const vec3 p{s * at.x, at.y, at.z};
        ball(b, p, vec3(r), {0.92f, 0.92f, 0.88f}, mat, 1);
        ball(b, p + vec3(0.25f * s, 0.10f, 0.62f) * r, vec3(0.62f * r), {0.012f, 0.012f, 0.018f}, mat, 1);
        ball(b, p + vec3(0.35f * s, 0.55f, 1.08f) * r, vec3(0.17f * r), {1.0f, 1.0f, 1.0f}, mat, 0);
    }
}
void legs(MeshBuilder& b, float wide, float high, float length, vec3 color, float r = 0.0035f) {
    for (const float s : {1.0f, -1.0f})
        for (int i = -1; i <= 1; ++i) {
            const float z = 0.32f * length * static_cast<float>(i);
            line(b, {{0.5f * s * wide, high, z}, {s * wide * 1.15f, high * 1.25f, z * 1.35f}, {s * wide * 1.55f, 0.0f, z * 1.7f}}, r, 0.7f * r, color);
        }
}
void feelers(MeshBuilder& b, vec3 from, float length, vec3 color, bool knobs) {
    for (const float s : {1.0f, -1.0f}) {
        const vec3 tip = from + vec3(0.42f * s, 0.55f, 0.72f) * length;
        line(b, {from + vec3(0.10f * s * length, 0, 0), from + vec3(0.22f * s, 0.42f, 0.35f) * length, tip}, 0.0028f, 0.002f, color);
        if (knobs) ball(b, tip, vec3(0.0065f), color, kStd, 1);
    }
}

// A wing as a fan of flat pieces: outline from the root, colour by how far out. Seen from above and below.
void wing(MeshBuilder& b, const std::vector<vec3>& outline, const std::function<vec3(float out, size_t piece)>& color, bool flaps = true) {
    const MeshMaterial mat = flaps ? MeshMaterial::Wing : kStd;
    const vec3 root = outline[0];
    for (const float s : {1.0f, -1.0f}) {
        const uint32_t first = b.vertexCount();
        const auto at = [&](vec3 p) { return vec3(s * p.x, p.y, p.z); };
        for (size_t i = 1; i + 1 < outline.size(); ++i) {
            const vec3 p = outline[i], q = outline[i + 1];
            constexpr std::array<float, 4> kBands{0.0f, 0.62f, 0.86f, 1.0f};
            for (size_t k = 0; k + 1 < kBands.size(); ++k) {
                const vec3 a0 = glm::mix(root, p, kBands[k]), a1 = glm::mix(root, p, kBands[k + 1]), b0 = glm::mix(root, q, kBands[k]), b1 = glm::mix(root, q, kBands[k + 1]);
                const vec3 c = color(kBands[k + 1], i);
                for (const bool under : {false, true}) {
                    const vec3 down{0, under ? -0.0015f : 0.0015f, 0};
                    if (under == (s > 0.0f)) b.flatQuad(at(a0) + down, at(a1) + down, at(b1) + down, at(b0) + down, c, mat);
                    else b.flatQuad(at(b0) + down, at(b1) + down, at(a1) + down, at(a0) + down, c, mat);
                }
            }
        }
        if (flaps) b.setSway(first, [](vec3 p) { return p.x; });
    }
}
void spot(MeshBuilder& b, vec3 at, float r, vec3 color, MeshMaterial mat = MeshMaterial::Wing, float lift = 0.003f) { // on both wings, on top
    for (const float s : {1.0f, -1.0f}) {
        const uint32_t first = b.vertexCount();
        const vec3 c{s * at.x, at.y + lift, at.z};
        for (int i = 0; i < 9; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 9.0f, e = a + 2.0f * kPi / 9.0f;
            b.flatTri(c, c + aroundY(e, r), c + aroundY(a, r), color, mat);
        }
        if (mat == MeshMaterial::Wing) b.setSway(first, [](vec3 p) { return p.x; });
        else b.setSway(first, 0.0f);
    }
}
struct Moth {
    vec3 fore, hind, edge, body;
    bool furry = false;
    float tail = 0.0f; // how far the hind wings are drawn out
};
void butterfly(MeshBuilder& b, const Moth& m) {
    const auto tone = [&](vec3 c) { return [c, &m](float out, size_t piece) { return out > 0.9f ? m.edge : out > 0.7f ? glm::mix(c, m.edge, 0.25f) * 1.15f : c * (piece % 2 ? 0.94f : 1.06f); }; };
    wing(b, {{0.012f, 0.006f, 0.02f}, {0.045f, 0.010f, 0.115f}, {0.115f, 0.014f, 0.140f}, {0.175f, 0.016f, 0.118f}, {0.172f, 0.014f, 0.060f}, {0.125f, 0.010f, 0.012f}, {0.050f, 0.008f, 0.0f}}, tone(m.fore));
    wing(b, {{0.010f, 0.002f, 0.0f}, {0.095f, 0.004f, 0.012f}, {0.138f, 0.004f, -0.035f}, {0.120f, 0.003f, -0.088f}, {0.072f, 0.002f, -0.112f - m.tail}, {0.036f, 0.002f, -0.080f - 0.3f * m.tail}, {0.014f, 0.002f, -0.03f}}, tone(m.hind));
    ball(b, {0, 0.0f, 0.03f}, m.furry ? vec3(0.026f, 0.025f, 0.034f) : vec3(0.015f, 0.016f, 0.032f), m.body * (m.furry ? 1.25f : 1.0f));
    ball(b, {0, -0.002f, -0.035f}, m.furry ? vec3(0.018f, 0.018f, 0.050f) : vec3(0.011f, 0.011f, 0.052f), m.body);
    ball(b, {0, 0.006f, 0.066f}, vec3(0.018f), m.body * 1.1f);
    eyes(b, {0.011f, 0.012f, 0.078f}, 0.0085f);
    feelers(b, {0, 0.018f, 0.074f}, 0.070f, m.body * 0.7f, !m.furry);
}
void beetle(MeshBuilder& b, vec3 radii, const std::function<vec3(vec3)>& shell, vec3 head, MeshMaterial mat) {
    legs(b, 0.95f * radii.x, 0.55f * radii.y, 2.0f * radii.z, {0.03f, 0.025f, 0.025f});
    b.sphere({0, 0.75f * radii.y, -0.15f * radii.z}, radii, 3, shell, mat);
    b.box({0, 1.73f * radii.y, -0.2f * radii.z}, {0.0016f, 0.004f, 0.70f * radii.z}, {0.01f, 0.01f, 0.012f}, kStd);
    ball(b, {0, 0.68f * radii.y, 0.78f * radii.z}, vec3(0.62f, 0.62f, 0.36f) * radii, head, mat);
}

void creatureShell(MeshBuilder& b) { // of the hermit crab: a spiral
    for (int i = 0; i < 13; ++i) {
        const float t = static_cast<float>(i) / 12.0f, a = 7.4f * t, r = 0.060f * (1.0f - 0.80f * t);
        ball(b, vec3(0.036f * (1.0f - t) * std::sin(a), 0.068f + 0.050f * t + 0.022f * (1.0f - t) * std::cos(a), -0.028f - 0.060f * t), vec3(r), i % 2 ? vec3(0.86f, 0.50f, 0.30f) : vec3(0.92f, 0.80f, 0.62f), kStd, 2);
    }
}
} // namespace

void meshCreature(MeshBuilder& b, FindKind kind) {
    using K = FindKind;
    const vec3 black{0.016f, 0.014f, 0.018f};
    switch (kind) {
    case K::Ladybird:
        beetle(b, {0.058f, 0.050f, 0.066f}, [](vec3 d) { return d.y < -0.1f ? vec3(0.02f) : vec3(0.80f, 0.045f, 0.025f); }, black, kShiny);
        for (const auto& [x, z] : {std::pair(0.030f, 0.026f), std::pair(0.040f, -0.016f), std::pair(0.022f, -0.044f)})
            for (const float s : {1.0f, -1.0f}) {
                const vec3 d = glm::normalize(vec3(s * x / 0.058f, std::sqrt(std::max(1.0f - x * x / 0.00336f - z * z / 0.00436f, 0.05f)), z / 0.066f));
                ball(b, vec3(0, 0.0375f, -0.010f) + d * vec3(0.058f, 0.050f, 0.066f), {0.0115f, 0.0055f, 0.0115f}, black, kShiny, 1);
            }
        eyes(b, {0.019f, 0.050f, 0.064f}, 0.0125f), feelers(b, {0, 0.056f, 0.066f}, 0.036f, black, true);
        break;
    case K::PeacockButterfly:
        butterfly(b, {.fore = {0.66f, 0.10f, 0.035f}, .hind = {0.60f, 0.095f, 0.04f}, .edge = {0.10f, 0.055f, 0.04f}, .body = {0.09f, 0.055f, 0.035f}});
        spot(b, {0.132f, 0.013f, 0.100f}, 0.026f, {0.95f, 0.72f, 0.22f}), spot(b, {0.134f, 0.013f, 0.100f}, 0.018f, {0.06f, 0.14f, 0.52f}, MeshMaterial::Wing, 0.005f), spot(b, {0.136f, 0.013f, 0.104f}, 0.008f, {0.75f, 0.88f, 1.0f}, MeshMaterial::Wing, 0.007f);
        spot(b, {0.095f, 0.004f, -0.058f}, 0.026f, {0.88f, 0.80f, 0.60f}), spot(b, {0.095f, 0.004f, -0.058f}, 0.018f, {0.05f, 0.20f, 0.62f}, MeshMaterial::Wing, 0.005f);
        break;
    case K::BlueMorpho:
        butterfly(b, {.fore = {0.02f, 0.26f, 0.88f}, .hind = {0.03f, 0.36f, 0.95f}, .edge = {0.012f, 0.014f, 0.035f}, .body = {0.03f, 0.03f, 0.04f}});
        for (const vec3 p : {vec3(0.160f, 0.014f, 0.108f), vec3(0.164f, 0.013f, 0.075f), vec3(0.120f, 0.004f, -0.060f)}) spot(b, p, 0.007f, {0.9f, 0.95f, 1.0f});
        break;
    case K::EmberMoth:
        butterfly(b, {.fore = {0.15f, 0.045f, 0.035f}, .hind = {0.62f, 0.13f, 0.02f}, .edge = {0.92f, 0.34f, 0.04f}, .body = {0.20f, 0.075f, 0.05f}, .furry = true});
        spot(b, {0.115f, 0.012f, 0.085f}, 0.020f, {1.0f, 0.55f, 0.10f}), spot(b, {0.082f, 0.004f, -0.045f}, 0.018f, {1.0f, 0.72f, 0.20f});
        for (int i = 0; i < 3; ++i) { const uint32_t f = b.vertexCount(); ball(b, {0, 0.008f, -0.022f - 0.022f * static_cast<float>(i)}, vec3(0.013f - 0.002f * static_cast<float>(i)), {1.0f, 0.36f, 0.05f}, kGlowing, 1); b.setSway(f, 1.0f); }
        break;
    case K::FrostMoth:
        butterfly(b, {.fore = {0.74f, 0.86f, 0.95f}, .hind = {0.82f, 0.90f, 0.96f}, .edge = {0.36f, 0.62f, 0.86f}, .body = {0.80f, 0.84f, 0.88f}, .furry = true});
        for (const vec3 p : {vec3(0.120f, 0.013f, 0.090f), vec3(0.088f, 0.004f, -0.050f)}) spot(b, p, 0.017f, {0.24f, 0.52f, 0.86f}), spot(b, p, 0.008f, {1.0f, 1.0f, 1.0f}, MeshMaterial::Wing, 0.005f);
        break;
    case K::SilkMoth:
        butterfly(b, {.fore = {0.28f, 0.62f, 0.34f}, .hind = {0.32f, 0.66f, 0.38f}, .edge = {0.78f, 0.34f, 0.50f}, .body = {0.72f, 0.66f, 0.52f}, .furry = true, .tail = 0.10f});
        for (const vec3 p : {vec3(0.118f, 0.013f, 0.084f), vec3(0.082f, 0.004f, -0.042f)}) spot(b, p, 0.015f, {0.94f, 0.76f, 0.30f}), spot(b, p, 0.008f, {0.20f, 0.10f, 0.22f}, MeshMaterial::Wing, 0.005f);
        break;
    case K::Dragonfly:
        for (int i = 0; i < 9; ++i) ball(b, {0, -0.002f * static_cast<float>(i), -0.030f - 0.024f * static_cast<float>(i)}, vec3(0.0135f - 0.0007f * static_cast<float>(i)) * vec3(1, 1, 1.2f), i % 2 ? vec3(0.02f, 0.18f, 0.26f) : vec3(0.03f, 0.52f, 0.62f), kShiny, 1);
        ball(b, {0, 0.004f, 0.006f}, {0.023f, 0.024f, 0.036f}, {0.04f, 0.46f, 0.50f}, kShiny);
        for (const float s : {1.0f, -1.0f}) ball(b, {0.016f * s, 0.012f, 0.050f}, {0.0185f, 0.0185f, 0.017f}, {0.10f, 0.72f, 0.42f}, kShiny), ball(b, {0.021f * s, 0.022f, 0.062f}, vec3(0.0045f), vec3(1.0f), kStd, 0);
        for (const auto& [z, back] : {std::pair(0.022f, 0.03f), std::pair(-0.012f, -0.03f)})
            wing(b, {{0.010f, 0.022f, z}, {0.070f, 0.024f, z + 0.022f + back}, {0.150f, 0.026f, z + 0.018f + back}, {0.172f, 0.026f, z + back}, {0.150f, 0.025f, z - 0.018f + back}, {0.060f, 0.023f, z - 0.020f + 0.5f * back}}, [](float out, size_t piece) { return out > 0.9f && piece == 3 ? vec3(0.05f, 0.16f, 0.22f) : vec3(0.66f, 0.88f, 0.94f) * (piece % 2 ? 0.92f : 1.05f); });
        break;
    case K::Grasshopper: {
        const vec3 green{0.26f, 0.56f, 0.07f};
        ball(b, {0, 0.052f, -0.022f}, {0.021f, 0.023f, 0.074f}, green), ball(b, {0, 0.063f, -0.036f}, {0.018f, 0.016f, 0.078f}, green * 0.72f);
        ball(b, {0, 0.060f, 0.045f}, {0.023f, 0.026f, 0.026f}, green * 1.15f), ball(b, {0, 0.064f, 0.073f}, {0.019f, 0.024f, 0.018f}, green * 1.2f);
        eyes(b, {0.0155f, 0.078f, 0.078f}, 0.0105f), feelers(b, {0, 0.084f, 0.080f}, 0.095f, green * 0.6f, false);
        for (const float s : {1.0f, -1.0f}) {
            line(b, {{0.018f * s, 0.050f, 0.0f}, {0.048f * s, 0.112f, -0.058f}}, 0.0115f, 0.006f, green * 0.95f), line(b, {{0.048f * s, 0.112f, -0.058f}, {0.052f * s, 0.0f, -0.092f}, {0.054f * s, 0.0f, -0.070f}}, 0.0048f, 0.003f, {0.62f, 0.22f, 0.08f});
            for (const float z : {0.03f, 0.055f}) line(b, {{0.014f * s, 0.046f, z}, {0.036f * s, 0.044f, z + 0.012f}, {0.042f * s, 0.0f, z + 0.020f}}, 0.004f, 0.0028f, green * 0.8f);
        }
        break;
    }
    case K::StagBeetle:
        beetle(b, {0.058f, 0.045f, 0.082f}, [](vec3 d) { return glm::mix(vec3(0.085f, 0.022f, 0.012f), vec3(0.26f, 0.070f, 0.030f), std::clamp(d.y, 0.0f, 1.0f)); }, {0.055f, 0.020f, 0.016f}, kShiny);
        ball(b, {0, 0.032f, 0.090f}, {0.036f, 0.024f, 0.022f}, {0.055f, 0.020f, 0.016f}, kShiny);
        for (const float s : {1.0f, -1.0f}) {
            line(b, {{0.018f * s, 0.034f, 0.100f}, {0.050f * s, 0.042f, 0.135f}, {0.044f * s, 0.052f, 0.172f}, {0.018f * s, 0.058f, 0.190f}}, 0.0105f, 0.0045f, {0.30f, 0.060f, 0.022f}, kShiny);
            line(b, {{0.048f * s, 0.045f, 0.150f}, {0.026f * s, 0.048f, 0.156f}}, 0.0055f, 0.003f, {0.30f, 0.060f, 0.022f}, kShiny);
        }
        eyes(b, {0.030f, 0.046f, 0.094f}, 0.0095f);
        break;
    case K::JewelBeetle:
        beetle(b, {0.044f, 0.040f, 0.076f}, [](vec3 d) { return d.z > 0.35f ? vec3(0.80f, 0.30f, 0.05f) : std::abs(d.x) > 0.52f ? vec3(0.62f, 0.05f, 0.42f) : d.z > -0.25f ? vec3(0.03f, 0.62f, 0.32f) : vec3(0.03f, 0.34f, 0.72f); }, {0.05f, 0.50f, 0.42f}, kShiny);
        eyes(b, {0.021f, 0.040f, 0.078f}, 0.0105f), feelers(b, {0, 0.045f, 0.080f}, 0.045f, black, false);
        break;
    case K::Cicada:
        ball(b, {0, 0.034f, -0.022f}, {0.030f, 0.028f, 0.062f}, {0.16f, 0.20f, 0.08f}), ball(b, {0, 0.040f, 0.038f}, {0.037f, 0.030f, 0.030f}, {0.24f, 0.34f, 0.12f});
        eyes(b, {0.035f, 0.044f, 0.054f}, 0.0125f), legs(b, 0.030f, 0.025f, 0.10f, {0.14f, 0.12f, 0.05f});
        wing(b, {{0.016f, 0.058f, 0.030f}, {0.050f, 0.046f, 0.020f}, {0.066f, 0.030f, -0.040f}, {0.050f, 0.022f, -0.112f}, {0.024f, 0.036f, -0.122f}, {0.004f, 0.062f, -0.050f}}, [](float out, size_t piece) { return out > 0.9f ? vec3(0.42f, 0.30f, 0.12f) : vec3(0.76f, 0.86f, 0.74f) * (piece % 2 ? 0.88f : 1.04f); }, false);
        break;
    case K::Firefly: {
        ball(b, {0, 0.006f, 0.006f}, {0.017f, 0.015f, 0.030f}, {0.07f, 0.045f, 0.035f}), ball(b, {0, 0.006f, 0.040f}, vec3(0.014f), {0.62f, 0.16f, 0.05f});
        eyes(b, {0.0095f, 0.012f, 0.050f}, 0.0072f), feelers(b, {0, 0.018f, 0.046f}, 0.035f, black, false);
        ball(b, {0, 0.0f, -0.036f}, {0.021f, 0.020f, 0.027f}, {0.72f, 1.0f, 0.18f}, MeshMaterial::Lamp);
        wing(b, {{0.006f, 0.018f, 0.018f}, {0.046f, 0.024f, 0.034f}, {0.076f, 0.026f, 0.012f}, {0.054f, 0.022f, -0.018f}}, [](float, size_t) { return vec3(0.80f, 0.84f, 0.78f); });
        break;
    }

    case K::Starfish: {
        constexpr int kArms = 5;
        const vec3 orange{0.95f, 0.30f, 0.07f};
        for (int i = 0; i < kArms; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / kArms;
            std::vector<vec3> way;
            for (int k = 0; k <= 5; ++k) { const float t = static_cast<float>(k) / 5.0f; way.push_back(aroundY(a + 0.16f * t, 0.012f + 0.105f * t, 0.020f * (1.0f - 0.55f * t))); }
            line(b, way, 0.029f, 0.011f, orange);
            for (int k = 1; k <= 4; ++k) ball(b, way[static_cast<size_t>(k)] + vec3(0, 0.026f - 0.0042f * static_cast<float>(k), 0), vec3(0.0058f), {1.0f, 0.80f, 0.55f}, kStd, 1);
        }
        ball(b, {0, 0.020f, 0}, {0.036f, 0.026f, 0.036f}, orange * 1.05f), eyes(b, {0.0125f, 0.046f, 0.017f}, 0.0085f);
        break;
    }
    case K::HermitCrab: {
        creatureShell(b);
        const vec3 red{0.86f, 0.20f, 0.09f};
        ball(b, {0, 0.032f, 0.040f}, {0.034f, 0.024f, 0.030f}, red);
        for (const float s : {1.0f, -1.0f}) {
            line(b, {{0.014f * s, 0.045f, 0.052f}, {0.017f * s, 0.082f, 0.062f}}, 0.0042f, 0.0036f, red), line(b, {{0.026f * s, 0.028f, 0.052f}, {0.052f * s, 0.026f, 0.072f}}, 0.0085f, 0.0085f, red);
            const float big = s > 0.0f ? 1.25f : 0.9f;
            ball(b, {0.056f * s, 0.030f, 0.090f}, vec3(0.017f, 0.015f, 0.024f) * big, red * 1.15f), b.cone({0.050f * s, 0.032f, 0.104f}, {0.044f * s, 0.036f, 0.104f + 0.030f * big}, 0.0085f * big, 6, red * 1.15f, kStd), b.cone({0.063f * s, 0.032f, 0.104f}, {0.062f * s, 0.036f, 0.104f + 0.027f * big}, 0.0085f * big, 6, red, kStd);
            for (int i = 0; i < 2; ++i) line(b, {{0.026f * s, 0.024f, 0.036f - 0.022f * static_cast<float>(i)}, {0.062f * s, 0.040f, 0.034f - 0.030f * static_cast<float>(i)}, {0.078f * s, 0.0f, 0.036f - 0.038f * static_cast<float>(i)}}, 0.0058f, 0.003f, red * 0.9f);
        }
        eyes(b, {0.017f, 0.090f, 0.063f}, 0.0115f);
        break;
    }
    case K::SeaUrchin: {
        ball(b, {0, 0.045f, 0}, {0.050f, 0.040f, 0.050f}, {0.30f, 0.07f, 0.38f});
        for (int i = 0; i < 64; ++i) {
            const float y = 1.0f - 1.55f * (static_cast<float>(i) + 0.5f) / 64.0f, r = std::sqrt(std::max(1.0f - y * y, 0.0f)), a = 2.39996f * static_cast<float>(i);
            const vec3 d{r * std::cos(a), y, r * std::sin(a)}, from = vec3(0, 0.045f, 0) + d * vec3(0.046f, 0.036f, 0.046f);
            if (d.z > 0.72f && std::abs(d.x) < 0.5f && d.y > 0.0f && d.y < 0.6f) continue; // it wants to see
            vec3 tip = from + d * 0.050f;
            tip.y = std::max(tip.y, 0.002f);
            b.cone(from, tip, 0.0052f, 4, i % 3 ? vec3(0.52f, 0.16f, 0.62f) : vec3(0.72f, 0.36f, 0.80f), kStd);
        }
        eyes(b, {0.016f, 0.058f, 0.043f}, 0.0125f), ball(b, {0.004f, 0.094f, -0.004f}, {0.021f, 0.011f, 0.018f}, {0.72f, 0.62f, 0.46f}, kStd, 1);
        break;
    }
    case K::Shrimp: {
        const vec3 rosy{1.0f, 0.55f, 0.44f}, band{0.90f, 0.14f, 0.12f};
        const uint32_t first = b.vertexCount();
        for (int i = 0; i < 8; ++i) {
            const float t = static_cast<float>(i) / 7.0f;
            ball(b, {0, 0.020f * std::sin(2.6f * t) - 0.030f * t * t, 0.052f - 0.125f * t}, vec3(0.0225f - 0.011f * t) * vec3(1, 1.1f, 1), i % 2 ? band : rosy, MeshMaterial::Creature);
        }
        for (const float s : {1.0f, -1.0f}) {
            b.flatTri({0, -0.012f, -0.072f}, {0.036f * s, -0.018f, -0.112f}, {0.006f * s, -0.018f, -0.118f}, band, MeshMaterial::Creature, {0, 2, 0}), b.flatTri({0, -0.012f, -0.072f}, {0.006f * s, -0.018f, -0.118f}, {0.036f * s, -0.018f, -0.112f}, band, MeshMaterial::Creature, {0, -2, 0});
            line(b, {{0.006f * s, 0.010f, 0.070f}, {0.030f * s, 0.040f, 0.115f}, {0.062f * s, 0.038f, 0.135f}}, 0.0022f, 0.0014f, band, MeshMaterial::Creature);
            for (int i = 0; i < 4; ++i) line(b, {{0.008f * s, -0.006f, 0.040f - 0.017f * static_cast<float>(i)}, {0.020f * s, -0.036f, 0.046f - 0.019f * static_cast<float>(i)}}, 0.0026f, 0.0016f, rosy, MeshMaterial::Creature);
        }
        eyes(b, {0.0165f, 0.016f, 0.066f}, 0.0098f, MeshMaterial::Creature);
        b.setSway(first, [](vec3 p) { return std::clamp((0.05f - p.z) / 0.17f, 0.0f, 1.0f); });
        break;
    }
    case K::Blenny: {
        const vec3 gold{0.95f, 0.66f, 0.12f}, blue{0.10f, 0.34f, 0.66f};
        const uint32_t first = b.vertexCount();
        b.sphere({0, 0, -0.008f}, {0.027f, 0.031f, 0.088f}, 3, [&](vec3 d) { return d.y < -0.45f ? vec3(0.95f, 0.86f, 0.62f) : std::sin(15.0f * d.z + 1.0f) > 0.25f ? blue : gold; }, MeshMaterial::Creature);
        ball(b, {0, 0.004f, 0.058f}, {0.030f, 0.033f, 0.030f}, gold, MeshMaterial::Creature);
        ball(b, {0, -0.012f, 0.086f}, {0.015f, 0.0055f, 0.007f}, {0.86f, 0.32f, 0.24f}, MeshMaterial::Creature, 1);
        const auto fin = [&](vec3 p, vec3 q, vec3 r, vec3 c) { b.flatTri(p, q, r, c, MeshMaterial::Creature), b.flatTri(p, r, q, c, MeshMaterial::Creature); };
        for (int i = 0; i < 6; ++i) { const float z = 0.040f - 0.021f * static_cast<float>(i); fin({0, 0.022f, z}, {0, 0.058f - 0.003f * static_cast<float>(i), z - 0.014f}, {0, 0.020f, z - 0.022f}, i % 2 ? blue : vec3(1.0f, 0.46f, 0.12f)); }
        fin({0, 0.0f, -0.084f}, {0, 0.034f, -0.132f}, {0, -0.030f, -0.130f}, {1.0f, 0.46f, 0.12f});
        for (const float s : {1.0f, -1.0f}) fin({0.024f * s, -0.004f, 0.040f}, {0.064f * s, -0.004f, 0.020f}, {0.056f * s, -0.024f, -0.006f}, {1.0f, 0.46f, 0.12f}), line(b, {{0.013f * s, 0.034f, 0.068f}, {0.020f * s, 0.056f, 0.066f}}, 0.0035f, 0.002f, blue, MeshMaterial::Creature);
        eyes(b, {0.0195f, 0.023f, 0.072f}, 0.0145f, MeshMaterial::Creature);
        b.setSway(first, [](vec3 p) { return std::clamp((0.05f - p.z) / 0.18f, 0.0f, 1.0f); });
        break;
    }
    case K::SeaSlug: {
        const vec3 violet{0.36f, 0.16f, 0.82f}, frill{1.0f, 0.56f, 0.10f};
        for (int i = 0; i < 9; ++i) { const float t = static_cast<float>(i) / 8.0f; ball(b, {0.007f * std::sin(5.0f * t), 0.021f, 0.066f - 0.140f * t}, vec3(0.031f, 0.025f, 0.027f) * (0.62f + 0.40f * std::sin(kPi * (0.18f + 0.70f * t))), violet); }
        for (int i = 0; i < 26; ++i) { const float a = 2.0f * kPi * static_cast<float>(i) / 26.0f; ball(b, {0.036f * std::cos(a), 0.009f, 0.082f * std::sin(a) - 0.004f}, vec3(0.0105f, 0.0065f, 0.0105f), i % 2 ? frill : vec3(1.0f, 0.90f, 0.50f), kStd, 1); }
        for (const float s : {1.0f, -1.0f}) line(b, {{0.013f * s, 0.036f, 0.056f}, {0.020f * s, 0.075f, 0.066f}}, 0.0065f, 0.0052f, frill);
        { const uint32_t first = b.vertexCount();
          for (int i = 0; i < 9; ++i) { const float a = 2.0f * kPi * static_cast<float>(i) / 9.0f; line(b, {{0.008f * std::cos(a), 0.040f, -0.042f + 0.008f * std::sin(a)}, {0.028f * std::cos(a), 0.078f, -0.044f + 0.028f * std::sin(a)}}, 0.0052f, 0.0028f, {1.0f, 0.72f, 0.26f}, kGlowing); }
          b.setSway(first, [](vec3 p) { return std::clamp((p.y - 0.04f) / 0.04f, 0.0f, 1.0f); }); }
        eyes(b, {0.0125f, 0.031f, 0.080f}, 0.0082f);
        break;
    }
    case K::Seahorse: {
        const vec3 lemon{0.98f, 0.74f, 0.14f}, rust{0.92f, 0.40f, 0.08f};
        const std::vector<vec3> back{{0, 0.076f, 0.004f}, {0, 0.050f, -0.012f}, {0, 0.018f, -0.012f}, {0, -0.016f, 0.004f}, {0, -0.050f, 0.004f}, {0, -0.078f, -0.012f}, {0, -0.090f, -0.034f}, {0, -0.078f, -0.050f}, {0, -0.064f, -0.040f}, {0, -0.068f, -0.030f}};
        const std::array<float, 10> wide{0.017f, 0.020f, 0.028f, 0.026f, 0.017f, 0.012f, 0.0095f, 0.008f, 0.0065f, 0.005f};
        for (size_t i = 0; i + 1 < back.size(); ++i)
            for (int k = 0; k < 3; ++k) { const float t = static_cast<float>(k) / 3.0f; ball(b, glm::mix(back[i], back[i + 1], t), vec3(glm::mix(wide[i], wide[i + 1], t)) * vec3(0.86f, 1, 1), k ? lemon : rust, kStd, 1); }
        ball(b, {0, 0.094f, 0.014f}, {0.021f, 0.022f, 0.026f}, lemon), line(b, {{0, 0.088f, 0.032f}, {0, 0.080f, 0.066f}}, 0.0095f, 0.0085f, lemon), ball(b, {0, 0.080f, 0.067f}, vec3(0.0105f), rust, kStd, 1);
        for (int i = 0; i < 4; ++i) b.cone({0, 0.108f, 0.012f - 0.010f * static_cast<float>(i)}, {0, 0.134f - 0.004f * static_cast<float>(i), 0.006f - 0.016f * static_cast<float>(i)}, 0.007f, 5, rust, kStd);
        for (const float s : {1.0f, -1.0f}) b.flatTri({0.004f * s, 0.034f, -0.030f}, {0.024f * s, 0.044f, -0.060f}, {0.016f * s, 0.008f, -0.054f}, {1.0f, 0.88f, 0.50f}, kStd), b.flatTri({0.004f * s, 0.034f, -0.030f}, {0.016f * s, 0.008f, -0.054f}, {0.024f * s, 0.044f, -0.060f}, {1.0f, 0.88f, 0.50f}, kStd);
        eyes(b, {0.0165f, 0.098f, 0.026f}, 0.0105f);
        break;
    }
    case K::Octopus: {
        const vec3 coral{0.95f, 0.30f, 0.34f};
        ball(b, {0, 0.084f, -0.010f}, {0.050f, 0.056f, 0.052f}, coral), ball(b, {0, 0.042f, 0.004f}, {0.040f, 0.026f, 0.038f}, coral * 0.92f);
        for (const auto& [x, y, z] : {std::array{0.022f, 0.132f, -0.018f}, std::array{-0.028f, 0.122f, -0.030f}, std::array{0.0f, 0.120f, -0.052f}, std::array{0.040f, 0.104f, -0.034f}, std::array{-0.044f, 0.096f, -0.020f}}) ball(b, {x, y, z}, vec3(0.0085f), {1.0f, 0.66f, 0.56f}, kStd, 1);
        for (int i = 0; i < 8; ++i) {
            const float a = 2.0f * kPi * (static_cast<float>(i) + 0.5f) / 8.0f, curl = i % 2 ? 0.6f : -0.6f;
            const uint32_t first = b.vertexCount();
            line(b, {aroundY(a, 0.022f, 0.032f), aroundY(a + 0.10f * curl, 0.058f, 0.018f), aroundY(a + 0.32f * curl, 0.092f, 0.010f), aroundY(a + 0.70f * curl, 0.112f, 0.012f), aroundY(a + 1.05f * curl, 0.104f, 0.026f)}, 0.0165f, 0.0055f, i % 2 ? coral : coral * 1.12f);
            b.setSway(first, 0.0f);
        }
        eyes(b, {0.026f, 0.072f, 0.036f}, 0.0165f), ball(b, {0, 0.050f, 0.041f}, {0.0095f, 0.0095f, 0.005f}, {0.42f, 0.06f, 0.10f}, kStd, 1);
        break;
    }
    case K::MoonJelly: {
        const vec3 moon{0.42f, 0.72f, 1.0f};
        const uint32_t first = b.vertexCount();
        b.sphere({0, 0.012f, 0}, {0.070f, 0.052f, 0.070f}, 3, [&](vec3 d) { return glm::mix(moon, vec3(0.90f, 0.70f, 1.0f), std::clamp(0.5f + d.y, 0.0f, 1.0f)); }, kGlowing, [](vec3 d) { return d.y < 0.0f ? 1.0f - 0.80f * std::min(-d.y * 1.4f, 1.0f) : 1.0f; });
        for (int i = 0; i < 4; ++i) ball(b, aroundY(0.785f + 1.57f * static_cast<float>(i), 0.026f, 0.055f), {0.0135f, 0.007f, 0.0135f}, {1.0f, 0.62f, 0.90f}, kGlowing, 1);
        b.setSway(first, 0.55f);
        for (int i = 0; i < 12; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 12.0f, down = i % 3 ? 0.055f : 0.085f;
            const uint32_t arm = b.vertexCount();
            line(b, {aroundY(a, 0.058f, 0.0f), aroundY(a + 0.15f, 0.052f, -0.45f * down), aroundY(a - 0.10f, 0.050f, -down)}, 0.0038f, 0.0018f, moon, kGlowing);
            b.setSway(arm, [down](vec3 p) { return 0.5f + 0.5f * std::clamp(-p.y / down, 0.0f, 1.0f); });
        }
        break;
    }
    case K::SeaGlass:
        for (const auto& [at, size, color] : {std::tuple(vec3(0, 0.024f, 0), 0.052f, vec3(0.10f, 0.66f, 0.50f)), std::tuple(vec3(0.062f, 0.014f, 0.030f), 0.030f, vec3(0.14f, 0.42f, 0.82f)), std::tuple(vec3(-0.042f, 0.012f, 0.050f), 0.025f, vec3(0.92f, 0.78f, 0.36f))})
            b.sphere(at, vec3(1.15f, 0.50f, 0.90f) * size, 1, [c = color](vec3 d) { return c * (0.85f + 0.35f * d.y); }, kShiny, [s = size](vec3 d) { return 0.90f + 0.16f * std::sin(7.0f * d.x + 60.0f * s) * std::cos(5.0f * d.z); }, true);
        break;
    default: break;
    }
}

} // namespace ocean
