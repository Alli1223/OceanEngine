#include "engine/boats/types/GalleonLayout.hpp"
#include "engine/world/meshes/Meshes.hpp"
#include "engine/world/meshes/ShipParts.hpp"

namespace ocean {

using namespace ship;
using namespace galleon_layout;

namespace {

// Her colours
const vec3 kTeal{0.045f, 0.22f, 0.25f}, kSea{0.10f, 0.40f, 0.42f}, kCream{0.80f, 0.70f, 0.52f}, kWhite{0.86f, 0.83f, 0.76f}, kCoral{0.70f, 0.13f, 0.09f}, kPink{0.80f, 0.36f, 0.34f},
    kGold{0.78f, 0.47f, 0.09f}, kHoney{0.52f, 0.31f, 0.13f}, kWalnut{0.24f, 0.12f, 0.055f}, kSun{0.86f, 0.56f, 0.12f}, kLeaf{0.13f, 0.34f, 0.09f}, kSky{0.36f, 0.62f, 0.74f},
    kLilac{0.42f, 0.32f, 0.58f}, kSteel{0.24f, 0.26f, 0.29f}, kBread{0.62f, 0.33f, 0.11f};

// One set of paints per style; the shapes are the same.
struct Paint {
    vec3 teal, sea, cream, white, coral, pink, gold, honey, walnut, sun, sky, lilac, steel;
    vec3 panel, front, enamel, seat, tub, stove, leather;       // furniture
    vec3 boards, trim, rail, baluster, band, bottom, whale, belly; // the ship
    std::array<std::pair<vec3, vec3>, 5> quilts;
    bool hearts, tiles, toys;
};
const Paint& paintOf(ShipStyle style) {
    static const Paint cute{
        kTeal, kSea, kCream, kWhite, kCoral, kPink, kGold, kHoney, kWalnut, kSun, kSky, kLilac, kSteel,
        kSea, kCream, kWhite, kPink, kPink, kCoral, kTeal * 1.7f,
        kCream, kGold, kCoral, kWhite, kCream, {0.42f, 0.10f, 0.08f}, {0.12f, 0.36f, 0.55f}, kWhite,
        {{{kCoral, kWhite}, {kSea, kCream}, {kSun, kWhite}, {kLilac, kCream}, {kPink, kTeal}}}, true, true, true};
    static const Paint wooden = [] {
        const vec3 oak{0.30f, 0.177f, 0.095f}, pale{0.37f, 0.226f, 0.125f}, walnut{0.150f, 0.086f, 0.046f}, brass{0.40f, 0.265f, 0.085f}, iron{0.085f, 0.087f, 0.092f};
        const vec3 navy{0.050f, 0.075f, 0.085f}, slate{0.115f, 0.155f, 0.165f}, linen{0.50f, 0.42f, 0.30f}, cotton{0.60f, 0.54f, 0.43f}, oxblood{0.150f, 0.052f, 0.040f}, clay{0.36f, 0.175f, 0.115f}, ochre{0.38f, 0.265f, 0.12f}, moss{0.13f, 0.15f, 0.075f};
        return Paint{navy, slate, linen, cotton, oxblood, clay, brass, oak, walnut, ochre, {0.36f, 0.42f, 0.42f}, {0.19f, 0.18f, 0.22f}, iron * 1.8f,
                     oak * 0.82f, pale, pale, walnut * 1.5f, oak, iron, {0.17f, 0.070f, 0.036f},
                     oak * 1.08f, walnut, walnut * 1.4f, oak, iron * 1.6f, {0.062f, 0.045f, 0.034f}, oak * 0.95f, pale,
                     {{{oxblood, oxblood * 0.78f}, {slate, slate * 0.8f}, {linen, linen * 0.84f}, {moss, moss * 0.8f}, {navy * 1.4f, slate}}}, false, false, false};
    }();
    return style == ShipStyle::Cute80s ? cute : wooden;
}
class Painter : public MeshBuilder {
public:
    Painter(const MeshBuilder& b, ShipStyle style) : MeshBuilder(b), c(paintOf(style)) {}
    const Paint& c;
};

// --- Shapes

void lathe(Painter& b, vec3 base, const std::vector<glm::vec2>& profile, vec3 color, int segments = 14, MeshMaterial mat = kStd) { // (radius, height)
    std::vector<vec3> spine;
    std::vector<float> radius;
    for (const glm::vec2& p : profile) {
        spine.push_back(base + vec3(0, p.y, 0));
        radius.push_back(p.x);
    }
    b.tube(spine, radius, segments, [&](int, int) { return color; }, mat);
}
void ball(Painter& b, vec3 c, vec3 r, vec3 color, int detail = 2) {
    b.sphere(c, r, detail, [&](vec3) { return color; }, kStd);
}
// A box with soft, padded edges.
void cushion(Painter& b, vec3 c, vec3 half, const std::function<vec3(vec3)>& color, float squareness = 5.0f, int detail = 3) {
    b.sphere(c, half, detail, color, kStd, [&](vec3 d) {
        const vec3 p = glm::pow(glm::abs(d), vec3(squareness));
        return std::pow(p.x + p.y + p.z, -1.0f / squareness);
    });
}
void cushion(Painter& b, vec3 c, vec3 half, vec3 color, float squareness = 5.0f, int detail = 2) {
    cushion(b, c, half, [&](vec3) { return color; }, squareness, detail);
}
void ring(Painter& b, vec3 c, vec3 normal, float radius, float thick, vec3 color, int steps = 18) {
    const vec3 u = anyPerpendicular(normal), v = glm::cross(normal, u);
    std::vector<vec3> spine;
    for (int i = 0; i <= steps; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(steps);
        spine.push_back(c + (u * std::cos(a) + v * std::sin(a)) * radius);
    }
    b.tube(spine, std::vector<float>(spine.size(), thick), 6, [&](int, int) { return color; }, kStd, false);
}
void disc(Painter& b, vec3 c, vec3 normal, float inner, float outer, vec3 color, MeshMaterial mat = kStd, int steps = 24) {
    const vec3 u = anyPerpendicular(normal), v = glm::cross(normal, u);
    for (int i = 0; i < steps; ++i) {
        const float a0 = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(steps), a1 = 2.0f * kPi * static_cast<float>(i + 1) / static_cast<float>(steps);
        const vec3 p = u * std::cos(a0) + v * std::sin(a0), q = u * std::cos(a1) + v * std::sin(a1);
        b.flatQuad(c + p * inner, c + p * outer, c + q * outer, c + q * inner, color, mat);
    }
}
glm::vec2 heartCurve(float t) { // about 2 wide, centred
    const float s = std::sin(t);
    return glm::vec2(16.0f * s * s * s, 13.0f * std::cos(t) - 5.0f * std::cos(2 * t) - 2.0f * std::cos(3 * t) - std::cos(4 * t) + 2.0f) / 16.0f;
}
void heart(Painter& b, vec3 c, float size, vec3 color, vec3 right = {1, 0, 0}, vec3 up = {0, 1, 0}, float puff = 0.35f) {
    if (!b.c.hearts) return;
    const vec3 n = glm::normalize(glm::cross(right, up));
    constexpr int kSteps = 28;
    const std::array<glm::vec2, 4> rings{{{1.0f, 0.0f}, {0.92f, 0.6f}, {0.6f, 0.92f}, {0.0f, 1.0f}}};
    std::vector<uint32_t> id;
    for (const glm::vec2& r : rings)
        for (int i = 0; i <= kSteps; ++i) {
            const glm::vec2 h = heartCurve(2.0f * kPi * static_cast<float>(i) / kSteps) * size;
            id.push_back(b.vertex(c + (right * h.x + up * h.y) * r.x + n * (puff * size * r.y), glm::normalize((right * h.x + up * h.y) / size * r.x + n * (0.35f + r.y)), color, kStd));
        }
    for (size_t r = 0; r < 3; ++r)
        for (size_t i = 0; i < kSteps; ++i) {
            const size_t a = r * (kSteps + 1) + i, d = a + kSteps + 1;
            b.quad(id[a], id[d], id[d + 1], id[a + 1]);
        }
}
void star(Painter& b, vec3 c, float size, vec3 color, vec3 right = {1, 0, 0}, vec3 up = {0, 1, 0}) {
    const vec3 n = glm::normalize(glm::cross(right, up));
    for (int i = 0; i < 10; ++i) {
        auto p = [&](int k) {
            const float a = static_cast<float>(k) * kPi / 5.0f, r = size * (k % 2 ? 0.48f : 1.0f);
            return c + (right * std::sin(a) + up * std::cos(a)) * r;
        };
        for (const float side : {1.0f, -1.0f}) b.flatTri(p(i), p(i + 1), c + n * (0.3f * size * side), color * (i % 2 ? 0.9f : 1.05f), kStd);
    }
}
// String of little flags from a to b.
void bunting(Painter& b, vec3 from, vec3 to, float sag, int flags, float size) {
    auto at = [&](float t) { return glm::mix(from, to, t) - vec3(0, sag * 4.0f * t * (1.0f - t), 0); };
    std::vector<vec3> line;
    for (int i = 0; i <= 16; ++i) line.push_back(at(static_cast<float>(i) / 16.0f));
    b.tube(line, std::vector<float>(line.size(), 0.009f), 4, [&](int, int) { return kRope; }, kStd);
    const std::array<vec3, 5> colors{kCoral, kSun, kSea, kWhite, kPink};
    const float half = 0.36f / static_cast<float>(flags);
    for (int i = 0; i < flags; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(flags);
        const vec3 p = at(t - half), q = at(t + half);
        b.flatTri(p, 0.5f * (p + q) - vec3(0, size, 0), q, colors[static_cast<size_t>(i) % colors.size()], kStd);
    }
}
void cabinLantern(Painter& b, vec3 at, float ceiling) {
    b.sphere(at, {0.085f, 0.105f, 0.085f}, 2, [&](vec3) { return vec3(0.16f, 0.085f, 0.03f); }, MeshMaterial::Flame);
    for (const float y : {-0.115f, 0.105f}) lathe(b, at + vec3(0, y, 0), {{0.06f, 0.0f}, {0.095f, 0.01f}, {0.075f, 0.04f}}, b.c.gold, 12);
    for (int i = 0; i < 4; ++i) {
        const float a = (static_cast<float>(i) + 0.5f) * 0.5f * kPi;
        b.tube({at + aroundY(a, 0.075f, -0.09f), at + aroundY(a, 0.108f, 0.0f), at + aroundY(a, 0.075f, 0.11f)}, {0.009f, 0.009f, 0.009f}, 5, [&](int, int) { return b.c.gold; }, kStd);
    }
    rod(b, at + vec3(0, 0.14f, 0), {at.x, ceiling, at.z}, 0.010f, 0.010f, b.c.gold * 0.7f, 5);
}
void planter(Painter& b, vec3 at, float r, vec3 color) {
    lathe(b, at, {{r * 0.68f, 0.0f}, {r * 0.92f, r * 1.25f}, {r * 1.08f, r * 1.3f}, {r * 1.08f, r * 1.55f}, {r * 0.9f, r * 1.56f}}, color);
    disc(b, at + vec3(0, r * 1.58f, 0), {0, 1, 0}, 0.0f, r * 0.9f, kDark);
}
void blossoms(Painter& b, vec3 at, float spread, int count, float size) {
    const std::array<vec3, 4> colors{kCoral, kPink, kSun, kWhite};
    for (int i = 0; i < count; ++i) {
        const float a = static_cast<float>(i) * 2.4f, r = spread * std::sqrt((static_cast<float>(i) + 0.5f) / static_cast<float>(count));
        const vec3 p = at + vec3(std::cos(a) * r, 0.7f * (spread - r) + b.rng().range(0.0f, 0.04f), std::sin(a) * r);
        ball(b, p - vec3(0, size, 0), vec3(size * 1.5f, size, size * 1.5f), kLeaf * b.rng().range(0.8f, 1.3f), 1);
        for (int k = 0; k < 5; ++k) ball(b, p + aroundY(static_cast<float>(k) * 0.4f * kPi, size * 0.62f, 0.0f), vec3(size * 0.45f, size * 0.25f, size * 0.45f), colors[static_cast<size_t>(i) % colors.size()], 0);
        ball(b, p + vec3(0, size * 0.18f, 0), vec3(size * 0.32f), kSun, 0);
    }
}
void book(Painter& b, vec3 at, vec3 half, vec3 color) {
    b.box(at, half, color, kStd);
    b.box(at + vec3(0, 0, 0.004f), {half.x * 1.02f, half.y * 0.12f, half.z}, b.c.gold, kStd);
}
void mug(Painter& b, vec3 at, vec3 color) {
    lathe(b, at, {{0.036f, 0.0f}, {0.042f, 0.02f}, {0.042f, 0.09f}}, color, 10);
    disc(b, at + vec3(0, 0.0915f, 0), {0, 1, 0}, 0.0f, 0.036f, b.c.walnut * 0.6f, kStd, 10);
    ring(b, at + vec3(0.05f, 0.045f, 0), {0, 0, 1}, 0.024f, 0.007f, color, 8);
}
void painting(Painter& b, vec3 at, float w, float h, float yaw, int picture) { // back at local z = 0
    const uint32_t first = b.vertexCount();
    b.box({0, 0, 0.02f}, {w, h, 0.02f}, b.c.gold, kStd);
    b.box({0, 0, 0.036f}, {w * 0.88f, h * 0.84f, 0.012f}, picture ? b.c.pink * 1.1f : b.c.sky, kStd);
    b.box({0, -h * 0.5f, 0.042f}, {w * 0.88f, h * 0.34f, 0.010f}, picture ? b.c.teal : b.c.sea, kStd);
    if (picture) ball(b, {0.1f * w, 0.0f, 0.045f}, {h * 0.34f, h * 0.34f, 0.012f}, b.c.sun);
    else {
        ball(b, {-w * 0.1f, -h * 0.2f, 0.045f}, {w * 0.4f, h * 0.22f, 0.012f}, b.c.sun);
        ball(b, {-w * 0.1f, h * 0.18f, 0.05f}, {w * 0.24f, h * 0.24f, 0.012f}, kLeaf);
        ball(b, {w * 0.55f, h * 0.45f, 0.045f}, {h * 0.16f, h * 0.16f, 0.010f}, b.c.white);
    }
    b.place(first, at, yaw);
}

// --- Furniture. Local space: stands on y = 0, front towards +Z.

void quilt(Painter& b, vec3 c, vec3 half, vec3 one, vec3 two) {
    cushion(b, c, half, [&](vec3 d) { return (static_cast<int>(std::floor(d.x * 5.0f + 10.0f)) + static_cast<int>(std::floor(d.z * 5.0f + 10.0f))) % 2 ? one : two; }, 6.0f, 4);
}

void teddy(Painter& b, vec3 at) {
    if (!b.c.toys) return;
    const vec3 fur{0.44f, 0.24f, 0.10f};
    ball(b, at + vec3(0, 0.07f, 0), {0.065f, 0.075f, 0.06f}, fur, 1);
    ball(b, at + vec3(0, 0.185f, 0.01f), vec3(0.06f), fur, 1);
    ball(b, at + vec3(0, 0.17f, 0.062f), {0.025f, 0.02f, 0.02f}, kCream, 1);
    for (const float s : {1.0f, -1.0f}) {
        ball(b, at + vec3(s * 0.045f, 0.235f, 0), vec3(0.023f), fur, 1);
        ball(b, at + vec3(s * 0.05f, 0.02f, 0.05f), {0.026f, 0.026f, 0.04f}, fur, 1);
        ball(b, at + vec3(s * 0.022f, 0.20f, 0.062f), vec3(0.008f), kDark * 0.3f, 0);
    }
}
void captainBed(Painter& b) {
    b.box({0, 0.17f, 0}, {0.80f, 0.17f, 1.10f}, b.c.honey, kStd);
    for (const float z : {-0.55f, 0.55f}) b.box({0, 0.17f, z}, {0.82f, 0.11f, 0.42f}, b.c.walnut * 1.5f, kStd); // drawers
    for (const float z : {-0.55f, 0.55f}) for (const float x : {-0.835f, 0.835f}) ball(b, {x, 0.18f, z}, vec3(0.025f), b.c.gold, 1);
    cushion(b, {0, 0.44f, 0}, {0.78f, 0.13f, 1.07f}, b.c.white, 7.0f, 3);
    quilt(b, {0, 0.50f, 0.28f}, {0.82f, 0.13f, 0.82f}, b.c.teal, b.c.sea);
    cushion(b, {0, 0.60f, -0.44f}, {0.80f, 0.055f, 0.14f}, b.c.white, 5.0f, 3);
    for (const float x : {-0.36f, 0.36f}) cushion(b, {x, 0.64f, -0.80f}, {0.31f, 0.11f, 0.21f}, b.c.cream * 1.05f, 3.0f, 3);
    heart(b, {0, 0.71f, -0.60f}, 0.13f, b.c.coral, {1, 0, 0}, {0, 0.75f, -0.66f}, 0.5f);
    // Head board with a scalloped top, and a canopy on four posts
    b.box({0, 0.75f, -1.07f}, {0.80f, 0.42f, 0.035f}, b.c.honey * 1.1f, kStd);
    for (const float x : {-0.5f, 0.0f, 0.5f}) lathe(b, {x, 0, 0}, {{0.001f, 0.0f}, {0.0011f, 0.01f}}, b.c.honey), b.sphere({x, 1.17f, -1.07f}, {0.27f, 0.16f, 0.04f}, 2, [&](vec3) { return b.c.honey * 1.1f; }, kStd);
    heart(b, {0, 1.06f, -1.03f}, 0.14f, b.c.gold);
    for (const float x : {-0.76f, 0.76f})
        for (const float z : {-1.06f, 1.06f}) {
            lathe(b, {x, 0, z}, {{0.05f, 0.0f}, {0.05f, 0.5f}, {0.032f, 0.6f}, {0.032f, 1.95f}}, b.c.honey, 8);
            ball(b, {x, 2.0f, z}, vec3(0.055f), b.c.gold, 1);
        }
    b.box({0, 1.93f, 0}, {0.80f, 0.025f, 1.10f}, b.c.teal, kStd);
    for (int i = 0; i < 11; ++i) // valance
        for (const float x : {-0.80f, 0.80f}) ball(b, {x, 1.87f, -1.0f + 0.2f * static_cast<float>(i)}, {0.02f, 0.10f, 0.11f}, i % 2 ? b.c.cream : b.c.sea, 1);
    for (const float x : {-0.76f, 0.76f}) for (const float z : {-1.0f, 1.0f})
        b.tube({{x, 1.9f, z}, {x, 1.4f, z * 0.96f}, {x, 1.05f, z}, {x, 0.68f, z * 0.97f}}, {0.11f, 0.085f, 0.045f, 0.09f}, 8, [&](int, int k) { return k % 2 ? b.c.sea : b.c.sea * 0.85f; }, kStd);
}
void bunk(Painter& b, int variant) { // two berths, head at -X
    for (const float x : {-0.95f, 0.95f})
        for (const float z : {-0.38f, 0.38f}) {
            lathe(b, {x, 0, z}, {{0.045f, 0.0f}, {0.04f, 0.9f}, {0.045f, 1.72f}}, b.c.honey, 8);
            ball(b, {x, 1.75f, z}, vec3(0.055f), b.c.gold, 1);
        }
    for (int level = 0; level < 2; ++level) {
        const float y = level ? 1.18f : 0.30f;
        const auto& [one, two] = b.c.quilts[static_cast<size_t>(variant * 2 + level) % b.c.quilts.size()];
        b.box({0, y, 0}, {0.97f, 0.055f, 0.40f}, b.c.honey, kStd);
        b.box({0, y + 0.10f, 0.395f}, {0.55f, 0.06f, 0.022f}, b.c.honey * 1.2f, kStd);
        heart(b, {0, y + 0.03f, 0.40f}, 0.055f, b.c.coral);
        for (const float x : {-0.95f, 0.95f}) b.box({x, y + 0.24f, 0}, {0.025f, 0.16f, 0.37f}, b.c.honey * 1.15f, kStd);
        cushion(b, {0, y + 0.12f, 0}, {0.92f, 0.08f, 0.36f}, b.c.white, 7.0f);
        quilt(b, {0.20f, y + 0.16f, 0}, {0.72f, 0.085f, 0.385f}, one, two);
        cushion(b, {-0.68f, y + 0.24f, 0}, {0.19f, 0.075f, 0.27f}, b.c.cream * 1.08f, 3.0f);
    }
    for (int i = 0; i < 4; ++i) rod(b, {0.68f, 0.42f + 0.22f * static_cast<float>(i), 0.44f}, {0.92f, 0.42f + 0.22f * static_cast<float>(i), 0.44f}, 0.016f, 0.016f, b.c.honey * 1.2f); // ladder
    for (const float x : {0.68f, 0.92f}) rod(b, {x, 0.02f, 0.44f}, {x, 1.42f, 0.44f}, 0.02f, 0.02f, b.c.honey);
    if (variant == 0 || variant == 3) teddy(b, {-0.40f, 1.40f, 0.05f});
    if (variant == 1) for (int i = 0; i < 3; ++i) book(b, {-0.38f, 0.56f + 0.035f * static_cast<float>(i), 0.12f}, {0.09f, 0.016f, 0.065f}, b.c.quilts[static_cast<size_t>(i)].first);
}
void hammock(Painter& b, int variant) { // slung fore and aft
    const auto& [one, two] = b.c.quilts[static_cast<size_t>(variant) % b.c.quilts.size()];
    constexpr int kLong = 14, kWide = 8;
    auto at = [&](int i, int k) {
        const float t = static_cast<float>(i) / kLong * 2.0f - 1.0f, u = static_cast<float>(k) / kWide * 2.0f - 1.0f, open = std::sqrt(std::max(1.0f - t * t * 0.96f, 0.0f));
        return vec3(0.34f * u * open, 0.62f + 0.62f * t * t + 0.22f * u * u * open, t * 0.92f);
    };
    for (int i = 0; i < kLong; ++i)
        for (int k = 0; k < kWide; ++k) b.flatQuad(at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1), k % 2 ? one : two, kStd);
    for (const float s : {1.0f, -1.0f}) rod(b, {0, 1.24f, s * 0.90f}, {0, 2.2f, s * 1.45f}, 0.018f, 0.018f, kRope);
    cushion(b, {0, 0.98f, -0.55f}, {0.20f, 0.075f, 0.15f}, b.c.white, 3.0f);
    teddy(b, {0.0f, 0.70f, 0.05f});
}
void seaChest(Painter& b, int variant) {
    const vec3 wood = variant ? b.c.teal * 1.2f : b.c.honey;
    b.box({0, 0.17f, 0}, {0.42f, 0.17f, 0.27f}, wood, kStd);
    b.sphere({0, 0.35f, 0}, {0.42f, 0.20f, 0.27f}, 3, [&](vec3) { return wood * 1.15f; }, kStd, [&](vec3 d) {
        const float round = std::hypot(d.y, d.z);
        return d.y < 0.0f ? 0.3f : 1.0f / std::max(std::abs(d.x), round); // half a drum
    });
    for (const float x : {-0.28f, 0.28f}) {
        b.box({x, 0.18f, 0}, {0.035f, 0.18f, 0.285f}, b.c.gold, kStd);
        std::vector<vec3> arch;
        for (int i = 0; i <= 8; ++i) arch.emplace_back(x, 0.35f + 0.205f * std::sin(static_cast<float>(i) * kPi / 8.0f), 0.275f * std::cos(static_cast<float>(i) * kPi / 8.0f));
        b.tube(arch, std::vector<float>(arch.size(), 0.026f), 6, [&](int, int) { return b.c.gold; }, kStd);
    }
    if (!b.c.hearts) b.box({0, 0.32f, 0.285f}, {0.05f, 0.065f, 0.015f}, b.c.gold, kStd);
    heart(b, {0, 0.32f, 0.275f}, 0.062f, b.c.gold);
}
void chair(Painter& b) {
    for (const float x : {-0.18f, 0.18f}) for (const float z : {-0.18f, 0.18f}) lathe(b, {x, 0, z}, {{0.022f, 0.0f}, {0.03f, 0.42f}}, b.c.honey, 7);
    b.box({0, 0.43f, 0}, {0.24f, 0.025f, 0.24f}, b.c.honey, kStd);
    cushion(b, {0, 0.49f, 0}, {0.21f, 0.05f, 0.21f}, b.c.coral, 4.0f);
    for (const float x : {-0.20f, 0.20f}) lathe(b, {x, 0.43f, -0.21f}, {{0.026f, 0.0f}, {0.022f, 0.52f}}, b.c.honey, 7);
    b.sphere({0, 0.85f, -0.21f}, {0.25f, 0.17f, 0.03f}, 2, [&](vec3) { return b.c.honey * 1.15f; }, kStd);
    heart(b, {0, 0.84f, -0.185f}, 0.07f, b.c.coral);
}
void stool(Painter& b) {
    for (int i = 0; i < 3; ++i) rod(b, aroundY(2.1f * static_cast<float>(i), 0.17f, 0.0f), aroundY(2.1f * static_cast<float>(i), 0.10f, 0.42f), 0.022f, 0.028f, b.c.honey);
    lathe(b, {0, 0.40f, 0}, {{0.17f, 0.0f}, {0.19f, 0.03f}, {0.18f, 0.06f}}, b.c.honey * 1.15f);
}
void armChair(Painter& b) {
    const vec3 cloth = b.c.leather;
    cushion(b, {0, 0.22f, 0.02f}, {0.38f, 0.15f, 0.36f}, cloth);
    cushion(b, {0, 0.41f, 0.06f}, {0.27f, 0.08f, 0.30f}, b.c.sun, 4.0f);
    cushion(b, {0, 0.66f, -0.27f}, {0.36f, 0.44f, 0.12f}, cloth, 3.2f, 3);
    for (const float x : {-0.35f, 0.35f}) cushion(b, {x, 0.42f, 0.02f}, {0.095f, 0.21f, 0.35f}, cloth * 1.1f, 3.5f, 3);
    heart(b, {0, 0.60f, -0.12f}, 0.17f, b.c.pink, {1, 0, 0}, {0, 0.95f, -0.3f}, 0.55f);
    for (const float x : {-0.28f, 0.28f}) for (const float z : {-0.25f, 0.30f}) ball(b, {x, 0.04f, z}, vec3(0.045f), b.c.walnut, 1);
}
void teaTable(Painter& b, int variant) {
    lathe(b, {0, 0, 0}, {{0.24f, 0.0f}, {0.22f, 0.04f}, {0.05f, 0.10f}, {0.07f, 0.30f}, {0.05f, 0.54f}, {0.16f, 0.575f}}, b.c.honey);
    lathe(b, {0, 0.575f, 0}, {{0.36f, 0.0f}, {0.40f, 0.015f}, {0.40f, 0.045f}}, b.c.honey * 1.2f, 24);
    disc(b, {0, 0.6225f, 0}, {0, 1, 0}, 0.0f, 0.24f, variant ? b.c.coral : b.c.white);
    disc(b, {0, 0.6215f, 0}, {0, 1, 0}, 0.24f, 0.29f, variant ? b.c.white : b.c.pink);
    if (variant) { // a game of cards and dice
        for (int i = 0; i < 7; ++i) {
            const float a = static_cast<float>(i) * 0.9f;
            b.box({0.22f * std::cos(a), 0.627f + 0.001f * static_cast<float>(i), 0.22f * std::sin(a)}, {0.035f, 0.002f, 0.05f}, i % 3 ? b.c.white : b.c.sky, kStd, {std::cos(a * 2), 0, std::sin(a * 2)});
        }
        for (const float x : {-0.03f, 0.04f}) b.box({x, 0.642f, x * 0.8f}, vec3(0.018f), b.c.white, kStd, {1, 0, x * 9.0f});
        mug(b, {-0.25f, 0.623f, 0.12f}, b.c.sea);
        mug(b, {0.27f, 0.623f, -0.12f}, b.c.sun);
    } else { // tea and cake
        ball(b, {0.02f, 0.70f, -0.08f}, {0.095f, 0.080f, 0.095f}, b.c.sky);
        lathe(b, {0.02f, 0.76f, -0.08f}, {{0.055f, 0.0f}, {0.03f, 0.03f}, {0.012f, 0.035f}, {0.016f, 0.06f}}, b.c.sky * 0.8f, 10);
        rod(b, {0.10f, 0.69f, -0.08f}, {0.19f, 0.76f, -0.08f}, 0.022f, 0.012f, b.c.sky);
        ring(b, {-0.10f, 0.705f, -0.08f}, {0, 0, 1}, 0.042f, 0.010f, b.c.sky * 0.8f, 10);
        for (const float x : {-0.22f, 0.20f}) mug(b, {x, 0.623f, 0.10f}, x > 0 ? b.c.pink : b.c.sun);
        lathe(b, {-0.02f, 0.623f, 0.19f}, {{0.075f, 0.0f}, {0.08f, 0.01f}}, b.c.white);
        lathe(b, {-0.02f, 0.633f, 0.19f}, {{0.055f, 0.0f}, {0.055f, 0.045f}, {0.057f, 0.046f}, {0.05f, 0.065f}}, b.c.pink, 12);
        ball(b, {-0.02f, 0.71f, 0.19f}, vec3(0.016f), b.c.coral, 1);
    }
}
void desk(Painter& b) {
    for (const float x : {-0.66f, 0.66f}) {
        b.box({x, 0.36f, 0}, {0.22f, 0.36f, 0.38f}, b.c.honey, kStd);
        for (const float y : {0.16f, 0.38f, 0.60f}) {
            b.box({x, y, -0.385f}, {0.18f, 0.09f, 0.012f}, b.c.honey * 1.3f, kStd);
            ball(b, {x, y, -0.41f}, vec3(0.018f), b.c.gold, 1);
        }
        heart(b, {x, 0.36f, 0.382f}, 0.12f, b.c.honey * 1.35f);
    }
    b.box({0, 0.76f, 0}, {0.92f, 0.035f, 0.43f}, b.c.walnut * 1.5f, kStd);
    b.box({0, 0.797f, 0}, {0.80f, 0.003f, 0.34f}, b.c.teal * 1.3f, kStd);
    b.box({-0.05f, 0.803f, -0.02f}, {0.34f, 0.003f, 0.23f}, b.c.cream, kStd); // chart with an island and a dotted course
    ball(b, {0.08f, 0.804f, 0.05f}, {0.085f, 0.006f, 0.06f}, kLeaf);
    ball(b, {-0.22f, 0.804f, -0.12f}, {0.05f, 0.006f, 0.04f}, kLeaf);
    for (int i = 0; i < 7; ++i) ball(b, {-0.19f + 0.035f * static_cast<float>(i), 0.807f, -0.09f + 0.015f * static_cast<float>(i)}, vec3(0.006f), b.c.coral, 0);
    for (const float x : {-0.40f, 0.30f}) rod(b, {x, 0.815f, -0.26f}, {x, 0.815f, 0.22f}, 0.022f, 0.022f, b.c.cream * 0.9f, 8);
    book(b, {0.60f, 0.825f, 0.10f}, {0.13f, 0.024f, 0.09f}, b.c.coral);
    book(b, {0.61f, 0.872f, 0.10f}, {0.11f, 0.022f, 0.08f}, b.c.sea);
    lathe(b, {0.52f, 0.80f, -0.18f}, {{0.04f, 0.0f}, {0.045f, 0.04f}, {0.02f, 0.06f}}, kDark, 10); // ink and quill
    b.tube({{0.52f, 0.84f, -0.18f}, {0.56f, 0.98f, -0.16f}, {0.64f, 1.08f, -0.13f}}, {0.004f, 0.022f, 0.004f}, 5, [&](int, int) { return b.c.white; }, kStd);
    lathe(b, {-0.66f, 0.80f, 0.12f}, {{0.075f, 0.0f}, {0.07f, 0.015f}, {0.015f, 0.03f}, {0.015f, 0.08f}, {0.035f, 0.085f}}, b.c.gold, 10); // candle
    rod(b, {-0.66f, 0.88f, 0.12f}, {-0.66f, 1.02f, 0.12f}, 0.022f, 0.021f, b.c.white, 8);
    ball(b, {-0.66f, 1.02f, 0.12f}, vec3(0.012f), kDark, 0);
    b.sphere({-0.66f, 1.055f, 0.12f}, {0.013f, 0.032f, 0.013f}, 1, [&](vec3) { return vec3(0.3f, 0.15f, 0.04f); }, MeshMaterial::Flame);
}
void bookshelf(Painter& b) {
    const vec3 leaf = b.c.toys ? kLeaf : b.c.quilts[3].first;
    b.box({0, 0.95f, -0.16f}, {0.65f, 0.95f, 0.02f}, b.c.walnut * 1.4f, kStd);
    for (const float x : {-0.63f, 0.63f}) b.box({x, 0.95f, 0}, {0.028f, 0.95f, 0.18f}, b.c.honey, kStd);
    const std::array<vec3, 7> colors{b.c.coral, b.c.teal * 1.4f, b.c.sun, b.c.sea, b.c.lilac, b.c.pink, leaf};
    for (int s = 0; s < 5; ++s) {
        const float y = 0.05f + 0.45f * static_cast<float>(s);
        b.box({0, y, 0}, {0.62f, 0.025f, 0.18f}, b.c.honey * 1.15f, kStd);
        if (s == 4) break;
        float x = -0.56f;
        const float end = s == 1 ? 0.10f : s == 2 ? 0.32f : 0.50f;
        while (x < end) {
            const float w = b.rng().range(0.022f, 0.042f), h = b.rng().range(0.11f, 0.175f);
            book(b, {x + w, y + 0.025f + h, 0.0f}, {w - 0.002f, h, 0.12f}, colors[static_cast<size_t>(b.rng().range(0.0f, 6.99f))]);
            x += 2.0f * w;
        }
        if (s == 1) { // ship in a bottle
            b.sphere({0.36f, y + 0.11f, 0.02f}, {0.17f, 0.085f, 0.085f}, 2, [&](vec3 d) { return d.y < -0.2f ? b.c.sea : b.c.sky * 1.3f; }, kStd);
            rod(b, {0.20f, y + 0.11f, 0.02f}, {0.13f, y + 0.11f, 0.02f}, 0.03f, 0.03f, b.c.sky);
        }
        if (s == 2) { planter(b, {0.46f, y + 0.025f, 0.02f}, 0.065f, b.c.pink); blossoms(b, {0.46f, y + 0.18f, 0.02f}, 0.07f, 6, 0.032f); }
    }
    ball(b, {-0.35f, 1.98f, 0}, {0.10f, 0.10f, 0.10f}, b.c.pink * 1.1f); // a shell and a starfish on top
    star(b, {0.25f, 1.98f, 0.0f}, 0.12f, b.c.sun);
}
void globe(Painter& b) {
    const vec3 leaf = b.c.toys ? kLeaf : b.c.quilts[3].first;
    for (int i = 0; i < 3; ++i) rod(b, aroundY(2.1f * static_cast<float>(i), 0.23f, 0.0f), aroundY(2.1f * static_cast<float>(i), 0.05f, 0.42f), 0.022f, 0.028f, b.c.walnut * 1.5f);
    lathe(b, {0, 0.40f, 0}, {{0.06f, 0.0f}, {0.025f, 0.08f}, {0.025f, 0.24f}}, b.c.gold, 10);
    b.sphere({0, 0.86f, 0}, vec3(0.23f), 4, [&](vec3 d) {
        const float land = std::sin(4.1f * d.x + 1.0f) * std::cos(3.7f * d.z) + 0.7f * std::sin(5.3f * d.y + 2.0f * d.x);
        return std::abs(d.y) > 0.88f ? b.c.white : land > 0.55f ? leaf * 1.4f : land > 0.40f ? b.c.sun : b.c.sea;
    }, kStd);
    ring(b, {0, 0.86f, 0}, glm::normalize(vec3(1, 0.35f, 0)), 0.255f, 0.012f, b.c.gold, 28);
}
void rug(Painter& b, int variant) {
    const float y = 0.012f;
    if (variant < 3) {
        const float size = variant == 0 ? 1.15f : variant == 1 ? 0.55f : 0.48f;
        const std::array<std::array<vec3, 4>, 3> colors{{{b.c.coral, b.c.cream, b.c.teal * 1.4f, b.c.sun}, {b.c.pink, b.c.white, b.c.pink, b.c.white}, {b.c.sea, b.c.white, b.c.sky, b.c.white}}};
        for (int i = 0; i < 4; ++i) disc(b, {0, y, 0}, {0, 1, 0}, size * (0.75f - 0.25f * static_cast<float>(i)), size * (1.0f - 0.25f * static_cast<float>(i)), colors[static_cast<size_t>(variant)][static_cast<size_t>(i)], kStd, 32);
        for (int i = 0; i < 28 && variant == 0; ++i) ball(b, aroundY(2.0f * kPi * static_cast<float>(i) / 28.0f, size + 0.04f, y), {0.05f, 0.014f, 0.05f}, i % 2 ? b.c.sun : b.c.coral, 1);
        return;
    }
    const float w = variant == 3 ? 0.9f : 1.55f, l = variant == 3 ? 0.55f : 1.15f;
    b.box({0, y * 0.5f, 0}, {w, y * 0.5f, l}, b.c.teal * 1.4f, kStd);
    b.box({0, y * 0.5f + 0.003f, 0}, {w - 0.09f, y * 0.5f, l - 0.09f}, b.c.sun, kStd);
    b.box({0, y * 0.5f + 0.006f, 0}, {w - 0.13f, y * 0.5f, l - 0.13f}, b.c.coral, kStd);
    for (int i = -2; i <= 2; ++i) star(b, {0.3f * static_cast<float>(i) * w, y + 0.004f, 0}, 0.13f, b.c.cream, {1, 0, 0}, {0, 0.02f, -1});
    for (int i = 0; i < 18; ++i) for (const float s : {1.0f, -1.0f}) b.box({s * (w + 0.04f), 0.005f, l * (static_cast<float>(i) / 8.5f - 1.0f)}, {0.05f, 0.005f, 0.016f}, b.c.cream, kStd);
}
void plant(Painter& b, int variant) {
    if (variant == 2) { planter(b, {0, 0, 0}, 0.22f, b.c.coral); blossoms(b, {0, 0.40f, 0}, 0.24f, 14, 0.065f); return; }
    planter(b, {0, 0, 0}, 0.18f, variant ? b.c.pink : b.c.sun);
    if (variant == 1) { // cactus with a flower
        cushion(b, {0, 0.52f, 0}, {0.10f, 0.27f, 0.10f}, [&](vec3 d) { return kLeaf * (std::sin(std::atan2(d.x, d.z) * 9.0f) > 0 ? 1.5f : 1.1f); }, 2.6f);
        for (const float s : {1.0f, -1.0f}) {
            b.tube({{s * 0.07f, 0.48f + 0.06f * s, 0}, {s * 0.17f, 0.50f + 0.06f * s, 0}, {s * 0.19f, 0.62f + 0.06f * s, 0}}, {0.045f, 0.05f, 0.045f}, 9, [&](int, int) { return kLeaf * 1.3f; }, kStd);
            ball(b, {s * 0.19f, 0.625f + 0.06f * s, 0}, vec3(0.045f), kLeaf * 1.3f, 1);
        }
        blossoms(b, {0, 0.79f, 0}, 0.03f, 2, 0.05f);
        return;
    }
    for (int i = 0; i < 9; ++i) { // broad leaves
        const float a = 2.4f * static_cast<float>(i), lean = 0.10f + 0.026f * static_cast<float>(i), top = 0.95f - 0.055f * static_cast<float>(i);
        const vec3 tip = aroundY(a, lean + 0.05f, top), side = aroundY(a + 0.5f * kPi);
        rod(b, {0, 0.28f, 0}, tip, 0.010f, 0.007f, kLeaf, 4);
        for (const float s : {1.0f, -1.0f}) b.flatQuad(tip - aroundY(a, 0.04f, 0.05f), tip + side * (0.07f * s) + vec3(0, 0.02f, 0), tip + aroundY(a, 0.16f, -0.02f), tip + aroundY(a, 0.05f), kLeaf * (s > 0 ? 1.5f : 1.2f), kStd);
    }
}
void cat(Painter& b, int variant) { // curled up asleep
    const vec3 fur = variant == 0 ? vec3(0.72f, 0.30f, 0.07f) : variant == 1 ? vec3(0.30f, 0.31f, 0.34f) : vec3(0.035f), pale = variant == 2 ? kWhite : fur * 1.3f;
    b.sphere({0, 0.095f, 0}, {0.20f, 0.10f, 0.155f}, 3, [&](vec3 d) { return variant != 2 && std::sin(d.x * 16.0f) > 0.55f && d.y > 0.1f ? fur * 0.65f : fur; }, kStd);
    const vec3 head{0.135f, 0.115f, 0.115f};
    ball(b, head, {0.085f, 0.074f, 0.078f}, fur);
    ball(b, head + vec3(0.0f, -0.018f, 0.062f), {0.036f, 0.026f, 0.026f}, pale, 1);
    ball(b, head + vec3(0, -0.004f, 0.088f), vec3(0.008f), kPink, 0);
    for (const float s : {1.0f, -1.0f}) {
        b.cone(head + vec3(s * 0.048f, 0.05f, 0), head + vec3(s * 0.062f, 0.115f, 0), 0.032f, 4, fur * 0.9f, kStd);
        b.box(head + vec3(s * 0.034f, 0.014f, 0.071f), {0.015f, 0.004f, 0.004f}, kDark * 0.4f, kStd, {1, s * 0.3f, 0}); // closed eyes
    }
    std::vector<vec3> tail;
    for (int i = 0; i <= 9; ++i) tail.push_back(vec3(-0.02f, 0.035f, 0.02f) + aroundY(3.4f - 0.24f * static_cast<float>(i), 0.20f));
    b.tube(tail, std::vector<float>(tail.size(), 0.028f), 7, [&](int r, int) { return r > 7 ? pale : fur; }, kStd);
}
void pot(Painter& b, vec3 at, float r, vec3 color, bool lid) {
    lathe(b, at, {{r * 0.85f, 0.0f}, {r, r * 0.25f}, {r, r * 1.1f}, {r * 1.07f, r * 1.12f}, {r * 1.07f, r * 1.2f}}, color);
    for (const float s : {1.0f, -1.0f}) ring(b, at + vec3(s * r * 1.08f, r * 0.8f, 0), {0, 1, 0}, r * 0.22f, r * 0.06f, color * 0.7f, 8);
    if (!lid) { disc(b, at + vec3(0, r * 1.21f, 0), {0, 1, 0}, 0.0f, r, kBread * 1.3f); for (int i = 0; i < 6; ++i) ball(b, at + aroundY(2.4f * static_cast<float>(i), r * 0.55f, r * 1.22f), vec3(r * 0.16f), i % 2 ? b.c.coral : kLeaf * 1.6f, 1); return; }
    lathe(b, at + vec3(0, r * 1.2f, 0), {{r, 0.0f}, {r * 0.75f, r * 0.2f}, {r * 0.1f, r * 0.27f}}, color * 1.2f);
    ball(b, at + vec3(0, r * 1.54f, 0), vec3(r * 0.13f), b.c.gold, 1);
}
void stove(Painter& b) {
    b.box({0, 0.50f, -0.02f}, {0.64f, 0.38f, 0.40f}, b.c.stove, kStd);
    for (const float x : {-0.56f, 0.56f}) for (const float z : {-0.34f, 0.32f}) lathe(b, {x, 0, z}, {{0.035f, 0.0f}, {0.055f, 0.13f}}, kIron * 2.0f, 8);
    b.box({0, 0.90f, 0}, {0.68f, 0.035f, 0.45f}, kIron * 2.0f, kStd);
    for (const float x : {-0.31f, 0.31f}) { // two doors: fire and oven
        b.box({x, 0.50f, 0.39f}, {0.26f, 0.24f, 0.025f}, b.c.stove * 0.75f, kStd);
        ring(b, {x, 0.50f, 0.418f}, {0, 0, 1}, 0.15f, 0.018f, b.c.gold);
        if (x < 0) disc(b, {x, 0.50f, 0.419f}, {0, 0, 1}, 0.0f, 0.145f, {0.14f, 0.040f, 0.006f}, MeshMaterial::Flame);
        else disc(b, {x, 0.50f, 0.419f}, {0, 0, 1}, 0.0f, 0.145f, kDark * 0.7f);
        rod(b, {x - 0.14f, 0.70f, 0.44f}, {x + 0.14f, 0.70f, 0.44f}, 0.014f, 0.014f, b.c.gold);
    }
    heart(b, {0, 0.80f, 0.385f}, 0.05f, b.c.gold);
    pot(b, {-0.30f, 0.935f, 0.08f}, 0.18f, b.c.sea, false);
    rod(b, {-0.34f, 1.10f, 0.10f}, {-0.20f, 1.42f, 0.02f}, 0.012f, 0.016f, b.c.honey); // spoon
    ball(b, {0.32f, 1.05f, 0.05f}, {0.15f, 0.12f, 0.15f}, b.c.sun); // kettle
    rod(b, {0.44f, 1.04f, 0.05f}, {0.55f, 1.14f, 0.05f}, 0.03f, 0.016f, b.c.sun);
    ring(b, {0.32f, 1.17f, 0.05f}, {0, 0, 1}, 0.10f, 0.012f, b.c.walnut, 14);
    lathe(b, {0, 0.93f, -0.30f}, {{0.13f, 0.0f}, {0.085f, 0.08f}, {0.085f, 0.7f}, {0.11f, 0.71f}, {0.11f, 0.77f}, {0.085f, 0.78f}, {0.085f, 1.30f}}, kIron * 2.2f, 12); // chimney
}
void bread(Painter& b, vec3 at) {
    ball(b, at + vec3(0, 0.045f, 0), {0.15f, 0.06f, 0.075f}, kBread);
    for (const float x : {-0.07f, 0.0f, 0.07f}) b.box(at + vec3(x, 0.10f, 0), {0.010f, 0.006f, 0.045f}, kCream, kStd, {1, 0, 0.5f});
}
void plate(Painter& b, vec3 at, vec3 color) {
    lathe(b, at, {{0.08f, 0.0f}, {0.115f, 0.014f}, {0.108f, 0.016f}}, b.c.white, 18);
    disc(b, at + vec3(0, 0.0175f, 0), {0, 1, 0}, 0.075f, 0.095f, color, kStd, 18);
}
void counter(Painter& b, int variant) {
    b.box({0, 0.42f, -0.01f}, {0.88f, 0.42f, 0.28f}, b.c.panel * 1.15f, kStd);
    b.box({0, 0.87f, 0}, {0.92f, 0.03f, 0.32f}, b.c.honey * 1.35f, kStd);
    for (const float x : {-0.58f, 0.0f, 0.58f}) {
        b.box({x, 0.36f, 0.275f}, {0.25f, 0.28f, 0.015f}, b.c.front, kStd);
        b.box({x, 0.74f, 0.275f}, {0.25f, 0.065f, 0.015f}, b.c.front, kStd);
        ball(b, {x, 0.74f, 0.30f}, vec3(0.018f), b.c.gold, 1);
        heart(b, {x, 0.40f, 0.288f}, 0.075f, b.c.sea);
    }
    if (variant == 0) { // baking
        b.box({-0.35f, 0.915f, 0.05f}, {0.26f, 0.014f, 0.17f}, b.c.honey * 0.9f, kStd);
        bread(b, {-0.40f, 0.93f, 0.02f});
        b.box({-0.16f, 0.935f, 0.08f}, {0.09f, 0.004f, 0.018f}, b.c.steel * 2.0f, kStd);
        for (int i = 0; i < 3; ++i) lathe(b, {0.18f + 0.20f * static_cast<float>(i), 0.90f, -0.10f}, {{0.07f - 0.008f * static_cast<float>(i), 0.0f}, {0.075f - 0.008f * static_cast<float>(i), 0.17f - 0.02f * static_cast<float>(i)}, {0.045f, 0.19f - 0.02f * static_cast<float>(i)}, {0.05f, 0.22f - 0.02f * static_cast<float>(i)}}, i == 0 ? b.c.coral : i == 1 ? b.c.sun : b.c.pink);
        rod(b, {0.20f, 0.93f, 0.17f}, {0.58f, 0.93f, 0.13f}, 0.032f, 0.032f, b.c.honey, 9); // rolling pin
    } else { // washing up, and a cake
        lathe(b, {-0.45f, 0.885f, 0.02f}, {{0.22f, 0.0f}, {0.25f, 0.10f}, {0.22f, 0.105f}}, b.c.white, 20);
        disc(b, {-0.45f, 0.975f, 0.02f}, {0, 1, 0}, 0.0f, 0.23f, b.c.sky);
        for (int i = 0; i < 6; ++i) ball(b, vec3(-0.45f, 0.99f, 0.02f) + aroundY(1.9f * static_cast<float>(i), 0.13f), vec3(0.03f + 0.006f * static_cast<float>(i % 3)), b.c.white, 1);
        b.tube({{-0.45f, 0.90f, -0.25f}, {-0.45f, 1.18f, -0.25f}, {-0.45f, 1.24f, -0.17f}, {-0.45f, 1.17f, -0.10f}}, {0.022f, 0.022f, 0.022f, 0.022f}, 8, [&](int, int) { return b.c.gold; }, kStd);
        lathe(b, {0.30f, 0.90f, 0.0f}, {{0.09f, 0.0f}, {0.03f, 0.02f}, {0.03f, 0.09f}, {0.20f, 0.10f}, {0.20f, 0.115f}}, b.c.sky, 20);
        lathe(b, {0.30f, 1.015f, 0.0f}, {{0.155f, 0.0f}, {0.155f, 0.06f}, {0.16f, 0.061f}, {0.16f, 0.12f}}, b.c.pink, 20);
        disc(b, {0.30f, 1.1355f, 0.0f}, {0, 1, 0}, 0.0f, 0.16f, b.c.white);
        for (int i = 0; i < 7; ++i) ball(b, vec3(0.30f, 1.15f, 0) + aroundY(0.9f * static_cast<float>(i), 0.115f), vec3(0.022f), b.c.coral, 1);
    }
}
void dresser(Painter& b) {
    b.box({0, 0.42f, 0}, {0.62f, 0.42f, 0.24f}, b.c.front, kStd);
    b.box({0, 0.86f, 0}, {0.65f, 0.025f, 0.26f}, b.c.honey * 1.3f, kStd);
    for (const float x : {-0.30f, 0.30f}) { b.box({x, 0.40f, 0.235f}, {0.26f, 0.34f, 0.015f}, b.c.panel * 1.1f, kStd); heart(b, {x, 0.44f, 0.25f}, 0.10f, b.c.cream); ball(b, {x * 0.35f, 0.40f, 0.265f}, vec3(0.018f), b.c.gold, 1); }
    b.box({0, 1.33f, -0.21f}, {0.62f, 0.47f, 0.02f}, b.c.panel, kStd);
    for (const float x : {-0.60f, 0.60f}) b.box({x, 1.33f, -0.10f}, {0.022f, 0.47f, 0.12f}, b.c.front, kStd);
    const std::array<vec3, 4> colors{b.c.coral, b.c.sea, b.c.sun, b.c.pink};
    for (int s = 0; s < 3; ++s) {
        const float y = 1.10f + 0.34f * static_cast<float>(s);
        b.box({0, y, -0.10f}, {0.62f, 0.018f, 0.12f}, b.c.front, kStd);
        if (s == 2) break;
        for (int i = 0; i < 4; ++i) { // plates standing up
            const vec3 p{-0.42f + 0.28f * static_cast<float>(i), y + 0.135f, -0.155f}, n = glm::normalize(vec3(0, 0.2f, 1));
            disc(b, p, n, 0.0f, 0.075f, b.c.white, kStd, 18);
            disc(b, p, n, 0.075f, 0.115f, colors[static_cast<size_t>(i + s) % 4], kStd, 18);
        }
        for (int i = 0; i < 3; ++i) mug(b, {-0.30f + 0.28f * static_cast<float>(i), y + 0.018f, -0.03f}, colors[static_cast<size_t>(i + s + 1) % 4]);
    }
    lathe(b, {-0.32f, 0.885f, 0.02f}, {{0.10f, 0.0f}, {0.17f, 0.09f}, {0.16f, 0.092f}}, b.c.sky, 18); // fruit bowl
    for (int i = 0; i < 6; ++i) ball(b, vec3(-0.32f, 0.99f, 0.02f) + aroundY(1.05f * static_cast<float>(i), 0.085f), vec3(0.05f), i % 3 == 0 ? kCoral : i % 3 == 1 ? b.c.sun : kLeaf * 2.0f, 1);
    lathe(b, {0.32f, 0.885f, 0.02f}, {{0.06f, 0.0f}, {0.075f, 0.08f}, {0.04f, 0.15f}, {0.05f, 0.18f}}, b.c.pink);
    blossoms(b, {0.32f, 1.09f, 0.02f}, 0.09f, 8, 0.036f);
}
void messTable(Painter& b) {
    for (const float x : {-0.92f, 0.92f}) for (const float z : {-0.28f, 0.28f}) lathe(b, {x, 0, z}, {{0.04f, 0.0f}, {0.055f, 0.12f}, {0.035f, 0.2f}, {0.055f, 0.70f}}, b.c.honey, 9);
    b.box({0, 0.735f, 0}, {1.20f, 0.035f, 0.42f}, b.c.honey * 1.2f, kStd);
    for (int i = -6; i <= 6; ++i) b.box({0.18f * static_cast<float>(i), 0.773f, 0}, {0.09f, 0.004f, 0.17f}, i % 2 ? b.c.white : b.c.coral, kStd); // runner
    const std::array<vec3, 3> colors{b.c.sea, b.c.pink, b.c.sun};
    for (int i = 0; i < 3; ++i)
        for (const float z : {-0.29f, 0.29f}) {
            const float x = -0.75f + 0.75f * static_cast<float>(i);
            plate(b, {x, 0.772f, z}, colors[static_cast<size_t>(i)]);
            mug(b, {x + 0.20f, 0.772f, z * 0.9f}, colors[static_cast<size_t>(i + 1) % 3]);
            if (z > 0) ball(b, {x, 0.80f, z}, {0.045f, 0.022f, 0.032f}, kBread, 1);
            for (const float s : {-0.15f, 0.15f}) b.box({x + s, 0.775f, z}, {0.007f, 0.003f, 0.06f}, b.c.steel * 2.2f, kStd);
        }
    bread(b, {-0.38f, 0.777f, 0});
    // Cheese with a slice out of it
    for (int i = 0; i < 9; ++i) {
        const float a0 = 0.6f * static_cast<float>(i), a1 = a0 + 0.6f;
        const vec3 c{0.38f, 0.777f, 0}, up{0, 0.08f, 0};
        b.flatTri(c + up, c + aroundY(a1, 0.13f) + up, c + aroundY(a0, 0.13f) + up, b.c.sun * 1.1f, kStd);
        b.flatQuad(c + aroundY(a0, 0.13f), c + aroundY(a0, 0.13f) + up, c + aroundY(a1, 0.13f) + up, c + aroundY(a1, 0.13f), b.c.sun * 0.85f, kStd);
        if (i == 0 || i == 8) { const float a = i ? a1 : a0; b.flatQuad(c, c + up, c + aroundY(a, 0.13f) + up, c + aroundY(a, 0.13f), b.c.sun * 1.2f, kStd); }
    }
    lathe(b, {0.0f, 0.777f, 0}, {{0.05f, 0.0f}, {0.065f, 0.06f}, {0.03f, 0.12f}, {0.04f, 0.15f}}, b.c.sky);
    blossoms(b, {0.0f, 0.96f, 0}, 0.075f, 7, 0.032f);
}
void bench(Painter& b) {
    b.box({0, 0.41f, 0}, {1.10f, 0.03f, 0.16f}, b.c.honey * 1.15f, kStd);
    for (const float x : {-0.8f, 0.8f}) b.box({x, 0.19f, 0}, {0.035f, 0.19f, 0.12f}, b.c.honey, kStd);
    for (const float x : {-0.70f, 0.0f, 0.70f}) cushion(b, {x, 0.455f, 0}, {0.26f, 0.03f, 0.145f}, x == 0.0f ? b.c.cream : b.c.coral, 4.0f);
}
void barrel(Painter& b, int open) { // open: 1 apples, 2 oranges
    b.tube({{0, 0.0f, 0}, {0, 0.12f, 0}, {0, 0.42f, 0}, {0, 0.72f, 0}, {0, 0.84f, 0}}, {0.25f, 0.29f, 0.325f, 0.29f, 0.25f}, 16, [&](int, int k) { return b.c.honey * (k % 2 ? 0.88f : 1.08f); }, kStd);
    for (const float y : {0.10f, 0.27f, 0.57f, 0.74f}) { const float r = 0.327f - 0.42f * (y - 0.42f) * (y - 0.42f); lathe(b, {0, y - 0.022f, 0}, {{r - 0.02f, 0.0f}, {r + 0.008f, 0.004f}, {r + 0.008f, 0.040f}, {r - 0.02f, 0.044f}}, b.c.steel, 18); }
    if (!open) return;
    for (int i = 0; i < 14; ++i) {
        const vec3 p = aroundY(2.4f * static_cast<float>(i), 0.055f * std::sqrt(static_cast<float>(i)), 0.90f - 0.004f * static_cast<float>(i));
        ball(b, p, vec3(0.068f), open == 1 ? (i % 4 ? kCoral : kLeaf * 2.0f) : vec3(0.80f, 0.33f, 0.05f), 1);
        if (open == 1) rod(b, p + vec3(0, 0.05f, 0), p + vec3(0.01f, 0.095f, 0), 0.006f, 0.005f, b.c.walnut, 4);
    }
}
void crate(Painter& b, int variant) {
    b.box({0, 0.36f, 0}, {0.33f, 0.33f, 0.33f}, b.c.honey * 0.9f, kStd);
    for (const float x : {-0.31f, 0.31f}) for (const float z : {-0.31f, 0.31f}) b.box({x, 0.36f, z}, {0.05f, 0.36f, 0.05f}, b.c.honey * 1.25f, kStd);
    for (const float y : {0.05f, 0.67f}) for (const float s : {-0.32f, 0.32f}) { b.box({0, y, s}, {0.35f, 0.05f, 0.04f}, b.c.honey * 1.25f, kStd); b.box({s, y, 0}, {0.04f, 0.05f, 0.35f}, b.c.honey * 1.25f, kStd); }
    if (variant && b.c.hearts) heart(b, {0, 0.34f, 0.335f}, 0.14f, b.c.coral); else star(b, {0, 0.36f, 0.335f}, 0.16f, b.c.teal * 1.4f);
}
void sacks(Painter& b) {
    for (const float x : {-0.20f, 0.20f}) {
        b.sphere({x, 0.24f, 0.02f * x}, {0.21f, 0.27f, 0.22f}, 3, [&](vec3) { return b.c.cream * 0.8f; }, kStd, [&](vec3 d) { return 1.0f / std::pow(std::pow(std::abs(d.x), 3.0f) + std::pow(std::abs(d.y), 3.0f) + std::pow(std::abs(d.z), 3.0f), 0.25f); });
        lathe(b, {x, 0.47f, 0}, {{0.07f, 0.0f}, {0.045f, 0.05f}, {0.10f, 0.14f}}, b.c.cream * 0.9f, 10);
        ring(b, {x, 0.52f, 0}, {0, 1, 0}, 0.055f, 0.014f, b.c.coral, 10);
    }
    heart(b, {-0.20f, 0.25f, 0.215f}, 0.08f, b.c.coral);
}
void toilet(Painter& b) { // bench with a round seat, lid up; a hole over the sea in truth
    b.box({0, 0.21f, 0}, {0.42f, 0.21f, 0.32f}, b.c.enamel, kStd);
    b.box({0, 0.44f, 0}, {0.45f, 0.025f, 0.34f}, b.c.honey * 1.3f, kStd);
    ring(b, {0, 0.475f, 0.06f}, {0, 1, 0}, 0.165f, 0.038f, b.c.seat, 24);
    disc(b, {0, 0.468f, 0.06f}, {0, 1, 0}, 0.0f, 0.15f, kDark * 0.5f);
    b.sphere({0, 0.70f, -0.17f}, {0.20f, 0.22f, 0.03f}, 3, [&](vec3) { return b.c.seat; }, kStd);
    heart(b, {0, 0.70f, -0.135f}, 0.09f, b.c.white);
    heart(b, {0, 0.20f, 0.322f}, 0.10f, b.c.seat);
    // paper on a hook, and a bucket with a brush
    rod(b, {0.34f, 0.58f, -0.05f}, {0.34f, 0.58f, 0.12f}, 0.055f, 0.055f, b.c.white * 1.05f, 12);
    b.box({0.34f, 0.52f, 0.118f}, {0.004f, 0.07f, 0.05f}, b.c.white, kStd);
    rod(b, {0.34f, 0.46f, -0.08f}, {0.34f, 0.60f, -0.08f}, 0.012f, 0.012f, b.c.gold);
}
void washStand(Painter& b, int variant) {
    const vec3 paint = variant ? b.c.sky : b.c.pink;
    b.box({0, 0.38f, 0}, {0.34f, 0.38f, 0.20f}, b.c.enamel, kStd);
    for (const float x : {-0.16f, 0.16f}) { b.box({x, 0.36f, 0.20f}, {0.14f, 0.28f, 0.01f}, b.c.toys ? paint : b.c.panel, kStd); ball(b, {x * 0.3f, 0.38f, 0.22f}, vec3(0.015f), b.c.gold, 1); }
    b.box({0, 0.78f, 0}, {0.37f, 0.022f, 0.23f}, b.c.honey * 1.3f, kStd);
    lathe(b, {0, 0.79f, 0.02f}, {{0.09f, 0.0f}, {0.17f, 0.10f}, {0.155f, 0.105f}}, b.c.white, 20);
    disc(b, {0, 0.875f, 0.02f}, {0, 1, 0}, 0.0f, 0.15f, b.c.sky, kStd, 20);
    lathe(b, {0.27f, 0.80f, -0.06f}, {{0.045f, 0.0f}, {0.06f, 0.08f}, {0.03f, 0.16f}, {0.045f, 0.20f}}, paint, 12);
    ball(b, {-0.27f, 0.82f, 0.05f}, {0.045f, 0.022f, 0.03f}, b.c.pink, 1); // soap
    ring(b, {0, 1.40f, -0.17f}, {0, 0, 1}, 0.21f, 0.026f, b.c.gold, 26); // mirror
    disc(b, {0, 1.40f, -0.168f}, {0, 0, 1}, 0.0f, 0.205f, b.c.sky * 1.25f);
    b.box({-0.05f, 1.44f, -0.166f}, {0.10f, 0.012f, 0.001f}, b.c.white * 1.1f, kStd, {1, 1, 0});
    heart(b, {0, 1.64f, -0.165f}, 0.055f, b.c.coral);
}
void bathtub(Painter& b) {
    // An oval tub on lion's feet, full to the brim with bubbles
    constexpr int kSteps = 28;
    const std::array<glm::vec2, 6> profile{{{0.62f, 0.10f}, {0.80f, 0.20f}, {0.93f, 0.55f}, {1.0f, 0.60f}, {0.94f, 0.62f}, {0.86f, 0.50f}}};
    for (size_t r = 0; r + 1 < profile.size(); ++r)
        for (int i = 0; i < kSteps; ++i) {
            auto at = [&](size_t k, int s) { const float a = 2.0f * kPi * static_cast<float>(s) / kSteps; return vec3(0.43f * std::cos(a) * profile[k].x, profile[k].y, 0.84f * std::sin(a) * profile[k].x); };
            b.flatQuad(at(r, i), at(r + 1, i), at(r + 1, i + 1), at(r, i + 1), r < 2 ? b.c.tub : b.c.enamel, kStd);
        }
    ball(b, {0, 0.50f, 0}, {0.37f, 0.015f, 0.72f}, b.c.sky, 3);
    for (int i = 0; i < 26; ++i) {
        const vec3 p = aroundY(2.4f * static_cast<float>(i), 0.062f * std::sqrt(static_cast<float>(i)));
        ball(b, {p.x, 0.52f + b.rng().range(0.0f, 0.06f), 1.55f * p.z - 0.18f}, vec3(b.rng().range(0.045f, 0.10f)), b.c.white * 1.08f, 1);
    }
    for (const float x : {-0.26f, 0.26f}) for (const float z : {-0.50f, 0.50f}) ball(b, {x, 0.06f, z}, {0.055f, 0.065f, 0.055f}, b.c.gold, 1);
    if (b.c.toys) { // the duck
    const vec3 d{0.05f, 0.555f, 0.50f};
    ball(b, d, {0.075f, 0.055f, 0.095f}, vec3(0.90f, 0.62f, 0.06f));
    ball(b, d + vec3(0, 0.085f, 0.045f), vec3(0.052f), vec3(0.90f, 0.62f, 0.06f));
    ball(b, d + vec3(0, 0.077f, 0.100f), {0.026f, 0.012f, 0.026f}, vec3(0.85f, 0.25f, 0.04f), 1);
    for (const float s : {1.0f, -1.0f}) ball(b, d + vec3(s * 0.024f, 0.10f, 0.086f), vec3(0.009f), kDark * 0.2f, 0);
    }
    b.tube({{0, 0.45f, -0.86f}, {0, 0.88f, -0.86f}, {0, 0.95f, -0.78f}, {0, 0.88f, -0.70f}}, {0.024f, 0.024f, 0.024f, 0.026f}, 8, [&](int, int) { return b.c.gold; }, kStd);
}
void towelRack(Painter& b) {
    for (const float x : {-0.33f, 0.33f}) lathe(b, {x, 0, 0}, {{0.03f, 0.0f}, {0.022f, 1.0f}}, b.c.honey, 8);
    for (const float y : {0.55f, 0.95f}) rod(b, {-0.35f, y, 0}, {0.35f, y, 0}, 0.018f, 0.018f, b.c.honey);
    b.box({-0.14f, 0.76f, 0}, {0.15f, 0.21f, 0.03f}, b.c.pink, kStd);
    b.box({0.18f, 0.80f, 0}, {0.12f, 0.17f, 0.03f}, b.c.sea, kStd);
    for (const float y : {0.62f, 0.68f}) b.box({-0.14f, y, 0}, {0.152f, 0.012f, 0.032f}, b.c.white, kStd);
}
void treasure(Painter& b) {
    b.box({0, 0.19f, -0.30f}, {0.48f, 0.19f, 0.28f}, kWalnut * 1.8f, kStd);
    for (const float x : {-0.34f, 0.34f}) b.box({x, 0.19f, -0.30f}, {0.045f, 0.20f, 0.295f}, kGold, kStd);
    b.box({0, 0.60f, -0.60f}, {0.48f, 0.24f, 0.035f}, kWalnut * 1.8f, kStd, {1, 0, 0}, {0, 1, -0.25f});
    b.sphere({0, 0.38f, -0.30f}, {0.43f, 0.16f, 0.24f}, 3, [&](vec3) { return kSun; }, kStd);
    b.sphere({0.05f, 0.0f, 0.25f}, {0.80f, 0.20f, 0.36f}, 3, [&](vec3) { return kSun; }, kStd);
    const std::array<vec3, 4> gems{kCoral * 1.2f, kSea * 1.3f, kLilac * 1.3f, kWhite};
    for (int i = 0; i < 70; ++i) {
        const float a = 2.4f * static_cast<float>(i), r = std::sqrt(static_cast<float>(i) / 70.0f);
        const bool chest = i % 3 == 0;
        const float h = std::sqrt(std::max(1.0f - 0.9f * r * r, 0.0f));
        const vec3 p = chest ? vec3(0.40f * r * std::cos(a), 0.39f + 0.16f * h, -0.30f + 0.22f * r * std::sin(a)) : vec3(0.05f + 0.80f * r * std::cos(a), 0.20f * h + 0.01f, 0.25f + 0.36f * r * std::sin(a));
        if (i % 7 == 0) ball(b, p, vec3(0.036f), gems[static_cast<size_t>(i / 7) % 4], 0);
        else disc(b, p + vec3(0, 0.008f, 0), glm::normalize(vec3(0.5f * std::cos(a * 3), 1, 0.5f * std::sin(a * 5))), 0.0f, 0.042f, kGold * (i % 2 ? 1.25f : 1.0f), kStd, 10);
    }
    lathe(b, {0.55f, 0.13f, 0.22f}, {{0.055f, 0.0f}, {0.018f, 0.02f}, {0.018f, 0.10f}, {0.075f, 0.16f}, {0.08f, 0.23f}}, kGold * 1.2f, 12); // goblet
    lathe(b, {-0.45f, 0.17f, 0.25f}, {{0.10f, 0.0f}, {0.105f, 0.07f}}, kGold * 1.25f, 14); // crown
    for (int i = 0; i < 6; ++i) { const vec3 p = vec3(-0.45f, 0.24f, 0.25f) + aroundY(1.047f * static_cast<float>(i), 0.10f); b.cone(p, p + vec3(0, 0.08f, 0), 0.04f, 4, kGold * 1.2f, kStd); ball(b, p + vec3(0, 0.09f, 0), vec3(0.016f), gems[static_cast<size_t>(i) % 3], 0); }
}
void furnish(Painter& b, const Furnishing& f) {
    using F = Furniture;
    const uint32_t first = b.vertexCount();
    switch (f.kind) {
    case F::CaptainBed: captainBed(b); break;
    case F::Bunk: bunk(b, f.variant); break;
    case F::Hammock: hammock(b, f.variant); break;
    case F::SeaChest: seaChest(b, f.variant); break;
    case F::Desk: desk(b); break;
    case F::Chair: chair(b); break;
    case F::Stool: stool(b); break;
    case F::ArmChair: armChair(b); break;
    case F::TeaTable: teaTable(b, f.variant); break;
    case F::Bookshelf: bookshelf(b); break;
    case F::Globe: globe(b); break;
    case F::Rug: rug(b, f.variant); break;
    case F::Plant: plant(b, f.variant); break;
    case F::Cat: cat(b, f.variant); break;
    case F::Stove: stove(b); break;
    case F::Counter: counter(b, f.variant); break;
    case F::Dresser: dresser(b); break;
    case F::MessTable: messTable(b); break;
    case F::Bench: bench(b); break;
    case F::Barrel: barrel(b, 0); break;
    case F::Apples: barrel(b, 1 + f.variant); break;
    case F::Crate: crate(b, f.variant); break;
    case F::Sacks: sacks(b); break;
    case F::Toilet: toilet(b); break;
    case F::WashStand: washStand(b, f.variant); break;
    case F::Bathtub: bathtub(b); break;
    case F::TowelRack: towelRack(b); break;
    case F::Treasure: treasure(b); break;
    }
    b.place(first, f.at, f.yaw);
}

// --- The ship itself

vec3 wallColor(const Painter& b, float y, float z) { // panelling: a dado below, plaster or boards above
    const Paint& c = b.c;
    if (!c.tiles) { // wooden
        const vec3 weathered{0.40f, 0.248f, 0.146f}, limewash{0.50f, 0.42f, 0.31f};
        if (y > kUpper) return c.honey;
        if (y > kMain) {
            if (z < kCabin) return y < kMain + 0.85f ? c.walnut * 1.35f : weathered * 1.05f;
            if (z > kFore) return y < kMain + 0.95f ? c.honey : limewash;
            return c.honey * 0.9f;
        }
        if (y < kBerth) return c.honey * 0.85f;
        if (z < kPantry) return c.honey;
        if (z < kCrew) return y < kBerth + 0.9f ? c.honey * 0.95f : limewash;
        return y < kBerth + 0.85f ? c.walnut * 1.5f : weathered;
    }
    if (y > kUpper) return c.cream;                                      // bulwarks of the raised decks
    if (y > kMain) {
        if (z < kCabin) return y < kMain + 0.85f ? c.teal * 1.8f : c.cream * 1.15f;
        if (z > kFore) return y < kMain + 0.95f ? c.pink * 1.05f : c.white * 1.1f;
        return c.sea * 1.1f;
    }
    if (y < kBerth) return c.honey * vec3(1.15f, 1.2f, 1.45f);
    if (z < kPantry) return c.honey * 1.2f;
    if (z < kCrew) return y < kBerth + 0.9f ? c.sea * 1.2f : c.cream * 1.2f;
    return y < kBerth + 0.85f ? c.honey * 1.2f : c.sky * 1.15f;
}

// The hull's skin at (z, y): position and outward normal.
// The outside, by height
vec3 hullColor(const Painter& b, float y) {
    const Paint& c = b.c;
    if (c.tiles) return y < 0.45f ? c.cream : y < 2.2f ? c.teal : y < 2.45f ? c.gold : y < 4.72f ? c.cream : y < 4.95f ? c.gold : c.coral;
    if (y < 0.45f) return c.walnut * 0.8f;
    if (y < 2.2f) return c.honey * 0.72f;
    if (y < 2.45f || (y > 4.72f && y < 4.95f)) return c.walnut * 0.75f; // wales
    return y < 4.72f ? c.honey * 1.02f : c.honey * vec3(0.66f, 0.63f, 0.66f);
}

std::pair<vec3, vec3> onSkin(const HullShape& hull, float z, float y, float side, float inset) {
    const float e = 0.1f, w = hull.halfWidth(z, y), dz = (hull.halfWidth(z + e, y) - hull.halfWidth(z - e, y)) / (2 * e), dy = (hull.halfWidth(z, y + e) - hull.halfWidth(z, y - e)) / (2 * e);
    const vec3 n = glm::normalize(vec3(side, -dy, -dz));
    return {vec3(side * w, y, z) - n * inset, n};
}

void porthole(Painter& b, const HullShape& hull, float z, float y, float r) {
    for (const float side : {1.0f, -1.0f}) {
        const auto [out, n] = onSkin(hull, z, y, side, -0.03f);
        disc(b, out, n, 0.0f, r, {1.0f, 0.70f, 0.36f}, MeshMaterial::Lamp);
        ring(b, out + n * 0.01f, n, r * 1.08f, 0.045f, b.c.gold, 22);
        const auto [in, m] = onSkin(hull, z, y, side, 0.18f);
        disc(b, in, -m, 0.0f, r, b.c.sky * 1.4f);
        disc(b, in - m * 0.004f, -m, 0.0f, r * 0.45f, b.c.sky * 1.7f);
        ring(b, in, m, r * 1.08f, 0.04f, b.c.gold, 22);
        const vec3 across = glm::normalize(glm::cross(m, vec3(0, 1, 0)));
        for (const vec3 bar : {glm::cross(across, m), across}) rod(b, in - bar * r - m * 0.01f, in + bar * r - m * 0.01f, 0.012f, 0.012f, b.c.gold, 5);
    }
}

void walls(Painter& b, const HullShape& hull) {
    constexpr float kBoard = 0.2f;
    for (const Bulkhead& w : bulkheads()) {
        const HullSection s = hull.at(w.z);
        const float widest = hull.halfWidth(w.z, w.top - 0.02f) - 0.06f;
        // Where the hull's lining cuts a board off, at distance x from the centre line
        auto skin = [&](float x) { return s.keel + (s.rim - s.keel) * std::pow(std::min(std::max(std::abs(x) + (w.bottom < kBerth ? -0.02f : 0.11f), 0.0f) / s.halfBeam, 1.0f), 1.0f / hull.fullness); };
        for (float x = -std::ceil(widest / kBoard) * kBoard; x < widest; x += kBoard) {
            const float left = std::max(x, -widest), right = std::min(x + kBoard, widest), mid = 0.5f * (left + right);
            float bottom = w.bottom - 0.02f;
            for (const float d : w.doors) if (std::abs(mid - d) < kDoor) bottom = w.bottom + kDoorHeight;
            const float shade = static_cast<int>(std::floor(x / kBoard + 0.5f)) % 2 ? 0.93f : 1.0f;
            for (const float face : {1.0f, -1.0f}) {
                const bool outside = w.bottom == kMain && ((w.z == kCabin && face > 0) || (w.z == kFore && face < 0));
                float from = bottom;
                for (const float to : {w.bottom + 0.12f, w.bottom + 0.88f, w.bottom + 0.94f, w.top - 0.02f}) {
                    if (to <= from) continue;
                    const float y = 0.5f * (from + to), l = std::clamp(skin(left), from, to), r = std::clamp(skin(right), from, to);
                    vec3 c = outside ? (y < w.bottom + 0.9f ? b.c.panel : b.c.boards) : wallColor(b, y, w.z + face * 0.5f);
                    float z = w.z + face * 0.07f;
                    if (to == w.bottom + 0.12f || to == w.bottom + 0.94f) c = outside ? b.c.trim : b.c.honey * 1.25f, z += face * 0.03f;
                    if (face > 0) b.flatQuad({left, l, z}, {right, r, z}, {right, to, z}, {left, to, z}, c * shade, kStd);
                    else b.flatQuad({left, l, z}, {left, to, z}, {right, to, z}, {right, r, z}, c * shade, kStd);
                    from = to;
                }
            }
        }
        for (const float d : w.doors) { // frame with a round-ended lintel and a heart
            for (const float side : {1.0f, -1.0f}) b.box({d + side * (kDoor + 0.01f), w.bottom + 0.5f * kDoorHeight, w.z}, {0.05f, 0.5f * kDoorHeight, 0.12f}, b.c.honey * 1.2f, kStd);
            b.box({d, w.bottom + kDoorHeight + 0.03f, w.z}, {kDoor + 0.12f, 0.055f, 0.13f}, b.c.honey * 1.2f, kStd);
            for (const float face : {1.0f, -1.0f}) heart(b, {d, w.bottom + kDoorHeight + 0.17f, w.z + face * 0.09f}, 0.10f, b.c.coral, {face, 0, 0});
        }
    }
    // Head | washroom
    b.box({0, 0.5f * (kMain + kUpper) - 0.08f, 0.5f * (kFore + kForeEnd)}, {0.05f, 0.5f * (kUpper - kMain) - 0.08f, 0.5f * (kForeEnd - kFore)}, wallColor(b, kMain + 1.5f, kFore + 1.0f), kStd);
    b.box({0, kMain + 0.45f, 0.5f * (kFore + kForeEnd)}, {0.06f, 0.45f, 0.5f * (kForeEnd - kFore)}, wallColor(b, kMain + 0.5f, kFore + 1.0f), kStd);
}

void stern(Painter& b, const HullShape& hull) {
    const HullSection s = hull.at(hull.zMin());
    constexpr float kLow = 3.15f, kHigh = 4.45f, kWide = 2.45f; // the cabin's windows are open to the sea
    const float z = s.z;
    auto strip = [&](float y0, float y1, float from0, float from1, float zz, bool inside, vec3 c) { // both halves, from |x| = from to the skin
        for (const float side : {1.0f, -1.0f}) {
            const float inset = inside ? 0.12f : 0.0f;
            const vec3 p{side * from0, y0, zz}, q{side * from1, y1, zz}, r{side * (hull.halfWidth(z, y1) - inset), y1, zz}, t{side * (hull.halfWidth(z, y0) - inset), y0, zz};
            if ((side > 0) != inside) b.flatQuad(p, q, r, t, c, kStd); else b.flatQuad(p, t, r, q, c, kStd);
        }
    };
    const std::array<float, 12> rows{s.keel, -0.4f, 0.15f, 0.45f, 1.0f, 1.6f, 2.2f, kLow - 0.7f, kLow, kHigh, 5.1f, s.rim};
    for (size_t i = 0; i + 1 < rows.size(); ++i) {
        const float y0 = std::max(rows[i], s.keel + 0.001f), y1 = rows[i + 1], y = 0.5f * (y0 + y1);
        const float open = y > kLow && y < kHigh ? kWide : 0.0f;
        strip(y0, y1, open, open, z, false, y < 0.15f ? b.c.bottom : hullColor(b, y));
        if (y > kMain - 0.1f) strip(std::max(y0, kMain - 0.1f), y1, open, open, z + 0.13f, true, wallColor(b, y, z + 0.5f));
    }
    for (const float y : {kLow, kHigh}) b.box({0, y, z + 0.02f}, {kWide + 0.12f, 0.07f, 0.20f}, b.c.trim, kStd);
    for (int i = -3; i <= 3; ++i) b.box({static_cast<float>(i) * kWide / 3.0f, 0.5f * (kLow + kHigh), z + 0.05f}, {i % 3 ? 0.035f : 0.06f, 0.5f * (kHigh - kLow), 0.08f}, b.c.trim, kStd);
    b.box({0, 0.5f * (kLow + kHigh) + 0.12f, z + 0.05f}, {kWide, 0.028f, 0.05f}, b.c.trim, kStd);
    if (!b.c.tiles) // seams between the planks
        for (float y = 0.45f; y < 5.9f; y += 0.35f)
            if (y < kLow - 0.1f || y > kHigh + 0.1f) b.box({0, y, z}, {hull.halfWidth(z, y) - 0.02f, 0.010f, 0.008f}, kDark * 0.35f, kStd);
    // Curtains inside, flower boxes outside
    for (const float side : {1.0f, -1.0f})
        b.tube({{side * 2.45f, kHigh + 0.02f, z + 0.33f}, {side * 2.42f, 4.0f, z + 0.33f}, {side * 2.60f, 3.45f, z + 0.33f}, {side * 2.52f, 2.95f, z + 0.33f}}, {0.24f, 0.19f, 0.09f, 0.17f}, 12, [&](int, int k) { return k % 2 ? b.c.coral : b.c.coral * 0.8f; }, kStd);
    rod(b, {-2.8f, kHigh + 0.10f, z + 0.33f}, {2.8f, kHigh + 0.10f, z + 0.33f}, 0.025f, 0.025f, b.c.gold);
    for (const float x : {-1.65f, 0.0f, 1.65f}) {
        b.box({x, kLow - 0.17f, z - 0.17f}, {0.68f, 0.11f, 0.13f}, b.c.honey * 1.2f, kStd);
        for (const float d : {-0.42f, 0.0f, 0.42f}) blossoms(b, {x + d, kLow + 0.02f, z - 0.17f}, 0.13f, 6, 0.055f);
    }
    // A big heart in a gold ring above, scrolls at its sides
    if (!b.c.hearts) star(b, {0, 5.45f, z - 0.05f}, 0.40f, b.c.gold, {-1, 0, 0});
    heart(b, {0, 5.42f, z - 0.04f}, 0.42f, b.c.cream, {-1, 0, 0});
    for (const float side : {1.0f, -1.0f}) {
        star(b, {side * 1.15f, 5.45f, z - 0.05f}, 0.24f, b.c.gold, {-1, 0, 0});
        star(b, {side * 1.95f, 5.40f, z - 0.05f}, 0.17f, b.c.gold, {-1, 0, 0});
    }
    // Crowned top rail
    std::vector<vec3> crest;
    for (int i = 0; i <= 24; ++i) { const float u = static_cast<float>(i) / 12.0f - 1.0f; crest.emplace_back(u * (s.halfBeam + 0.08f), s.rim + 0.10f + 0.42f * std::pow(std::cos(u * 0.5f * kPi), 2.0f), z + 0.04f); }
    b.tube(crest, std::vector<float>(crest.size(), 0.10f), 8, [&](int, int) { return b.c.trim; }, kStd);
    for (int i = 0; i < 24; ++i) {
        const vec3 p = crest[static_cast<size_t>(i)], q = crest[static_cast<size_t>(i) + 1];
        for (const float d : {-0.04f, 0.06f}) b.flatQuad({p.x, s.rim - 0.02f, z + d}, {p.x, p.y, z + d}, {q.x, q.y, z + d}, {q.x, s.rim - 0.02f, z + d}, hullColor(b, 5.5f), kStd);
    }
}

void whale(Painter& b, vec3 at) { // figurehead, leaping forwards
    const uint32_t first = b.vertexCount();
    const vec3 blue = b.c.whale;
    b.sphere({0, 0, 0}, {0.52f, 0.50f, 0.80f}, 4, [&](vec3 d) { return d.y < -0.18f + 0.25f * d.z * d.z ? b.c.belly : blue; }, kStd, [&](vec3 d) { return d.z < 0 ? 1.0f - 0.25f * d.z * d.z * (1.0f - d.y) * 0.5f : 1.0f; });
    b.tube({{0, 0.0f, -0.50f}, {0, 0.01f, -0.62f}, {0, 0.02f, -0.74f}}, {0.30f, 0.17f, 0.09f}, 12, [&](int, int) { return blue; }, kStd);
    for (const float s : {1.0f, -1.0f}) {
        b.sphere({s * 0.54f, -0.16f, 0.12f}, {0.26f, 0.05f, 0.15f}, 2, [&](vec3) { return blue * 0.85f; }, kStd);
        ball(b, {s * 0.43f, 0.08f, 0.47f}, {0.045f, 0.075f, 0.055f}, kDark * 0.2f);
        ball(b, {s * 0.462f, 0.11f, 0.50f}, vec3(0.020f), b.c.white * 1.1f, 1);
        ball(b, {s * 0.40f, -0.06f, 0.52f}, {0.05f, 0.035f, 0.04f}, b.c.pink, 1);
    }
    std::vector<vec3> smile;
    for (int i = 0; i <= 10; ++i) { const float a = (static_cast<float>(i) / 10.0f - 0.5f) * 1.5f; smile.emplace_back(0.49f * std::sin(a), -0.13f + 0.10f * a * a, 0.765f * std::cos(a) + 0.02f); }
    b.tube(smile, std::vector<float>(smile.size(), 0.014f), 6, [&](int, int) { return kDark * 0.5f; }, kStd);
    star(b, {0, 0.78f, 0.10f}, 0.20f, b.c.gold * 1.2f);
    rod(b, {0, 0.45f, 0.08f}, {0, 0.62f, 0.10f}, 0.03f, 0.02f, b.c.gold);
    b.place(first, at, 0.0f, 1.45f);
}

void mast(Painter& b, float z, float foot, float top, float r, float shroudTop, const std::vector<float>& shrouds, const HullShape& hull) {
    const std::array<vec3, 2> wood{b.c.honey * 1.05f, b.c.honey * 0.95f};
    b.tube({{0, foot, z}, {0, foot + 0.4f * (top - foot), z}, {0, top - 0.3f, z}, {0, top, z}}, {r, r * 0.92f, r * 0.45f, r * 0.42f}, 12, [&](int, int k) { return wood[static_cast<size_t>(k % 2)]; }, kStd);
    ball(b, {0, top + 0.05f, z}, vec3(r * 0.7f), b.c.gold);
    for (float y = foot + 2.8f; y < top - 1.0f; y += 2.9f) lathe(b, {0, y, z}, {{r * 0.9f, 0.0f}, {r * 1.08f, 0.02f}, {r * 1.08f, 0.16f}, {r * 0.8f, 0.18f}}, b.c.band, 12);
    for (const float side : {1.0f, -1.0f}) { // shrouds with ratlines
        std::vector<vec3> feet;
        for (const float d : shrouds) { const HullSection s = hull.at(z + d); feet.emplace_back(side * (s.halfBeam + 0.06f), s.rim - 0.15f, z + d); }
        const vec3 head{side * 0.12f, shroudTop, z};
        for (const vec3& f : feet) { rod(b, f, head, 0.022f, 0.018f, kRope * 0.55f, 5); ball(b, f + (head - f) * 0.04f, vec3(0.085f), b.c.walnut, 1); }
        for (int i = 2; i < 17; ++i) {
            const float t = static_cast<float>(i) / 20.0f;
            for (size_t k = 0; k + 1 < feet.size(); ++k) rod(b, glm::mix(feet[k], head, t), glm::mix(feet[k + 1], head, t), 0.012f, 0.012f, kRope * 0.7f, 4);
        }
    }
}

void railing(Painter& b, const Rail& r) {
    const vec3 along = r.to - r.from, dir = glm::normalize(along);
    const float length = glm::length(along), n = std::max(std::round(length / 0.28f), 1.0f);
    const vec3 sideways = std::abs(dir.x) > 0.5f ? vec3(1, 0, 0) : vec3(0, 0, 1);
    b.box(0.5f * (r.from + r.to) + vec3(0, kRailHeight, 0), sideways * (0.5f * length + 0.05f) + (vec3(1, 1, 1) - sideways) * vec3(0.055f, 0.04f, 0.055f), b.c.rail, kStd);
    for (float i = 0; i <= n; i += 1.0f) {
        const vec3 p = r.from + along * (i / n);
        if (i == 0.0f || i == n) { b.box(p + vec3(0, 0.5f * kRailHeight + 0.03f, 0), {0.055f, 0.5f * kRailHeight + 0.05f, 0.055f}, b.c.honey, kStd); ball(b, p + vec3(0, kRailHeight + 0.13f, 0), vec3(0.075f), b.c.gold, 1); }
        else lathe(b, p, {{0.022f, 0.0f}, {0.045f, 0.2f}, {0.022f, 0.45f}, {0.03f, kRailHeight}}, b.c.baluster, 7);
    }
}

} // namespace

