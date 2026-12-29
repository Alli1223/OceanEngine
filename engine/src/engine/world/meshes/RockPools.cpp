#include "engine/world/RockPool.hpp"
#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// Rock pools: a shelf of rock around a basin, and a garden in it. The water is a mesh of its own.
namespace ocean {

namespace {
constexpr MeshMaterial kBed = MeshMaterial::PoolBed, kTender = MeshMaterial::Tender;
const vec3 kDry{0.150f, 0.138f, 0.136f}, kSand{0.56f, 0.43f, 0.24f};

float noise(float a, float b, uint32_t seed) { return static_cast<float>(hash2i(static_cast<int>(std::floor(a)), static_cast<int>(std::floor(b)), seed) % 1000u) / 1000.0f; }

// A lump of rock with flat faces
void lump(MeshBuilder& b, vec3 at, vec3 radii, vec3 color) {
    const uint32_t seed = b.rng().next();
    b.sphere(at, radii, 1, [&](vec3 d) { return color * (0.84f + 0.30f * noise(5.0f * d.x + 9.0f, 5.0f * d.z + 4.0f * d.y, seed)); }, kBed,
             [&](vec3 d) { return 0.82f + 0.34f * noise(2.2f * d.x + 7.0f, 2.2f * d.z + 3.0f * d.y + 5.0f, seed); }, true);
}

void anemone(MeshBuilder& b, vec3 at, float size, vec3 skin, vec3 tips) {
    b.sphere(at + vec3(0, 0.30f * size, 0), vec3(0.42f, 0.42f, 0.42f) * size, 1, [&](vec3 d) { return skin * (0.75f + 0.3f * d.y); }, kBed);
    b.sphere(at + vec3(0, 0.62f * size, 0), vec3(0.34f, 0.10f, 0.34f) * size, 1, [&](vec3) { return skin * 0.55f; }, kBed);
    for (int ring = 0; ring < 2; ++ring) {
        const int arms = ring ? 8 : 12;
        for (int i = 0; i < arms; ++i) {
            const float a = 2.0f * kPi * (static_cast<float>(i) + 0.5f * static_cast<float>(ring)) / static_cast<float>(arms), out = ring ? 0.55f : 1.0f, high = ring ? 1.30f : 0.98f;
            const vec3 root = at + aroundY(a, 0.24f * size, 0.62f * size), knee = at + aroundY(a, (0.30f + 0.32f * out) * size, 0.95f * high * size), tip = at + aroundY(a + 0.12f, (0.34f + 0.52f * out) * size, (1.02f * high + 0.04f) * size);
            const uint32_t first = b.vertexCount();
            b.tube({root, knee, tip}, {0.085f * size, 0.070f * size, 0.045f * size}, 5, [&](int k, int) { return k == 2 ? tips : glm::mix(skin, tips, 0.35f * static_cast<float>(k)); }, kTender, true, true);
            b.sphere(tip, vec3(0.075f * size), 1, [&](vec3) { return tips; }, kTender);
            b.setSway(first, [&](vec3 p) { return std::clamp((p.y - root.y) / std::max(tip.y - root.y, 0.01f), 0.0f, 1.0f); });
        }
    }
}
// A blade that stands in the water, and bends
void blade(MeshBuilder& b, vec3 at, float turn, float length, float width, vec3 color, float curl) {
    const vec3 out = aroundY(turn), side = aroundY(turn + 0.5f * kPi);
    const uint32_t first = b.vertexCount();
    constexpr int kPieces = 4;
    const auto on = [&](int i) { const float t = static_cast<float>(i) / kPieces; return at + out * (curl * length * t * t) + vec3(0, length * (t - 0.35f * curl * t * t), 0); };
    const auto wide = [&](int i) { const float t = static_cast<float>(i) / kPieces; return width * std::sin(kPi * (0.18f + 0.78f * t)) * (i % 2 ? 1.15f : 0.85f); };
    for (int i = 0; i < kPieces; ++i) {
        const vec3 tone = color * (0.75f + 0.13f * static_cast<float>(i));
        for (const float s : {1.0f, -1.0f}) // both faces
            b.flatQuad(on(i) - s * side * wide(i), on(i) + s * side * wide(i), on(i + 1) + s * side * wide(i + 1), on(i + 1) - s * side * wide(i + 1), tone, kTender);
    }
    b.setSway(first, [&](vec3 p) { return 0.8f * std::clamp((p.y - at.y) / length, 0.0f, 1.0f); });
}
} // namespace

void meshRockPool(MeshBuilder& b, size_t size, int lod) {
    const uint32_t seed = 71u + static_cast<uint32_t>(size) * 13u;
    const int sides = lod ? 18 : size == 0 ? 44 : size == 1 ? 34 : 26;
    // Rock and sand, from the middle outwards. The rim is lumpy, and falls away to below the sand
    struct Ring {
        float t, out, high; // of the way to the rim; or metres beyond it, and how high
    };
    const std::vector<Ring> rings = lod ? std::vector<Ring>{{0.0f, 0, 0}, {0.6f, 0, 0}, {1.0f, 0, 0}, {1, 0.28f, 0.44f}, {1, 1.05f, 0.12f}, {1, 1.75f, -0.50f}}
                                        : std::vector<Ring>{{0.0f, 0, 0}, {0.22f, 0, 0}, {0.42f, 0, 0}, {0.60f, 0, 0}, {0.75f, 0, 0}, {0.88f, 0, 0}, {1.0f, 0, 0}, {1, 0.12f, 0.47f}, {1, 0.36f, 0.45f}, {1, 0.56f, 0.27f}, {1, 0.94f, 0.23f}, {1, 1.12f, 0.07f}, {1, 1.55f, 0.02f}, {1, 1.85f, -0.50f}};
    const auto point = [&](size_t r, int i) {
        const float a = 2.0f * kPi * static_cast<float>(i % sides) / static_cast<float>(sides), edge = poolEdge(size, a);
        const Ring& ring = rings[r];
        const uint32_t h = hash2i(static_cast<int>(r), i % sides, seed);
        const float wobble = static_cast<float>(h % 1000u) / 1000.0f - 0.5f, sideways = static_cast<float>(h / 1000u % 1000u) / 1000.0f - 0.5f;
        if (r == 0) return vec3(0, kPoolBottom[size], 0);
        if (ring.out <= 0.0f) {
            vec3 p = poolPoint(size, a + (r % 2 ? 0.5f : 0.0f) * kPi / static_cast<float>(sides), ring.t);
            p.y += ring.t < 0.95f ? 0.060f * wobble : 0.02f * wobble;
            if (ring.t < 0.95f) p.x *= 1.0f + 0.10f * sideways, p.z *= 1.0f + 0.10f * sideways; // no neat rings
            return p;
        }
        const float crown = 0.10f * std::sin(4.0f * a + static_cast<float>(size)) + 0.05f * std::sin(9.0f * a + 1.0f); // cracks and humps
        const float d = edge + ring.out * (1.0f + 0.30f * std::sin(3.0f * a + 2.0f + static_cast<float>(size)) + 0.17f * std::sin(7.0f * a) + 0.12f * sideways) + 0.09f * wobble;
        return vec3(d * std::cos(a + 0.05f * sideways), ring.high + (ring.high > 0.4f ? 0.45f * crown : 0.55f * crown) + 0.060f * wobble, d * std::sin(a + 0.05f * sideways));
    };
    const std::array<vec3, 3> crusts{vec3(0.27f, 0.16f, 0.17f), vec3(0.15f, 0.19f, 0.10f), vec3(0.27f, 0.21f, 0.12f)}; // old coralline, green and brown algae
    const auto tone = [&](vec3 middle, bool basin, float t) {
        const float grain = noise(middle.x * 9.0f + 50.0f, middle.z * 9.0f + 50.0f, seed + 3u), patch = noise(middle.x * 4.2f + 50.0f, middle.z * 4.2f + 50.0f, seed + 5u);
        if (!basin) {
            vec3 c = kDry * (0.80f + 0.36f * grain);
            if (middle.y < 0.05f) c = glm::mix(c, kSand * 0.7f, 0.35f);
            else if (patch > 0.88f) c = glm::mix(c, vec3(0.13f, 0.19f, 0.05f), 0.55f); // weed that dries in the sun
            return c;
        }
        // Wet stone: greys and browns in broad patches, darker in the cracks, and here and there a dull crust of algae
        const float broad = noise(middle.x * 1.7f + 50.0f, middle.z * 1.7f + 50.0f, seed + 7u);
        vec3 rock = glm::mix(vec3(0.135f, 0.130f, 0.128f), vec3(0.215f, 0.180f, 0.145f), broad) * (0.68f + 0.62f * grain);
        if (patch > 0.80f) rock = glm::mix(rock, crusts[static_cast<size_t>(grain * 2.999f)], 0.38f);
        const float sandy = 1.0f - glm::smoothstep(0.30f, 0.52f, t + 0.42f * (broad - 0.5f) + 0.14f * (grain - 0.5f));
        return glm::mix(rock, vec3(0.40f, 0.31f, 0.20f) * (0.78f + 0.36f * grain), 0.9f * sandy);
    };
    for (size_t r = 0; r + 1 < rings.size(); ++r)
        for (int i = 0; i < sides; ++i) {
            const vec3 p = point(r, i), q = point(r, i + 1), v = point(r + 1, i), w = point(r + 1, i + 1);
            const bool basin = rings[r + 1].out <= 0.0f;
            const float t = 0.5f * (rings[r].t + rings[r + 1].t);
            if (r > 0) b.flatTri(p, q, w, tone((p + q + w) / 3.0f, basin, t), kBed);
            b.flatTri(p, w, v, tone((p + v + w) / 3.0f, basin, t), kBed);
        }
    b.setSway(0, [&](vec3 p) { return std::hypot(p.x, p.z) < 1.015f * poolEdge(size, std::atan2(p.z, p.x)) ? 1.0f : 0.0f; }); // only that is under water
    if (lod) return;
    const uint32_t garden = b.vertexCount();

    const auto roll = [&](float low, float high) { return b.rng().range(low, high); };
    const float room = kPoolRadius[size];
    const auto lies = [&](float angle, float t, float above = 0.0f) { return poolPoint(size, angle, t, above); };
    // Bigger rocks on the rim, a stone or two in the water
    for (int i = 0, n = size == 0 ? 9 : size == 1 ? 7 : 5; i < n; ++i) {
        const float a = 2.0f * kPi * (static_cast<float>(i) + roll(-0.3f, 0.3f)) / static_cast<float>(n), s = roll(0.16f, 0.34f);
        lump(b, aroundY(a, poolEdge(size, a) + roll(0.34f, 1.15f), 0.24f), {1.15f * s, 0.72f * s, s}, kDry * roll(0.80f, 1.12f));
    }
    if (size < 2) lump(b, lies(1.1f, 0.30f, 0.02f), vec3(0.17f, 0.13f, 0.15f) * (size ? 0.8f : 1.2f), {0.30f, 0.27f, 0.30f});
    for (int i = 0, n = size == 0 ? 15 : size == 1 ? 9 : 5; i < n; ++i) { // and broken stone all over the bed
        const float s = roll(0.045f, 0.115f) * (size == 2 ? 0.7f : 1.0f);
        lump(b, lies(roll(0.0f, 6.28f), roll(0.20f, 0.80f), 0.15f * s), vec3(1.2f, 0.62f, 0.9f) * s, glm::mix(vec3(0.13f, 0.125f, 0.125f), vec3(0.25f, 0.20f, 0.15f), roll(0.0f, 1.0f)));
    }
    // Anemones, in bunches on the ledges
    const std::array<std::pair<vec3, vec3>, 5> kinds{{{{0.70f, 0.12f, 0.26f}, {1.0f, 0.52f, 0.62f}}, {{0.16f, 0.42f, 0.20f}, {0.62f, 0.95f, 0.42f}}, {{0.72f, 0.28f, 0.06f}, {1.0f, 0.72f, 0.28f}}, {{0.34f, 0.16f, 0.56f}, {0.80f, 0.58f, 1.0f}}, {{0.10f, 0.38f, 0.44f}, {0.40f, 0.95f, 0.92f}}}};
    for (int i = 0, n = size == 0 ? 9 : size == 1 ? 6 : 3; i < n; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(n) + roll(-0.25f, 0.25f), t = roll(0.62f, 0.76f);
        const auto& [skin, tips] = kinds[static_cast<size_t>(i + static_cast<int>(size)) % kinds.size()];
        const float s = roll(0.10f, 0.155f);
        anemone(b, lies(a, t, -0.02f), s, skin, tips);
        if (i % 2 == 0) anemone(b, lies(a + 0.30f / room, t - 0.07f, -0.02f), 0.62f * s, skin, tips);
    }
    // Sea lettuce, red weed and a little kelp
    for (int i = 0, n = size == 0 ? 11 : size == 1 ? 8 : 5; i < n; ++i) {
        const float a = 2.0f * kPi * (static_cast<float>(i) + 0.5f) / static_cast<float>(n) + roll(-0.2f, 0.2f), t = roll(0.50f, 0.84f);
        const vec3 foot = lies(a, t, -0.01f), color = i % 3 == 0 ? vec3(0.24f, 0.62f, 0.10f) : i % 3 == 1 ? vec3(0.62f, 0.09f, 0.17f) : vec3(0.36f, 0.34f, 0.06f);
        const float high = std::min(kPoolWater - foot.y + 0.01f, 0.34f);
        if (high < 0.07f) continue;
        for (int k = 0; k < 5; ++k) blade(b, foot + aroundY(roll(0.0f, 6.28f), 0.035f), roll(0.0f, 6.28f), high * roll(0.65f, 1.0f), i % 3 == 0 ? 0.050f : 0.022f, color * roll(0.85f, 1.15f), roll(0.25f, 0.7f));
    }
    // Cup corals and sponges
    for (int i = 0; i < (size == 0 ? 7 : 4); ++i) {
        const float a = roll(0.0f, 6.28f), t = roll(0.45f, 0.70f), s = roll(0.028f, 0.050f);
        const vec3 at = lies(a, t), color = i % 2 ? vec3(0.95f, 0.42f, 0.08f) : vec3(0.92f, 0.76f, 0.22f);
        for (int k = 0; k < 4; ++k) {
            const vec3 p = at + aroundY(1.57f * static_cast<float>(k) + a, 1.25f * s);
            b.tube({p - vec3(0, 0.02f, 0), p + vec3(0, 1.6f * s, 0) + 0.25f * (p - at)}, {0.55f * s, 0.80f * s}, 6, [&](int r, int) { return color * (r ? 1.0f : 0.65f); }, kBed, true, true);
        }
    }
    // Pebbles
    const std::array<vec3, 6> stones{vec3(0.80f, 0.76f, 0.68f), vec3(0.24f, 0.30f, 0.36f), vec3(0.58f, 0.24f, 0.16f), vec3(0.70f, 0.52f, 0.30f), vec3(0.34f, 0.46f, 0.40f), vec3(0.12f, 0.12f, 0.14f)};
    for (int i = 0, n = size == 0 ? 34 : size == 1 ? 22 : 12; i < n; ++i) {
        const float s = roll(0.014f, 0.036f);
        b.sphere(lies(roll(0.0f, 6.28f), 0.55f * std::sqrt(roll(0.02f, 1.0f)), 0.2f * s), {1.2f * s, 0.65f * s, s}, 1, [c = stones[static_cast<size_t>(i) % stones.size()]](vec3) { return c; }, kBed);
    }
    // Mussels in clusters along the water's edge, and barnacles above it
    for (int i = 0, n = size == 0 ? 6 : size == 1 ? 4 : 3; i < n; ++i) {
        const float a = 2.0f * kPi * (static_cast<float>(i) + roll(0.1f, 0.6f)) / static_cast<float>(n);
        for (int k = 0; k < 9; ++k) {
            const uint32_t first = b.vertexCount();
            const float s = roll(0.026f, 0.044f);
            b.sphere({0, 0, 0}, {0.55f * s, 1.25f * s, 0.75f * s}, 1, [](vec3 d) { return glm::mix(vec3(0.030f, 0.040f, 0.10f), vec3(0.22f, 0.26f, 0.42f), std::clamp(0.7f * d.y, 0.0f, 1.0f)); }, kBed);
            const float lean = roll(-0.5f, 0.5f), c = std::cos(lean), z = std::sin(lean);
            b.transform(first, [&](vec3 v) { return vec3(c * v.x - z * v.y, z * v.x + c * v.y, v.z); }, vec3(0.0f));
            b.place(first, lies(a + roll(-0.11f, 0.11f) / room, roll(0.90f, 0.99f), 0.4f * s), roll(0.0f, 6.28f));
        }
    }
    for (int i = 0, n = size == 0 ? 60 : size == 1 ? 38 : 22; i < n; ++i) {
        const float a = roll(0.0f, 6.28f) + 0.4f * std::sin(static_cast<float>(i)), s = roll(0.011f, 0.022f);
        const vec3 at = lies(a, roll(0.955f, 1.0f));
        b.cone(at - vec3(0, 0.004f, 0), at + vec3(0, 1.3f * s, 0), s, 6, vec3(0.78f, 0.75f, 0.68f) * roll(0.8f, 1.1f), kBed);
    }
    b.markBed(garden, kBed, [&](vec3 p) { return std::hypot(p.x, p.z) < 1.015f * poolEdge(size, std::atan2(p.z, p.x)) ? 1.0f : 0.0f; });
}

void meshPoolWater(MeshBuilder& b, size_t size) {
    constexpr int kSides = 40;
    const std::array<float, 4> rings{0.35f, 0.7f, 0.9f, 1.0f};
    const uint32_t middle = b.vertex({0, kPoolWater, 0}, {0, 1, 0}, vec3(1.0f), MeshMaterial::Standard);
    for (const float t : rings)
        for (int i = 0; i < kSides; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / kSides, r = t * poolEdge(size, a);
            b.vertex({r * std::cos(a), kPoolWater, r * std::sin(a)}, {0, 1, 0}, vec3(1.0f), MeshMaterial::Standard);
        }
    for (uint32_t i = 0; i < kSides; ++i) {
        const uint32_t j = (i + 1) % kSides;
        b.tri(middle, middle + 1 + j, middle + 1 + i);
        for (uint32_t r = 0; r + 1 < rings.size(); ++r) {
            const uint32_t p = middle + 1 + r * kSides;
            b.quad(p + i, p + j, p + kSides + j, p + kSides + i);
        }
    }
}

// Held at y = 0, its pole along +Y; the bag hangs from the hoop towards -Z. 1.5 m long
void meshBugNet(MeshBuilder& b) {
    const vec3 wood{0.40f, 0.235f, 0.11f}, cloth{0.86f, 0.90f, 0.84f};
    const uint32_t index = b.indexCount();
    b.tube({{0, -0.32f, 0}, {0, 0.30f, 0}, {0, 0.92f, 0}}, {0.019f, 0.017f, 0.014f}, 8, [&](int, int) { return wood; }, MeshMaterial::Standard, true, true);
    b.grainWood(index);
    b.tube({{0, -0.12f, 0}, {0, 0.10f, 0}}, {0.024f, 0.024f}, 8, [](int, int) { return vec3(0.62f, 0.10f, 0.07f); }, MeshMaterial::Standard, true, true);
    b.tube({{0, 0.88f, 0}, {0, 0.95f, 0}}, {0.022f, 0.022f}, 8, [](int, int) { return vec3(0.55f, 0.36f, 0.12f); }, MeshMaterial::Metal, true, true);
    constexpr float kHoop = 0.25f;
    constexpr int kSides = 18;
    const vec3 centre{0, 0.95f + kHoop, 0};
    std::vector<vec3> hoop;
    for (int i = 0; i <= kSides; ++i) { const float a = 2.0f * kPi * static_cast<float>(i) / kSides; hoop.push_back(centre + vec3(kHoop * std::sin(a), -kHoop * std::cos(a), 0)); }
    b.tube(hoop, std::vector<float>(hoop.size(), 0.012f), 6, [&](int, int) { return wood * 1.15f; }, MeshMaterial::Standard, false, true);
    // The bag: strings around and along, with holes between them
    const auto bag = [&](float t, float a) { const float r = kHoop * std::sqrt(std::max(1.0f - t * t, 0.0f)) * 0.97f; return centre + vec3(r * std::sin(a), -r * std::cos(a) - 0.10f * t * t, -0.40f * t); };
    for (int k = 0; k < 14; ++k) {
        std::vector<vec3> line;
        for (int i = 0; i <= 7; ++i) line.push_back(bag(0.985f * static_cast<float>(i) / 7.0f, 2.0f * kPi * static_cast<float>(k) / 14.0f));
        b.tube(line, std::vector<float>(line.size(), 0.0032f), 3, [&](int, int) { return cloth; }, MeshMaterial::Standard, false, true);
    }
    for (int i = 1; i < 7; ++i) {
        std::vector<vec3> line;
        for (int k = 0; k <= 14; ++k) line.push_back(bag(static_cast<float>(i) / 7.0f, 2.0f * kPi * static_cast<float>(k) / 14.0f));
        b.tube(line, std::vector<float>(line.size(), 0.0032f), 3, [&](int, int) { return cloth; }, MeshMaterial::Standard, false, true);
    }
}

} // namespace ocean
