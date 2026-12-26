#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

namespace ocean {

void meshLantern(MeshBuilder& b) {
    const vec3 wood{0.25f, 0.17f, 0.10f}, metal{0.06f, 0.06f, 0.06f}, glass{1.0f, 0.78f, 0.42f};
    b.box({0.0f, 1.05f, 0.0f}, {0.07f, 1.35f, 0.07f}, wood, MeshMaterial::Standard);
    b.box({0.28f, 2.32f, 0.0f}, {0.32f, 0.045f, 0.045f}, wood, MeshMaterial::Standard);
    b.box({0.55f, 2.2f, 0.0f}, {0.012f, 0.1f, 0.012f}, metal, MeshMaterial::Standard);
    b.box({0.55f, 1.93f, 0.0f}, {0.1f, 0.15f, 0.1f}, glass, MeshMaterial::Lamp);
    b.box({0.55f, 1.76f, 0.0f}, {0.13f, 0.025f, 0.13f}, metal, MeshMaterial::Standard);
    b.cone({0.55f, 2.08f, 0.0f}, {0.55f, 2.2f, 0.0f}, 0.15f, 4, metal, MeshMaterial::Standard, true);
}

void meshTorch(MeshBuilder& b) {
    const vec3 bamboo{0.45f, 0.36f, 0.18f}, basket{0.18f, 0.12f, 0.06f};
    std::vector<vec3> spine{{0, -0.3f, 0}, {0, 0.6f, 0}, {0, 1.2f, 0}, {0, 1.65f, 0}};
    b.tube(spine, {0.045f, 0.042f, 0.04f, 0.04f}, 6, [&](int r, int) { return r % 2 ? bamboo * 0.8f : bamboo; },
           MeshMaterial::Standard);
    b.cone({0, 1.82f, 0}, {0, 1.6f, 0}, 0.13f, 7, basket, MeshMaterial::Standard, true);
    const uint32_t flameStart = b.vertexCount();
    b.cone({0, 1.78f, 0}, {0, 2.2f, 0}, 0.09f, 6, {1.0f, 0.55f, 0.15f}, MeshMaterial::Flame, true);
    b.cone({0.02f, 1.78f, 0.01f}, {0.0f, 2.05f, 0.0f}, 0.06f, 5, {1.0f, 0.85f, 0.4f}, MeshMaterial::Flame, true);
    b.setSway(flameStart, [](vec3 p) { return std::max(p.y - 1.78f, 0.0f) / 0.42f; });
}

void meshHut(MeshBuilder& b) {
    const vec3 wood{0.36f, 0.25f, 0.14f}, darkWood{0.2f, 0.13f, 0.07f}, thatch{0.48f, 0.38f, 0.2f};
    const vec3 window{1.0f, 0.72f, 0.38f};
    // Stilts and floor
    for (float x : {-1.2f, 1.2f})
        for (float z : {-1.2f, 1.2f}) b.box({x, -0.2f, z}, {0.09f, 0.75f, 0.09f}, darkWood, MeshMaterial::Standard);
    b.box({0.0f, 0.5f, 0.0f}, {1.45f, 0.08f, 1.45f}, darkWood, MeshMaterial::Standard);
    // Walls (door gap at +Z, windows on +-X)
    const float wy = 1.45f, wh = 0.87f;
    b.box({0.0f, wy, -1.3f}, {1.3f, wh, 0.06f}, wood, MeshMaterial::Standard);
    b.box({-1.3f, wy, 0.0f}, {0.06f, wh, 1.3f}, wood, MeshMaterial::Standard);
    b.box({1.3f, wy, 0.0f}, {0.06f, wh, 1.3f}, wood, MeshMaterial::Standard);
    b.box({-0.85f, wy, 1.3f}, {0.45f, wh, 0.06f}, wood, MeshMaterial::Standard);
    b.box({0.85f, wy, 1.3f}, {0.45f, wh, 0.06f}, wood, MeshMaterial::Standard);
    b.box({0.0f, 2.1f, 1.3f}, {0.4f, 0.22f, 0.06f}, wood, MeshMaterial::Standard);
    // Warm interior glow seen through the door, and windows.
    b.box({0.0f, 1.25f, 1.15f}, {0.38f, 0.65f, 0.01f}, window * 0.6f, MeshMaterial::Lamp);
    b.box({-1.37f, 1.55f, 0.0f}, {0.01f, 0.22f, 0.3f}, window, MeshMaterial::Lamp);
    b.box({1.37f, 1.55f, 0.0f}, {0.01f, 0.22f, 0.3f}, window, MeshMaterial::Lamp);
    // Thatched pyramid roof with overhang
    const vec3 apex{0.0f, 3.7f, 0.0f};
    const float r = 1.95f, y = 2.15f;
    const vec3 c[4] = {{-r, y, -r}, {r, y, -r}, {r, y, r}, {-r, y, r}};
    for (int i = 0; i < 4; ++i) {
        b.flatTri(c[i], apex, c[(i + 1) % 4], thatch * (i % 2 ? 0.9f : 1.0f), MeshMaterial::Standard);
        b.flatTri(c[(i + 1) % 4], apex - vec3(0, 0.12f, 0), c[i], thatch * 0.5f, MeshMaterial::Standard); // underside
    }
    // Steps
    b.box({0.0f, 0.25f, 1.75f}, {0.35f, 0.05f, 0.18f}, darkWood, MeshMaterial::Standard);
}

void meshCampfire(MeshBuilder& b) {
    for (int i = 0; i < 9; ++i) {
        const float a = static_cast<float>(i) / 9.0f * 2.0f * kPi;
        b.sphere({std::cos(a) * 0.6f, 0.05f, std::sin(a) * 0.6f}, vec3(0.16f, 0.12f, 0.14f), 1,
                 [](vec3) { return vec3(0.25f, 0.24f, 0.22f); }, MeshMaterial::Standard, nullptr, true);
    }
    for (int i = 0; i < 4; ++i) {
        const float a = static_cast<float>(i) / 4.0f * 2.0f * kPi + 0.4f;
        const vec3 base{std::cos(a) * 0.42f, 0.0f, std::sin(a) * 0.42f};
        b.tube({base, base * 0.5f + vec3(0, 0.3f, 0), vec3(0, 0.55f, 0)}, {0.06f, 0.055f, 0.04f}, 5,
               [](int, int) { return vec3(0.17f, 0.10f, 0.05f); }, MeshMaterial::Standard);
    }
    const uint32_t flameStart = b.vertexCount();
    b.cone({0, 0.08f, 0}, {0, 1.0f, 0}, 0.3f, 7, {1.0f, 0.45f, 0.1f}, MeshMaterial::Flame, true);
    b.cone({0.1f, 0.08f, 0.05f}, {0.05f, 0.75f, 0.02f}, 0.18f, 6, {1.0f, 0.75f, 0.3f}, MeshMaterial::Flame, true);
    b.cone({-0.1f, 0.08f, -0.06f}, {-0.05f, 0.65f, -0.02f}, 0.16f, 6, {1.0f, 0.6f, 0.2f}, MeshMaterial::Flame, true);
    b.setSway(flameStart, [](vec3 p) { return std::max(p.y - 0.08f, 0.0f); });
    b.box({0, 0.03f, 0}, {0.35f, 0.02f, 0.35f}, {1.0f, 0.3f, 0.05f}, MeshMaterial::Flame); // embers
}

void meshRowboat(MeshBuilder& b) {
    const vec3 hull{0.42f, 0.16f, 0.09f}, stripe{0.9f, 0.85f, 0.75f}, inside{0.32f, 0.22f, 0.13f};
    constexpr int kSections = 9;
    std::vector<std::array<vec3, 5>> sections;
    for (int i = 0; i < kSections; ++i) {
        const float t = static_cast<float>(i) / (kSections - 1) * 2.0f - 1.0f; // -1..1 along Z
        const float w = 0.62f * std::sqrt(std::max(1.0f - t * t, 0.0f)) + 0.02f;
        const float depth = 0.32f * (1.0f - 0.4f * t * t);
        const float z = t * 1.7f;
        const float rim = 0.45f + 0.12f * t * t;
        sections.push_back({vec3(-w, rim, z), vec3(-w * 0.85f, rim - depth * 0.7f, z), vec3(0, rim - depth - 0.1f, z),
                            vec3(w * 0.85f, rim - depth * 0.7f, z), vec3(w, rim, z)});
    }
    for (int i = 0; i + 1 < kSections; ++i)
        for (int k = 0; k < 4; ++k) {
            const vec3 a = sections[i][k], bb = sections[i][k + 1], c = sections[i + 1][k + 1], d = sections[i + 1][k];
            const vec3 col = (k == 0 || k == 3) ? hull : hull * 0.8f;
            b.flatQuad(a, d, c, bb, col, MeshMaterial::Standard);
            b.flatQuad(a + vec3(0, 0, 0) * 0.0f, bb, c, d, inside, MeshMaterial::Standard);
        }
    for (int i = 0; i + 1 < kSections; ++i) // painted rim stripes
        for (int s : {0, 4}) {
            const vec3 a = sections[i][s], c = sections[i + 1][s];
            b.flatQuad(a, c, c + vec3(0, 0.04f, 0), a + vec3(0, 0.04f, 0), stripe, MeshMaterial::Standard);
        }
    b.box({0, 0.3f, 0.45f}, {0.5f, 0.025f, 0.12f}, inside * 1.2f, MeshMaterial::Standard);
    b.box({0, 0.3f, -0.55f}, {0.45f, 0.025f, 0.12f}, inside * 1.2f, MeshMaterial::Standard);
    b.box({0.25f, 0.36f, 0.0f}, {0.03f, 0.02f, 1.2f}, inside, MeshMaterial::Standard, {0.2f, 0.0f, 1.0f}, {0, 1, 0});
}

namespace {

// Gable roof with its ridge along X. (hx, hz) = half size including the overhang.
void gableRoof(MeshBuilder& b, vec3 eaves, float hx, float hz, float rise, vec3 color, float thickness) {
    const vec3 r0 = eaves + vec3(-hx, rise, 0), r1 = eaves + vec3(hx, rise, 0);
    constexpr int kCourses = 5; // overlapping rows of shingles or thatch
    for (float s : {-1.0f, 1.0f})
        for (int i = 0; i < kCourses; ++i) {
            const float t0 = static_cast<float>(i) / kCourses, t1 = static_cast<float>(i + 1) / kCourses;
            const vec3 low{0, rise * t0, s * hz * (1.0f - t0)}, high{0, rise * t1, s * hz * (1.0f - t1)};
            const vec3 lift{0, thickness, 0};
            const vec3 a = eaves + vec3(-hx, 0, 0) + low + lift * 1.6f, c = eaves + vec3(hx, 0, 0) + low + lift * 1.6f;
            const vec3 d = eaves + vec3(hx, 0, 0) + high + lift, e = eaves + vec3(-hx, 0, 0) + high + lift;
            const vec3 col = color * (i % 2 ? 0.88f : 1.05f);
            if (s > 0) b.flatQuad(a, c, d, e, col, MeshMaterial::Standard);
            else b.flatQuad(c, a, e, d, col, MeshMaterial::Standard);
            if (s > 0) b.flatQuad(a - lift, c - lift, c, a, col * 0.6f, MeshMaterial::Standard);
            else b.flatQuad(c - lift, a - lift, a, c, col * 0.6f, MeshMaterial::Standard);
        }
    b.box((r0 + r1) * 0.5f + vec3(0, thickness * 1.2f, 0), {hx, thickness * 0.7f, 0.1f}, color * 0.7f, MeshMaterial::Standard);
    // Soffits
    b.flatQuad(eaves + vec3(-hx, 0, hz), r0, r1, eaves + vec3(hx, 0, hz), color * 0.45f, MeshMaterial::Standard);
    b.flatQuad(eaves + vec3(hx, 0, -hz), r1, r0, eaves + vec3(-hx, 0, -hz), color * 0.45f, MeshMaterial::Standard);
}

// Lit window on a wall facing `out`, with frame and cross bars.
void window(MeshBuilder& b, vec3 at, vec3 out, float hw, float hh) {
    const vec3 side = glm::normalize(glm::cross(vec3(0, 1, 0), out));
    const vec3 frame{0.72f, 0.68f, 0.58f};
    b.box(at + out * 0.03f, {hw, hh, 0.015f}, {1.0f, 0.70f, 0.36f}, MeshMaterial::Lamp, side);
    b.box(at + out * 0.05f, {hw, 0.025f, 0.02f}, frame, MeshMaterial::Standard, side);
    b.box(at + out * 0.05f, {0.025f, hh, 0.02f}, frame, MeshMaterial::Standard, side);
    for (float s : {-1.0f, 1.0f}) {
        b.box(at + out * 0.05f + side * (s * hw), {0.045f, hh + 0.05f, 0.03f}, frame, MeshMaterial::Standard, side);
        b.box(at + out * 0.05f + vec3(0, s * hh, 0), {hw + 0.05f, 0.045f, 0.03f}, frame, MeshMaterial::Standard, side);
    }
}

void barrel(MeshBuilder& b, vec3 p, float s) {
    std::vector<vec3> spine;
    for (float y : {0.0f, 0.2f, 0.45f, 0.7f, 0.9f}) spine.push_back(p + vec3(0, y * s, 0));
    b.tube(spine, {0.26f * s, 0.32f * s, 0.34f * s, 0.32f * s, 0.26f * s}, 10,
           [](int r, int seg) { return r == 1 || r == 3 ? vec3(0.12f, 0.11f, 0.10f) : vec3(0.34f, 0.22f, 0.12f) * (seg % 2 ? 0.88f : 1.0f); },
           MeshMaterial::Standard);
}

} // namespace

void meshStiltHouse(MeshBuilder& b) {
    const vec3 wood{0.38f, 0.27f, 0.16f}, dark{0.21f, 0.14f, 0.08f}, thatch{0.46f, 0.36f, 0.19f};
    for (float x : {-2.6f, 0.0f, 2.6f})
        for (float z : {-1.8f, 0.4f, 2.9f}) b.box({x, 0.1f, z}, {0.11f, 1.2f, 0.11f}, dark, MeshMaterial::Standard);
    b.box({0, 1.25f, 0.55f}, {3.0f, 0.08f, 2.6f}, dark, MeshMaterial::Standard); // floor and veranda
    for (int i = 0; i < 16; ++i) { // plank walls
        const float x = -2.6f + 5.2f * (static_cast<float>(i) + 0.5f) / 16.0f;
        const vec3 c = wood * (i % 2 ? 0.88f : 1.05f);
        b.box({x, 2.35f, -1.9f}, {0.16f, 1.05f, 0.05f}, c, MeshMaterial::Standard);
        if (std::abs(x) > 0.5f) b.box({x, 2.35f, 1.4f}, {0.16f, 1.05f, 0.05f}, c, MeshMaterial::Standard);
    }
    b.box({0, 3.25f, 1.4f}, {0.5f, 0.15f, 0.05f}, wood, MeshMaterial::Standard);
    for (float s : {-1.0f, 1.0f}) {
        b.box({s * 2.6f, 2.35f, -0.25f}, {0.05f, 1.05f, 1.65f}, wood * 0.95f, MeshMaterial::Standard);
        b.flatTri({s * 2.6f, 3.4f, -1.9f}, {s * 2.6f, 3.4f, 1.4f}, {s * 2.6f, 4.9f, -0.25f}, wood * 0.85f, MeshMaterial::Standard);
        window(b, {s * 2.65f, 2.45f, -0.25f}, {s, 0, 0}, 0.45f, 0.38f);
        window(b, {s * 1.55f, 2.45f, 1.45f}, {0, 0, 1}, 0.4f, 0.38f);
        for (float x : {0.8f, 2.8f}) b.box({s * x, 2.2f, 3.0f}, {0.06f, 0.95f, 0.06f}, dark, MeshMaterial::Standard);
        b.box({s * 1.8f, 1.95f, 3.0f}, {1.0f, 0.04f, 0.04f}, dark, MeshMaterial::Standard);
    }
    b.box({0, 2.15f, 1.3f}, {0.42f, 0.85f, 0.02f}, vec3(1.0f, 0.68f, 0.34f) * 0.6f, MeshMaterial::Lamp); // doorway
    gableRoof(b, {0, 3.25f, -0.25f}, 3.2f, 2.35f, 1.95f, thatch, 0.13f);
    b.flatQuad({-3.0f, 3.25f, 2.1f}, {3.0f, 3.25f, 2.1f}, {3.0f, 2.95f, 3.4f}, {-3.0f, 2.95f, 3.4f}, thatch * 0.9f, MeshMaterial::Standard);
    for (int i = 0; i < 5; ++i)
        b.box({0, 1.05f - 0.25f * static_cast<float>(i), 3.3f + 0.25f * static_cast<float>(i)}, {0.6f, 0.04f, 0.14f}, dark, MeshMaterial::Standard);
}

void meshCottage(MeshBuilder& b, int variant) {
    // 0: small cottage, 1: two-storey house, 2: stone cottage with a slate roof.
    const float hx = variant == 1 ? 3.6f : 2.8f, hz = variant == 1 ? 2.5f : 2.1f, wall = variant == 1 ? 4.6f : 2.5f;
    const vec3 stone{0.33f, 0.31f, 0.28f}, plaster = variant == 1 ? vec3(0.66f, 0.55f, 0.40f) : vec3(0.72f, 0.69f, 0.60f);
    const vec3 beam{0.13f, 0.09f, 0.06f}, walls = variant == 2 ? stone * 1.15f : plaster;
    const vec3 roof = variant == 2 ? vec3(0.17f, 0.19f, 0.22f) : variant == 1 ? vec3(0.42f, 0.16f, 0.09f) : vec3(0.40f, 0.31f, 0.17f);
    b.box({0, -0.3f, 0}, {hx + 0.08f, 0.8f, hz + 0.08f}, stone, MeshMaterial::Standard); // foundation reaches into slopes
    b.box({0, 0.5f + wall * 0.5f, 0}, {hx, wall * 0.5f, hz}, walls, MeshMaterial::Standard);
    const float top = 0.5f + wall, rise = hz * 1.05f;
    for (float s : {-1.0f, 1.0f})
        b.flatTri({s * hx, top, -hz}, {s * hx, top, hz}, {s * hx, top + rise, 0}, walls * 0.95f, MeshMaterial::Standard);
    if (variant != 2) { // timber frame
        const float e = 0.03f;
        for (float sx : {-1.0f, 1.0f})
            for (float sz : {-1.0f, 1.0f}) b.box({sx * hx, 0.5f + wall * 0.5f, sz * hz}, {0.1f, wall * 0.5f, 0.1f}, beam, MeshMaterial::Standard);
        for (float y : {0.6f, variant == 1 ? 2.75f : top - 0.08f, top - 0.08f}) {
            b.box({0, y, 0}, {hx + e, 0.08f, hz + e}, beam, MeshMaterial::Standard);
        }
        for (float s : {-1.0f, 1.0f})
            for (float x : {-0.42f, 0.42f}) {
                b.box({x * hx, 0.5f + wall * 0.5f, s * hz}, {0.07f, wall * 0.5f, e}, beam, MeshMaterial::Standard);
                b.box({x * hx * 1.7f, 0.5f + wall * 0.5f, s * hz}, {0.06f, wall * 0.52f, e}, beam, MeshMaterial::Standard, {1, 0, 0},
                      {x > 0 ? 0.35f : -0.35f, 1, 0});
            }
    }
    b.box({0, 1.45f, hz + 0.02f}, {0.48f, 0.98f, 0.06f}, {0.20f, 0.11f, 0.06f}, MeshMaterial::Standard); // door
    b.box({0, 1.45f, hz + 0.07f}, {0.4f, 0.9f, 0.03f}, {0.12f, 0.24f, 0.22f}, MeshMaterial::Standard);
    b.box({0, 0.3f, hz + 0.45f}, {0.65f, 0.2f, 0.4f}, stone * 0.9f, MeshMaterial::Standard); // step
    b.flatQuad({-0.8f, 2.65f, hz}, {0.8f, 2.65f, hz}, {0.8f, 2.42f, hz + 0.75f}, {-0.8f, 2.42f, hz + 0.75f}, roof, MeshMaterial::Standard);
    for (int storey = 0; storey < (variant == 1 ? 2 : 1); ++storey) {
        const float y = 1.75f + 2.25f * static_cast<float>(storey);
        for (float s : {-1.0f, 1.0f}) {
            window(b, {s * hx * 0.62f, y, hz}, {0, 0, 1}, 0.4f, 0.42f);
            window(b, {s * hx * 0.5f, y, -hz}, {0, 0, -1}, 0.4f, 0.42f);
            window(b, {s * hx, y, 0}, {s, 0, 0}, 0.42f, 0.42f);
        }
    }
    gableRoof(b, {0, top - 0.12f, 0}, hx + 0.4f, hz + 0.45f, rise + 0.25f, roof, 0.09f);
    b.box({hx * 0.6f, top + rise * 0.75f, -hz * 0.35f}, {0.32f, rise * 0.75f, 0.32f}, stone, MeshMaterial::Standard); // chimney
    b.box({hx * 0.6f, top + rise * 1.5f, -hz * 0.35f}, {0.4f, 0.08f, 0.4f}, stone * 0.8f, MeshMaterial::Standard);
}

void meshWell(MeshBuilder& b) {
    const vec3 stone{0.36f, 0.34f, 0.31f}, wood{0.26f, 0.18f, 0.10f};
    for (int r = 0; r < 3; ++r)
        for (int i = 0; i < 11; ++i) {
            const float a = 2.0f * kPi * (static_cast<float>(i) + 0.5f * static_cast<float>(r % 2)) / 11.0f;
            b.box(aroundY(a, 0.95f, 0.1f + 0.27f * static_cast<float>(r)), {0.27f, 0.13f, 0.14f}, jitterColor(b.rng(), stone, 0.18f),
                  MeshMaterial::Standard, {-std::sin(a), 0, std::cos(a)});
        }
    b.sphere({0, 0.4f, 0}, {0.8f, 0.02f, 0.8f}, 1, [](vec3) { return vec3(0.02f, 0.05f, 0.06f); }, MeshMaterial::Standard);
    for (float s : {-1.0f, 1.0f}) b.box({s * 0.98f, 1.2f, 0}, {0.07f, 1.0f, 0.07f}, wood, MeshMaterial::Standard);
    b.box({0, 1.7f, 0}, {1.0f, 0.06f, 0.06f}, wood, MeshMaterial::Standard);
    b.box({0.1f, 1.35f, 0}, {0.012f, 0.35f, 0.012f}, wood * 1.6f, MeshMaterial::Standard);
    barrel(b, {0.1f, 0.85f, 0}, 0.3f);
    gableRoof(b, {0, 2.1f, 0}, 1.3f, 0.85f, 0.7f, {0.36f, 0.22f, 0.12f}, 0.05f);
}

void meshBarrels(MeshBuilder& b) {
    barrel(b, {0, 0, 0}, 1.0f);
    barrel(b, {0.72f, 0, 0.12f}, 0.95f);
    const vec3 crate{0.42f, 0.31f, 0.18f};
    b.box({0.2f, 0.34f, -0.85f}, {0.42f, 0.36f, 0.38f}, crate, MeshMaterial::Standard, {1, 0, 0.3f});
    b.box({0.25f, 0.95f, -0.82f}, {0.3f, 0.26f, 0.3f}, crate * 0.88f, MeshMaterial::Standard, {1, 0, -0.2f});
}

void meshFence(MeshBuilder& b) {
    const vec3 wood{0.34f, 0.26f, 0.17f};
    for (float x : {-1.5f, 0.0f, 1.5f}) b.box({x, 0.4f, 0}, {0.06f, 0.65f, 0.06f}, wood, MeshMaterial::Standard);
    for (float y : {0.45f, 0.85f}) b.box({0, y, 0.06f}, {1.6f, 0.05f, 0.025f}, wood * 1.1f, MeshMaterial::Standard);
}

void meshFishRack(MeshBuilder& b) {
    const vec3 wood{0.33f, 0.24f, 0.14f};
    for (float x : {-1.2f, 1.2f})
        for (float s : {-1.0f, 1.0f}) b.box({x, 0.85f, s * 0.3f}, {0.04f, 1.0f, 0.04f}, wood, MeshMaterial::Standard, {1, 0, 0}, {0, 1, -s * 0.3f});
    b.box({0, 1.7f, 0}, {1.4f, 0.035f, 0.035f}, wood, MeshMaterial::Standard);
    for (int i = 0; i < 9; ++i) {
        const float x = -1.05f + 0.26f * static_cast<float>(i);
        b.sphere({x, 1.42f, 0}, {0.03f, 0.19f, 0.07f}, 1, [](vec3) { return vec3(0.42f, 0.40f, 0.36f); }, MeshMaterial::Standard);
    }
}

void meshTent(MeshBuilder& b) {
    const vec3 canvas{0.62f, 0.55f, 0.40f};
    const vec3 r0{0, 1.7f, -1.4f}, r1{0, 1.7f, 1.4f};
    for (float s : {-1.0f, 1.0f})
        b.flatQuad({s * 1.25f, -0.05f, -1.4f}, r0, r1, {s * 1.25f, -0.05f, 1.4f}, canvas * (s > 0 ? 1.0f : 0.9f), MeshMaterial::Standard);
    b.flatTri({-1.25f, -0.05f, -1.4f}, {1.25f, -0.05f, -1.4f}, r0, canvas * 0.8f, MeshMaterial::Standard);
    b.flatTri({-1.25f, -0.05f, 1.38f}, {-0.35f, -0.05f, 1.38f}, r1, canvas * 0.95f, MeshMaterial::Standard);
    b.flatTri({0.35f, -0.05f, 1.38f}, {1.25f, -0.05f, 1.38f}, r1, canvas * 0.95f, MeshMaterial::Standard);
    b.box({0, 0.9f, 1.42f}, {0.03f, 0.95f, 0.03f}, {0.3f, 0.2f, 0.1f}, MeshMaterial::Standard);
}

// 4 m of pier along Z; the deck surface is at y = 0.
void meshDock(MeshBuilder& b) {
    const vec3 wood{0.36f, 0.28f, 0.19f}, pile{0.19f, 0.14f, 0.10f};
    for (int i = 0; i < 13; ++i)
        b.box({0, -0.05f, -2.0f + 4.0f * (static_cast<float>(i) + 0.5f) / 13.0f}, {1.25f, 0.045f, 0.14f}, jitterColor(b.rng(), wood, 0.2f),
              MeshMaterial::Standard);
    for (float s : {-1.0f, 1.0f}) {
        b.box({s * 0.95f, -0.19f, 0}, {0.08f, 0.1f, 2.0f}, pile, MeshMaterial::Standard);
        b.tube({{s * 1.12f, -9.0f, 0}, {s * 1.12f, -2.0f, 0}, {s * 1.12f, 0.35f, 0}}, {0.14f, 0.13f, 0.12f}, 7,
               [&](int, int k) { return pile * (k % 2 ? 0.85f : 1.1f); }, MeshMaterial::Standard);
    }
    b.box({0, -0.75f, 0}, {1.12f, 0.07f, 0.06f}, pile, MeshMaterial::Standard, {1, 0.25f, 0});
}

void meshBollard(MeshBuilder& b) { // stands on the edge of a pier; ropes go round it 0.36 m up
    const vec3 post{0.24f, 0.17f, 0.11f}, iron{0.075f, 0.075f, 0.085f};
    b.tube({{0, -0.4f, 0}, {0, 0.44f, 0}}, {0.15f, 0.135f}, 10, [&](int, int k) { return post * (k % 2 ? 0.88f : 1.08f); }, MeshMaterial::Standard);
    b.tube({{0, 0.44f, 0}, {0, 0.50f, 0}, {0, 0.56f, 0}}, {0.19f, 0.19f, 0.02f}, 10, [&](int, int) { return iron; }, MeshMaterial::Standard);
    b.tube({{0, 0.05f, 0}, {0, 0.12f, 0}}, {0.16f, 0.158f}, 10, [&](int, int) { return iron; }, MeshMaterial::Standard);
}

void meshCleat(MeshBuilder& b) { // on a ship's rail, along her side
    const vec3 iron{0.09f, 0.09f, 0.10f};
    for (const float z : {-0.07f, 0.07f}) b.box({0, 0.05f, z}, {0.035f, 0.06f, 0.03f}, iron, MeshMaterial::Standard);
    b.tube({{0, 0.15f, -0.24f}, {0, 0.115f, -0.12f}, {0, 0.115f, 0.12f}, {0, 0.15f, 0.24f}}, {0.022f, 0.036f, 0.036f, 0.022f}, 7, [&](int, int) { return iron; }, MeshMaterial::Standard);
}

namespace {
constexpr vec3 kRopeColor{0.50f, 0.38f, 0.22f};
vec3 strand(int i, int k) { return kRopeColor * ((i + k) % 3 == 0 ? 0.66f : 1.05f); } // laid rope: a spiral of darker grooves
} // namespace

void meshRope(MeshBuilder& b) { // 0.25 m along +Z
    b.tube({{0, 0, 0}, {0, 0, 0.0625f}, {0, 0, 0.125f}, {0, 0, 0.1875f}, {0, 0, 0.25f}}, {0.042f, 0.042f, 0.042f, 0.042f, 0.042f}, 6, strand, MeshMaterial::Standard);
}

void meshRopeLoop(MeshBuilder& b) { // turns around a bollard, centred where the line ends
    std::vector<vec3> path;
    std::vector<float> radii;
    for (int i = 0; i <= 42; ++i) {
        const float t = static_cast<float>(i) / 42.0f, a = t * 6.0f * kPi;
        path.push_back({0.175f * std::cos(a), -0.09f + 0.16f * t, 0.175f * std::sin(a)});
        radii.push_back(0.04f);
    }
    b.tube(path, radii, 6, strand, MeshMaterial::Standard);
}

void meshSailboat(MeshBuilder& b) {
    const vec3 hull{0.74f, 0.72f, 0.66f}, stripe{0.10f, 0.22f, 0.34f}, deck{0.42f, 0.29f, 0.17f}, sail{0.80f, 0.76f, 0.66f};
    constexpr int kSections = 11;
    std::vector<std::array<vec3, 5>> sections;
    for (int i = 0; i < kSections; ++i) {
        const float t = static_cast<float>(i) / (kSections - 1) * 2.0f - 1.0f;
        const float w = 1.1f * std::pow(std::max(1.0f - std::pow(std::max(t, -0.75f), 2.0f), 0.0f), 0.6f) + 0.02f;
        const float z = t * 3.4f, rim = 0.75f + 0.25f * t * t;
        sections.push_back({vec3(-w, rim, z), vec3(-w * 0.85f, 0.1f, z), vec3(0, -0.45f * (1.0f - 0.5f * t * t), z), vec3(w * 0.85f, 0.1f, z), vec3(w, rim, z)});
    }
    for (int i = 0; i + 1 < kSections; ++i) {
        const auto& p = sections[static_cast<size_t>(i)];
        const auto& q = sections[static_cast<size_t>(i + 1)];
        for (size_t k = 0; k < 4; ++k) b.flatQuad(p[k], q[k], q[k + 1], p[k + 1], k == 0 || k == 3 ? hull : stripe, MeshMaterial::Standard);
        const vec3 down{0, -0.22f, 0};
        b.flatQuad(p[0] + down, p[4] + down, q[4] + down, q[0] + down, deck, MeshMaterial::Standard);
    }
    b.flatTri(sections[0][0], sections[0][2], sections[0][4], hull * 0.9f, MeshMaterial::Standard);
    b.box({0, 0.85f, -0.6f}, {0.6f, 0.35f, 0.9f}, deck * 1.2f, MeshMaterial::Standard); // cabin
    b.tube({{0, 0.4f, 0.7f}, {0, 3.0f, 0.7f}, {0, 6.4f, 0.7f}}, {0.08f, 0.07f, 0.04f}, 6, [&](int, int) { return deck; }, MeshMaterial::Standard);
    b.box({0, 1.6f, -0.9f}, {0.045f, 0.045f, 1.6f}, deck, MeshMaterial::Standard);
    b.tube({{0, 1.78f, 0.5f}, {0, 1.8f, -0.9f}, {0, 1.74f, -2.3f}}, {0.17f, 0.15f, 0.1f}, 6, // furled sail
           [&](int, int k) { return sail * (k % 2 ? 0.88f : 1.0f); }, MeshMaterial::Standard);
}

void meshLighthouse(MeshBuilder& b) {
    const vec3 white{0.74f, 0.72f, 0.67f}, red{0.50f, 0.07f, 0.05f}, stone{0.32f, 0.30f, 0.28f}, metal{0.08f, 0.09f, 0.09f};
    b.tube({{0, -2.0f, 0}, {0, 0.0f, 0}, {0, 0.9f, 0}}, {3.1f, 2.9f, 2.7f}, 14, [&](int, int k) { return stone * (k % 2 ? 0.88f : 1.05f); }, MeshMaterial::Standard);
    for (int i = 0; i < 6; ++i) {
        const float y0 = 0.9f + 2.2f * static_cast<float>(i), r0 = 2.25f - 0.17f * static_cast<float>(i);
        b.tube({{0, y0, 0}, {0, y0 + 2.2f, 0}}, {r0, r0 - 0.17f}, 18, [&](int, int) { return i % 2 ? red : white; }, MeshMaterial::Standard);
    }
    b.tube({{0, 14.0f, 0}, {0, 14.25f, 0}}, {2.0f, 2.0f}, 16, [&](int, int) { return metal; }, MeshMaterial::Standard);
    for (int i = 0; i < 12; ++i) {
        const float a = static_cast<float>(i) / 12.0f * 2.0f * kPi;
        b.box(aroundY(a, 1.88f, 14.7f), {0.03f, 0.5f, 0.03f}, metal, MeshMaterial::Standard);
        b.box(aroundY(a + kPi / 12.0f, 1.82f, 15.15f), {0.5f, 0.03f, 0.03f}, metal, MeshMaterial::Standard, {-std::sin(a + kPi / 12.0f), 0, std::cos(a + kPi / 12.0f)});
    }
    b.tube({{0, 14.25f, 0}, {0, 16.0f, 0}}, {1.0f, 1.0f}, 10, [](int, int) { return vec3(1.0f, 0.82f, 0.5f); }, MeshMaterial::Lamp);
    for (int i = 0; i < 6; ++i) b.box(aroundY(static_cast<float>(i) * kPi / 3.0f, 1.03f, 15.1f), {0.05f, 0.9f, 0.05f}, metal, MeshMaterial::Standard);
    b.cone({0, 16.0f, 0}, {0, 17.4f, 0}, 1.4f, 12, red, MeshMaterial::Standard, true);
    b.box({0, 1.9f, 2.2f}, {0.55f, 1.05f, 0.12f}, {0.16f, 0.10f, 0.06f}, MeshMaterial::Standard);
    window(b, {0, 6.0f, 1.86f}, {0, 0, 1}, 0.28f, 0.42f);
    window(b, {0, 10.4f, 1.52f}, {0, 0, 1}, 0.28f, 0.42f);
}

void meshStandingStone(MeshBuilder& b) {
    b.sphere({0, 1.2f, 0}, {0.55f, 1.75f, 0.32f}, 2,
             [](vec3 d) { return glm::mix(vec3(0.30f, 0.29f, 0.27f), vec3(0.20f, 0.24f, 0.13f), std::clamp(d.y * 0.8f - d.x * 0.5f, 0.0f, 1.0f)); },
             MeshMaterial::Standard, [](vec3 d) { return 0.95f + 0.1f * std::sin(d.x * 5.0f + d.y * 7.0f) * std::cos(d.z * 6.0f); }, true);
}

void meshStatue(MeshBuilder& b) { // weathered stone head
    const vec3 stone{0.27f, 0.26f, 0.23f};
    b.box({0, 0.1f, 0}, {0.95f, 0.45f, 0.75f}, stone * 0.85f, MeshMaterial::Standard);
    b.box({0, 1.7f, 0}, {0.62f, 1.25f, 0.55f}, stone, MeshMaterial::Standard, {1, 0, 0}, {0, 1, -0.08f});
    b.box({0, 2.45f, 0.62f}, {0.68f, 0.13f, 0.22f}, stone * 1.05f, MeshMaterial::Standard); // brow
    b.box({0, 1.95f, 0.72f}, {0.15f, 0.45f, 0.2f}, stone * 1.08f, MeshMaterial::Standard);  // nose
    b.box({0, 1.25f, 0.68f}, {0.34f, 0.07f, 0.1f}, stone * 0.8f, MeshMaterial::Standard);   // mouth
    b.box({0, 0.78f, 0.62f}, {0.45f, 0.2f, 0.18f}, stone, MeshMaterial::Standard);          // chin
    for (float s : {-1.0f, 1.0f}) b.box({s * 0.7f, 1.8f, 0.05f}, {0.09f, 0.6f, 0.2f}, stone * 0.92f, MeshMaterial::Standard);
}

} // namespace ocean