void meshGalleonHull(MeshBuilder& builder, ShipStyle look) {
    Painter b(builder, look);
    const BoatType type = galleon(look);
    const HullShape& hull = type.hull;
    ShellStyle style;
    style.rings = 60;
    style.levels = {0.45f, 1.0f, 1.6f, 2.2f, 2.45f, 2.95f, 3.2f, 4.0f, 4.72f, 4.95f, 5.5f, 9.0f};
    style.bottom = b.c.bottom;
    style.rail = b.c.trim;
    style.transom = false;
    style.side = [&](int, float y, float) { return hullColor(b, y); };
    style.lining = [&](float y, float z) { return wallColor(b, y, z); };
    style.seams = !b.c.tiles;
    if (!b.c.tiles) style.levels = {0.45f, 0.8f, 1.15f, 1.5f, 1.85f, 2.2f, 2.45f, 2.75f, 3.1f, 3.5f, 3.9f, 4.3f, 4.72f, 4.95f, 5.3f, 5.65f, 9.0f};
    style.deck = [&](const DeckLevel& d, float x, float z, vec3 plank) {
        if (!b.c.tiles) return plank * (d.y == kMain && z < kFore && z > kCabin ? vec3(0.98f, 0.86f, 0.74f) : d.y == kUpper ? vec3(0.98f, 0.86f, 0.74f) : vec3(0.72f, 0.62f, 0.53f));
        if (d.y == kMain && z > kFore) return (static_cast<int>(std::floor(x / 0.26f)) + static_cast<int>(std::floor(z / 0.5f))) % 2 ? b.c.white * 1.05f : b.c.sky * 1.05f; // tiles
        if (d.y == kBerth && z > kPantry && z < kCrew) return (static_cast<int>(std::floor(x / 0.26f)) + static_cast<int>(std::floor(z / 0.5f))) % 2 ? b.c.cream * 1.05f : b.c.coral * 1.1f;
        return plank * vec3(1.18f, 1.05f, 0.92f);
    };
    style.ceiling = [&](const DeckLevel& d, float z) { return !b.c.tiles ? b.c.honey * 0.9f : d.y == kUpper || (z > kPantry && d.y == kMain) ? b.c.cream * 1.1f : b.c.honey; };
    const uint32_t shell = b.indexCount();
    hullShell(b, hull, decks(), gates(), style);
    if (!b.c.tiles) b.grainWood(shell, {1.0f, 1.0f, 3.0f}); // planks run fore and aft
    const uint32_t rest = b.indexCount();
    walls(b, hull);
    stern(b, hull);
    whale(b, {0, 5.05f, 17.85f});
    for (const float side : {1.0f, -1.0f}) { // scrolls lead from the bows to the whale
        std::vector<vec3> scroll;
        for (int i = 0; i <= 14; ++i) {
            const float t = static_cast<float>(i) / 14.0f, z = 13.2f + 3.5f * t, y = 4.1f + 0.75f * t * t;
            scroll.emplace_back(side * (std::max(hull.halfWidth(z, y), 0.0f) + 0.03f + 0.25f * t * t), y, z);
        }
        b.tube(scroll, std::vector<float>(scroll.size(), 0.085f), 8, [&](int, int) { return b.c.trim; }, kStd);
        ball(b, scroll.front(), vec3(0.17f), b.c.gold);
    }

    for (const Stairs& s : kStairs)
        for (int i = 1; i < s.risers; ++i) {
            const vec3 p = s.step(i);
            b.box({p.x, 0.5f * (p.y + s.bottom) - 0.02f, p.z}, {s.halfWidth - 0.04f, 0.5f * (p.y - s.bottom) - 0.02f, 0.5f * s.run}, i % 2 ? b.c.panel : b.c.panel * 1.15f, kStd);
            b.box({p.x, p.y - 0.022f, p.z + 0.02f * s.direction}, {s.halfWidth, 0.022f, 0.5f * s.run + 0.02f}, b.c.honey * 1.3f, kStd);
        }
    for (const Rail& r : kRails) railing(b, r);

    for (const float z : {-9.9f, -8.0f, -3.6f, -1.7f, 2.0f, 4.3f, 6.6f}) porthole(b, hull, z, 1.42f, 0.25f);
    for (const float z : {-12.2f, -10.7f, -7.9f, -6.2f}) porthole(b, hull, z, 3.85f, 0.32f);
    for (const float z : {10.2f, 11.9f}) porthole(b, hull, z, 3.85f, 0.27f);
    // Hearts and rosettes along the raised sides, ladder rungs under the gates
    for (const float side : {1.0f, -1.0f}) {
        for (const float z : {-12.8f, -11.2f, -9.6f, -8.0f, -6.4f, 10.4f, 12.0f}) {
            const auto [p, n] = onSkin(hull, z, 5.4f, side, -0.02f);
            heart(b, p, 0.17f, b.c.cream, glm::normalize(glm::cross(vec3(0, 1, 0), n)));
        }
        for (float y = -1.4f; y < kMain; y += 0.38f) {
            const auto [p, n] = onSkin(hull, -1.25f, y, side, -0.10f);
            b.box(p, {0.10f, 0.035f, 0.34f}, b.c.honey * 1.2f, kStd);
        }
        for (const float z : {-1.85f, -0.65f}) { const HullSection s = hull.at(z); lathe(b, {side * (s.halfBeam - 0.05f), kMain - 0.05f, z}, {{0.09f, 0.0f}, {0.09f, s.rim - kMain + 0.12f}}, b.c.honey, 9); ball(b, {side * (s.halfBeam - 0.05f), s.rim + 0.17f, z}, vec3(0.12f), b.c.gold, 1); }
    }

    mast(b, kMainMast, kHold, 20.6f, 0.26f, 14.0f, {-0.35f, 0.45f, 1.25f}, hull);
    mast(b, kForeMast, kMain, 19.0f, 0.23f, 13.6f, {-1.3f, -0.6f, 0.1f}, hull);
    mast(b, kMizzen, kMain, 16.6f, 0.20f, 12.9f, {-1.6f, -0.8f, 0.0f}, hull);
    // Crow's nest
    lathe(b, {0, 19.0f, kMainMast}, {{0.25f, 0.0f}, {0.55f, 0.12f}, {0.62f, 0.75f}, {0.68f, 0.76f}, {0.68f, 0.84f}, {0.55f, 0.85f}}, b.c.rail, 16);
    // Bowsprit and stays
    const vec3 sprit{0, 8.5f, 20.2f};
    rod(b, {0, 5.7f, 13.6f}, sprit, 0.20f, 0.09f, b.c.honey, 10);
    ball(b, sprit, vec3(0.13f), b.c.gold);
    const vec3 rope = kRope * 0.55f;
    for (const auto& [p, q] : std::initializer_list<std::pair<vec3, vec3>>{{sprit, {0, 18.6f, kForeMast}}, {{0, 7.6f, 18.0f}, {0, 13.2f, kForeMast}}, {{0, 18.2f, kForeMast}, {0, 20.2f, kMainMast}}, {{0, 18.0f, kMainMast}, {0, 16.2f, kMizzen}}, {{0, 16.2f, kMizzen}, {0, 6.5f, -13.9f}}})
        rod(b, p, q, 0.018f, 0.018f, rope, 5);
    // Flags for a party, clear of everybody's head
    for (const float side : {1.0f, -1.0f}) {
        bunting(b, {side * 0.25f, 7.1f, kMainMast + 0.2f}, {side * 3.4f, 6.1f, 9.3f}, 0.65f, 16, 0.34f);
        bunting(b, {side * 0.25f, 7.1f, kMainMast - 0.2f}, {side * 4.0f, 6.0f, -5.2f}, 0.45f, 11, 0.32f);
        const HullSection s = hull.at(8.7f);
        rod(b, {side * 3.4f, 5.7f, 9.3f}, {side * 3.4f, 6.15f, 9.3f}, 0.04f, 0.04f, b.c.honey);
        rod(b, {side * (s.halfBeam - 0.1f), s.rim, 8.7f}, {side * (s.halfBeam - 0.1f), s.rim + 0.05f, 8.7f}, 0.05f, 0.05f, b.c.gold);
    }
    // Wheel stand with its compass
    b.box({0, kUpper + 0.45f, kWheelZ + 0.02f}, {0.14f, 0.45f, 0.11f}, b.c.honey, kStd);
    b.box({0, kUpper + 0.05f, kWheelZ}, {0.34f, 0.05f, 0.24f}, b.c.honey * 0.8f, kStd);
    rod(b, {0, kUpper + 1.05f, kWheelZ - 0.05f}, {0, kUpper + 1.05f, kWheelZ + 0.20f}, 0.07f, 0.07f, b.c.gold, 10);
    heart(b, {0, kUpper + 0.55f, kWheelZ - 0.095f}, 0.09f, b.c.coral, {-1, 0, 0});
    b.box(type.hawse + vec3(0.45f, 0.95f, -0.1f), {0.65f, 0.09f, 0.10f}, b.c.walnut, kStd); // cathead
    for (const vec3& l : type.lanterns) {
        shipLantern(b, l, l.z < -13.0f ? 1.9f : 1.2f, b.c.gold);
        if (l.z < -13.0f) rod(b, {l.x, 6.0f, l.z + 0.1f}, l - vec3(0, 0.34f, 0), 0.055f, 0.045f, b.c.gold);
        else if (l.z > 8.0f || l.z < -4.0f) rod(b, l + vec3(0, 0.36f, 0), l + vec3(0, 0.36f, l.z > 0 ? 0.32f : -0.32f), 0.02f, 0.02f, b.c.gold);
    }
    if (!b.c.tiles) b.grainWood(rest);
}

