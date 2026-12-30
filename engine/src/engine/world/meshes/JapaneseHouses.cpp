#include "engine/world/meshes/HouseParts.hpp"

// Parts of the houses under the cherry trees (HouseParts.hpp).
namespace ocean::housing {

namespace {

constexpr float kCore = -0.5f * kWall; // the lining takes the inner half
constexpr float kDado = 0.50f, kHead = 2.05f; // boards below, the rail over doors and screens
const vec3 kPaper{0.84f, 0.79f, 0.68f}, kPlaster{0.70f, 0.64f, 0.53f}, kPale{0.62f, 0.58f, 0.50f};

// The wall of a storey between its openings, divided by posts.
struct Bay {
    float t0, t1;
    bool paper;
};
std::vector<Bay> baysOf(const HouseType& h, const Wall& w, int storey) {
    std::vector<const HouseOpening*> holes;
    for (const HouseOpening& o : h.openings)
        if (o.side == w.side && o.storey == storey) holes.push_back(&o);
    std::ranges::sort(holes, {}, [](const HouseOpening* o) { return o->at; });
    std::vector<Bay> out;
    int turn = storey + static_cast<int>(w.side);
    auto span = [&](float a, float z) {
        const float wide = z - a;
        if (wide < 0.12f) return;
        const int n = std::max(static_cast<int>(wide / 1.55f + 0.5f), 1);
        for (int i = 0; i < n; ++i, ++turn) {
            const float e = wide / static_cast<float>(n), t = a + e * static_cast<float>(i);
            out.push_back({t, t + e, e > 0.55f && (w.side == Side::Front || turn % 2 == 0)});
        }
    };
    float from = -w.reach;
    for (const HouseOpening* o : holes) span(from, o->at - 0.5f * o->width), from = o->at + 0.5f * o->width;
    span(from, w.reach);
    return out;
}

// Sliding screens side by side in a wall. `inside`: on the face towards the room.
void screens(WallBuilder& wall, Cell c, bool inside, vec3 wood, bool detailed) {
    const float face = inside ? -kWall : -0.018f;
    auto slab = [&](Cell part, float thick, vec3 color) { inside ? wall.piece(part, face - thick, face, color) : wall.piece(part, face, face + thick, color); };
    (inside ? wall.inner : wall.coat) = MeshMaterial::Paper;
    inside ? wall.piece(c, face, face + 0.02f, kPaper) : wall.piece(c, face - 0.017f, face, kPaper);
    wall.coat = wall.inner = kStd;
    const int n = std::max(static_cast<int>((c.t1 - c.t0) / 0.80f + 0.5f), 1);
    const float wide = (c.t1 - c.t0) / static_cast<float>(n), high = c.y1 - c.y0;
    for (int i = 0; i < n; ++i) {
        const float a = c.t0 + wide * static_cast<float>(i), z = a + wide;
        const float thick = 0.024f + 0.010f * static_cast<float>(i % 2); // one runs behind the other
        for (const float t : {a, z - 0.034f}) slab({t, t + 0.034f, c.y0, c.y1}, thick, wood);
        for (const float y : {c.y0, c.y1 - 0.034f}) slab({a, z, y, y + 0.034f}, thick, wood);
        const int cols = detailed ? 3 : 2, rows = detailed ? std::max(static_cast<int>(high / 0.24f + 0.5f), 2) : 3;
        const float bar = detailed ? 0.0065f : 0.011f;
        for (int k = 1; k < cols; ++k) { const float t = glm::mix(a, z, static_cast<float>(k) / static_cast<float>(cols)); slab({t - bar, t + bar, c.y0, c.y1}, 0.013f, wood * 1.25f); }
        for (int k = 1; k < rows; ++k) { const float y = glm::mix(c.y0, c.y1, static_cast<float>(k) / static_cast<float>(rows)); slab({a, z, y - bar, y + bar}, 0.015f, wood * 1.25f); }
    }
}

// The same on its own, slid in front of something: across `along`.
void looseScreen(Painter& b, vec3 mid, vec3 along, float wide, float high, vec3 wood, bool boarded) {
    const float low = boarded ? 0.42f : 0.0f;
    b.box(mid + kUp * (0.5f * low), {0.5f * wide - 0.02f, 0.5f * (high - low) - 0.02f, 0.006f}, kPaper, MeshMaterial::Paper, along);
    if (boarded) b.box(mid - kUp * (0.5f * (high - low)), {0.5f * wide - 0.02f, 0.5f * low, 0.009f}, wood * 1.5f, kStd, along);
    for (const float s : {-1.0f, 1.0f}) {
        b.box(mid + along * (s * (0.5f * wide - 0.018f)), {0.020f, 0.5f * high, 0.017f}, wood, kStd, along);
        b.box(mid + kUp * (s * (0.5f * high - 0.018f)), {0.5f * wide, 0.020f, 0.017f}, wood, kStd, along);
    }
    if (boarded) b.box(mid - kUp * (0.5f * high - low), {0.5f * wide, 0.018f, 0.017f}, wood, kStd, along);
    const int cols = std::max(static_cast<int>(wide / 0.26f + 0.5f), 2), rows = std::max(static_cast<int>((high - low) / 0.24f + 0.5f), 2);
    for (int k = 1; k < cols; ++k) b.box(mid + kUp * (0.5f * low) + along * (wide * (static_cast<float>(k) / static_cast<float>(cols) - 0.5f)), {0.0065f, 0.5f * (high - low), 0.012f}, wood * 1.25f, kStd, along);
    for (int k = 1; k < rows; ++k) b.box(mid + kUp * (low - 0.5f * high + (high - low) * static_cast<float>(k) / static_cast<float>(rows)), {0.5f * wide, 0.0065f, 0.013f}, wood * 1.25f, kStd, along);
}

// --- Tiles. A slope over the ground: `a` runs along its eaves, `s` inwards from them.
struct Slope {
    std::function<vec3(float a, float s)> at;
    std::function<float(float s)> left, right; // how far it reaches from a = 0
    float depth;                               // of all of it
    vec3 normal(float a, float s) const {
        const vec3 n = glm::normalize(glm::cross(at(a + 0.05f, s) - at(a - 0.05f, s), at(a, s + 0.05f) - at(a, s - 0.05f)));
        return n.y < 0.0f ? -n : n;
    }
};
constexpr float kThick = 0.10f;

void tiles(Painter& b, const Slope& r, vec3 color, vec3 wood, bool detailed, float pitch, float rafters) {
    const vec3 up = r.at(0.0f, r.depth) - r.at(0.0f, 0.0f);
    const float slant = glm::length(up);
    const int rows = detailed ? std::max(static_cast<int>(slant / (1.15f * pitch) + 0.5f), 2) : 5;
    const float widest = std::max({r.left(0.0f), r.right(0.0f), r.left(r.depth), r.right(r.depth)});
    const float p = detailed ? pitch : widest / 4.0f;
    const int most = static_cast<int>(widest / p) + 1;
    const float size = pitch / 0.25f;
    for (int i = 0; i < rows; ++i) {
        const float s0 = r.depth * static_cast<float>(i) / static_cast<float>(rows), s1 = r.depth * static_cast<float>(i + 1) / static_cast<float>(rows);
        for (int k = -most; k < most; ++k) {
            const float a0 = p * static_cast<float>(k), a1 = a0 + p;
            const float q0 = std::clamp(a0, -r.left(s0), r.right(s0)), q1 = std::clamp(a1, -r.left(s0), r.right(s0)), q2 = std::clamp(a1, -r.left(s1), r.right(s1)), q3 = std::clamp(a0, -r.left(s1), r.right(s1));
            if (q1 - q0 < 1e-3f && q2 - q3 < 1e-3f) continue;
            const vec3 n = r.normal(0.5f * (q0 + q2), 0.5f * (s0 + s1));
            const vec3 tint = detailed ? jitterColor(b.rng(), color, 0.13f) : color * 0.92f;
            const float lip = detailed ? kThick + 0.030f * size : kThick + 0.02f;
            const vec3 c0 = r.at(q0, s0), c1 = r.at(q1, s0), c2 = r.at(q2, s1), c3 = r.at(q3, s1);
            face(b, c0 + n * lip, c1 + n * lip, c2 + n * kThick, c3 + n * kThick, n, tint);
            const vec3 down = r.at(0.0f, 0.0f) - r.at(0.0f, 0.3f); // towards the eaves
            if (i == 0) {
                face(b, c0 + n * 0.02f, c1 + n * 0.02f, c1 + n * lip, c0 + n * lip, down, tint * 0.75f);
                face(b, c0 - n * 0.05f, c1 - n * 0.05f, c1 + n * 0.02f, c0 + n * 0.02f, down, wood * 1.3f);
            } else if (detailed) face(b, c0 + n * (kThick - 0.01f), c1 + n * (kThick - 0.01f), c1 + n * lip, c0 + n * lip, down, tint * 0.55f);
            if (!detailed) continue;
            // The round tile over the joint
            const float in0 = 0.05f * size;
            if (a0 < -r.left(s0) + in0 || a0 > r.right(s0) - in0 || a0 < -r.left(s1) + in0 || a0 > r.right(s1) - in0) continue;
            const vec3 j0 = r.at(a0, s0) + n * (kThick + 0.016f * size), j1 = r.at(a0, s1) + n * (kThick - 0.004f), side = glm::normalize(r.at(a0 + 0.05f, s0) - r.at(a0 - 0.05f, s0));
            const float rad0 = 0.060f * size, rad1 = 0.050f * size;
            constexpr int kFacets = 4;
            auto rim = [&](vec3 c, float rad, int f) { const float x = kPi * static_cast<float>(f) / kFacets; return c + side * (rad * std::cos(x)) + n * (rad * std::sin(x)); };
            const vec3 round = tint * 1.12f;
            for (int f = 0; f < kFacets; ++f) {
                const float mid = kPi * (static_cast<float>(f) + 0.5f) / kFacets;
                face(b, rim(j0, rad0, f), rim(j0, rad0, f + 1), rim(j1, rad1, f + 1), rim(j1, rad1, f), side * std::cos(mid) + n * std::sin(mid), round);
            }
            if (i > 0) continue;
            const vec3 end = j0 + glm::normalize(down) * 0.012f; // round ends along the eaves
            for (int f = 0; f < 8; ++f) {
                const float x0 = 0.25f * kPi * static_cast<float>(f), x1 = x0 + 0.25f * kPi, big = 1.22f * rad0;
                const vec3 e0 = end + side * (big * std::cos(x0)) + n * (big * std::sin(x0)), e1 = end + side * (big * std::cos(x1)) + n * (big * std::sin(x1));
                if (glm::dot(glm::cross(e0 - end, e1 - end), down) > 0.0f) b.flatTri(end, e0, e1, color * 1.7f, kStd);
                else b.flatTri(end, e1, e0, color * 1.7f, kStd);
            }
        }
    }
    // Boards underneath, and rafters with white ends under the eaves
    const int under = detailed ? 5 : 2, across = detailed ? 8 : 2;
    for (int i = 0; i < under; ++i)
        for (int k = 0; k < across; ++k) {
            const float s0 = r.depth * static_cast<float>(i) / static_cast<float>(under), s1 = r.depth * static_cast<float>(i + 1) / static_cast<float>(under);
            auto along = [&](float s, int j) { return glm::mix(-r.left(s), r.right(s), static_cast<float>(j) / static_cast<float>(across)); };
            const vec3 c0 = r.at(along(s0, k), s0), c1 = r.at(along(s0, k + 1), s0), c2 = r.at(along(s1, k + 1), s1), c3 = r.at(along(s1, k), s1);
            face(b, c0, c1, c2, c3, -r.normal(0.5f * (along(s0, k) + along(s1, k + 1)), 0.5f * (s0 + s1)), vec3(0.36f, 0.216f, 0.126f));
        }
    if (!detailed || rafters <= 0.0f) return;
    for (float a = -r.left(0.0f) + 0.10f; a < r.right(0.0f) - 0.05f; a += 0.36f) {
        if (a < -r.left(rafters) || a > r.right(rafters)) continue;
        const vec3 from = r.at(a, 0.05f) - kUp * 0.045f, to = r.at(a, rafters) - kUp * 0.045f, dir = glm::normalize(to - from);
        b.box(0.5f * (from + to), {0.5f * glm::length(to - from), 0.042f, 0.026f}, wood * 1.7f, kStd, dir);
        b.box(from - dir * 0.004f, {0.004f, 0.040f, 0.024f}, kPale, kStd, dir);
    }
}

void ridgeTube(Painter& b, std::vector<vec3> line, float r, vec3 color, bool detailed) {
    if (!detailed) line = {line.front(), line[line.size() / 2], line.back()};
    b.tube(line, std::vector<float>(line.size(), r), detailed ? 8 : 5, [&](int i, int) { return color * (i % 2 ? 0.86f : 1.0f); }, kStd, true, true);
}
void ogre(Painter& b, vec3 at, vec3 out, float size, vec3 color) { // the big tile that closes a ridge
    const vec3 side = glm::normalize(glm::cross(kUp, out));
    b.box(at, {0.150f * size, 0.155f * size, 0.045f * size}, color * 1.1f, kStd, side);
    for (const float s : {-1.0f, 1.0f}) ball(b, at + side * (0.15f * s * size) - kUp * (0.09f * size), vec3(0.075f * size), color, 1);
    ball(b, at + out * (0.05f * size), vec3(0.070f * size), color * 1.5f, 1);
    ball(b, at + kUp * (0.18f * size), {0.06f * size, 0.10f * size, 0.06f * size}, color * 1.1f, 1);
}

// How much the edge of a roof turns up. beyond: 0 at the wall, 1 at the eaves; aside: metres from its corner.
float turnUp(float curve, float beyond, float aside) {
    const float o = std::clamp(beyond, 0.0f, 1.0f), c = std::clamp(1.0f - aside / 1.9f, 0.0f, 1.0f);
    return curve * o * o * (0.28f + 0.72f * c * c);
}

// A roof that leans on a wall. Where one leans round the corner as well, they meet in a hip.
struct Lean {
    vec3 middle, along, out; // of the wall, at the height the roof starts
    float reach, depth, pitch, left, right; // half the wall; how deep the neighbours are (0 = none)
};
void leanRoof(Painter& b, const HouseType& h, const Lean& l, bool detailed) {
    auto ends = [l](float neighbour) { return [l, neighbour](float s) { return l.reach + (neighbour > 0.0f ? std::min(l.depth - s, neighbour) : 0.22f); }; };
    const auto left = ends(l.left), right = ends(l.right);
    const float curve = 0.6f * h.roof.curve;
    Slope r{[=](float a, float s) {
                const float q = l.depth - s, aside = a < 0.0f ? left(s) + a : right(s) - a;
                return l.middle + l.along * a + l.out * q + kUp * (-l.pitch * q + turnUp(curve, 1.6f * q / l.depth - 0.6f, std::max(aside, 0.0f)));
            }, left, right, l.depth};
    const vec3 slate = h.roof.cover == RoofCover::Kawara ? h.roof.color : vec3(0.105f, 0.110f, 0.115f); // even under thatch
    tiles(b, r, slate, h.trim, detailed, 0.25f, 0.9f * l.depth);
    for (const float side : {-1.0f, 1.0f}) {
        const float neighbour = side < 0.0f ? l.left : l.right;
        const auto& edge = side < 0.0f ? left : right;
        std::vector<vec3> line;
        for (int i = 0; i <= 6; ++i) {
            const float s = (neighbour > 0.0f ? l.depth - std::min(l.depth, neighbour) : 0.0f) + (std::min(l.depth, neighbour > 0.0f ? neighbour : l.depth)) * static_cast<float>(i) / 6.0f;
            line.push_back(r.at(side * (edge(s) - (neighbour > 0.0f ? 0.0f : 0.06f)), s) + kUp * (kThick + 0.06f));
        }
        ridgeTube(b, line, 0.075f, slate * 1.05f, detailed);
        if (detailed) ball(b, line.front(), vec3(0.095f), slate * 1.3f, 1);
    }
    std::vector<vec3> top; // where it meets the wall
    for (int i = 0; i <= 4; ++i) top.push_back(l.middle + l.along * (l.reach * (0.5f * static_cast<float>(i) - 1.0f)) + kUp * (kThick + 0.03f) + l.out * 0.05f);
    ridgeTube(b, top, 0.075f, slate * 1.05f, detailed);
}

} // namespace

void paperWall(Painter& b, const HouseType& h, const Wall& w, bool detailed) {
    WallBuilder wall(b, h, w);
    const float base = h.floor - 0.12f, reach = w.reach, top = h.eaves();
    const vec3 wood = h.trim, board = h.trim * 1.75f;
    wall.piece({-reach, reach, base, wall.peak()}, kCore, -0.035f, h.wall);
    for (int k = 0; k < h.storeys; ++k) {
        const float lo = h.level(k), hi = h.level(k + 1);
        const std::vector<Bay> bays = baysOf(h, w, k);
        if (detailed) {
            const int n = static_cast<int>(2.0f * reach / 0.19f);
            for (int i = 0; i < n; ++i) {
                const float e = 2.0f * reach / static_cast<float>(n), t = -reach + e * static_cast<float>(i);
                wall.piece({t + 0.003f, t + e - 0.003f, k ? lo : base, lo + kDado}, -0.035f, -0.012f, jitterColor(b.rng(), board, 0.13f));
            }
        } else wall.piece({-reach, reach, k ? lo : base, lo + kDado}, -0.035f, -0.012f, board);
        for (const Bay& bay : bays)
            if (bay.paper) screens(wall, {bay.t0 + 0.05f, bay.t1 - 0.05f, lo + kDado + 0.04f, lo + kHead - 0.04f}, false, wood * 1.1f, detailed);
        for (const float y : {lo + 0.02f, lo + kDado + 0.01f, lo + kHead + 0.01f}) // rails, but not across the doorways
            for (const Bay& bay : bays) wall.timber(bay.t0, y, bay.t1, y, y > lo + 1.0f ? 0.050f : 0.036f, wood);
        wall.timber(-reach, hi - 0.09f, reach, hi - 0.09f, 0.085f, wood);
        for (const Bay& bay : bays)
            for (const float t : {bay.t0, bay.t1}) {
                const float in = std::clamp(t, -reach + 0.06f, reach - 0.06f);
                wall.timber(in, k ? lo : base, in, hi, std::abs(t) > reach - 0.01f ? 0.075f : 0.052f, wood);
            }
        for (const HouseOpening& o : h.openings) // its head
            if (o.side == w.side && o.storey == k) wall.timber(o.at - 0.5f * o.width, lo + o.sill + o.height + 0.04f, o.at + 0.5f * o.width, lo + o.sill + o.height + 0.04f, 0.045f, wood);
    }
    if (!w.gable) return;
    const float rise = h.roof.rise; // the gable: white between its timbers, and a lattice to let the smoke out
    wall.timber(0.0f, top, 0.0f, top + 0.92f * rise, 0.07f, wood);
    for (const float f : {0.30f, 0.62f}) wall.timber(-(1.0f - f) * reach, top + f * rise, (1.0f - f) * reach, top + f * rise, 0.06f, wood);
    if (detailed)
        for (int i = -5; i <= 5; ++i)
            if (i) wall.piece({0.085f * reach * static_cast<float>(i) - 0.016f, 0.085f * reach * static_cast<float>(i) + 0.016f, top + 0.30f * rise, top + 0.62f * rise}, -0.035f, 0.012f, wood * 1.3f);
}

void paperWallInside(Painter& b, const HouseType& h, const Wall& w) {
    WallBuilder wall(b, h, w);
    const float reach = w.side == Side::Front || w.side == Side::Back ? w.reach : w.reach - kWall;
    const vec3 wood = h.trim * 1.25f, board = h.trim * 2.0f;
    wall.piece({-reach, reach, h.floor, wall.peak()}, -kWall + 0.02f, kCore, h.lining);
    for (int k = 0; k < h.storeys; ++k) {
        const float lo = h.level(k), hi = h.level(k + 1);
        const int n = static_cast<int>(2.0f * reach / 0.24f);
        for (int i = 0; i < n; ++i) {
            const float e = 2.0f * reach / static_cast<float>(n), t = -reach + e * static_cast<float>(i);
            wall.piece({t + 0.003f, t + e - 0.003f, lo, lo + kDado}, -kWall, -kWall + 0.02f, jitterColor(b.rng(), board, 0.10f));
        }
        for (const Bay& bay : baysOf(h, w, k)) {
            const float t0 = std::max(bay.t0, -reach), t1 = std::min(bay.t1, reach);
            if (bay.paper) screens(wall, {t0 + 0.05f, t1 - 0.05f, lo + kDado + 0.04f, lo + kHead - 0.04f}, true, wood, true);
            for (const float y : {lo + kDado, lo + kHead}) wall.piece({t0, t1, y - 0.04f, y + 0.04f}, -kWall - 0.028f, -kWall + 0.02f, wood);
            for (const float t : {t0, t1}) { const float in = std::clamp(t, -reach + 0.05f, reach - 0.05f); wall.piece({in - 0.05f, in + 0.05f, lo, hi - 0.02f}, -kWall - 0.034f, -kWall + 0.02f, wood * 0.95f); }
        }
        wall.piece({-reach, reach, hi - 0.20f, hi - 0.06f}, -kWall - 0.04f, -kWall + 0.02f, wood * 0.9f);
        wall.piece({-reach, reach, lo, lo + 0.06f}, -kWall - 0.03f, -kWall, wood);
    }
}

void paperOpening(Painter& b, const HouseType& h, const Wall& w, const HouseOpening& o, bool detailed) {
    const float y0 = h.level(o.storey) + o.sill, y1 = y0 + o.height, hw = 0.5f * o.width, mid = 0.5f * (y0 + y1);
    const vec3 wood = h.trim * 1.15f;
    if (!detailed) { // from afar: shut
        for (const float s : {-0.5f, 0.5f}) looseScreen(b, w.at(o.at + s * hw, mid, -0.03f), w.along, hw, o.height, wood, o.door);
        return;
    }
    auto bar = [&](float t, float y, float d, vec3 half, vec3 color) { b.box(w.at(t, y, d), half, color, kStd, w.along); };
    for (const float s : {-1.0f, 1.0f}) bar(o.at + s * (hw + 0.015f), mid, -0.06f, {0.030f, 0.5f * o.height + 0.02f, 0.105f}, wood);
    bar(o.at, y1 + 0.02f, -0.06f, {hw + 0.05f, 0.030f, 0.105f}, wood);
    if (o.door) { // slid aside along the wall
        const float s = &o == &h.mainDoor() ? h.hinge() : -1.0f;
        looseScreen(b, w.at(o.at + s * (o.width + 0.03f), mid, 0.085f), w.along, o.width, o.height, wood, true);
        for (const float y : {y0 + 0.012f, y1 + 0.05f}) bar(o.at + 0.5f * s * o.width, y, 0.085f, {o.width + 0.06f, y < mid ? 0.012f : 0.030f, 0.045f}, wood); // the rails they run in
        return;
    }
    bar(o.at, y0 - 0.03f, -0.04f, {hw + 0.06f, 0.035f, 0.130f}, wood);
    const float s = o.at < 0.0f ? -1.0f : 1.0f; // half shut
    looseScreen(b, w.at(o.at + s * 0.27f * o.width, mid, -0.075f), w.along, 0.46f * o.width, o.height, wood, false);
}

void kawaraRoof(Painter& b, const HouseType& h, bool detailed) {
    const bool alongX = h.roof.shape != RoofShape::GableZ;
    const float over = h.roof.overhang, top = h.eaves(), rise = h.roof.rise, hx = alongX ? h.half.x : h.half.y, hz = alongX ? h.half.y : h.half.x;
    const float pitch = rise / hz, low = top - pitch * over, verge = h.roof.hipped ? 0.30f : 0.80f * over, curve = h.roof.curve;
    const vec3 color = h.roof.color;
    auto v = [&](float along, float y, float across) { return alongX ? vec3(along, y, across) : vec3(across, y, -along); };
    const auto reach = [=, hipped = h.roof.hipped](float s) { return hipped ? std::max(hx + over - s, hx + verge) : hx + verge; };
    for (const float side : {-1.0f, 1.0f}) {
        Slope main{[=](float a, float s) { return v(a, low + pitch * s + turnUp(curve, 1.0f - s / over, std::max(reach(s) - std::abs(a), 0.0f)), side * (hz + over - s)); }, reach, reach, hz + over};
        tiles(b, main, color, h.trim, detailed, 0.25f, over);
        for (const float end : {-1.0f, 1.0f}) {
            const float from = h.roof.hipped ? over - verge : 0.0f;
            std::vector<vec3> line; // down the edge of the gable
            for (int i = 0; i <= 8; ++i) { const float s = glm::mix(from, hz + over, static_cast<float>(i) / 8.0f); line.push_back(main.at(end * (reach(s) - 0.07f), s) + kUp * (kThick + 0.07f)); }
            ridgeTube(b, line, 0.085f, color * 1.05f, detailed);
            if (detailed) ogre(b, line.front() + kUp * 0.02f, glm::normalize(line.front() - line[1]), 0.7f, color * 1.1f);
            for (int i = 0; i < 8; ++i) { // barge boards
                const vec3 p = line[static_cast<size_t>(i)] - kUp * 0.17f + v(end * 0.075f, 0, 0), q = line[static_cast<size_t>(i) + 1] - kUp * 0.17f + v(end * 0.075f, 0, 0);
                b.box(0.5f * (p + q), {0.505f * glm::length(q - p), 0.105f, 0.022f}, h.trim * 1.5f, kStd, q - p);
            }
            if (!h.roof.hipped) continue;
            std::vector<vec3> hip;
            for (int i = 0; i <= 6; ++i) { const float s = (over - verge) * static_cast<float>(i) / 6.0f; hip.push_back(main.at(end * reach(s), s) + kUp * (kThick + 0.065f)); }
            ridgeTube(b, hip, 0.085f, color * 1.05f, detailed);
            if (detailed) ogre(b, hip.front() + kUp * 0.05f, glm::normalize(hip.front() - hip[1]), 0.8f, color * 1.1f);
        }
    }
    if (h.roof.hipped)
        for (const float side : {-1.0f, 1.0f}) {
            const auto wide = [=](float s) { return hz + over - s; };
            Slope end{[=](float a, float s) { return v(side * (hx + over - s), low + pitch * s + turnUp(curve, 1.0f - s / over, std::max(wide(s) - std::abs(a), 0.0f)), a); }, wide, wide, over};
            tiles(b, end, color, h.trim, detailed, 0.25f, over);
        }
    // The ridge: courses of flat tiles bedded in white, a round one on top, and an ogre's face at each end
    const float y = top + rise + kThick, len = hx + verge - 0.02f;
    const vec3 lengthwise = v(1, 0, 0);
    b.box(v(0, y + 0.06f, 0), {len, 0.09f, 0.125f}, color * 0.85f, kStd, lengthwise);
    b.box(v(0, y + 0.165f, 0), {len, 0.020f, 0.120f}, kPale, kStd, lengthwise);
    b.box(v(0, y + 0.215f, 0), {len, 0.035f, 0.135f}, color, kStd, lengthwise);
    ridgeTube(b, {v(-len - 0.02f, y + 0.275f, 0), v(-0.5f * len, y + 0.275f, 0), v(0, y + 0.275f, 0), v(0.5f * len, y + 0.275f, 0), v(len + 0.02f, y + 0.275f, 0)}, 0.085f, color * 1.1f, detailed);
    for (const float end : {-1.0f, 1.0f}) {
        ogre(b, v(end * (len + 0.03f), y + 0.20f, 0), v(end, 0, 0), 1.35f, color * 1.05f);
        if (!detailed) continue;
        const vec3 hang = v(end * (hx + verge + 0.02f), top + rise - 0.30f, 0); // carved, under the point of the gable
        b.box(hang, {0.10f, 0.16f, 0.018f}, h.trim * 1.7f, kStd, v(0, 0, 1));
        b.box(hang - kUp * 0.15f, {0.07f, 0.07f, 0.018f}, h.trim * 1.7f, kStd, glm::normalize(v(0, 0, 1) + kUp));
    }
}

void tiledGable(Painter& b, vec3 eaves, glm::vec2 half, float rise, float curve, vec3 color, float tile) {
    const auto wide = [=](float) { return half.x; };
    const vec3 wood{0.17f, 0.100f, 0.060f};
    for (const float side : {-1.0f, 1.0f}) {
        Slope r{[=](float a, float s) { return eaves + vec3(a, rise * s / half.y + turnUp(curve, 1.0f - 1.6f * s / half.y, half.x - std::min(std::abs(a), half.x)), side * (half.y - s)); }, wide, wide, half.y};
        tiles(b, r, color, wood, true, tile, 0.0f);
        for (const float end : {-1.0f, 1.0f}) {
            std::vector<vec3> line;
            for (int i = 0; i <= 5; ++i) line.push_back(r.at(end * (half.x - 0.03f), half.y * static_cast<float>(i) / 5.0f) + kUp * (kThick + 0.03f));
            ridgeTube(b, line, 0.05f, color * 1.05f, true);
        }
    }
    const float y = eaves.y + rise + kThick + 0.05f;
    b.box({eaves.x, y, eaves.z}, {half.x, 0.06f, 0.08f}, color * 0.9f, kStd);
    b.box({eaves.x, y + 0.055f, eaves.z}, {half.x, 0.012f, 0.078f}, kPale, kStd);
    ridgeTube(b, {{eaves.x - half.x, y + 0.10f, eaves.z}, {eaves.x, y + 0.10f, eaves.z}, {eaves.x + half.x, y + 0.10f, eaves.z}}, 0.06f, color * 1.1f, true);
    for (const float end : {-1.0f, 1.0f}) ogre(b, {eaves.x + end * half.x, y + 0.03f, eaves.z}, {end, 0, 0}, 0.75f, color);
}

void skirtRoofs(Painter& b, const HouseType& h, bool detailed) {
    constexpr float kPitch = 0.42f;
    const float d = h.skirt, y = h.level(1) + 0.24f;
    for (const Wall& w : wallsOf(h)) {
        if (w.side == Side::Front && h.porch > 0.0f) continue; // the veranda has its own
        const bool ends = w.side == Side::Front || w.side == Side::Back;
        leanRoof(b, h, {kUp * y + w.out * w.off, w.along, w.out, ends ? h.half.x : h.half.y, d, kPitch, d, d}, detailed);
    }
}

void engawa(Painter& b, const HouseType& h, bool detailed) {
    const float z0 = h.half.y, z1 = z0 + h.porch, hx = h.half.x, f = h.floor;
    const vec3 wood = h.trim * 1.2f, deck{0.33f, 0.195f, 0.110f};
    const HouseOpening& door = h.mainDoor();
    const int boards = std::max(static_cast<int>(h.porch / 0.16f), 1);
    for (int i = 0; i < boards; ++i) {
        const float e = h.porch / static_cast<float>(boards);
        b.box({0, f - 0.025f, z0 + e * (static_cast<float>(i) + 0.5f)}, {hx, 0.025f, 0.5f * e - 0.003f}, jitterColor(b.rng(), deck, 0.12f), kStd);
    }
    b.box({0, f - 0.12f, z1 - 0.04f}, {hx, 0.07f, 0.04f}, wood, kStd);
    const float gap = 0.5f * door.width + 0.35f, high = h.storeys > 1 ? h.level(1) + 0.24f : h.eaves() + 0.02f;
    const float pitch = 0.42f, out = h.porch + 0.45f, head = high - pitch * h.porch - 0.07f;
    for (const float x : {-hx + 0.07f, door.at - gap, door.at + gap, hx - 0.07f}) {
        b.box({x, 0.5f * (f - 0.6f + head), z1 - 0.08f}, {0.055f, 0.5f * (head - f + 0.6f), 0.055f}, wood, kStd);
        ball(b, {x, f - 0.52f, z1 - 0.08f}, {0.17f, 0.12f, 0.17f}, {0.30f, 0.29f, 0.27f}, 1); // on a stone each
    }
    b.box({0, head, z1 - 0.08f}, {hx + 0.12f, 0.06f, 0.055f}, wood, kStd);
    if (h.storeys > 1 || !h.roof.hipped || h.roof.cover != RoofCover::Kawara) leanRoof(b, h, {{0, high, z0}, {1, 0, 0}, {0, 0, 1}, hx, out, pitch, h.skirt, h.skirt}, detailed);
    else leanRoof(b, h, {{0, high - 0.16f, z0}, {1, 0, 0}, {0, 0, 1}, hx, out, pitch, 0.0f, 0.0f}, detailed);
    if (!detailed) return;
    if (h.use != HouseUse::Home) // a row of paper lanterns
        for (float x = -hx + 0.55f; x < hx - 0.4f; x += 0.9f) {
            if (std::abs(x - door.at) < 0.75f) continue;
            rod(b, {x, head - 0.06f, z1 - 0.08f}, {x, head - 0.20f, z1 - 0.08f}, 0.006f, 0.006f, kDark, 4);
            hoopLantern(b, {x, head - 0.36f, z1 - 0.08f}, 0.105f, static_cast<int>((x + hx) / 0.9f) % 2 ? kPaperGlow : kRedGlow);
        }
    const float side = door.at > 0.0f ? -1.0f : 1.0f; // a reed blind, half let down
    const float x0 = side > 0.0f ? door.at + gap + 0.08f : -hx + 0.15f, x1 = side > 0.0f ? hx - 0.15f : door.at - gap - 0.08f;
    if (h.use == HouseUse::Home && x1 - x0 > 0.8f) {
        const float from = 0.5f * (x0 + x1) - 0.62f, to = from + 1.24f;
        for (int i = 0; i < 15; ++i) b.box({0.5f * (from + to), head - 0.09f - 0.042f * static_cast<float>(i), z1 - 0.09f}, {0.5f * (to - from), 0.017f, 0.007f}, jitterColor(b.rng(), {0.46f, 0.37f, 0.18f}, 0.12f), kStd);
        rod(b, {from, head - 0.74f, z1 - 0.09f}, {to, head - 0.74f, z1 - 0.09f}, 0.045f, 0.045f, {0.42f, 0.33f, 0.16f}, 8);
        for (const float x : {from + 0.2f, to - 0.2f}) b.box({x, head - 0.38f, z1 - 0.082f}, {0.016f, 0.34f, 0.004f}, {0.30f, 0.075f, 0.045f}, kStd);
    }
    // Clogs, left where one steps up
    for (const float x : {-0.13f, 0.10f}) {
        const vec3 at{door.at - side * (0.5f * door.width + 0.05f) + x, f + 0.045f, z1 - 0.32f};
        b.box(at, {0.045f, 0.012f, 0.115f}, {0.44f, 0.29f, 0.165f}, kStd);
        for (const float z : {-0.05f, 0.05f}) b.box(at + vec3(0, -0.028f, z), {0.045f, 0.020f, 0.012f}, {0.36f, 0.23f, 0.13f}, kStd);
        for (const float s : {-1.0f, 1.0f}) rod(b, at + vec3(0, 0.022f, 0.07f), at + vec3(0.036f * s, 0.018f, -0.03f), 0.007f, 0.007f, {0.42f, 0.07f, 0.045f}, 4);
    }
}

void noren(Painter& b, const HouseType& h) {
    const HouseOpening& door = h.mainDoor();
    const float top = h.floor + door.height + 0.03f, z = h.half.y + 0.13f, wide = door.width + 0.16f, drop = 0.52f;
    rod(b, {door.at - 0.5f * wide - 0.08f, top, z}, {door.at + 0.5f * wide + 0.08f, top, z}, 0.016f, 0.016f, {0.40f, 0.29f, 0.13f}, 7);
    constexpr int kCloths = 4;
    for (int i = 0; i < kCloths; ++i) {
        const uint32_t first = b.vertexCount();
        const float e = wide / kCloths, x0 = door.at - 0.5f * wide + e * static_cast<float>(i) + 0.008f, x1 = x0 + e - 0.016f;
        for (int k = 0; k < 4; ++k) {
            const float v0 = static_cast<float>(k) / 4.0f, v1 = v0 + 0.25f;
            auto at = [&](float x, float v) { return vec3(x, top - drop * v, z + 0.018f * std::sin(5.0f * v + static_cast<float>(i))); };
            face(b, at(x0, v0), at(x1, v0), at(x1, v1), at(x0, v1), {0, 0, 1}, h.noren * (0.92f + 0.08f * static_cast<float>(i % 2)), MeshMaterial::Foliage);
        }
        b.setSway(first, [=](vec3 p) { return 0.55f * std::max(top - p.y, 0.0f); });
    }
    const uint32_t first = b.vertexCount(); // a crest across the middle two
    for (const float side : {-1.0f, 1.0f}) {
        const vec3 c{door.at, top - 0.24f, z + side * 0.026f};
        constexpr int kSides = 20;
        for (int i = 0; i < kSides; ++i) {
            const float a0 = 2.0f * kPi * static_cast<float>(i) / kSides, a1 = 2.0f * kPi * static_cast<float>(i + 1) / kSides;
            auto on = [&](float a, float r) { return c + vec3(r * std::cos(a), r * std::sin(a), 0); };
            face(b, on(a0, 0.115f), on(a1, 0.115f), on(a1, 0.145f), on(a0, 0.145f), {0, 0, side}, kPale * 1.2f, MeshMaterial::Foliage);
        }
        for (int p = 0; p < 5; ++p) { // a cherry blossom
            const float a = 0.5f * kPi + 2.0f * kPi * static_cast<float>(p) / 5.0f;
            const vec3 d{std::cos(a), std::sin(a), 0}, q{-d.y, d.x, 0};
            face(b, c, c + d * 0.055f + q * 0.034f, c + d * 0.088f, c + d * 0.055f - q * 0.034f, {0, 0, side}, kPale * 1.2f, MeshMaterial::Foliage);
        }
    }
    b.setSway(first, [=](vec3 p) { return 0.55f * std::max(top - p.y, 0.0f); });
}

void tatami(Painter& b, const HouseType& h, int storey) {
    const float hx = h.half.x - kWall, hz = h.half.y - kWall, y = h.level(storey);
    const glm::vec4 hole = h.stairwell();
    const bool cut = storey > 0 && h.stairs.has_value();
    const int rows = std::max(static_cast<int>(2.0f * hz / 0.92f + 0.5f), 1);
    const float deep = 2.0f * hz / static_cast<float>(rows);
    for (int i = 0; i < rows; ++i) {
        const float z0 = -hz + deep * static_cast<float>(i), z1 = z0 + deep;
        auto mat = [&](float x0, float x1, float a, float c) {
            if (x1 - x0 < 0.03f || c - a < 0.03f) return;
            b.box({0.5f * (x0 + x1), y - 0.02f, 0.5f * (a + c)}, {0.5f * (x1 - x0) - 0.002f, 0.02f, 0.5f * (c - a) - 0.002f}, jitterColor(b.rng(), {0.400f, 0.405f, 0.255f}, 0.06f), kStd);
            for (const float z : {a + 0.022f, c - 0.022f}) b.box({0.5f * (x0 + x1), y - 0.0185f, z}, {0.5f * (x1 - x0) - 0.002f, 0.02f, 0.020f}, {0.075f, 0.095f, 0.060f}, kStd);
        };
        for (float x = -hx - (i % 2 ? 0.92f : 0.0f); x < hx; x += 1.84f) {
            const float x0 = std::max(x, -hx), x1 = std::min(x + 1.84f, hx);
            if (!cut || z1 <= hole.y || z0 >= hole.w || x1 <= hole.x || x0 >= hole.z) { mat(x0, x1, z0, z1); continue; }
            mat(x0, std::min(x1, hole.x), z0, z1), mat(std::max(x0, hole.z), x1, z0, z1);
            const float m0 = std::max(x0, hole.x), m1 = std::min(x1, hole.z);
            mat(m0, m1, z0, std::min(z1, hole.y)), mat(m0, m1, std::max(z0, hole.w), z1);
        }
    }
}

} // namespace ocean::housing
