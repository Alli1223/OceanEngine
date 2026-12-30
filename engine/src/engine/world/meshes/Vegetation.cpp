#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

namespace ocean {

namespace {

// A frond: curved spine with paired leaflets (palms, ferns).
void frond(MeshBuilder& b, vec3 start, vec3 dirH, float elevation, float length, float droop, float width, int segments,
           vec3 color) {
    auto spine = [&](float t) {
        const float s = length * t;
        return start + dirH * (s * std::cos(elevation)) + vec3(0, 1, 0) * (s * std::sin(elevation) - droop * s * s);
    };
    const vec3 side = glm::normalize(glm::cross(vec3(0, 1, 0), dirH));
    for (int i = 0; i < segments; ++i) {
        const float t0 = static_cast<float>(i) / static_cast<float>(segments);
        const float t1 = static_cast<float>(i + 1) / static_cast<float>(segments);
        const vec3 p0 = spine(t0), p1 = spine(t1);
        const vec3 fwd = glm::normalize(p1 - p0);
        const float w = width * std::pow(std::sin(kPi * (0.15f + 0.85f * t0)), 0.7f);
        const vec3 c = jitterColor(b.rng(), color * (0.85f + 0.3f * t0), 0.12f);
        for (float sgn : {-1.0f, 1.0f}) {
            const vec3 tip = p0 + side * (sgn * w) + fwd * (w * 0.6f) - vec3(0, 1, 0) * (w * 0.35f);
            b.flatTri(p0, sgn > 0 ? tip : p1, sgn > 0 ? p1 : tip, c, MeshMaterial::Foliage, vec3(0, 0.6f, 0));
        }
    }
}

void buildPalm(MeshBuilder& b, int lod, float height, float lean, int fronds, float frondLength) {
    // Curved trunk leaning towards +X.
    std::vector<vec3> spine;
    std::vector<float> radius;
    const int kRings = lod == 0 ? 10 : lod == 1 ? 4 : 2;
    for (int i = 0; i <= kRings; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kRings);
        spine.push_back({lean * height * t * t * 0.55f + 0.1f * std::sin(t * 5.0f), height * t, 0.0f});
        radius.push_back(glm::mix(0.24f, 0.13f, t) * (i % 2 == 0 ? 1.0f : 0.93f));
    }
    const vec3 bark{0.30f, 0.22f, 0.14f}, barkLight{0.42f, 0.33f, 0.22f};
    const uint32_t trunkStart = b.vertexCount();
    b.tube(spine, radius, lod == 0 ? 7 : lod == 1 ? 4 : 3, [&](int ring, int) { return ring % 2 == 0 ? bark : barkLight; }, MeshMaterial::Standard);
    b.setSway(trunkStart, [&](vec3 p) { return std::pow(std::max(p.y, 0.0f) / height, 2.0f) * 0.8f; });

