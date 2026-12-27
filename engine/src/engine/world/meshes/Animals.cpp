#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

namespace ocean {

void meshFish(MeshBuilder& b) {
    const vec3 back{0.18f, 0.32f, 0.42f}, belly{0.78f, 0.82f, 0.85f};
    const uint32_t start = b.vertexCount();
    b.sphere({0, 0, 0}, {0.045f, 0.075f, 0.2f}, 1, [&](vec3 d) { return d.y > 0.0f ? back : belly; },
             MeshMaterial::FishBody);
    b.flatTri({0, 0, -0.17f}, {0, 0.08f, -0.32f}, {0, -0.08f, -0.32f}, back, MeshMaterial::FishBody);
    b.flatTri({0, 0.06f, 0.0f}, {0, 0.11f, -0.07f}, {0, 0.06f, -0.12f}, back, MeshMaterial::FishBody);
    b.setSway(start, [](vec3 p) { return std::clamp((0.18f - p.z) / 0.5f, 0.0f, 1.0f); });
}

void meshFirefly(MeshBuilder& b) {
    const float s = 0.035f;
    const vec3 c{0.75f, 1.0f, 0.3f};
    const vec3 pts[6] = {{s, 0, 0}, {-s, 0, 0}, {0, s, 0}, {0, -s, 0}, {0, 0, s}, {0, 0, -s}};
    const int tris[8][3] = {{0, 2, 4}, {4, 2, 1}, {1, 2, 5}, {5, 2, 0}, {4, 3, 0}, {1, 3, 4}, {5, 3, 1}, {0, 3, 5}};
    for (const auto& t : tris) b.flatTri(pts[t[0]], pts[t[1]], pts[t[2]], c, MeshMaterial::Glow);
}

namespace {

struct Bird {
    float size = 1.0f, wingSpan = 0.72f, tail = 0.17f;
    vec3 body, head, wing, wingTip, beak;
};
void buildBird(MeshBuilder& b, const Bird& s) {
    const float k = s.size;
    b.sphere({0, 0, 0}, vec3(0.1f, 0.09f, 0.3f) * k, 1, [&](vec3 d) { return d.y > 0.3f ? s.body * 0.95f : s.body; }, MeshMaterial::Standard);
    b.sphere(vec3(0, 0.06f, 0.27f) * k, vec3(0.07f) * k, 1, [&](vec3) { return s.head; }, MeshMaterial::Standard);
    b.cone(vec3(0, 0.05f, 0.32f) * k, vec3(0, 0.035f, 0.43f) * k, 0.025f * k, 4, s.beak, MeshMaterial::Standard);
    b.flatTri(vec3(-0.06f, 0, -0.25f) * k, vec3(0.06f, 0, -0.25f) * k, vec3(0, 0.01f, -0.25f - s.tail) * k, s.wing, MeshMaterial::Standard);
    for (float side : {-1.0f, 1.0f}) {
        const float w = side * s.wingSpan;
        const vec3 r0{side * 0.06f, 0.03f, 0.1f}, r1{side * 0.06f, 0.03f, -0.1f}, m0{w * 0.55f, 0.05f, 0.12f}, m1{w * 0.55f, 0.05f, -0.08f};
        const vec3 t0{w, 0.03f, 0.02f}, t1{w * 1.04f, 0.03f, -0.06f};
        const uint32_t start = b.vertexCount();
        b.flatQuad(r0 * k, m0 * k, m1 * k, r1 * k, s.wing, MeshMaterial::Wing);
        b.flatQuad(m0 * k, t0 * k, t1 * k, m1 * k, s.wingTip, MeshMaterial::Wing);
        b.setSway(start, [](vec3 p) { return p.x; });
    }
}

struct Quadruped {
    float legs = 0.7f, legRadius = 0.035f;     // leg length (hip height)
    vec3 body{0.2f, 0.24f, 0.5f};              // half extents
    float neck = 0.45f, neckLean = 0.5f;       // length; forward per unit up
    vec3 head{0.09f, 0.1f, 0.17f};
    float ears = 0.12f;
    vec3 coat, belly, legColor, headColor;
};
vec3 buildQuadruped(MeshBuilder& b, const Quadruped& q) { // returns the head's position
    const float y = q.legs + q.body.y * 0.7f;
    b.sphere({0, y, 0}, q.body, 2, [&](vec3 d) { return d.y < -0.3f ? q.belly : q.coat; }, MeshMaterial::Standard);
    const vec3 shoulder{0, y + q.body.y * 0.35f, q.body.z * 0.75f};
    const vec3 head = shoulder + glm::normalize(vec3(0, 1, q.neckLean)) * q.neck;
    const float r = std::min(q.body.x * 0.55f, q.neck * 0.4f);
    b.tube({shoulder - vec3(0, q.body.y * 0.3f, q.body.z * 0.15f), head}, {r, r * 0.65f}, 7, [&](int, int) { return q.coat; }, MeshMaterial::Standard);
    b.sphere(head + vec3(0, 0, q.head.z * 0.45f), q.head, 1, [&](vec3 d) { return d.z > 0.75f ? q.headColor * 0.35f : q.headColor; }, MeshMaterial::Standard);
    for (float s : {-1.0f, 1.0f}) {
        b.cone(head + vec3(s * q.head.x * 0.7f, q.head.y * 0.5f, -q.head.z * 0.2f),
               head + vec3(s * (q.head.x + q.ears * 0.45f), q.head.y * 0.6f + q.ears, -q.head.z * 0.3f), q.head.x * 0.4f, 4, q.headColor, MeshMaterial::Standard);
        for (float e : {-1.0f, 1.0f}) {
            const vec3 hip{s * q.body.x * 0.6f, q.legs + q.body.y * 0.35f, e * q.body.z * 0.68f}, foot{hip.x, 0.0f, hip.z};
            const uint32_t start = b.vertexCount();
            b.tube({hip, glm::mix(hip, foot, 0.5f), foot}, {q.legRadius * 1.7f, q.legRadius, q.legRadius * 0.9f}, 5,
                   [&](int, int) { return q.legColor; }, MeshMaterial::Leg);
            // Diagonal pairs step together: the sign selects the pair, the size how far the leg swings.
            b.setSway(start, [&](vec3 p) { return (s * e > 0 ? 1.0f : -1.0f) * std::max(hip.y - p.y, 0.0f); });
        }
    }
    return head;
}

} // namespace

void meshSeagull(MeshBuilder& b) {
    buildBird(b, {1.0f, 0.72f, 0.17f, vec3(0.85f, 0.86f, 0.88f), vec3(0.85f, 0.86f, 0.88f), vec3(0.45f, 0.48f, 0.52f), vec3(0.08f), vec3(0.95f, 0.65f, 0.1f)});
}
void meshParrot(MeshBuilder& b) {
    buildBird(b, {0.85f, 0.55f, 0.55f, vec3(0.62f, 0.04f, 0.03f), vec3(0.68f, 0.05f, 0.03f), vec3(0.75f, 0.45f, 0.04f), vec3(0.03f, 0.16f, 0.55f), vec3(0.6f, 0.55f, 0.45f)});
}
void meshSongbird(MeshBuilder& b) {
    buildBird(b, {0.45f, 0.5f, 0.2f, vec3(0.30f, 0.22f, 0.14f), vec3(0.16f, 0.13f, 0.11f), vec3(0.20f, 0.15f, 0.10f), vec3(0.10f, 0.08f, 0.06f), vec3(0.4f, 0.3f, 0.1f)});
}
void meshButterfly(MeshBuilder& b) {
    b.box({0, 0, 0}, {0.006f, 0.006f, 0.04f}, vec3(0.03f), MeshMaterial::Standard);
    for (float s : {-1.0f, 1.0f}) {
        const uint32_t start = b.vertexCount();
        const vec3 c{0.9f, 0.9f, 0.9f};
        b.flatQuad({0, 0, 0.01f}, {s * 0.05f, 0, 0.07f}, {s * 0.09f, 0, 0.045f}, {s * 0.06f, 0, 0.0f}, c, MeshMaterial::Wing);
        b.flatQuad({0, 0, 0.0f}, {s * 0.06f, 0, 0.0f}, {s * 0.055f, 0, -0.045f}, {s * 0.015f, 0, -0.04f}, c * 0.8f, MeshMaterial::Wing);
        b.setSway(start, [](vec3 p) { return p.x * 1.4f; });
    }
}
void meshTurtle(MeshBuilder& b) {
    const vec3 shell{0.17f, 0.15f, 0.06f}, skin{0.25f, 0.30f, 0.15f};
    b.sphere({0, 0, 0}, {0.38f, 0.16f, 0.48f}, 2,
             [&](vec3 d) { return d.y < -0.1f ? vec3(0.5f, 0.46f, 0.28f) : shell * (0.8f + 0.5f * std::abs(std::sin(d.x * 7.0f) * std::sin(d.z * 7.0f))); },
             MeshMaterial::Standard);
    b.sphere({0, 0.02f, 0.58f}, {0.1f, 0.08f, 0.13f}, 1, [&](vec3) { return skin; }, MeshMaterial::Standard);
    for (float s : {-1.0f, 1.0f}) {
        const uint32_t start = b.vertexCount();
        b.flatQuad({s * 0.28f, 0, 0.35f}, {s * 0.85f, -0.02f, 0.1f}, {s * 0.8f, -0.02f, -0.05f}, {s * 0.32f, 0, 0.12f}, skin, MeshMaterial::Wing);
        b.flatQuad({s * 0.2f, 0, -0.35f}, {s * 0.45f, 0, -0.58f}, {s * 0.36f, 0, -0.66f}, {s * 0.1f, 0, -0.45f}, skin, MeshMaterial::Wing);
        b.setSway(start, [](vec3 p) { return p.x; });
    }
}
void meshDolphin(MeshBuilder& b) {
    const vec3 back{0.17f, 0.21f, 0.26f}, belly{0.62f, 0.64f, 0.66f};
    auto col = [&](vec3 d) { return d.y > -0.25f ? back : belly; };
    b.sphere({0, 0, 0.2f}, {0.27f, 0.3f, 0.95f}, 2, col, MeshMaterial::Standard);
    b.sphere({0, 0.02f, -0.75f}, {0.13f, 0.15f, 0.6f}, 1, col, MeshMaterial::Standard);
    b.sphere({0, -0.05f, 1.15f}, {0.08f, 0.06f, 0.22f}, 1, col, MeshMaterial::Standard);
    b.flatTri({0, 0.25f, 0.2f}, {0, 0.62f, -0.22f}, {0, 0.22f, -0.2f}, back, MeshMaterial::Standard);
    for (float s : {-1.0f, 1.0f}) {
        b.flatTri({s * 0.03f, 0.02f, -1.2f}, {s * 0.42f, 0.02f, -1.55f}, {0, 0.02f, -1.38f}, back, MeshMaterial::Standard);
        b.flatTri({s * 0.2f, -0.1f, 0.55f}, {s * 0.6f, -0.3f, 0.2f}, {s * 0.2f, -0.12f, 0.28f}, back, MeshMaterial::Standard);
    }
}
void meshCrab(MeshBuilder& b) {
    const vec3 shell{0.62f, 0.16f, 0.06f};
    b.sphere({0, 0.09f, 0}, {0.1f, 0.05f, 0.075f}, 1, [&](vec3 d) { return shell * (0.8f + 0.3f * d.y); }, MeshMaterial::Standard);
    for (float s : {-1.0f, 1.0f}) {
        b.sphere({s * 0.09f, 0.1f, 0.085f}, {0.035f, 0.025f, 0.05f}, 0, [&](vec3) { return shell * 1.2f; }, MeshMaterial::Standard);
        b.box({s * 0.03f, 0.15f, 0.06f}, {0.006f, 0.03f, 0.006f}, vec3(0.03f), MeshMaterial::Standard);
        for (int i = 0; i < 4; ++i) {
            const float z = 0.05f - 0.035f * static_cast<float>(i), side = (i % 2 ? 1.0f : -1.0f);
            const uint32_t start = b.vertexCount();
            b.flatTri({s * 0.08f, 0.1f, z + 0.012f}, {s * 0.08f, 0.1f, z - 0.012f}, {s * 0.2f, 0.0f, z}, shell * 0.8f, MeshMaterial::Leg);
            b.setSway(start, [&](vec3 p) { return side * std::max(0.1f - p.y, 0.0f); });
        }
    }
}
void meshDeer(MeshBuilder& b) {
    Quadruped q;
    q.legs = 0.78f; q.body = {0.19f, 0.23f, 0.52f}; q.neck = 0.5f; q.neckLean = 0.55f; q.ears = 0.14f;
    q.coat = {0.33f, 0.19f, 0.10f}; q.belly = {0.55f, 0.47f, 0.37f}; q.legColor = {0.24f, 0.14f, 0.08f}; q.headColor = {0.30f, 0.18f, 0.10f};
    const vec3 head = buildQuadruped(b, q);
    for (float s : {-1.0f, 1.0f}) { // antlers
        const vec3 c{0.42f, 0.34f, 0.24f}, base = head + vec3(s * 0.05f, 0.08f, 0.0f), mid = base + vec3(s * 0.17f, 0.24f, -0.12f);
        b.tube({base, mid, mid + vec3(s * 0.02f, 0.24f, 0.12f)}, {0.018f, 0.015f, 0.006f}, 4, [&](int, int) { return c; }, MeshMaterial::Standard);
        b.tube({mid, mid + vec3(s * 0.12f, 0.16f, 0.0f)}, {0.013f, 0.005f}, 4, [&](int, int) { return c; }, MeshMaterial::Standard);
    }
    b.sphere({0, 1.0f, -0.55f}, {0.05f, 0.09f, 0.05f}, 1, [](vec3) { return vec3(0.8f, 0.78f, 0.72f); }, MeshMaterial::Standard);
}
void meshRabbit(MeshBuilder& b) {
    Quadruped q;
    q.legs = 0.07f; q.legRadius = 0.018f; q.body = {0.075f, 0.09f, 0.14f}; q.neck = 0.09f; q.neckLean = 0.9f;
    q.head = {0.045f, 0.05f, 0.065f}; q.ears = 0.13f;
    q.coat = {0.30f, 0.23f, 0.16f}; q.belly = {0.6f, 0.55f, 0.47f}; q.legColor = q.coat; q.headColor = q.coat;
    buildQuadruped(b, q);
    b.sphere({0, 0.13f, -0.14f}, vec3(0.035f), 1, [](vec3) { return vec3(0.8f); }, MeshMaterial::Standard);
}
void meshSheep(MeshBuilder& b) {
    Quadruped q;
    q.legs = 0.42f; q.legRadius = 0.035f; q.body = {0.27f, 0.27f, 0.45f}; q.neck = 0.2f; q.neckLean = 1.3f;
    q.head = {0.08f, 0.09f, 0.15f}; q.ears = 0.06f;
    q.coat = {0.70f, 0.67f, 0.58f}; q.belly = {0.58f, 0.54f, 0.46f}; q.legColor = {0.06f, 0.055f, 0.05f}; q.headColor = {0.07f, 0.06f, 0.055f};
    buildQuadruped(b, q);
    for (int i = 0; i < 26; ++i) { // wool
        const float y = 1.0f - 1.5f * (static_cast<float>(i) + 0.5f) / 26.0f, a = 2.39996f * static_cast<float>(i);
        const vec3 d{std::sqrt(1.0f - y * y) * std::cos(a), y, std::sqrt(1.0f - y * y) * std::sin(a)};
        b.sphere(vec3(0, q.legs + q.body.y * 0.7f, 0) + d * q.body * 0.92f, vec3(0.1f), 0, [&](vec3) { return q.coat; }, MeshMaterial::Standard);
    }
}

// Pecks by tilting the whole bird: see ItemView::villagers.
void meshHen(MeshBuilder& b) {
    constexpr MeshMaterial kStd = MeshMaterial::Standard;
    const vec3 feather{0.42f, 0.17f, 0.06f}, pale{0.66f, 0.42f, 0.20f}, red{0.60f, 0.05f, 0.03f}, horn{0.72f, 0.42f, 0.08f};
    b.sphere({0, 0.205f, 0}, {0.098f, 0.100f, 0.140f}, 3, [&](vec3 d) { return glm::mix(feather, pale, glm::smoothstep(0.1f, 0.9f, -d.y)); }, kStd);
    b.tube({{0, 0.23f, -0.10f}, {0, 0.31f, -0.165f}, {0, 0.36f, -0.175f}}, {0.066f, 0.050f, 0.010f}, 9, [&](int, int) { return feather * 0.55f; }, kStd);
    b.tube({{0, 0.24f, 0.075f}, {0, 0.31f, 0.115f}, {0, 0.355f, 0.128f}}, {0.066f, 0.045f, 0.038f}, 10, [&](int, int) { return pale * 1.1f; }, kStd);
    b.sphere({0, 0.360f, 0.132f}, vec3(0.045f), 2, [&](vec3) { return feather * 1.3f; }, kStd);
    b.cone({0, 0.352f, 0.168f}, {0, 0.343f, 0.212f}, 0.014f, 6, horn, kStd);
    for (int i = 0; i < 3; ++i) b.sphere({0, 0.412f - 0.006f * static_cast<float>(i), 0.150f - 0.024f * static_cast<float>(i)}, {0.009f, 0.018f, 0.015f}, 1, [&](vec3) { return red; }, kStd);
    b.sphere({0, 0.320f, 0.170f}, {0.010f, 0.020f, 0.010f}, 1, [&](vec3) { return red; }, kStd);
    for (const float s : {1.0f, -1.0f}) {
        b.sphere({s * 0.040f, 0.368f, 0.150f}, vec3(0.008f), 1, [](vec3) { return vec3(0.01f); }, kStd);
        b.sphere({s * 0.088f, 0.215f, -0.015f}, {0.026f, 0.064f, 0.098f}, 2, [&](vec3) { return feather * 0.8f; }, kStd);
        const uint32_t leg = b.vertexCount();
        b.tube({{s * 0.040f, 0.0f, 0.005f}, {s * 0.040f, 0.12f, 0.0f}}, {0.009f, 0.010f}, 6, [&](int, int) { return horn; }, MeshMaterial::Leg);
        for (const float a : {-0.6f, 0.0f, 0.6f}) b.tube({{s * 0.040f, 0.006f, 0.0f}, {s * 0.040f + 0.045f * std::sin(a), 0.004f, 0.045f * std::cos(a)}}, {0.007f, 0.004f}, 5, [&](int, int) { return horn; }, MeshMaterial::Leg);
        b.setSway(leg, [s](vec3 p) { return s * std::max(0.14f - p.y, 0.0f); });
    }
}

} // namespace ocean
