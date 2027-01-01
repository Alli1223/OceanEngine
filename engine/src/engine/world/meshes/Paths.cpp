#include "engine/world/Quay.hpp"
#include "engine/world/meshes/Decor.hpp"
#include "engine/world/meshes/Meshes.hpp"

// Paths: 1.2 m of each along Z, lying on the ground at y = 0, and round pieces that fill the corners of those that
// cover it. And the blocks of a quay, 4 by 4 m, their top at y = 0.
namespace ocean {

using namespace decor;

namespace {
const vec3 kFlag{0.335f, 0.315f, 0.275f}, kPebble{0.305f, 0.290f, 0.265f}, kBoard{0.43f, 0.29f, 0.165f}, kPile{0.25f, 0.155f, 0.09f}, kWeed{0.085f, 0.115f, 0.055f};
const vec3 kUp{0, 1, 0};
constexpr float kLong = 0.6f, kWide = 1.0f, kDeep = 0.34f; // half of a piece; how far it reaches into the ground

// A flat stone with a few corners, its top at `top`
void slab(MeshBuilder& b, vec3 at, vec3 radii, float top, vec3 colour) {
    const int n = b.rng().rangeInt(6, 8);
    const float turn = b.rng().range(0.0f, kPi);
    std::vector<vec3> rim;
    for (int i = 0; i < n; ++i) {
        const float a = turn + 2.0f * kPi * static_cast<float>(i) / static_cast<float>(n), r = b.rng().range(0.86f, 1.06f);
        rim.push_back(at + vec3(radii.x * r * std::cos(a), top, radii.z * r * std::sin(a)));
    }
    for (size_t i = 0; i < rim.size(); ++i) {
        const vec3 p = rim[i], q = rim[(i + 1) % rim.size()], in = at + kUp * top, down = kUp * (kDeep + top);
        const vec3 a = glm::mix(p, in, 0.10f) + kUp * 0.012f, c = glm::mix(q, in, 0.10f) + kUp * 0.012f;
        b.flatTri(in + kUp * 0.012f, c, a, colour, kStd), b.flatQuad(a, c, q, p, colour * 0.92f, kStd), b.flatQuad(p, q, q - down, p - down, colour * 0.7f, kStd);
    }
}
// Something flat and round, its edge going down into the ground
void disc(MeshBuilder& b, float radius, float top, vec3 colour) {
    for (int i = 0; i < 20; ++i) {
        const auto rim = [&](int k) { const float a = 2.0f * kPi * static_cast<float>(k) / 20.0f; return vec3(radius * std::cos(a), top, radius * std::sin(a)); };
        b.flatTri({0, top, 0}, rim(i + 1), rim(i), colour, kStd), b.flatQuad(rim(i), rim(i + 1), rim(i + 1) - kUp * kDeep, rim(i) - kUp * kDeep, colour * 0.75f, kStd);
    }
}
void pebbles(MeshBuilder& b, int count, float top, const std::function<std::optional<glm::vec2>()>& where) {
    for (int i = 0; i < count; ++i)
        if (const auto p = where()) {
            const float r = b.rng().range(0.020f, 0.048f);
            b.sphere({p->x, top, p->y}, {r, 0.45f * r, r * b.rng().range(0.7f, 1.0f)}, 0, [c = jitterColor(b.rng(), kPebble, 0.32f)](vec3) { return c; }, kStd);
        }
}
vec3 wet(Rng& rng, vec3 colour, float y) { // weed as far up as the waves reach; the deck is 1.15 m above the sea
    return jitterColor(rng, glm::mix(colour, kWeed, std::clamp((-y - 0.75f) / 0.5f, 0.0f, 0.75f)), 0.15f);
}
} // namespace

void meshSteppingStones(MeshBuilder& b) {
    for (const float z : {-0.3f, 0.3f}) slab(b, {b.rng().range(-0.09f, 0.09f), 0, z}, {b.rng().range(0.27f, 0.33f), 1, b.rng().range(0.21f, 0.25f)}, 0.025f, jitterColor(b.rng(), kFlag, 0.14f));
}

void meshFlagstones(MeshBuilder& b, bool turn) {
    const vec3 joint = kFlag * 0.62f;
    if (turn) {
        disc(b, kWide, 0.030f, joint);
        for (int i = 0; i < 7; ++i) { // one in the middle, six round it
            const float a = kPi / 3.0f * static_cast<float>(i);
            const vec3 at = i == 6 ? vec3(0.0f) : vec3(0.64f * std::cos(a), 0, 0.64f * std::sin(a));
            b.box(at + kUp * 0.02f, {i == 6 ? 0.30f : 0.27f, 0.016f, 0.29f}, jitterColor(b.rng(), kFlag, 0.16f), kStd, i == 6 ? vec3(1, 0, 0) : vec3(std::cos(a), 0, std::sin(a)));
        }
        return;
    }
    b.box({0, 0.030f - 0.5f * kDeep, 0}, {kWide, 0.5f * kDeep, kLong + 0.02f}, joint, kStd);
    for (int row = 0; row < 3; ++row) {
        const float z = -kLong + 0.4f * (static_cast<float>(row) + 0.5f);
        for (float x = -kWide; x < kWide - 0.01f;) {
            float w = b.rng().range(0.42f, 0.78f);
            if (kWide - x - w < 0.34f) w = kWide - x;
            b.box({x + 0.5f * w, 0.02f, z}, {0.5f * w - 0.011f, 0.019f + b.rng().range(0.0f, 0.004f), 0.189f}, jitterColor(b.rng(), kFlag, 0.17f), kStd);
            x += w;
        }
    }
}

void meshGravel(MeshBuilder& b, bool full, bool turn) {
    Rng& rng = b.rng();
    if (!full) { // patches, and more and more grass towards the edges
        for (int i = 0; i < 6; ++i) slab(b, {rng.range(-0.28f, 0.28f), -0.012f, rng.range(-0.5f, 0.5f)}, {rng.range(0.13f, 0.27f), 1, rng.range(0.11f, 0.22f)}, 0.012f, jitterColor(rng, kPebble * 0.9f, 0.10f));
        return pebbles(b, 110, 0.012f, [&]() -> std::optional<glm::vec2> { return glm::vec2(rng.range(-1.0f, 1.0f) * rng.range(0.15f, 0.62f), rng.range(-kLong, kLong)); });
    }
    if (turn) {
        disc(b, kWide, 0.030f, kPebble * 0.88f);
        return pebbles(b, 190, 0.032f, [&]() -> std::optional<glm::vec2> {
            const glm::vec2 p{rng.range(-0.95f, 0.95f), rng.range(-0.95f, 0.95f)};
            return glm::length(p) < 0.93f ? std::optional(p) : std::nullopt;
        });
    }
    b.box({0, 0.030f - 0.5f * kDeep, 0}, {kWide - 0.06f, 0.5f * kDeep, kLong + 0.02f}, kPebble * 0.88f, kStd);
    pebbles(b, 170, 0.032f, [&]() -> std::optional<glm::vec2> { return glm::vec2(rng.range(-0.86f, 0.86f), rng.range(-kLong, kLong)); });
    for (const float s : {-1.0f, 1.0f}) // what keeps it together
        for (int i = 0; i < 4; ++i) b.box({s * 0.94f, -0.02f, -kLong + 0.3f * (static_cast<float>(i) + 0.5f)}, {0.065f, rng.range(0.075f, 0.095f), 0.137f}, jitterColor(rng, kFlag, 0.16f), kStd, {1, 0, rng.range(-0.06f, 0.06f)});
}

void meshPlankTrail(MeshBuilder& b) {
    const uint32_t first = b.indexCount();
    for (int i = 0; i < 3; ++i) b.box({b.rng().range(-0.05f, 0.05f), -0.02f, -0.4f + 0.4f * static_cast<float>(i)}, {0.56f, 0.055f, 0.115f}, jitterColor(b.rng(), kBoard, 0.16f), kStd, {1, 0, b.rng().range(-0.07f, 0.07f)});
    b.grainWood(first);
}

void meshBoardwalk(MeshBuilder& b, bool turn) {
    const uint32_t first = b.indexCount();
    if (turn) {
        disc(b, kWide, 0.032f, kPile * 1.1f);
        for (int i = 0; i < 8; ++i) { // planks across, shorter towards the edge
            const float z = -0.875f + 0.25f * static_cast<float>(i);
            b.box({0, 0.022f, z}, {std::sqrt(std::max(1.0f - z * z, 0.02f)) - 0.02f, 0.022f, 0.120f}, jitterColor(b.rng(), kBoard, 0.13f), kStd);
        }
    } else {
        b.box({0, 0.018f - 0.5f * kDeep, 0}, {kWide - 0.05f, 0.5f * kDeep, kLong + 0.01f}, kPile * 1.1f, kStd);
        for (int i = 0; i < 6; ++i) b.box({b.rng().range(-0.012f, 0.012f), 0.022f, -0.5f + 0.2f * static_cast<float>(i)}, {kWide, 0.026f, 0.096f}, jitterColor(b.rng(), kBoard, 0.13f), kStd);
        for (const float s : {-1.0f, 1.0f})
            for (int i = 0; i < 6; ++i) b.box({s * 0.84f, 0.049f, -0.5f + 0.2f * static_cast<float>(i)}, {0.014f, 0.003f, 0.014f}, kIron, kStd);
    }
    b.grainWood(first);
}

void meshQuayBlock(MeshBuilder& b, bool stone, int part) {
    Rng& rng = b.rng();
    const uint32_t first = b.indexCount();
    constexpr float kHalf = 2.0f;
    const bool steps = part == 2, top = part == 0;
    // Its four faces. `high(t)`: where one ends at t = -1..1 along it
    const auto face = [&](vec3 out, const std::function<float(float)>& high) {
        const vec3 side = glm::cross(kUp, out);
        if (stone) {
            constexpr float kCourse = 0.42f;
            for (float y = part == 1 ? 0.0f : -0.26f; y > -kQuayBlock + 0.05f; y -= kCourse)
                for (float x = -kHalf; x < kHalf - 0.01f;) {
                    float w = rng.range(0.55f, 1.0f);
                    if (kHalf - x - w < 0.4f) w = kHalf - x;
                    const float middle = x + 0.5f * w, deep = std::min(kCourse, y + kQuayBlock);
                    if (y - 0.5f * deep < high(middle / kHalf) - 0.05f) b.box(out * (kHalf - 0.05f) + side * middle + kUp * (y - 0.5f * deep), {0.5f * w - 0.012f, 0.5f * deep - 0.012f, rng.range(0.050f, 0.075f)}, wet(rng, kFlag * 0.88f, part == 1 ? -3.0f : y), kStd, side);
                    x += w;
                }
            return;
        }
        for (int i = 0; i < 12; ++i) { // planking, and piles in front of it
            const float x = -kHalf + (static_cast<float>(i) + 0.5f) * kHalf / 6.0f, up = std::min(high(x / kHalf) - 0.06f, part == 1 ? 0.0f : -0.10f);
            for (const auto& [from, to] : {std::pair(up, -1.25f), std::pair(-1.25f, -kQuayBlock)})
                if (const float a = part == 1 && to > -2.0f ? 0.0f : std::min(from, up); a > to) b.box(out * (kHalf - 0.06f) + side * x + kUp * (0.5f * (a + to)), {kHalf / 12.0f - 0.008f, 0.5f * (a - to), 0.045f}, wet(rng, kBoard * 0.72f, part == 1 ? -3.0f : 0.5f * (a + to)), kStd, side);
        }
        for (const float x : {-1.45f, 0.0f, 1.45f}) {
            const float up = part == 1 ? 0.0f : std::min(high(x / kHalf) - 0.05f, -0.05f);
            b.tube({out * (kHalf + 0.02f) + side * x - kUp * kQuayBlock, out * (kHalf + 0.02f) + side * x + kUp * std::min(up, -1.0f), out * (kHalf + 0.02f) + side * x + kUp * up}, {0.13f, 0.125f, 0.12f}, 8, [&](int i, int) { return i < 2 ? glm::mix(kPile, kWeed, 0.6f) : kPile; }, kStd, true, true);
        }
        if (top) b.box(out * (kHalf + 0.06f) - kUp * 0.48f, {kHalf, 0.10f, 0.06f}, jitterColor(rng, kPile * 1.2f, 0.1f), kStd, side);
    };
    const auto flat = [](float) { return 0.0f; };
    if (!steps) {
        b.box({0, -0.5f * kQuayBlock - 0.03f, 0}, {kHalf - 0.08f, 0.5f * kQuayBlock - 0.03f, kHalf - 0.08f}, (stone ? kFlag : kPile) * 0.5f, kStd);
        for (const vec3 out : {vec3(0, 0, 1), vec3(0, 0, -1), vec3(1, 0, 0), vec3(-1, 0, 0)}) face(out, flat);
        if (!top) return stone ? void() : b.grainWood(first);
        if (stone) { // flagstones, with no border: many of them side by side are one floor
            for (int row = 0; row < 5; ++row) {
                const float z = -kHalf + 0.8f * (static_cast<float>(row) + 0.5f);
                for (float x = -kHalf; x < kHalf - 0.01f;) {
                    float w = rng.range(0.75f, 1.3f);
                    if (kHalf - x - w < 0.6f) w = kHalf - x;
                    b.box({x + 0.5f * w, -0.13f - rng.range(0.0f, 0.008f), z}, {0.5f * w - 0.012f, 0.13f, 0.388f}, jitterColor(rng, kFlag, 0.13f), kStd);
                    x += w;
                }
            }
            return;
        }
        for (int i = 0; i < 18; ++i) {
            const float z = -kHalf + 4.0f / 18.0f * (static_cast<float>(i) + 0.5f);
            b.box({0, -0.045f - rng.range(0.0f, 0.006f), z}, {kHalf, 0.045f, 2.0f / 18.0f - 0.008f}, jitterColor(rng, kBoard, 0.13f), kStd);
            for (const float x : {-1.7f, 0.0f, 1.7f}) b.box({x, 0.001f, z}, {0.016f, 0.003f, 0.016f}, kIron, kStd);
        }
        return b.grainWood(first);
    }
    constexpr float kRun = 2.0f * kHalf / kQuayBlockSteps;
    for (int i = 0; i < kQuayBlockSteps; ++i) {
        const float y = quayBlockStep(i), z = -kHalf + kRun * (static_cast<float>(i) + 0.5f);
        b.box({0, 0.5f * (y - kQuayBlock) - 0.04f, z}, {kHalf - 0.08f, 0.5f * (y + kQuayBlock) - 0.04f, 0.5f * kRun}, wet(rng, (stone ? kFlag : kPile) * 0.6f, y), kStd);
        for (const float x : {-1.0f, 1.0f}) b.box({x, y - 0.06f, z + 0.012f}, {0.5f * kHalf - 0.008f, 0.06f, 0.5f * kRun + 0.014f}, wet(rng, stone ? kFlag : kBoard, y), kStd);
    }
    const auto falls = [](float t) { return quayBlockStep(std::clamp(static_cast<int>((t + 1.0f) * 0.5f * kQuayBlockSteps), 0, kQuayBlockSteps - 1)); };
    face({0, 0, 1}, [&](float) { return quayBlockStep(kQuayBlockSteps - 1); }), face({0, 0, -1}, flat);
    face({1, 0, 0}, [&](float t) { return falls(-t); }), face({-1, 0, 0}, falls);
    if (!stone) b.grainWood(first);
}

} // namespace ocean