    const vec3 top = spine.back();
    // Coconuts
    for (int i = 0; i < 3 && lod == 0; ++i) {
        const float a = static_cast<float>(i) * 2.1f;
        b.sphere(top + vec3(std::cos(a) * 0.18f, -0.18f, std::sin(a) * 0.18f), vec3(0.11f), 1,
                 [](vec3) { return vec3(0.22f, 0.15f, 0.06f); }, MeshMaterial::Standard);
    }
    const uint32_t crownStart = b.vertexCount();
    for (int f = 0; f < fronds; ++f) {
        const float a = static_cast<float>(f) / static_cast<float>(fronds) * 2.0f * kPi + b.rng().range(-0.2f, 0.2f);
        const vec3 dir{std::cos(a), 0.0f, std::sin(a)};
        const vec3 green = f % 3 == 0 ? vec3(0.16f, 0.30f, 0.06f) : vec3(0.11f, 0.26f, 0.05f);
        frond(b, top, dir, b.rng().range(0.25f, 0.75f), frondLength * b.rng().range(0.85f, 1.1f), 0.17f, 0.55f,
              lod == 0 ? 10 : lod == 1 ? 5 : 3, green);
    }
    b.setSway(crownStart, [&](vec3 p) { return 0.8f + 0.35f * glm::length(glm::vec2(p.x - top.x, p.z - top.z)); });
}

void buildGrass(MeshBuilder& b, int blades, bool flowers) {
    const vec3 baseColor{0.06f, 0.15f, 0.025f}, tipColor{0.30f, 0.46f, 0.10f};
    const vec3 flowerColors[4] = {{0.9f, 0.25f, 0.45f}, {0.95f, 0.8f, 0.15f}, {0.92f, 0.92f, 0.95f}, {0.85f, 0.15f, 0.08f}};
    for (int i = 0; i < blades; ++i) {
        const float a = b.rng().range(0.0f, 2.0f * kPi);
        const float r = b.rng().range(0.0f, 0.22f);
        const vec3 root{std::cos(a) * r, 0.0f, std::sin(a) * r};
        const float h = b.rng().range(0.3f, 0.65f) * (flowers ? 0.9f : 1.0f);
        const float facing = b.rng().range(0.0f, 2.0f * kPi);
        const vec3 side{std::cos(facing), 0.0f, std::sin(facing)};
        const vec3 lean = vec3(std::cos(a), 0.0f, std::sin(a)) * b.rng().range(0.05f, 0.25f);
        const float w = flowers ? 0.015f : 0.045f;
        const vec3 up{0, 1, 0};
        auto at = [&](float t) { return root + up * (h * t) + lean * (h * t * t); };
        const vec3 n = glm::normalize(glm::cross(side, glm::normalize(at(1.0f) - root)) * 0.35f + up);
        const vec3 tc = jitterColor(b.rng(), tipColor, 0.2f);
        const uint32_t v0 = b.vertex(at(0.0f) - side * w, n, baseColor, MeshMaterial::Foliage);
        const uint32_t v1 = b.vertex(at(0.0f) + side * w, n, baseColor, MeshMaterial::Foliage);
        const uint32_t v2 = b.vertex(at(0.5f) - side * w * 0.75f, n, glm::mix(baseColor, tc, 0.55f), MeshMaterial::Foliage);
        const uint32_t v3 = b.vertex(at(0.5f) + side * w * 0.75f, n, glm::mix(baseColor, tc, 0.55f), MeshMaterial::Foliage);
        const uint32_t v4 = b.vertex(at(1.0f), n, tc, MeshMaterial::Foliage);
        b.quad(v0, v1, v3, v2);
        b.tri(v2, v3, v4);
        if (flowers) {
            const vec3 c = flowerColors[i % 4];
            const vec3 head = at(1.0f);
            const float s = 0.045f;
            const vec3 pts[6] = {head + vec3(s, 0, 0), head - vec3(s, 0, 0), head + vec3(0, s, 0),
                                 head - vec3(0, s * 0.5f, 0), head + vec3(0, 0, s), head - vec3(0, 0, s)};
            const int tris[8][3] = {{0, 2, 4}, {4, 2, 1}, {1, 2, 5}, {5, 2, 0}, {4, 3, 0}, {1, 3, 4}, {5, 3, 1}, {0, 3, 5}};
            for (const auto& t : tris) b.flatTri(pts[t[0]], pts[t[1]], pts[t[2]], c, MeshMaterial::Foliage);
        }
    }
    b.setSway(0, [](vec3 p) { return std::pow(std::max(p.y, 0.0f) / 0.6f, 1.5f); });
}

void buildRock(MeshBuilder& b, vec3 scale, vec3 color) {
    const uint32_t seed = b.rng().next();
    b.sphere(vec3(0.0f, scale.y * 0.35f, 0.0f), scale * 1.15f, 3,
             [&](vec3 dir) {
                 const float h = static_cast<float>(hash32(seed + static_cast<uint32_t>((dir.x + 3.0f) * 31.0f) * 7u +
                                                           static_cast<uint32_t>((dir.z + 3.0f) * 17.0f)) & 255u) / 255.0f;
                 return color * (0.8f + 0.35f * h) * (0.85f + 0.2f * dir.y);
             },
             MeshMaterial::Standard,
             [seed](vec3 dir) {
                 // A block split along random planes, so it has flat faces and edges.
                 Rng planes(seed);
                 float d = 1.12f;
                 for (int i = 0; i < 11; ++i) {
                     const float y = planes.range(-0.6f, 1.0f), a = 2.4f * static_cast<float>(i) + planes.range(-0.5f, 0.5f);
                     const vec3 n = glm::normalize(aroundY(a, std::sqrt(std::max(1.0f - y * y, 0.05f)), y));
                     const float facing = glm::dot(dir, n);
                     if (facing > 0.1f) d = std::min(d, planes.range(0.62f, 0.92f) / facing);
                     else planes.next();
                 }
                 return d + 0.02f * std::sin(dir.x * 17.0f) * std::cos(dir.z * 13.0f + dir.y * 9.0f);
             },
             true);
}

// A long leaf folded along its midrib.
void bladeLeaf(MeshBuilder& b, vec3 start, vec3 dirH, float elevation, float length, float droop, float width, int segments, vec3 color) {
    const vec3 side = glm::normalize(glm::cross(vec3(0, 1, 0), dirH));
    auto spine = [&](float t) {
        const float s = length * t;
        return start + dirH * (s * std::cos(elevation)) + vec3(0, s * std::sin(elevation) - droop * s * s, 0);
    };
    auto half = [&](float t) { return width * std::pow(std::sin(kPi * std::clamp(0.08f + 0.92f * t, 0.0f, 1.0f)), 0.6f); };
    for (int i = 0; i < segments; ++i) {
        const float t0 = static_cast<float>(i) / static_cast<float>(segments), t1 = static_cast<float>(i + 1) / static_cast<float>(segments);
        const vec3 p0 = spine(t0), p1 = spine(t1), fold{0, 0.25f, 0};
        const vec3 c = jitterColor(b.rng(), color * (0.85f + 0.3f * t0), 0.06f);
        for (float s : {-1.0f, 1.0f}) {
            const vec3 a0 = p0 + (side * s + fold) * half(t0), a1 = p1 + (side * s + fold) * half(t1);
            b.flatTri(p0, a0, a1, c, MeshMaterial::Foliage, vec3(0, 0.5f, 0));
            b.flatTri(p0, a1, p1, c, MeshMaterial::Foliage, vec3(0, 0.5f, 0));
        }
    }
}

// Rounded mass of leaves. Close up it is a dark core inside a shell of leaf-sized
// cards whose normals follow the mass, so it shades softly but has a ragged edge.
struct Leafage {
    int cards = 120;
    float size = 1.0f;     // of the cards
    float shadow = 1.0f;   // how much darker the inside is
    float core = 0.8f;     // of the solid ball under the cards
};
void leafCluster(MeshBuilder& b, int lod, vec3 centre, vec3 radii, vec3 leaf, float shade, Leafage style = {}) {
    const uint32_t seed = b.rng().next();
    auto ragged = [seed](vec3 d) {
        const uint32_t h = hash32(seed ^ static_cast<uint32_t>((d.x + 2.0f) * 97.0f + (d.y + 2.0f) * 57.0f + (d.z + 2.0f) * 13.0f));
        return 0.85f + 0.3f * static_cast<float>(h & 255u) / 255.0f;
    };
    const float core = lod == 0 ? style.core : 1.08f;
    b.sphere(centre, radii * core, lod == 0 ? 1 : 0,
             [&](vec3 d) { return leaf * shade * glm::mix(1.0f, (0.62f + 0.38f * d.y) * (lod == 0 ? 0.75f : 1.0f), style.shadow); }, MeshMaterial::Foliage, ragged);
    if (lod > 0) return;
    const int kCards = style.cards;
    for (int i = 0; i < kCards; ++i) {
        // Fibonacci sphere: evenly spread, never clumped.
        const float y = 1.0f - 2.0f * (static_cast<float>(i) + 0.5f) / static_cast<float>(kCards);
        const float a = 2.39996f * static_cast<float>(i) + static_cast<float>(seed & 63u);
        const vec3 d{std::sqrt(1.0f - y * y) * std::cos(a), y, std::sqrt(1.0f - y * y) * std::sin(a)};
        const vec3 p = centre + d * radii * b.rng().range(style.core, 1.1f);
        const vec3 n = glm::normalize(d + vec3(0, 0.25f, 0));
        const vec3 u = glm::normalize(anyPerpendicular(d) + d * b.rng().range(-0.7f, 0.7f));
        const vec3 v = glm::normalize(glm::cross(d, u) + d * b.rng().range(-0.5f, 0.5f));
        const float size = b.rng().range(0.10f, 0.17f) * (radii.x + radii.y) * 0.8f * style.size;
        const vec3 c = jitterColor(b.rng(), leaf * shade * glm::mix(1.0f, 0.75f + 0.35f * d.y, style.shadow), 0.18f * style.shadow + 0.06f * (1.0f - style.shadow));
        const uint32_t i0 = b.vertex(p - u * size, n, c * 0.85f, MeshMaterial::Foliage);
        const uint32_t i1 = b.vertex(p - v * size * 0.55f, n, c, MeshMaterial::Foliage);
        const uint32_t i2 = b.vertex(p + u * size, n, c * 1.1f, MeshMaterial::Foliage);
        const uint32_t i3 = b.vertex(p + v * size * 0.55f, n, c, MeshMaterial::Foliage);
        b.quad(i0, i1, i2, i3);
    }
}

void buildBush(MeshBuilder& b, int lod, int clusters, vec3 green) {
    for (int i = 0; i < clusters; ++i) {
        const float r = b.rng().range(0.42f, 0.62f) * (i == 0 ? 1.2f : 1.0f);
        const vec3 c = aroundY(2.4f * static_cast<float>(i) + b.rng().range(-0.4f, 0.4f), i == 0 ? 0.0f : b.rng().range(0.4f, 0.75f), r * 0.75f);
        leafCluster(b, lod, c, vec3(r, r * 0.9f, r), jitterColor(b.rng(), green, 0.15f), 0.95f);
    }
    for (int i = 0; i < 14 && lod == 0; ++i) { // stray shoots break up the outline
        const float a = 2.4f * static_cast<float>(i), r = b.rng().range(0.2f, 0.7f);
        bladeLeaf(b, aroundY(a, r, 0.5f), aroundY(a), b.rng().range(0.7f, 1.3f), b.rng().range(0.5f, 0.85f), 0.35f, 0.05f, 3, green * 1.25f);
    }
    b.setSway(0, [](vec3 p) { return std::max(p.y, 0.0f) * 0.25f; });
}

struct Broadleaf {
    float height = 9.0f;      // to the top of the crown
    float trunkRadius = 0.25f;
    float crownBase = 0.35f;  // fraction of the height where the crown starts
    float crownRadius = 3.0f;
    int clusters = 10;
    float clusterSize = 1.5f;
    float flatness = 0.8f;    // vertical / horizontal size of the clusters
    vec3 bark{0.20f, 0.15f, 0.10f};
    vec3 leaf{0.10f, 0.22f, 0.05f};
    float lean = 0.0f;
    bool birchBark = false;
    vec3 tips{-1.0f};         // colour of the top of the crown, if it is another one
    float inside = 0.70f;     // how dark the lowest leaves are
    Leafage leafage{};
};

void buildBroadleaf(MeshBuilder& b, int lod, const Broadleaf& t) {
    const float base = t.height * t.crownBase, crownH = t.height - base;
    auto trunkAt = [&](float y) {
        const float k = y / t.height;
        return vec3(t.lean * y * k + 0.12f * std::sin(k * 7.0f) * t.trunkRadius * 4.0f, y, 0.1f * std::sin(k * 5.0f + 1.0f));
    };
    // Crown layout first: identical for every level of detail, so nothing jumps when they switch.
    std::vector<vec3> centres;
    std::vector<float> sizes;
    for (int i = 0; i < t.clusters; ++i) {
        const float k = (static_cast<float>(i) + 0.5f) / static_cast<float>(t.clusters);
        const float y = base + crownH * (0.18f + 0.68f * k);
        const float bulge = std::sin(kPi * std::min(0.22f + 0.72f * k, 1.0f)); // widest below the middle
        const float r = (t.crownRadius - t.clusterSize * 0.55f) * bulge * b.rng().range(0.75f, 1.05f);
        centres.push_back(trunkAt(y) + aroundY(2.39996f * static_cast<float>(i) + b.rng().range(-0.3f, 0.3f), r));
        sizes.push_back(t.clusterSize * b.rng().range(0.8f, 1.15f) * (1.0f - 0.25f * k));
    }

    std::vector<vec3> spine;
    std::vector<float> radius;
    const int rings = lod == 0 ? 7 : lod == 1 ? 3 : 1;
    for (int i = 0; i <= rings; ++i) {
        const float k = static_cast<float>(i) / static_cast<float>(rings);
        spine.push_back(trunkAt(t.height * 0.82f * k) - vec3(0, i == 0 ? 0.3f : 0.0f, 0));
        radius.push_back(t.trunkRadius * (i == 0 && lod == 0 ? 1.45f : 1.0f - 0.75f * k));
    }
    b.tube(spine, radius, lod == 0 ? 8 : lod == 1 ? 5 : 3,
           [&](int r, int s) {
               if (t.birchBark) return (r * 5 + s * 3) % 7 == 0 ? vec3(0.08f) : t.bark;
               return t.bark * ((r + s) % 2 ? 0.88f : 1.08f);
           },
           MeshMaterial::Standard, false);
    if (lod == 0)
        for (int i = 0; i < t.clusters; ++i) {
            const vec3 c = centres[static_cast<size_t>(i)];
            const vec3 from = trunkAt(std::max(base * 0.8f, c.y - 0.35f * glm::length(vec3(c.x, 0, c.z)) - 0.4f));
            const float r = t.trunkRadius * 0.32f;
            b.tube({from, glm::mix(from, c, 0.55f) - vec3(0, 0.12f, 0), c}, {r, r * 0.7f, r * 0.3f}, 4,
                   [&](int, int) { return t.birchBark ? t.bark * 0.6f : t.bark; }, MeshMaterial::Standard, false);
        }

    const int step = lod == 2 ? 3 : 1; // far away: every third cluster, larger
    for (int i = 0; i < t.clusters; i += step) {
        const auto k = static_cast<size_t>(i);
        const float s = sizes[k] * (lod == 2 ? 1.75f : 1.0f);
        const float up = (centres[k].y - base) / crownH, shade = t.inside + (1.15f - t.inside) * up; // darker towards the inside
        const vec3 leaf = t.tips.x < 0.0f ? t.leaf : glm::mix(t.leaf, t.tips, std::clamp(1.25f * up - 0.1f + 0.35f * static_cast<float>(i % 3 == 0), 0.0f, 1.0f));
        leafCluster(b, lod, centres[k], vec3(s, s * t.flatness, s), jitterColor(b.rng(), leaf, 0.12f), shade, t.leafage);
    }
    b.setSway(0, [&](vec3 p) { return 1.1f * std::pow(std::max(p.y, 0.0f) / t.height, 1.7f) + 0.06f * glm::length(vec3(p.x, 0, p.z)); });
}

// Spruce / fir: whorls of drooping boughs around a straight trunk.
void buildConifer(MeshBuilder& b, int lod, float height, float width, int tiers, vec3 needles, float skirt) {
    const vec3 bark{0.17f, 0.11f, 0.07f};
    b.tube({{0, -0.3f, 0}, {0, height * 0.5f, 0}, {0, height * 0.96f, 0}}, {height * 0.022f, height * 0.013f, 0.02f},
           lod == 0 ? 7 : 3, [&](int, int s) { return bark * (s % 2 ? 0.85f : 1.1f); }, MeshMaterial::Standard, false);
    const int n = lod == 0 ? tiers : lod == 1 ? (tiers + 1) / 2 : 3;
    for (int i = 0; i < n; ++i) {
        const float k = static_cast<float>(i) / static_cast<float>(n);
        const float y = height * (skirt + (1.0f - skirt) * k);
        const float r = width * std::pow(1.0f - k, 0.85f) * (0.9f + 0.1f * std::sin(static_cast<float>(i) * 2.7f)) + 0.12f;
        const float drop = r * 0.42f, rise = height * (1.0f - skirt) / static_cast<float>(n) * 1.5f;
        const vec3 c = needles * (0.72f + 0.5f * k);
        const vec3 apex{0, std::min(y + rise, height * 1.02f), 0};
        if (lod > 0) {
            b.cone({0, y - drop * 0.6f, 0}, apex, r * 0.92f, lod == 1 ? 7 : 5, c, MeshMaterial::Foliage);
            continue;
        }
        b.cone({0, y, 0}, apex, r * 0.55f, 7, c * 0.55f, MeshMaterial::Foliage);
        const int boughs = std::max(7, static_cast<int>(14.0f * (1.0f - 0.5f * k)));
        for (int j = 0; j < boughs; ++j) {
            const float a = 2.0f * kPi * (static_cast<float>(j) + b.rng().range(-0.2f, 0.2f)) / static_cast<float>(boughs) +
                            static_cast<float>(i) * 0.7f;
            const float len = r * b.rng().range(0.85f, 1.12f), half = kPi / static_cast<float>(boughs) * 1.25f;
            const vec3 root{0, y + rise * 0.45f, 0};
            const vec3 mid = aroundY(a, len * 0.55f, y + rise * 0.08f), tip = aroundY(a, len, y - drop * b.rng().range(0.8f, 1.2f));
            const vec3 l = aroundY(a - half, len * 0.72f, y - drop * 0.75f), q = aroundY(a + half, len * 0.72f, y - drop * 0.75f);
            const vec3 cc = jitterColor(b.rng(), c, 0.15f), up{0, 0.5f, 0};
            b.flatTri(root, mid, l, cc * 0.85f, MeshMaterial::Foliage, up);
            b.flatTri(root, q, mid, cc * 0.85f, MeshMaterial::Foliage, up);
            b.flatTri(mid, tip, l, cc, MeshMaterial::Foliage, up);
            b.flatTri(mid, q, tip, cc, MeshMaterial::Foliage, up);
        }
    }
    b.setSway(0, [&](vec3 p) { return 0.9f * std::pow(std::max(p.y, 0.0f) / height, 2.0f); });
}

// Thin ribbons growing straight up: reeds, kelp, sea grass, tall grass.
void ribbons(MeshBuilder& b, int count, float spread, Range height, float width, float wave, int segments, vec3 low, vec3 high) {
    for (int i = 0; i < count; ++i) {
        const float a = b.rng().range(0.0f, 2.0f * kPi), h = b.rng().range(height.min, height.max), phase = b.rng().range(0.0f, 6.0f);
        const vec3 root = aroundY(a, spread * std::sqrt(b.rng().uniform()));
        const vec3 side = aroundY(b.rng().range(0.0f, 2.0f * kPi)), lean = aroundY(a, b.rng().range(0.0f, 0.22f));
        const vec3 n = glm::normalize(vec3(-side.z, 0.8f, side.x)), tint = jitterColor(b.rng(), vec3(1.0f), 0.2f);
        uint32_t prev = 0;
        for (int s = 0; s <= segments; ++s) {
            const float t = static_cast<float>(s) / static_cast<float>(segments);
            const vec3 p = root + vec3(0, h * t, 0) + lean * (h * t * t) + aroundY(phase, wave * std::sin(t * 7.0f + phase));
            const float w = width * (t < 0.98f ? 1.0f - 0.55f * t : 0.05f);
            const uint32_t v = b.vertex(p - side * w, n, glm::mix(low, high * tint, t), MeshMaterial::Foliage);
            b.vertex(p + side * w, n, glm::mix(low, high * tint, t), MeshMaterial::Foliage);
            if (s > 0) b.quad(prev, prev + 1, v + 1, v);
            prev = v;
        }
    }
}

const vec3 kDeadWood{0.33f, 0.29f, 0.24f};

void branchTube(MeshBuilder& b, const std::vector<vec3>& spine, float r0, float r1, int segments, vec3 color) {
    std::vector<float> radius;
    for (size_t i = 0; i < spine.size(); ++i)
        radius.push_back(glm::mix(r0, r1, static_cast<float>(i) / static_cast<float>(spine.size() - 1)));
    b.tube(spine, radius, segments, [&](int, int s) { return color * (s % 2 ? 0.86f : 1.08f); }, MeshMaterial::Standard);
}

} // namespace

