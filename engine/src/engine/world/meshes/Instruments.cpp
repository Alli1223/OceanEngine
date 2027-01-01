#include "engine/items/Music.hpp"
#include "engine/world/meshes/Loft.hpp"
#include "engine/world/meshes/Meshes.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>

// Things to make music with, and a place to do it. How they are held: ItemView::instrument().
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard;
const vec3 kVarnish{0.40f, 0.13f, 0.035f}, kEbony{0.022f, 0.018f, 0.016f}, kMaple{0.55f, 0.36f, 0.16f}, kSkin{0.72f, 0.62f, 0.44f}, kGold{0.72f, 0.47f, 0.13f}, kTin{0.50f, 0.52f, 0.54f};
const vec3 kPlank{0.46f, 0.30f, 0.15f}, kPaint{0.80f, 0.74f, 0.62f}, kRoof{0.05f, 0.24f, 0.25f}, kRed{0.55f, 0.06f, 0.045f};

// Half the width of a fiddle's body, 0..1 from its tail to its shoulders
float waist(float t) {
    const float ends = std::sqrt(std::clamp(1.0f - std::pow(2.0f * t - 1.0f, 6.0f), 0.0f, 1.0f));
    return ends * (0.092f - 0.018f * t - 0.030f * std::exp(-std::pow((t - 0.56f) / 0.11f, 2.0f)));
}
} // namespace

void meshConcertina(MeshBuilder& b) { // shut, as it lies about: along X
    const vec3 wood{0.20f, 0.045f, 0.022f}, fold{0.09f, 0.16f, 0.13f}, edge{0.62f, 0.44f, 0.16f};
    std::vector<vec3> way;
    std::vector<float> wide;
    for (int i = 0; i <= 12; ++i) way.push_back({-0.066f + 0.011f * static_cast<float>(i), 0.086f, 0}), wide.push_back(i % 2 ? 0.080f : 0.066f);
    b.tube(way, wide, 6, [&](int ring, int) { return ring % 2 ? edge : fold; }, kStd);
    for (const float s : {-1.0f, 1.0f}) {
        b.tube({{s * 0.064f, 0.086f, 0}, {s * 0.068f, 0.086f, 0}, {s * 0.100f, 0.086f, 0}, {s * 0.104f, 0.086f, 0}}, {0.082f, 0.086f, 0.086f, 0.078f}, 6, [&](int ring, int) { return ring == 1 ? kGold : wood; }, kStd, true, true);
        b.tube({{s * 0.103f, 0.086f, 0}, {s * 0.107f, 0.086f, 0}}, {0.064f, 0.060f}, 6, [](int, int) { return kGold * 1.1f; }, kStd, true, true);
        for (int row = 0; row < 2; ++row)
            for (int i = 0; i < 4; ++i) b.sphere({s * 0.110f, 0.116f - 0.020f * static_cast<float>(i), 0.012f + 0.020f * static_cast<float>(row)}, vec3(0.006f), 1, [](vec3) { return vec3(0.75f, 0.70f, 0.58f); }, kStd);
    }
}

