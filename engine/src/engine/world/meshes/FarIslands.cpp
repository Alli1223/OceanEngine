#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// What belongs to the volcanic, the snowy and the cherry blossom islands: landmarks, pools, animals and goods.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard;
const vec3 kVermilion{0.52f, 0.075f, 0.030f}, kInk{0.035f, 0.032f, 0.036f}, kGranite{0.34f, 0.335f, 0.32f}, kTimber{0.30f, 0.185f, 0.105f}, kGlow{1.0f, 0.78f, 0.42f}, kSnowWhite{0.80f, 0.84f, 0.90f}, kIronBand{0.055f, 0.055f, 0.060f};

vec3 around(float a, float r = 1.0f, float y = 0.0f) { return {r * std::cos(a), y, r * std::sin(a)}; }
std::function<vec3(vec3)> plain(vec3 c) { return [c](vec3) { return c; }; }
void ball(MeshBuilder& b, vec3 at, vec3 radii, vec3 color, int detail = 2) { b.sphere(at, radii, detail, [=](vec3 d) { return color * (0.90f + 0.12f * d.y); }, kStd); }
void rod(MeshBuilder& b, std::vector<vec3> spine, std::vector<float> radius, vec3 color, int sides = 8, MeshMaterial mat = kStd) {
    b.tube(spine, radius, sides, [&](int, int) { return color; }, mat, true, true);
}
// A flat disc with a ragged edge, seen from above.
void disc(MeshBuilder& b, vec3 at, float r, vec3 color, MeshMaterial mat, int sides, float ragged = 0.0f, float turn = 0.0f) {
    const auto edge = [&](int i) {
        const float a = turn + 2.0f * kPi * static_cast<float>(i % sides) / static_cast<float>(sides);
        return at + around(a, r * (1.0f + ragged * std::sin(3.0f * a + 1.0f) + 0.5f * ragged * std::sin(7.0f * a)));
    };
    for (int i = 0; i < sides; ++i) b.flatTri(edge(i + 1), edge(i), at, color, mat);
}
void boulder(MeshBuilder& b, vec3 at, vec3 radii, vec3 color) {
    const uint32_t seed = b.rng().next();
    b.sphere(at, radii, 1, [&, seed](vec3 d) { return color * (0.78f + 0.24f * d.y + 0.14f * static_cast<float>(hash32(seed + static_cast<uint32_t>((d.x + 2.0f) * 41.0f)) & 7u) / 7.0f); }, kStd,
             [seed](vec3 d) { return 0.9f + 0.2f * std::sin(static_cast<float>(seed & 15u) + 4.0f * d.x) * std::cos(3.0f * d.z + 2.0f * d.y); }, true);
}
// Stones about a pool. They reach well into the ground, which is never quite level.
void rim(MeshBuilder& b, float r, int count, float height, vec3 stone) {
    for (int i = 0; i < count; ++i) {
        const float a = 2.0f * kPi * (static_cast<float>(i) + b.rng().range(-0.2f, 0.2f)) / static_cast<float>(count), s = kPi * r / static_cast<float>(count) * b.rng().range(1.05f, 1.35f);
        boulder(b, around(a, r + 0.10f, height * b.rng().range(0.1f, 0.35f)), {s, height * b.rng().range(0.75f, 1.05f), s * 0.9f}, jitterColor(b.rng(), stone, 0.18f));
        boulder(b, around(a + 0.1f, r + 0.05f, -0.45f), {s * 1.15f, 0.55f, s}, stone * 0.75f);
    }
}
void smoke(MeshBuilder& b, int puffs, vec3 color, float reach) { // climbs from the origin (mesh.glsl), so far that it has to say so
    for (int i = 0; i < puffs; ++i) {
        const uint32_t first = b.vertexCount();
        b.sphere({0, 0, 0}, {0.42f, 0.38f, 0.42f}, 2, [=](vec3 d) { return color * (0.84f + 0.16f * d.y); }, MeshMaterial::Smoke,
                 [i](vec3 d) { return 1.0f + 0.16f * std::sin(d.x * 5.0f + static_cast<float>(i)) * std::cos(d.z * 4.0f + d.y * 3.0f); });
        b.setSway(first, [i, puffs](vec3) { return static_cast<float>(i) / static_cast<float>(puffs); });
    }
    const uint32_t far = b.vertex({0, reach, 0}, {0, 1, 0}, color, MeshMaterial::Smoke);
    b.tri(far, far, far);
}
// Tiled roof of a square tower, its corners turned up.
void pagodaRoof(MeshBuilder& b, float y, float inner, float outer, float rise, vec3 tile) {
    constexpr int kSteps = 5;
    for (int side = 0; side < 4; ++side) {
        const float a = 0.5f * kPi * static_cast<float>(side);
        const vec3 out = around(a), along = around(a + 0.5f * kPi);
        const auto at = [&](float u, float v) { // u across, -1..1; v from the edge up, 0..1
            const float r = glm::mix(outer, inner, v), lift = 0.34f * std::pow(std::abs(u), 3.0f) * (1.0f - v) * (1.0f - v);
            return out * r + along * (u * r) + vec3(0, y + rise * std::pow(v, 1.6f) + lift, 0);
        };
        for (int i = 0; i < 2 * kSteps; ++i)
            for (int k = 0; k < 4; ++k) {
                const float u0 = static_cast<float>(i) / kSteps - 1.0f, u1 = u0 + 1.0f / kSteps, v0 = 0.25f * static_cast<float>(k), v1 = v0 + 0.25f;
                b.flatQuad(at(u0, v0), at(u0, v1), at(u1, v1), at(u1, v0), jitterColor(b.rng(), tile, 0.12f) * (k % 2 ? 0.9f : 1.05f), kStd);
                if (k == 0) {
                    const vec3 down{0, 0.10f, 0}, in = 0.12f * (inner - outer) * out;
                    b.flatQuad(at(u0, 0) - down, at(u0, 0), at(u1, 0), at(u1, 0) - down, kVermilion, kStd);
                    b.flatQuad(at(u1, 0) - down, at(u1, 0.6f) - down + in, at(u0, 0.6f) - down + in, at(u0, 0) - down, kTimber * 0.7f, kStd);
                }
            }
    }
}
void hexColumn(MeshBuilder& b, vec3 foot, float r, float h, vec3 color) {
    const auto corner = [&](int i, float y) { return foot + around(kPi / 3.0f * static_cast<float>(i), r, y); };
    for (int i = 0; i < 6; ++i) {
        const vec3 c = color * (0.82f + 0.09f * static_cast<float>(i % 3));
        b.flatQuad(corner(i + 1, -0.8f), corner(i, -0.8f), corner(i, h), corner(i + 1, h), c, kStd);
        b.flatTri(corner(i + 1, h), corner(i, h), foot + vec3(0, h, 0), color * 1.35f, kStd);
    }
}
void openCrate(MeshBuilder& b, float w, float d, float h, vec3 wood) {
    const uint32_t index = b.indexCount();
    b.box({0, 0.015f, 0}, {w, 0.015f, d}, wood * 0.7f, kStd);
    for (float y = 0.045f; y < h; y += 0.075f)
        for (const float s : {-1.0f, 1.0f}) b.box({0, y, s * d}, {w, 0.031f, 0.010f}, jitterColor(b.rng(), wood, 0.10f), kStd), b.box({s * w, y, 0}, {0.010f, 0.031f, d}, jitterColor(b.rng(), wood, 0.10f), kStd);
    for (const float x : {-1.0f, 1.0f})
        for (const float z : {-1.0f, 1.0f}) b.box({x * (w - 0.015f), 0.5f * h, z * (d - 0.015f)}, {0.022f, 0.5f * h, 0.022f}, wood * 0.8f, kStd);
    b.grainWood(index);
}
void shard(MeshBuilder& b, vec3 foot, vec3 tip, float r, vec3 color, MeshMaterial mat, int sides = 5) { // a crystal
    const vec3 axis = glm::normalize(tip - foot), u = anyPerpendicular(axis), v = glm::cross(axis, u), neck = glm::mix(foot, tip, 0.68f);
    const auto ring = [&](vec3 c, int i, float s) { const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(sides); return c + (u * std::cos(a) + v * std::sin(a)) * (r * s); };
    for (int i = 0; i < sides; ++i) {
        const vec3 c = color * (i % 2 ? 0.75f : 1.15f);
        b.flatQuad(ring(foot, i, 0.8f), ring(foot, i + 1, 0.8f), ring(neck, i + 1, 1.0f), ring(neck, i, 1.0f), c, mat);
        b.flatTri(ring(neck, i, 1.0f), ring(neck, i + 1, 1.0f), tip, c * 1.25f, mat);
    }
}
} // namespace

