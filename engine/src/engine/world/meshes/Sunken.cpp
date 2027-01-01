#include "engine/world/Noise.hpp"
#include "engine/world/Undersea.hpp"
#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// Wrecks, and the hollow rocks one can dive into. Their solids are in Undersea.cpp.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard, kWood = MeshMaterial::Wood;

void beam(MeshBuilder& b, vec3 from, vec3 to, float wide, float thick, vec3 color, vec3 up = {0, 1, 0}) {
    const vec3 way = to - from;
    if (std::abs(glm::dot(glm::normalize(way), up)) > 0.95f) up = {1, 0, 0};
    const vec3 side = glm::normalize(glm::cross(up, way));
    b.box(0.5f * (from + to), {0.5f * wide, 0.5f * thick, 0.5f * glm::length(way)}, color, kStd, side, glm::cross(glm::normalize(way), side));
}
} // namespace

void meshWreck(MeshBuilder& b) { // a small trader, broken open, with the bow at +Z; y = 0 is the sand
    Rng& rng = b.rng();
    const vec3 old{0.105f, 0.078f, 0.050f}, pale{0.17f, 0.135f, 0.090f}, green{0.055f, 0.105f, 0.050f};
    const auto wood = [&](float weed) { return glm::mix(glm::mix(old, pale, rng.uniform()), green, weed * rng.uniform()); };
    const auto beamAt = [](float z) { return z > 0.0f ? 2.25f * std::sqrt(std::max(1.0f - std::pow(z / 7.3f, 2.6f), 0.0f)) : 2.25f - 0.70f * std::pow(-z / 7.2f, 2.0f); };
    const auto hull = [&](float s, float z, float t) { // t: 0 at the keel, 1 at the rail
        const float w = beamAt(z), rail = 1.9f + 1.0f * std::pow(std::abs(z) / 7.2f, 2.2f);
        return vec3(s * w * std::sin(0.5f * kPi * std::min(1.25f * t, 1.0f)), -0.30f + (rail + 0.3f) * std::pow(t, 1.35f), z);
    };
    const auto gone = [](float s, float z, float t) { return s > 0.0f && z > -1.7f && z < 2.3f && t > 0.22f + 0.10f * std::abs(z - 0.3f); }; // where she struck
    // Ribs, all of them; planks where they still hold
    for (int i = 0; i < 17; ++i) {
        const float z = -6.8f + 0.82f * static_cast<float>(i);
        for (const float s : {-1.0f, 1.0f}) {
            const float end = gone(s, z, 0.9f) ? rng.range(0.45f, 0.8f) : 1.0f + rng.range(-0.05f, 0.12f);
            for (int k = 0; k < 7; ++k) {
                const float t0 = end * static_cast<float>(k) / 7.0f, t1 = end * static_cast<float>(k + 1) / 7.0f;
                beam(b, hull(s, z, t0) * vec3(0.95f, 1, 1), hull(s, z, t1) * vec3(0.95f, 1, 1), 0.15f, 0.13f, wood(0.3f), {0, 0, 1});
            }
        }
    }
    constexpr int kStrakes = 9, kLengths = 12;
    for (const float s : {-1.0f, 1.0f})
        for (int k = 0; k < kStrakes; ++k)
            for (int i = 0; i < kLengths; ++i) {
                const float z0 = -7.2f + 14.3f * static_cast<float>(i) / kLengths, z1 = -7.2f + 14.3f * static_cast<float>(i + 1) / kLengths, t0 = static_cast<float>(k) / kStrakes, t1 = (static_cast<float>(k) + 0.94f) / kStrakes;
                if (gone(s, 0.5f * (z0 + z1), t0) || (k > 2 && rng.chance(0.13f))) continue;
                const vec3 a = hull(s, z0, t0), c = hull(s, z1, t0), d = hull(s, z1, t1), e = hull(s, z0, t1), color = wood(k > 5 ? 0.9f : 0.35f);
                const vec3 out = glm::normalize(s * glm::cross(c - a, e - a) * -1.0f) * 0.045f;
                b.flatQuad(a + out, c + out, d + out, e + out, color, kStd), b.flatQuad(e - out, d - out, c - out, a - out, 0.6f * color, kStd);
                b.flatQuad(e + out, d + out, d - out, e - out, color, kStd);
            }
    beam(b, {0, -0.28f, -7.2f}, {0, -0.28f, 6.8f}, 0.28f, 0.34f, old);
    beam(b, {0, -0.2f, 6.8f}, {0, 3.3f, 7.7f}, 0.24f, 0.30f, old, {0, 0, 1});
    for (int i = 0; i < 6; ++i) beam(b, {-1.5f, -0.2f + 0.52f * static_cast<float>(i), -7.25f}, {1.5f, -0.2f + 0.52f * static_cast<float>(i), -7.25f}, 0.09f, 0.47f, wood(0.5f));
    for (int i = 0; i < 9; ++i) beam(b, {-1.0f + 0.25f * static_cast<float>(i), 0.25f, -6.9f}, {-1.0f + 0.25f * static_cast<float>(i), 0.25f, rng.range(1.5f, 5.0f)}, 0.22f, 0.07f, wood(0.2f)); // floor of the hold
    for (int i = 0; i < 12; ++i) { // the deck aft, over the cabin
        const float z = -7.0f + 0.27f * static_cast<float>(i), w = beamAt(z) * 0.96f;
        if (i > 8 && rng.chance(0.4f)) continue;
        beam(b, {-w, 2.72f, z}, {i > 8 ? rng.range(-0.4f, w) : w, 2.72f, z}, 0.24f, 0.08f, wood(0.8f));
    }
    for (const float z : {2.9f, 4.2f, 5.3f}) beam(b, {-beamAt(z), 1.8f, z}, {beamAt(z), 1.8f, z}, 0.16f, 0.16f, wood(0.5f));
    // The mast still stands, askew, and its top shows above the waves; the yard has come down with some of the sail
    const vec3 foot{0, 0.1f, 1.4f}, top{1.9f, 12.9f, 0.2f};
    b.tube({foot, glm::mix(foot, top, 0.5f), top}, {0.19f, 0.15f, 0.09f}, 9, [&](int, int) { return pale * 0.8f; }, kStd, true, true);
    b.tube({{-3.6f, 2.5f, 3.2f}, {0.2f, 2.35f, 1.7f}, {3.9f, 0.35f, 0.3f}}, {0.07f, 0.11f, 0.07f}, 8, [&](int, int) { return pale * 0.7f; }, kStd, true, true);
    for (int i = 0; i < 6; ++i) { // rags on it
        const float u0 = static_cast<float>(i) / 6.0f, u1 = u0 + 0.13f, drop = rng.range(0.4f, 1.5f);
        const vec3 p = glm::mix(vec3(-3.4f, 2.45f, 3.1f), vec3(0.2f, 2.3f, 1.7f), u0), q = glm::mix(vec3(-3.4f, 2.45f, 3.1f), vec3(0.2f, 2.3f, 1.7f), u1);
        b.flatQuad(p, q, q - vec3(0.1f, drop * 0.8f, 0.15f), p - vec3(-0.05f, drop, 0.1f), vec3(0.30f, 0.31f, 0.25f), kStd);
    }
    // Barrels, a gun, and things that grow
    for (const vec3 p : {vec3(1.1f, 0.62f, -2.9f), vec3(3.4f, 0.25f, 1.4f), vec3(4.3f, 0.15f, 2.6f)}) {
        const vec3 way = glm::normalize(vec3(rng.range(-1, 1), 0.15f, rng.range(-1, 1)));
        b.tube({p - 0.42f * way, p - 0.2f * way, p + 0.2f * way, p + 0.42f * way}, {0.25f, 0.32f, 0.32f, 0.25f}, 12, [&](int ring, int) { return ring % 2 ? old : pale; }, kStd, true, true);
    }
    b.tube({{2.9f, 0.20f, -0.9f}, {3.1f, 0.24f, 0.2f}, {3.3f, 0.32f, 1.1f}}, {0.20f, 0.15f, 0.12f}, 12, [](int, int) { return vec3(0.045f, 0.055f, 0.052f); }, kStd, true, true);
    const uint32_t weed = b.vertexCount();
    for (int i = 0; i < 46; ++i) {
        const float s = rng.chance(0.5f) ? 1.0f : -1.0f, z = rng.range(-7.0f, 6.0f), t = rng.range(0.4f, 1.0f);
        const vec3 at = gone(s, z, t) ? vec3(s * rng.range(1.0f, 3.5f), 0.0f, z) : hull(s, z, t) * vec3(1.03f, 1, 1), lean{0.25f * s, 1.0f, rng.range(-0.3f, 0.3f)};
        const float high = rng.range(0.35f, 1.3f);
        const vec3 color = glm::mix(vec3(0.05f, 0.15f, 0.045f), vec3(0.16f, 0.20f, 0.05f), rng.uniform()), side = glm::normalize(vec3(rng.range(-1, 1), 0, rng.range(-1, 1))) * 0.07f;
        const vec3 mid = at + 0.55f * high * lean, tip = at + high * (lean + vec3(rng.range(-0.3f, 0.3f), 0, rng.range(-0.3f, 0.3f)));
        b.flatQuad(at - side, at + side, mid + 1.3f * side, mid - 1.3f * side, color, MeshMaterial::Foliage), b.flatTri(mid - 1.3f * side, mid + 1.3f * side, tip, color * 1.2f, MeshMaterial::Foliage);
    }
    b.setSway(weed, [](vec3 p) { return 0.25f * std::max(p.y - 0.3f, 0.0f); });
}

