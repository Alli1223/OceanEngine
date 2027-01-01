#include "engine/items/ItemType.hpp"
#include "engine/world/meshes/Decor.hpp"
#include "engine/world/meshes/Meshes.hpp"
#include "engine/world/meshes/ShipParts.hpp"

// Wagons to push before one, and their wheels, all from the rows of wagonTypes(). What stands, stands on y = 0.
namespace ocean {

using namespace ship;
using namespace decor;

namespace {
const vec3 kIronwork{0.050f, 0.052f, 0.058f}, kPine{0.42f, 0.28f, 0.145f}, kWood{0.21f, 0.12f, 0.06f};
}

// To push before one (WagonType): a box, legs to rest on if it has but two wheels (meshWagonWheel) and a handle
// at the back, -Z.
void meshWagon(MeshBuilder& builder, const WagonType& w) {
    Painter b(builder, ShipStyle::Wooden);
    const float x = w.half.x, z = w.half.y, under = w.floor - 0.025f;
    const glm::vec3 grip = w.handle();
    const uint32_t index = b.indexCount();
    const int planks = static_cast<int>(std::lround(2.0f * (x + 0.04f) / 0.176f));
    const float plank = 2.0f * (x + 0.04f) / static_cast<float>(planks);
    for (int i = 0; i < planks; ++i) b.box({-x - 0.04f + plank * (static_cast<float>(i) + 0.5f), under, 0.0f}, {0.5f * plank - 0.005f, 0.022f, z + 0.02f}, jitterColor(b.rng(), kPine, 0.15f), kStd);
    for (const float k : {-0.7f, 0.7f}) b.box({0, under - 0.045f, k * z}, {x + 0.04f, 0.026f, 0.045f}, kWood * 1.3f, kStd);
    for (const float s : {-1.0f, 1.0f}) {
        b.box({s * (x - 0.08f), under - 0.055f, 0.0f}, {0.035f, 0.035f, z + 0.06f}, kWood * 1.4f, kStd);
        b.tube({{s * (x - 0.08f), under - 0.055f, -z + 0.02f}, {s * 0.5f * (x - 0.08f + 0.29f), 0.62f, -z - 0.12f}, {s * 0.29f, grip.y - 0.015f, grip.z + 0.005f}}, {0.034f, 0.030f, 0.026f}, 7, [](int, int k) { return kWood * (k % 2 ? 1.2f : 1.5f); }, kStd, true, true);
        if (!w.four) b.tube({{s * (x - 0.10f), under - 0.04f, -0.81f * z}, {s * (x - 0.08f), 0.0f, -0.87f * z}}, {0.030f, 0.024f}, 7, [](int, int k) { return kWood * (k % 2 ? 1.1f : 1.4f); }, kStd, true, true);
        for (const float k : {-0.94f, 0.94f}) b.box({s * (x + 0.055f), under + 0.19f, k * z}, {0.026f, 0.215f, 0.034f}, kWood * 1.4f, kStd, {1, -s * 0.10f, 0});
    }
    b.tube({{-0.33f, grip.y, grip.z}, {0.33f, grip.y, grip.z}}, {0.024f, 0.024f}, 8, [](int, int k) { return kWood * (k % 2 ? 1.5f : 1.8f); }, kStd, true, true);
    b.grainWood(index);
    for (int row = 0; row < 2; ++row) { // painted boards, leaning out a little
        const float y = under + 0.095f + 0.165f * static_cast<float>(row), out = x + 0.025f + 0.018f * static_cast<float>(row);
        for (const float s : {-1.0f, 1.0f}) {
            b.box({s * out, y, 0.0f}, {0.017f, 0.074f, z + 0.04f}, jitterColor(b.rng(), w.paint, 0.12f), kStd, {1, -s * 0.10f, 0});
            b.box({0.0f, y, s * (z + 0.025f)}, {out, 0.074f, 0.017f}, jitterColor(b.rng(), w.paint, 0.12f), kStd);
        }
    }
    const float rim = under + 0.35f;
    for (const float s : {-1.0f, 1.0f}) b.box({s * (x + 0.053f), rim, 0.0f}, {0.028f, 0.014f, z + 0.06f}, w.trim, kStd), b.box({0.0f, rim, s * (z + 0.028f)}, {x + 0.07f, 0.014f, 0.026f}, w.trim, kStd);
    for (int axle = 0; axle < (w.four ? 2 : 1); ++axle) {
        const glm::vec3 a = w.axle(axle == 1);
        b.tube({{-a.x - 0.06f, a.y, a.z}, {a.x + 0.06f, a.y, a.z}}, {0.026f, 0.026f}, 8, [](int, int) { return kIronwork * 1.5f; }, kStd, true, true);
        b.box({0.0f, 0.5f * (a.y + under - 0.06f), a.z}, {0.72f * x, std::max(0.5f * (under - 0.06f - a.y), 0.02f), 0.05f}, kWood * 1.3f, kStd);
    }
    if (!w.lamps.empty()) // a star on every side, for who has the gold
        for (const float s : {-1.0f, 1.0f})
            for (const float k : {-0.45f, 0.45f}) star(b, {s * (x + 0.075f), under + 0.19f, k * z}, 0.075f, w.trim * 1.1f, {0, 0, -s}, {0, 1, 0});
    for (const glm::vec3& l : w.lamps) {
        const float s = l.x > 0 ? 1.0f : -1.0f, e = l.z > 0 ? 1.0f : -1.0f;
        const float post = w.canopy ? 1.86f : 1.76f; // lamps hang a little outside of theirs
        const glm::vec3 foot{s * (x + 0.02f), rim - 0.02f, e * (z - 0.06f)}, top{foot.x, post, foot.z};
        b.tube({foot, top}, {0.026f, 0.021f}, 8, [&](int, int k) { return w.trim * (k % 2 ? 0.85f : 1.05f); }, kStd, true, true);
        b.tube({{top.x, 1.72f, top.z}, {l.x, 1.74f, l.z}}, {0.012f, 0.010f}, 6, [](int, int) { return kIronwork * 1.4f; }, kStd, true, true);
        b.box({l.x, 1.68f, l.z}, {0.006f, 0.06f, 0.006f}, kIronwork, kStd);
        b.box(l, {0.062f, 0.085f, 0.062f}, {1.0f, 0.74f, 0.38f}, MeshMaterial::Lamp);
        for (const float i : {-1.0f, 1.0f})
            for (const float j : {-1.0f, 1.0f}) b.box(l + glm::vec3(i * 0.066f, 0.0f, j * 0.066f), {0.009f, 0.095f, 0.009f}, kIronwork * 1.5f, kStd);
        b.box(l - glm::vec3(0, 0.098f, 0), {0.082f, 0.014f, 0.082f}, kIronwork * 1.5f, kStd);
        b.cone(l + glm::vec3(0, 0.09f, 0), l + glm::vec3(0, 0.17f, 0), 0.115f, 4, kIronwork * 1.5f, kStd, true);
    }
    if (!w.canopy) return;
    // Striped cloth over a ridge, a fringe along the edges, and flags
    constexpr int kStripes = 10;
    const float ex = x + 0.16f, ez = z + 0.10f, low = 1.84f, high = 2.14f;
    for (int i = 0; i < kStripes; ++i) {
        const float a = -ez + 2.0f * ez * static_cast<float>(i) / kStripes, c = a + 2.0f * ez / kStripes;
        const glm::vec3 color = i % 2 ? glm::vec3(0.80f, 0.74f, 0.60f) : w.paint * 1.15f;
        for (const float s : {-1.0f, 1.0f}) {
            const glm::vec3 p{s * ex, low, a}, q{s * ex, low, c}, u{0, high, c}, v{0, high, a};
            if (s > 0) b.flatQuad(p, v, u, q, color, kStd), b.flatQuad(p, q, u, v, color * 0.75f, kStd);
            else b.flatQuad(p, q, u, v, color, kStd), b.flatQuad(p, v, u, q, color * 0.75f, kStd);
            b.box({s * ex, low - 0.045f, 0.5f * (a + c)}, {0.006f, 0.05f, 0.5f * (c - a) - 0.012f}, color, kStd);
        }
    }
    b.tube({{0, high, -ez}, {0, high, ez}}, {0.018f, 0.018f}, 7, [&](int, int) { return w.trim; }, kStd, true, true);
    for (const float s : {-1.0f, 1.0f}) {
        b.tube({{-x - 0.02f, 1.85f, s * (z - 0.06f)}, {0, high - 0.03f, s * (z - 0.06f)}, {x + 0.02f, 1.85f, s * (z - 0.06f)}}, {0.016f, 0.016f, 0.016f}, 7, [&](int, int) { return w.trim * 0.9f; }, kStd, true, true);
        bunting(b, {-x, 1.80f, s * (z + 0.03f)}, {x, 1.80f, s * (z + 0.03f)}, 0.10f, 9, 0.11f);
        ball(b, {0, high + 0.05f, s * ez}, {0.045f, 0.055f, 0.045f}, w.trim * 1.1f, 1);
    }
}
void meshWagonWheel(MeshBuilder& b, const WagonType& w) { // about X, through its middle
    const float r = w.wheel;
    constexpr int kSides = 20;
    const vec3 paint = w.wheels;
    const auto rim = [&](float radius, float thick, float wide, vec3 color) {
        for (int i = 0; i < kSides; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / kSides, c = a + 2.0f * kPi / kSides;
            const auto at = [&](float angle, float out, float x) { return vec3(x, out * std::sin(angle), out * std::cos(angle)); };
            const float in = radius - thick;
            const vec3 shade = color * (i % 2 ? 0.94f : 1.05f);
            b.flatQuad(at(a, radius, -wide), at(a, radius, wide), at(c, radius, wide), at(c, radius, -wide), shade, kStd);
            b.flatQuad(at(a, in, wide), at(a, in, -wide), at(c, in, -wide), at(c, in, wide), shade * 0.8f, kStd);
            for (const float s : {-1.0f, 1.0f}) {
                const vec3 p = at(a, in, s * wide), q = at(a, radius, s * wide), u = at(c, radius, s * wide), v = at(c, in, s * wide);
                if (s > 0) b.flatQuad(p, v, u, q, shade, kStd);
                else b.flatQuad(p, q, u, v, shade, kStd);
            }
        }
    };
    rim(r - 0.012f, 0.050f, 0.028f, paint);
    rim(r, 0.014f, 0.031f, kIronwork * 1.6f);
    for (int k = 0; k < 8; ++k) {
        const float a = 0.7854f * static_cast<float>(k);
        const vec3 out{0.0f, std::sin(a), std::cos(a)};
        b.tube({0.03f * out, (r - 0.05f) * out}, {0.021f, 0.017f}, 6, [=](int, int i) { return paint * (i % 2 ? 0.9f : 1.15f); }, kStd, false, true);
    }
    b.tube({{-0.065f, 0, 0}, {0.065f, 0, 0}}, {0.062f, 0.062f}, 12, [](int, int i) { return kWood * (i % 2 ? 1.3f : 1.5f); }, kStd, true, true);
    for (const float s : {-1.0f, 1.0f}) b.tube({{s * 0.055f, 0, 0}, {s * 0.078f, 0, 0}}, {0.034f, 0.026f}, 8, [](int, int) { return kIronwork * 2.4f; }, kStd, true, true);
}

} // namespace ocean
