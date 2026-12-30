#include "engine/boats/Tender.hpp"
#include "engine/boats/types/GreatBritainLayout.hpp"
#include "engine/world/meshes/Meshes.hpp"
#include "engine/world/meshes/PlanParts.hpp"

#include <span>
#include <string_view>

namespace ocean {

using namespace plan_parts;
using namespace great_britain_layout;

namespace {

constexpr MeshMaterial kIronwork = MeshMaterial::Metal;
constexpr int kRings = 160;
const vec3 kBlack{0.020f, 0.022f, 0.026f}, kOxide{0.170f, 0.040f, 0.026f}, kBand{0.74f, 0.71f, 0.63f}, kIvory{0.70f, 0.64f, 0.50f}, kGilt{0.68f, 0.43f, 0.10f}, kMahogany{0.270f, 0.110f, 0.055f}, kTeak{0.360f, 0.210f, 0.110f},
    kPine{0.440f, 0.300f, 0.170f}, kCrimson{0.300f, 0.026f, 0.028f}, kBlue{0.060f, 0.130f, 0.270f}, kSage{0.330f, 0.400f, 0.310f}, kRose{0.560f, 0.330f, 0.290f}, kMachine{0.040f, 0.120f, 0.085f}, kCopper{0.500f, 0.200f, 0.075f}, kCoal{0.018f, 0.018f, 0.020f},
    kSail{0.700f, 0.640f, 0.510f}, kGlass{0.95f, 0.76f, 0.46f};

const Paint& paint() {
    static const Paint p = [] {
        Paint q = paintOf(ShipStyle::Wooden);
        q.honey = kTeak;
        q.coral = kCrimson;
        q.gold = kGilt;
        return q;
    }();
    return p;
}

// Ports along the white band, evenly; behind those that would open onto a bulkhead there is no glass.
constexpr float kPortStep = 2.4f, kPortFirst = -44.0f, kPortY = 3.0f, kLowY = 0.72f;
constexpr int kPorts = 36;
constexpr float portZ(int i) { return kPortFirst + kPortStep * static_cast<float>(i); }
bool blocked(float z, float deck) {
    return std::ranges::any_of(plan().walls, [&](const Wall& w) { return w.across && w.bottom == deck && w.to > 5.0f && std::abs(w.at - z) < 0.36f; });
}
std::vector<Porthole> windows(float deck, float y, float radius, float from, float to) {
    std::vector<Porthole> out;
    for (int i = 0; i < kPorts; ++i)
        if (const float z = portZ(i); z > from && z < to && !blocked(z, deck)) out.push_back({z, y, radius});
    return out;
}
const std::vector<Porthole>& upper() { static const auto w = windows(kProm, kPortY, 0.27f, -99.0f, 99.0f); return w; }
const std::vector<Porthole>& lower() { static const auto w = windows(kSaloon, kLowY, 0.19f, kSaloonAft + 1.0f, 36.0f); return w; }

vec3 lining(float y, float z) {
    if (y > kMain) return kIvory;
    if (y > kProm) {
        const float up = y - kProm;
        if (z < kCaptain) return up < 0.9f ? kMahogany * 1.2f : kSage;
        if (z < kMidAft) return up < 0.9f ? kIvory * 1.05f : z < -33.2f || (z > -28.4f && z < -23.6f) || z > -18.8f ? kRose * 1.2f : kSage * 1.35f;
        if (z < kMidFore) return up < 0.9f ? kMahogany * 1.2f : kIvory;
        if (z < kSecond) return kBand;
        return up < 0.9f ? kPine : kIvory * 0.95f;
    }
    if (y > kSaloon) {
        const float up = y - kSaloon;
        if (z > kPantry && z < kMidAft) return up < 0.9f ? kIvory * 1.1f : kBlue * 2.3f;
        if (z > kMidAft && z < kMidFore) return up < 0.9f ? kBlue * 2.0f : kBand;
        return up < 0.9f ? kPine * 0.9f : kIvory * 0.85f;
    }
    return vec3(0.200f, 0.135f, 0.085f);
}

vec3 wallColor(const Wall& w, vec3 p, float face) {
    const float up = p.y - w.bottom;
    const bool low = up < 0.9f;
    if (w.bottom == kHold) return kPine * 0.62f;
    const float z = w.across ? w.at + 0.2f * face : p.z, x = w.across ? p.x : w.at + 0.2f * face;
    if (w.bottom == kProm) {
        if (z < kCaptain) return low ? kMahogany * 1.2f : kSage;
        if (z < kMidAft && std::abs(x) < kCabins) return low ? kIvory * 1.12f : vec3(0.250f, 0.050f, 0.045f); // the promenade saloon
        if (z < kMidFore && std::abs(x) < kSides) return low ? kMahogany * 1.3f : kIvory;       // round the engine
        return lining(p.y, z);
    }
    if (z > kMidAft && z < kMidFore && std::abs(x) < kSides) return low ? kMachine * 1.8f : kIvory * 0.95f;
    return lining(p.y, z);
}

// Letters in strokes, on whatever surface `at` describes: u to the right, v up, as a reader sees them.
void lettering(Painter& b, std::string_view text, float size, const std::function<vec3(float u, float v)>& at, vec3 color) {
    using Line = std::vector<glm::vec2>;
    const auto strokes = [](char c) -> std::vector<Line> {
        switch (c) {
        case 'G': return {{{1, .82f}, {.72f, 1}, {.28f, 1}, {0, .72f}, {0, .28f}, {.28f, 0}, {.72f, 0}, {1, .22f}, {1, .48f}, {.58f, .48f}}};
        case 'R': return {{{0, 0}, {0, 1}, {.7f, 1}, {1, .86f}, {1, .64f}, {.7f, .5f}, {0, .5f}}, {{.5f, .5f}, {1, 0}}};
        case 'E': return {{{1, 1}, {0, 1}, {0, 0}, {1, 0}}, {{0, .5f}, {.75f, .5f}}};
        case 'A': return {{{0, 0}, {.5f, 1}, {1, 0}}, {{.2f, .36f}, {.8f, .36f}}};
        case 'T': return {{{0, 1}, {1, 1}}, {{.5f, 1}, {.5f, 0}}};
        case 'B': return {{{0, 0}, {0, 1}, {.7f, 1}, {.95f, .86f}, {.95f, .64f}, {.7f, .52f}, {0, .52f}}, {{.7f, .52f}, {1, .38f}, {1, .14f}, {.7f, 0}, {0, 0}}};
        case 'I': return {{{.5f, 0}, {.5f, 1}}};
        case 'N': return {{{0, 0}, {0, 1}, {1, 0}, {1, 1}}};
        case 'S': return {{{1, .82f}, {.7f, 1}, {.28f, 1}, {0, .8f}, {.1f, .58f}, {.9f, .42f}, {1, .2f}, {.7f, 0}, {.28f, 0}, {0, .18f}}};
        case 'O': return {{{.3f, 0}, {0, .3f}, {0, .7f}, {.3f, 1}, {.7f, 1}, {1, .7f}, {1, .3f}, {.7f, 0}, {.3f, 0}}};
        case 'L': return {{{0, 1}, {0, 0}, {1, 0}}};
        default: return {};
        }
    };
    const float wide = 0.62f * size, step = 0.95f * size;
    float u = -0.5f * (static_cast<float>(text.size()) * step - (step - wide));
    for (const char c : text) {
        for (const Line& line : strokes(c))
            for (size_t i = 0; i + 1 < line.size(); ++i) rod(b, at(u + line[i].x * wide, (line[i].y - 0.5f) * size), at(u + line[i + 1].x * wide, (line[i + 1].y - 0.5f) * size), 0.065f * size, 0.065f * size, color, 5);
        u += step;
    }
}

// A gilded volute lying on a surface: a stalk that curls up.
void volute(Painter& b, const std::function<vec3(float u, float v)>& at, glm::vec2 c, float size, float way, float turn, float thick) {
    std::vector<vec3> line;
    std::vector<float> radius;
    constexpr int kSteps = 26;
    for (int i = 0; i <= kSteps; ++i) {
        const float t = static_cast<float>(i) / kSteps, a = turn + 4.0f * kPi * t * 0.8f, r = size * std::pow(1.0f - t, 1.25f) + 0.04f * size;
        line.push_back(at(c.x + way * r * std::cos(a), c.y + r * std::sin(a)));
        radius.push_back(thick * (0.55f + 0.45f * std::sin(kPi * std::min(t + 0.12f, 1.0f))));
    }
    b.tube(line, radius, 6, [](int, int k) { return kGilt * (k % 2 ? 0.92f : 1.08f); }, kStd);
    ball(b, line.back(), vec3(thick * 1.9f), kGilt, 1);
}

void stern(Painter& b, const HullShape& hull) {
    const HullSection s = hull.at(hull.zMin());
    constexpr float kLow = 2.42f, kHigh = 3.58f, kWide = 2.35f; // the captain's windows
    const float z = s.z;
    const std::array<float, 8> rows{s.keel, 1.15f, 1.65f, kLow, kHigh, kMain, 4.95f, s.rim};
    for (size_t i = 0; i + 1 < rows.size(); ++i) {
        const float y0 = rows[i], y1 = rows[i + 1], open = i == 3 ? kWide : 0.0f;
        endPanel(b, hull, z, -1.0f, y0, y1, open, 0.0f, i == 3 ? kBand : kBlack, kIronwork);
        if (i > 1) endPanel(b, hull, z + 0.13f, 1.0f, i == 2 ? kProm - 0.05f : y0, y1, open, 0.12f, lining(0.5f * (y0 + y1), z) * 0.85f);
    }
    cornerPosts(b, hull, z + 0.15f, kProm, kMain - kSlab, kMahogany * 1.3f);
    const auto on = [&](float u, float v) { return vec3(-u, v, z - 0.045f); };
    for (const float y : {kLow, kHigh}) b.box({0, y, z + 0.02f}, {kWide + 0.12f, 0.06f, 0.16f}, kGilt, kStd);
    constexpr int kPanes = 6;
    for (int i = 0; i <= kPanes; ++i) b.box({kWide * (2.0f * static_cast<float>(i) / kPanes - 1.0f), 0.5f * (kLow + kHigh), z + 0.03f}, {0.055f, 0.5f * (kHigh - kLow), 0.10f}, kGilt, kStd);
    for (int i = 0; i < kPanes; ++i) {
        const float x = kWide * ((2.0f * static_cast<float>(i) + 1.0f) / kPanes - 1.0f);
        b.box({x, 0.5f * (kLow + kHigh), z + 0.05f}, {0.016f, 0.5f * (kHigh - kLow), 0.02f}, kIvory, kStd);
        for (const float y : {kLow + 0.40f, kLow + 0.78f}) b.box({x, y, z + 0.05f}, {kWide / kPanes, 0.016f, 0.02f}, kIvory, kStd);
        std::vector<vec3> arch; // a gilded arch over each
        for (int k = 0; k <= 10; ++k) { const float a = kPi * static_cast<float>(k) / 10.0f; arch.push_back({x + 0.36f * std::cos(a), kHigh + 0.06f + 0.24f * std::sin(a), z - 0.03f}); }
        b.tube(arch, std::vector<float>(arch.size(), 0.030f), 6, [](int, int) { return kGilt; }, kStd);
        star(b, {x, kHigh + 0.16f, z - 0.03f}, 0.075f, kGilt, {-1, 0, 0});
    }
    lettering(b, "GREAT BRITAIN", 0.34f, [&](float u, float v) { return on(u, 4.42f + v); }, kGilt * 1.15f);
    lettering(b, "BRISTOL", 0.24f, [&](float u, float v) { return on(u, 2.03f + v); }, kGilt * 1.15f);
    // The arms of the kingdom, more or less: a crowned shield between scrolls
    const vec3 c{0, 5.33f, z - 0.05f};
    disc(b, c, {0, 0, -1}, 0.0f, 0.30f, kCrimson * 1.3f, kStd, 24);
    b.box(c - vec3(0, 0, 0.015f), {0.045f, 0.28f, 0.012f}, kBand, kStd);
    b.box(c - vec3(0, 0, 0.015f), {0.28f, 0.045f, 0.012f}, kBand, kStd);
    ring(b, c, {0, 0, 1}, 0.32f, 0.040f, kGilt, 28);
    for (int i = -2; i <= 2; ++i) b.cone(c + vec3(0.09f * static_cast<float>(i), 0.38f, 0), c + vec3(0.12f * static_cast<float>(i), 0.60f - 0.02f * std::abs(static_cast<float>(i)), 0), 0.05f, 6, kGilt, kStd);
    for (const float side : {1.0f, -1.0f}) {
        volute(b, on, {side * 0.80f, 5.28f}, 0.30f, side, kPi, 0.040f);
        volute(b, on, {side * 1.50f, 5.26f}, 0.27f, side, 0.0f, 0.036f);
        volute(b, on, {side * 2.18f, 5.24f}, 0.24f, side, kPi, 0.032f);
        volute(b, on, {side * 1.75f, 2.03f}, 0.24f, side, kPi, 0.030f);
        b.tube({{side * 2.45f, kHigh + 0.05f, z + 0.26f}, {side * 2.42f, 3.0f, z + 0.26f}, {side * 2.55f, 2.7f, z + 0.26f}, {side * 2.50f, 2.25f, z + 0.26f}}, {0.17f, 0.14f, 0.06f, 0.13f}, 10, [](int, int k) { return kCrimson * (k % 2 ? 1.8f : 1.4f); }, kStd);
    }
    for (const float y : {1.66f, 4.02f, 4.86f}) b.box({0, y, z - 0.01f}, {hull.halfWidth(z + 0.01f, y), 0.035f, 0.05f}, kGilt, kStd);
    b.box({0, s.rim + 0.05f, z + 0.04f}, {s.halfBeam + 0.10f, 0.07f, 0.16f}, kTeak, kStd);
}

void bow(Painter& b, const HullShape& hull, float side) {
    const auto on = [&](float u, float v) { return onSkin(hull, u, v, side, -0.02f).first; };
    lettering(b, "GREAT BRITAIN", 0.40f, [&](float u, float v) { return on(40.6f - side * u, 4.86f + v); }, kGilt * 1.15f);
    // Trail boards run along the clipper bow to the figurehead
    for (const auto& [z, y, size, turn] : {std::tuple(46.0f, 4.90f, 0.34f, kPi), std::tuple(46.9f, 5.05f, 0.30f, 0.0f), std::tuple(47.7f, 5.22f, 0.26f, kPi), std::tuple(48.4f, 5.42f, 0.22f, 0.0f)}) volute(b, on, {z, y}, size, 1.0f, turn, 0.036f);
    for (const float lift : {-0.44f, 0.46f}) {
        std::vector<vec3> line;
        for (int i = 0; i <= 10; ++i) { const float z = glm::mix(45.4f, 49.4f, static_cast<float>(i) / 10.0f); line.push_back(on(z, 4.92f + 0.055f * (z - 45.4f) * (z - 45.4f) + lift * glm::mix(1.0f, 0.5f, static_cast<float>(i) / 10.0f))); }
        b.tube(line, std::vector<float>(line.size(), 0.032f), 6, [](int, int) { return kGilt; }, kStd);
    }
}

void bowsprit(Painter& b) {
    const vec3 heel{0, 5.55f, 45.2f}, cap{0, 8.6f, 56.4f}, tip{0, 10.1f, 62.4f};
    b.tube({heel, glm::mix(heel, cap, 0.5f), cap}, {0.30f, 0.27f, 0.21f}, 12, [](int, int k) { return kTeak * (k % 2 ? 0.95f : 1.05f); }, kStd);
    b.tube({glm::mix(heel, cap, 0.62f) + vec3(0, 0.28f, 0), cap + vec3(0, 0.25f, 0), tip}, {0.15f, 0.14f, 0.07f}, 10, [](int, int k) { return kTeak * (k % 2 ? 0.98f : 1.12f); }, kStd);
    ball(b, tip, vec3(0.12f), kGilt, 2);
    for (const float side : {1.0f, -1.0f}) b.box({side * 0.38f, kMain + 0.85f, 45.35f}, {0.09f, 0.85f, 0.13f}, kMahogany * 1.3f, kStd); // bitts that hold its heel
    b.box({0, kMain + 0.55f, 45.35f}, {0.5f, 0.13f, 0.10f}, kMahogany * 1.3f, kStd);
    b.box({0, kMain + 0.62f, 46.8f}, {0.13f, 0.62f, 1.4f}, kTeak * 0.9f, kStd);
    b.flatTri({0.66f, kMain + 0.95f, 48.15f}, {-0.66f, kMain + 0.95f, 48.15f}, {0, kMain + 0.95f, 50.0f}, kTeak, kStd);
    b.box({0, kMain + 0.475f, 48.2f}, {0.60f, 0.475f, 0.04f}, kIvory, kStd);
    for (const float t : {0.35f, 0.62f, 0.97f}) { const vec3 p = glm::mix(heel, cap, t); rod(b, p, p + glm::normalize(cap - heel) * 0.16f, 0.29f, 0.28f, kBlack * 1.6f, 12); }
    // Martingale, its stays, and netting for those who hand the jibs
    const vec3 dolphin = cap - vec3(0, 2.0f, -0.1f);
    rod(b, cap, dolphin, 0.07f, 0.045f, kBlack * 1.8f, 8);
    rod(b, dolphin, tip, 0.020f, 0.020f, kBlack * 2.0f, 5);
    rod(b, dolphin, {0, 4.1f, 49.8f}, 0.020f, 0.020f, kBlack * 2.0f, 5);
    rod(b, cap, {0, 3.7f, 49.8f}, 0.026f, 0.026f, kBlack * 2.0f, 5);
    for (const float side : {1.0f, -1.0f}) {
        const vec3 rail{side * 1.75f, 6.6f, 47.2f};
        rod(b, cap, rail, 0.020f, 0.020f, kRope * 0.5f, 5);
        for (int i = 1; i < 9; ++i) { const float t = static_cast<float>(i) / 9.0f; rod(b, glm::mix(glm::mix(heel, cap, 0.25f), cap, t), glm::mix(rail, cap, t), 0.010f, 0.010f, kRope * 0.8f, 4); }
    }
    // Jibs, stowed along the boom
    for (const auto& [from, to] : {std::pair(0.10f, 0.46f), std::pair(0.54f, 0.94f)}) {
        const vec3 foot = cap + vec3(0, 0.52f, 0), p = glm::mix(foot, tip + vec3(0, 0.18f, 0), from), q = glm::mix(foot, tip + vec3(0, 0.18f, 0), to);
        b.tube({p, glm::mix(p, q, 0.3f), glm::mix(p, q, 0.7f), q}, {0.06f, 0.17f, 0.14f, 0.04f}, 9, [](int, int k) { return kSail * (k % 2 ? 0.86f : 1.0f); }, kStd);
    }
    // Figurehead: a crowned lady in white and gold
    const vec3 at{0, 5.15f, 50.35f};
    b.tube({at + vec3(0, -1.0f, -0.40f), at + vec3(0, -0.4f, -0.10f), at + vec3(0, 0.2f, 0.12f), at + vec3(0, 0.55f, 0.20f), at + vec3(0, 0.70f, 0.24f)}, {0.13f, 0.27f, 0.17f, 0.20f, 0.07f}, 12, [](int i, int k) { return (i < 2 ? kBand : i == 2 ? kGilt : kBand * 1.05f) * (k % 2 ? 0.93f : 1.04f); }, kStd);
    ball(b, at + vec3(0, 0.86f, 0.28f), {0.125f, 0.15f, 0.135f}, vec3(0.62f, 0.38f, 0.26f), 2);
    ball(b, at + vec3(0, 0.90f, 0.22f), {0.145f, 0.15f, 0.140f}, kWalnut, 2);
    lathe(b, at + vec3(0, 0.99f, 0.25f), {{0.12f, 0.0f}, {0.13f, 0.05f}, {0.16f, 0.13f}}, kGilt, 10);
    for (const float side : {1.0f, -1.0f}) b.tube({at + vec3(side * 0.18f, 0.52f, 0.20f), at + vec3(side * 0.30f, 0.22f, 0.28f), at + vec3(side * 0.12f, 0.10f, 0.42f)}, {0.065f, 0.055f, 0.04f}, 8, [](int, int) { return vec3(0.62f, 0.38f, 0.26f); }, kStd);
}

struct MastLook {
    float z, foot, top, radius, tops; // tops: y of the platform, 0 = none
    std::array<float, 3> shrouds;
};
constexpr std::array<MastLook, 4> kMasts{{{kMainMast, kHold, 42.4f, 0.32f, 0.0f, {}}, {kForeMast, kHold, 39.2f, 0.29f, 19.6f, {-1.6f, -0.8f, 0.0f}}, {kMizzen, kHold, 38.6f, 0.27f, 19.6f, {-1.6f, -0.8f, 0.0f}}, {kJigger, kSaloon, 29.2f, 0.22f, 21.0f, {-1.4f, -0.6f, 0.2f}}}};

void rigging(Painter& b, const BoatType& type) {
    const HullShape& hull = type.hull;
    const vec3 tarred = kRope * 0.42f;
    for (const MastLook& m : kMasts) {
        mast(b, {0, m.foot, m.z}, {0, m.top, m.z}, m.radius, kTeak * 1.18f, kBlack * 2.0f);
        rod(b, {0, kMain, m.z}, {0, kMain + 0.5f, m.z}, m.radius * 1.35f, m.radius * 1.15f, kIvory, 14);
        ball(b, {0, m.top + 0.05f, m.z}, vec3(0.17f), kGilt, 2);
        for (int i = 0; i < 8; ++i) { const float a = (static_cast<float>(i) + 0.5f) * 0.25f * kPi; rod(b, vec3(0, kMain + 0.95f, m.z) + aroundY(a, m.radius + 0.10f, -0.14f), vec3(0, kMain + 0.95f, m.z) + aroundY(a, m.radius + 0.10f, 0.16f), 0.022f, 0.016f, kTeak * 0.8f, 5); } // belaying pins
        ring(b, {0, kMain + 0.95f, m.z}, {0, 1, 0}, m.radius + 0.09f, 0.045f, kTeak * 0.9f, 20);
        const float head = m.tops > 0.0f ? m.tops : 24.0f;
        if (m.tops > 0.0f) {
            b.box({0, m.tops, m.z + 0.12f}, {0.95f, 0.05f, 0.62f}, kTeak, kStd);
            b.box({0, m.tops - 0.13f, m.z}, {0.75f, 0.08f, 0.10f}, kBlack * 1.8f, kStd);
            for (const float side : {1.0f, -1.0f}) {
                std::array<vec3, 3> feet{};
                for (size_t i = 0; i < 3; ++i) {
                    const float z = m.z + m.shrouds[i];
                    feet[i] = {side * (hull.at(z).halfBeam - 0.02f), hull.at(z).rim + 0.05f, z};
                    const vec3 up{side * 0.55f, m.tops, m.z + 0.20f * m.shrouds[i]};
                    rod(b, feet[i], up, 0.026f, 0.020f, tarred, 5);
                    b.box(feet[i] + 0.02f * (up - feet[i]), {0.06f, 0.10f, 0.06f}, kBlack * 1.6f, kStd);
                }
                const int rungs = static_cast<int>((m.tops - feet[0].y) / 0.45f);
                for (int r = 1; r < rungs; ++r) {
                    const float t = static_cast<float>(r) / static_cast<float>(rungs);
                    const auto at = [&](size_t i) { return glm::mix(feet[i], vec3(side * 0.55f, m.tops, m.z + 0.20f * m.shrouds[i]), t); };
                    for (size_t i = 0; i < 2; ++i) rod(b, at(i), at(i + 1), 0.013f, 0.013f, kRope * 0.7f, 4);
                }
                for (const float dz : {-0.4f, 0.4f}) rod(b, {side * 0.9f, m.tops, m.z + dz}, {0, glm::mix(m.tops, m.top, 0.72f), m.z}, 0.016f, 0.013f, tarred, 4); // topmast shrouds
            }
        }
        for (const float side : {1.0f, -1.0f}) { // backstays
            const float z = m.z - (m.z == kJigger ? 3.0f : 3.4f);
            rod(b, {side * (hull.at(z).halfBeam - 0.03f), hull.at(z).rim + 0.05f, z}, {0, m.top - 2.2f, m.z}, 0.018f, 0.014f, tarred, 4);
        }
        // Stays lead forward to the next mast, over the funnel, or to the bowsprit
        if (m.z == kForeMast) {
            for (const auto& [y, to] : {std::pair(head, vec3(0, 6.4f, 48.4f)), std::pair(27.0f, vec3(0, 8.6f, 56.2f)), std::pair(37.0f, vec3(0, 10.0f, 62.2f))}) rod(b, {0, y, m.z + 0.2f}, to, 0.022f, 0.022f, tarred, 5);
        } else {
            const float next = m.z == kMainMast ? kForeMast : m.z == kMizzen ? kMainMast : kMizzen;
            rod(b, {0, head, m.z + 0.2f}, {0, 16.8f, next - 0.2f}, 0.020f, 0.020f, tarred, 5);
            rod(b, {0, m.top - 1.6f, m.z + 0.1f}, {0, m.z == kMainMast ? 28.0f : 26.0f, next - 0.2f}, 0.016f, 0.016f, tarred, 5);
        }
    }
    for (const CrowsNest& nest : type.nests) crowsNest(b, hull, nest, kTeak * 1.1f, kGilt * 0.8f, tarred * 1.2f);
}

void funnel(Painter& b, const HullShape& hull) {
    const auto at = [](float y) { return vec3(0, kMain + y, kFunnel); };
    const auto drum = [&](float y0, float y1, float r0, float r1, vec3 c) { b.tube({at(y0), at(y1)}, {r0, r1}, 28, [&](int, int k) { return c * (k % 2 ? 0.96f : 1.04f); }, kIronwork, false, true); };
    b.box(at(0.22f), {1.35f, 0.22f, 1.35f}, kIvory, kStd);
    drum(0.44f, 1.2f, 1.18f, 1.02f, kBlack * 1.5f);
    drum(1.2f, 7.9f, 0.98f, 0.98f, kBlack * 1.4f);
    drum(7.9f, 8.9f, 0.99f, 0.99f, kBand);
    drum(8.9f, 10.8f, 0.98f, 0.98f, kBlack * 1.4f);
    for (const float y : {1.25f, 7.9f, 8.9f}) ring(b, at(y), {0, 1, 0}, 1.0f, 0.045f, kCopper * 1.1f, 32);
    for (const float y : {3.4f, 5.6f}) ring(b, at(y), {0, 1, 0}, 0.985f, 0.028f, kBlack * 2.2f, 32);
    drum(10.8f, 11.0f, 1.09f, 1.09f, kBlack * 1.7f);
    disc(b, at(10.99f), {0, 1, 0}, 0.80f, 1.09f, kBlack * 1.7f, kStd, 28);
    disc(b, at(10.6f), {0, 1, 0}, 0.0f, 0.97f, kCoal * 0.5f, kStd, 24);
    // Steam pipe with its whistle, rungs, guys
    rod(b, at(0.4f) + vec3(0, 0, -1.16f), at(9.6f) + vec3(0, 0, -1.16f), 0.085f, 0.085f, kCopper, 10);
    lathe(b, at(9.6f) + vec3(0, 0, -1.16f), {{0.05f, 0.0f}, {0.11f, 0.05f}, {0.11f, 0.24f}, {0.03f, 0.30f}}, kGilt, 10);
    for (float y = 0.9f; y < 10.6f; y += 0.42f) b.box(at(y) + vec3(0, 0, 1.06f), {0.20f, 0.018f, 0.045f}, kBlack * 2.4f, kIronwork);
    for (const float side : {1.0f, -1.0f})
        for (const float dz : {-4.0f, 5.0f}) rod(b, at(8.95f) + vec3(side * 0.8f, 0, 0.12f * dz), {side * (hull.at(kFunnel + dz).halfBeam - 0.05f), hull.at(kFunnel + dz).rim, kFunnel + dz}, 0.014f, 0.014f, kBlack * 2.4f, 4);
    for (const float side : {1.0f, -1.0f}) { // cowls that bring air down to the stokers, on the coaming
        const vec3 foot = at(0.44f) + vec3(side * 1.12f, 0, 1.12f);
        b.tube({foot, foot + vec3(0, 1.5f, 0), foot + vec3(0, 1.85f, 0.10f), foot + vec3(0, 2.0f, 0.38f)}, {0.14f, 0.14f, 0.20f, 0.30f}, 14, [](int i, int) { return i == 3 ? kCrimson * 1.8f : kIvory; }, kStd, false);
        disc(b, foot + vec3(0, 1.99f, 0.33f), glm::normalize(vec3(0, 0.45f, 1.0f)), 0.0f, 0.27f, kCrimson * 1.4f, kStd, 16);
    }
}

void skylight(Painter& b, const DeckBox& d) { // glazed on both slopes, lit from the rooms below
    const vec3 c{0, kMain, d.z};
    const float sill = 0.45f * d.high;
    b.box(c + vec3(0, 0.5f * sill, 0), {d.half, 0.5f * sill, d.along}, kTeak, kStd);
    b.box(c + vec3(0, sill, 0), {d.half + 0.05f, 0.035f, d.along + 0.05f}, kMahogany * 1.3f, kStd);
    const int panes = std::max(static_cast<int>(std::round(d.along * 2.0f / 0.55f)), 3);
    const vec3 ridge{0, d.high, 0}, l{0, 0, d.along};
    for (const float s : {1.0f, -1.0f}) {
        const vec3 eave{s * d.half, sill + 0.03f, 0};
        if (s > 0) b.flatQuad(c + eave - l, c + ridge - l, c + ridge + l, c + eave + l, kGlass, MeshMaterial::Lamp);
        else b.flatQuad(c + eave - l, c + eave + l, c + ridge + l, c + ridge - l, kGlass, MeshMaterial::Lamp);
        for (int i = 0; i <= panes; ++i) { const vec3 z{0, 0.012f, -d.along + 2.0f * d.along * static_cast<float>(i) / static_cast<float>(panes)}; rod(b, c + eave + z, c + ridge + z, 0.022f, 0.022f, kBand, 5); }
        const vec3 half = 0.5f * (eave + ridge) + vec3(0, 0.016f, 0);
        rod(b, c + half - l, c + half + l, 0.014f, 0.014f, kGilt, 5);
        const float z = s * d.along;
        b.flatTri(c + vec3(s * d.half, sill, z), c + vec3(0, d.high, z), c + vec3(-s * d.half, sill, z), kTeak * 0.95f, kStd);
    }
    rod(b, c + ridge - l * 1.03f, c + ridge + l * 1.03f, 0.045f, 0.045f, kMahogany * 1.4f, 8);
    for (const float s : {1.0f, -1.0f}) ball(b, c + ridge + l * (1.04f * s), vec3(0.065f), kGilt, 1);
}

void onDeck(Painter& b, const BoatType& type) {
    for (const DeckBox& d : kSkylights) skylight(b, d);
    { // cargo hatch
        const vec3 c{0, kMain, kHatch.z};
        b.box(c + vec3(0, 0.16f, 0), {kHatch.half, 0.16f, kHatch.along}, kBlack * 1.8f, kIronwork);
        for (int i = 0; i < 8; ++i) { const float w = kHatch.half / 8.0f; b.box(c + vec3(-kHatch.half + w * (2.0f * static_cast<float>(i) + 1.0f), kHatch.high - 0.05f, 0), {w - 0.012f, 0.05f, kHatch.along + 0.03f}, kTeak * (i % 3 == 0 ? 1.0f : i % 3 == 1 ? 1.2f : 1.1f), kStd); }
        for (const float z : {-0.9f, 0.9f}) b.box(c + vec3(0, kHatch.high + 0.01f, z), {kHatch.half, 0.018f, 0.05f}, kBlack * 2.0f, kIronwork);
        for (int i = 0; i < 3; ++i) ring(b, c + vec3(0.7f, kHatch.high + 0.05f + 0.05f * static_cast<float>(i), 0), {0, 1, 0}, 0.30f - 0.03f * static_cast<float>(i), 0.030f, kRope * (i % 2 ? 0.8f : 0.95f), 20);
    }
    { // the cow house: fresh milk for the first class
        const DeckBox& d = kCowHouse;
        const vec3 c{0, kMain, d.z};
        for (int i = 0; i < 17; ++i) { const float w = d.half / 17.0f, x = -d.half + w * (2.0f * static_cast<float>(i) + 1.0f); b.box(c + vec3(x, 0.86f, 0), {w - 0.006f, 0.86f, d.along}, kIvory * (i % 2 ? 0.94f : 1.02f), kStd); }
        b.box(c + vec3(0, 0.08f, 0), {d.half + 0.03f, 0.08f, d.along + 0.03f}, kMahogany, kStd);
        for (const float s : {1.0f, -1.0f}) {
            const vec3 eave{s * (d.half + 0.18f), 1.68f, 0}, ridge{0, d.high, 0}, l{0, 0, d.along + 0.16f}, up{0, 0.05f, 0};
            if (s > 0) b.flatQuad(c + eave - l + up, c + ridge - l + up, c + ridge + l + up, c + eave + l + up, kMachine * 1.6f, kStd), b.flatQuad(c + eave - l, c + eave + l, c + ridge + l, c + ridge - l, kIvory * 0.7f, kStd);
            else b.flatQuad(c + eave - l + up, c + eave + l + up, c + ridge + l + up, c + ridge - l + up, kMachine * 1.6f, kStd), b.flatQuad(c + eave - l, c + ridge - l, c + ridge + l, c + eave + l, kIvory * 0.7f, kStd);
            b.box(c + eave + vec3(0, 0.025f, 0), {0.03f, 0.05f, d.along + 0.17f}, kGilt, kStd);
            for (const float f : {1.0f, -1.0f}) {
                const float z = f * d.along;
                if (s == f) b.flatTri(c + vec3(d.half, 1.70f, z), c + vec3(f > 0 ? 0.0f : -d.half, f > 0 ? d.high : 1.70f, z), c + vec3(f > 0 ? -d.half : 0.0f, f > 0 ? 1.70f : d.high, z), kIvory, kStd);
            }
            // Half doors on both sides, the upper leaf open; hay behind
            const float x = s * (d.half + 0.015f);
            b.box(c + vec3(x, 0.52f, 0), {0.025f, 0.42f, 0.45f}, kMachine * 1.8f, kStd);
            b.box(c + vec3(x, 1.27f, 0), {0.012f, 0.30f, 0.45f}, kDark * 0.5f, kStd);
            for (const float z : {-0.48f, 0.48f}) b.box(c + vec3(x, 0.84f, z), {0.03f, 0.76f, 0.04f}, kBand, kStd);
            b.box(c + vec3(x, 1.61f, 0), {0.03f, 0.04f, 0.52f}, kBand, kStd);
            for (int i = 0; i < 9; ++i) rod(b, c + vec3(x, 0.95f, -0.36f + 0.09f * static_cast<float>(i)), c + vec3(x + s * 0.05f, 1.08f + 0.05f * static_cast<float>(i % 3), -0.40f + 0.10f * static_cast<float>(i)), 0.012f, 0.006f, vec3(0.62f, 0.45f, 0.14f), 4);
        }
    }
    for (const float z : kBoats) // davits, chocks
        for (const float side : {1.0f, -1.0f})
            for (const float dz : {-1.9f, 1.9f}) {
                b.box({side * kBoatX, kMain + 0.09f, z + 0.55f * dz}, {0.50f, 0.09f, 0.07f}, kTeak * 0.8f, kStd);
                if (working(z)) continue; // those turn: meshDavit
                const float rail = type.hull.halfWidth(z + dz, kMain) - 0.30f; // the foot must not stick out of her side
                const vec3 foot{side * rail, kMain, z + dz};
                b.tube({foot, foot + vec3(0, 1.7f, 0), foot + vec3(-side * 0.10f, 2.25f, 0), foot + vec3(-side * 0.50f, 2.62f, 0), {side * kBoatX, kMain + 2.66f, z + dz}}, {0.065f, 0.060f, 0.055f, 0.048f, 0.04f}, 9, [](int, int) { return kIvory; }, kStd);
                const vec3 head{side * kBoatX, kMain + 2.64f, z + dz};
                b.box(head - vec3(0, 0.14f, 0), {0.045f, 0.09f, 0.06f}, kTeak * 0.8f, kStd);
                for (const float d : {-0.03f, 0.03f}) rod(b, head + vec3(d, -0.2f, 0), {side * kBoatX + d, kMain + 1.05f, z + 0.9f * dz}, 0.011f, 0.011f, kRope, 4);
            }
    // Wheel stand on its grating
    b.box({0, kMain + 0.60f, kWheelZ + 0.03f}, {0.15f, 0.60f, 0.12f}, kMahogany * 1.3f, kStd);
    b.box({0, kMain + 0.04f, kWheelZ - 0.35f}, {0.85f, 0.025f, 0.75f}, kTeak * 0.8f, kStd);
    rod(b, {0, kMain + 1.05f, kWheelZ - 0.05f}, {0, kMain + 1.05f, kWheelZ + 0.24f}, 0.09f, 0.09f, kGilt, 12);
    b.box({0, kMain + 0.05f, kCapstanZ}, {0.62f, 0.05f, 0.62f}, kTeak * 0.75f, kStd);
    for (const float side : {1.0f, -1.0f}) { // bitts, cathead
        for (const float z : {-44.9f, -14.4f, 14.6f, 37.2f}) {
            const float x = side * (type.hull.halfWidth(z, kMain) - 0.55f);
            for (const float dz : {-0.24f, 0.24f}) lathe(b, {x, kMain, z + dz}, {{0.12f, 0.0f}, {0.10f, 0.05f}, {0.10f, 0.42f}, {0.14f, 0.46f}, {0.12f, 0.53f}, {0.0f, 0.55f}}, kBlack * 2.0f, 12);
            b.box({x, kMain + 0.03f, z}, {0.18f, 0.03f, 0.45f}, kBlack * 1.7f, kIronwork);
        }
        const vec3 hawse{side * std::abs(type.hawse.x), type.hawse.y, type.hawse.z};
        b.box(hawse + vec3(-side * 0.45f, 2.95f, 0), {0.75f, 0.12f, 0.12f}, kTeak, kStd);
        star(b, hawse + vec3(side * 0.31f, 2.95f, 0), 0.10f, kGilt, {0, 0, -side});
    }
    for (const vec3& l : type.lanterns) {
        const bool aft = l.z < -47.0f;
        shipLantern(b, l, aft ? (l.x == 0.0f ? 2.4f : 1.9f) : 1.4f, kGilt);
        if (aft) rod(b, {l.x, type.hull.at(-47.9f).rim, -47.95f}, l - vec3(0, 0.38f, 0), 0.06f, 0.045f, kGilt, 8);
        else rod(b, l + vec3(0, 0.44f, 0), l + vec3(0, 0.44f, -0.36f), 0.022f, 0.022f, kGilt, 6);
    }
}

// One of four inclined cylinders to a crankshaft up in the well, whose great wheel drives the shaft below by chains.
void engine(Painter& b) {
    const float foot = kHold;
    b.box({0, foot + 0.18f, 0.5f * (kEngineAft + kEngineFore)}, {kEngineHalf, 0.18f, 0.5f * (kEngineFore - kEngineAft)}, kMachine, kIronwork);
    const vec3 crank{0, kCrankY, 0};
    for (const float z : {kEngineAft + 0.55f, kEngineFore - 0.55f}) {
        for (const float side : {1.0f, -1.0f}) {
            const vec3 low{side * 0.92f, foot + 0.35f, z}, way = glm::normalize(crank + vec3(0, 0, z) - low);
            const auto at = [&](float d) { return low + way * d; };
            b.tube({at(0.0f), at(1.75f)}, {0.44f, 0.44f}, 22, [](int, int k) { return kMachine * (k % 2 ? 1.5f : 1.65f); }, kIronwork, true, true);
            for (const float d : {0.02f, 1.70f}) b.tube({at(d), at(d + 0.10f)}, {0.51f, 0.51f}, 22, [](int, int) { return kGilt; }, kIronwork, true, true);
            for (const float d : {0.55f, 1.12f}) b.tube({at(d), at(d + 0.05f)}, {0.455f, 0.455f}, 22, [](int, int) { return kCopper; }, kIronwork, false, true);
            rod(b, at(1.8f), at(2.9f), 0.075f, 0.075f, kSteel * 2.0f, 12);
            b.box(at(2.9f), {0.15f, 0.10f, 0.15f}, kSteel * 1.4f, kIronwork, glm::cross(way, vec3(0, 0, 1)), way);
            rod(b, at(2.95f), crank + vec3(side * 0.12f, 0.0f, z), 0.060f, 0.070f, kSteel * 1.8f, 10);
            // A frame that carries the bearing
            rod(b, {side * 1.10f, foot + 0.36f, z - 0.62f * (z < kWheelMid ? 1.0f : -1.0f)}, {side * 0.22f, kCrankY, z - 0.62f * (z < kWheelMid ? 1.0f : -1.0f)}, 0.085f, 0.075f, kMachine * 1.8f, 10);
        }
        const float frame = z - 0.62f * (z < kWheelMid ? 1.0f : -1.0f);
        b.box({0, kCrankY, frame}, {0.34f, 0.17f, 0.12f}, kGilt * 0.8f, kIronwork);
        b.box({0, -0.9f, frame}, {0.62f, 0.07f, 0.07f}, kMachine * 1.8f, kIronwork);
        disc(b, {0, kCrankY, z + 0.13f}, {0, 0, 1}, 0.0f, 0.34f, kSteel * 1.2f, kIronwork, 24);
        disc(b, {0, kCrankY, z - 0.13f}, {0, 0, -1}, 0.0f, 0.34f, kSteel * 1.2f, kIronwork, 24);
    }
    rod(b, {0, kCrankY, kEngineAft - 0.35f}, {0, kCrankY, kEngineFore + 0.35f}, 0.12f, 0.12f, kSteel * 1.7f, 14);
    // The great wheel, with teeth of lignum vitae
    for (const float dz : {-0.36f, 0.36f}) {
        ring(b, {0, kCrankY, kWheelMid + dz}, {0, 0, 1}, kWheelRadius - 0.13f, 0.085f, kCrimson * 1.7f, 48);
        for (int i = 0; i < 8; ++i) { const float a = 0.25f * kPi * static_cast<float>(i); const vec3 d{std::cos(a), std::sin(a), 0}; rod(b, vec3(0, kCrankY, kWheelMid + dz) + d * 0.2f, vec3(0, kCrankY, kWheelMid + dz) + d * (kWheelRadius - 0.15f), 0.085f, 0.060f, kCrimson * 1.7f, 8); }
        disc(b, {0, kCrankY, kWheelMid + dz * 1.12f}, {0, 0, dz > 0 ? 1.0f : -1.0f}, 0.0f, 0.30f, kGilt, kIronwork, 20);
    }
    for (int i = 0; i < 44; ++i) { const float a = 2.0f * kPi * static_cast<float>(i) / 44.0f; const vec3 d{std::cos(a), std::sin(a), 0}; b.box(vec3(0, kCrankY, kWheelMid) + d * (kWheelRadius - 0.09f), {0.075f, 0.055f, 0.40f}, kTeak * 0.8f, kStd, d, vec3(-d.y, d.x, 0)); }
    constexpr float kLowY = kHold + 0.72f, kLowR = 0.42f;
    ring(b, {0, kLowY, kWheelMid}, {0, 0, 1}, kLowR, 0.10f, kSteel, 24);
    for (const float dz : {-0.27f, -0.09f, 0.09f, 0.27f})
        for (const float side : {1.0f, -1.0f}) {
            const vec3 p{side * (kWheelRadius - 0.03f), kCrankY - 0.25f, kWheelMid + dz}, q{side * (kLowR + 0.09f), kLowY + 0.05f, kWheelMid + dz};
            for (int k = 0; k < 13; ++k) b.box(glm::mix(p, q, (static_cast<float>(k) + 0.5f) / 13.0f), {0.03f, 0.115f, 0.035f}, kSteel * (k % 2 ? 0.8f : 1.5f), kIronwork, {1, 0, 0}, glm::normalize(p - q));
        }
    // Gauges on a brass column where the engineer stands, steam pipe from the boilers
    for (const float side : {1.0f, -1.0f}) {
        const vec3 c{side * 0.75f, kHold + 1.75f, kEngineFore + 0.02f};
        rod(b, {c.x, kHold, c.z}, c, 0.045f, 0.040f, kGilt, 10);
        disc(b, c + vec3(0, 0.12f, 0.05f), {0, 0, 1}, 0.0f, 0.15f, kBand * 1.1f, kStd, 20);
        ring(b, c + vec3(0, 0.12f, 0.05f), {0, 0, 1}, 0.155f, 0.025f, kGilt, 20);
        rod(b, c + vec3(0, 0.12f, 0.06f), c + vec3(side * 0.07f, 0.20f, 0.06f), 0.007f, 0.004f, kCrimson, 4);
    }
    b.tube({{0, kSaloon - 0.35f, kBoilerAft + 0.2f}, {0, kSaloon - 0.35f, kEngineFore + 0.9f}, {0, -1.6f, kEngineFore + 0.4f}, {0, -2.6f, kEngineFore - 0.1f}}, {0.13f, 0.13f, 0.13f, 0.13f}, 12, [](int, int) { return kCopper * 1.1f; }, kIronwork, false, true);
    // The shaft runs aft under a low casing
    b.box({0, kHold + 0.5f * kTunnelHigh, 0.5f * (kHoldAft + kEngineAft)}, {kTunnelHalf, 0.5f * kTunnelHigh, 0.5f * (kEngineAft - kHoldAft)}, kMachine * 1.3f, kIronwork);
    for (float z = kHoldAft + 0.8f; z < kEngineAft; z += 1.6f) b.box({0, kHold + 0.5f * kTunnelHigh + 0.01f, z}, {kTunnelHalf + 0.02f, 0.5f * kTunnelHigh + 0.015f, 0.04f}, kGilt * 0.7f, kIronwork);
}

void boilers(Painter& b) {
    const float mid = 0.5f * (kBoilerAft + kBoilerFore), high = kSaloon - kHold - 0.24f;
    b.box({0, kHold + 0.5f * high, mid}, {kBoilerHalf, 0.5f * high, 0.5f * (kBoilerFore - kBoilerAft)}, kBlack * 2.1f, kIronwork);
    for (const float y : {0.12f, 1.25f, high - 0.06f}) b.box({0, kHold + y, mid}, {kBoilerHalf + 0.03f, 0.05f, 0.5f * (kBoilerFore - kBoilerAft) + 0.03f}, kCopper, kIronwork);
    for (int i = -8; i <= 8; ++i) // rivets
        for (const float y : {0.22f, 1.35f, high - 0.16f}) ball(b, {0.25f * static_cast<float>(i), kHold + y, kBoilerAft - 0.01f}, vec3(0.022f), kBlack * 4.0f, 1);
    const float z = kBoilerAft - 0.02f;
    for (const float x : {-1.65f, -0.55f, 0.55f, 1.65f}) { // furnaces, two of them open
        const bool open = std::abs(x) > 1.0f ? x < 0.0f : x > 0.0f;
        const vec3 c{x, kHold + 0.80f, z};
        ring(b, c, {0, 0, 1}, 0.32f, 0.055f, kSteel * 1.3f, 24);
        disc(b, c - vec3(0, 0, 0.012f), {0, 0, -1}, 0.0f, 0.31f, open ? vec3(0.55f, 0.13f, 0.02f) : kBlack * 3.0f, open ? MeshMaterial::Flame : kIronwork, 24);
        if (open) {
            disc(b, c + vec3(0.62f, 0, -0.16f), {0.35f, 0, -1}, 0.0f, 0.30f, kBlack * 3.0f, kIronwork, 24);
            disc(b, c + vec3(0.62f, 0, -0.15f), {-0.35f, 0, 1}, 0.0f, 0.30f, kBlack * 2.0f, kIronwork, 24);
            for (int i = 0; i < 6; ++i) ball(b, c + vec3(-0.2f + 0.08f * static_cast<float>(i), -0.19f, -0.03f), vec3(0.06f, 0.05f, 0.04f), kCoal, 1);
        } else b.box(c - vec3(0, 0, 0.05f), {0.13f, 0.022f, 0.02f}, kGilt, kStd);
        b.box({x, kHold + 0.26f, z - 0.01f}, {0.30f, 0.13f, 0.012f}, kCoal, kStd);
        disc(b, {x, kHold + 1.78f, z - 0.05f}, {0, 0, -1}, 0.0f, 0.11f, kBand, kStd, 18);
        ring(b, {x, kHold + 1.78f, z - 0.05f}, {0, 0, 1}, 0.115f, 0.020f, kGilt, 18);
    }
    for (const float side : {1.0f, -1.0f}) { // coal, heaped against her sides behind boards
        const vec3 a{side * 3.42f, kHold + 0.24f, 0.65f}, c{side * 5.42f, kHold + 1.25f, 0.65f}, l{0, 0, 4.9f}, foot{side * 3.42f, kHold, 0.65f}, corner{side * 4.36f, kHold, 0.65f};
        const auto slope = [&](vec3 p, vec3 q, vec3 r, vec3 s) { if (side > 0) b.flatQuad(p, q, r, s, kCoal * 1.3f, kStd); else b.flatQuad(p, s, r, q, kCoal * 1.3f, kStd); };
        slope(a, a + l, c + l, c), slope(a, c, corner, foot), slope(a + l, foot + l, corner + l, c + l);
        for (int i = 0; i < 420; ++i) {
            const float t = b.rng().range(0.0f, 1.0f), zz = b.rng().range(0.7f, 5.5f), r = b.rng().range(0.06f, 0.14f);
            b.sphere({side * glm::mix(3.48f, 5.20f, t), kHold + glm::mix(0.28f, 1.14f, t) + b.rng().range(-0.05f, 0.03f), zz}, {r, r * 0.8f, r}, 1, [](vec3 d) { return kCoal * (1.4f + 1.2f * d.y); }, kStd, nullptr, true);
        }
        b.box({side * 3.42f, kHold + 0.16f, 3.1f}, {0.03f, 0.16f, 2.5f}, kPine * 0.5f, kStd);
        rod(b, {side * 2.75f, kHold + 0.03f, 0.55f}, {side * 2.40f, kHold + 1.15f, 0.35f}, 0.018f, 0.018f, kPine, 6); // a stoker's shovel
        b.box({side * 2.78f, kHold + 0.04f, 0.60f}, {0.13f, 0.015f, 0.15f}, kSteel, kIronwork);
    }
    // The uptake rises through both decks, cased in white with brass bands
    const float up = 0.5f * (kUptakeAft + kUptakeFore), along = 0.5f * (kUptakeFore - kUptakeAft);
    for (const float deck : {kSaloon, kProm}) {
        b.box({0, deck + 1.17f, up}, {kUptakeHalf - 0.03f, 1.17f, along - 0.03f}, kBand * 0.95f, kStd);
        for (const float y : {0.08f, 0.95f, 2.22f}) b.box({0, deck + y, up}, {kUptakeHalf, y < 0.1f ? 0.08f : 0.035f, along}, y < 0.1f ? kMahogany : kGilt, kStd);
        for (const float side : {1.0f, -1.0f})
            for (const float dz : {-0.85f, 0.0f, 0.85f}) b.box({side * (kUptakeHalf - 0.02f), deck + 1.58f, up + dz}, {0.016f, 0.48f, 0.32f}, kSage * 1.2f, kStd);
    }
}

void railings(Painter& b) { // brass and mahogany over turned balusters
    for (const Rail& r : plan().rails) {
        const vec3 up{0, kRailHeight, 0}, along = r.to - r.from;
        const float length = glm::length(along);
        const bool well = std::abs(r.from.x) > kWellHalf && r.from.z < 0.0f && r.from.y < kMain;
        const vec3 post = r.from.y > kMain - 0.1f || well ? kBand : kIvory;
        rod(b, r.from + up, r.to + up, 0.042f, 0.042f, kMahogany * 1.5f, 9);
        rod(b, r.from + 0.10f * up, r.to + 0.10f * up, 0.022f, 0.022f, kGilt, 6);
        const int posts = std::max(static_cast<int>(std::round(length / 0.20f)), 1);
        for (int i = 0; i <= posts; ++i) {
            const vec3 p = r.from + along * (static_cast<float>(i) / static_cast<float>(posts));
            const bool thick = i == 0 || i == posts || i % 8 == 0;
            if (thick) {
                rod(b, p, p + up * 1.05f, 0.036f, 0.032f, kMahogany * 1.3f, 8);
                ball(b, p + up * 1.10f, vec3(0.050f), kGilt, 1);
            } else b.tube({p + 0.1f * up, p + 0.35f * up, p + 0.62f * up, p + up}, {0.012f, 0.022f, 0.012f, 0.013f}, 6, [&](int, int) { return post; }, kStd, false);
        }
    }
}

} // namespace

void meshGreatBritainHull(MeshBuilder& builder) {
    Painter b(builder, paint());
    static const BoatType type = greatBritain();
    const HullShape& hull = type.hull;
    ShellStyle style;
    style.rings = kRings;
    style.levels = {0.35f, 1.05f, 1.72f, 2.36f, 3.64f, kMain, 4.75f, 9.0f};
    style.bottom = kOxide;
    style.rail = kTeak;
    style.transom = false;
    style.skin = kIronwork;
    style.side = [](int, float y, float) { return y > 2.36f && y < 3.64f ? kBand : kBlack; };
    style.lining = lining;
    style.beams = kBand, style.frames = kIvory, style.keel = kOxide * 0.8f;
    style.deck = [](const DeckLevel& d, float x, float z, vec3 plank) {
        const float side = std::abs(x);
        if (d.y == kMain) return plank * vec3(1.12f, 1.08f, 1.0f);
        const bool tile = (static_cast<int>(std::floor(x / 0.52f)) + static_cast<int>(std::floor((z + 60.0f) / 0.6125f))) % 2;
        if (d.y == kProm) {
            if (z < kCaptain) return plank * vec3(0.72f, 0.50f, 0.36f);
            if (z < kMidAft && side < kCabins) return side < 1.3f ? vec3(0.200f, 0.030f, 0.030f) * (side > 1.04f ? 0.55f : 1.0f) : plank * vec3(0.66f, 0.44f, 0.32f);
            if (z > kMidFore && z < kSecond) return tile ? kBand * 0.8f : kBlue * 1.2f;
            return plank * vec3(0.86f, 0.72f, 0.58f);
        }
        if (d.y == kSaloon) {
            if (z > kPantry && z < kMidAft) return side < 1.56f ? kBlue * (side > 1.30f ? 0.7f : 1.5f) : plank * vec3(0.70f, 0.48f, 0.35f);
            if (z > kMidAft && z < kMidFore && side > kSides) return tile ? kBand * 0.85f : kBlack * 3.0f;
            return plank * vec3(0.82f, 0.70f, 0.58f);
        }
        return z > kMidAft && z < kMidFore ? vec3(0.090f, 0.095f, 0.100f) * (tile ? 1.0f : 1.2f) : plank * vec3(0.60f, 0.50f, 0.42f);
    };
    style.ceiling = [](const DeckLevel& d, float z) { return d.y == kSaloon ? kPine * 0.55f : d.y == kProm && z > kSecond ? kIvory * 0.8f : kBand * 0.95f; };
    const uint32_t shell = b.indexCount();
    hullShell(b, hull, plan().decks, plan().gates, style);
    for (int i = 0; i < kPorts; ++i) // painted gunports, as if she carried two rows of cannon
        for (const float side : {1.0f, -1.0f}) {
            const auto [p, n] = onSkin(hull, portZ(i), kPortY, side, -0.022f);
            const vec3 across = glm::normalize(glm::cross(n, vec3(0, 1, 0))) * 0.44f, up = glm::normalize(glm::cross(across, n)) * 0.44f;
            b.flatQuad(p - across - up, p + across - up, p + across + up, p - across + up, kBlack, kIronwork);
        }
    cutPortholes(b, hull, shell, upper());
    cutPortholes(b, hull, shell, lower());
    b.grainWood(shell, {1.0f, 1.0f, 3.0f}, true);
    const uint32_t rest = b.indexCount();
    portholes(b, hull, upper(), kGilt, kIvory, false);
    portholes(b, hull, lower(), kGilt * 0.8f, kIvory, false);
    stern(b, hull);
    for (const float side : {1.0f, -1.0f}) bow(b, hull, side);
    bowsprit(b);
    for (const float y : {2.36f, 3.64f}) wale(b, hull, kRings, -47.9f, 46.6f, [y](float) { return y; }, 0.040f, kGilt);
    for (const float y : {0.35f, 1.05f, 1.72f}) wale(b, hull, kRings, -46.0f, 45.0f, [y](float) { return y; }, 0.032f, kBlack * 1.6f, kIronwork); // laps of her plates
    for (const auto& [z0, z1] : {std::pair(-47.9f, plan().gates[0].zMin - 0.3f), std::pair(plan().gates[0].zMax + 0.6f, 49.3f)}) wale(b, hull, kRings, z0, z1, underRail(hull, 0.24f), 0.045f, kGilt);
    ladderRungs(b, type, kTeak);
    for (const float side : {1.0f, -1.0f})
        for (const float z : {-26.0f, -13.6f, 3.4f, 14.8f}) { // fenders of rope against piers
            const HullSection s = hull.at(z);
            const vec3 c{side * (hull.halfWidth(z, 3.9f) + 0.14f), 1.75f, z};
            b.tube({c + vec3(0, 0.42f, 0), c + vec3(0, 0.25f, 0), c - vec3(0, 0.25f, 0), c - vec3(0, 0.42f, 0)}, {0.05f, 0.15f, 0.15f, 0.05f}, 10, [](int, int k) { return kRope * (k % 2 ? 0.62f : 0.80f); }, kStd);
            rod(b, {side * (s.halfBeam + 0.05f), s.rim, z}, c + vec3(0, 0.4f, 0), 0.014f, 0.014f, kRope * 0.7f, 4);
        }

    walls(b, hull, plan(), {.color = wallColor, .trim = kMahogany * 1.25f}, [](const Wall& w) { return w.bottom != kHold && (w.bottom == kSaloon ? w.at < kSecond + 1.0f : w.at < kMidFore + 0.1f); });
    walls(b, hull, plan(), {.color = wallColor, .trim = kPine * 0.75f}, [](const Wall& w) { return w.bottom == kHold || (w.bottom == kSaloon ? w.at >= kSecond + 1.0f : w.at >= kMidFore + 0.1f); });
    stairs(b, plan(), kIvory * 0.8f, kMahogany * 1.4f);
    railings(b);
    onDeck(b, type);
    funnel(b, hull);
    rigging(b, type);

    // Under the counter: the frame that holds the rudder, and Brunel's screw
    b.box({0, -3.42f, -41.6f}, {0.12f, 0.13f, 1.65f}, kOxide, kIronwork);
    b.box({0, -2.05f, -43.02f}, {0.10f, 1.45f, 0.10f}, kOxide, kIronwork);
    const vec3 hub{0, -2.35f, -41.75f};
    rod(b, hub + vec3(0, 0, 1.4f), hub - vec3(0, 0, 0.35f), 0.16f, 0.16f, kGilt * 0.8f, 12);
    for (int i = 0; i < 6; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 6.0f;
        const vec3 out{std::cos(a), std::sin(a), 0}, across = glm::normalize(vec3(-out.y, out.x, 0) + vec3(0, 0, 0.7f));
        const vec3 p = hub + out * 0.12f, q = hub + out * 0.92f;
        for (const float s : {1.0f, -1.0f}) b.flatQuad(p - s * across * 0.10f, p + s * across * 0.10f, q + s * across * 0.34f, q - s * across * 0.34f, kGilt * 0.85f, kIronwork);
    }
    b.grainWood(rest);
}

void meshGreatBritainInterior(MeshBuilder& builder) {
    Painter b(builder, paint());
    static const BoatType type = greatBritain();
    const HullShape& hull = type.hull;
    const uint32_t first = b.indexCount();
    for (const CabinLight& l : type.cabinLights) {
        if (l.position.y < kHold + 1.0f) continue; // the furnaces
        const float deck = l.position.y > kProm ? kMain : l.position.y > kSaloon ? kProm : kSaloon;
        cabinLantern(b, l.position, deck - kSlab);
    }
    // Curtains beside the ports of the better rooms
    const auto curtains = [&](const std::vector<Porthole>& list, float from, float to, const std::function<vec3(float z)>& cloth) {
        for (const Porthole& p : list) {
            if (p.z < from || p.z > to) continue;
            for (const float side : {1.0f, -1.0f}) {
                const auto [c, n] = onSkin(hull, p.z, p.y, side, 0.23f);
                const vec3 fore = glm::normalize(glm::cross(vec3(0, 1, 0), n)), color = cloth(p.z);
                const float r = p.radius + 0.14f;
                rod(b, c - fore * (r + 0.10f) + vec3(0, r, 0), c + fore * (r + 0.10f) + vec3(0, r, 0), 0.012f, 0.012f, kGilt, 6);
                for (const float s : {1.0f, -1.0f}) b.tube({c + fore * s * r + vec3(0, r, 0), c + fore * s * (r - 0.01f), c + fore * s * (r + 0.04f) - vec3(0, 0.55f * r, 0), c + fore * s * (r + 0.01f) - vec3(0, 1.15f * r, 0)}, {0.080f, 0.065f, 0.035f, 0.065f}, 8, [&](int, int k) { return color * (k % 2 ? 1.15f : 0.88f); }, kStd);
            }
        }
    };
    curtains(upper(), -99.0f, kMidAft, [](float z) { return z < kCaptain ? kCrimson * 1.7f : z < -33.2f || (z > -28.4f && z < -23.6f) || z > -18.8f ? kBlue * 1.9f : kCrimson * 1.7f; });
    curtains(upper(), kMidAft, kMidFore, [](float) { return kSage * 0.8f; });
    curtains(lower(), kPantry, kMidAft, [](float) { return kCrimson * 1.7f; });

    // Fluted columns of the dining saloon, white and gold, with arches between them
    for (const float z : kColumns)
        for (const float side : {1.0f, -1.0f}) {
            const vec3 p{side * kColumnX, kSaloon, z};
            b.tube({p, p + vec3(0, 2.34f, 0)}, {0.085f, 0.075f}, 16, [](int, int k) { return (k % 2 ? kBand * 0.86f : kBand * 1.10f); }, kStd, false);
            lathe(b, p, {{0.15f, 0.0f}, {0.15f, 0.07f}, {0.11f, 0.10f}, {0.12f, 0.14f}, {0.085f, 0.17f}}, kGilt, 16);
            lathe(b, p + vec3(0, 2.02f, 0), {{0.080f, 0.0f}, {0.12f, 0.06f}, {0.10f, 0.10f}, {0.17f, 0.24f}, {0.19f, 0.32f}}, kGilt, 16);
        }
    for (const float side : {1.0f, -1.0f}) { // the beams they carry
        const float middle = 0.5f * (kPantry + kMidAft), half = 0.5f * (kMidAft - kPantry) - 0.08f;
        b.box({side * kColumnX, kProm - kSlab - 0.09f, middle}, {0.10f, 0.085f, half}, kBand, kStd);
        for (const float x : {-0.105f, 0.105f}) b.box({side * kColumnX + x, kProm - kSlab - 0.15f, middle}, {0.012f, 0.022f, half}, kGilt, kStd);
    }
    // The backs of the stairs, panelled, with a wreath in gold on the better ones
    for (const Stairs& s : plan().stairs) {
        if (s.bottom == kHold) continue;
        const float out = -s.direction, z = s.zTop + out * 0.012f, half = s.halfWidth - 0.14f, low = s.bottom + 0.16f, high = s.top - 0.46f;
        const bool fine = s.zTop < 0.0f;
        const vec3 frame = fine ? kGilt : kTeak * 1.1f, panel = fine ? kMahogany * 0.85f : kPine * 0.7f;
        b.box({s.x, 0.5f * (low + high), z}, {half, 0.5f * (high - low), 0.014f}, panel, kStd);
        for (const float side : {1.0f, -1.0f}) rod(b, {s.x + side * half, low, z + out * 0.014f}, {s.x + side * half, high, z + out * 0.014f}, 0.022f, 0.022f, frame, 6);
        for (const float y : {low, high, s.bottom + 0.88f}) rod(b, {s.x - half, y, z + out * 0.014f}, {s.x + half, y, z + out * 0.014f}, 0.022f, 0.022f, frame, 6);
        if (!fine) continue;
        const vec3 c{s.x, 0.5f * (s.bottom + 0.88f + high), z + out * 0.024f};
        ring(b, c, {0, 0, 1}, 0.27f, 0.026f, kGilt, 30);
        star(b, c, 0.15f, kGilt * 1.1f, {-out, 0, 0});
        for (int i = 0; i < 16; ++i) { const float a = 2.0f * kPi * static_cast<float>(i) / 16.0f; ball(b, c + vec3(std::cos(a), std::sin(a), 0) * 0.33f, {0.030f, 0.030f, 0.012f}, kGilt, 1); }
    }
    // Gilded cornices along the two saloons, pilasters with mirrors between the stateroom doors
    for (const float side : {1.0f, -1.0f}) {
        b.box({side * (kCabins - 0.12f), kMain - kSlab - 0.09f, 0.5f * (kCaptain + kMidAft)}, {0.055f, 0.05f, 0.5f * (kMidAft - kCaptain) - 0.1f}, kGilt, kStd);
        for (size_t i = 0; i + 1 < kStaterooms.size(); ++i) {
            const float x = side * (kCabins - 0.10f);
            for (const float dz : {kStateroomDoor - 0.72f, kStateroomDoor + 0.72f}) {
                b.box({x, kProm + 1.12f, kStaterooms[i] + dz}, {0.035f, 1.10f, 0.075f}, kBand, kStd);
                for (const float y : {0.10f, 2.16f}) b.box({x, kProm + y, kStaterooms[i] + dz}, {0.050f, 0.07f, 0.095f}, kGilt, kStd);
            }
            // Number plate over the door
            disc(b, {x - side * 0.03f, kProm + 2.17f, kStaterooms[i] + kStateroomDoor}, {-side, 0, 0}, 0.0f, 0.075f, kGilt, kStd, 16);
        }
        std::vector<vec3> cornice;
        for (float z = kPantry + 0.2f; z < kMidAft; z += 0.9f) cornice.push_back({side * (hull.halfWidth(z, kProm - 0.28f) - 0.19f), kProm - kSlab - 0.08f, z});
        b.tube(cornice, std::vector<float>(cornice.size(), 0.050f), 6, [](int, int) { return kGilt; }, kStd);
    }
    // Copper pans over the galley's ranges, with onions and herbs between
    for (const float side : {1.0f, -1.0f}) {
        const float x = side * 4.9f, y = kProm + 2.08f;
        rod(b, {x, y, 7.2f}, {x, y, 12.6f}, 0.018f, 0.018f, kGilt);
        for (int i = 0; i < 10; ++i) {
            const float z = 7.45f + 0.54f * static_cast<float>(i);
            rod(b, {x, y, z}, {x, y - 0.12f, z}, 0.008f, 0.008f, kIron, 4);
            if (i % 3 == 2) { for (int k = 0; k < 5; ++k) ball(b, vec3(x, y - 0.14f - 0.05f * static_cast<float>(k), z) + aroundY(2.2f * static_cast<float>(k), 0.03f), vec3(0.040f), i % 2 ? kLeaf * 1.6f : b.c.white, 1); continue; }
            const float r = 0.09f + 0.02f * static_cast<float>(i % 3);
            rod(b, {x, y - 0.11f, z}, {x, y - 0.24f, z}, 0.014f, 0.016f, kIron * 2.0f);
            for (const float s : {1.0f, -1.0f}) disc(b, {x + 0.01f * s, y - 0.24f - r, z}, {s, 0, 0}, 0.0f, r, kCopper);
            ring(b, {x, y - 0.24f - r, z}, {1, 0, 0}, r, 0.018f, kCopper * 1.15f);
        }
    }
    bunting(b, {-3.0f, kProm + 2.20f, 14.2f}, {3.0f, kProm + 2.20f, 15.5f}, 0.12f, 18, 0.16f); // the second class has had a dance
    bunting(b, {3.0f, kProm + 2.20f, 24.9f}, {-3.0f, kProm + 2.20f, 27.8f}, 0.12f, 18, 0.16f);
    engine(b);
    boilers(b);
    b.grainWood(first);
}

void meshDavit(MeshBuilder& builder) { // turns about its foot, the arm towards +X
    Painter b(builder, paint());
    b.tube({{0, 0, 0}, {0, 1.7f, 0}, {0.10f, 2.25f, 0}, {0.50f, 2.62f, 0}, {kDavitReach, kDavitHigh, 0}}, {0.065f, 0.060f, 0.055f, 0.048f, 0.04f}, 9, [](int, int) { return kIvory; }, kIronwork, true, true);
    lathe(b, {0, 0, 0}, {{0.13f, 0.0f}, {0.12f, 0.06f}, {0.08f, 0.10f}, {0.08f, 0.30f}, {0.0f, 0.31f}}, kBlack * 2.0f, 12);
    b.box({kDavitReach, kDavitHigh - 0.14f, 0}, {0.045f, 0.09f, 0.06f}, kTeak * 0.8f, kStd);
}

void meshGreatBritainRudder(MeshBuilder& builder) { // hinge at the origin, y as in the ship
    Painter b(builder, paint());
    b.box({0, -2.05f, -0.72f}, {0.075f, 1.35f, 0.66f}, kOxide * 1.1f, kIronwork);
    rod(b, {0, -3.45f, -0.04f}, {0, -0.35f, -0.04f}, 0.10f, 0.10f, kOxide * 0.8f, 10);
    for (const float y : {-3.0f, -2.05f, -1.1f}) b.box({0, y, -0.45f}, {0.10f, 0.055f, 0.46f}, kBlack * 2.0f, kIronwork);
}

void meshGreatBritainSail(MeshBuilder& builder, bool course) {
    Painter b(builder, paint());
    constexpr int kX = 24, kY = 14;
    constexpr float kHalf = 3.5f, kDrop = 5.0f;
    const auto at = [](float u, float v) { // u: -1 .. 1 across, v: 0 .. 1 down
        const float drop = kDrop * (1.0f - 0.09f * (1.0f - u * u) * v);
        return vec3(u * (kHalf - 0.15f + 0.30f * v), -0.1f - v * drop, 0.10f + 1.05f * (1.0f - u * u * 0.8f) * std::sin(std::min(v * 1.15f, 1.0f) * kPi * 0.62f));
    };
    const auto normal = [&](float u, float v) { return glm::cross(at(u, v + 0.02f) - at(u, v - 0.02f), at(u + 0.02f, v) - at(u - 0.02f, v)); };
    for (int i = 0; i < kX; ++i) { // cloth by cloth
        std::vector<uint32_t> id;
        const vec3 cloth = kSail * (i % 2 ? 1.0f : 0.95f) * (0.985f + 0.03f * static_cast<float>(i * 7 % 3) / 2.0f);
        for (int j = 0; j <= kY; ++j)
            for (int x = i; x <= i + 1; ++x) {
                const float u = static_cast<float>(x) / kX * 2.0f - 1.0f, v = static_cast<float>(j) / kY;
                id.push_back(b.vertex(at(u, v), normal(u, v), cloth, MeshMaterial::Sail, v));
            }
        for (size_t j = 0; j < kY; ++j) b.quad(id[2 * j], id[2 * j + 2], id[2 * j + 3], id[2 * j + 1]);
    }
    for (const float lift : {0.02f, -0.02f}) { // bands, reefing points, bolt rope
        const auto patch = [&](float u, float v, float w, float h, vec3 color) {
            std::array<uint32_t, 4> id{};
            const std::array<glm::vec2, 4> corner{{{u, v}, {u, v + h}, {u + w, v + h}, {u + w, v}}};
            for (size_t k = 0; k < 4; ++k) id[k] = b.vertex(at(corner[k].x, corner[k].y) + vec3(0, 0, lift), normal(corner[k].x, corner[k].y), color, MeshMaterial::Sail, corner[k].y);
            b.quad(id[0], id[1], id[2], id[3]);
        };
        const auto row = [&](float v, float h, vec3 color) { for (int i = 0; i < kX; ++i) patch(static_cast<float>(i) * 2.0f / kX - 1.0f, v, 2.0f / kX, h, color); };
        row(0.965f, 0.030f, kSail * 0.72f);
        for (const float v : course ? std::vector<float>{0.18f} : std::vector<float>{0.14f, 0.28f}) {
            row(v, 0.016f, kSail * 0.80f);
            for (int i = 0; i < 30; ++i) patch(-0.955f + 0.0655f * static_cast<float>(i), v - 0.02f, 0.006f, 0.06f, kRope * 0.75f);
        }
        for (const float side : {-1.0f, 0.985f})
            for (int j = 0; j < kY; ++j) patch(side, static_cast<float>(j) / kY, 0.015f, 1.0f / kY, kSail * 0.70f);
    }
    for (const float side : {1.0f, -1.0f}) { // sheets
        const vec3 corner = at(side, 1.0f), to = course ? vec3(side * 2.9f, -5.75f, -0.8f) : vec3(side * 4.1f, -5.15f, 0.05f);
        b.flatQuad(corner + vec3(-0.012f, 0, 0), corner + vec3(0.012f, 0, 0), to + vec3(0.012f, 0, 0), to - vec3(0.012f, 0, 0), kRope * 0.7f, MeshMaterial::Sail);
    }
}

// --- The spanker. +X runs aft along the boom, y = 0 is the boom.
namespace {
constexpr float kLuff = 0.30f, kFoot = 10.3f, kThroat = 11.8f, kPeakX = 6.6f, kPeakY = 15.6f;
float gaffAt(float u) { return glm::mix(kThroat, kPeakY, u); }
vec3 spankerAt(float u, float v) {
    const float leech = glm::mix(kFoot, kPeakX, v) + 0.35f * std::sin(kPi * v);
    return {glm::mix(kLuff, leech, u), glm::mix(0.18f, gaffAt(u), v), 1.15f * std::sin(kPi * std::pow(u, 0.72f)) * std::sin(kPi * (0.10f + 0.82f * v))};
}
} // namespace

void meshGreatBritainSpanker(MeshBuilder& builder) {
    Painter b(builder, paint());
    constexpr int kX = 28, kY = 22;
    const auto normal = [](float u, float v) { return glm::cross(spankerAt(std::min(u + 0.02f, 1.0f), v) - spankerAt(std::max(u - 0.02f, 0.0f), v), spankerAt(u, std::min(v + 0.02f, 1.0f)) - spankerAt(u, std::max(v - 0.02f, 0.0f))); };
    const auto loose = [](float u, float v) { return u * 4.0f * v * (1.0f - v); };
    for (int i = 0; i < kX; ++i) {
        std::vector<uint32_t> id;
        for (int j = 0; j <= kY; ++j)
            for (int k = i; k <= i + 1; ++k) {
                const float u = static_cast<float>(k) / kX, v = static_cast<float>(j) / kY;
                id.push_back(b.vertex(spankerAt(u, v), normal(u, v), kSail * (i % 2 ? 1.0f : 0.94f), MeshMaterial::Sail, loose(u, v)));
            }
        for (size_t j = 0; j < kY; ++j) b.quad(id[2 * j], id[2 * j + 1], id[2 * j + 3], id[2 * j + 2]);
    }
    for (const float lift : {0.035f, -0.035f})
        for (const float v : {0.12f, 0.23f, 0.34f}) {
            const auto patch = [&](float u, float v0, float w, float h, vec3 color) {
                std::array<uint32_t, 4> id{};
                const std::array<glm::vec2, 4> c{{{u, v0}, {u + w, v0}, {u + w, v0 + h}, {u, v0 + h}}};
                for (size_t k = 0; k < 4; ++k) id[k] = b.vertex(spankerAt(c[k].x, c[k].y) + vec3(0, 0, lift), normal(c[k].x, c[k].y), color, MeshMaterial::Sail, loose(c[k].x, c[k].y));
                b.quad(id[0], id[1], id[2], id[3]);
            };
            for (int i = 0; i < kX; ++i) patch(static_cast<float>(i) / kX, v, 1.0f / kX, 0.010f, kSail * 0.78f);
            for (int i = 1; i < 20; ++i) patch(0.05f * static_cast<float>(i), v - 0.022f, 0.004f, 0.045f, kRope * 0.75f);
        }
    b.tube({{0.22f, gaffAt(0.0f) + 0.10f, 0}, {0.5f * kPeakX, gaffAt(0.5f) + 0.12f, 0}, {kPeakX * 1.10f, gaffAt(1.10f) + 0.12f, 0}}, {0.12f, 0.11f, 0.06f}, 10, [](int, int k) { return kTeak * (k % 2 ? 1.05f : 1.2f); }, MeshMaterial::Sail);
    for (int i = 0; i < 12; ++i) {
        const float y = glm::mix(0.6f, kThroat - 0.4f, static_cast<float>(i) / 11.0f);
        std::vector<vec3> hoop;
        for (int k = 0; k <= 14; ++k) { const float a = 2.0f * kPi * static_cast<float>(k) / 14.0f; hoop.emplace_back(0.29f * std::cos(a), y, 0.29f * std::sin(a)); }
        b.tube(hoop, std::vector<float>(hoop.size(), 0.022f), 5, [](int, int) { return kRope * 0.7f; }, MeshMaterial::Sail, false);
    }
}

void meshGreatBritainBoom(MeshBuilder& builder) {
    Painter b(builder, paint());
    rod(b, {0.27f, 0, 0}, {10.7f, 0, 0}, 0.14f, 0.10f, kTeak * 1.15f, 12);
    rod(b, {10.7f, 0, 0}, {11.0f, 0, 0}, 0.105f, 0.10f, kBand, 12);
    ring(b, {0, 0, 0}, {0, 1, 0}, 0.31f, 0.055f, kBlack * 2.0f, 20); // jaws
    for (const float x : {0.8f, 5.0f, 9.2f}) rod(b, {x, 0, 0}, {x + 0.10f, 0, 0}, 0.155f, 0.155f, kBlack * 2.0f, 12);
    b.box({9.2f, -0.18f, 0}, {0.05f, 0.09f, 0.05f}, kTeak * 0.7f, kStd);
    b.grainWood(0);
}

void meshGreatBritainFurled(MeshBuilder& builder) { // y is squeezed as the sail goes up
    Painter b(builder, paint());
    std::vector<vec3> line;
    std::vector<float> thick;
    for (int i = 0; i <= 34; ++i) {
        const float t = static_cast<float>(i) / 34.0f;
        line.emplace_back(glm::mix(0.45f, 10.1f, t), 0.38f - 0.07f * t, 0.0f);
        thick.push_back((0.29f - 0.12f * t) * (i % 4 == 0 ? 0.82f : 1.0f + 0.06f * std::sin(static_cast<float>(i) * 2.1f)) * (i == 0 || i == 34 ? 0.5f : 1.0f));
    }
    b.tube(line, thick, 12, [](int, int k) { return kSail * (k % 3 == 0 ? 0.76f : k % 3 == 1 ? 1.0f : 0.90f); }, MeshMaterial::Sail);
    for (size_t i = 4; i < 34; i += 4) {
        std::vector<vec3> tie;
        for (int k = 0; k <= 12; ++k) { const float a = 2.0f * kPi * static_cast<float>(k) / 12.0f, r = thick[i] * 1.07f; tie.push_back(line[i] + vec3(0, r * std::sin(a), r * std::cos(a))); }
        b.tube(tie, std::vector<float>(tie.size(), 0.020f), 5, [](int, int) { return kRope * 1.1f; }, MeshMaterial::Sail, false);
    }
    b.tube({{0.25f, 0.76f, 0.0f}, {3.5f, 0.80f, 0.0f}, {7.0f, 0.62f, 0.0f}}, {0.12f, 0.11f, 0.06f}, 9, [](int, int k) { return kTeak * (k % 2 ? 1.05f : 1.2f); }, MeshMaterial::Sail);
}

} // namespace ocean