void meshFiddle(MeshBuilder& b) { // from the chin (0) to the scroll, along +Z; strings on top
    constexpr float kBody = 0.355f, kDeep = 0.019f;
    constexpr int kSteps = 22;
    const auto at = [&](int i) { return kBody * static_cast<float>(i) / kSteps; };
    const auto half = [&](int i) { return std::max(waist(static_cast<float>(i) / kSteps), 0.004f); };
    const auto shade = [&](float x, float w) { return kVarnish * (1.55f - 0.75f * std::abs(x) / std::max(w, 0.01f)); }; // lighter in the middle, as they are
    for (int i = 0; i < kSteps; ++i) {
        const float z0 = at(i), z1 = at(i + 1), w0 = half(i), w1 = half(i + 1);
        for (const float up : {-1.0f, 1.0f})
            for (int k = -2; k < 2; ++k) { // a gently arched plate
                const auto p = [&](float z, float w, int c) { const float x = w * 0.5f * static_cast<float>(c); return vec3(x, up * (kDeep + 0.010f * (1.0f - 0.25f * static_cast<float>(c * c))), z); };
                const vec3 a = p(z0, w0, k), c = p(z0, w0, k + 1), d = p(z1, w1, k + 1), e = p(z1, w1, k), colour = shade(0.5f * (a.x + c.x), w0) * (up > 0 ? 1.0f : 0.7f);
                if (up > 0) b.flatTri(a, e, d, colour, kStd), b.flatTri(a, d, c, colour, kStd);
                else b.flatTri(a, d, e, colour, kStd), b.flatTri(a, c, d, colour, kStd);
            }
        for (const float s : {-1.0f, 1.0f}) { // the ribs
            const vec3 a{s * w0, kDeep, z0}, c{s * w1, kDeep, z1}, d{s * w1, -kDeep, z1}, e{s * w0, -kDeep, z0};
            if (s > 0) b.flatTri(a, c, d, kVarnish * 0.75f, kStd), b.flatTri(a, d, e, kVarnish * 0.75f, kStd);
            else b.flatTri(a, d, c, kVarnish * 0.75f, kStd), b.flatTri(a, e, d, kVarnish * 0.75f, kStd);
        }
    }
    b.box({0, 0.012f, 0.42f}, {0.013f, 0.010f, 0.085f}, kMaple * 0.8f, kStd); // neck
    b.box({0, 0.030f, 0.365f}, {0.015f, 0.004f, 0.135f}, kEbony, kStd);        // fingerboard
    b.box({0, 0.034f, 0.075f}, {0.016f, 0.004f, 0.050f}, kEbony, kStd);        // tailpiece
    b.box({0, 0.042f, 0.185f}, {0.024f, 0.013f, 0.003f}, kMaple * 1.2f, kStd); // bridge
    b.box({0, 0.010f, 0.530f}, {0.012f, 0.013f, 0.032f}, kVarnish, kStd);      // pegbox
    b.tube({{-0.016f, -0.004f, 0.575f}, {0.016f, -0.004f, 0.575f}}, {0.017f, 0.017f}, 10, [](int, int) { return kVarnish * 1.2f; }, kStd, true, true);
    for (int i = 0; i < 4; ++i) {
        const float s = i % 2 ? 1.0f : -1.0f, z = 0.510f + 0.014f * static_cast<float>(i), x = 0.0045f * (static_cast<float>(i) - 1.5f);
        b.tube({{s * 0.010f, 0.010f, z}, {s * 0.034f, 0.010f, z}, {s * 0.044f, 0.010f, z}}, {0.003f, 0.003f, 0.007f}, 6, [](int, int) { return kEbony; }, kStd, true, true);
        b.box({1.6f * x, 0.048f, 0.130f}, {0.0009f, 0.0009f, 0.057f}, vec3(0.80f), kStd, vec3(1, 0, 0), glm::normalize(vec3(0, 1, -0.10f)));
        b.box({1.2f * x, 0.046f, 0.345f}, {0.0009f, 0.0009f, 0.160f}, vec3(0.80f), kStd, vec3(1, 0, 0), glm::normalize(vec3(0, 1, 0.07f)));
    }
    for (const float s : {-1.0f, 1.0f}) b.tube({{s * 0.030f, 0.031f, 0.150f}, {s * 0.037f, 0.030f, 0.175f}, {s * 0.031f, 0.030f, 0.205f}, {s * 0.036f, 0.029f, 0.228f}}, {0.0025f, 0.0025f, 0.0025f, 0.0025f}, 5, [](int, int) { return kEbony; }, kStd, true, true);
}
void meshFiddleBow(MeshBuilder& b) { // from the hand (0) to the tip, along +Z, hair below
    b.tube({{0, 0, -0.045f}, {0, -0.003f, 0.15f}, {0, -0.007f, 0.33f}, {0, -0.002f, 0.52f}, {0, 0.004f, 0.62f}}, {0.0055f, 0.0052f, 0.0048f, 0.0042f, 0.0038f}, 7, [](int, int) { return kVarnish * 1.3f; }, kStd, true, true);
    b.box({0, -0.013f, 0.0f}, {0.006f, 0.010f, 0.022f}, kEbony, kStd);
    b.box({0, -0.010f, 0.618f}, {0.004f, 0.014f, 0.007f}, kVarnish, kStd);
    b.box({0, -0.0225f, 0.309f}, {0.0045f, 0.0008f, 0.305f}, vec3(0.80f, 0.76f, 0.66f), kStd);
}