void meshSeaCave(MeshBuilder& b) { // y = 0 is the level of the sea, the way in at +Z
    const Noise2D noise(4711u);
    using namespace cave;
    constexpr int kRound = 72;
    const auto bumps = [&](vec3 d, float size) { return noise.fbm({size * d.x + 0.7f * size * d.y, size * d.z - 0.6f * size * d.y}, 4); };
    // Rows from the foot up to the hole at the top: radius and height
    const auto outer = [&](float t, float a) {
        const float up = glm::smoothstep(0.55f, 1.0f, t), y = t < 0.6f ? glm::mix(kFoot, 3.0f, t / 0.6f) : 3.0f + 6.0f * std::sin(0.5f * kPi * (t - 0.6f) / 0.4f);
        const float r = t < 0.6f ? kInside + kWall + 0.9f * (1.0f - t) : glm::mix(kInside + kWall + 0.36f, kSkylight + 0.7f, std::pow((t - 0.6f) / 0.4f, 2.1f));
        const vec3 d{std::sin(a), 0.18f * y, std::cos(a)};
        // Buttresses with clefts between them, and shelves where the rock has split
        const float cleft = std::abs(noise.fbm({2.6f * std::sin(a) + 11.0f, 2.6f * std::cos(a)}, 2)), shelf = std::floor((y + 2.0f * cleft) / 1.9f) * 0.45f;
        const float rough = bumps(d, 2.1f) * 2.6f * (1.0f - 0.7f * up) + 1.1f + (5.0f * cleft - 1.1f) * (1.0f - up) - (y > 0.5f ? std::min(shelf, 1.4f) * (1.0f - up) : 0.0f);
        const float crown = 6.0f * noise.fbm({1.7f * std::sin(a) - 4.0f, 1.7f * std::cos(a)}, 2) * std::sin(kPi * std::min(up * 1.15f, 1.0f));
        return vec3((r + rough) * std::sin(a), y + crown, (r + rough) * std::cos(a));
    };
    const auto inner = [&](float t, float a) {
        const float y = t < 0.6f ? glm::mix(kFoot, 1.8f, t / 0.6f) : 1.8f + (kVault - 1.8f) * std::sin(0.5f * kPi * (t - 0.6f) / 0.4f);
        const float r = t < 0.6f ? kInside : glm::mix(kInside, kSkylight, std::pow((t - 0.6f) / 0.4f, 1.9f));
        const vec3 d{std::sin(a), 0.22f * y, std::cos(a)};
        const float rough = std::max(bumps(d, 2.7f), -0.35f) * -1.0f;
        return vec3((r + rough) * std::sin(a), y + 0.7f * rough * glm::smoothstep(0.6f, 1.0f, t), (r + rough) * std::cos(a));
    };
    std::vector<float> rows;
    for (int i = 0; i <= 11; ++i) rows.push_back(0.6f * static_cast<float>(i) / 11.0f);
    for (int i = 1; i <= 9; ++i) rows.push_back(0.6f + 0.4f * static_cast<float>(i) / 9.0f);
    // The door ends between two rows: one of them is moved to its top
    const float lintel = 0.6f * (kDoorTop - kFoot) / (3.0f - kFoot);
    *std::ranges::min_element(rows, {}, [&](float t) { return std::abs(t - lintel); }) = lintel;
    // and at a whole number of columns on either side
    const auto angle = [&](int i) {
        const float step = 2.0f * kPi / kRound, a = std::remainder(step * static_cast<float>(i), 2.0f * kPi);
        constexpr float kEdge = 3.0f; // columns
        const float inside = kDoor / (kEdge * step), size = std::abs(a) / (kEdge * step);
        return size <= 1.0f ? a * inside : std::copysign(kDoor + (std::abs(a) - kEdge * step) * (kPi - kDoor) / (kPi - kEdge * step), a);
    };
    const auto open = [&](int column, size_t row) { const int c = ((column % kRound) + kRound) % kRound; return (c < 3 || c >= kRound - 3) && rows[row + 1] <= lintel + 1e-4f; };
    const vec3 grey{0.20f, 0.195f, 0.185f}, dark{0.070f, 0.075f, 0.080f}, moss{0.105f, 0.145f, 0.050f}, wet{0.060f, 0.078f, 0.070f}, weed{0.045f, 0.095f, 0.050f};
    const auto shade = [&](vec3 p, vec3 n, bool within) {
        const float speck = 0.80f + 0.55f * noise.fbm({1.3f * p.x + 0.8f * p.y, 1.3f * p.z - 0.7f * p.y}, 3);
        vec3 c = within ? glm::mix(dark, grey, 0.35f) : grey;
        c = glm::mix(c, dark, glm::smoothstep(0.1f, 0.45f, noise(glm::vec2(0.5f * p.x + 0.2f * p.z, 1.4f * p.y))));
        if (!within) c = glm::mix(c, moss, glm::smoothstep(0.45f, 0.75f, n.y) * glm::smoothstep(2.0f, 4.0f, p.y));
        c = glm::mix(c, wet, 1.0f - glm::smoothstep(0.5f, 1.5f, p.y));
        return speck * glm::mix(c, weed, 0.7f * (1.0f - glm::smoothstep(-2.0f, 0.2f, p.y)) * glm::smoothstep(-0.1f, 0.3f, noise(glm::vec2(0.9f * p.x, 0.9f * p.z + p.y))));
    };
    for (const bool within : {false, true}) {
        const auto at = [&](size_t row, int column) { return within ? inner(rows[row], angle(column)) : outer(rows[row], angle(column)); };
        if (!within) { // chiselled: every face its own
            for (size_t r = 0; r + 1 < rows.size(); ++r)
                for (int c = 0; c < kRound; ++c) {
                    if (open(c, r)) continue;
                    const auto face = [&](vec3 p, vec3 q, vec3 s) { b.flatTri(p, q, s, shade((p + q + s) / 3.0f, glm::normalize(glm::cross(q - p, s - p)), false), kStd); };
                    const vec3 p = at(r, c), q = at(r, c + 1), s = at(r + 1, c + 1), t = at(r + 1, c);
                    if ((r + static_cast<size_t>(c)) % 2) face(p, q, s), face(p, s, t);
                    else face(p, q, t), face(q, s, t);
                }
            continue;
        }
        const uint32_t base = b.vertexCount();
        for (size_t r = 0; r < rows.size(); ++r)
            for (int c = 0; c <= kRound; ++c) {
                const vec3 p = at(r, c), u = at(std::min(r + 1, rows.size() - 1), c) - at(r ? r - 1 : 0, c), v = at(r, c + 1) - at(r, c - 1);
                vec3 n = glm::normalize(glm::cross(v, u)) * -1.0f;
                const vec3 out = within ? vec3(0, 1.0f, 0) - p : p - vec3(0, 1.0f, 0);
                if (glm::dot(n, out) < 0.0f) n = -n;
                b.vertex(p, n, shade(p, n, within), kStd);
            }
        for (size_t r = 0; r + 1 < rows.size(); ++r)
            for (int c = 0; c < kRound; ++c) {
                if (open(c, r)) continue;
                const auto i = static_cast<uint32_t>(base + r * (kRound + 1) + static_cast<size_t>(c)), j = i + kRound + 1;
                if (within) b.quad(i, j, j + 1, i + 1);
                else b.quad(i, i + 1, j + 1, j);
            }
    }
    // The rock between the outer face and the inner one: round the door, and round the hole
    const auto join = [&](vec3 a, vec3 c, vec3 d, vec3 e, vec3 towards) {
        vec3 n = glm::normalize(glm::cross(c - a, e - a));
        const vec3 color = shade(0.25f * (a + c + d + e), n, true);
        if (glm::dot(n, towards) >= 0.0f) b.flatQuad(a, c, d, e, color, kStd);
        else b.flatQuad(e, d, c, a, color, kStd);
    };
    for (size_t r = 0; r + 1 < rows.size() && rows[r + 1] <= lintel + 1e-4f; ++r)
        for (const int c : {3, -3}) join(outer(rows[r], angle(c)), inner(rows[r], angle(c)), inner(rows[r + 1], angle(c)), outer(rows[r + 1], angle(c)), {c > 0 ? -1.0f : 1.0f, 0, 0});
    for (int c = -3; c < 3; ++c) join(outer(lintel, angle(c)), inner(lintel, angle(c)), inner(lintel, angle(c + 1)), outer(lintel, angle(c + 1)), {0, -1, 0});
    for (int c = 0; c < kRound; ++c) join(outer(1.0f, angle(c)), inner(1.0f, angle(c)), inner(1.0f, angle(c + 1)), outer(1.0f, angle(c + 1)), -vec3(std::sin(angle(c)), 0, std::cos(angle(c))));

    // Pinnacles on its shoulders
    Rng& rng = b.rng();
    for (const vec3 at : {vec3(2.6f, 13.5f, 2.6f), vec3(3.9f, 10.8f, 2.1f), vec3(5.3f, 8.8f, 1.7f), vec3(0.9f, 9.6f, 1.9f)}) { // angle, top, thickness
        const float r = kInside + 0.4f, foot = 2.0f;
        const vec3 root{r * std::sin(at.x), foot, r * std::cos(at.x)}, lean{rng.range(-0.9f, 0.9f), 0.0f, rng.range(-0.9f, 0.9f)};
        constexpr int kSides = 7, kLevels = 6;
        std::array<std::array<vec3, kSides>, kLevels + 1> ring;
        for (int l = 0; l <= kLevels; ++l)
            for (int k = 0; k < kSides; ++k) {
                const float t = static_cast<float>(l) / kLevels, a = 2.0f * kPi * (static_cast<float>(k) + 0.25f * static_cast<float>(l % 2)) / kSides, thick = at.z * (1.0f - 0.82f * std::pow(t, 1.5f)) * rng.range(0.80f, 1.2f);
                ring[static_cast<size_t>(l)][static_cast<size_t>(k)] = root + t * lean + vec3(thick * std::sin(a), t * (at.y - foot) + rng.range(-0.25f, 0.25f), thick * std::cos(a));
            }
        const auto face = [&](vec3 p, vec3 q, vec3 s) { b.flatTri(p, q, s, shade((p + q + s) / 3.0f, glm::normalize(glm::cross(q - p, s - p)), false), kStd); };
        for (size_t l = 0; l < kLevels; ++l)
            for (size_t k = 0; k < kSides; ++k) {
                const size_t n = (k + 1) % kSides;
                face(ring[l][k], ring[l][n], ring[l + 1][n]), face(ring[l][k], ring[l + 1][n], ring[l + 1][k]);
                if (l + 1 == kLevels) face(ring[kLevels][k], ring[kLevels][n], root + lean + vec3(0.0f, at.y - foot + 0.5f, 0.0f));
            }
    }

    // Steps out of the water, and the ledge
    for (int i = 0; i < kSteps; ++i) {
        const Step s = step(i);
        const bool ledge = i + 1 == kSteps;
        const float wide = ledge ? 6.6f : 3.2f, back = ledge ? -kInside - 0.4f : step(i + 1).z - 0.3f;
        const int slabs = ledge ? 7 : 4;
        for (int k = 0; k < slabs; ++k) {
            const float x0 = -wide + 2.0f * wide * static_cast<float>(k) / static_cast<float>(slabs), x1 = -wide + 2.0f * wide * static_cast<float>(k + 1) / static_cast<float>(slabs), front = s.z + rng.range(-0.05f, 0.16f), top = s.top + rng.range(-0.05f, 0.0f);
            const vec3 mid{0.5f * (x0 + x1), 0.5f * (top + kFoot), 0.5f * (front + back)};
            b.box(mid, {0.5f * (x1 - x0) + 0.02f, 0.5f * (top - kFoot), 0.5f * (front - back)}, shade({mid.x, top, mid.z}, {0, 1, 0}, true) * (ledge ? 1.5f : 1.2f), kStd);
        }
    }
    for (int i = 0; i < 17; ++i) { // stones that hang from the vault
        const float a = rng.range(0.0f, 2.0f * kPi), t = rng.range(0.70f, 0.92f), long_ = rng.range(0.5f, 1.7f);
        const vec3 root = inner(t, a) + vec3(0, 0.25f, 0);
        b.cone(root, root - vec3(rng.range(-0.05f, 0.05f), long_, rng.range(-0.05f, 0.05f)), 0.10f + 0.13f * long_, 7, grey * 0.55f, kStd);
    }
    // Crystals: they light the place
    for (const vec3 p : {vec3(-4.6f, kLedge - 0.1f, -5.9f), vec3(5.0f, kLedge - 0.1f, -5.3f), vec3(-1.4f, kLedge - 0.1f, -7.7f), vec3(6.6f, -3.6f, 2.4f), vec3(-6.4f, -4.2f, 3.2f)})
        for (int i = 0; i < 6; ++i) {
            const vec3 way = glm::normalize(vec3(rng.range(-0.8f, 0.8f), 1.0f, rng.range(-0.8f, 0.8f)) + 0.05f * vec3(-p.x, 0, -p.z)), at = p + vec3(rng.range(-0.28f, 0.28f), 0, rng.range(-0.28f, 0.28f));
            const float high = rng.range(0.35f, 1.05f), thick = 0.07f + 0.09f * high;
            const vec3 color = 0.075f * glm::mix(vec3(0.08f, 0.62f, 0.66f), vec3(0.24f, 0.42f, 0.85f), rng.uniform());
            b.tube({at - 0.2f * way, at + 0.72f * high * way}, {thick, 0.85f * thick}, 6, [&](int, int) { return color; }, MeshMaterial::Flame, false, true);
            b.cone(at + 0.72f * high * way, at + high * way, 0.85f * thick, 6, color * 1.25f, MeshMaterial::Flame);
        }
}