// --- Volcanic
void meshCraterSmoke(MeshBuilder& b) { smoke(b, 26, {0.20f, 0.185f, 0.19f}, 7.0f); }
void meshSteam(MeshBuilder& b) { smoke(b, 9, {0.86f, 0.88f, 0.90f}, 4.0f); }
void meshBasalt(MeshBuilder& b) { // columns, as if somebody had stacked them
    const float r = 0.30f;
    for (int row = -3; row <= 3; ++row)
        for (int i = -3; i <= 3; ++i) {
            const vec3 at{1.732f * r * (static_cast<float>(i) + (row & 1 ? 0.5f : 0.0f)), 0, 1.5f * r * static_cast<float>(row)};
            const float d = glm::length(at);
            if (d > 1.35f || b.rng().chance(0.10f)) continue;
            hexColumn(b, at, r * 0.985f, std::max(2.9f * (1.0f - 0.55f * d) + b.rng().range(-0.45f, 0.45f) + 0.4f * at.x, 0.25f), jitterColor(b.rng(), {0.115f, 0.112f, 0.122f}, 0.14f));
        }
}
void meshLavaBomb(MeshBuilder& b) {
    b.sphere({0, 0, 0}, vec3(0.42f), 2, plain({0.10f, 0.05f, 0.04f}), kStd, [](vec3 d) { return 0.9f + 0.14f * std::sin(5.0f * d.x + 3.0f * d.y) * std::cos(4.0f * d.z); }, true);
    b.sphere({0, 0, 0}, vec3(0.455f), 1, plain({0.60f, 0.12f, 0.010f}), MeshMaterial::Flame, [](vec3 d) { return 0.92f - 0.12f * std::sin(5.0f * d.x + 3.0f * d.y) * std::cos(4.0f * d.z); });
}
void meshHotSpring(MeshBuilder& b) { // its water stands kSpringWater above the ground around it
    disc(b, {0, 0.40f, 0}, 1.95f, {0.12f, 0.46f, 0.45f}, MeshMaterial::Metal, 28);
    disc(b, {0, 0.405f, 0}, 1.05f, {0.17f, 0.56f, 0.52f}, MeshMaterial::Metal, 20, 0.12f);
    rim(b, 1.95f, 17, 0.50f, {0.21f, 0.19f, 0.185f});
    for (int i = 0; i < 5; ++i) ball(b, around(1.3f * static_cast<float>(i) + 0.4f, 2.32f, 0.02f), {0.16f, 0.05f, 0.13f}, {0.62f, 0.50f, 0.10f}, 1); // sulphur
}

