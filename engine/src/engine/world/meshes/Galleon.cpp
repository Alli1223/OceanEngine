#include "engine/boats/types/GalleonLayout.hpp"
#include "engine/world/meshes/Meshes.hpp"
#include "engine/world/meshes/Decor.hpp"
#include "engine/world/meshes/ShipParts.hpp"

#include <tuple>

namespace ocean {

using namespace decor;
using namespace galleon_layout;

namespace {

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
vec3 hullColor(const Painter& b, float y, bool armed = false) {
    const Paint& c = b.c;
    if (armed) { // tarred black and crimson, with gilded wales
        const vec3 tar{0.060f, 0.040f, 0.030f}, crimson{0.30f, 0.040f, 0.028f};
        if (y < 0.45f) return tar * 0.8f;
        if (y < 2.2f) return c.walnut * 0.62f;
        if (y < 2.45f || (y > 4.72f && y < 4.95f)) return c.gold * 0.62f;
        return y < 3.52f || y > 4.95f ? crimson : tar;
    }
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

struct Porthole {
    float z, y, radius;
};
constexpr std::array kPortholes{
    Porthole{-9.9f, 1.42f, 0.28f}, Porthole{-8.0f, 1.42f, 0.28f}, Porthole{-3.6f, 1.42f, 0.28f}, Porthole{-1.7f, 1.42f, 0.28f}, Porthole{2.0f, 1.42f, 0.28f}, Porthole{4.3f, 1.42f, 0.28f}, Porthole{6.6f, 1.42f, 0.28f},
    Porthole{-12.2f, 3.85f, 0.35f}, Porthole{-10.7f, 3.85f, 0.35f}, Porthole{-7.9f, 3.85f, 0.35f}, Porthole{-6.2f, 3.85f, 0.35f}, // captain's cabin
    Porthole{10.2f, 3.85f, 0.29f}, Porthole{11.9f, 3.85f, 0.29f}, // the head
};
constexpr int kRound = 20;

// Through both the planking and the lining. To be called on the bare shell, from index `shell` on.
void cutPortholes(Painter& b, const HullShape& hull, uint32_t shell) {
    for (const Porthole& p : kPortholes)
        for (const float side : {1.0f, -1.0f}) {
            const auto [at, n] = onSkin(hull, p.z, p.y, side, 0.06f);
            b.cutHole(shell, at, n, p.radius, 0.30f, kRound);
        }
}
// What goes into the hole: a wooden reveal, brass on both sides, bars, and a glint where the glass is.
void porthole(Painter& b, const HullShape& hull, const Porthole& p) {
    for (const float side : {1.0f, -1.0f}) {
        const auto [out, n] = onSkin(hull, p.z, p.y, side, 0.0f);
        const vec3 across = glm::normalize(glm::cross(n, vec3(0, 1, 0))), up = glm::cross(across, n);
        const float r = p.radius, outer = 0.035f, inner = -0.16f;
        auto rim = [&](int k, float along) { const float a = 2.0f * kPi * static_cast<float>(k) / kRound; return out + n * along + r * (across * std::cos(a) + up * std::sin(a)); };
        for (int k = 0; k < kRound; ++k) b.flatQuad(rim(k, outer), rim(k + 1, outer), rim(k + 1, inner), rim(k, inner), b.c.honey * (k % 2 ? 0.46f : 0.40f), MeshMaterial::Lamp); // lamplight on the wood at night
        ring(b, out + n * outer, n, r * 1.10f, 0.045f, b.c.gold, 22);
        ring(b, out + n * inner, n, r * 1.10f, 0.040f, b.c.gold, 22);
        const vec3 pane = out - n * 0.06f;
        ring(b, pane, n, r * 0.97f, 0.018f, b.c.gold * 0.9f, 22);
        for (const vec3 bar : {across, up}) rod(b, pane - bar * r, pane + bar * r, 0.011f, 0.011f, b.c.gold, 5);
        const vec3 slant = glm::normalize(across * 0.55f + up), beside = glm::cross(slant, n);
        for (const auto& [off, half, wide] : {std::tuple(0.44f, 0.20f, 0.040f), std::tuple(0.58f, 0.11f, 0.018f)}) {
            const vec3 c = pane + (up * 0.40f - across * off) * r, l = slant * half * r, w = beside * wide * r;
            b.flatQuad(c - l - w, c + l - w, c + l + w, c - l + w, vec3(0.72f, 0.84f, 0.88f), kStd);
        }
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

void stern(Painter& b, const HullShape& hull, bool armed) {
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
        strip(y0, y1, open, open, z, false, y < 0.15f ? b.c.bottom : hullColor(b, y, armed));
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
        for (const float d : {-0.04f, 0.06f}) b.flatQuad({p.x, s.rim - 0.02f, z + d}, {p.x, p.y, z + d}, {q.x, q.y, z + d}, {q.x, s.rim - 0.02f, z + d}, hullColor(b, 5.5f, armed), kStd);
    }
}

void whale(Painter& b, vec3 at, bool gilded) { // figurehead, leaping forwards
    const uint32_t first = b.vertexCount();
    const vec3 blue = gilded ? b.c.gold * 0.42f : b.c.whale;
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

// A port in the bulwark for every gun, its lid up, and what belongs to a gun around it
constexpr float kPort = 0.29f; // half its size
void cutGunPorts(Painter& b, const BoatType& type, uint32_t shell) {
    for (const GunSpec& g : type.guns) {
        const auto [at, n] = onSkin(type.hull, g.trunnion.z, g.trunnion.y, g.side, 0.06f);
        b.cutHole(shell, at, n, kPort * std::sqrt(2.0f), 0.30f, 4, 0.0f);
    }
}
void gunPort(Painter& b, const HullShape& hull, const GunSpec& g) {
    const auto [out, n] = onSkin(hull, g.trunnion.z, g.trunnion.y, g.side, 0.0f);
    const vec3 along = glm::normalize(glm::cross(vec3(0, 1, 0), n)), up = glm::cross(n, along), middle = out - n * 0.06f, crimson{0.42f, 0.05f, 0.03f};
    for (const float s : {1.0f, -1.0f}) {
        b.box(middle + along * (s * (kPort + 0.02f)), {0.04f, kPort + 0.06f, 0.12f}, b.c.walnut, kStd, along, up);
        b.box(middle + up * (s * (kPort + 0.02f)), {kPort + 0.06f, 0.04f, 0.12f}, b.c.walnut, kStd, along, up);
    }
    // The lid stands out over the port, painted red on the inside
    const vec3 hinge = out + up * (kPort + 0.05f) + n * 0.05f, outwards = glm::normalize(n + up * 0.35f), upper = glm::cross(outwards, along);
    b.box(hinge + outwards * kPort, {kPort, 0.012f, kPort}, crimson, kStd, along, glm::cross(outwards, along));
    b.box(hinge + outwards * kPort + upper * (glm::dot(upper, up) > 0 ? 0.03f : -0.03f), {kPort + 0.01f, 0.022f, kPort + 0.01f}, b.c.walnut * 0.7f, kStd, along, glm::cross(outwards, along));
    for (const float s : {1.0f, -1.0f}) rod(b, hinge + outwards * (1.7f * kPort) + along * (s * 0.18f), out + up * (kPort + 0.32f) + along * (s * 0.18f), 0.012f, 0.012f, kRope * 0.6f, 4);
    // Ring bolts and tackle, shot in a garland, a bucket of water
    const float deck = g.trunnion.y - 0.56f;
    const vec3 in{-g.side, 0.0f, 0.0f};
    for (const float s : {1.0f, -1.0f}) {
        const vec3 bolt = out + in * 0.17f + vec3(0.0f, -0.14f, s * 0.46f);
        ring(b, bolt, {0, 0, 1}, 0.055f, 0.014f, kIron * 1.6f, 12);
        const vec3 coil{g.trunnion.x + in.x * 0.05f, deck + 0.025f, g.trunnion.z + s * 0.60f};
        for (int i = 0; i < 3; ++i) ring(b, coil + vec3(0, 0.022f * static_cast<float>(i), 0), {0, 1, 0}, 0.14f - 0.02f * static_cast<float>(i), 0.017f, kRope * 0.8f, 16);
    }
    const vec3 rack{out.x + in.x * 0.33f, deck, g.trunnion.z + 0.80f};
    b.box(rack + vec3(0, 0.05f, 0), {0.11f, 0.05f, 0.27f}, b.c.walnut, kStd);
    for (int i = 0; i < 4; ++i) ball(b, rack + vec3(0, 0.14f, -0.195f + 0.13f * static_cast<float>(i)), vec3(0.062f), kIron * 1.3f);
    for (int i = 0; i < 3; ++i) ball(b, rack + vec3(0, 0.245f, -0.13f + 0.13f * static_cast<float>(i)), vec3(0.062f), kIron * 1.3f);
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

void meshGalleonHull(MeshBuilder& builder, ShipStyle look, bool armed) {
    Painter b(builder, look);
    const BoatType type = armed ? warGalleon() : galleon(look);
    const HullShape& hull = type.hull;
    ShellStyle style;
    style.rings = 60;
    style.levels = {0.45f, 1.0f, 1.6f, 2.2f, 2.45f, 2.95f, 3.2f, 4.0f, 4.72f, 4.95f, 5.5f, 9.0f};
    style.bottom = b.c.bottom;
    style.rail = b.c.trim;
    style.transom = false;
    style.side = [&](int, float y, float) { return hullColor(b, y, armed); };
    for (const GunSpec& g : type.guns) style.clear.push_back({g.trunnion.z - 0.45f, g.trunnion.z + 0.45f});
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
    cutPortholes(b, hull, shell);
    cutGunPorts(b, type, shell);
    if (!b.c.tiles) b.grainWood(shell, {1.0f, 1.0f, 3.0f}); // planks run fore and aft
    const uint32_t rest = b.indexCount();
    walls(b, hull);
    stern(b, hull, armed);
    whale(b, {0, 5.05f, 17.85f}, armed);
    for (const GunSpec& g : type.guns) gunPort(b, hull, g);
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

    for (const Porthole& p : kPortholes) porthole(b, hull, p);
    // Hearts and rosettes along the raised sides, ladder rungs under the gates
    for (const float side : {1.0f, -1.0f}) {
        for (const float z : {-12.8f, -11.2f, -9.6f, -8.0f, -6.4f, 10.4f, 12.0f}) {
            if (std::ranges::any_of(type.guns, [&](const GunSpec& g) { return g.trunnion.y > kUpper && std::abs(g.trunnion.z - z) < 0.75f; })) continue;
            const auto [p, n] = onSkin(hull, z, 5.4f, side, -0.02f);
            heart(b, p, 0.17f, b.c.cream, glm::normalize(glm::cross(vec3(0, 1, 0), n)));
        }
        for (float y = -1.4f; y < kMain; y += 0.38f) {
            const auto [p, n] = onSkin(hull, -1.25f, y, side, -0.10f);
            b.box(p, {0.10f, 0.035f, 0.34f}, b.c.honey * 1.2f, kStd);
        }
        for (const float z : {-1.85f, -0.65f}) { const HullSection s = hull.at(z); lathe(b, {side * (s.halfBeam - 0.05f), kMain - 0.05f, z}, {{0.09f, 0.0f}, {0.09f, s.rim - kMain + 0.12f}}, b.c.honey, 9); ball(b, {side * (s.halfBeam - 0.05f), s.rim + 0.17f, z}, vec3(0.12f), b.c.gold, 1); }
    }

    mast(b, kMainMast, kHold, 23.4f, 0.26f, 14.0f, {}, hull); // her shrouds lead up to the crow's nest
    mast(b, kForeMast, kMain, 19.0f, 0.23f, 13.6f, {-1.3f, -0.6f, 0.1f}, hull);
    mast(b, kMizzen, kMain, 16.6f, 0.20f, 12.9f, {-1.6f, -0.8f, 0.0f}, hull);
    for (const CrowsNest& nest : type.nests) crowsNest(b, hull, nest, b.c.honey, b.c.rail, kRope * 0.6f);
    // Bowsprit and stays
    const vec3 sprit{0, 8.5f, 20.2f};
    rod(b, {0, 5.7f, 13.6f}, sprit, 0.20f, 0.09f, b.c.honey, 10);
    ball(b, sprit, vec3(0.13f), b.c.gold);
    const vec3 rope = kRope * 0.55f;
    for (const auto& [p, q] : std::initializer_list<std::pair<vec3, vec3>>{{sprit, {0, 18.6f, kForeMast}}, {{0, 7.6f, 18.0f}, {0, 13.2f, kForeMast}}, {{0, 18.2f, kForeMast}, {0, 18.3f, kMainMast}}, {{0, 18.0f, kMainMast}, {0, 16.2f, kMizzen}}, {{0, 16.2f, kMizzen}, {0, 6.5f, -13.9f}}})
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
    for (const CabinLight& l : type.cabinLights) {
        const float y = l.position.y;
        cabinLantern(b, l.position, (y > kMain ? kUpper : y > kBerth ? kMain : kBerth) - kSlab);
    }
    // Garlands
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

void meshGalleonSail(MeshBuilder& builder, ShipStyle look, bool course, bool armed) {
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
        const vec3 cloth = armed ? (band % 3 == 1 ? vec3(0.42f, 0.055f, 0.035f) : vec3(0.62f, 0.54f, 0.40f)) : !b.c.tiles ? vec3(0.56f, 0.48f, 0.35f) * (band % 2 ? 1.0f : 0.90f) : emblem ? (band == 0 || band == 9 || band == 2 || band == 7 ? stripe : b.c.white) : (band % 2 ? stripe : b.c.white);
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
