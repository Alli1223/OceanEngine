#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// What a town of one's own builds once it has grown: the great lighthouse and the cathedral, step by step with
// their scaffolding, and a ship on the slipway.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard;
const vec3 kStone{0.44f, 0.41f, 0.35f}, kDark{0.27f, 0.25f, 0.23f}, kPole{0.33f, 0.22f, 0.12f}, kBoard{0.46f, 0.32f, 0.18f}, kLead{0.16f, 0.19f, 0.21f}, kGlass{1.0f, 0.66f, 0.30f}, kGold{0.62f, 0.42f, 0.11f};

vec3 about(MeshBuilder& b, vec3 colour) { return colour * b.rng().range(0.90f, 1.08f); }
void pole(MeshBuilder& b, vec3 from, vec3 to, float r = 0.06f) { b.tube({from, to}, {r, r}, 6, [](int, int) { return kPole; }, kStd, true, true); }

// Round a rectangle: posts, rails and boards to stand on every two metres, and a ladder
void scaffold(MeshBuilder& b, glm::vec2 half, float height, vec3 middle = vec3(0.0f)) {
    const std::array<vec3, 5> corner{{{-half.x, 0, -half.y}, {half.x, 0, -half.y}, {half.x, 0, half.y}, {-half.x, 0, half.y}, {-half.x, 0, -half.y}}};
    for (size_t i = 0; i < 4; ++i) {
        const vec3 from = middle + corner[i], to = middle + corner[i + 1], way = glm::normalize(to - from);
        const int posts = std::max(static_cast<int>(glm::length(to - from) / 2.6f), 1);
        for (int k = 0; k < posts; ++k) {
            const vec3 p = glm::mix(from, to, static_cast<float>(k) / static_cast<float>(posts));
            pole(b, p - vec3(0, 0.4f, 0), p + vec3(0, height + b.rng().range(0.3f, 0.9f), 0));
        }
        for (float y = 2.0f; y <= height; y += 2.0f) {
            pole(b, from + vec3(0, y, 0) - 0.25f * way, to + vec3(0, y, 0) + 0.25f * way, 0.05f);
            b.box(0.5f * (from + to) + vec3(0, y + 0.08f, 0), {0.5f * glm::length(to - from), 0.03f, 0.32f}, about(b, kBoard), kStd, way);
        }
        pole(b, from + vec3(0, 0.2f, 0), to + vec3(0, std::min(height, 5.0f), 0), 0.045f); // against the wind
    }
    const vec3 foot = middle + vec3(0.35f * half.x, 0, half.y + 0.75f), top = middle + vec3(0.35f * half.x, std::min(height, 4.0f) + 0.6f, half.y + 0.15f);
    for (const float s : {-0.2f, 0.2f}) pole(b, foot + vec3(s, 0, 0), top + vec3(s, 0, 0), 0.035f);
    for (int i = 1; i < 11; ++i) b.box(glm::mix(foot, top, static_cast<float>(i) / 11.0f), {0.2f, 0.02f, 0.02f}, kBoard, kStd);
}
void heaps(MeshBuilder& b, vec3 at) { // of stone and timber, waiting
    for (int i = 0; i < 9; ++i) b.box(at + vec3(0.62f * static_cast<float>(i % 3), 0.2f + 0.38f * static_cast<float>(i / 6), 0.5f * static_cast<float>(i / 3 % 2)), {0.28f, 0.18f, 0.22f}, about(b, kStone), kStd, {1, 0, b.rng().range(-0.12f, 0.12f)});
    for (int i = 0; i < 4; ++i) b.box(at + vec3(0.6f, 0.1f + 0.14f * static_cast<float>(i / 2), 1.1f + 0.2f * static_cast<float>(i % 2)), {1.2f, 0.06f, 0.08f}, about(b, kBoard), kStd);
}
// Tall, with a pointed top, lit from inside
void lancet(MeshBuilder& b, vec3 foot, vec3 out, float half, float high) {
    const vec3 side = glm::normalize(glm::cross(vec3(0, 1, 0), out)), at = foot + 0.04f * out;
    const auto on = [&](float x, float y) { return at + side * x + vec3(0, y, 0); };
    const std::array<vec3, 5> edge{on(-half, 0), on(half, 0), on(half, high - 1.3f * half), on(0, high), on(-half, high - 1.3f * half)};
    b.flatTri(edge[0], edge[1], edge[2], kGlass, MeshMaterial::Lamp), b.flatTri(edge[0], edge[2], edge[4], kGlass * vec3(0.7f, 0.9f, 1.5f), MeshMaterial::Lamp), b.flatTri(edge[4], edge[2], edge[3], kGlass * vec3(1.0f, 0.5f, 0.6f), MeshMaterial::Lamp);
    for (size_t i = 0; i < 5; ++i) {
        const vec3 p = edge[i], q = edge[(i + 1) % 5];
        b.box(0.5f * (p + q) + 0.05f * out, {0.5f * glm::length(q - p) + 0.05f, 0.07f, 0.08f}, kStone * 1.15f, kStd, q - p, out);
    }
    b.box(on(0, 0.45f * high) + 0.03f * out, {0.025f, 0.45f * high, 0.03f}, kStone * 1.1f, kStd, side);
}
} // namespace