void meshPalm(MeshBuilder& b, int lod, int variant) {
    if (variant == 0) buildPalm(b, lod, 7.5f, 0.35f, 9, 3.3f);
    else if (variant == 1) buildPalm(b, lod, 6.4f, 0.9f, 8, 3.0f);
    else buildPalm(b, lod, 9.0f, 0.2f, 10, 3.6f);
}
void meshJungleTree(MeshBuilder& b, int lod, int variant) {
    Broadleaf t;
    t.bark = {0.27f, 0.22f, 0.16f};
    if (variant == 0) { // kapok: tall, bare trunk under an umbrella of leaves
        t.height = 15.0f; t.trunkRadius = 0.42f; t.crownBase = 0.62f; t.crownRadius = 5.2f;
        t.clusters = 12; t.clusterSize = 2.1f; t.flatness = 0.55f; t.leaf = {0.07f, 0.20f, 0.04f};
    } else { // rounder understorey tree
        t.height = 9.5f; t.trunkRadius = 0.26f; t.crownBase = 0.35f; t.crownRadius = 3.4f;
        t.clusters = 11; t.clusterSize = 1.6f; t.leaf = {0.10f, 0.25f, 0.05f}; t.lean = 0.12f;
    }
    buildBroadleaf(b, lod, t);
    if (variant == 0 && lod < 2)
        for (int i = 0; i < 5; ++i) { // buttress roots
            const vec3 d = aroundY(static_cast<float>(i) * 1.2566f + 0.3f), s{-d.z, 0, d.x};
            const vec3 foot = d * 1.5f - vec3(0, 0.3f, 0), top = d * 0.25f + vec3(0, 2.4f, 0), in = d * 0.2f - vec3(0, 0.3f, 0);
            b.flatTri(foot, top, in + s * 0.16f, t.bark * 0.95f, MeshMaterial::Standard);
            b.flatTri(top, foot, in - s * 0.16f, t.bark * 0.85f, MeshMaterial::Standard);
        }
}
void meshMangrove(MeshBuilder& b, int lod) {
    Broadleaf t;
    t.height = 5.2f; t.trunkRadius = 0.15f; t.crownBase = 0.42f; t.crownRadius = 2.5f;
    t.clusters = 9; t.clusterSize = 1.15f; t.flatness = 0.65f;
    t.bark = {0.24f, 0.18f, 0.13f}; t.leaf = {0.12f, 0.24f, 0.07f};
    buildBroadleaf(b, lod, t);
    for (int i = 0; i < (lod == 0 ? 9 : lod == 1 ? 5 : 0); ++i) { // stilt roots arching into the water
        const float a = static_cast<float>(i) * 2.4f, r = b.rng().range(0.8f, 1.5f);
        branchTube(b, {{0, b.rng().range(1.0f, 1.8f), 0}, aroundY(a, r * 0.6f, 0.75f), aroundY(a, r, -1.2f)}, 0.06f, 0.04f, 4, t.bark);
    }
}
void meshBanana(MeshBuilder& b, int lod) {
    branchTube(b, {{0, -0.1f, 0}, {0.05f, 1.0f, 0}, {0.1f, 1.9f, 0}}, 0.17f, 0.1f, lod == 0 ? 7 : 4, {0.25f, 0.28f, 0.10f});
    for (int i = 0; i < 9; ++i)
        bladeLeaf(b, {0.1f, 1.85f, 0}, aroundY(static_cast<float>(i) * 2.4f), b.rng().range(0.5f, 1.15f), b.rng().range(1.7f, 2.4f), 0.24f,
                  0.32f, lod == 0 ? 7 : 3, {0.15f, 0.33f, 0.06f});
    b.setSway(0, [](vec3 p) { return std::max(p.y - 0.5f, 0.0f) * 0.4f + glm::length(vec3(p.x, 0, p.z)) * 0.2f; });
}
void meshBamboo(MeshBuilder& b, int lod) {
    const int culms = lod == 0 ? 13 : 8;
    for (int i = 0; i < culms; ++i) {
        const float a = static_cast<float>(i) * 2.4f, h = b.rng().range(5.0f, 8.0f);
        const vec3 root = aroundY(a, 0.12f * std::sqrt(static_cast<float>(i)) * 1.7f), lean = aroundY(a, 0.16f * h);
        std::vector<vec3> spine;
        for (int s = 0; s <= 5; ++s) {
            const float t = static_cast<float>(s) / 5.0f;
            spine.push_back(root + vec3(0, h * t - 0.1f, 0) + lean * (t * t));
        }
        std::vector<float> radius(6, 0.05f);
        radius[5] = 0.012f;
        b.tube(spine, radius, lod == 0 ? 5 : 3, [](int r, int) { return r % 2 ? vec3(0.30f, 0.36f, 0.10f) : vec3(0.42f, 0.44f, 0.16f); },
               MeshMaterial::Standard, false);
        for (int l = 0; l < (lod == 0 ? 11 : 5); ++l) {
            const vec3 at = glm::mix(spine[3], spine[5], b.rng().uniform());
            bladeLeaf(b, at, aroundY(b.rng().range(0.0f, 6.28f)), b.rng().range(-0.2f, 0.7f), b.rng().range(0.6f, 1.0f), 0.5f,
                      lod == 0 ? 0.09f : 0.17f, 2, {0.17f, 0.31f, 0.07f});
        }
    }
    b.setSway(0, [](vec3 p) { return 1.6f * std::pow(std::max(p.y, 0.0f) / 7.0f, 2.0f); });
}
void meshOak(MeshBuilder& b, int lod, int variant) {
    Broadleaf t;
    t.bark = {0.19f, 0.15f, 0.11f};
    if (variant == 0) {
        t.height = 11.0f; t.trunkRadius = 0.42f; t.crownBase = 0.28f; t.crownRadius = 4.8f;
        t.clusters = 14; t.clusterSize = 2.0f; t.leaf = {0.09f, 0.18f, 0.04f};
    } else { // beech: taller and denser
        t.height = 13.5f; t.trunkRadius = 0.34f; t.crownBase = 0.33f; t.crownRadius = 3.9f;
        t.clusters = 13; t.clusterSize = 1.9f; t.flatness = 0.9f; t.leaf = {0.13f, 0.24f, 0.05f}; t.bark = {0.30f, 0.29f, 0.26f};
    }
    buildBroadleaf(b, lod, t);
}
void meshBirch(MeshBuilder& b, int lod) {
    Broadleaf t;
    t.height = 10.0f; t.trunkRadius = 0.14f; t.crownBase = 0.32f; t.crownRadius = 2.0f;
    t.clusters = 11; t.clusterSize = 1.05f; t.flatness = 1.05f; t.birchBark = true;
    t.bark = {0.68f, 0.66f, 0.61f}; t.leaf = {0.22f, 0.33f, 0.08f}; t.lean = 0.06f;
    buildBroadleaf(b, lod, t);
}
void meshMaple(MeshBuilder& b, int lod) {
    Broadleaf t;
    t.height = 9.0f; t.trunkRadius = 0.25f; t.crownBase = 0.3f; t.crownRadius = 3.4f;
    t.clusters = 12; t.clusterSize = 1.6f; t.leaf = {0.46f, 0.17f, 0.03f};
    buildBroadleaf(b, lod, t);
}
void meshCherryTree(MeshBuilder& b, int lod) { // in blossom all year round
    Broadleaf t;
    t.height = 7.4f; t.trunkRadius = 0.28f; t.crownBase = 0.32f; t.crownRadius = 4.3f;
    t.clusters = 15; t.clusterSize = 1.45f; t.flatness = 0.60f; t.lean = 0.10f;
    t.bark = {0.125f, 0.082f, 0.070f}; t.leaf = {0.92f, 0.46f, 0.55f}; t.tips = {0.97f, 0.72f, 0.75f};
    t.inside = 0.86f; t.leafage = {.cards = 300, .size = 0.62f, .shadow = 0.45f, .core = 0.34f};
    buildBroadleaf(b, lod, t);
}
void meshWeepingCherry(MeshBuilder& b, int lod) { // blossom on long hanging strands
    const vec3 bark{0.125f, 0.085f, 0.072f}, pink{0.88f, 0.42f, 0.56f}, pale{0.95f, 0.72f, 0.78f};
    constexpr float kTop = 5.6f;
    branchTube(b, {{0, -0.3f, 0}, {0.10f, 1.4f, 0.05f}, {-0.12f, 3.0f, 0.0f}, {0.05f, 4.5f, 0.08f}, {0, kTop - 0.3f, 0}}, 0.30f, 0.09f, lod == 0 ? 9 : 4, bark);
    const int boughs = lod == 2 ? 6 : 9;
    for (int i = 0; i < boughs; ++i) {
        const float a = 2.39996f * static_cast<float>(i), reach = 1.5f + 1.5f * static_cast<float>((i * 5) % 9) / 8.0f, high = kTop + 0.35f - 0.28f * reach;
        if (lod == 0) branchTube(b, {{0, 3.0f + 0.16f * static_cast<float>(i), 0}, aroundY(a, 0.55f * reach, high), aroundY(a, reach, high - 0.35f)}, 0.085f, 0.03f, 5, bark);
        const vec3 leaf = glm::mix(pink, pale, 0.25f + 0.5f * static_cast<float>(i % 3) / 2.0f);
        const float size = lod == 2 ? 1.45f : 1.0f;
        leafCluster(b, lod, aroundY(a, 0.72f * reach, high), vec3(0.95f, 0.55f, 0.95f) * size, leaf, 1.0f, {.cards = 130, .size = 0.72f, .shadow = 0.5f, .core = 0.34f});
    }
    const int strands = lod == 0 ? 78 : lod == 1 ? 40 : 14;
    for (int i = 0; i < strands; ++i) {
        const float a = 2.39996f * static_cast<float>(i) + b.rng().range(-0.2f, 0.2f), r = b.rng().range(1.3f, 3.3f), high = kTop + 0.25f - 0.33f * r, low = std::max(b.rng().range(0.9f, 2.6f), 0.7f);
        const vec3 side = aroundY(a + 0.5f * kPi + b.rng().range(-0.7f, 0.7f)), out = aroundY(a), root = out * r;
        auto at = [&](float t) { return root + vec3(0, glm::mix(high, low, t), 0) + out * (0.55f * std::sin(0.5f * kPi * t)); };
        const vec3 leaf = glm::mix(pale, pink, b.rng().uniform());
        if (lod > 0) { // a ribbon will do
            const float w = lod == 1 ? 0.13f : 0.42f;
            const vec3 n = glm::normalize(out + vec3(0, 0.6f, 0));
            const uint32_t v = b.vertex(at(0) - side * w, n, leaf, MeshMaterial::Foliage);
            b.vertex(at(0) + side * w, n, leaf, MeshMaterial::Foliage), b.vertex(at(1) + side * (0.5f * w), n, leaf * 0.95f, MeshMaterial::Foliage), b.vertex(at(1) - side * (0.5f * w), n, leaf * 0.95f, MeshMaterial::Foliage);
            b.quad(v, v + 1, v + 2, v + 3);
            continue;
        }
        const int n = static_cast<int>((high - low) / 0.17f);
        for (int k = 0; k < n; ++k) {
            const float t = (static_cast<float>(k) + 0.5f) / static_cast<float>(n), turn = b.rng().range(0.0f, 2.0f * kPi), size = b.rng().range(0.075f, 0.125f) * (1.15f - 0.5f * t);
            const vec3 u = aroundY(turn, 1.0f, 0.3f), w = aroundY(turn + 1.4f, 0.45f, -0.85f), p = at(t) + aroundY(turn, 0.05f), nn = glm::normalize(out + vec3(0, 0.5f, 0));
            const vec3 c = jitterColor(b.rng(), leaf, 0.08f);
            const uint32_t v = b.vertex(p - u * size, nn, c, MeshMaterial::Foliage);
            b.vertex(p - w * size, nn, c * 0.95f, MeshMaterial::Foliage), b.vertex(p + u * size, nn, c, MeshMaterial::Foliage), b.vertex(p + w * size, nn, c * 0.9f, MeshMaterial::Foliage);
            b.quad(v, v + 1, v + 2, v + 3);
        }
    }
    b.setSway(0, [](vec3 p) { const float r = glm::length(vec3(p.x, 0, p.z)); return 0.35f * std::pow(std::max(p.y, 0.0f) / 6.0f, 1.5f) + (r > 1.4f ? 0.22f * std::max(5.6f - 0.3f * r - p.y, 0.0f) : 0.0f); });
}
void meshRedMaple(MeshBuilder& b, int lod) { // a small Japanese one, in flat layers
    Broadleaf t;
    t.height = 5.0f; t.trunkRadius = 0.15f; t.crownBase = 0.30f; t.crownRadius = 2.9f;
    t.clusters = 12; t.clusterSize = 1.05f; t.flatness = 0.42f; t.lean = 0.12f;
    t.bark = {0.17f, 0.125f, 0.100f}; t.leaf = {0.42f, 0.055f, 0.030f}; t.tips = {0.62f, 0.135f, 0.040f};
    t.inside = 0.78f; t.leafage = {.cards = 170, .size = 0.80f, .shadow = 0.8f, .core = 0.62f};
    buildBroadleaf(b, lod, t);
}
void meshCedar(MeshBuilder& b, int lod) { // straight and tall, red bark, in clouds of dark green
    const float height = 17.0f;
    const vec3 bark{0.235f, 0.115f, 0.070f}, leaf{0.055f, 0.145f, 0.062f};
    branchTube(b, {{0, -0.4f, 0}, {0, 0.8f, 0}, {0, 8.0f, 0}, {0, height * 0.94f, 0}}, 0.40f, 0.05f, lod == 0 ? 9 : lod == 1 ? 5 : 3, bark);
    const int tiers = lod == 2 ? 4 : 11;
    for (int i = 0; i < tiers; ++i) {
        const float k = (static_cast<float>(i) + 0.5f) / static_cast<float>(tiers), y = height * (0.30f + 0.70f * k);
        const float r = 2.35f * std::pow(1.0f - k, 0.72f) * (0.92f + 0.12f * std::sin(2.6f * static_cast<float>(i))) + 0.28f;
        if (lod > 0) { leafCluster(b, lod, {0.12f * std::sin(static_cast<float>(i) * 2.0f), y, 0}, {r, lod == 1 ? 1.25f : 2.4f, r}, leaf, 0.80f + 0.35f * k); continue; }
        const int n = k > 0.8f ? 1 : 3;
        for (int j = 0; j < n; ++j) {
            const float a = 2.0f * kPi * static_cast<float>(j) / static_cast<float>(n) + 1.3f * static_cast<float>(i), size = n == 1 ? r : 0.68f * r;
            leafCluster(b, lod, aroundY(a, n == 1 ? 0.0f : 0.48f * r, y - 0.10f * static_cast<float>(j)), {size, 0.80f, size}, jitterColor(b.rng(), leaf, 0.10f), 0.78f + 0.40f * k, {.cards = 58, .size = 0.80f});
        }
    }
    b.setSway(0, [&](vec3 p) { return 0.8f * std::pow(std::max(p.y, 0.0f) / height, 2.0f); });
}
void meshTallBamboo(MeshBuilder& b, int lod) { // a few culms of a grove, as thick as an arm
    const int culms = lod == 2 ? 3 : 6;
    for (int i = 0; i < culms; ++i) {
        const float a = 2.39996f * static_cast<float>(i) + 0.4f, h = b.rng().range(8.0f, 12.0f), thick = b.rng().range(0.050f, 0.072f) * (lod == 2 ? 1.6f : 1.0f);
        const vec3 root = aroundY(a, 0.42f * std::sqrt(static_cast<float>(i) + 0.3f)), lean = aroundY(a + b.rng().range(-1.0f, 1.0f), b.rng().range(0.4f, 1.5f));
        const vec3 stalk = glm::mix(vec3(0.165f, 0.335f, 0.085f), vec3(0.34f, 0.39f, 0.125f), b.rng().uniform() * 0.8f);
        auto at = [&](float t) { return root + vec3(0, h * t - 0.15f * (1.0f - t), 0) + lean * (t * t * t); };
        if (lod == 0) { // every joint with its ring
            const int joints = static_cast<int>(h / 0.62f);
            std::vector<vec3> spine;
            std::vector<float> radius;
            for (int j = 0; j <= joints; ++j) {
                const float t = static_cast<float>(j) / static_cast<float>(joints), r = thick * (1.0f - 0.80f * t);
                if (j) spine.push_back(at(t - 0.055f / h)), radius.push_back(r);
                spine.push_back(at(t)), radius.push_back(r * 1.20f);
                if (j < joints) spine.push_back(at(t + 0.055f / h)), radius.push_back(r);
            }
            b.tube(spine, radius, 6, [&](int ring, int) { return ring % 3 == 0 ? stalk * vec3(1.7f, 1.45f, 1.9f) : ring % 3 == 1 ? stalk * 0.62f : stalk; }, MeshMaterial::Standard, false, true);
        } else b.tube({at(0.0f), at(0.5f), at(0.98f)}, {thick, 0.7f * thick, 0.2f * thick}, 3, [&](int, int) { return stalk; }, MeshMaterial::Standard, false, true);
        const vec3 green{0.185f, 0.385f, 0.080f};
        const int sprays = lod == 0 ? 15 : lod == 1 ? 9 : 4;
        for (int s = 0; s < sprays; ++s) {
            const float t = 0.42f + 0.58f * (static_cast<float>(s) + 0.7f) / static_cast<float>(sprays), turn = 2.39996f * static_cast<float>(s) + a;
            const float reach = (0.55f + 1.05f * std::sin(kPi * std::min(1.25f * (1.05f - t) + 0.12f, 1.0f))) * b.rng().range(0.75f, 1.1f);
            const vec3 from = at(t), out = aroundY(turn), tip = from + out * reach + vec3(0, 0.22f * reach, 0), light = jitterColor(b.rng(), green * (0.72f + 0.55f * t), 0.12f);
            if (lod == 0) b.tube({from, tip}, {0.012f, 0.004f}, 3, [&](int, int) { return stalk * 0.9f; }, MeshMaterial::Standard, false, true);
            const int leaves = lod == 0 ? 9 : lod == 1 ? 4 : 2;
            for (int l = 0; l < leaves; ++l) { // hanging from the twig, pointed
                const float u = (static_cast<float>(l) + 0.6f) / static_cast<float>(leaves), way = turn + (l % 2 ? 0.9f : -0.9f) + b.rng().range(-0.5f, 0.5f), length = b.rng().range(0.34f, 0.54f) * (lod == 0 ? 1.0f : lod == 1 ? 1.7f : 3.0f), wide = 0.13f * length * (lod ? 1.6f : 1.0f);
                const vec3 p = glm::mix(from, tip, u), d = glm::normalize(aroundY(way, 1.0f, b.rng().range(-0.85f, -0.15f))), q = glm::normalize(glm::cross(d, vec3(0, 1, 0))) * wide, mid = p + d * (0.36f * length) + vec3(0, 0.05f * length, 0);
                const vec3 n = glm::normalize(out * 0.4f + vec3(0, 1, 0)), c = jitterColor(b.rng(), light, 0.16f);
                const uint32_t v = b.vertex(p, n, c * 0.85f, MeshMaterial::Foliage);
                b.vertex(mid + q, n, c, MeshMaterial::Foliage), b.vertex(p + d * length, n, c * 1.2f, MeshMaterial::Foliage), b.vertex(mid - q, n, c, MeshMaterial::Foliage);
                b.quad(v, v + 1, v + 2, v + 3);
            }
        }
    }
    b.setSway(0, [](vec3 p) { return 1.5f * std::pow(std::max(p.y, 0.0f) / 10.0f, 2.0f); });
}
void meshHydrangea(MeshBuilder& b, int lod) { // blue on one side, going over into purple
    buildBush(b, lod, 4, {0.075f, 0.195f, 0.060f});
    const vec3 blue{0.17f, 0.27f, 0.72f}, violet{0.46f, 0.24f, 0.66f}, pale{0.62f, 0.68f, 0.86f};
    const int heads = lod == 0 ? 17 : 11;
    for (int i = 0; i < heads; ++i) {
        const float a = 2.39996f * static_cast<float>(i), y = 0.50f + 0.80f * static_cast<float>(i) / static_cast<float>(heads), r = 1.06f * std::sqrt(std::max(1.0f - std::pow((y - 0.5f) / 0.95f, 2.0f), 0.05f));
        const vec3 at = aroundY(a, r, y), color = glm::mix(glm::mix(blue, violet, 0.5f + 0.5f * std::sin(a)), pale, 0.35f * b.rng().uniform());
        const float size = b.rng().range(0.13f, 0.18f);
        if (lod) { b.sphere(at, {size, 0.8f * size, size}, 0, [&](vec3) { return color; }, MeshMaterial::Foliage); continue; }
        b.sphere(at, vec3(size, 0.8f * size, size) * 0.85f, 1, [&](vec3 d) { return color * (0.62f + 0.2f * d.y); }, MeshMaterial::Foliage);
        for (int k = 0; k < 34; ++k) {
            const float h = 1.0f - 1.6f * (static_cast<float>(k) + 0.5f) / 34.0f, w = 2.39996f * static_cast<float>(k), e = std::sqrt(1.0f - h * h);
            const vec3 d{e * std::cos(w), h, e * std::sin(w)}, u = anyPerpendicular(d), v = glm::cross(d, u), p = at + d * vec3(size, 0.8f * size, size);
            const float s = 0.24f * size;
            const vec3 c = jitterColor(b.rng(), color, 0.16f);
            const uint32_t q = b.vertex(p + u * s, d, c, MeshMaterial::Foliage);
            b.vertex(p + v * s, d, c * 1.1f, MeshMaterial::Foliage), b.vertex(p - u * s, d, c, MeshMaterial::Foliage), b.vertex(p - v * s, d, c * 1.1f, MeshMaterial::Foliage);
            b.quad(q, q + 1, q + 2, q + 3);
        }
    }
    b.setSway(0, [](vec3 p) { return std::max(p.y, 0.0f) * 0.22f; });
}
void meshPine(MeshBuilder& b, int lod) { // Scots pine: bare reddish trunk, flat clouds of needles
    Broadleaf t;
    t.height = 14.0f; t.trunkRadius = 0.27f; t.crownBase = 0.52f; t.crownRadius = 3.2f;
    t.clusters = 10; t.clusterSize = 1.55f; t.flatness = 0.5f;
    t.bark = {0.36f, 0.19f, 0.10f}; t.leaf = {0.06f, 0.15f, 0.07f}; t.lean = 0.05f;
    buildBroadleaf(b, lod, t);
}
void meshSpruce(MeshBuilder& b, int lod, int variant) {
    if (variant == 0) buildConifer(b, lod, 14.0f, 2.9f, 12, {0.045f, 0.125f, 0.055f}, 0.12f);
    else buildConifer(b, lod, 8.0f, 2.3f, 8, {0.07f, 0.165f, 0.06f}, 0.06f);
}
void meshDeadTree(MeshBuilder& b, int lod) {
    branchTube(b, {{0, -0.2f, 0}, {0.1f, 2.0f, 0}, {-0.1f, 4.2f, 0.1f}, {0.2f, 6.0f, 0}}, 0.2f, 0.04f, lod == 0 ? 6 : 4, kDeadWood);
    for (int i = 0; i < (lod == 2 ? 3 : 8); ++i) {
        const float y = 1.9f + 0.5f * static_cast<float>(i), a = static_cast<float>(i) * 2.4f, l = 1.8f - 0.17f * static_cast<float>(i);
        branchTube(b, {{0, y, 0}, aroundY(a, l * 0.6f, y + 0.35f), aroundY(a + 0.3f, l, y + 1.0f)}, 0.07f, 0.015f, 4, kDeadWood);
    }
}
void meshBush(MeshBuilder& b, int lod, int variant) {
    if (variant == 0) buildBush(b, lod, 5, {0.10f, 0.22f, 0.05f});
    else buildBush(b, lod, 4, {0.15f, 0.25f, 0.06f});
}
void meshFlowerBush(MeshBuilder& b, int lod) { // hibiscus / rhododendron
    buildBush(b, lod, 4, {0.08f, 0.20f, 0.05f});
    const vec3 petal[3] = {{0.80f, 0.10f, 0.22f}, {0.85f, 0.35f, 0.55f}, {0.90f, 0.85f, 0.80f}};
    for (int i = 0; i < 34; ++i) {
        const float a = static_cast<float>(i) * 2.4f, y = b.rng().range(0.35f, 1.25f);
        const float r = 1.05f * std::sqrt(std::max(1.0f - std::pow((y - 0.55f) / 0.85f, 2.0f), 0.1f));
        const vec3 p = aroundY(a, r * b.rng().range(0.8f, 1.05f), y);
        b.sphere(p, vec3(0.085f, 0.06f, 0.085f), 0, [&](vec3) { return petal[(i / 5) % 3]; }, MeshMaterial::Foliage);
    }
    b.setSway(0, [](vec3 p) { return std::max(p.y, 0.0f) * 0.25f; });
}
void meshHeather(MeshBuilder& b) {
    ribbons(b, 46, 0.55f, {0.16f, 0.38f}, 0.035f, 0.0f, 2, {0.10f, 0.12f, 0.05f}, {0.42f, 0.16f, 0.40f});
    b.setSway(0, [](vec3 p) { return p.y * 0.8f; });
}
void meshFern(MeshBuilder& b) {
    for (int f = 0; f < 9; ++f) {
        const float a = static_cast<float>(f) / 9.0f * 2.0f * kPi + b.rng().range(-0.3f, 0.3f);
        frond(b, {0, 0.05f, 0}, aroundY(a), b.rng().range(0.6f, 1.0f), b.rng().range(0.8f, 1.1f), 0.7f, 0.18f, 7, {0.08f, 0.22f, 0.04f});
    }
    b.setSway(0, [](vec3 p) { return glm::length(p) * 0.8f; });
}
void meshGrass(MeshBuilder& b, bool flowers) { buildGrass(b, flowers ? 7 : 11, flowers); }
void meshTallGrass(MeshBuilder& b) {
    ribbons(b, 20, 0.35f, {0.6f, 1.15f}, 0.022f, 0.0f, 3, {0.12f, 0.17f, 0.05f}, {0.46f, 0.42f, 0.18f});
    b.setSway(0, [](vec3 p) { return p.y * p.y * 1.2f; });
}
void meshReeds(MeshBuilder& b) {
    ribbons(b, 18, 0.45f, {1.0f, 1.9f}, 0.025f, 0.0f, 3, {0.14f, 0.18f, 0.06f}, {0.34f, 0.38f, 0.14f});
    for (int i = 0; i < 6; ++i) {
        const vec3 p = aroundY(static_cast<float>(i) * 2.4f, b.rng().range(0.05f, 0.4f), b.rng().range(1.4f, 1.8f));
        branchTube(b, {{p.x, 0, p.z}, p}, 0.012f, 0.01f, 3, {0.25f, 0.26f, 0.12f});
        b.sphere(p, {0.035f, 0.14f, 0.035f}, 1, [](vec3) { return vec3(0.20f, 0.11f, 0.05f); }, MeshMaterial::Standard);
    }
    b.setSway(0, [](vec3 p) { return std::max(p.y, 0.0f) * p.y * 0.5f; });
}
void meshAgave(MeshBuilder& b) {
    for (int i = 0; i < 18; ++i)
        bladeLeaf(b, {0, 0.05f, 0}, aroundY(static_cast<float>(i) * 2.4f), 0.35f + 0.055f * static_cast<float>(i), b.rng().range(0.7f, 0.95f),
                  0.08f, 0.085f, 3, {0.20f, 0.31f, 0.20f});
}
void meshMushrooms(MeshBuilder& b) {
    for (int i = 0; i < 6; ++i) {
        const vec3 p = aroundY(static_cast<float>(i) * 2.4f, 0.07f * static_cast<float>(i));
        const float s = b.rng().range(0.6f, 1.3f);
        branchTube(b, {p, p + vec3(0, 0.13f * s, 0)}, 0.022f * s, 0.016f * s, 5, {0.70f, 0.66f, 0.56f});
        b.sphere(p + vec3(0, 0.13f * s, 0), vec3(0.075f, 0.045f, 0.075f) * s, 1,
                 [](vec3 d) { return d.y > 0.0f ? vec3(0.52f, 0.09f, 0.04f) : vec3(0.65f, 0.6f, 0.5f); }, MeshMaterial::Standard);
    }
}
void meshKelp(MeshBuilder& b) {
    ribbons(b, 9, 0.5f, {1.2f, 2.3f}, 0.09f, 0.12f, 8, {0.10f, 0.09f, 0.03f}, {0.24f, 0.21f, 0.05f});
    b.setSway(0, [](vec3 p) { return std::max(p.y, 0.0f) * 1.3f; });
}
void meshSeagrass(MeshBuilder& b) {
    ribbons(b, 26, 0.5f, {0.3f, 0.7f}, 0.02f, 0.03f, 3, {0.05f, 0.11f, 0.04f}, {0.15f, 0.30f, 0.09f});
    b.setSway(0, [](vec3 p) { return std::max(p.y, 0.0f) * 1.8f; });
}
void meshCoral(MeshBuilder& b, int variant, int lod) {
    if (variant == 0) { // staghorn
        const vec3 c{0.75f, 0.35f, 0.22f};
        for (int i = 0; i < 11; ++i) {
            const float a = static_cast<float>(i) * 2.4f, h = b.rng().range(0.35f, 0.75f), r = b.rng().range(0.15f, 0.5f);
            branchTube(b, {{0, 0, 0}, aroundY(a, r * 0.6f, h * 0.5f), aroundY(a + 0.3f, r, h)}, 0.055f, 0.03f, 5, jitterColor(b.rng(), c, 0.2f));
        }
    } else { // brain coral heads; further off (lod 1) a quarter of the triangles
        const int detail = lod > 0 ? 1 : 0;
        auto groove = [](vec3 d) { return std::abs(std::sin(d.x * 8.0f + 2.5f * std::sin(d.z * 6.0f + d.y * 3.0f) + d.y * 4.0f)); };
        for (int i = 0; i < 2; ++i) {
            const float r = 0.42f - 0.14f * static_cast<float>(i);
            const vec3 c = i % 2 ? vec3(0.50f, 0.22f, 0.36f) : vec3(0.58f, 0.44f, 0.18f);
            b.sphere(aroundY(1.9f, i == 0 ? 0.0f : 0.62f, r * 0.25f), vec3(r, r * 0.8f, r), 3 - detail,
                     [&](vec3 d) { return c * (0.35f + 0.75f * groove(d)); }, MeshMaterial::Standard,
                     [&](vec3 d) { return 0.84f + 0.18f * groove(d) + 0.08f * std::sin(d.x * 3.0f + d.z * 4.0f); });
        }
        for (int i = 0; i < 3; ++i) { // table coral: thin ragged plates on a stalk
            const vec3 at = aroundY(3.4f + 1.5f * static_cast<float>(i), 0.6f);
            const float y = 0.22f + 0.14f * static_cast<float>(i), r = 0.36f - 0.05f * static_cast<float>(i);
            branchTube(b, {at, at + vec3(0, y, 0)}, 0.07f, 0.05f, 5, {0.35f, 0.24f, 0.20f});
            b.sphere(at + vec3(0, y, 0), {r, 0.035f, r}, 2 - detail, [](vec3 d) { return vec3(0.62f, 0.36f, 0.24f) * (0.7f + 0.3f * d.y); }, MeshMaterial::Standard,
                     [i](vec3 d) { return 0.85f + 0.22f * std::sin(9.0f * std::atan2(d.z, d.x) + static_cast<float>(i)); });
        }
    }
}
void meshRock(MeshBuilder& b, int variant) {
    if (variant == 0) buildRock(b, {1.0f, 0.65f, 0.9f}, {0.32f, 0.30f, 0.28f});
    else if (variant == 1) buildRock(b, {1.3f, 0.5f, 0.8f}, {0.17f, 0.16f, 0.15f});
    else buildRock(b, {1.9f, 1.7f, 1.6f}, {0.27f, 0.26f, 0.24f});
}
void meshLog(MeshBuilder& b) {
    const vec3 bark{0.19f, 0.14f, 0.09f};
    branchTube(b, {{0, 0.18f, -1.7f}, {0.08f, 0.22f, 0}, {0, 0.18f, 1.6f}}, 0.25f, 0.2f, 8, bark);
    branchTube(b, {{0.05f, 0.3f, 0.4f}, {0.45f, 0.65f, 0.6f}}, 0.06f, 0.03f, 4, bark);
    for (int i = 0; i < 7; ++i) // moss
        b.sphere({b.rng().range(-0.12f, 0.12f), 0.4f, b.rng().range(-1.4f, 1.3f)}, {0.17f, 0.05f, 0.25f}, 1,
                 [](vec3) { return vec3(0.12f, 0.22f, 0.04f); }, MeshMaterial::Standard);
}
void meshStump(MeshBuilder& b) {
    branchTube(b, {{0, -0.1f, 0}, {0, 0.15f, 0}, {0, 0.45f, 0}}, 0.36f, 0.26f, 9, {0.20f, 0.15f, 0.10f});
    b.sphere({0, 0.45f, 0}, {0.24f, 0.02f, 0.24f}, 1, [](vec3) { return vec3(0.52f, 0.38f, 0.22f); }, MeshMaterial::Standard);
}
void meshDriftwood(MeshBuilder& b) {
    branchTube(b, {{0, 0.08f, -1.3f}, {0.15f, 0.16f, -0.3f}, {-0.05f, 0.12f, 0.6f}, {0.25f, 0.3f, 1.3f}}, 0.13f, 0.04f, 6, kDeadWood * 1.35f);
    branchTube(b, {{0.1f, 0.15f, -0.2f}, {0.5f, 0.4f, 0.2f}, {0.65f, 0.75f, 0.3f}}, 0.06f, 0.015f, 5, kDeadWood * 1.35f);
}

} // namespace ocean
