#include "engine/boats/types/BargeLayout.hpp"
#include "engine/world/meshes/Meshes.hpp"
#include "engine/world/meshes/PlanParts.hpp"

#include <span>

namespace ocean {

using namespace plan_parts;
using namespace barge_layout;

namespace {

constexpr MeshMaterial kIronwork = MeshMaterial::Metal;
constexpr int kRings = 66; // so that one of them is at the break of the deck
const vec3 kGreen{0.016f, 0.070f, 0.052f}, kGreenLight{0.045f, 0.150f, 0.110f}, kBlack{0.022f, 0.024f, 0.027f}, kOxide{0.150f, 0.036f, 0.022f}, kIvory{0.66f, 0.60f, 0.47f}, kChalk{0.70f, 0.68f, 0.62f},
    kMustard{0.62f, 0.36f, 0.05f}, kTulip{0.52f, 0.060f, 0.035f}, kDelft{0.055f, 0.125f, 0.33f}, kTeak{0.36f, 0.205f, 0.105f}, kGrey{0.20f, 0.225f, 0.235f}, kTan{0.36f, 0.105f, 0.045f}, kSage{0.27f, 0.34f, 0.27f};

const Paint& paint() {
    static const Paint p = [] {
        Paint q = paintOf(ShipStyle::Wooden);
        q.honey = kTeak;
        q.coral = kTulip;
        q.gold = {0.50f, 0.33f, 0.10f};
        q.faded = true;
        return q;
    }();
    return p;
}

constexpr std::array kWindows{Porthole{-13.05f, 1.52f, 0.27f}, Porthole{-11.95f, 1.52f, 0.27f}, Porthole{-9.8f, 1.52f, 0.27f}, Porthole{-7.65f, 1.52f, 0.30f}, Porthole{-6.4f, 1.52f, 0.30f}, Porthole{-5.15f, 1.52f, 0.30f}, Porthole{-3.98f, 1.52f, 0.30f},
                              Porthole{9.55f, 0.56f, 0.19f}, Porthole{11.0f, 0.56f, 0.19f}};

vec3 lining(float y, float z) {
    if (y > (z < kBreak ? kAftDeck : kMain)) return kIvory; // bulwarks
    if (z > kBreak || y < kSaloon - 0.05f) return z > kCrew && z < kCrewEnd ? (y < kHold + 0.9f ? kTeak : kChalk) : kGrey;
    if (z < kStateroom) return y < 0.9f ? kTeak * 1.05f : kSage * 1.35f;
    return y < 0.9f ? kTeak : kIvory * 1.05f;
}

// Flat shape in the plane across x, `half` thick to either side.
void board(Painter& b, float x, float half, const std::vector<glm::vec2>& zy, vec3 color, MeshMaterial mat = kStd) {
    glm::vec2 middle{0.0f};
    for (const glm::vec2 p : zy) middle += p / static_cast<float>(zy.size());
    for (size_t i = 0; i < zy.size(); ++i) {
        const glm::vec2 p = zy[i], q = zy[(i + 1) % zy.size()];
        const auto at = [&](glm::vec2 v, float side) { return vec3(x + side * half, v.y, v.x); };
        b.flatTri(at(middle, 1), at(q, 1), at(p, 1), color, mat);
        b.flatTri(at(middle, -1), at(p, -1), at(q, -1), color * 0.94f, mat);
        b.flatQuad(at(p, -1), at(p, 1), at(q, 1), at(q, -1), color * 0.8f, mat);
    }
}

void tulips(Painter& b, vec3 at, float half, vec3 along) { // a long box of them
    b.box(at, glm::abs(along) * half + (vec3(1.0f) - glm::abs(along)) * vec3(0.12f, 0.10f, 0.12f), kChalk, kStd);
    b.box(at + vec3(0, 0.095f, 0), glm::abs(along) * (half - 0.03f) + (vec3(1.0f) - glm::abs(along)) * vec3(0.10f, 0.015f, 0.10f), kDark * 0.7f, kStd);
    const std::array<vec3, 4> colors{kTulip * 1.2f, vec3(0.80f, 0.48f, 0.06f), kChalk * 1.1f, vec3(0.62f, 0.16f, 0.24f)};
    const int count = static_cast<int>(half * 2.0f / 0.13f);
    for (int i = 0; i < count; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(count) * 2.0f - 1.0f;
        const vec3 across = vec3(along.z, 0, along.x) * (i % 2 ? 0.045f : -0.045f), foot = at + along * t * (half - 0.05f) + across + vec3(0, 0.10f, 0);
        const vec3 head = foot + vec3(b.rng().range(-0.02f, 0.02f), b.rng().range(0.20f, 0.28f), b.rng().range(-0.02f, 0.02f));
        rod(b, foot, head, 0.007f, 0.006f, kLeaf * 1.1f, 4);
        for (const float s : {1.0f, -1.0f}) b.flatTri(foot, foot + along * s * 0.07f + vec3(0, 0.17f, 0), foot + along * s * 0.025f, kLeaf * (s > 0 ? 1.2f : 0.95f), MeshMaterial::Foliage);
        lathe(b, head - vec3(0, 0.02f, 0), {{0.010f, 0.0f}, {0.036f, 0.025f}, {0.036f, 0.055f}, {0.020f, 0.085f}}, colors[static_cast<size_t>(i * 7 / 3) % 4], 7);
    }
}

void stern(Painter& b, const HullShape& hull) {
    const HullSection s = hull.at(hull.zMin());
    constexpr float kLow = 1.10f, kHigh = 1.95f, kWide = 1.35f;
    const float z = s.z;
    const std::array<float, 8> rows{s.keel, 0.15f, 0.72f, kLow, kHigh, 2.55f, 3.02f, s.rim};
    for (size_t i = 0; i + 1 < rows.size(); ++i) {
        const float y0 = rows[i], y1 = rows[i + 1], open = i == 3 ? kWide : 0.0f;
        endPanel(b, hull, z, -1.0f, y0, y1, open, 0.0f, i == 0 ? kOxide : i == 1 ? kBlack : i == 6 ? kIvory : kGreen, kIronwork);
        if (i > 0) endPanel(b, hull, z + 0.13f, 1.0f, i == 1 ? kSaloon - 0.05f : y0, y1, open, 0.12f, lining(0.5f * (y0 + y1), z) * 0.8f);
    }
    cornerPosts(b, hull, z + 0.15f, kSaloon, kAftDeck - kSlab, kTeak * 1.25f);
    for (const float y : {kLow, kHigh}) b.box({0, y, z + 0.03f}, {kWide + 0.10f, 0.055f, 0.17f}, kIvory, kStd);
    for (int i = -3; i <= 3; ++i) b.box({static_cast<float>(i) * kWide / 3.0f, 0.5f * (kLow + kHigh), z + 0.05f}, {i % 3 ? 0.030f : 0.055f, 0.5f * (kHigh - kLow), 0.07f}, kIvory, kStd);
    b.box({0, s.rim + 0.04f, z + 0.05f}, {s.halfBeam + 0.08f, 0.05f, 0.13f}, kTeak, kStd);
    for (const float side : {1.0f, -1.0f}) { // curtains inside, scrolls outside
        b.tube({{side * 1.42f, kHigh + 0.06f, z + 0.24f}, {side * 1.40f, 1.55f, z + 0.24f}, {side * 1.52f, 1.25f, z + 0.24f}, {side * 1.47f, 0.92f, z + 0.24f}}, {0.17f, 0.13f, 0.06f, 0.12f}, 10, [&](int, int k) { return kDelft * (k % 2 ? 1.8f : 1.4f); }, kStd);
        star(b, {side * 0.95f, 2.52f, z - 0.03f}, 0.17f, kMustard, {-1, 0, 0});
        star(b, {side * 1.65f, 2.52f, z - 0.03f}, 0.12f, kMustard, {-1, 0, 0});
    }
    rod(b, {-1.65f, kHigh + 0.08f, z + 0.24f}, {1.65f, kHigh + 0.08f, z + 0.24f}, 0.015f, 0.015f, b.c.gold);
}

void wheelhouse(Painter& b) {
    constexpr float y = kAftDeck, kSill = 0.95f, kHead = 1.86f, kThick = 0.05f;
    struct Side {
        vec3 from, to;
        int panes;
    };
    const float fore = kHouseDoor + 0.45f;
    const std::array<Side, 4> sides{{{{-kHouseHalf, y, kHouseFore}, {kHouseHalf, y, kHouseFore}, 5}, {{-kHouseHalf, y, kHouseAft}, {kHouseHalf, y, kHouseAft}, 5}, {{kHouseHalf, y, fore}, {kHouseHalf, y, kHouseFore}, 5}, {{-kHouseHalf, y, fore}, {-kHouseHalf, y, kHouseFore}, 5}}};
    for (const Side& s : sides) {
        const vec3 along = glm::normalize(s.to - s.from), thick = vec3(along.z, 0, along.x) * kThick;
        const float length = glm::length(s.to - s.from);
        const auto slab = [&](float t0, float t1, float y0, float y1, vec3 c, float wide = 1.0f) { b.box(s.from + along * (0.5f * (t0 + t1)) + vec3(0, 0.5f * (y0 + y1), 0), glm::abs(along) * 0.5f * (t1 - t0) + glm::abs(thick) * wide + vec3(0, 0.5f * (y1 - y0), 0), c, kStd); };
        slab(0, length, 0.0f, 0.12f, kTeak * 0.75f, 1.3f);
        const int boards = static_cast<int>(length / 0.18f);
        for (int i = 0; i < boards; ++i) { const float d = length / static_cast<float>(boards); slab(d * static_cast<float>(i), d * static_cast<float>(i + 1) - 0.008f, 0.12f, kSill, kTeak * (i % 2 ? 1.0f : 1.12f)); }
        slab(-0.04f, length + 0.04f, kSill, kSill + 0.06f, kIvory, 1.9f);
        slab(-0.04f, length + 0.04f, kHead, kHouseHigh, kIvory, 1.2f);
        for (int i = 0; i <= s.panes; ++i) { const float t = length * static_cast<float>(i) / static_cast<float>(s.panes); slab(t - 0.035f, t + 0.035f, kSill, kHead, kTeak * 1.1f, 1.1f); }
        for (int i = 0; i < s.panes; ++i) { // glints on the glass
            const vec3 c = s.from + along * (length * (static_cast<float>(i) + 0.36f) / static_cast<float>(s.panes)) + vec3(0, 1.55f, 0), slant = glm::normalize(along * 0.5f + vec3(0, 1, 0)) * 0.13f, w = along * 0.02f;
            b.flatQuad(c - slant - w, c - slant + w, c + slant + w, c + slant - w, vec3(0.72f, 0.84f, 0.88f), kStd);
            b.flatQuad(c - slant + w, c - slant - w, c + slant - w, c + slant + w, vec3(0.72f, 0.84f, 0.88f), kStd);
        }
    }
    for (const float side : {1.0f, -1.0f}) { // door frames, doors folded back against the outside
        for (const float z : {kHouseAft, fore}) b.box({side * kHouseHalf, y + 0.5f * kHouseHigh, z}, {0.065f, 0.5f * kHouseHigh, 0.065f}, kIvory, kStd);
        b.box({side * kHouseHalf, y + kHouseHigh - 0.08f, kHouseDoor}, {0.06f, 0.08f, 0.55f}, kIvory, kStd);
        const float x = side * (kHouseHalf + 0.13f), z = fore + 0.50f;
        b.box({x, y + 0.52f, z}, {0.022f, 0.44f, 0.42f}, kGreenLight, kStd);
        for (const float d : {-0.38f, 0.38f}) b.box({x, y + 1.40f, z + d}, {0.022f, 0.46f, 0.045f}, kGreenLight, kStd);
        b.box({x, y + 1.84f, z}, {0.022f, 0.05f, 0.42f}, kGreenLight, kStd);
        ball(b, {x + side * 0.04f, y + 1.0f, z + 0.36f}, vec3(0.028f), b.c.gold, 1);
    }
    // Roof: a gentle camber, white on top, with an edge of teak
    constexpr float kOver = 0.28f;
    const float half = kHouseHalf + kOver, z0 = kHouseAft - kOver, z1 = kHouseFore + kOver, base = y + kHouseHigh;
    constexpr int kSteps = 12;
    const auto crown = [&](int i) { const float u = static_cast<float>(i) / kSteps * 2.0f - 1.0f; return vec3(u * half, base + 0.05f + 0.20f * (1.0f - u * u), 0); };
    for (int i = 0; i < kSteps; ++i) {
        const vec3 p = crown(i), q = crown(i + 1), a{0, 0, z0}, c{0, 0, z1};
        b.flatQuad(p + a, p + c, q + c, q + a, kChalk * 0.92f, kStd);
        for (const auto& [end, flip] : {std::pair(a, false), std::pair(c, true)}) {
            const vec3 lo0{p.x, base, 0}, lo1{q.x, base, 0};
            if (flip) b.flatQuad(lo0 + end, lo1 + end, q + end, p + end, kTeak, kStd);
            else b.flatQuad(lo0 + end, p + end, q + end, lo1 + end, kTeak, kStd);
        }
    }
    b.flatQuad({-half, base, z0}, {half, base, z0}, {half, base, z1}, {-half, base, z1}, kIvory * 0.9f, kStd);
    for (const float side : {1.0f, -1.0f}) b.box({side * half, base + 0.03f, 0.5f * (z0 + z1)}, {0.03f, 0.05f, 0.5f * (z1 - z0) + 0.02f}, kTeak, kStd);
    for (int i = 0; i < 4; ++i) b.box({0, base - 0.05f, glm::mix(kHouseAft, kHouseFore, (static_cast<float>(i) + 0.5f) / 4.0f)}, {kHouseHalf, 0.05f, 0.04f}, kTeak, kStd);
    // A horn on the roof, a lifebuoy outside, tulips under the front windows
    lathe(b, {0.9f, base + 0.16f, kHouseFore - 0.5f}, {{0.05f, 0.0f}, {0.05f, 0.12f}, {0.03f, 0.14f}}, b.c.gold, 10);
    b.tube({{0.9f, base + 0.30f, kHouseFore - 0.75f}, {0.9f, base + 0.30f, kHouseFore - 0.35f}, {0.9f, base + 0.30f, kHouseFore - 0.22f}}, {0.03f, 0.045f, 0.10f}, 10, [&](int, int) { return b.c.gold; }, kStd, false);
    for (const float side : {1.0f, -1.0f}) {
        const vec3 c{side * (kHouseHalf + 0.10f), y + 0.52f, -8.6f};
        for (int k = 0; k < 8; ++k) {
            std::vector<vec3> arc;
            for (int i = 0; i <= 3; ++i) { const float a = 2.0f * kPi * (static_cast<float>(k) + static_cast<float>(i) / 3.0f) / 8.0f; arc.push_back(c + vec3(0, std::sin(a), std::cos(a)) * 0.27f); }
            b.tube(arc, std::vector<float>(arc.size(), 0.062f), 8, [&](int, int) { return k % 2 ? kTulip * 1.2f : kChalk; }, kStd, false);
        }
    }
    for (const float x : {-0.95f, 0.95f}) tulips(b, {x, y + 0.78f, kHouseFore + 0.20f}, 0.62f, {1, 0, 0});
}

void bicycle(Painter& b, vec3 at, vec3 color) { // stands along Z
    const vec3 back = at + vec3(0, 0.34f, -0.52f), front = at + vec3(0, 0.34f, 0.52f), crank = at + vec3(0, 0.30f, -0.08f), seat = at + vec3(0, 0.80f, -0.24f), head = at + vec3(0, 0.80f, 0.34f);
    for (const vec3 hub : {back, front}) {
        ring(b, hub, {1, 0, 0}, 0.32f, 0.022f, kBlack, 24);
        ring(b, hub, {1, 0, 0}, 0.295f, 0.010f, vec3(0.45f), 24);
        for (int i = 0; i < 10; ++i) { const float a = kPi * static_cast<float>(i) / 5.0f; rod(b, hub, hub + vec3(0, std::sin(a), std::cos(a)) * 0.30f, 0.004f, 0.004f, vec3(0.42f), 3); }
    }
    for (const auto& [p, q] : std::initializer_list<std::pair<vec3, vec3>>{{back, crank}, {back, seat - vec3(0, 0.10f, 0)}, {crank, seat}, {crank, head - vec3(0, 0.12f, 0)}, {seat - vec3(0, 0.08f, 0), head - vec3(0, 0.02f, 0)}, {head + vec3(0, 0.14f, -0.04f), front}}) rod(b, p, q, 0.016f, 0.016f, color, 6);
    cushion(b, seat + vec3(0, 0.06f, -0.03f), {0.07f, 0.03f, 0.12f}, kTan * 0.6f, 3.0f, 1);
    b.tube({head + vec3(-0.27f, 0.16f, -0.18f), head + vec3(-0.25f, 0.20f, 0.0f), head + vec3(0, 0.17f, 0.0f), head + vec3(0.25f, 0.20f, 0.0f), head + vec3(0.27f, 0.16f, -0.18f)}, std::vector<float>(5, 0.012f), 6, [](int, int) { return vec3(0.45f); }, kStd);
    b.box(head + vec3(0, 0.02f, 0.27f), {0.17f, 0.11f, 0.13f}, vec3(0.42f, 0.28f, 0.13f), kStd); // basket
    blossoms(b, head + vec3(0, 0.17f, 0.27f), 0.12f, 5, 0.045f);
}

void leeboard(Painter& b, const HullShape& hull, float side) {
    const vec3 pivot{side * (hull.at(3.9f).halfBeam + 0.17f), 1.72f, 3.9f};
    std::vector<glm::vec2> outline;
    const float tilt = 0.36f; // raised, but its foot is in the water
    const auto turned = [&](float along, float up) { return glm::vec2(pivot.z - along * std::cos(tilt) + up * std::sin(tilt) * -1.0f, pivot.y - along * std::sin(tilt) + up * std::cos(tilt)); };
    constexpr int kArc = 14;
    for (int i = 0; i <= kArc; ++i) { const float a = kPi * (static_cast<float>(i) / kArc - 0.5f); outline.push_back(turned(3.05f + 0.85f * std::cos(a), 0.98f * std::sin(a) - 0.18f)); } // round foot
    for (int i = 0; i <= 6; ++i) { const float a = kPi * (static_cast<float>(i) / 6.0f + 0.5f); outline.push_back(turned(0.22f * std::cos(a), 0.30f * std::sin(a))); }
    board(b, pivot.x, 0.055f, outline, kTeak * 1.15f);
    for (const float d : {0.9f, 1.8f, 2.7f}) { // iron straps
        const float half = glm::mix(0.36f, 0.92f, d / 3.0f);
        const glm::vec2 p = turned(d, half - 0.16f * d / 3.0f), q = turned(d, -half - 0.16f * d / 3.0f);
        rod(b, {pivot.x + side * 0.055f, p.y, p.x}, {pivot.x + side * 0.055f, q.y, q.x}, 0.028f, 0.028f, kBlack * 1.6f, 6);
    }
    disc(b, pivot + vec3(side * 0.062f, 0, 0), {side, 0, 0}, 0.0f, 0.17f, kBlack * 1.6f, kIronwork, 16);
    ball(b, pivot + vec3(side * 0.07f, 0, 0), {0.05f, 0.08f, 0.08f}, b.c.gold, 2);
    const glm::vec2 tail = turned(3.5f, 0.55f);
    rod(b, {pivot.x, tail.y, tail.x}, {side * hull.at(tail.x).halfBeam, hull.at(tail.x).rim + 0.05f, tail.x + 0.15f}, 0.014f, 0.014f, kIron * 1.6f, 5); // chain that lifts it
}

void plates(Painter& b, const HullShape& hull) { // how an iron ship is put together: seams and rivets
    for (const float side : {1.0f, -1.0f})
        for (float z = -13.9f; z < 14.6f; z += 2.35f) {
            const HullSection s = hull.at(z);
            for (float y = 0.2f; y < s.rim - 0.55f; y += 0.105f) {
                const auto [p, n] = onSkin(hull, z, y, side, -0.004f);
                if (std::ranges::any_of(kWindows, [&](const Porthole& w) { return std::abs(w.z - z) < w.radius + 0.12f && std::abs(w.y - y) < w.radius + 0.12f; })) continue;
                const vec3 fore = glm::normalize(glm::cross(vec3(0, 1, 0), n));
                for (const float d : {-0.045f, 0.045f}) b.box(p + fore * d, {0.013f, 0.013f, 0.010f}, (y < 0.72f ? kBlack : kGreen) * 1.9f, kIronwork, fore, glm::cross(n, fore));
            }
        }
}

} // namespace

void meshBargeHull(MeshBuilder& builder) {
    Painter b(builder, paint());
    static const BoatType type = barge();
    const HullShape& hull = type.hull;
    ShellStyle style;
    style.rings = kRings;
    style.levels = {0.72f, 1.1f, 1.5f, 2.0f, 2.5f, 9.0f};
    style.bottom = kOxide;
    style.rail = kTeak * 1.05f;
    style.transom = false;
    style.skin = kIronwork;
    style.side = [&](int k, float, float) { return k == 0 ? kBlack : kGreen; };
    style.lining = lining;
    style.beams = kChalk * 0.9f, style.frames = kIvory * 0.85f, style.keel = kBlack;
    style.deck = [&](const DeckLevel& d, float x, float z, vec3 plank) {
        const bool odd = (static_cast<int>(std::floor(x / 0.26f)) + static_cast<int>(std::floor(z / 0.49f))) % 2 != 0;
        if (d.y == kSaloon && z > kStateroom && z < kLiving && x < kBath) return odd ? kChalk : kDelft * 2.2f;            // bathroom
        if (d.y == kSaloon && z > kLiving && z < -5.3f && x < -0.7f) return odd ? kChalk : vec3(0.050f, 0.052f, 0.055f); // galley
        if (d.y == kHold) return z > kCrew ? plank * vec3(0.92f, 0.78f, 0.64f) : plank * vec3(0.62f, 0.55f, 0.50f);
        return plank * (d.y == kSaloon ? vec3(0.86f, 0.70f, 0.54f) : vec3(0.98f, 0.88f, 0.78f));
    };
    style.ceiling = [&](const DeckLevel& d, float z) { return d.y == kAftDeck || z > kCrew ? kChalk : kGrey * 1.1f; };
    const uint32_t shell = b.indexCount();
    hullShell(b, hull, plan().decks, plan().gates, style);
    cutPortholes(b, hull, shell, kWindows);
    const uint32_t rest = b.indexCount();
    portholes(b, hull, kWindows, b.c.gold, kTeak * 0.9f, false);
    stern(b, hull);
    plates(b, hull);

    // The painted top strake, white with a yellow line, and the heavy wales
    for (const auto& [z0, z1] : {std::pair(-14.98f, -3.14f), std::pair(-2.56f, -1.56f), std::pair(-0.34f, 15.9f)}) {
        band(b, hull, kRings, z0, z1, 0.02f, 0.40f, 0.012f, kIvory, kIronwork);
        band(b, hull, kRings, z0, z1, 0.40f, 0.455f, 0.014f, kMustard, kIronwork);
        wale(b, hull, kRings, z0, z1, underRail(hull, 0.52f), 0.062f, kBlack * 1.3f, kIronwork);
    }
    for (const float side : {1.0f, -1.0f}) { // painted bows
        for (int i = 0; i < 3; ++i) {
            const float z = 14.75f - 0.62f * static_cast<float>(i);
            const HullSection s = hull.at(z);
            const auto [p, n] = onSkin(hull, z, s.rim - 0.21f, side, -0.03f);
            star(b, p, 0.15f - 0.02f * static_cast<float>(i), i == 1 ? kTulip : kDelft * 1.5f, glm::normalize(glm::cross(vec3(0, 1, 0), n)));
        }
        const auto [eye, n] = onSkin(hull, 15.0f, 1.55f, side, -0.02f);
        ring(b, eye, n, 0.17f, 0.045f, kBlack * 1.8f, 16); // hawsepipe
        disc(b, eye, n, 0.0f, 0.16f, kBlack * 0.3f, kStd, 16);
        leeboard(b, hull, side);
        for (const float z : {-12.4f, -8.7f, -4.6f, 6.4f, 9.3f}) { // rope fenders
            const HullSection s = hull.at(z);
            const vec3 top{side * (s.halfBeam + 0.13f), s.rim - 0.55f, z};
            rod(b, {side * s.halfBeam, s.rim + 0.04f, z}, top, 0.012f, 0.012f, kRope * 0.7f, 5);
            lathe(b, top - vec3(0, 0.62f, 0), {{0.05f, 0.0f}, {0.12f, 0.08f}, {0.135f, 0.32f}, {0.11f, 0.55f}, {0.04f, 0.62f}}, kRope * 0.85f, 10);
        }
    }
    ladderRungs(b, type, kBlack * 2.0f);

    // Inside: walls, stairs
    walls(b, hull, plan(), {.color = [&](const Wall& w, vec3 p, float face) {
        const float z = w.across ? w.at + face * 0.4f : p.z, x = w.across ? p.x : w.at + face * 0.4f;
        if (p.y < kSaloon - 0.05f || (z > kBreak && p.y < kMain)) return z > kCrew && z < kCrewEnd ? (p.y < kHold + 0.9f ? kTeak : kChalk) : kGrey * 1.1f;
        if (z > kBreak) return kIvory;                                                        // front of the cabin, from the deck
        if (z > kStateroom && z < kLiving && x < kBath) return p.y < 1.0f ? kDelft * 1.7f : kChalk; // bathroom
        if (z < kStateroom) return p.y < 0.9f ? kTeak * 1.05f : kSage * 1.35f;
        return p.y < 0.9f ? kTeak : kIvory * 1.05f;
    }, .trim = kTeak * 1.25f});
    stairs(b, plan(), kTeak * 0.8f, kTeak * 1.35f);
    for (const Rail& r : plan().rails) {
        const vec3 up{0, kRailHeight, 0}, along = r.to - r.from;
        const float length = glm::length(along);
        const bool inside = r.from.y == kSaloon || r.from.z < kHouseFore - 0.1f;
        rod(b, r.from + up, r.to + up, 0.035f, 0.035f, kTeak * 1.2f, 8);
        if (!inside) rod(b, r.from + 0.5f * up, r.to + 0.5f * up, 0.014f, 0.014f, kChalk, 6);
        const int posts = std::max(static_cast<int>(std::round(length / (inside ? 0.22f : 0.85f))), 1);
        for (int i = 0; i <= posts; ++i) {
            const vec3 p = r.from + along * (static_cast<float>(i) / static_cast<float>(posts));
            rod(b, p, p + up, inside ? 0.017f : 0.024f, inside ? 0.017f : 0.024f, inside ? kTeak : kChalk, 7);
            if (i == 0 || i == posts) ball(b, p + up + vec3(0, 0.03f, 0), vec3(0.05f), b.c.gold, 1);
        }
    }
    wheelhouse(b);

    // Hatch boards over the hold, under a painted coaming
    const float hatchY = kMain + kHatchHigh, hatchZ = 0.5f * (kHatchAft + kHatchFore), hatchLong = 0.5f * (kHatchFore - kHatchAft);
    b.box({0, kMain + 0.15f, hatchZ}, {kHatchHalf, 0.16f, hatchLong}, kGreen * 1.6f, kIronwork);
    b.box({0, kMain + 0.33f, hatchZ}, {kHatchHalf + 0.05f, 0.03f, hatchLong + 0.05f}, kIvory, kStd);
    for (int i = 0; i < 8; ++i) {
        const float half = kHatchHalf / 8.0f, x = -kHatchHalf + half * (2.0f * static_cast<float>(i) + 1.0f);
        b.box({x, hatchY - 0.03f, hatchZ}, {half - 0.012f, 0.035f, hatchLong - 0.02f}, kTeak * (i % 3 == 0 ? 1.0f : i % 3 == 1 ? 1.2f : 1.1f), kStd);
    }
    for (const float z : {hatchZ - 0.9f, hatchZ + 0.9f}) b.box({0, hatchY + 0.015f, z}, {kHatchHalf, 0.018f, 0.05f}, kBlack * 1.8f, kIronwork);
    for (int i = 0; i < 3; ++i) ring(b, {1.2f, hatchY + 0.045f + 0.05f * static_cast<float>(i), hatchZ - 0.25f}, {0, 1, 0}, 0.27f - 0.03f * static_cast<float>(i), 0.028f, kRope * (i % 2 ? 0.8f : 0.95f), 20); // coiled rope

    for (const float side : {1.0f, -1.0f}) { // skylights over the living room
        const vec3 c{side * 1.9f, kAftDeck, -5.4f};
        b.box(c + vec3(0, 0.13f, 0), {0.65f, 0.13f, 0.95f}, kTeak, kStd);
        const vec3 ridge{0, 0.44f, 0};
        for (const float s : {1.0f, -1.0f}) {
            const vec3 eave{s * 0.65f, 0.26f, 0}, l{0, 0, 0.95f};
            if (s > 0) b.flatQuad(c + eave - l, c + ridge - l, c + ridge + l, c + eave + l, {0.95f, 0.72f, 0.40f}, MeshMaterial::Lamp);
            else b.flatQuad(c + eave - l, c + eave + l, c + ridge + l, c + ridge - l, {0.95f, 0.72f, 0.40f}, MeshMaterial::Lamp);
            for (int i = 0; i <= 5; ++i) { const vec3 z{0, 0.01f, -0.95f + 0.38f * static_cast<float>(i)}; rod(b, c + eave + z, c + ridge + z, 0.018f, 0.018f, kIvory, 5); }
            for (const float z : {-0.95f, 0.95f}) b.flatTri(c + vec3(0.65f, 0.26f, z), c + vec3(z > 0 ? 0.0f : -0.65f, z > 0 ? 0.44f : 0.26f, z), c + vec3(z > 0 ? -0.65f : 0.0f, z > 0 ? 0.26f : 0.44f, z), kTeak, kStd);
        }
        rod(b, c + ridge - vec3(0, 0, 1.0f), c + ridge + vec3(0, 0, 1.0f), 0.03f, 0.03f, kTeak * 1.2f, 6);
        tulips(b, {side * 1.75f, kAftDeck + 0.70f, kBreak + 0.17f}, 0.66f, {1, 0, 0});
    }
    // Stovepipe with its hat
    rod(b, {kStove.x, kAftDeck, kStove.y}, {kStove.x, kAftDeck + 1.35f, kStove.y}, 0.085f, 0.085f, kBlack * 2.0f, 10);
    lathe(b, {kStove.x, kAftDeck, kStove.y}, {{0.17f, 0.0f}, {0.17f, 0.05f}, {0.10f, 0.08f}}, b.c.gold, 12);
    b.cone({kStove.x, kAftDeck + 1.42f, kStove.y}, {kStove.x, kAftDeck + 1.60f, kStove.y}, 0.20f, 12, kBlack * 2.0f, kStd, true);
    bicycle(b, {-2.42f, kAftDeck, -9.0f}, kTulip);

    // Mast, its case, stays and nest
    mast(b, {0, kHold, kMast}, {0, 18.9f, kMast}, 0.27f, kTeak * 1.25f, kBlack * 2.2f);
    rod(b, {0, 17.4f, kMast}, {0, 18.9f, kMast}, 0.15f, 0.12f, kChalk, 12);
    ball(b, {0, 19.0f, kMast}, vec3(0.16f), kMustard);
    for (const float side : {1.0f, -1.0f}) b.box({side * 0.36f, kMain + 0.55f, kMast}, {0.07f, 0.55f, 0.34f}, kGreen * 1.8f, kIronwork);
    b.box({0, kMain + 1.05f, kMast}, {0.46f, 0.05f, 0.38f}, kMustard, kStd);
    for (const CrowsNest& nest : type.nests) crowsNest(b, hull, nest, kTeak * 1.2f, kIvory, kRope * 0.55f);
    rod(b, {0, 3.2f, 16.1f}, {0, 17.0f, kMast}, 0.024f, 0.024f, kRope * 0.5f, 5);
    // Stem with its knob
    b.box({0, 3.35f, 16.12f}, {0.10f, 0.32f, 0.13f}, kGreen * 1.5f, kIronwork);
    ball(b, {0, 3.78f, 16.12f}, vec3(0.17f), kMustard);

    // Wheel stand, lanterns
    b.box({0, kAftDeck + 0.45f, kWheelZ + 0.02f}, {0.14f, 0.45f, 0.11f}, kTeak * 1.1f, kStd);
    b.box({0, kAftDeck + 0.05f, kWheelZ}, {0.34f, 0.05f, 0.24f}, kTeak * 0.8f, kStd);
    rod(b, {0, kAftDeck + 1.05f, kWheelZ - 0.05f}, {0, kAftDeck + 1.05f, kWheelZ + 0.20f}, 0.07f, 0.07f, b.c.gold, 10);
    for (const vec3& l : type.lanterns) {
        shipLantern(b, l, l.z < -14.0f ? 1.8f : 1.1f, b.c.gold);
        if (l.z < -14.0f) rod(b, {0, 3.4f, l.z}, l - vec3(0, 0.32f, 0), 0.05f, 0.04f, b.c.gold);
        else if (l.z < -5.0f) rod(b, l + vec3(0, 0.33f, 0), l + vec3(0, 0.33f, -0.25f), 0.02f, 0.02f, b.c.gold);
        else rod(b, l + vec3(0, 0.33f, 0), l + vec3(0, 0.33f, -0.36f), 0.02f, 0.02f, b.c.gold);
    }
    b.grainWood(rest);
}

void meshBargeInterior(MeshBuilder& builder) {
    Painter b(builder, paint());
    static const BoatType type = barge();
    const HullShape& hull = type.hull;
    const uint32_t first = b.indexCount();
    for (const CabinLight& l : type.cabinLights) cabinLantern(b, l.position, (l.position.y > kMain ? kAftDeck : kMain) - kSlab);
    // Curtains beside the portholes, on brass rods
    for (const Porthole& p : kWindows) {
        if (p.z > 0.0f) continue;
        for (const float side : {1.0f, -1.0f}) {
            const auto [c, n] = onSkin(hull, p.z, p.y, side, 0.23f);
            const vec3 fore = glm::normalize(glm::cross(vec3(0, 1, 0), n)), cloth = p.z < kStateroom ? kTulip * 1.1f : kDelft * 1.7f;
            rod(b, c - fore * 0.50f + vec3(0, 0.36f, 0), c + fore * 0.50f + vec3(0, 0.36f, 0), 0.011f, 0.011f, b.c.gold, 6);
            for (const float s : {1.0f, -1.0f}) b.tube({c + fore * s * 0.41f + vec3(0, 0.36f, 0), c + fore * s * 0.40f, c + fore * s * 0.45f - vec3(0, 0.20f, 0), c + fore * s * 0.42f - vec3(0, 0.40f, 0)}, {0.085f, 0.07f, 0.04f, 0.07f}, 8, [&](int, int k) { return cloth * (k % 2 ? 1.0f : 0.8f); }, kStd);
        }
    }
    // Delft tiles behind the galley: a ship, a flower, a mill of strokes on each
    const auto tiles = [&](float x0, float x1, float y0, float y1, float z, float face) {
        constexpr float kTile = 0.16f;
        int n = 0;
        for (float x = x0; x + kTile <= x1 + 1e-3f; x += kTile)
            for (float y = y0; y + kTile <= y1 + 1e-3f; y += kTile, ++n) {
                const vec3 c{x + 0.5f * kTile, y + 0.5f * kTile, z};
                b.box(c, {0.5f * kTile - 0.004f, 0.5f * kTile - 0.004f, 0.012f}, kChalk * b.rng().range(0.95f, 1.12f), kStd);
                const vec3 f = c + vec3(0, 0, face * 0.014f), ink = kDelft * 1.3f;
                if (n % 3 == 0) star(b, f, 0.042f, ink);
                else if (n % 3 == 1) { b.box(f, {0.040f, 0.006f, 0.002f}, ink, kStd); b.flatTri(f + vec3(-0.03f * face, 0.012f, 0), f + vec3(0.03f * face, 0.012f, 0), f + vec3(0, 0.055f, 0), ink, kStd); }
                else for (int k = 0; k < 4; ++k) ball(b, f + vec3(k & 1 ? 0.025f : -0.025f, k & 2 ? 0.025f : -0.025f, 0), {0.015f, 0.015f, 0.003f}, ink, 1);
            }
    };
    tiles(-3.05f, -0.62f, 0.98f, 1.95f, kLiving + kWallHalf + 0.02f, 1.0f);
    tiles(-3.05f, -0.62f, 1.05f, 1.55f, kLiving - kWallHalf - 0.02f, -1.0f);
    // Copper pans over the galley, plates on a shelf over the steps
    rod(b, {-2.25f, 2.02f, -8.3f}, {-2.25f, 2.02f, -5.4f}, 0.018f, 0.018f, b.c.gold);
    for (int i = 0; i < 6; ++i) {
        const float z = -8.05f + 0.48f * static_cast<float>(i);
        rod(b, {-2.25f, 2.02f, z}, {-2.25f, 1.88f, z}, 0.008f, 0.008f, kIron, 4);
        if (i % 2) { for (int k = 0; k < 5; ++k) ball(b, vec3(-2.25f, 1.86f - 0.05f * static_cast<float>(k), z) + aroundY(2.2f * static_cast<float>(k), 0.03f), vec3(0.040f), i == 3 ? kLeaf * 1.6f : b.c.white, 1); continue; }
        rod(b, {-2.25f, 1.89f, z}, {-2.25f, 1.76f, z}, 0.014f, 0.016f, kIron * 2.0f);
        disc(b, {-2.25f, 1.65f, z}, {1, 0, 0}, 0.0f, 0.12f, vec3(0.50f, 0.20f, 0.075f));
        disc(b, {-2.25f, 1.65f, z}, {-1, 0, 0}, 0.0f, 0.12f, vec3(0.50f, 0.20f, 0.075f));
        ring(b, {-2.25f, 1.65f, z}, {1, 0, 0}, 0.12f, 0.020f, vec3(0.58f, 0.24f, 0.09f));
    }
    bunting(b, {kStudy, 2.10f, kLiving + 0.05f}, {3.0f, 2.10f, kBreak - 0.10f}, 0.10f, 18, 0.16f);
    bunting(b, {0.2f, 2.10f, kBreak - 0.10f}, {-3.0f, 2.10f, -5.0f}, 0.10f, 14, 0.16f);
    // Cheeses on a shelf and clogs by the steps
    b.box({0.95f, 1.62f, kLiving + 0.02f}, {0.40f, 0.02f, 0.14f}, kTeak * 1.2f, kStd);
    for (int i = 0; i < 3; ++i) lathe(b, {0.68f + 0.27f * static_cast<float>(i), 1.64f, kLiving + 0.03f}, {{0.09f, 0.0f}, {0.12f, 0.035f}, {0.12f, 0.075f}, {0.09f, 0.11f}, {0.0f, 0.112f}}, i == 1 ? kTulip : vec3(0.72f, 0.44f, 0.09f), 14);
    for (const float x : {-0.98f, -0.80f}) {
        b.sphere({x, 0.055f, -3.48f}, {0.055f, 0.055f, 0.14f}, 2, [&](vec3 d) { return d.y > 0.55f && d.z > 0.1f ? kDark * 0.5f : vec3(0.72f, 0.46f, 0.11f); }, kStd);
        ball(b, {x, 0.075f, -3.62f}, {0.035f, 0.04f, 0.045f}, vec3(0.72f, 0.46f, 0.11f), 1);
    }
    // Lashing rails along the hold, and nets of rope over the cargo's side
    for (const float side : {1.0f, -1.0f})
        for (const float y : {-0.35f, 0.35f}) {
            std::vector<vec3> line;
            for (float z = kBreak + 0.3f; z < kCrew - 0.2f; z += 0.8f) line.push_back(onSkin(hull, z, y, side, 0.24f).first);
            b.tube(line, std::vector<float>(line.size(), 0.022f), 6, [&](int, int) { return kMustard * 0.8f; }, kStd);
        }
    b.grainWood(first);
}

void meshBargeRudder(MeshBuilder& builder) { // hinge at the origin; the great board of a tjalk
    Painter b(builder, paint());
    board(b, 0.0f, 0.065f, {{-0.05f, -1.35f}, {-1.55f, -1.35f}, {-1.75f, -0.9f}, {-1.55f, 0.2f}, {-0.95f, 1.0f}, {-0.70f, 2.2f}, {-0.05f, 2.2f}}, kGreen * 1.2f, kIronwork);
    board(b, 0.0f, 0.072f, {{-0.03f, -1.38f}, {-1.62f, -1.38f}, {-1.80f, -0.9f}, {-1.66f, 0.12f}, {-0.03f, 0.12f}}, kOxide, kIronwork);
    board(b, 0.0f, 0.10f, {{0.02f, 2.15f}, {-0.72f, 2.15f}, {-0.78f, 2.75f}, {-0.55f, 3.0f}, {0.02f, 2.9f}}, kIvory);
    for (const float side : {1.0f, -1.0f}) star(b, {side * 0.115f, 2.55f, -0.38f}, 0.17f, kTulip, {0, 0, -side});
    rod(b, {0, 2.9f, -0.15f}, {0, 3.12f, -0.15f}, 0.06f, 0.05f, kMustard, 8);
    ball(b, {0, 3.2f, -0.15f}, vec3(0.12f), kMustard);
    for (const float y : {-0.8f, 0.6f, 1.7f}) b.box({0, y, -0.35f}, {0.085f, 0.045f, 0.36f}, kBlack * 2.0f, kIronwork);
}

// --- The sail. +X runs aft along the boom, y = 0 is the boom.
namespace {

constexpr float kLuff = 0.34f, kFoot = 10.7f, kThroat = 8.7f, kPeakX = 5.6f, kPeakY = 12.0f, kLow = 0.16f;

float headAt(float u) { return glm::mix(kThroat, kPeakY, u) + 0.55f * std::sin(kPi * u); } // the gaff is bent
glm::vec2 clothAt(float u, float v) {
    const float leech = glm::mix(kFoot, kPeakX, v) + 0.45f * std::sin(kPi * v);
    return {glm::mix(kLuff, leech, u), glm::mix(kLow, headAt(u), v) - (1.0f - v) * 0.0f};
}
float bellyAt(float u, float v) { return 1.25f * std::sin(kPi * std::pow(u, 0.72f)) * std::sin(kPi * (0.10f + 0.82f * v)); }
vec3 sailAt(float u, float v) { return {clothAt(u, v), bellyAt(u, v)}; }
vec3 sailNormal(float u, float v) { return glm::cross(sailAt(std::min(u + 0.02f, 1.0f), v) - sailAt(std::max(u - 0.02f, 0.0f), v), sailAt(u, std::min(v + 0.02f, 1.0f)) - sailAt(u, std::max(v - 0.02f, 0.0f))); }

} // namespace

void meshBargeSail(MeshBuilder& builder) {
    Painter b(builder, paint());
    constexpr int kX = 32, kY = 22;
    const auto loose = [](float u, float v) { return u * 4.0f * v * (1.0f - v); }; // it flutters where nothing holds it
    std::vector<uint32_t> id;
    for (int i = 0; i < kX; ++i) {
        const vec3 cloth = kTan * (i / 2 % 2 ? 1.0f : 0.90f) * (i % 2 ? 1.0f : 0.985f);
        for (int j = 0; j <= kY; ++j)
            for (int k = i; k <= i + 1; ++k) {
                const float u = static_cast<float>(k) / kX, v = static_cast<float>(j) / kY;
                id.push_back(b.vertex(sailAt(u, v), sailNormal(u, v), cloth, MeshMaterial::Sail, loose(u, v)));
            }
        const size_t base = id.size() - 2 * (kY + 1);
        for (size_t j = 0; j < kY; ++j) b.quad(id[base + 2 * j], id[base + 2 * j + 1], id[base + 2 * j + 3], id[base + 2 * j + 2]);
    }
    for (const float lift : {0.045f, -0.045f}) {
        const auto spot = [&](float u, float v, vec3 color) { return b.vertex(sailAt(u, v) + vec3(0, 0, lift), sailNormal(u, v), color, MeshMaterial::Sail, loose(u, v)); };
        const auto patch = [&](glm::vec2 p, glm::vec2 q, glm::vec2 r, glm::vec2 s, vec3 color) { b.quad(spot(p.x, p.y, color), spot(q.x, q.y, color), spot(r.x, r.y, color), spot(s.x, s.y, color)); };
        // A tulip in white, sewn on where the sail is widest: petals from a centre, a stem and two leaves
        constexpr float kU = 0.47f, kV = 0.56f, kWide = 0.150f, kHigh = 0.150f;
        const vec3 white = vec3(0.74f, 0.66f, 0.52f);
        const std::array<glm::vec2, 15> petals{{{0.0f, -1.0f}, {0.45f, -0.92f}, {0.80f, -0.60f}, {0.92f, -0.10f}, {0.86f, 0.45f}, {0.98f, 1.0f}, {0.42f, 0.52f}, {0.0f, 1.08f}, {-0.42f, 0.52f}, {-0.98f, 1.0f}, {-0.86f, 0.45f}, {-0.92f, -0.10f}, {-0.80f, -0.60f}, {-0.45f, -0.92f}, {0.0f, -1.0f}}};
        constexpr int kRings = 5;
        for (size_t i = 0; i + 1 < petals.size(); ++i)
            for (int r = 0; r < kRings; ++r) {
                const float r0 = static_cast<float>(r) / kRings, r1 = static_cast<float>(r + 1) / kRings;
                const auto at = [&](glm::vec2 p, float k) { return glm::vec2(kU + p.x * k * kWide, kV + p.y * k * kHigh * 0.82f); };
                patch(at(petals[i], r0), at(petals[i], r1), at(petals[i + 1], r1), at(petals[i + 1], r0), white);
            }
        for (int i = 0; i < 6; ++i) {
            const float v0 = kV - kHigh * 0.8f - 0.030f * static_cast<float>(i), v1 = v0 - 0.030f;
            patch({kU - 0.010f, v0}, {kU + 0.010f, v0}, {kU + 0.010f, v1}, {kU - 0.010f, v1}, white);
            const float t0 = static_cast<float>(i) / 6.0f, t1 = static_cast<float>(i + 1) / 6.0f, low = kV - kHigh * 0.8f - 0.18f;
            for (const float s : {1.0f, -1.0f}) {
                const auto leaf = [&](float t, float w) { return glm::vec2(kU + s * (0.012f + 0.115f * std::sin(0.5f * kPi * t) + w * std::sin(kPi * t)), low + 0.165f * t); };
                patch(leaf(t0, -0.018f), leaf(t0, 0.018f), leaf(t1, 0.018f), leaf(t1, -0.018f), white);
            }
        }
        for (const float v : {0.13f, 0.25f}) { // two rows of reefing points on a stronger band
            for (int i = 0; i < 24; ++i) patch({static_cast<float>(i) / 24.0f, v}, {static_cast<float>(i + 1) / 24.0f, v}, {static_cast<float>(i + 1) / 24.0f, v + 0.014f}, {static_cast<float>(i) / 24.0f, v + 0.014f}, kTan * 0.72f);
            for (int i = 1; i < 20; ++i) patch({0.05f * static_cast<float>(i), v - 0.032f}, {0.05f * static_cast<float>(i) + 0.004f, v - 0.032f}, {0.05f * static_cast<float>(i) + 0.004f, v + 0.02f}, {0.05f * static_cast<float>(i), v + 0.02f}, kRope);
        }
    }
    // The gaff goes up with it; hoops hold the luff to the mast
    std::vector<vec3> gaff;
    for (int i = 0; i <= 14; ++i) { const float u = static_cast<float>(i) / 14.0f * 1.06f - 0.03f; gaff.emplace_back(glm::mix(kLuff, kPeakX, u), headAt(std::clamp(u, 0.0f, 1.0f)) + 0.11f + (u > 1.0f ? (u - 1.0f) * 2.0f : 0.0f), 0.0f); }
    std::vector<float> thick;
    for (size_t i = 0; i < gaff.size(); ++i) thick.push_back(glm::mix(0.115f, 0.060f, static_cast<float>(i) / static_cast<float>(gaff.size() - 1)));
    b.tube(gaff, thick, 9, [&](int i, int k) { return (i > 12 ? kChalk : kTeak * 1.3f) * (k % 2 ? 0.92f : 1.05f); }, MeshMaterial::Sail);
    for (int i = 0; i < 9; ++i) {
        const float y = glm::mix(0.6f, kThroat - 0.4f, static_cast<float>(i) / 8.0f);
        std::vector<vec3> hoop;
        for (int k = 0; k <= 14; ++k) { const float a = 2.0f * kPi * static_cast<float>(k) / 14.0f; hoop.emplace_back(0.33f * std::cos(a), y, 0.33f * std::sin(a)); }
        b.tube(hoop, std::vector<float>(hoop.size(), 0.024f), 5, [&](int, int) { return kRope * 0.7f; }, MeshMaterial::Sail, false);
    }
}

void meshBargeBoom(MeshBuilder& builder) {
    Painter b(builder, paint());
    rod(b, {0.30f, 0, 0}, {10.75f, 0, 0}, 0.135f, 0.105f, kTeak * 1.3f, 12);
    rod(b, {10.75f, 0, 0}, {11.15f, 0, 0}, 0.108f, 0.10f, kChalk, 12);
    ball(b, {11.18f, 0, 0}, vec3(0.115f), kMustard, 2);
    ring(b, {0, 0, 0}, {0, 1, 0}, 0.36f, 0.055f, kBlack * 2.2f, 20); // jaws
    for (const float x : {0.8f, 5.0f, 9.6f}) rod(b, {x, 0, 0}, {x + 0.10f, 0, 0}, 0.15f, 0.15f, kBlack * 2.2f, 12);
    b.box({9.65f, -0.18f, 0}, {0.05f, 0.09f, 0.05f}, kTeak * 0.7f, kStd); // block of the sheet
    b.grainWood(0);
}

void meshBargeFurled(MeshBuilder& builder) { // y is squeezed as the sail goes up
    Painter b(builder, paint());
    std::vector<vec3> line;
    std::vector<float> thick;
    for (int i = 0; i <= 34; ++i) {
        const float t = static_cast<float>(i) / 34.0f, x = glm::mix(0.45f, 10.5f, t);
        line.emplace_back(x, 0.36f - 0.06f * t, 0.0f);
        thick.push_back((0.27f - 0.11f * t) * (i % 4 == 0 ? 0.82f : 1.0f + 0.06f * std::sin(static_cast<float>(i) * 2.1f)) * (i == 0 || i == 34 ? 0.5f : 1.0f));
    }
    b.tube(line, thick, 12, [&](int, int k) { return kTan * (k % 3 == 0 ? 0.72f : k % 3 == 1 ? 1.0f : 0.88f); }, MeshMaterial::Sail);
    for (int i = 4; i < 34; i += 4) {
        std::vector<vec3> tie;
        for (int k = 0; k <= 12; ++k) { const float a = 2.0f * kPi * static_cast<float>(k) / 12.0f, r = thick[static_cast<size_t>(i)] * 1.07f; tie.push_back(line[static_cast<size_t>(i)] + vec3(0, r * std::sin(a), r * std::cos(a))); }
        b.tube(tie, std::vector<float>(tie.size(), 0.020f), 5, [](int, int) { return kRope * 1.1f; }, MeshMaterial::Sail, false);
    }
    b.tube({{0.25f, 0.72f, 0.0f}, {2.0f, 0.78f, 0.0f}, {4.2f, 0.74f, 0.0f}, {6.1f, 0.58f, 0.0f}}, {0.11f, 0.10f, 0.085f, 0.06f}, 9, [](int i, int k) { return (i == 3 ? kChalk : kTeak * 1.3f) * (k % 2 ? 0.92f : 1.05f); }, MeshMaterial::Sail);
}

void meshBargePennant(MeshBuilder& b) { // long and in three colours, streams along +Z
    constexpr int kSteps = 18;
    const std::array<vec3, 3> colors{vec3(0.50f, 0.045f, 0.035f), vec3(0.76f, 0.72f, 0.64f), vec3(0.045f, 0.10f, 0.34f)};
    for (size_t band = 0; band < 3; ++band) {
        std::vector<uint32_t> id;
        for (int i = 0; i <= kSteps; ++i) {
            const float t = static_cast<float>(i) / kSteps, z = 0.05f + 3.2f * t, half = 0.30f * (1.0f - 0.80f * t);
            for (const float edge : {0.0f, 1.0f}) id.push_back(b.vertex({0, half * (1.0f - 2.0f * (static_cast<float>(band) + edge) / 3.0f) - 0.10f * t * t, z}, {1, 0, 0}, colors[band], MeshMaterial::FishBody, 1.3f * t));
        }
        for (size_t i = 0; i < kSteps; ++i) b.quad(id[2 * i], id[2 * i + 1], id[2 * i + 3], id[2 * i + 2]);
    }
}

} // namespace ocean