void meshGreatLight(MeshBuilder& b, int step) {
    const vec3 white{0.76f, 0.74f, 0.69f}, blue{0.055f, 0.14f, 0.25f}, metal{0.08f, 0.09f, 0.09f};
    b.tube({{0, -2.2f, 0}, {0, 0.0f, 0}, {0, 0.7f, 0}, {0, 0.71f, 0}}, {5.0f, 4.9f, 4.7f, 0.1f}, 12, [&](int i, int k) { return kDark * ((k + i) % 2 ? 0.92f : 1.08f); }, kStd, true, true);
    if (step < 3) heaps(b, {-4.6f, 0.0f, 3.2f});
    if (step == 0) {
        b.tube({{0, 0.7f, 0}, {0, 1.1f, 0}}, {3.5f, 3.5f}, 20, [&](int, int k) { return kStone * (k % 2 ? 0.92f : 1.06f); }, kStd, true, true);
        for (int i = 0; i < 6; ++i) { const float a = kPi / 3.0f * static_cast<float>(i); pole(b, {4.4f * std::sin(a), 0, 4.4f * std::cos(a)}, {4.4f * std::sin(a), 2.0f, 4.4f * std::cos(a)}); }
        return;
    }
    const int done = step == 1 ? 3 : step == 2 ? 7 : 9;
    constexpr float kTall = 2.9f;
    const auto wide = [](float y) { return 3.45f - 0.050f * y; };
    for (int i = 0; i < done; ++i) {
        const float y = 0.7f + kTall * static_cast<float>(i);
        b.tube({{0, y, 0}, {0, y + kTall, 0}}, {wide(y), wide(y + kTall)}, 22, [&](int, int) { return i % 3 == 1 ? blue : white; }, kStd, true, true);
        const float a = 0.9f * static_cast<float>(i) + 0.3f;
        const vec3 out{std::sin(a), 0, std::cos(a)};
        if (i > 0) lancet(b, out * (wide(y + 1.4f) - 0.02f) + vec3(0, y + 0.8f, 0), out, 0.27f, 1.3f);
    }
    b.box({0, 1.95f, 3.36f}, {0.95f, 1.3f, 0.25f}, kStone, kStd), b.box({0, 1.8f, 3.58f}, {0.62f, 1.05f, 0.08f}, {0.20f, 0.07f, 0.05f}, kStd); // the door
    for (int i = 0; i < 3; ++i) b.box({0, 0.55f - 0.22f * static_cast<float>(i), 4.75f + 0.32f * static_cast<float>(i)}, {1.0f, 0.13f, 0.36f}, kStone * 0.95f, kStd);
    const float top = 0.7f + kTall * static_cast<float>(done);
    if (step < 3) {
        b.tube({{0, top - 0.05f, 0}, {0, top, 0}}, {wide(top), 0.1f}, 22, [&](int, int) { return kDark; }, kStd, true, true);
        return scaffold(b, glm::vec2(4.1f), top);
    }
    // The gallery, the lamp under its dome, and a golden ship for the wind
    b.tube({{0, top - 0.7f, 0}, {0, top, 0}, {0, top + 0.22f, 0}, {0, top + 0.23f, 0}}, {wide(top), 3.25f, 3.25f, 0.1f}, 22, [&](int, int k) { return k == 0 ? white * 0.9f : metal; }, kStd, true, true);
    for (int i = 0; i < 20; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 20.0f, m = a + kPi / 20.0f;
        b.box({3.1f * std::sin(a), top + 0.7f, 3.1f * std::cos(a)}, {0.03f, 0.5f, 0.03f}, metal, kStd);
        for (const float y : {0.75f, 1.2f}) b.box({3.08f * std::sin(m), top + y, 3.08f * std::cos(m)}, {0.5f, 0.03f, 0.03f}, metal, kStd, {std::cos(m), 0, -std::sin(m)});
    }
    b.tube({{0, top + 0.2f, 0}, {0, top + 1.0f, 0}}, {1.95f, 1.95f}, 16, [&](int, int) { return white; }, kStd, true, true);
    b.tube({{0, top + 1.0f, 0}, {0, top + 3.6f, 0}}, {1.6f, 1.6f}, 14, [](int, int) { return vec3(1.0f, 0.84f, 0.52f); }, MeshMaterial::Lamp, true, true);
    for (int i = 0; i < 8; ++i) { const float a = kPi / 4.0f * static_cast<float>(i); b.box({1.78f * std::sin(a), top + 2.3f, 1.78f * std::cos(a)}, {0.06f, 1.35f, 0.06f}, metal, kStd); }
    b.tube({{0, top + 3.55f, 0}, {0, top + 3.75f, 0}, {0, top + 4.5f, 0}, {0, top + 5.1f, 0}, {0, top + 5.35f, 0}}, {2.15f, 2.1f, 1.65f, 0.8f, 0.05f}, 18, [&](int, int k) { return k == 0 ? metal : blue * 1.3f; }, kStd, true, true);
    b.sphere({0, top + 5.5f, 0}, vec3(0.2f), 2, [](vec3) { return kGold; }, kStd);
    b.tube({{0, top + 5.5f, 0}, {0, top + 7.0f, 0}}, {0.04f, 0.03f}, 6, [](int, int) { return kGold; }, kStd, true, true);
    b.box({0, top + 6.3f, 0}, {0.55f, 0.10f, 0.05f}, kGold, kStd), b.flatTri({-0.1f, top + 6.45f, 0}, {0.4f, top + 6.45f, 0}, {-0.05f, top + 7.0f, 0}, kGold, kStd), b.flatTri({-0.1f, top + 6.45f, 0}, {-0.05f, top + 7.0f, 0}, {0.4f, top + 6.45f, 0}, kGold, kStd);
}