void meshDivingHelmet(MeshBuilder& b) { // y = 0 is the middle of the head, which looks along +Z
    const vec3 brass{0.52f, 0.31f, 0.085f}, dark{0.24f, 0.13f, 0.035f}, glass{0.03f, 0.07f, 0.085f};
    constexpr MeshMaterial kMetal = MeshMaterial::Metal;
    b.sphere({0, 0.03f, 0}, {0.185f, 0.195f, 0.195f}, 4, [&](vec3) { return brass; }, kMetal);
    b.tube({{0, -0.21f, 0}, {0, -0.165f, 0}, {0, -0.12f, 0}}, {0.225f, 0.21f, 0.165f}, 24, [&](int ring, int) { return ring == 1 ? brass : dark; }, kMetal, false, true);
    for (int i = 0; i < 4; ++i) { // windows: ahead, to the sides, and one above
        const vec3 way = i == 0 ? vec3(0, 0, 1) : i == 1 ? vec3(1, 0, 0.15f) : i == 2 ? vec3(-1, 0, 0.15f) : vec3(0, 0.8f, 0.75f), n = glm::normalize(way), c = vec3(0, 0.03f, 0) + n * 0.175f;
        const float r = i == 0 ? 0.088f : i == 3 ? 0.052f : 0.062f;
        b.tube({c - 0.01f * n, c + 0.032f * n, c + 0.036f * n}, {r + 0.018f, r + 0.018f, r}, 18, [&](int, int) { return dark * 1.5f; }, kMetal, false, true);
        b.tube({c, c + 0.026f * n}, {r, r}, 18, [&](int, int) { return glass; }, kMetal, true, true);
    }
}

} // namespace ocean