void meshTinWhistle(MeshBuilder& b) { // from the lips (0), along +Z, holes on top
    const vec3 green{0.04f, 0.30f, 0.10f};
    b.tube({{0, 0.004f, 0}, {0, 0.001f, 0.018f}, {0, 0, 0.040f}, {0, 0, 0.062f}}, {0.0055f, 0.0095f, 0.0110f, 0.0110f}, 9, [&](int, int) { return green; }, kStd, true, true);
    b.box({0, 0.0105f, 0.046f}, {0.0045f, 0.0012f, 0.005f}, kEbony, kStd);
    b.tube({{0, 0, 0.060f}, {0, 0, 0.300f}}, {0.0085f, 0.0085f}, 9, [](int, int) { return kTin; }, kStd, true, true);
    for (int i = 0; i < 6; ++i) b.box({0, 0.0083f, 0.120f + 0.026f * static_cast<float>(i)}, {0.0030f, 0.0008f, 0.0030f}, kEbony, kStd);
}

void meshHandDrum(MeshBuilder& b) { // skin towards +Z, standing on its rim
    constexpr float kR = 0.200f, kH = 0.045f;
    constexpr int kSides = 24;
    const auto rim = [&](float r, int i, float z) { const float a = 2.0f * kPi * static_cast<float>(i) / kSides; return vec3(r * std::cos(a), kR + r * std::sin(a), z); };
    for (int i = 0; i < kSides; ++i) {
        const auto wall = [&](float r, float z0, float z1, vec3 c, bool out) {
            const vec3 p = rim(r, i, z0), q = rim(r, i + 1, z0), s = rim(r, i + 1, z1), t = rim(r, i, z1);
            if (out) b.flatTri(p, q, s, c, kStd), b.flatTri(p, s, t, c, kStd);
            else b.flatTri(p, s, q, c, kStd), b.flatTri(p, t, s, c, kStd);
        };
        const vec3 wood = i % 4 < 2 ? kRed : kRed * 0.85f;
        wall(kR, -kH, kH, wood, true), wall(kR - 0.012f, -kH, kH, kPlank * 0.7f, false);
        wall(kR + 0.003f, kH - 0.022f, kH - 0.012f, kGold, true);
        // The skin, darker where it is played, and the back of it
        const float n = 0.93f + 0.10f * std::sin(5.0f * static_cast<float>(i));
        const vec3 middle{0, kR, kH + 0.002f};
        const auto ring = [&](float r0, float r1, vec3 c) { const vec3 p = rim(r0, i, kH + 0.001f), q = rim(r0, i + 1, kH + 0.001f), s = rim(r1, i + 1, kH + 0.001f), t = rim(r1, i, kH + 0.001f); b.flatTri(t, s, q, c * n, kStd), b.flatTri(t, q, p, c * n, kStd); };
        b.flatTri(middle, rim(0.085f, i, kH + 0.001f), rim(0.085f, i + 1, kH + 0.001f), kSkin * 0.86f, kStd);
        ring(0.175f, 0.085f, kSkin), ring(kR, 0.175f, kSkin * 1.10f);
        b.flatTri({0, kR, kH - 0.006f}, rim(kR - 0.012f, i + 1, kH - 0.006f), rim(kR - 0.012f, i, kH - 0.006f), kSkin * 0.6f, kStd);
        const vec3 p = rim(kR, i, -kH), q = rim(kR, i + 1, -kH), s = rim(kR - 0.012f, i + 1, -kH), t = rim(kR - 0.012f, i, -kH);
        b.flatTri(p, s, q, kPlank, kStd), b.flatTri(p, t, s, kPlank, kStd);
        if (i % 3 == 0) b.sphere(rim(kR + 0.002f, i, kH - 0.017f), vec3(0.006f), 1, [](vec3) { return kGold * 1.2f; }, kStd);
    }
    b.box({0, kR, -0.030f}, {0.186f, 0.010f, 0.007f}, kPlank, kStd); // to hold it by
}
void meshDrumstick(MeshBuilder& b) { // held in the middle; knobs at both ends
    b.tube({{0, 0, -0.100f}, {0, 0, -0.088f}, {0, 0, -0.070f}, {0, 0, 0.0f}, {0, 0, 0.070f}, {0, 0, 0.088f}, {0, 0, 0.100f}}, {0.006f, 0.0115f, 0.0085f, 0.0065f, 0.0085f, 0.0115f, 0.006f}, 8, [](int, int) { return kMaple; }, kStd, true, true);
}