void meshCathedral(MeshBuilder& b, int step) {
    constexpr float kHalf = 4.1f, kBack = -10.4f, kFront = 4.6f, kTower = 2.9f, kMiddle = 0.5f * (kBack + kFront), kLong = 0.5f * (kFront - kBack), kTowerZ = kFront + kTower - 0.3f;
    b.box({0, -0.7f, 0}, {6.1f, 1.05f, 10.9f}, kDark, kStd);
    for (int i = 0; i < 2; ++i) b.box({0, 0.12f - 0.22f * static_cast<float>(i), 11.1f + 0.35f * static_cast<float>(i)}, {2.4f, 0.14f, 0.4f}, kStone * 0.9f, kStd);
    if (step < 3) heaps(b, {-5.6f, 0.35f, 7.2f});
    const float wall = step == 0 ? 0.9f : step == 1 ? 3.6f : 9.2f, tower = step == 0 ? 0.9f : step == 1 ? 5.0f : step == 2 ? 13.0f : 19.5f;
    // Courses of stone: a little of everything, so that the walls are not one grey face
    const auto courses = [&](vec3 centre, glm::vec2 half, float high) {
        const int rows = std::max(static_cast<int>(high / 0.9f), 1);
        for (int i = 0; i < rows; ++i) {
            const float tall = high / static_cast<float>(rows);
            b.box(centre + vec3(0, 0.35f + (static_cast<float>(i) + 0.5f) * tall, 0), {half.x + (i % 2 ? 0.0f : 0.012f), 0.5f * tall, half.y + (i % 2 ? 0.0f : 0.012f)}, about(b, kStone), kStd);
            for (int side = 0; side < 4; ++side) { // single blocks stand out of it
                const bool x = side % 2 == 0;
                const float s = side < 2 ? 1.0f : -1.0f, wide = x ? half.y : half.x;
                for (float at = -wide + (i % 2 ? 0.55f : 0.95f); at < wide - 0.5f; at += 0.9f) {
                    if (b.rng().chance(0.45f)) continue;
                    const float y = 0.35f + (static_cast<float>(i) + (b.rng().chance(0.5f) ? 0.27f : 0.73f)) * tall;
                    b.box(centre + (x ? vec3(s * half.x, y, at) : vec3(at, y, s * half.y)), x ? vec3(0.035f, 0.21f * tall, 0.40f) : vec3(0.40f, 0.21f * tall, 0.035f), kStone * vec3(b.rng().range(0.78f, 1.22f)) * vec3(1.05f, 1.0f, b.rng().range(0.86f, 1.0f)), kStd);
                }
            }
        }
    };
    courses({0, 0, kMiddle}, {kHalf, kLong}, wall);
    courses({0, 0, kTowerZ}, {kTower, kTower}, tower);
    constexpr int kBays = 5;
    for (int i = 0; i <= kBays; ++i) // buttresses
        for (const float s : {-1.0f, 1.0f}) {
            const float z = glm::mix(kBack + 0.5f, kFront - 0.9f, static_cast<float>(i) / kBays);
            b.box({s * (kHalf + 0.55f), 0.35f + 0.39f * wall, z}, {0.6f, 0.39f * wall, 0.38f}, about(b, kStone) * 0.92f, kStd);
            if (step == 3) b.cone({s * (kHalf + 0.55f), 0.35f + 0.78f * wall, z}, {s * (kHalf + 0.2f), 0.35f + 1.02f * wall, z}, 0.62f, 4, kLead, kStd);
        }
    if (step == 0) return;
    if (step >= 2)
        for (int i = 0; i < kBays; ++i)
            for (const float s : {-1.0f, 1.0f}) lancet(b, {s * kHalf, 2.4f, glm::mix(kBack + 0.5f, kFront - 0.9f, (static_cast<float>(i) + 0.5f) / kBays)}, {s, 0, 0}, 0.62f, 5.2f);
    // The door, under a pointed arch
    const float face = kTowerZ + kTower;
    b.box({0, 1.75f, face + 0.05f}, {1.5f, 1.45f, 0.22f}, kStone * 1.1f, kStd);
    b.box({0, 1.6f, face + 0.22f}, {1.05f, 1.25f, 0.10f}, {0.21f, 0.085f, 0.045f}, kStd), b.box({0, 1.6f, face + 0.33f}, {0.03f, 1.25f, 0.02f}, kDark, kStd);
    if (step < 3) {
        scaffold(b, {kHalf + 1.6f, kLong + 0.9f}, wall, {0, 0.35f, kMiddle});
        if (step == 2) scaffold(b, glm::vec2(kTower + 0.7f), tower, {0, 0.35f, kTowerZ});
        return;
    }
    // The roof
    const float eaves = 0.35f + wall, ridge = eaves + 5.2f;
    const auto slope = [&](float s) {
        const vec3 a{s * (kHalf + 0.5f), eaves - 0.45f, kBack - 0.4f}, c{s * (kHalf + 0.5f), eaves - 0.45f, kFront + 0.2f}, d{0, ridge, kFront + 0.2f}, e{0, ridge, kBack - 0.4f};
        for (int i = 0; i < 7; ++i) {
            const float t = static_cast<float>(i) / 7.0f, u = static_cast<float>(i + 1) / 7.0f;
            const vec3 p = glm::mix(a, e, t), q = glm::mix(c, d, t), r = glm::mix(c, d, u), o = glm::mix(a, e, u), colour = about(b, kLead);
            s > 0.0f ? b.flatQuad(p, o, r, q, colour, kStd) : b.flatQuad(p, q, r, o, colour, kStd);
        }
    };
    slope(1.0f), slope(-1.0f);
    b.box({0, ridge, kMiddle}, {0.12f, 0.12f, kLong + 0.3f}, kGold * 0.8f, kStd);
    for (const float z : {kBack, kFront}) {
        const vec3 l{-kHalf, eaves, z}, r{kHalf, eaves, z}, t{0, ridge - 0.25f, z};
        b.flatTri(l, r, t, kStone, kStd), b.flatTri(r, l, t, kStone, kStd);
    }
    lancet(b, {0, 2.6f, kBack}, {0, 0, -1}, 1.3f, 6.4f); // behind the altar
    // A rose over the door
    const vec3 rose{0, 7.0f, face + 0.05f};
    for (int i = 0; i < 12; ++i) {
        const float p = kPi / 6.0f * static_cast<float>(i), q = p + kPi / 6.0f;
        const auto rim = [&](float a, float r) { return rose + r * vec3(std::cos(a), std::sin(a), 0); };
        b.flatTri(rose, rim(p, 1.45f), rim(q, 1.45f), kGlass * (i % 3 == 0 ? vec3(0.5f, 0.8f, 1.9f) : i % 3 == 1 ? vec3(1.0f, 0.45f, 0.5f) : vec3(1.0f)), MeshMaterial::Lamp);
        b.box(0.5f * (rim(p, 1.5f) + rim(q, 1.5f)), {0.42f, 0.10f, 0.14f}, kStone * 1.15f, kStd, rim(q, 1.0f) - rim(p, 1.0f));
        b.box(rim(p, 0.75f) + vec3(0, 0, 0.04f), {0.7f, 0.035f, 0.05f}, kStone * 1.1f, kStd, rim(p, 1.0f) - rose);
    }
    // The belfry and the spire
    const float top = 0.35f + tower;
    for (int i = 0; i < 4; ++i) {
        const float a = 0.5f * kPi * static_cast<float>(i);
        const vec3 out{std::sin(a), 0, std::cos(a)}, side{std::cos(a), 0, -std::sin(a)}, middle{0, 0, kTowerZ};
        for (const float s : {-1.0f, 1.0f}) lancet(b, middle + out * kTower + side * (1.15f * s) + vec3(0, top - 5.4f, 0), out, 0.52f, 3.9f);
        b.box(middle + out * (kTower + 0.08f) + vec3(0, top, 0), {kTower + 0.2f, 0.22f, 0.16f}, kStone * 1.1f, kStd, side);
        const vec3 corner = middle + (out + side) * (kTower - 0.15f);
        b.box(corner + vec3(0, top + 0.7f, 0), {0.34f, 0.8f, 0.34f}, kStone, kStd), b.cone(corner + vec3(0, top + 1.5f, 0), corner + vec3(0, top + 3.1f, 0), 0.5f, 4, kLead, kStd);
    }
    b.cone({0, top, kTowerZ}, {0, top + 7.6f, kTowerZ}, 2.75f, 8, kLead * 1.1f, kStd);
    b.sphere({0, top + 7.6f, kTowerZ}, vec3(0.18f), 2, [](vec3) { return kGold; }, kStd);
    b.box({0, top + 8.3f, kTowerZ}, {0.05f, 0.65f, 0.05f}, kGold, kStd), b.box({0, top + 8.45f, kTowerZ}, {0.34f, 0.05f, 0.05f}, kGold, kStd);
}

