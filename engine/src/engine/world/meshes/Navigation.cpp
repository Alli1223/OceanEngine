#include "engine/world/meshes/Decor.hpp"
#include "engine/world/meshes/Meshes.hpp"

#include <tuple>

// What one finds the way with. Wood, brass and paper, the same on every ship.
namespace ocean {

using namespace decor;

namespace {
const vec3 kCard{0.80f, 0.71f, 0.52f}, kInk{0.055f, 0.040f, 0.030f}, kNorth{0.52f, 0.075f, 0.045f}, kBrassy{0.52f, 0.34f, 0.10f};
constexpr float kCardRadius = 0.185f;

// A stroke of the pen on a level card: from a to b in (right, up) of a letter that is read from the middle outwards.
struct Pen {
    Painter& b;
    float angle; // clockwise from north
    float radius, size;
    vec3 color;

    vec3 at(glm::vec2 p) const { // y outwards
        const float x = p.x * size, r = radius + p.y * size;
        const vec3 out{std::sin(angle), 0, -std::cos(angle)}, right{std::cos(angle), 0, std::sin(angle)};
        return out * r + right * x + vec3(0, 0.0052f, 0);
    }
    void line(glm::vec2 p, glm::vec2 q, float width = 0.17f) const {
        const glm::vec2 d = glm::normalize(q - p), n = glm::vec2(-d.y, d.x) * 0.5f * width;
        p -= d * 0.4f * width, q += d * 0.4f * width;
        b.flatQuad(at(p - n), at(q - n), at(q + n), at(p + n), color, kStd);
    }
};
void letter(const Pen& pen, char c) { // about 0.8 wide and 1 high, centred
    switch (c) {
    case 'N': pen.line({-0.35f, -0.5f}, {-0.35f, 0.5f}), pen.line({-0.35f, 0.5f}, {0.35f, -0.5f}), pen.line({0.35f, -0.5f}, {0.35f, 0.5f}); break;
    case 'E': pen.line({-0.28f, -0.5f}, {-0.28f, 0.5f}), pen.line({-0.28f, 0.5f}, {0.32f, 0.5f}), pen.line({-0.28f, 0.0f}, {0.2f, 0.0f}), pen.line({-0.28f, -0.5f}, {0.32f, -0.5f}); break;
    case 'S': pen.line({0.3f, 0.5f}, {-0.3f, 0.5f}), pen.line({-0.3f, 0.5f}, {-0.3f, 0.02f}), pen.line({-0.3f, 0.0f}, {0.3f, 0.0f}), pen.line({0.3f, 0.0f}, {0.3f, -0.5f}), pen.line({0.3f, -0.5f}, {-0.3f, -0.5f}); break;
    default: pen.line({-0.45f, 0.5f}, {-0.23f, -0.5f}), pen.line({-0.23f, -0.5f}, {0.0f, 0.25f}), pen.line({0.0f, 0.25f}, {0.23f, -0.5f}), pen.line({0.23f, -0.5f}, {0.45f, 0.5f}); break;
    }
}
} // namespace

// Foot at the origin. The bowl leans towards the stern (-Z), as BoatType::addCompass says for the card in it.
void meshBinnacle(MeshBuilder& builder) {
    Painter b(builder, ShipStyle::Wooden);
    const uint32_t index = b.indexCount();
    lathe(b, {0, 0, 0}, {{0.19f, 0.0f}, {0.20f, 0.05f}, {0.155f, 0.09f}, {0.095f, 0.16f}, {0.085f, 0.52f}, {0.105f, 0.72f}, {0.135f, 0.80f}, {0.115f, 0.86f}, {0.12f, 0.97f}}, b.c.honey, 10);
    b.grainWood(index);
    lathe(b, {0, 0, 0}, {{0.140f, 0.765f}, {0.150f, 0.79f}, {0.140f, 0.815f}}, kBrassy, 14);
    const float tilt = 0.60f;
    const vec3 up{0, std::cos(tilt), -std::sin(tilt)}, middle{0, 1.13f, 0};
    const auto bowl = [&](std::vector<std::pair<float, float>> profile, vec3 color) { // height along the axis, radius
        std::vector<vec3> spine;
        std::vector<float> radius;
        for (const auto& [h, r] : profile) spine.push_back(middle + up * h), radius.push_back(r);
        b.tube(spine, radius, 22, [&](int, int k) { return color * (k % 2 ? 0.95f : 1.05f); }, kStd, false);
    };
    bowl({{-0.17f, 0.07f}, {-0.13f, 0.15f}, {-0.06f, 0.205f}, {0.03f, 0.222f}}, kBrassy * 0.8f);
    bowl({{0.03f, 0.222f}, {0.042f, 0.236f}, {0.054f, 0.226f}, {0.058f, 0.200f}}, kBrassy * 1.25f); // the rim
    bowl({{0.058f, 0.200f}, {0.0f, 0.194f}}, kBrassy * 0.9f); // and down inside: a tube of its own, for one may not turn back
    disc(b, middle - up * 0.012f, up, 0.0f, 0.2f, vec3(0.05f, 0.035f, 0.025f));
    // The lubber line: whatever the card shows here is where she is heading
    const vec3 ahead{0, std::sin(tilt), std::cos(tilt)};
    b.box(middle + ahead * 0.206f + up * 0.052f, {0.009f, 0.006f, 0.030f}, kNorth, kStd, {1, 0, 0}, up);
}

// Level at the origin, north towards -Z.
void meshCompassCard(MeshBuilder& builder) {
    Painter b(builder, ShipStyle::Wooden);
    const vec3 up{0, 1, 0};
    disc(b, {0, 0, 0}, up, 0.0f, kCardRadius, kCard, kStd, 32);
    disc(b, {0, 0.002f, 0}, up, 0.170f, 0.176f, kInk, kStd, 32);
    disc(b, {0, 0.002f, 0}, up, 0.108f, 0.111f, kInk * 2.0f, kStd, 32);
    for (int i = 0; i < 32; ++i) { // points
        if (i % 4 == 0) continue;
        const Pen pen{b, kPi * static_cast<float>(i) / 16.0f, 0.0f, 1.0f, kInk};
        pen.line({0.0f, i % 2 ? 0.158f : 0.146f}, {0.0f, 0.170f}, i % 2 ? 0.0025f : 0.004f);
    }
    // The rose: each point half light, half dark
    for (const int step : {1, 0})
        for (int i = step; i < 8; i += 2) {
            const float a = kPi * static_cast<float>(i) / 4.0f, length = step ? 0.074f : 0.104f, waist = step ? 0.018f : 0.022f, y = step ? 0.0030f : 0.0042f;
            const vec3 out{std::sin(a), 0, -std::cos(a)}, right{std::cos(a), 0, std::sin(a)}, lift{0, y, 0};
            const vec3 dark = i == 0 ? kNorth : kInk, light = i == 0 ? kNorth * 1.7f : kCard * 0.72f;
            b.flatTri(lift, out * waist + right * waist + lift, out * length + lift, dark, kStd);
            b.flatTri(lift, out * length + lift, out * waist - right * waist + lift, light, kStd);
        }
    constexpr const char* kNames = "NESW";
    for (int i = 0; i < 4; ++i) letter({b, kPi * static_cast<float>(i) / 2.0f, 0.139f, i == 0 ? 0.046f : 0.036f, i == 0 ? kNorth : kInk}, kNames[i]);
    ball(b, {0, 0.006f, 0}, {0.012f, 0.008f, 0.012f}, kBrassy, 1);
}

// The eyepiece at the origin, looking along +Z, drawn out.
void meshSpyglass(MeshBuilder& b) {
    const vec3 leather{0.17f, 0.075f, 0.035f};
    auto pipe = [&](std::vector<std::pair<float, float>> profile, vec3 color) { // z, radius
        std::vector<vec3> spine;
        std::vector<float> radius;
        for (const auto& [z, r] : profile) spine.push_back({0, 0, z}), radius.push_back(r);
        b.tube(spine, radius, 14, [&](int, int k) { return color * (k % 2 ? 0.93f : 1.06f); }, kStd);
    };
    pipe({{0.000f, 0.021f}, {0.012f, 0.025f}, {0.022f, 0.019f}, {0.140f, 0.018f}}, kBrassy * 1.15f);
    pipe({{0.135f, 0.025f}, {0.150f, 0.026f}, {0.160f, 0.023f}, {0.270f, 0.023f}}, kBrassy);
    pipe({{0.265f, 0.031f}, {0.282f, 0.032f}, {0.292f, 0.029f}, {0.300f, 0.029f}}, kBrassy * 1.2f);
    pipe({{0.298f, 0.030f}, {0.440f, 0.033f}}, leather);
    pipe({{0.438f, 0.036f}, {0.455f, 0.039f}, {0.480f, 0.039f}, {0.484f, 0.033f}}, kBrassy * 1.2f);
    pipe({{0.476f, 0.033f}, {0.4845f, 0.033f}}, {0.10f, 0.16f, 0.19f});
}

// Lies on the compass card and points where the course goes; at rest towards -Z.
void meshCoursePointer(MeshBuilder& builder) {
    Painter b(builder, ShipStyle::Wooden);
    const vec3 red{0.62f, 0.10f, 0.045f};
    b.box({0, 0.013f, -0.055f}, {0.0045f, 0.003f, 0.058f}, kBrassy * 1.4f, kStd);
    for (const auto& [y, size, color] : {std::tuple(0.0135f, 1.25f, kInk), std::tuple(0.0165f, 1.0f, red)})
        b.flatTri({-0.026f * size, y, -0.140f + 0.034f * size}, {0.026f * size, y, -0.140f + 0.034f * size}, {0, y, -0.140f - 0.036f * size}, color, kStd);
    ball(b, {0, 0.014f, 0}, {0.016f, 0.008f, 0.016f}, kBrassy * 1.3f, 1);
}

// What lies on the paper of a chart table. Rounds have radius 1, everything else is as large as it looks.
void meshChartPiece(MeshBuilder& builder, PropKind kind) {
    Painter b(builder, ShipStyle::Wooden);
    const vec3 up{0, 1, 0}, red{0.62f, 0.085f, 0.045f};
    switch (kind) {
    case PropKind::ChartInk: disc(b, {0, 0, 0}, up, 0.0f, 1.0f, kInk * 1.6f, kStd, 20); break;
    case PropKind::ChartLand: disc(b, {0, 0, 0}, up, 0.0f, 1.0f, vec3(0.36f, 0.33f, 0.13f), kStd, 20); break;
    case PropKind::ChartPaper: disc(b, {0, 0, 0}, up, 0.0f, 1.0f, kChart, kStd, 20); break;
    case PropKind::ChartDot: disc(b, {0, 0, 0}, up, 0.0f, 0.0036f, red, kStd, 8); break;
    case PropKind::ChartHouse:
        b.box({0, 0.006f, 0}, {0.008f, 0.006f, 0.006f}, vec3(0.70f, 0.58f, 0.38f), kStd);
        for (const float s : {-1.0f, 1.0f}) b.flatQuad({-0.0095f, 0.011f, s * 0.0085f}, {0.0095f, 0.011f, s * 0.0085f}, {0.0095f, 0.020f, 0}, {-0.0095f, 0.020f, 0}, red * 0.8f, kStd);
        for (const float s : {-1.0f, 1.0f}) b.flatTri({s * 0.0085f, 0.011f, -0.0075f}, {s * 0.0085f, 0.011f, 0.0075f}, {s * 0.0085f, 0.020f, 0}, vec3(0.70f, 0.58f, 0.38f), kStd);
        break;
    case PropKind::ChartShip: { // whittled, with a scrap of sailcloth
        const vec3 wood{0.40f, 0.20f, 0.075f};
        b.box({0, 0.008f, -0.004f}, {0.010f, 0.008f, 0.020f}, wood, kStd);
        for (const float s : {-1.0f, 1.0f}) b.flatQuad({s * 0.010f, 0.0f, 0.016f}, {0, 0.0f, 0.036f}, {0, 0.018f, 0.038f}, {s * 0.010f, 0.016f, 0.016f}, wood * 1.15f, kStd);
        b.flatTri({-0.010f, 0.016f, 0.016f}, {0, 0.018f, 0.038f}, {0.010f, 0.016f, 0.016f}, wood * 1.4f, kStd);
        rod(b, {0, 0.012f, 0.004f}, {0, 0.058f, 0.004f}, 0.0018f, 0.0014f, wood * 0.6f, 6);
        b.box({0, 0.038f, 0.007f}, {0.016f, 0.012f, 0.0012f}, vec3(0.82f, 0.76f, 0.62f), kStd);
        break;
    }
    default: // a pin with a red head
        rod(b, {0, 0, 0}, {0.004f, 0.030f, 0}, 0.0012f, 0.0014f, vec3(0.35f), 6);
        ball(b, {0.0045f, 0.034f, 0}, vec3(0.0075f), red, 1);
        break;
    }
}

// Two turned posts with a beam and a little roof; the bell hangs 1.52 above the deck.
void meshBelfry(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    const vec3 oak{0.27f, 0.155f, 0.075f}, dark{0.16f, 0.088f, 0.042f};
    for (const float x : {-0.25f, 0.25f}) {
        b.box({x, 0.05f, 0}, {0.065f, 0.05f, 0.11f}, dark, kStd);
        b.tube({{x, 0.10f, 0}, {x, 0.30f, 0}, {x, 0.36f, 0}, {x, 0.42f, 0}, {x, 1.10f, 0}, {x, 1.16f, 0}, {x, 1.60f, 0}}, {0.036f, 0.036f, 0.050f, 0.034f, 0.030f, 0.044f, 0.034f}, 10, [&](int r, int k) { return (r == 2 || r == 5 ? dark * 1.3f : oak) * (k % 2 ? 0.92f : 1.08f); }, kStd);
        rod(b, {x, 1.36f, 0}, {x * 0.45f, 1.57f, 0}, 0.018f, 0.018f, dark * 1.3f, 6);
    }
    b.box({0, 0.38f, 0}, {0.25f, 0.022f, 0.022f}, oak, kStd);
    b.box({0, 1.60f, 0}, {0.33f, 0.035f, 0.045f}, oak * 1.1f, kStd);
    for (const float z : {-1.0f, 1.0f}) { // the roof
        const vec3 ridge{0, 1.80f, 0}, eave{0, 1.65f, z * 0.17f}, x{0.38f, 0, 0}, thick{0, 0.022f, 0};
        b.flatQuad(ridge - x + thick, ridge + x + thick, eave + x + thick, eave - x + thick, dark * 1.5f, kStd);
        b.flatQuad(ridge - x, ridge + x, eave + x, eave - x, dark, kStd);
        b.flatQuad(eave - x, eave + x, eave + x + thick, eave - x + thick, dark * 1.9f, kStd);
    }
    for (const float x : {-0.31f, 0.31f}) b.flatTri({x, 1.80f, 0}, {x, 1.645f, 0.15f}, {x, 1.645f, -0.15f}, oak * 0.9f, kStd);
    b.grainWood(index);
}
// Hangs from the origin and swings about X, with the rope of its clapper.
void meshShipBell(MeshBuilder& builder) {
    Painter b(builder, ShipStyle::Wooden);
    const vec3 brass = kBrassy * 1.15f;
    b.tube({{-0.21f, 0, 0}, {0.21f, 0, 0}}, {0.013f, 0.013f}, 8, [&](int, int) { return kBrassy * 0.6f; }, kStd);
    b.tube({{0, -0.315f, 0}, {0, -0.30f, 0}, {0, -0.25f, 0}, {0, -0.19f, 0}, {0, -0.12f, 0}, {0, -0.075f, 0}, {0, -0.045f, 0}, {0, 0.01f, 0}}, {0.150f, 0.152f, 0.122f, 0.103f, 0.092f, 0.074f, 0.030f, 0.026f}, 22, [&](int r, int) { return brass * (r <= 1 ? 1.25f : r == 3 ? 0.85f : 1.0f); }, kStd, false);
    b.tube({{0, -0.313f, 0}, {0, -0.10f, 0}}, {0.143f, 0.075f}, 22, [&](int, int) { return kBrassy * 0.28f; }, kStd, false); // inside
    ring(b, {0, -0.262f, 0}, {0, 1, 0}, 0.127f, 0.006f, brass * 0.65f, 22);
    rod(b, {0, -0.10f, 0}, {0, -0.32f, 0}, 0.008f, 0.010f, vec3(0.05f), 5);
    ball(b, {0, -0.325f, 0}, vec3(0.026f), vec3(0.06f), 1);
    const vec3 rope{0.46f, 0.36f, 0.22f};
    rod(b, {0, -0.34f, 0}, {0, -0.60f, 0}, 0.010f, 0.012f, rope, 6);
    for (const float y : {-0.40f, -0.46f, -0.52f}) ball(b, {0, y, 0}, vec3(0.020f, 0.024f, 0.020f), rope * 1.2f, 1);
    ball(b, {0, -0.60f, 0}, vec3(0.030f, 0.036f, 0.030f), vec3(0.42f, 0.09f, 0.055f), 1); // turk's head
    rod(b, {0, -0.62f, 0}, {0, -0.70f, 0}, 0.014f, 0.026f, rope, 6); // tassel
}
// A metre of the rope that turns a yard, along +Z.
void meshBrace(MeshBuilder& b) { rod(b, {0, 0, 0}, {0, 0, 1.01f}, 0.016f, 0.016f, vec3(0.20f, 0.145f, 0.085f), 5); }

} // namespace ocean