void meshBandstand(MeshBuilder& b) {
    constexpr int kSides = 6;
    constexpr float kR = kStageRadius, kFloor = kStageFloor, kEaves = 2.55f, kOut = 2.45f, kTop = 3.75f;
    const auto corner = [&](float r, int i, float y) { const float a = 2.0f * kPi * (static_cast<float>(i) + 0.5f) / kSides; return vec3(r * std::sin(a), y, r * std::cos(a)); };
    // A stone foot and a floor of planks
    for (int i = 0; i < kSides; ++i) {
        const vec3 p = corner(kR, i, 0.0f), q = corner(kR, i + 1, 0.0f), up{0, kFloor, 0}, down{0, -0.6f, 0};
        const vec3 along = glm::normalize(q - p), out = glm::normalize(p + q);
        b.flatTri(p + down, q + down, q + up, vec3(0.30f, 0.28f, 0.25f), kStd), b.flatTri(p + down, q + up, p + up, vec3(0.32f, 0.30f, 0.26f), kStd);
        b.box(0.5f * (p + q) + vec3(0, kFloor - 0.025f, 0) + 0.01f * out, {0.5f * kR + 0.02f, 0.030f, 0.035f}, kPlank * 0.75f, kStd, along, vec3(0, 1, 0));
    }
    constexpr int kBoards = 14;
    const float wide = kR * std::cos(kPi / kSides);
    for (int i = 0; i < kBoards; ++i) { // each as long as the hexagon is there
        const float x = wide * (2.0f * (static_cast<float>(i) + 0.5f) / kBoards - 1.0f);
        const float edge = std::abs(x) + wide / kBoards, reach = kR - edge * std::tan(kPi / kSides);
        b.box({x, kFloor - 0.030f, 0}, {wide / kBoards - 0.006f, 0.030f, reach}, jitterColor(b.rng(), kPlank, 0.16f), kStd);
    }
    // Posts with brackets, a railing at the back and the sides
    for (int i = 0; i < kSides; ++i) {
        const vec3 p = corner(kR - 0.13f, i, 0.0f), q = corner(kR - 0.13f, i + 1, 0.0f), along = glm::normalize(q - p);
        b.tube({p + vec3(0, kFloor, 0), p + vec3(0, 0.30f, 0), p + vec3(0, 0.34f, 0), p + vec3(0, 2.20f, 0), p + vec3(0, 2.25f, 0), p + vec3(0, kEaves, 0)}, {0.085f, 0.085f, 0.055f, 0.055f, 0.085f, 0.085f}, 8, [](int ring, int) { return ring < 2 || ring > 3 ? kRoof * 1.3f : kPaint; }, kStd, true, true);
        b.box(0.5f * (p + q) + vec3(0, kEaves - 0.07f, 0), {0.5f * glm::length(q - p), 0.075f, 0.045f}, kPaint, kStd, along, vec3(0, 1, 0));
        for (const float s : {0.0f, 1.0f}) { // carved corners
            const vec3 from = glm::mix(p, q, s), way = s > 0.0f ? -along : along, a = from + vec3(0, 2.05f, 0) + 0.05f * way, c = from + vec3(0, kEaves - 0.12f, 0) + 0.44f * way, m = 0.5f * (a + c) + vec3(0, 0.07f, 0) - 0.06f * way;
            b.tube({a, m, c}, {0.028f, 0.026f, 0.028f}, 6, [](int, int) { return kPaint * 0.92f; }, kStd);
        }
        if (glm::normalize(p + q).z > 0.6f) continue; // the way in
        for (const float y : {0.42f, 0.98f}) b.box(0.5f * (p + q) + vec3(0, y, 0), {0.5f * glm::length(q - p), 0.030f, 0.032f}, kRoof * 1.3f, kStd, along, vec3(0, 1, 0));
        for (int k = 1; k < 9; ++k) b.box(glm::mix(p, q, static_cast<float>(k) / 9.0f) + vec3(0, 0.70f, 0), {0.018f, 0.27f, 0.018f}, kPaint, kStd, along, vec3(0, 1, 0));
    }
    // A roof like a tent, in two colours, scalloped at the edge, with a ball on top
    constexpr int kStripes = 4;
    for (int i = 0; i < kSides; ++i)
        for (int k = 0; k < kStripes; ++k) {
            const auto on = [&](float r, float y, int j) { return glm::mix(corner(r, i, y), corner(r, i + 1, y), static_cast<float>(j) / kStripes); };
            const vec3 colour = k % 2 ? kPaint * 0.95f : kRoof * 1.25f;
            const std::array<vec3, 4> low{on(kOut, kEaves - 0.02f, k), on(kOut, kEaves - 0.02f, k + 1), on(1.30f, 3.08f, k + 1), on(1.30f, 3.08f, k)};
            const vec3 top{0, kTop, 0};
            for (const bool under : {false, true}) {
                const vec3 c = under ? colour * 0.55f : colour, d = under ? vec3(0, -0.012f, 0) : vec3(0.0f);
                const auto face = [&](vec3 x, vec3 y, vec3 z) { under ? b.flatTri(x + d, z + d, y + d, c, kStd) : b.flatTri(x, y, z, c, kStd); };
                face(low[0], low[1], low[2]), face(low[0], low[2], low[3]), face(low[3], low[2], top);
            }
            const vec3 hang = 0.5f * (low[0] + low[1]) - vec3(0, 0.20f, 0);
            b.flatTri(low[0], hang, low[1], colour * 0.95f, kStd), b.flatTri(low[0], low[1], hang, colour * 0.7f, kStd);
        }
    b.sphere({0, kTop + 0.07f, 0}, vec3(0.10f), 2, [](vec3) { return kGold; }, kStd);
    // A lantern under it, and two stools for those who play long
    b.tube({{0, 3.4f, 0}, {0, 2.50f, 0}}, {0.012f, 0.012f}, 6, [](int, int) { return kEbony; }, kStd);
    b.box({0, 2.48f, 0}, {0.10f, 0.015f, 0.10f}, kEbony, kStd), b.box({0, 2.20f, 0}, {0.10f, 0.015f, 0.10f}, kEbony, kStd);
    b.box({0, 2.34f, 0}, {0.075f, 0.12f, 0.075f}, vec3(1.0f, 0.62f, 0.22f), MeshMaterial::Lamp);
}

std::vector<Solid> bandstandSolids() {
    std::vector<Solid> all;
    const float half = kStageRadius * std::cos(glm::pi<float>() / 6.0f);
    for (int i = 0; i < 3; ++i) all.push_back({{0.0f, 0.5f * kStageFloor - 0.2f, 0.0f}, {0.5f * kStageRadius, 0.5f * kStageFloor + 0.2f, half}, glm::radians(60.0f * static_cast<float>(i))});
    for (int i = 0; i < 6; ++i) {
        const float a = glm::radians(60.0f * static_cast<float>(i) + 30.0f), r = kStageRadius - 0.13f;
        all.push_back({{r * std::sin(a), 1.3f, r * std::cos(a)}, {0.07f, 1.3f, 0.07f}, a});
        const float side = glm::radians(60.0f * static_cast<float>(i));
        if (std::cos(side) < 0.6f) all.push_back({{r * std::cos(glm::radians(30.0f)) * std::sin(side), 0.55f, r * std::cos(glm::radians(30.0f)) * std::cos(side)}, {0.5f * r, 0.45f, 0.05f}, side});
    }
    return all;
}

} // namespace ocean