void meshSlipway(MeshBuilder& b) {
    const vec3 oak{0.40f, 0.26f, 0.14f};
    for (int i = 0; i < 9; ++i) b.box({0, 0.1f, -6.4f + 1.6f * static_cast<float>(i)}, {1.5f, 0.42f, 0.22f}, about(b, kPole), kStd); // the blocks
    b.box({0, 0.72f, 0}, {0.17f, 0.22f, 6.3f}, oak * 0.85f, kStd);
    b.tube({{0, 0.65f, 6.1f}, {0, 1.5f, 6.75f}, {0, 3.0f, 7.15f}, {0, 4.5f, 7.35f}}, {0.2f, 0.19f, 0.17f, 0.15f}, 8, [&](int, int) { return oak; }, kStd, true, true);
    b.tube({{0, 0.65f, -6.0f}, {0, 2.2f, -6.3f}, {0, 4.0f, -6.6f}}, {0.2f, 0.18f, 0.16f}, 8, [&](int, int) { return oak; }, kStd, true, true);
    // Half the breadth of the hull at so much of its length and height
    const auto hull = [](float t, float h) { return 2.25f * std::pow(std::max(1.0f - std::pow(std::abs(t), 2.6f), 0.0f), 0.65f) * std::pow(h, 0.48f) + 0.06f; };
    const auto at = [&](float t, float h, float s) { return vec3(s * hull(t, h), 0.8f + 2.7f * h + 0.55f * t * t * h, 6.1f * t + 0.5f * h * t); };
    for (int i = -7; i <= 7; ++i)
        for (const float s : {-1.0f, 1.0f}) {
            const float t = static_cast<float>(i) / 7.8f;
            std::vector<vec3> rib;
            std::vector<float> thick;
            for (int k = 0; k <= 7; ++k) rib.push_back(at(t, static_cast<float>(k) / 7.0f, s)), thick.push_back(0.095f - 0.004f * static_cast<float>(k));
            b.tube(rib, thick, 6, [&](int, int) { return oak * (i % 2 ? 0.92f : 1.06f); }, kStd, true, true);
        }
    for (const float s : {-1.0f, 1.0f}) // her planks: further up on one side than on the other
        for (int row = 0; row < (s > 0.0f ? 5 : 8); ++row)
            for (int i = -14; i < (row > 3 ? 9 : 14); ++i) {
                const float t = static_cast<float>(i) / 15.2f, u = static_cast<float>(i + 1) / 15.2f, h = 0.04f + 0.105f * static_cast<float>(row), g = h + 0.098f;
                const vec3 out{s * 0.1f, 0, 0}, colour = kBoard * (0.86f + 0.07f * static_cast<float>((row * 3 + i / 5 + 20) % 4));
                const vec3 p = at(t, h, s) + out, q = at(u, h, s) + out, r = at(u, g, s) + out, o = at(t, g, s) + out;
                b.flatQuad(p, q, r, o, colour, kStd), b.flatQuad(p, o, r, q, colour * 0.7f, kStd);
            }
    for (const float s : {-1.0f, 1.0f}) { // shores, and a stage along either side
        for (int i = 0; i < 5; ++i) {
            const float z = -4.8f + 2.4f * static_cast<float>(i);
            pole(b, {s * 2.95f, -0.3f, z}, {s * 2.95f, 2.5f, z}), pole(b, {s * 2.85f, 0.0f, z + 0.5f}, {s * (hull(z / 6.1f, 0.6f) + 0.1f), 2.4f, z + 0.5f}, 0.07f);
        }
        b.box({s * 2.72f, 1.55f, 0}, {0.24f, 0.03f, 5.2f}, about(b, kBoard), kStd);
        pole(b, {s * 2.95f, 1.48f, -5.1f}, {s * 2.95f, 1.48f, 5.1f}, 0.045f);
    }
}

} // namespace ocean