void meshGalleonInterior(MeshBuilder& builder, ShipStyle look) {
    Painter b(builder, look);
    const BoatType type = galleon(look);
    const uint32_t first = b.indexCount();
    for (const Furnishing& f : furnishings()) furnish(b, f);
    for (const CabinLight& l : type.cabinLights) {
        if (l.radius <= 4.0f) continue; // the stove
        const float y = l.position.y;
        cabinLantern(b, l.position, (y > kMain ? kUpper : y > kBerth ? kMain : kBerth) - kSlab);
    }
    // Pictures and garlands
    painting(b, {-1.9f, 3.85f, kCabin - 0.10f}, 0.42f, 0.30f, kPi, 0);
    painting(b, {1.9f, 3.85f, kCabin - 0.10f}, 0.42f, 0.30f, kPi, 1);
    painting(b, {-0.55f, 1.50f, kBerthFore - 0.10f}, 0.40f, 0.28f, kPi, 1);
    painting(b, {0.95f, 1.45f, kBerthFore - 0.10f}, 0.28f, 0.28f, kPi, 0);
    painting(b, {-1.75f, 1.50f, kCrew + 0.10f}, 0.36f, 0.28f, 0.0f, 0);
    painting(b, {1.05f, 1.55f, kPantry + 0.10f}, 0.34f, 0.26f, 0.0f, 0);
    bunting(b, {-3.0f, 2.28f, 1.0f}, {-2.5f, 2.28f, 9.2f}, 0.12f, 18, 0.20f);
    bunting(b, {3.0f, 2.28f, 1.0f}, {2.5f, 2.28f, 9.2f}, 0.12f, 18, 0.20f);
    bunting(b, {-3.4f, 4.66f, -5.25f}, {3.4f, 4.66f, -5.25f}, 0.14f, 16, 0.18f);
    // Pans, garlic and herbs over the counters
    rod(b, {2.55f, 2.14f, -4.6f}, {2.55f, 2.14f, -0.7f}, 0.018f, 0.018f, b.c.gold);
    for (int i = 0; i < 6; ++i) {
        const float z = -4.3f + 0.65f * static_cast<float>(i);
        rod(b, {2.55f, 2.14f, z}, {2.55f, 1.98f, z}, 0.008f, 0.008f, kIron, 4);
        if (i % 2 == 0) { rod(b, {2.55f, 1.99f, z}, {2.55f, 1.82f, z}, 0.014f, 0.016f, kIron * 2.0f); disc(b, {2.55f, 1.70f, z}, {1, 0, 0}, 0.0f, 0.14f, vec3(0.56f, 0.22f, 0.08f)); ring(b, {2.55f, 1.70f, z}, {1, 0, 0}, 0.14f, 0.022f, vec3(0.62f, 0.26f, 0.10f)); }
        else for (int k = 0; k < 5; ++k) ball(b, vec3(2.55f, 1.95f - 0.055f * static_cast<float>(k), z) + aroundY(2.2f * static_cast<float>(k), 0.03f), vec3(0.042f), i == 3 ? kLeaf * 1.6f : b.c.white, 1);
    }
    // Shelves with jars in the pantry
    for (const float y : {1.05f, 1.55f}) {
        b.box({0, y, kBerthAft + 0.24f}, {1.9f, 0.025f, 0.16f}, b.c.honey * 1.2f, kStd);
        const std::array<vec3, 5> jam{b.c.coral, b.c.sun, b.c.lilac, kLeaf * 1.5f, b.c.pink};
        for (int i = 0; i < 13; ++i) {
            const vec3 p{-1.75f + 0.29f * static_cast<float>(i), y + 0.025f, kBerthAft + 0.25f};
            lathe(b, p, {{0.065f, 0.0f}, {0.08f, 0.02f}, {0.08f, 0.17f}, {0.055f, 0.20f}}, jam[static_cast<size_t>(i * 3 + (y > 1.2f)) % 5], 10);
            lathe(b, p + vec3(0, 0.20f, 0), {{0.075f, 0.0f}, {0.07f, 0.03f}}, b.c.cream, 10);
        }
    }
    for (int i = 0; i < 5; ++i) { // hams and cheeses hanging
        const vec3 p{-1.9f + 0.32f * static_cast<float>(i), 2.0f, -10.3f};
        rod(b, p, p + vec3(0, 0.3f, 0), 0.008f, 0.008f, kRope, 4);
        if (i % 2) ball(b, p - vec3(0, 0.10f, 0), {0.10f, 0.12f, 0.10f}, b.c.sun); else ball(b, p - vec3(0, 0.15f, 0), {0.09f, 0.17f, 0.075f}, vec3(0.50f, 0.14f, 0.10f));
    }
    if (!b.c.tiles) b.grainWood(first);
}