// --- Snowy
void meshIceFloe(MeshBuilder& b) {
    constexpr int kSides = 11;
    std::array<vec3, kSides> top;
    for (int i = 0; i < kSides; ++i) top[static_cast<size_t>(i)] = around(2.0f * kPi * static_cast<float>(i) / kSides, b.rng().range(1.75f, 2.35f), 0.34f);
    for (size_t i = 0; i < kSides; ++i) {
        const vec3 p = top[i], q = top[(i + 1) % kSides], pd = p * vec3(1.05f, 0, 1.05f) + vec3(0, -0.55f, 0), qd = q * vec3(1.05f, 0, 1.05f) + vec3(0, -0.55f, 0), pm = p * vec3(0.96f, 0, 0.96f) + vec3(0, 0.40f, 0), qm = q * vec3(0.96f, 0, 0.96f) + vec3(0, 0.40f, 0);
        b.flatQuad(qd, pd, p, q, vec3(0.26f, 0.50f, 0.62f) * (i % 2 ? 0.92f : 1.06f), kStd);
        b.flatQuad(q, p, pm, qm, {0.60f, 0.74f, 0.82f}, kStd);
        b.flatTri(qm, pm, {0, 0.42f, 0}, kSnowWhite, kStd);
    }
    boulder(b, {0.9f, 0.42f, -0.5f}, {0.42f, 0.30f, 0.36f}, {0.50f, 0.68f, 0.78f});
}
void meshSnowman(MeshBuilder& b) {
    for (const auto& [y, r] : {std::pair(0.36f, 0.46f), std::pair(0.98f, 0.33f), std::pair(1.45f, 0.235f)}) ball(b, {0, y, 0}, {r, 0.94f * r, r}, kSnowWhite, 3);
    b.cone({0, 1.45f, 0.21f}, {0.02f, 1.42f, 0.50f}, 0.042f, 7, {0.80f, 0.26f, 0.03f}, kStd);
    for (const float s : {-1.0f, 1.0f}) {
        ball(b, {s * 0.085f, 1.53f, 0.205f}, vec3(0.026f), kInk, 1);
        const vec3 hand{s * 0.82f, 1.32f, 0.12f};
        rod(b, {{s * 0.28f, 1.02f, 0}, hand}, {0.022f, 0.014f}, kTimber, 5);
        for (const float k : {-0.10f, 0.12f}) rod(b, {glm::mix(vec3(s * 0.28f, 1.02f, 0), hand, 0.8f), hand + vec3(s * 0.05f, 0.08f + k, k)}, {0.013f, 0.008f}, kTimber, 4);
    }
    for (int i = -2; i <= 2; ++i) ball(b, {0.040f * static_cast<float>(i), 1.365f + 0.008f * static_cast<float>(i * i), 0.218f - 0.003f * static_cast<float>(i * i)}, vec3(0.015f), kInk, 1);
    for (const float y : {0.86f, 1.00f, 1.13f}) ball(b, {0, y, 0.315f - 0.6f * std::abs(y - 0.98f) * std::abs(y - 0.98f)}, vec3(0.026f), kInk, 1);
    std::vector<vec3> scarf; // round the neck
    for (int i = 0; i <= 18; ++i) scarf.push_back(around(2.0f * kPi * static_cast<float>(i) / 18.0f, 0.225f, 1.25f));
    rod(b, scarf, std::vector<float>(scarf.size(), 0.050f), {0.56f, 0.06f, 0.05f}, 7);
    b.box({0.13f, 1.07f, 0.29f}, {0.052f, 0.20f, 0.018f}, {0.56f, 0.06f, 0.05f}, kStd, {1, 0, -0.35f}, {0.12f, 1, -0.2f});
    rod(b, {{0, 1.63f, 0}, {0, 1.655f, 0}}, {0.29f, 0.28f}, kInk * 1.3f, 16);
    rod(b, {{0, 1.65f, 0}, {0, 1.90f, 0}}, {0.180f, 0.195f}, kInk * 1.3f, 16);
    rod(b, {{0, 1.665f, 0}, {0, 1.71f, 0}}, {0.187f, 0.189f}, {0.56f, 0.06f, 0.05f}, 16);
}
void meshPenguin(MeshBuilder& b) { // looks along +Z
    const vec3 coat{0.030f, 0.036f, 0.050f}, white{0.80f, 0.80f, 0.76f}, gold{0.90f, 0.46f, 0.05f}, horn{0.72f, 0.26f, 0.05f};
    b.sphere({0, 0.40f, 0}, {0.185f, 0.36f, 0.175f}, 3, [&](vec3 d) { return d.z > 0.22f + 0.25f * std::abs(d.x) - 0.12f * d.y ? white : coat; }, kStd, [](vec3 d) { return 1.0f - 0.10f * std::max(d.y, 0.0f); });
    b.sphere({0, 0.80f, 0.025f}, {0.112f, 0.115f, 0.120f}, 3, [&](vec3 d) { return std::abs(d.x) > 0.62f && d.y < 0.35f && d.z > -0.45f ? gold : d.y < -0.55f && d.z > 0.2f ? gold * 1.05f : coat; }, kStd);
    b.cone({0, 0.795f, 0.125f}, {0, 0.765f, 0.255f}, 0.030f, 7, horn, kStd);
    for (const float s : {-1.0f, 1.0f}) {
        ball(b, {s * 0.058f, 0.835f, 0.118f}, vec3(0.014f), vec3(0.9f), 1), ball(b, {s * 0.060f, 0.835f, 0.129f}, vec3(0.009f), kInk * 0.4f, 1);
        const uint32_t flipper = b.vertexCount(); // held out a little: it flaps them as it walks
        b.flatQuad({s * 0.15f, 0.60f, 0.07f}, {s * 0.33f, 0.30f, 0.03f}, {s * 0.30f, 0.27f, -0.05f}, {s * 0.15f, 0.58f, -0.08f}, coat * 1.5f, MeshMaterial::Wing);
        b.flatQuad({s * 0.15f, 0.58f, -0.08f}, {s * 0.29f, 0.27f, -0.05f}, {s * 0.32f, 0.30f, 0.03f}, {s * 0.14f, 0.60f, 0.07f}, white * 0.8f, MeshMaterial::Wing);
        b.setSway(flipper, [](vec3 p) { return 0.35f * std::max(std::abs(p.x) - 0.15f, 0.0f); });
        const uint32_t foot = b.vertexCount();
        b.sphere({s * 0.085f, 0.022f, 0.07f}, {0.055f, 0.024f, 0.105f}, 1, plain(horn), MeshMaterial::Leg);
        b.setSway(foot, [s](vec3) { return 0.14f * s; });
    }
    b.cone({0, 0.13f, -0.12f}, {0, 0.03f, -0.27f}, 0.065f, 5, coat, kStd, true);
}
void meshSeal(MeshBuilder& b) { // lies on its belly with its head up, looking along +Z
    const vec3 coat{0.24f, 0.245f, 0.27f}, pale{0.52f, 0.52f, 0.52f};
    const std::vector<vec3> spine{{0, 0.10f, -0.98f}, {0, 0.13f, -0.80f}, {0, 0.23f, -0.40f}, {0, 0.29f, 0.05f}, {0, 0.32f, 0.38f}, {0, 0.44f, 0.62f}, {0, 0.60f, 0.72f}};
    b.tube(spine, {0.05f, 0.09f, 0.225f, 0.295f, 0.250f, 0.165f, 0.125f}, 16, [&](int ring, int s) { return (ring * 7 + s * 5) % 9 == 0 ? coat * 0.55f : (ring + s) % 5 == 0 ? coat * 1.2f : coat; }, kStd, true, true);
    b.sphere({0, 0.20f, 0.02f}, {0.245f, 0.17f, 0.62f}, 2, plain(pale), kStd);
    b.sphere({0, 0.66f, 0.77f}, {0.128f, 0.120f, 0.145f}, 3, [&](vec3 d) { return d.y < -0.35f ? pale : coat * 1.08f; }, kStd);
    for (const float s : {-1.0f, 1.0f}) {
        ball(b, {s * 0.036f, 0.630f, 0.895f}, {0.044f, 0.036f, 0.040f}, pale * 1.15f, 2);
        ball(b, {s * 0.066f, 0.705f, 0.872f}, vec3(0.024f), {0.012f, 0.010f, 0.012f}, 2), ball(b, {s * 0.062f, 0.714f, 0.892f}, vec3(0.006f), vec3(0.95f), 1);
        for (const float k : {-0.02f, 0.01f}) rod(b, {{s * 0.055f, 0.630f + k, 0.915f}, {s * 0.155f, 0.620f + 2.0f * k, 0.925f}}, {0.0035f, 0.002f}, vec3(0.75f), 3);
        const uint32_t start = b.vertexCount();
        b.sphere({0, 0, 0}, {0.17f, 0.030f, 0.085f}, 2, plain(coat * 0.7f), kStd);
        b.place(start, {s * 0.33f, 0.05f, 0.34f}, s * 0.5f);
        const uint32_t tail = b.vertexCount();
        b.sphere({0, 0, 0}, {0.060f, 0.022f, 0.17f}, 2, plain(coat * 0.7f), kStd);
        b.place(tail, {s * 0.08f, 0.09f, -1.08f}, -s * 0.45f);
    }
    ball(b, {0, 0.662f, 0.922f}, {0.022f, 0.016f, 0.014f}, {0.015f, 0.012f, 0.014f}, 1);
}

