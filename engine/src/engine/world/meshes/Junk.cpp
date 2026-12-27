#include "engine/boats/types/JunkLayout.hpp"
#include "engine/world/meshes/Meshes.hpp"
#include "engine/world/meshes/PlanParts.hpp"

#include <span>

namespace ocean {

using namespace plan_parts;
using namespace junk_layout;

namespace {

constexpr int kRings = 57; // so that one of them is at the front of the cabin
const vec3 kLacquer{0.34f, 0.034f, 0.020f}, kDeepRed{0.170f, 0.022f, 0.016f}, kGilt{0.66f, 0.40f, 0.085f}, kJade{0.030f, 0.190f, 0.135f}, kJadeLight{0.075f, 0.320f, 0.235f}, kTeak{0.300f, 0.177f, 0.095f}, kTeakPale{0.400f, 0.236f, 0.128f},
    kLime{0.50f, 0.46f, 0.38f}, kInk{0.024f, 0.020f, 0.018f}, kPaper{0.78f, 0.68f, 0.48f}, kSaffron{0.62f, 0.335f, 0.085f}, kBlue{0.040f, 0.120f, 0.260f};

const Paint& paint() {
    static const Paint p = [] {
        Paint q = paintOf(ShipStyle::Wooden);
        q.honey = kTeakPale;
        q.coral = kLacquer;
        q.gold = kGilt;
        return q;
    }();
    return p;
}

constexpr std::array kMoons{Porthole{-10.95f, 2.72f, 0.36f}, Porthole{-9.25f, 2.72f, 0.40f}, Porthole{-7.65f, 2.72f, 0.40f}, Porthole{-6.1f, 2.72f, 0.40f}};
constexpr std::array kPorts{Porthole{-7.0f, 0.62f, 0.20f}, Porthole{-4.3f, 0.55f, 0.20f}, Porthole{-2.4f, 0.55f, 0.20f}, Porthole{0.7f, 0.55f, 0.20f}};

vec3 lining(float y, float z) {
    if (z < kCabin && y > kPoop) return kLacquer * 0.85f;
    if (z < kCabin && y > kMain) return y < kMain + 0.85f ? kDeepRed * 1.5f : kPaper * 0.78f;
    if (y > kMain) return z > kForeStep ? kLacquer * 0.85f : kTeakPale * 0.95f;
    return z > kHold ? kTeak * 0.9f : y < kLower + 0.85f ? kTeak * 1.1f : kPaper * 0.68f;
}

void paperLantern(Painter& b, vec3 c, float r, vec3 color) { // ribbed, with caps and a tassel; lit at night
    b.sphere(c, {r, r * 0.82f, r}, 3, [&](vec3 d) { return color * (static_cast<int>(std::floor((std::atan2(d.x, d.z) / kPi + 1.0f) * 8.0f)) % 2 ? 1.0f : 0.80f); }, MeshMaterial::Lamp);
    for (const float s : {1.0f, -1.0f}) rod(b, c + vec3(0, s * r * 0.74f, 0), c + vec3(0, s * r * 0.94f, 0), r * 0.42f, r * 0.38f, kGilt, 10);
    rod(b, c + vec3(0, r * 0.9f, 0), c + vec3(0, r * 1.35f, 0), 0.010f, 0.010f, kInk * 2.0f, 4);
    ball(b, c - vec3(0, r * 1.08f, 0), vec3(r * 0.13f), kGilt, 1);
    b.cone(c - vec3(0, r * 1.75f, 0), c - vec3(0, r * 1.1f, 0), r * 0.13f, 7, kLacquer * 1.2f, kStd);
}

// A lattice of bars in the plane spanned by u and v: squares within squares.
void lattice(Painter& b, vec3 c, vec3 u, vec3 v, vec3 color, float thick = 0.016f) {
    const auto bar = [&](glm::vec2 p, glm::vec2 q) { rod(b, c + u * p.x + v * p.y, c + u * q.x + v * q.y, thick, thick, color, 4); };
    for (const float r : {1.0f, 0.62f, 0.26f}) {
        bar({-r, -r}, {r, -r});
        bar({r, -r}, {r, r});
        bar({r, r}, {-r, r});
        bar({-r, r}, {-r, -r});
    }
    for (const glm::vec2 d : {glm::vec2(1, 0), {-1, 0}, {0, 1}, {0, -1}}) bar(d * 0.26f, d);
    for (const glm::vec2 d : {glm::vec2(1, 1), {-1, 1}, {1, -1}, {-1, -1}}) bar(d * 0.62f, d);
}

// Rolling waves with curled heads, as on old porcelain. face: +1 looks towards +Z.
void waves(Painter& b, float z, float face, float half, float y, float size, vec3 color, vec3 foam) {
    const int count = static_cast<int>(half / size);
    for (int row = 0; row < 2; ++row)
        for (int i = -count; i <= count - row; ++i) {
            const vec3 c{(static_cast<float>(i) + 0.5f * static_cast<float>(row)) * size, y - 0.45f * size * static_cast<float>(row), z + face * 0.012f * static_cast<float>(row + 1)};
            if (std::abs(c.x) > half - 0.5f * size) continue;
            disc(b, c, {0, 0, face}, 0.0f, size * 0.56f, color * (row ? 1.0f : 0.8f), kStd, 18);
            for (const float r : {0.50f, 0.34f, 0.18f}) ring(b, c + vec3(0, 0, face * 0.010f), {0, 0, 1}, size * r, size * 0.030f, foam, 16);
        }
}

void sternPicture(Painter& b, const HullShape& hull) {
    const HullSection s = hull.at(hull.zMin());
    constexpr float kLow = 2.25f, kHigh = 3.20f, kWide = 1.65f; // windows of the cabin
    const float z = s.z;
    const std::array<float, 9> rows{s.keel, 0.45f, 1.25f, 1.85f, kLow, kHigh, 3.62f, 3.82f, s.rim};
    for (size_t i = 0; i + 1 < rows.size(); ++i) {
        const float y0 = rows[i], y1 = rows[i + 1], open = i == 4 ? kWide : 0.0f;
        endPanel(b, hull, z, -1.0f, y0, y1, open, 0.0f, i == 0 ? kLime : i < 3 ? kTeak : i == 6 ? kGilt : i == 7 ? kLacquer : kDeepRed * 1.35f);
        if (i > 1) endPanel(b, hull, z + 0.14f, 1.0f, i == 2 ? kMain - 0.05f : y0, y1, open, 0.12f, lining(0.5f * (y0 + y1), z) * 0.8f);
    }
    cornerPosts(b, hull, z + 0.16f, kMain, kPoop - kSlab, kDeepRed * 1.6f);
    for (const float y : {kLow, kHigh}) b.box({0, y, z + 0.02f}, {kWide + 0.10f, 0.055f, 0.16f}, kGilt, kStd);
    for (int i = 0; i < 3; ++i) {
        const float x = (static_cast<float>(i) - 1.0f) * 2.0f * kWide / 3.0f;
        lattice(b, {x, 0.5f * (kLow + kHigh), z + 0.05f}, {kWide / 3.0f - 0.04f, 0, 0}, {0, 0.5f * (kHigh - kLow) - 0.05f, 0}, kJadeLight * 0.9f, 0.018f);
    }
    for (int i = 0; i <= 3; ++i) b.box({kWide * (static_cast<float>(i) / 1.5f - 1.0f), 0.5f * (kLow + kHigh), z + 0.05f}, {0.045f, 0.5f * (kHigh - kLow), 0.08f}, kLacquer, kStd);
    // The sun rising from the sea, between clouds
    disc(b, {0, 4.75f, z - 0.02f}, {0, 0, -1}, 0.0f, 0.78f, kGilt * 1.15f, kStd, 36);
    ring(b, {0, 4.75f, z - 0.02f}, {0, 0, 1}, 0.90f, 0.030f, kGilt, 36);
    for (int i = 0; i < 16; ++i) { const float a = 2.0f * kPi * static_cast<float>(i) / 16.0f; const vec3 d{std::cos(a), std::sin(a), 0}; if (d.y > -0.25f) rod(b, vec3(0, 4.75f, z - 0.02f) + d * 0.97f, vec3(0, 4.75f, z - 0.02f) + d * (i % 2 ? 1.08f : 1.18f), 0.022f, 0.008f, kGilt, 5); }
    waves(b, z - 0.03f, -1.0f, 2.45f, 4.12f, 0.46f, kBlue, kPaper);
    for (const float side : {1.0f, -1.0f})
        for (const auto& [x, y, r] : {std::tuple(1.55f, 5.25f, 0.20f), std::tuple(1.82f, 5.32f, 0.25f), std::tuple(2.12f, 5.22f, 0.18f)}) {
            disc(b, {side * x, y, z - 0.03f}, {0, 0, -1}, 0.0f, r, kPaper, kStd, 18);
            ring(b, {side * x, y, z - 0.035f}, {0, 0, 1}, r * 0.62f, 0.018f, kLacquer, 16);
        }
    b.box({0, s.rim + 0.05f, z + 0.04f}, {s.halfBeam + 0.16f, 0.07f, 0.16f}, kGilt, kStd);
    for (const float side : {1.0f, -1.0f}) { // the sides end in upswept horns
        b.tube({{side * (s.halfBeam + 0.02f), s.rim - 0.55f, z - 0.02f}, {side * (s.halfBeam + 0.10f), s.rim + 0.10f, z - 0.05f}, {side * (s.halfBeam + 0.22f), s.rim + 0.55f, z - 0.22f}, {side * (s.halfBeam + 0.24f), s.rim + 0.85f, z - 0.48f}}, {0.10f, 0.13f, 0.10f, 0.045f}, 9, [&](int i, int) { return i == 3 ? kGilt : kLacquer; }, kStd);
        ball(b, {side * (s.halfBeam + 0.24f), s.rim + 0.92f, z - 0.52f}, vec3(0.085f), kGilt, 2);
    }
}

void bow(Painter& b, const HullShape& hull) {
    const HullSection s = hull.at(hull.zMax());
    const float z = s.z;
    const std::array<float, 6> rows{s.keel, 1.9f, 2.45f, 3.85f, 4.05f, s.rim};
    for (size_t i = 0; i + 1 < rows.size(); ++i) {
        endPanel(b, hull, z, 1.0f, rows[i], rows[i + 1], 0.0f, 0.0f, i == 0 ? kTeak : i == 1 ? kJade : i == 2 ? kLacquer : i == 3 ? kGilt : kDeepRed * 1.3f);
        if (i > 0) endPanel(b, hull, z - 0.12f, -1.0f, std::max(rows[i], kFore - 0.05f), rows[i + 1], 0.0f, 0.10f, kLacquer * 0.8f);
    }
    b.box({0, s.rim + 0.06f, z - 0.04f}, {s.halfBeam + 0.32f, 0.10f, 0.16f}, kGilt, kStd); // the beam across, its ends beyond the sides
    for (const float side : {1.0f, -1.0f}) ball(b, {side * (s.halfBeam + 0.36f), s.rim + 0.06f, z - 0.04f}, vec3(0.13f), kLacquer * 1.2f, 2);
    // A lotus in a roundel
    const vec3 c{0, 3.13f, z + 0.03f};
    disc(b, c, {0, 0, 1}, 0.0f, 0.62f, kJade * 1.25f, kStd, 36);
    ring(b, c, {0, 0, 1}, 0.62f, 0.040f, kGilt, 36);
    ring(b, c, {0, 0, 1}, 0.55f, 0.012f, kGilt, 36);
    const auto petal = [&](float a, float length, float half, vec3 color, float lift) {
        const vec3 foot = c + vec3(0, -0.20f, lift), way{std::sin(a), std::cos(a), 0}, across{way.y, -way.x, 0};
        for (int k = 0; k < 8; ++k) {
            const auto at = [&](int n) { const float t = static_cast<float>(n) / 8.0f; return std::pair(foot + way * length * t, half * std::pow(std::sin(kPi * std::pow(t, 0.8f)), 0.8f)); };
            const auto [p, w0] = at(k);
            const auto [q, w1] = at(k + 1);
            b.flatQuad(p - across * w0, p + across * w0, q + across * w1, q - across * w1, color, kStd);
            b.flatQuad(p + across * w0, p - across * w0, q - across * w1, q + across * w1, color, kStd);
        }
        rod(b, foot + way * length * 0.98f, foot + way * length * 1.04f, 0.012f, 0.004f, kGilt, 5);
    };
    for (const float a : {-1.35f, 1.35f, -0.92f, 0.92f}) petal(a, 0.46f, 0.090f, vec3(0.62f, 0.20f, 0.19f), 0.010f);
    for (const float a : {-0.50f, 0.50f}) petal(a, 0.52f, 0.105f, vec3(0.72f, 0.33f, 0.29f), 0.020f);
    petal(0.0f, 0.56f, 0.115f, vec3(0.80f, 0.52f, 0.44f), 0.030f);
    for (int i = -2; i <= 2; ++i) b.tube({c + vec3(0.17f * static_cast<float>(i) - 0.085f, -0.30f, 0.02f), c + vec3(0.17f * static_cast<float>(i), -0.265f, 0.025f), c + vec3(0.17f * static_cast<float>(i) + 0.085f, -0.30f, 0.02f)}, {0.012f, 0.014f, 0.012f}, 6, [&](int, int) { return kGilt; }, kStd);
}

void eye(Painter& b, const HullShape& hull, float side) { // so that she sees where she goes
    const auto [p, n] = onSkin(hull, 10.75f, 2.45f, side, -0.03f);
    disc(b, p, n, 0.0f, 0.46f, kInk, kStd, 30);
    disc(b, p + n * 0.012f, n, 0.0f, 0.40f, vec3(0.80f, 0.76f, 0.66f), kStd, 30);
    ring(b, p + n * 0.010f, n, 0.45f, 0.034f, kGilt, 30);
    const vec3 fore = glm::normalize(glm::cross(vec3(0, side, 0), n)), pupil = p + n * 0.024f + (fore.z > 0 ? fore : -fore) * 0.09f - vec3(0, 0.05f, 0);
    disc(b, pupil, n, 0.0f, 0.21f, kInk, kStd, 24);
    disc(b, pupil + n * 0.012f + vec3(0, 0.08f, 0), n, 0.0f, 0.055f, vec3(0.85f), kStd, 12);
}

// Hipped, with a concave sweep and turned-up corners, glazed tiles in rows.
void pavilion(Painter& b) {
    constexpr float kOver = 0.95f, kHigh = 0.95f, kRidge = 0.75f;
    const float zm = 0.5f * (kPavilionAft + kPavilionFore), half = kPavilionHalf + kOver, lengthways = 0.5f * (kPavilionFore - kPavilionAft) + kOver, base = kPoop + kEaves + 0.02f;
    const auto at = [&](int side, float s, float t) { // side 0, 1: port, starboard; 2, 3: fore, aft. t: ridge to eaves
        const float way = side % 2 ? -1.0f : 1.0f;
        const vec3 top = side < 2 ? vec3(0, 0, zm + s * kRidge) : vec3(0, 0, zm + way * kRidge), eave = side < 2 ? vec3(way * half, 0, zm + s * lengthways) : vec3(s * half, 0, zm + way * lengthways);
        const float up = kHigh * std::pow(1.0f - t, 1.55f) + 0.42f * t * t * t * std::pow(std::abs(s), 5.0f);
        return glm::mix(top, eave, t) + vec3(0, base + up, 0);
    };
    constexpr int kAlong = 22, kDown = 8;
    for (int side = 0; side < 4; ++side) {
        const bool flip = side == 1 || side == 2;
        for (int i = 0; i < kAlong; ++i) {
            const float s0 = static_cast<float>(i) / kAlong * 2.0f - 1.0f, s1 = static_cast<float>(i + 1) / kAlong * 2.0f - 1.0f;
            for (int k = 0; k < kDown; ++k) {
                const float t0 = static_cast<float>(k) / kDown, t1 = static_cast<float>(k + 1) / kDown;
                const vec3 p = at(side, s0, t0), q = at(side, s0, t1), r = at(side, s1, t1), u = at(side, s1, t0), down{0, -0.07f, 0};
                const vec3 glaze = kJade * ((i + k) % 2 ? 1.25f : 1.05f);
                if (flip) b.flatQuad(p, q, r, u, glaze, MeshMaterial::Metal), b.flatQuad(p + down, u + down, r + down, q + down, kLacquer * 0.7f, kStd);
                else b.flatQuad(p, u, r, q, glaze, MeshMaterial::Metal), b.flatQuad(p + down, q + down, r + down, u + down, kLacquer * 0.7f, kStd);
            }
            std::vector<vec3> row; // round tiles over the joints
            for (int k = 0; k <= kDown; ++k) row.push_back(at(side, s0, static_cast<float>(k) / kDown) + vec3(0, 0.025f, 0));
            if (i > 0) {
                b.tube(row, std::vector<float>(row.size(), 0.036f), 6, [&](int, int k) { return kJadeLight * (k % 2 ? 0.75f : 0.95f); }, MeshMaterial::Metal);
                disc(b, row.back(), side < 2 ? vec3(side ? -1 : 1, 0, 0) : vec3(0, 0, side == 3 ? -1 : 1), 0.0f, 0.052f, kGilt, kStd, 10);
            }
        }
        std::vector<vec3> edge; // gilded eaves
        for (int i = 0; i <= 2 * kAlong; ++i) edge.push_back(at(side, static_cast<float>(i) / kAlong - 1.0f, 1.0f) - vec3(0, 0.045f, 0));
        b.tube(edge, std::vector<float>(edge.size(), 0.048f), 7, [&](int, int) { return kGilt; }, kStd);
    }
    for (const float sx : {1.0f, -1.0f})
        for (const float sz : {1.0f, -1.0f}) { // hips end in a curl, with a bell
            std::vector<vec3> hip;
            for (int k = 0; k <= kDown; ++k) hip.push_back(at(sx > 0 ? 0 : 1, sz, static_cast<float>(k) / kDown) + vec3(0, 0.05f, 0));
            const vec3 tip = hip.back();
            hip.push_back(tip + vec3(sx * 0.16f, 0.13f, sz * 0.16f));
            hip.push_back(tip + vec3(sx * 0.22f, 0.32f, sz * 0.22f));
            std::vector<float> r(hip.size(), 0.065f);
            r.back() = 0.02f;
            b.tube(hip, r, 8, [&](int, int) { return kGilt; }, kStd);
            rod(b, tip, tip - vec3(0, 0.22f, 0), 0.006f, 0.006f, kInk * 2.0f, 4);
            lathe(b, tip - vec3(0, 0.34f, 0), {{0.055f, 0.0f}, {0.045f, 0.05f}, {0.030f, 0.10f}, {0.0f, 0.12f}}, kGilt, 10);
        }
    const float top = base + kHigh; // the ridge, with a fish at either end and a pearl between
    b.box({0, top + 0.06f, zm}, {0.07f, 0.11f, kRidge + 0.06f}, kGilt, kStd);
    for (const float s : {1.0f, -1.0f}) b.tube({{0, top + 0.10f, zm + s * (kRidge - 0.05f)}, {0, top + 0.26f, zm + s * (kRidge + 0.12f)}, {0, top + 0.48f, zm + s * (kRidge + 0.02f)}, {0, top + 0.60f, zm + s * (kRidge - 0.20f)}}, {0.11f, 0.10f, 0.06f, 0.015f}, 8, [&](int, int) { return kJadeLight; }, kStd);
    lathe(b, {0, top + 0.16f, zm}, {{0.09f, 0.0f}, {0.05f, 0.05f}, {0.03f, 0.10f}}, kGilt, 10);
    ball(b, {0, top + 0.36f, zm}, vec3(0.12f), kLacquer * 1.5f, 2);

    // Posts on stone feet, beams with brackets, a lattice below the eaves
    const std::array<vec3, 4> feet{vec3(kPavilionHalf, kPoop, kPavilionAft), vec3(kPavilionHalf, kPoop, kPavilionFore), vec3(-kPavilionHalf, kPoop, kPavilionFore), vec3(-kPavilionHalf, kPoop, kPavilionAft)};
    for (size_t i = 0; i < 4; ++i) {
        const vec3 foot = feet[i], next = feet[(i + 1) % 4], along = glm::normalize(next - foot), up{0, 1, 0};
        lathe(b, foot, {{0.15f, 0.0f}, {0.16f, 0.06f}, {0.11f, 0.12f}}, kLime, 12);
        rod(b, foot, foot + vec3(0, kEaves, 0), 0.085f, 0.080f, kLacquer, 12);
        for (const float y : {0.16f, kEaves - 0.42f}) rod(b, foot + vec3(0, y, 0), foot + vec3(0, y + 0.05f, 0), 0.10f, 0.10f, kGilt, 12);
        const float length = glm::length(next - foot);
        const vec3 middle = 0.5f * (foot + next);
        for (const float y : {kEaves - 0.04f, kEaves - 0.38f}) b.box(middle + vec3(0, y, 0), glm::abs(along) * 0.5f * length + (vec3(1.0f) - glm::abs(along)) * vec3(0.05f, 0.045f, 0.05f), kDeepRed * 1.4f, kStd);
        const int panels = static_cast<int>(std::round(length / 0.58f));
        for (int k = 0; k < panels; ++k) lattice(b, foot + along * (length * (static_cast<float>(k) + 0.5f) / static_cast<float>(panels)) + up * (kEaves - 0.21f), along * (0.5f * length / static_cast<float>(panels) - 0.03f), up * 0.115f, kGilt, 0.011f);
        for (const vec3 way : {along, -glm::normalize(foot - feet[(i + 3) % 4])}) b.flatTri(foot + up * (kEaves - 0.40f) + way * 0.08f, foot + up * (kEaves - 0.40f) + way * 0.50f, foot + up * (kEaves - 0.80f) + way * 0.08f, kJadeLight, kStd), b.flatTri(foot + up * (kEaves - 0.40f) + way * 0.08f, foot + up * (kEaves - 0.80f) + way * 0.08f, foot + up * (kEaves - 0.40f) + way * 0.50f, kJadeLight, kStd);
    }
}

void cabinFront(Painter& b, const HullShape& hull) { // the bulkhead with the moon door
    const float z = kCabin, wide = hull.halfWidth(z - 0.01f, kPoop - 0.05f) - 0.06f, middle = kMain + kMoonDoor - 0.02f, top = kPoop - 0.02f;
    constexpr int kSteps = 72;
    const auto foot = [&](float x) { // of the wall, where the hull curves in
        const HullSection s = hull.at(z);
        return std::max(kMain - 0.02f, s.keel + (s.rim - s.keel) * std::pow(std::min((std::abs(x) + 0.06f) / s.halfBeam, 1.0f), 1.0f / hull.fullness));
    };
    for (int i = 0; i < kSteps; ++i) {
        const float x0 = glm::mix(-wide, wide, static_cast<float>(i) / kSteps), x1 = glm::mix(-wide, wide, static_cast<float>(i + 1) / kSteps);
        const auto open = [&](float x) { return std::abs(x) < kMoonDoor ? std::sqrt(kMoonDoor * kMoonDoor - x * x) : 0.0f; };
        const float o0 = open(x0), o1 = open(x1);
        const auto piece = [&](float a0, float a1, float c0, float c1) { // from a to c, at x0 and x1
            if (c0 - a0 < 1e-3f && c1 - a1 < 1e-3f) return;
            for (const float face : {1.0f, -1.0f}) {
                const float zz = z + face * kWallHalf;
                const vec3 color = (face > 0 ? kLacquer * 0.92f : kPaper * 0.78f) * (i / 3 % 2 ? 1.0f : 0.94f);
                if (face > 0) b.flatQuad({x0, a0, zz}, {x1, a1, zz}, {x1, c1, zz}, {x0, c0, zz}, color, kStd);
                else b.flatQuad({x0, a0, zz}, {x0, c0, zz}, {x1, c1, zz}, {x1, a1, zz}, color, kStd);
            }
        };
        if (o0 + o1 > 0.0f) piece(kMain - 0.02f, kMain - 0.02f, middle - o0, middle - o1), piece(middle + o0, middle + o1, top, top);
        else piece(std::min(foot(x0), top), std::min(foot(x1), top), top, top);
    }
    for (int k = 0; k < 40; ++k) { // its reveal
        const float a0 = 2.0f * kPi * static_cast<float>(k) / 40.0f, a1 = 2.0f * kPi * static_cast<float>(k + 1) / 40.0f;
        const auto rim = [&](float a, float d) { return vec3(std::cos(a) * kMoonDoor, middle + std::sin(a) * kMoonDoor, z + d); };
        b.flatQuad(rim(a0, -kWallHalf), rim(a0, kWallHalf), rim(a1, kWallHalf), rim(a1, -kWallHalf), kGilt * 0.8f, kStd);
    }
    for (const float face : {1.0f, -1.0f}) {
        ring(b, {0, middle, z + face * kWallHalf}, {0, 0, 1}, kMoonDoor + 0.05f, 0.075f, kGilt, 44);
        ring(b, {0, middle, z + face * kWallHalf}, {0, 0, 1}, kMoonDoor + 0.17f, 0.030f, kJadeLight, 44);
        b.box({0, kMain + 0.06f, z + face * 0.075f}, {hull.halfWidth(z, kMain) - 0.10f, 0.08f, 0.02f}, kDeepRed, kStd);
        b.box({0, top - 0.08f, z + face * 0.085f}, {wide, 0.075f, 0.03f}, kDeepRed * 1.3f, kStd);
        for (const float side : {1.0f, -1.0f}) { // paper windows, lit from within
            const vec3 c{side * 1.74f, kMain + 1.32f, z + face * 0.085f};
            b.box(c, {0.40f, 0.56f, 0.012f}, {0.95f, 0.74f, 0.44f}, MeshMaterial::Lamp);
            lattice(b, c + vec3(0, 0, face * 0.025f), {0.40f, 0, 0}, {0, 0.56f, 0}, kDeepRed * 1.2f, 0.022f);
        }
    }
    // A name board over the door, with clouds in gold
    b.box({0, kPoop - 0.14f, z + 0.12f}, {0.72f, 0.13f, 0.03f}, kInk, kStd);
    for (int i = -2; i <= 2; ++i) ring(b, {0.25f * static_cast<float>(i), kPoop - 0.14f, z + 0.155f}, {0, 0, 1}, i % 2 ? 0.055f : 0.075f, 0.014f, kGilt, 14);
}

} // namespace

void meshJunkHull(MeshBuilder& builder) {
    Painter b(builder, paint());
    static const BoatType type = junk();
    const HullShape& hull = type.hull;
    ShellStyle style;
    style.rings = kRings;
    style.levels = {0.42f, 0.78f, 1.14f, 1.5f, 1.86f, 2.22f, 2.6f, 2.98f, 3.36f, 3.62f, 3.82f, 4.3f, 4.8f, 9.0f};
    style.bottom = kLime;
    style.rail = kDeepRed * 1.5f;
    style.transom = false;
    style.stem = false;
    style.seams = true;
    style.side = [&](int, float y, float z) {
        if (z < kCabin + 0.1f && y > 3.62f) return y < 3.82f ? kGilt : kLacquer;
        if (z < kCabin + 0.1f && y > 1.86f) return kDeepRed * 1.35f;
        if (z > kForeStep && y > 2.98f) return kLacquer;
        return y < 0.42f ? kInk * 1.6f : kTeak * (y < 1.5f ? 0.95f : 1.12f);
    };
    style.lining = lining;
    style.beams = kDeepRed * 1.6f, style.frames = kTeak * 0.9f, style.keel = kInk * 1.5f;
    style.deck = [&](const DeckLevel& d, float, float z, vec3 plank) {
        if (d.y == kMain && z < kCabin) return plank * vec3(0.62f, 0.38f, 0.28f); // polished
        if (d.y == kLower) return plank * vec3(0.74f, 0.62f, 0.52f);
        return plank * vec3(0.95f, 0.80f, 0.66f);
    };
    style.ceiling = [&](const DeckLevel& d, float) { return d.y == kPoop ? kPaper * 0.72f : kTeakPale * 0.9f; };
    const uint32_t shell = b.indexCount();
    hullShell(b, hull, plan().decks, plan().gates, style);
    cutPortholes(b, hull, shell, kMoons);
    cutPortholes(b, hull, shell, kPorts);
    b.grainWood(shell, {1.0f, 1.0f, 3.0f});
    const uint32_t rest = b.indexCount();
    portholes(b, hull, kMoons, kGilt, kLacquer * 1.4f, true);
    portholes(b, hull, kPorts, kGilt * 0.8f, kTeakPale, false);
    sternPicture(b, hull);
    bow(b, hull);

    // Wales and gold lines
    for (const auto& [z0, z1] : {std::pair(-12.55f, -4.96f), std::pair(-4.34f, -2.26f), std::pair(-1.04f, 12.85f)}) {
        wale(b, hull, kRings, z0, z1, underRail(hull, 0.30f), 0.055f, kGilt);
        if (z0 < -5.0f) wale(b, hull, kRings, z0, z1, underRail(hull, 0.62f), 0.035f, kJadeLight);
    }
    for (const float y : {0.78f, 1.14f}) wale(b, hull, kRings, -12.3f, 9.9f, [y](float) { return y; }, 0.075f, kTeak * 0.75f);
    for (const float side : {1.0f, -1.0f}) {
        eye(b, hull, side);
        for (int i = 0; i < 9; ++i) { // gilded clouds along the raised stern
            const float z = -12.0f + 0.80f * static_cast<float>(i);
            const auto [p, n] = onSkin(hull, z, 4.24f, side, -0.02f);
            ring(b, p, n, i % 2 ? 0.13f : 0.18f, 0.026f, kGilt, 16);
            ring(b, p, n, i % 2 ? 0.05f : 0.08f, 0.020f, kGilt, 12);
        }
        for (const float z : {-3.4f, 1.9f, 4.4f, 6.8f}) { // shields of rope against piers
            const HullSection s = hull.at(z);
            const vec3 c{side * (s.halfBeam + 0.10f), s.rim - 0.85f, z};
            for (const float r : {0.24f, 0.16f, 0.08f}) ring(b, c, {1, 0, 0}, r, 0.042f, kRope * (r > 0.2f ? 0.7f : 0.9f), 16);
            rod(b, {side * s.halfBeam, s.rim + 0.05f, z}, c + vec3(0, 0.24f, 0), 0.012f, 0.012f, kRope * 0.7f, 4);
        }
    }
    ladderRungs(b, type, kTeakPale);

    walls(b, hull, plan(), {.color = [&](const Wall& w, vec3 p, float) {
        if (p.y > kMain) return kTeakPale;
        if (w.at >= kHold) return p.y < kLower + 0.85f ? kTeak : kTeakPale * 0.9f;
        return p.y < kLower + 0.85f ? kTeak * 1.1f : kPaper * 0.68f;
    }, .trim = kDeepRed * 1.6f}, [](const Wall& w) { return w.at != kCabin && w.at != kForeStep; });
    b.box({0, 0.5f * (kMain + kFore), kForeStep}, {hull.halfWidth(kForeStep + 0.05f, kMain) - 0.05f, 0.5f * (kFore - kMain), 0.05f}, kDeepRed * 1.5f, kStd);
    cabinFront(b, hull);
    stairs(b, plan(), kDeepRed * 1.4f, kTeakPale * 1.15f);
    for (const Rail& r : plan().rails) {
        const vec3 up{0, kRailHeight, 0}, along = r.to - r.from, dir = glm::normalize(along);
        const float length = glm::length(along);
        rod(b, r.from + up, r.to + up, 0.045f, 0.045f, kLacquer, 8);
        rod(b, r.from + 0.13f * up, r.to + 0.13f * up, 0.028f, 0.028f, kLacquer, 6);
        const int panels = std::max(static_cast<int>(std::round(length / 0.62f)), 1);
        for (int i = 0; i <= panels; ++i) {
            const vec3 p = r.from + along * (static_cast<float>(i) / static_cast<float>(panels));
            rod(b, p, p + up * 1.08f, 0.034f, 0.034f, kLacquer, 8);
            ball(b, p + up * 1.14f, vec3(0.055f), kGilt, 1);
            if (i < panels) lattice(b, p + along * (0.5f / static_cast<float>(panels)) + 0.55f * up, dir * (0.5f * length / static_cast<float>(panels) - 0.05f), up * 0.35f, kJadeLight, 0.013f);
        }
    }
    pavilion(b);

    // Hatch of the hold: a coaming under a cover of matting
    b.box({0, kMain + 0.13f, 5.15f}, {1.25f, 0.13f, 0.95f}, kTeak, kStd);
    for (int i = 0; i < 9; ++i) b.box({0, kMain + 0.285f + (i % 2 ? 0.0f : 0.01f), 5.15f - 0.95f + 0.2111f * (static_cast<float>(i) + 0.5f)}, {1.29f, 0.025f, 0.100f}, vec3(0.50f, 0.37f, 0.18f) * (i % 2 ? 0.88f : 1.0f), kStd);
    for (const float x : {-0.8f, 0.8f}) rod(b, {x, kMain + 0.32f, 4.18f}, {x, kMain + 0.32f, 6.12f}, 0.022f, 0.022f, kRope * 0.8f, 6);

    // Masts, bare poles with red heads; the foremast leans forward
    mast(b, {0, kLower, kMainMast}, {0, 18.4f, kMainMast}, 0.25f, kTeakPale, kDeepRed * 1.4f);
    mast(b, {0, kFore, kForeMast}, {0, 13.5f, kForeMast + 0.55f}, 0.19f, kTeakPale, kDeepRed * 1.4f);
    mast(b, {0, kPoop, kMizzen}, {0, 12.8f, kMizzen - 0.25f}, 0.15f, kTeakPale, kDeepRed * 1.4f);
    for (const vec3 head : {vec3(0, 18.4f, kMainMast), vec3(0, 13.5f, kForeMast + 0.55f), vec3(0, 12.8f, kMizzen - 0.25f)}) {
        ball(b, head + vec3(0, 0.08f, 0), vec3(0.15f), kGilt, 2);
        rod(b, head - vec3(0, 0.9f, 0), head, 0.13f, 0.12f, kLacquer, 10);
    }
    for (const CrowsNest& nest : type.nests) crowsNest(b, hull, nest, kTeakPale, kLacquer, kRope * 0.55f);
    for (const float side : {1.0f, -1.0f}) rod(b, {side * 1.9f, 4.8f, 12.8f}, {0, 12.6f, kForeMast + 0.52f}, 0.018f, 0.018f, kRope * 0.5f, 5);

    for (const vec3& l : type.lanterns) {
        const bool atStern = l.z < -12.5f;
        paperLantern(b, l, atStern ? 0.34f : 0.21f, atStern ? vec3(1.0f, 0.42f, 0.12f) : vec3(0.95f, 0.17f, 0.07f));
        if (atStern) b.tube({{0, 6.0f, l.z + 0.10f}, {0, 7.2f, l.z + 0.20f}, {0, 7.50f, l.z + 0.10f}, {0, 7.36f, l.z}}, {0.045f, 0.04f, 0.03f, 0.02f}, 8, [&](int, int) { return kGilt; }, kStd);
        else if (l.z > kCabin) rod(b, l + vec3(0, 0.28f, 0), {l.x, l.y + 0.34f, kCabin}, 0.018f, 0.018f, kGilt, 6);
        else rod(b, l + vec3(0, 0.24f, 0), l + vec3(0, 0.62f, 0), 0.008f, 0.008f, kInk * 2.0f, 4);
    }
    // Wheel stand, cathead
    b.box({0, kPoop + 0.45f, kWheelZ + 0.02f}, {0.14f, 0.45f, 0.11f}, kLacquer, kStd);
    b.box({0, kPoop + 0.05f, kWheelZ}, {0.34f, 0.05f, 0.24f}, kDeepRed, kStd);
    rod(b, {0, kPoop + 1.05f, kWheelZ - 0.05f}, {0, kPoop + 1.05f, kWheelZ + 0.20f}, 0.07f, 0.07f, kGilt, 10);
    b.box(type.hawse + vec3(-0.12f, 1.05f, 0.0f), {0.10f, 0.10f, 0.10f}, kTeak, kStd);
    b.grainWood(rest);
}

void meshJunkInterior(MeshBuilder& builder) {
    Painter b(builder, paint());
    static const BoatType type = junk();
    const HullShape& hull = type.hull;
    const uint32_t first = b.indexCount();
    for (const CabinLight& l : type.cabinLights) { // paper lanterns, always lit
        const float ceiling = (l.position.y > kMain ? kPoop : kMain) - kSlab;
        const vec3 color = l.position.y > kMain ? vec3(0.20f, 0.040f, 0.014f) : vec3(0.17f, 0.085f, 0.030f);
        b.sphere(l.position, {0.17f, 0.14f, 0.17f}, 3, [&](vec3 d) { return color * (static_cast<int>(std::floor((std::atan2(d.x, d.z) / kPi + 1.0f) * 7.0f)) % 2 ? 1.0f : 0.78f); }, MeshMaterial::Flame);
        for (const float s : {1.0f, -1.0f}) rod(b, l.position + vec3(0, s * 0.125f, 0), l.position + vec3(0, s * 0.165f, 0), 0.07f, 0.065f, kGilt, 10);
        rod(b, l.position + vec3(0, 0.16f, 0), {l.position.x, ceiling, l.position.z}, 0.007f, 0.007f, kInk * 2.0f, 4);
        b.cone(l.position - vec3(0, 0.30f, 0), l.position - vec3(0, 0.17f, 0), 0.025f, 6, kLacquer * 1.2f, kStd);
    }
    // Red columns with gilded rings, beams between them, a lattice under the beams
    for (const float z : {-9.0f, -6.0f}) {
        for (const float side : {1.0f, -1.0f}) {
            const float x = side * (hull.halfWidth(z, kMain + 1.0f) - 0.30f);
            rod(b, {x, kMain, z}, {x, kPoop - kSlab, z}, 0.075f, 0.075f, kLacquer, 12);
            for (const float y : {kMain + 0.05f, kPoop - kSlab - 0.30f}) rod(b, {x, y, z}, {x, y + 0.05f, z}, 0.095f, 0.095f, kGilt, 12);
            lattice(b, {x - side * 0.36f, kPoop - kSlab - 0.24f, z}, {0.28f, 0, 0}, {0, 0.11f, 0}, kGilt, 0.012f);
        }
        const float wide = hull.halfWidth(z, kPoop - 0.3f) - 0.15f;
        b.box({0, kPoop - kSlab - 0.07f, z}, {wide, 0.07f, 0.06f}, kLacquer, kStd);
    }
    // The back of the companionway is painted like the stern: the sun over the waves
    {
        const Stairs& steps = plan().stairs[0];
        const float z = steps.zTop - 0.012f, low = kLower + 0.10f, high = kMain - 0.42f, half = steps.halfWidth - 0.10f, middle = 0.5f * (low + high);
        for (const float side : {1.0f, -1.0f}) rod(b, {side * half, low, z}, {side * half, high, z}, 0.020f, 0.020f, kGilt, 6);
        for (const float y : {low, high}) rod(b, {-half, y, z}, {half, y, z}, 0.020f, 0.020f, kGilt, 6);
        disc(b, {0, middle + 0.22f, z}, {0, 0, -1}, 0.0f, 0.25f, kGilt * 1.15f, kStd, 28);
        ring(b, {0, middle + 0.22f, z}, {0, 0, 1}, 0.30f, 0.012f, kGilt, 28);
        waves(b, z - 0.01f, -1.0f, half - 0.02f, middle - 0.10f, 0.19f, kBlue * 1.6f, kPaper);
        for (const float side : {1.0f, -1.0f})
            for (const auto& [x, y, r] : {std::tuple(0.24f, 0.70f, 0.06f), std::tuple(0.32f, 0.72f, 0.08f)}) disc(b, {side * x, middle + y, z - 0.004f * r / 0.06f}, {0, 0, -1}, 0.0f, r, kPaper, kStd, 14);
    }
    // Hanging scrolls: mountains in the mist, a branch in blossom
    const auto scroll = [&](vec3 c, vec3 across, int picture) {
        const vec3 up{0, 1, 0}, out = glm::cross(across, up);
        const auto flat = [&](float x, float y, float w, float h, float lift, vec3 color) { b.box(c + across * x + up * y + out * lift, {w, h, 0.004f}, color, kStd, across, up); };
        flat(0, 0, 0.26f, 0.60f, 0.0f, kJade * 1.4f);
        flat(0, 0, 0.21f, 0.46f, 0.006f, kPaper * 1.1f);
        for (const float y : {-0.61f, 0.61f}) rod(b, c + up * y - across * 0.31f, c + up * y + across * 0.31f, 0.020f, 0.020f, kDeepRed, 7);
        const auto tri = [&](glm::vec2 p, glm::vec2 q, glm::vec2 r, vec3 color, float lift) { const auto at = [&](glm::vec2 v) { return c + across * v.x + up * v.y + out * lift; }; b.flatTri(at(p), at(q), at(r), color, kStd); b.flatTri(at(p), at(r), at(q), color, kStd); };
        if (picture == 0) {
            tri({-0.19f, -0.20f}, {0.03f, -0.20f}, {-0.07f, 0.17f}, vec3(0.22f, 0.27f, 0.27f), 0.014f);
            tri({-0.06f, -0.22f}, {0.19f, -0.22f}, {0.08f, 0.06f}, vec3(0.10f, 0.14f, 0.14f), 0.018f);
            disc(b, c + across * 0.09f + up * 0.27f + out * 0.014f, out, 0.0f, 0.050f, kLacquer * 1.3f, kStd, 16);
        } else {
            for (const auto& [p, q] : std::initializer_list<std::pair<glm::vec2, glm::vec2>>{{{-0.18f, -0.38f}, {-0.02f, -0.05f}}, {{-0.02f, -0.05f}, {0.14f, 0.12f}}, {{-0.02f, -0.05f}, {-0.09f, 0.26f}}}) rod(b, c + across * p.x + up * p.y + out * 0.012f, c + across * q.x + up * q.y + out * 0.012f, 0.010f, 0.005f, kInk * 2.0f, 5);
            for (const glm::vec2 p : {glm::vec2(0.14f, 0.12f), {0.06f, 0.04f}, {-0.09f, 0.26f}, {-0.06f, 0.10f}, {0.02f, 0.02f}, {-0.12f, 0.18f}}) disc(b, c + across * p.x + up * p.y + out * 0.024f, out, 0.0f, 0.028f, vec3(0.70f, 0.20f, 0.20f), kStd, 8);
        }
    };
    scroll({-0.55f, 0.35f, kCrew + kWallHalf + 0.03f}, {1, 0, 0}, 0);
    for (const float side : {1.0f, -1.0f}) scroll({side * 2.15f, kMain + 1.42f, kStern - 0.20f}, {1, 0, 0}, side > 0 ? 1 : 0);
    for (const float x : {0.55f, 1.35f}) scroll({x, 0.30f, kHold - kWallHalf - 0.03f}, {-1, 0, 0}, x < 1.0f ? 1 : 0);
    // Shelf with vases in blue and white
    for (const float x : {-1.9f, 1.7f}) {
        b.box({x, 0.15f, kHold - 0.20f}, {0.36f, 0.018f, 0.12f}, kLacquer, kStd);
        for (int i = 0; i < 3; ++i) {
            const vec3 p{x - 0.23f + 0.23f * static_cast<float>(i), 0.168f, kHold - 0.20f};
            lathe(b, p, {{0.035f, 0.0f}, {0.070f, 0.06f}, {0.060f, 0.13f}, {0.024f, 0.17f}, {0.034f, 0.21f}}, i % 2 ? kBlue * 1.6f : vec3(0.72f, 0.72f, 0.68f), 14);
            ring(b, p + vec3(0, 0.075f, 0), {0, 1, 0}, 0.069f, 0.006f, i % 2 ? vec3(0.7f) : kBlue * 1.6f, 14);
        }
    }
    // Woks over the stove, garlic and peppers
    rod(b, {-1.35f, 0.92f, -4.9f}, {-1.35f, 0.92f, -1.9f}, 0.016f, 0.016f, kTeakPale);
    for (int i = 0; i < 5; ++i) {
        const float z = -4.6f + 0.6f * static_cast<float>(i);
        rod(b, {-1.35f, 0.92f, z}, {-1.35f, 0.80f, z}, 0.006f, 0.006f, kInk * 2.0f, 4);
        if (i % 2 == 0) b.sphere({-1.35f, 0.66f, z}, {0.045f, 0.14f, 0.14f}, 2, [](vec3) { return kIron * 1.8f; }, kStd);
        else for (int k = 0; k < 6; ++k) ball(b, vec3(-1.35f, 0.79f - 0.045f * static_cast<float>(k), z) + aroundY(2.2f * static_cast<float>(k), 0.028f), {0.020f, 0.040f, 0.020f}, i == 1 ? kLacquer * 1.7f : kLeaf * 1.6f, 1);
    }
    b.grainWood(first);
}

void meshJunkRudder(MeshBuilder& builder) { // hinge at the origin; deep, and pierced so that it turns easily
    Painter b(builder, paint());
    const std::array<vec3, 2> shade{kTeak * 1.05f, kTeak * 0.92f};
    for (int i = 0; i < 6; ++i) { // planks side by side
        const float z = -0.14f - 0.27f * static_cast<float>(i), low = -1.95f + 0.05f * static_cast<float>(i), high = i < 2 ? 2.1f : 1.15f - 0.16f * static_cast<float>(i);
        b.box({0, 0.5f * (low + high), z}, {0.060f, 0.5f * (high - low), 0.130f}, shade[static_cast<size_t>(i % 2)], kStd);
    }
    for (const float y : {-1.45f, -0.55f, 0.35f}) b.box({0, y, -0.80f}, {0.080f, 0.060f, 0.82f}, kDeepRed * 1.4f, kStd);
    for (int row = 0; row < 2; ++row)
        for (int i = 0; i < 4; ++i)
            for (const float side : {1.0f, -1.0f}) { // diamond holes
                const vec3 c{side * 0.063f, -1.0f + 0.9f * static_cast<float>(row), -0.32f - 0.33f * static_cast<float>(i)};
                const vec3 u{0, 0.17f, 0}, v{0, 0, 0.10f};
                if (side > 0) b.flatQuad(c - u, c - v, c + u, c + v, kInk * 0.5f, kStd);
                else b.flatQuad(c - u, c + v, c + u, c - v, kInk * 0.5f, kStd);
            }
    rod(b, {0, 1.9f, -0.16f}, {0, 2.6f, -0.16f}, 0.09f, 0.08f, kLacquer, 9);
    b.grainWood(0);
}

// --- The sail: battens that fan out from the boom, each panel of cloth a little full. +X runs aft,
// y = 0 is the boom, and part of it stands before the mast.
namespace {

constexpr int kBattens = 7;
constexpr float kAfter = 5.3f, kBefore = 1.9f;

float scallopAt(float f) { return std::sin(kPi * (f * kBattens - std::floor(f * kBattens))); } // the edges are cut hollow between the battens
float aftAt(float f) { return kAfter + 0.55f * std::sin(kPi * f) - 1.45f * f * f - 0.20f * scallopAt(f); }
float foreAt(float f) { return kBefore - 0.75f * f * f - 0.06f * scallopAt(f); }
float riseAt(float x, float f) { return 0.14f + 8.25f * f + x * 0.60f * std::pow(f, 1.5f); }
float heightAt(float x, float y) { // the f where the cloth is at (x, y)
    float low = 0.0f, high = 1.0f;
    for (int i = 0; i < 16; ++i) (riseAt(x, 0.5f * (low + high)) < y ? low : high) = 0.5f * (low + high);
    return low;
}
vec3 clothAt(float s, float f) { // s: 0 luff .. 1 leech, f: 0 boom .. 1 yard
    const float scallop = scallopAt(f), x = glm::mix(-foreAt(f), aftAt(f), s);
    return {x, riseAt(x, f), 0.50f * std::sin(kPi * std::pow(s, 0.8f)) * (0.5f + 0.5f * std::sin(kPi * std::min(f + 0.15f, 1.0f))) + 0.16f * scallop * std::sin(kPi * s)};
}

} // namespace

void meshJunkSail(MeshBuilder& builder) {
    Painter b(builder, paint());
    constexpr int kX = 18, kRows = 5 * kBattens;
    const auto normal = [](float s, float f) { return glm::cross(clothAt(s + 0.02f, f) - clothAt(s - 0.02f, f), clothAt(s, f + 0.01f) - clothAt(s, f - 0.01f)); };
    for (int j = 0; j < kRows; ++j) {
        const float f0 = static_cast<float>(j) / kRows, f1 = static_cast<float>(j + 1) / kRows;
        const vec3 cloth = kSaffron * (j / 5 % 2 ? 1.0f : 0.90f);
        std::vector<uint32_t> id;
        for (int i = 0; i <= kX; ++i)
            for (const float f : {f0, f1}) { const float s = static_cast<float>(i) / kX; id.push_back(b.vertex(clothAt(s, f), normal(s, std::clamp(f, 0.011f, 0.989f)), cloth * (i % 3 == 0 ? 0.95f : 1.0f), MeshMaterial::Sail, 0.25f * s)); }
        for (size_t i = 0; i < kX; ++i) b.quad(id[2 * i], id[2 * i + 2], id[2 * i + 3], id[2 * i + 1]);
    }
    for (int k = 0; k <= kBattens; ++k) {
        const float f = static_cast<float>(k) / kBattens;
        std::vector<vec3> bar;
        for (int i = 0; i <= 12; ++i) bar.push_back(clothAt(static_cast<float>(i) / 12.0f * 1.03f - 0.015f, std::min(f, 0.9999f)));
        b.tube(bar, std::vector<float>(bar.size(), k == kBattens ? 0.095f : 0.050f), 7, [&](int i, int) { return i == 12 || i == 0 ? kGilt : kDeepRed * 1.35f; }, MeshMaterial::Sail);
        if (k == 0) continue;
        const vec3 from = clothAt(1.0f, std::min(f, 0.9999f)), to{4.95f, 0.02f, 0.0f}; // sheets, one from each batten
        b.flatQuad(from + vec3(0, 0.014f, 0), from - vec3(0, 0.014f, 0), to - vec3(0.014f, 0, 0), to + vec3(0.014f, 0, 0), kRope * 0.75f, MeshMaterial::Sail);
    }
    // A red sun with a ring round it, painted on both sides
    for (const float lift : {0.05f, -0.05f}) {
        const auto spot = [&](float r, float a, vec3 color) {
            const float x = 1.95f + 1.12f * r * std::cos(a), y = 5.35f + 1.12f * r * std::sin(a);
            const float f = heightAt(x, y), s = std::clamp((x + foreAt(f)) / (foreAt(f) + aftAt(f)), 0.0f, 1.0f);
            return b.vertex(clothAt(s, f) + vec3(0, 0, lift), normal(s, f), color, MeshMaterial::Sail, 0.25f * s);
        };
        constexpr int kTurn = 44;
        for (int i = 0; i < kTurn; ++i) {
            const float a0 = 2.0f * kPi * static_cast<float>(i) / kTurn, a1 = 2.0f * kPi * static_cast<float>(i + 1) / kTurn;
            for (const auto& [r0, r1] : {std::pair(0.0f, 0.2f), std::pair(0.2f, 0.4f), std::pair(0.4f, 0.6f), std::pair(0.6f, 0.8f), std::pair(0.8f, 1.0f), std::pair(1.12f, 1.2f)}) b.quad(spot(r0, a0, kLacquer), spot(r1, a0, kLacquer), spot(r1, a1, kLacquer), spot(r0, a1, kLacquer));
        }
    }
}

void meshJunkBoom(MeshBuilder& builder) {
    Painter b(builder, paint());
    rod(b, {-2.05f, 0, 0}, {5.55f, 0, 0}, 0.095f, 0.085f, kTeakPale, 10);
    for (const float x : {-2.08f, 5.58f}) ball(b, {x, 0, 0}, vec3(0.11f), kGilt, 2);
    ring(b, {0, 0.03f, 0}, {0, 1, 0}, 0.33f, 0.035f, kRope * 0.7f, 18);
    b.grainWood(0);
}

void meshJunkFurled(MeshBuilder& builder) { // the battens lie on each other with the cloth folded between; squeezed as the sail goes up
    Painter b(builder, paint());
    for (int k = 0; k <= kBattens; ++k) {
        const float y = 0.13f + 0.135f * static_cast<float>(k), f = static_cast<float>(k) / kBattens;
        const float fore = -kBefore + 0.75f * f * f, aft = kAfter - 0.9f * f * f;
        b.tube({{fore, y, 0}, {0.5f * (fore + aft), y + 0.01f, 0}, {aft, y, 0}}, {0.055f, 0.055f, 0.055f}, 7, [&](int, int) { return kDeepRed * 1.35f; }, MeshMaterial::Sail);
        if (k == kBattens) continue;
        for (int i = 0; i < 12; ++i) {
            const float t = (static_cast<float>(i) + 0.5f) / 12.0f, half = 0.5f * (aft - fore) / 12.0f;
            b.box({glm::mix(fore, aft, t), y + 0.068f, 0.0f}, {half * 1.01f, 0.045f, 0.13f + 0.035f * std::sin(static_cast<float>(3 * i + 5 * k))}, kSaffron * (i % 2 ? 0.92f : 1.04f) * (k % 2 ? 0.9f : 1.0f), MeshMaterial::Sail);
        }
    }
    for (const float x : {-1.0f, 0.9f, 2.7f, 4.3f}) b.box({x, 0.60f, 0}, {0.022f, 0.54f, 0.185f}, kRope * 0.9f, MeshMaterial::Sail);
}

void meshJunkPennant(MeshBuilder& b) { // swallow-tailed, streams along +Z
    constexpr int kSteps = 16;
    std::vector<uint32_t> id;
    for (int i = 0; i <= kSteps; ++i) {
        const float t = static_cast<float>(i) / kSteps, z = 0.05f + 2.4f * t, half = 0.34f * (1.0f - 0.25f * t);
        const auto at = [&](float y, float back, vec3 color) { id.push_back(b.vertex({0, y - 0.08f * t * t, z - back * t * t}, {1, 0, 0}, color, MeshMaterial::FishBody, 1.3f * t)); };
        at(half, 0.0f, kGilt), at(half * 0.70f, 0.18f, kGilt), at(half * 0.70f, 0.18f, kLacquer * 1.3f), at(0.0f, 0.75f, kLacquer * 1.3f);
        at(0.0f, 0.75f, kLacquer * 1.3f), at(-half * 0.70f, 0.18f, kLacquer * 1.3f), at(-half * 0.70f, 0.18f, kGilt), at(-half, 0.0f, kGilt);
    }
    for (size_t i = 0; i < kSteps; ++i)
        for (const size_t k : {0u, 2u, 4u, 6u}) b.quad(id[8 * i + k], id[8 * i + k + 1], id[8 * i + 8 + k + 1], id[8 * i + 8 + k]);
}

} // namespace ocean