void meshGalleonSail(MeshBuilder& builder, ShipStyle look, bool course) {
    Painter b(builder, look);
    const bool emblem = course && b.c.hearts;
    constexpr int kX = 20, kY = 14;
    constexpr float kHalf = 3.5f, kDrop = 5.0f;
    auto at = [&](float u, float v) { // u: -1 .. 1 across, v: 0 .. 1 down
        const float drop = kDrop * (1.0f - 0.10f * (1.0f - u * u) * v);
        return vec3(u * (kHalf - 0.15f + 0.25f * v), -0.1f - v * drop, 0.14f + 1.35f * (1.0f - u * u * 0.8f) * std::sin(std::min(v * 1.15f, 1.0f) * kPi * 0.62f));
    };
    auto normal = [&](float u, float v) { return glm::cross(at(u, v + 0.02f) - at(u, v - 0.02f), at(u + 0.02f, v) - at(u - 0.02f, v)); };
    const vec3 stripe = emblem ? b.c.coral * 1.05f : b.c.sea;
    for (int i = 0; i < kX; ++i) {
        const int band = i / 2;
        const vec3 cloth = !b.c.tiles ? vec3(0.56f, 0.48f, 0.35f) * (band % 2 ? 1.0f : 0.90f) : emblem ? (band == 0 || band == 9 || band == 2 || band == 7 ? stripe : b.c.white) : (band % 2 ? stripe : b.c.white);
        std::vector<uint32_t> id;
        for (int j = 0; j <= kY; ++j)
            for (int x = i; x <= i + 1; ++x) {
                const float u = static_cast<float>(x) / kX * 2.0f - 1.0f, v = static_cast<float>(j) / kY;
                id.push_back(b.vertex(at(u, v), normal(u, v), cloth * (x % 2 ? 1.0f : 0.94f), MeshMaterial::Sail, v));
            }
        for (size_t j = 0; j < kY; ++j) b.quad(id[2 * j], id[2 * j + 2], id[2 * j + 3], id[2 * j + 1]);
        // Scalloped foot
        const float u0 = static_cast<float>(i) / kX * 2.0f - 1.0f, u1 = u0 + 2.0f / kX;
        for (int k = 0; k < 6; ++k) {
            const float a0 = static_cast<float>(k) / 6.0f, a1 = static_cast<float>(k + 1) / 6.0f;
            auto edge = [&](float a, bool low) { const vec3 p = at(glm::mix(u0, u1, a), 1.0f); return low ? p - vec3(0, 0.17f * std::sin(a * kPi), 0) : p; };
            const uint32_t first = b.vertexCount();
            b.flatQuad(edge(a0, false), edge(a0, true), edge(a1, true), edge(a1, false), b.c.tiles ? b.c.gold : vec3(0.40f, 0.33f, 0.23f), MeshMaterial::Sail);
            b.setSway(first, [&](vec3) { return 1.0f; });
        }
    }
    if (emblem) // a heart sewn on, seen from both sides
        for (const float lift : {0.045f, -0.045f})
            for (int r = 0; r < 8; ++r)
                for (int i = 0; i < 40; ++i) {
                    auto point = [&](int ring, int step) {
                        const glm::vec2 h = heartCurve(2.0f * kPi * static_cast<float>(step) / 40.0f) * (static_cast<float>(ring) / 8.0f);
                        const float u = h.x * 0.36f, v = 0.50f - h.y * 0.25f;
                        return b.vertex(at(u, v) + vec3(0, 0, lift), normal(u, v), b.c.coral * 1.05f, MeshMaterial::Sail, v);
                    };
                    const uint32_t p = point(r, i), q = point(r + 1, i), s = point(r + 1, i + 1), t = point(r, i + 1);
                    b.quad(p, q, s, t);
                }
    if (!b.c.tiles) // patches and a row of reefing points: she has seen some weather
        for (const float lift : {0.04f, -0.04f}) {
            auto patch = [&](float u, float v, float w, float h, vec3 color) {
                std::array<uint32_t, 4> id{};
                const std::array<glm::vec2, 4> corner{{{u, v}, {u, v + h}, {u + w, v + h}, {u + w, v}}};
                for (size_t k = 0; k < 4; ++k) id[k] = b.vertex(at(corner[k].x, corner[k].y) + vec3(0, 0, lift), normal(corner[k].x, corner[k].y), color, MeshMaterial::Sail, corner[k].y);
                b.quad(id[0], id[1], id[2], id[3]);
            };
            patch(course ? -0.62f : 0.30f, 0.55f, 0.13f, 0.10f, {0.42f, 0.34f, 0.23f});
            patch(course ? 0.38f : -0.45f, 0.28f, 0.10f, 0.12f, {0.46f, 0.40f, 0.31f});
            for (int i = 0; i < 18; ++i) patch(-0.90f + 0.104f * static_cast<float>(i), 0.24f, 0.012f, 0.05f, kRope * 0.6f);
        }
    for (const float side : {1.0f, -1.0f}) { // sheets
        const vec3 corner = at(side, 1.0f), to = course ? vec3(side * 2.9f, -6.9f, -0.6f) : vec3(side * 3.6f, -5.45f, 0.1f);
        b.flatQuad(corner + vec3(-0.025f, 0, 0), corner + vec3(0.025f, 0, 0), to + vec3(0.025f, 0, 0), to - vec3(0.025f, 0, 0), kRope * 0.7f, MeshMaterial::Sail);
    }
}

} // namespace ocean