// --- Cherry blossom
void meshStoneLantern(MeshBuilder& b) { // its light is kStoneLight up
    const auto block = [&](float y0, float y1, float w0, float w1, vec3 c) { b.tube({{0, y0, 0}, {0, y1, 0}}, {w0, w1}, 6, [=](int, int s) { return c * (s % 2 ? 0.92f : 1.05f); }, kStd, true, true); };
    block(-0.30f, 0.14f, 0.30f, 0.28f, kGranite * 0.9f), block(0.14f, 0.22f, 0.24f, 0.16f, kGranite);
    block(0.22f, 0.82f, 0.105f, 0.095f, kGranite), block(0.82f, 0.94f, 0.12f, 0.25f, kGranite * 1.05f);
    b.box({0, 1.07f, 0}, {0.125f, 0.12f, 0.125f}, kGlow, MeshMaterial::Lamp);
    for (const float x : {-1.0f, 1.0f})
        for (const float z : {-1.0f, 1.0f}) b.box({0.135f * x, 1.07f, 0.135f * z}, {0.030f, 0.135f, 0.030f}, kGranite, kStd);
    block(1.20f, 1.26f, 0.37f, 0.35f, kGranite * 1.08f), block(1.26f, 1.44f, 0.34f, 0.075f, kGranite);
    ball(b, {0, 1.50f, 0}, {0.062f, 0.085f, 0.062f}, kGranite * 1.1f, 1);
    ball(b, {0.16f, 1.31f, 0.13f}, {0.09f, 0.035f, 0.08f}, {0.13f, 0.20f, 0.06f}, 1); // moss
}
void meshTorii(MeshBuilder& b) { // one goes through along Z; kToriiPost apart
    for (const float s : {-1.0f, 1.0f}) {
        rod(b, {{s * 1.72f, -0.5f, 0}, {s * 1.60f, 3.45f, 0}}, {0.195f, 0.155f}, kVermilion, 14);
        rod(b, {{s * 1.73f, -0.5f, 0}, {s * 1.715f, 0.32f, 0}}, {0.225f, 0.215f}, kInk, 14);
    }
    b.box({0, 2.72f, 0}, {2.02f, 0.115f, 0.085f}, kVermilion, kStd);
    b.box({0, 3.05f, 0}, {0.13f, 0.24f, 0.05f}, {0.55f, 0.36f, 0.08f}, kStd);
    for (int i = -6; i < 6; ++i) { // the lintels bend up towards their ends
        const auto at = [](int k) { const float x = static_cast<float>(k) / 6.0f; return vec3(2.62f * x, 3.52f + 0.30f * x * x, 0); };
        const vec3 mid = 0.5f * (at(i) + at(i + 1)), way = at(i + 1) - at(i);
        b.box(mid, {0.51f * glm::length(way), 0.115f, 0.13f}, kVermilion * 1.05f, kStd, way);
        b.box(mid + vec3(0, 0.185f, 0), {0.515f * glm::length(way), 0.075f, 0.22f}, kInk, kStd, way);
    }
}
void meshPagoda(MeshBuilder& b) {
    const vec3 wall{0.66f, 0.60f, 0.49f}, tile{0.095f, 0.115f, 0.125f};
    b.box({0, -0.35f, 0}, {3.0f, 0.75f, 3.0f}, kGranite * 0.85f, kStd);
    b.box({0, 0.45f, 0}, {2.7f, 0.10f, 2.7f}, kGranite * 1.05f, kStd);
    for (int i = 0; i < 3; ++i) b.box({0, 0.36f - 0.24f * static_cast<float>(i), 2.85f + 0.32f * static_cast<float>(i)}, {0.8f, 0.14f, 0.34f}, kGranite, kStd);
    float y = 0.55f;
    for (int floor = 0; floor < 3; ++floor) {
        const float k = static_cast<float>(floor), w = 1.95f - 0.38f * k, h = 2.35f - 0.25f * k;
        b.box({0, y + 0.5f * h, 0}, {w - 0.05f, 0.5f * h, w - 0.05f}, wall, kStd);
        for (int side = 0; side < 4; ++side) {
            const float a = 0.5f * kPi * static_cast<float>(side);
            const vec3 out = around(a), along = around(a + 0.5f * kPi);
            for (const float s : {-1.0f, -0.42f, 0.42f, 1.0f}) b.box(out * (w - 0.02f) + along * (s * (w - 0.07f)) + vec3(0, y + 0.5f * h, 0), {0.075f, 0.5f * h, 0.075f}, kVermilion, kStd);
            for (const float t : {0.05f, 0.80f}) b.box(out * w + vec3(0, y + t * h, 0), {0.055f, 0.06f, w}, kVermilion * 0.9f, kStd);
            if (floor > 0 || side != 1) { // paper windows, lit at night
                b.box(out * (w - 0.03f) + vec3(0, y + 0.44f * h, 0), {0.03f, 0.27f * h, 0.33f * w}, kGlow, MeshMaterial::Lamp);
                for (int g = -2; g <= 2; ++g) b.box(out * (w + 0.01f) + along * (0.155f * w * static_cast<float>(g)) + vec3(0, y + 0.44f * h, 0), {0.018f, 0.27f * h, 0.014f}, kTimber * 0.5f, kStd);
                b.box(out * (w + 0.01f) + vec3(0, y + 0.44f * h, 0), {0.018f, 0.014f, 0.33f * w}, kTimber * 0.5f, kStd);
            } else {
                for (const float s : {-1.0f, 1.0f}) b.box(out * (w + 0.01f) + along * (s * 0.17f * w) + vec3(0, y + 0.42f * h, 0), {0.035f, 0.37f * h, 0.162f * w}, kTimber * 0.8f, kStd), ball(b, out * (w + 0.055f) + along * (s * 0.05f * w) + vec3(0, y + 0.42f * h, 0), vec3(0.035f), {0.58f, 0.40f, 0.10f}, 1);
            }
        }
        y += h;
        pagodaRoof(b, y - 0.22f, w - 0.36f, w + 1.05f, floor == 2 ? 1.55f : 0.72f, tile);
        y += 0.42f;
    }
    const float top = y + 0.85f;
    rod(b, {{0, top - 0.4f, 0}, {0, top + 2.0f, 0}}, {0.07f, 0.03f}, {0.55f, 0.38f, 0.10f}, 8);
    for (int i = 0; i < 5; ++i) {
        const float r = 0.27f - 0.03f * static_cast<float>(i), h = top + 0.25f + 0.24f * static_cast<float>(i);
        std::vector<vec3> ring;
        for (int k = 0; k <= 14; ++k) ring.push_back(around(2.0f * kPi * static_cast<float>(k) / 14.0f, r, h));
        rod(b, ring, std::vector<float>(ring.size(), 0.030f), {0.55f, 0.38f, 0.10f}, 6);
    }
    ball(b, {0, top + 2.04f, 0}, vec3(0.10f), {0.62f, 0.43f, 0.11f}, 2);
}
void meshKoiPond(MeshBuilder& b) {
    disc(b, {0, 0.12f, 0}, 3.0f, {0.030f, 0.115f, 0.105f}, MeshMaterial::Metal, 32, 0.02f);
    disc(b, {0.2f, 0.123f, -0.1f}, 1.9f, {0.022f, 0.090f, 0.090f}, MeshMaterial::Metal, 24, 0.08f);
    rim(b, 3.0f, 23, 0.30f, kGranite * 0.85f);
    const auto lily = [&](vec3 at, float r, float turn) {
        constexpr int kSides = 14;
        for (int i = 1; i < kSides; ++i) { // with a notch
            const float a = turn + 2.0f * kPi * static_cast<float>(i) / kSides, e = a + 2.0f * kPi / kSides;
            b.flatTri(at + around(e, r, 0.006f), at + around(a, r, 0.006f), at, vec3(0.085f, 0.22f, 0.065f) * (i % 2 ? 0.92f : 1.08f), MeshMaterial::Foliage);
        }
    };
    for (int i = 0; i < 9; ++i) {
        const float a = 2.4f * static_cast<float>(i) + 0.4f;
        const vec3 at = around(a, b.rng().range(1.9f, 2.6f), 0.14f);
        lily(at, b.rng().range(0.20f, 0.34f), b.rng().range(0.0f, 6.0f));
        if (i % 3) continue;
        for (int ring = 0; ring < 2; ++ring) // a lotus
            for (int k = 0; k < 7; ++k) {
                const float p = 2.0f * kPi * (static_cast<float>(k) + 0.5f * static_cast<float>(ring)) / 7.0f, r = ring ? 0.085f : 0.15f, h = ring ? 0.17f : 0.10f;
                b.flatTri(at + around(p - 0.35f, 0.4f * r, 0.035f), at + around(p, r, h), at + around(p + 0.35f, 0.4f * r, 0.035f), vec3(0.90f, 0.46f, 0.60f) * (ring ? 1.1f : 0.95f), MeshMaterial::Foliage, {0, 1.2f, 0});
            }
        ball(b, at + vec3(0, 0.07f, 0), {0.032f, 0.04f, 0.032f}, {0.85f, 0.62f, 0.12f}, 1);
    }
    boulder(b, {-1.0f, 0.12f, 0.9f}, {0.38f, 0.24f, 0.30f}, kGranite * 0.8f); // for a frog to sit on
}
void meshKoi(MeshBuilder& b) { // its back at y = 0
    const vec3 white{0.82f, 0.78f, 0.72f}, orange{0.80f, 0.21f, 0.03f};
    b.sphere({0, -0.045f, 0}, {0.062f, 0.055f, 0.23f}, 3, [&](vec3 d) { return std::sin(6.5f * d.z + 3.0f * d.x + 0.8f) > 0.05f ? orange : white; }, MeshMaterial::FishBody);
    b.flatTri({0, -0.02f, -0.20f}, {0.075f, -0.01f, -0.36f}, {-0.075f, -0.01f, -0.36f}, orange, MeshMaterial::FishBody, {0, 2, 0});
    for (const float s : {-1.0f, 1.0f}) b.flatTri({s * 0.05f, -0.03f, 0.10f}, {s * 0.15f, -0.02f, 0.02f}, {s * 0.05f, -0.03f, 0.02f}, white, MeshMaterial::FishBody, {0, 2, 0});
    b.setSway(0, [](vec3 p) { return std::clamp((0.18f - p.z) / 0.5f, 0.0f, 1.0f); });
}

// --- Goods, on y = 0
void meshObsidianCrate(MeshBuilder& b) {
    openCrate(b, 0.27f, 0.19f, 0.20f, kTimber * 1.3f);
    for (int i = 0; i < 11; ++i) {
        const float a = 2.4f * static_cast<float>(i), r = 0.05f * std::sqrt(static_cast<float>(i));
        const vec3 at{1.25f * r * std::cos(a), 0.05f, 0.85f * r * std::sin(a)};
        shard(b, at, at + vec3(0.35f * std::cos(a) * r + 0.02f, b.rng().range(0.19f, 0.30f), 0.35f * std::sin(a) * r), b.rng().range(0.045f, 0.065f), {0.040f, 0.030f, 0.055f}, MeshMaterial::Metal);
    }
}
void meshPepperCrate(MeshBuilder& b) {
    openCrate(b, 0.28f, 0.20f, 0.18f, kTimber * 1.5f);
    b.box({0, 0.09f, 0}, {0.268f, 0.085f, 0.188f}, {0.40f, 0.025f, 0.012f}, kStd); // more of them
    for (int i = 0; i < 34; ++i) {
        const vec3 at{b.rng().range(-0.22f, 0.22f), 0.17f + b.rng().range(0.0f, 0.06f), b.rng().range(-0.14f, 0.14f)};
        const float a = b.rng().range(0.0f, 6.28f);
        const vec3 way = around(a, 0.085f, b.rng().range(-0.02f, 0.03f)), c = i % 6 ? vec3(0.62f, 0.035f, 0.015f) : vec3(0.78f, 0.30f, 0.02f);
        rod(b, {at - way * 0.4f, at + way * 0.3f, at + way}, {0.021f, 0.018f, 0.003f}, c, 6);
        rod(b, {at - way * 0.4f, at - way * 0.75f + vec3(0, 0.012f, 0)}, {0.009f, 0.005f}, {0.12f, 0.26f, 0.05f}, 4);
    }
}
void meshFurBale(MeshBuilder& b) {
    for (int i = 0; i < 4; ++i) {
        const float y = 0.05f + 0.088f * static_cast<float>(i);
        const vec3 c = i % 2 ? vec3(0.25f, 0.135f, 0.065f) : vec3(0.50f, 0.42f, 0.33f);
        b.sphere({0, y, 0}, {0.33f, 0.062f, 0.22f}, 3, [=](vec3 d) { return c * (0.8f + 0.25f * d.y + 0.12f * std::sin(23.0f * d.x) * std::sin(19.0f * d.z)); }, kStd,
                 [i](vec3 d) { return 0.95f + 0.10f * std::sin(9.0f * d.x + static_cast<float>(i)) * std::cos(8.0f * d.z) + 0.03f * std::sin(31.0f * (d.x + d.z)); });
    }
    for (const float x : {-0.14f, 0.14f}) rod(b, {{x, 0.015f, 0.185f}, {x, 0.16f, 0.218f}, {x, 0.335f, 0.150f}, {x, 0.375f, 0.0f}, {x, 0.335f, -0.150f}, {x, 0.16f, -0.218f}, {x, 0.015f, -0.185f}}, std::vector<float>(7, 0.013f), {0.44f, 0.34f, 0.20f}, 6);
}
void meshIceBlock(MeshBuilder& b) { // in straw, so that it lasts
    openCrate(b, 0.27f, 0.21f, 0.12f, kTimber * 1.4f);
    b.box({0, 0.055f, 0}, {0.258f, 0.055f, 0.198f}, {0.50f, 0.37f, 0.14f}, kStd);
    for (int i = 0; i < 40; ++i) {
        const float a = b.rng().range(0.0f, 6.28f);
        const vec3 at{b.rng().range(-0.24f, 0.24f), 0.115f, b.rng().range(-0.18f, 0.18f)}, w = around(a, 0.07f, 0.03f);
        b.flatTri(at - w, at + w, at + around(a + 1.57f, 0.012f), vec3(0.62f, 0.47f, 0.19f) * b.rng().range(0.8f, 1.15f), kStd, {0, 1, 0});
    }
    b.box({0.01f, 0.235f, 0}, {0.195f, 0.135f, 0.140f}, {0.42f, 0.66f, 0.76f}, MeshMaterial::Metal, {1, 0, 0.08f});
    b.box({0.01f, 0.372f, 0}, {0.170f, 0.004f, 0.115f}, {0.72f, 0.86f, 0.92f}, MeshMaterial::Metal, {1, 0, 0.08f});
}
void meshTeaChest(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    b.box({0, 0.175f, 0}, {0.235f, 0.165f, 0.185f}, {0.42f, 0.265f, 0.140f}, kStd);
    b.box({0, 0.352f, 0}, {0.245f, 0.016f, 0.195f}, {0.36f, 0.225f, 0.120f}, kStd);
    b.grainWood(index);
    for (const float x : {-1.0f, 1.0f})
        for (const float z : {-1.0f, 1.0f}) b.box({0.226f * x, 0.18f, 0.176f * z}, {0.018f, 0.178f, 0.018f}, kIronBand * 1.6f, kStd);
    for (const float s : {-1.0f, 1.0f}) { // a leaf in a red round
        const vec3 at{0, 0.185f, s * 0.186f};
        for (int i = 0; i < 16; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / 16.0f, e = a + 2.0f * kPi / 16.0f;
            const vec3 p{0.095f * std::cos(a), 0.095f * std::sin(a), 0}, q{0.095f * std::cos(e), 0.095f * std::sin(e), 0};
            if (s > 0) b.flatTri(at, at + p, at + q, kVermilion, kStd);
            else b.flatTri(at, at + q, at + p, kVermilion, kStd);
        }
        const vec3 up = at + vec3(0, 0, s * 0.003f);
        for (const float k : {-1.0f, 1.0f}) {
            const vec3 tip{0.045f, 0.055f, 0}, wide = vec3(-0.012f * k, 0.030f * k, 0) * 0.9f;
            if (s * k > 0) b.flatTri(up - tip, up + tip, up + wide, {0.72f, 0.66f, 0.48f}, kStd);
            else b.flatTri(up + tip, up - tip, up + wide, {0.72f, 0.66f, 0.48f}, kStd);
        }
    }
    rod(b, {{-0.09f, 0.365f, 0}, {-0.07f, 0.405f, 0}, {0.07f, 0.405f, 0}, {0.09f, 0.365f, 0}}, std::vector<float>(4, 0.012f), {0.44f, 0.34f, 0.20f}, 6);
}
void meshSilkRolls(MeshBuilder& b) {
    const std::array<vec3, 6> dye{{{0.62f, 0.10f, 0.16f}, {0.80f, 0.42f, 0.52f}, {0.09f, 0.20f, 0.42f}, {0.72f, 0.50f, 0.13f}, {0.14f, 0.36f, 0.26f}, {0.70f, 0.64f, 0.54f}}};
    for (int i = 0; i < 6; ++i) {
        const int row = i < 3 ? 0 : i < 5 ? 1 : 2;
        const float x = 0.155f * (static_cast<float>(i < 3 ? i - 1 : i < 5 ? i - 3 : 0) + (row == 1 ? -0.5f : 0.0f)), y = 0.078f + 0.133f * static_cast<float>(row);
        const vec3 c = dye[static_cast<size_t>(i)];
        b.tube({{x, y, -0.30f}, {x, y, -0.29f}, {x, y, 0.29f}, {x, y, 0.30f}}, {0.060f, 0.076f, 0.076f, 0.060f}, 14, [=](int, int s) { return c * (s % 7 == 0 ? 1.35f : 1.0f); }, MeshMaterial::Metal, true, true);
        b.tube({{x, y, -0.29f}, {x, y, -0.30f}}, {0.076f, 0.060f}, 14, [=](int, int) { return c * 0.8f; }, MeshMaterial::Metal, true, true);
        rod(b, {{x, y, 0.28f}, {x, y, 0.345f}}, {0.020f, 0.020f}, kTimber, 7);
        rod(b, {{x, y, -0.28f}, {x, y, -0.345f}}, {0.020f, 0.020f}, kTimber, 7);
    }
    for (const float z : {-0.17f, 0.17f}) rod(b, {{-0.245f, 0.0f, z}, {-0.24f, 0.14f, z}, {-0.07f, 0.43f, z}, {0.07f, 0.43f, z}, {0.24f, 0.14f, z}, {0.245f, 0.0f, z}}, std::vector<float>(6, 0.011f), {0.62f, 0.52f, 0.34f}, 6);
}

} // namespace ocean
