#include "engine/boats/Tender.hpp"
#include "engine/boats/types/RoyalClipperLayout.hpp"
#include "engine/world/meshes/Meshes.hpp"
#include "engine/world/meshes/PlanParts.hpp"

#include <span>

namespace ocean {

using namespace plan_parts;
using namespace royal_clipper_layout;

namespace {

constexpr MeshMaterial kSteelwork = MeshMaterial::Metal;
constexpr int kRings = 160;
const vec3 kHullWhite{0.84f, 0.84f, 0.81f}, kNavy{0.018f, 0.045f, 0.120f}, kBoot{0.030f, 0.090f, 0.190f}, kGilt{0.70f, 0.45f, 0.11f}, kIvory{0.78f, 0.73f, 0.61f}, kMahogany{0.290f, 0.115f, 0.055f}, kTeak{0.400f, 0.245f, 0.130f},
    kPine{0.450f, 0.310f, 0.180f}, kRoyal{0.045f, 0.110f, 0.300f}, kPowder{0.330f, 0.450f, 0.560f}, kRuby{0.330f, 0.030f, 0.040f}, kMast{0.720f, 0.610f, 0.400f}, kSailcloth{0.840f, 0.820f, 0.750f}, kPool{0.050f, 0.420f, 0.520f}, kTile{0.110f, 0.300f, 0.480f};

const Paint& paint() {
    static const Paint p = [] {
        Paint q = paintOf(ShipStyle::Wooden);
        q.honey = kTeak;
        q.coral = kRoyal;
        q.gold = kGilt;
        return q;
    }();
    return p;
}

// Ports: large ones along the salon deck, smaller ones for the cabins, and the lounge's look out below the waterline.
constexpr float kPortStep = 1.95f, kPortFirst = -44.0f, kPortY = 3.0f, kLowY = 0.62f, kDeepY = -1.95f;
constexpr int kPorts = 45;
std::vector<Porthole> windows(float deck, float y, float radius, float from, float to) {
    std::vector<Porthole> out;
    for (int i = 0; i < kPorts; ++i) {
        const float z = kPortFirst + kPortStep * static_cast<float>(i);
        // None where a wall meets her side
        const bool blocked = std::ranges::any_of(plan().walls, [&](const Wall& w) { return w.across && w.bottom == deck && (w.to > 5.0f || w.from < -5.0f) && std::abs(w.at - z) < radius + 0.12f; });
        if (z > from && z < to && !blocked) out.push_back({z, y, radius});
    }
    return out;
}
const std::vector<Porthole>& upper() { static const auto w = windows(kSalon, kPortY, 0.30f, -45.0f, 42.0f); return w; }
const std::vector<Porthole>& lower() { static const auto w = windows(kCabin, kLowY, 0.20f, kCabinAft + 1.0f, 38.0f); return w; }
const std::vector<Porthole>& deep() { static const auto w = windows(kLower, kDeepY, 0.34f, kNemo + 0.5f, 9.5f); return w; }

vec3 lining(float y, float z) {
    if (y > kSunDeck) return kHullWhite * 0.95f;
    if (y > kSalon) {
        const bool low = y - kSalon < 0.9f;
        if (z < kSuite) return low ? kMahogany * 1.2f : kPowder * 0.9f;
        if (z < kHall) return low ? kMahogany * 1.3f : kIvory;
        if (z < kDeluxe) return low ? kMahogany * 1.1f : vec3(0.120f, 0.220f, 0.165f); // library green
        if (z < kObservation) return low ? kIvory * 1.05f : kPowder;
        return low ? kTeak : kIvory;
    }
    if (y > kCabin) {
        const bool low = y - kCabin < 0.9f;
        if (z < kCrew || z > kBosun) return low ? kPine : kIvory * 0.9f;
        if (z > kAtriumAft && z < kHall) return low ? kMahogany * 1.3f : kIvory;
        return low ? kIvory * 1.05f : kPowder * 0.8f;
    }
    if (z > kDining && z < kNemo) return y - kLower < 0.9f ? kMahogany * 1.2f : kIvory;
    if (z > kNemo && z < kHold) return kRoyal * 1.4f;
    if (z > kGalley && z < kDining) return kHullWhite * 0.85f;
    return vec3(0.250f, 0.180f, 0.110f);
}
vec3 wallColor(const Wall& w, vec3 p, float face) { return lining(p.y, w.across ? w.at + 0.2f * face : p.z); }

// u to the right, v up, for somebody looking at her stern
void stern(Painter& b, const HullShape& hull) {
    const HullSection s = hull.at(hull.zMin());
    constexpr float kLow = 2.40f, kHigh = 3.50f, kWide = 1.90f; // the owner's windows
    const float z = s.z;
    const std::array<float, 6> rows{s.keel, kSalon, kLow, kHigh, kSunDeck, s.rim};
    for (size_t i = 0; i + 1 < rows.size(); ++i) {
        const float open = i == 2 ? kWide : 0.0f;
        endPanel(b, hull, z, -1.0f, rows[i], rows[i + 1], open, 0.0f, kHullWhite, kSteelwork);
        if (i > 0) endPanel(b, hull, z + 0.13f, 1.0f, i == 1 ? kSalon - 0.05f : rows[i], rows[i + 1], open, 0.12f, lining(0.5f * (rows[i] + rows[i + 1]), z) * 0.9f);
    }
    cornerPosts(b, hull, z + 0.15f, kSalon, kSunDeck - kSlab, kMahogany * 1.3f);
    for (const float y : {kLow, kHigh}) b.box({0, y, z + 0.02f}, {kWide + 0.12f, 0.06f, 0.16f}, kGilt, kStd);
    constexpr int kPanes = 5;
    for (int i = 0; i <= kPanes; ++i) b.box({kWide * (2.0f * static_cast<float>(i) / kPanes - 1.0f), 0.5f * (kLow + kHigh), z + 0.03f}, {0.05f, 0.5f * (kHigh - kLow), 0.10f}, kGilt, kStd);
    const auto on = [&](float u, float v) { return vec3(-u, v, z - 0.045f); };
    lettering(b, "ROYAL CLIPPER", 0.34f, [&](float u, float v) { return on(u, 4.50f + v); }, kGilt * 1.15f);
    for (const float side : {1.0f, -1.0f}) {
        volute(b, on, {side * 0.55f, 1.98f}, 0.26f, side, kPi, 0.034f, kGilt);
        volute(b, on, {side * 1.25f, 1.98f}, 0.22f, side, 0.0f, 0.030f, kGilt);
    }
    star(b, {0, 2.02f, z - 0.05f}, 0.17f, kGilt, {-1, 0, 0});
    for (const float y : {1.55f, 3.98f}) b.box({0, y, z - 0.01f}, {hull.halfWidth(z + 0.01f, y), 0.035f, 0.05f}, kGilt, kStd);
    b.box({0, s.rim + 0.05f, z + 0.04f}, {s.halfBeam + 0.10f, 0.07f, 0.16f}, kTeak, kStd);
}

const vec3 kHeel{0, 5.75f, 45.4f}, kCap{0, 9.3f, 57.2f}, kTip{0, 11.1f, 63.4f}; // of the bowsprit

void bow(Painter& b, const HullShape& hull) {
    for (const float side : {1.0f, -1.0f}) {
        const auto on = [&](float u, float v) { return onSkin(hull, u, v, side, -0.02f).first; };
        lettering(b, "ROYAL CLIPPER", 0.44f, [&](float u, float v) { return on(40.0f - side * u, 4.72f + v); }, kGilt * 1.15f);
        for (const auto& [z, y, size, turn] : {std::tuple(45.9f, 5.05f, 0.34f, kPi), std::tuple(46.8f, 5.30f, 0.30f, 0.0f), std::tuple(47.6f, 5.60f, 0.26f, kPi), std::tuple(48.3f, 5.90f, 0.22f, 0.0f)}) volute(b, on, {z, y}, size, 1.0f, turn, 0.036f, kGilt);
    }
    b.tube({kHeel, glm::mix(kHeel, kCap, 0.5f), kCap}, {0.32f, 0.28f, 0.20f}, 14, [](int, int) { return kMast; }, kSteelwork);
    b.tube({glm::mix(kHeel, kCap, 0.66f) + vec3(0, 0.27f, 0), kCap + vec3(0, 0.24f, 0), kTip}, {0.14f, 0.13f, 0.06f}, 10, [](int, int) { return kMast * 1.05f; }, kSteelwork);
    ball(b, kTip, vec3(0.12f), kGilt, 2);
    b.box({0, kSunDeck + 0.75f, 45.5f}, {0.42f, 0.75f, 0.16f}, kHullWhite * 0.9f, kStd);
    b.box({0, kSunDeck + 0.85f, 47.3f}, {0.16f, 0.85f, 1.7f}, kHullWhite * 0.9f, kStd);
    b.flatTri({0.90f, kSunDeck + 1.25f, 48.3f}, {-0.90f, kSunDeck + 1.25f, 48.3f}, {0, kSunDeck + 1.25f, 50.0f}, kTeak, kStd);
    b.box({0, kSunDeck + 0.62f, 48.34f}, {0.84f, 0.62f, 0.04f}, kHullWhite * 0.9f, kStd);
    const vec3 dolphin = kCap - vec3(0, 2.2f, 0);
    rod(b, kCap, dolphin, 0.06f, 0.04f, kSteel, 8);
    for (const vec3 to : {kTip, vec3(0, 4.3f, 49.9f)}) rod(b, dolphin, to, 0.018f, 0.018f, kSteel, 5);
    for (const float side : {1.0f, -1.0f}) { // the net under it, where passengers like to lie
        const vec3 rail{side * 1.72f, 7.1f, 47.0f}, heel = glm::mix(kHeel, kCap, 0.25f);
        rod(b, kCap, rail, 0.020f, 0.020f, kRope * 0.8f, 5);
        for (int i = 1; i < 14; ++i) { const float t = static_cast<float>(i) / 14.0f; rod(b, glm::mix(heel, kCap, t), glm::mix(rail, kCap, t), 0.009f, 0.009f, kRope, 4); }
        for (const float u : {0.33f, 0.66f}) rod(b, glm::mix(heel, rail, u), kCap, 0.009f, 0.009f, kRope, 4);
    }
    for (const auto& [from, to] : {std::pair(0.08f, 0.46f), std::pair(0.54f, 0.95f)}) { // jibs, stowed
        const vec3 foot = kCap + vec3(0, 0.50f, 0), end = kTip + vec3(0, 0.18f, 0), p = glm::mix(foot, end, from), q = glm::mix(foot, end, to);
        b.tube({p, glm::mix(p, q, 0.3f), glm::mix(p, q, 0.7f), q}, {0.06f, 0.17f, 0.14f, 0.04f}, 9, [](int, int k) { return kSailcloth * (k % 2 ? 0.88f : 1.0f); }, kStd);
    }
    // Figurehead: a lady in a blue gown
    const vec3 at{0, 5.45f, 50.35f};
    b.tube({at + vec3(0, -1.0f, -0.40f), at + vec3(0, -0.4f, -0.10f), at + vec3(0, 0.2f, 0.12f), at + vec3(0, 0.55f, 0.20f), at + vec3(0, 0.70f, 0.24f)}, {0.13f, 0.27f, 0.17f, 0.20f, 0.07f}, 12, [](int i, int k) { return (i == 2 ? kGilt : kRoyal * 1.8f) * (k % 2 ? 0.93f : 1.04f); }, kStd);
    ball(b, at + vec3(0, 0.86f, 0.28f), {0.125f, 0.15f, 0.135f}, vec3(0.62f, 0.38f, 0.26f), 2);
    ball(b, at + vec3(0, 0.90f, 0.22f), {0.145f, 0.15f, 0.140f}, kGilt, 2);
}

// Five steel masts. Their tops are where the flags fly (boats/types/RoyalClipper.cpp).
void rigging(Painter& b, const BoatType& type) {
    const HullShape& hull = type.hull;
    const vec3 wire = kSteel * 0.7f;
    std::vector<float> tops;
    for (const PartSpec& p : type.parts)
        if (p.motion == PartMotion::Flag) tops.push_back(p.pivot.y);
    constexpr float kTop = 19.6f;
    for (size_t i = 0; i < kMasts.size(); ++i) {
        const float z = kMasts[i], top = tops[i], thick = i == 2 ? 0.32f : i == 4 ? 0.26f : 0.29f;
        mast(b, {0, i == 4 ? kCabin : kLower, z}, {0, top, z}, thick, kMast, kHullWhite);
        rod(b, {0, kSunDeck, z}, {0, kSunDeck + 0.5f, z}, thick * 1.35f, thick * 1.15f, kHullWhite, 14);
        ball(b, {0, top + 0.05f, z}, vec3(0.17f), kGilt, 2);
        ring(b, {0, kSunDeck + 0.95f, z}, {0, 1, 0}, thick + 0.09f, 0.045f, kTeak * 0.9f, 20);
        if (i != 2) { // that one has the crow's nest
            b.box({0, kTop, z + 0.12f}, {0.95f, 0.05f, 0.62f}, kHullWhite, kStd);
            for (const float side : {1.0f, -1.0f}) {
                constexpr std::array<float, 3> kBack{-1.6f, -0.8f, 0.0f};
                const auto at = [&](size_t k, float t) {
                    const float foot = z + kBack[k];
                    return glm::mix(vec3(side * (hull.at(foot).halfBeam - 0.02f), hull.at(foot).rim + 0.05f, foot), vec3(side * 0.55f, kTop, z + 0.20f * kBack[k]), t);
                };
                for (size_t k = 0; k < 3; ++k) rod(b, at(k, 0.0f), at(k, 1.0f), 0.024f, 0.018f, wire, 5);
                constexpr int kRungs = 30;
                for (int r = 1; r < kRungs; ++r)
                    for (size_t k = 0; k < 2; ++k) rod(b, at(k, static_cast<float>(r) / kRungs), at(k + 1, static_cast<float>(r) / kRungs), 0.012f, 0.012f, kRope * 0.8f, 4);
            }
        }
        for (const float side : {1.0f, -1.0f}) {
            for (const float dz : {-0.4f, 0.4f}) rod(b, {side * 0.9f, kTop, z + dz}, {0, glm::mix(kTop, top, 0.7f), z}, 0.016f, 0.013f, wire, 4);
            const float foot = z - 3.4f;
            rod(b, {side * (hull.at(foot).halfBeam - 0.03f), hull.at(foot).rim + 0.05f, foot}, {0, top - 2.2f, z}, 0.018f, 0.014f, wire, 4);
        }
        if (i == 0) {
            for (const auto& [y, to] : {std::pair(kTop, glm::mix(kHeel, kCap, 0.35f)), std::pair(28.0f, kCap), std::pair(top - 3.0f, kTip)}) rod(b, {0, y, z + 0.2f}, to, 0.022f, 0.022f, wire, 5);
        } else { // staysails, stowed, could be set on these
            rod(b, {0, kTop, z + 0.2f}, {0, 13.0f, kMasts[i - 1] - 0.2f}, 0.020f, 0.020f, wire, 5);
            rod(b, {0, top - 1.6f, z + 0.1f}, {0, 27.0f, kMasts[i - 1] - 0.2f}, 0.016f, 0.016f, wire, 5);
        }
    }
    for (const CrowsNest& nest : type.nests) crowsNest(b, hull, nest, kTeak, kHullWhite, wire);
}

void pools(Painter& b) {
    for (const Pool& p : kPools) {
        const vec3 c{0, kSunDeck, p.z};
        for (const float side : {1.0f, -1.0f}) {
            b.box(c + vec3(side * p.half, 0.5f * kPoolRim, 0), {kPoolWall, 0.5f * kPoolRim, p.along + kPoolWall}, kHullWhite, kStd);
            b.box(c + vec3(0, 0.5f * kPoolRim, side * p.along), {p.half, 0.5f * kPoolRim, kPoolWall}, kHullWhite, kStd);
            b.box(c + vec3(side * p.half, kPoolRim + 0.012f, 0), {kPoolWall + 0.05f, 0.02f, p.along + kPoolWall + 0.05f}, kTeak, kStd);
            b.box(c + vec3(0, kPoolRim + 0.012f, side * p.along), {p.half - kPoolWall - 0.05f, 0.02f, kPoolWall + 0.05f}, kTeak, kStd);
            const int tiles = static_cast<int>(p.along / 0.2f); // a mosaic border over the water
            for (int i = -tiles; i <= tiles; ++i) b.box(c + vec3(side * (p.half - kPoolWall - 0.004f), 0.355f, 0.2f * static_cast<float>(i)), {0.005f, 0.035f, 0.09f}, i % 2 ? kGilt : kTile, kStd);
            b.tube({c + vec3(side * 0.28f, kPoolRim, -p.along - 0.1f), c + vec3(side * 0.28f, kPoolRim + 0.62f, -p.along - 0.05f), c + vec3(side * 0.28f, kPoolRim + 0.62f, -p.along + 0.28f), c + vec3(side * 0.28f, 0.1f, -p.along + 0.32f)}, {0.022f, 0.022f, 0.022f, 0.022f}, 8, [](int, int) { return kSteel * 2.4f; }, kSteelwork);
        }
        const int nx = 8, nz = 14; // the water, lighter here and darker there
        for (int i = 0; i < nx; ++i)
            for (int k = 0; k < nz; ++k) {
                const float w = (p.half - kPoolWall) / nx, l = (p.along - kPoolWall) / nz, x = w * static_cast<float>(2 * i + 1 - nx), z = l * static_cast<float>(2 * k + 1 - nz);
                const float glint = 1.0f + 0.16f * std::sin(3.1f * x + 1.7f * std::sin(2.3f * z)) * std::cos(2.7f * z + x);
                b.flatQuad(c + vec3(x - w, kPoolWater, z - l), c + vec3(x - w, kPoolWater, z + l), c + vec3(x + w, kPoolWater, z + l), c + vec3(x + w, kPoolWater, z - l), kPool * glint, kSteelwork);
            }
    }
    { // the main pool's glass floor lights the atrium
        const Pool& p = kPools[kGlassPool];
        const vec3 c{0, kSunDeck - kSlab - 0.02f, p.z};
        b.box(c, {p.half - 0.1f, 0.02f, p.along - 0.1f}, vec3(0.30f, 0.72f, 0.80f), MeshMaterial::Lamp);
        for (const float side : {1.0f, -1.0f}) {
            b.box(c + vec3(side * (p.half - 0.05f), -0.03f, 0), {0.08f, 0.05f, p.along}, kGilt, kStd);
            b.box(c + vec3(0, -0.03f, side * (p.along - 0.05f)), {p.half, 0.05f, 0.08f}, kGilt, kStd);
        }
        for (int i = -2; i <= 2; ++i) b.box(c + vec3(0, -0.03f, 1.2f * static_cast<float>(i)), {p.half, 0.035f, 0.03f}, kGilt, kStd);
        b.box(c + vec3(0, -0.03f, 0), {0.03f, 0.035f, p.along}, kGilt, kStd);
    }
}

void onDeck(Painter& b, const BoatType& type) {
    pools(b);
    { // hatch
        const vec3 c{0, kSunDeck, kHatch.z};
        b.box(c + vec3(0, 0.16f, 0), {kHatch.half, 0.16f, kHatch.along}, kHullWhite * 0.9f, kSteelwork);
        for (int i = 0; i < 8; ++i) { const float w = kHatch.half / 8.0f; b.box(c + vec3(-kHatch.half + w * (2.0f * static_cast<float>(i) + 1.0f), kHatch.high - 0.05f, 0), {w - 0.012f, 0.05f, kHatch.along + 0.03f}, kTeak * (i % 2 ? 1.0f : 1.15f), kStd); }
    }
    { // an awning in blue and white over the bar
        const vec3 c{0, kSunDeck, kBar.z};
        for (const float x : {1.0f, -1.0f})
            for (const float z : {1.0f, -1.0f}) rod(b, c + vec3(x * (kBar.half - 0.08f), 0, z * (kBar.along - 0.08f)), c + vec3(x * (kBar.half - 0.08f), kBar.high, z * (kBar.along - 0.08f)), 0.05f, 0.05f, kTeak, 10);
        constexpr int kStripes = 14;
        const float half = kBar.half + 0.2f, l = (kBar.along + 0.2f) / kStripes;
        for (int i = 0; i < kStripes; ++i) {
            const float z = l * static_cast<float>(2 * i + 1 - kStripes);
            const vec3 cloth = i % 2 ? kHullWhite : kRoyal * 1.5f;
            b.box(c + vec3(0, kBar.high + 0.05f, z), {half, 0.05f, l}, cloth, kStd);
            for (const float side : {1.0f, -1.0f}) b.box(c + vec3(side * half, kBar.high - 0.10f, z), {0.015f, 0.12f, l - 0.02f}, cloth, kStd);
        }
    }
    for (const float z : kBoats) // davits, chocks
        for (const float side : {1.0f, -1.0f})
            for (const float dz : {-kDavitZ, kDavitZ}) {
                b.box({side * kBoatX, kSunDeck + 0.09f, z + 0.55f * dz}, {0.50f, 0.09f, 0.07f}, kTeak * 0.8f, kStd);
                if (working(z)) continue; // those turn: meshDavit
                const vec3 foot{side * (type.hull.halfWidth(z + dz, kSunDeck) - 0.30f), kSunDeck, z + dz}, head{side * kBoatX, kSunDeck + 2.64f, z + dz};
                b.tube({foot, foot + vec3(0, 1.7f, 0), foot + vec3(-side * 0.10f, 2.25f, 0), foot + vec3(-side * 0.50f, 2.62f, 0), head}, {0.065f, 0.060f, 0.055f, 0.048f, 0.04f}, 9, [](int, int) { return kHullWhite; }, kStd);
                for (const float d : {-0.03f, 0.03f}) rod(b, head + vec3(d, -0.05f, 0), {side * kBoatX + d, kSunDeck + 1.05f, z + 0.9f * dz}, 0.011f, 0.011f, kRope, 4);
            }
    b.box({0, kSunDeck + 0.60f, kWheelZ + 0.03f}, {0.15f, 0.60f, 0.12f}, kMahogany * 1.3f, kStd);
    b.box({0, kSunDeck + 0.04f, kWheelZ - 0.35f}, {0.85f, 0.025f, 0.75f}, kTeak * 0.8f, kStd);
    rod(b, {0, kSunDeck + 1.05f, kWheelZ - 0.05f}, {0, kSunDeck + 1.05f, kWheelZ + 0.24f}, 0.09f, 0.09f, kGilt, 12);
    b.box({0, kSunDeck + 0.05f, kCapstanZ}, {0.62f, 0.05f, 0.62f}, kTeak * 0.75f, kStd);
    for (const float side : {1.0f, -1.0f})
        for (const float z : {-44.6f, -15.4f, 14.6f, 38.4f}) { // bitts
            const float x = side * (type.hull.halfWidth(z, kSunDeck) - 0.55f);
            for (const float dz : {-0.24f, 0.24f}) lathe(b, {x, kSunDeck, z + dz}, {{0.12f, 0.0f}, {0.10f, 0.05f}, {0.10f, 0.42f}, {0.14f, 0.46f}, {0.12f, 0.53f}, {0.0f, 0.55f}}, kHullWhite * 0.85f, 12);
            b.box({x, kSunDeck + 0.03f, z}, {0.18f, 0.03f, 0.45f}, kHullWhite * 0.8f, kSteelwork);
        }
    for (const vec3& l : type.lanterns) {
        const bool aft = l.z < -47.0f;
        shipLantern(b, l, aft ? (l.x == 0.0f ? 2.4f : 1.9f) : 1.4f, kGilt);
        if (aft) rod(b, {l.x, type.hull.at(-47.9f).rim, -47.95f}, l - vec3(0, 0.38f, 0), 0.06f, 0.045f, kGilt, 8);
        else rod(b, l + vec3(0, 0.44f, 0), l + vec3(0, 0.44f, -0.36f), 0.022f, 0.022f, kGilt, 6);
    }
}

void railings(Painter& b) { // mahogany over scrolled brass
    for (const Rail& r : plan().rails) {
        const vec3 up{0, kRailHeight, 0}, along = r.to - r.from;
        const float length = glm::length(along);
        if (length < 0.05f) continue;
        rod(b, r.from + up, r.to + up, 0.042f, 0.042f, kMahogany * 1.5f, 9);
        rod(b, r.from + 0.10f * up, r.to + 0.10f * up, 0.022f, 0.022f, kGilt, 6);
        const int posts = std::max(static_cast<int>(std::round(length / 0.24f)), 1);
        for (int i = 0; i <= posts; ++i) {
            const vec3 p = r.from + along * (static_cast<float>(i) / static_cast<float>(posts));
            if (i == 0 || i == posts || i % 6 == 0) {
                rod(b, p, p + up * 1.05f, 0.036f, 0.032f, kMahogany * 1.3f, 8);
                ball(b, p + up * 1.10f, vec3(0.050f), kGilt, 1);
            } else {
                rod(b, p + 0.1f * up, p + up, 0.012f, 0.012f, kGilt, 5);
                ring(b, p + 0.56f * up, glm::normalize(glm::cross(along, up)), 0.075f, 0.010f, kGilt, 10);
            }
        }
    }
}

} // namespace

void meshRoyalClipperHull(MeshBuilder& builder) {
    Painter b(builder, paint());
    static const BoatType type = royalClipper();
    const HullShape& hull = type.hull;
    ShellStyle style;
    style.rings = kRings;
    style.levels = {0.35f, 1.20f, 2.20f, 3.70f, kSunDeck, 4.62f, 9.0f};
    style.bottom = kBoot;
    style.rail = kTeak;
    style.transom = false;
    style.skin = kSteelwork;
    style.side = [](int, float y, float) { return y < 0.35f ? kNavy : y > kSunDeck && y < 4.62f ? kNavy * 1.3f : kHullWhite; };
    style.lining = lining;
    style.beams = kIvory, style.frames = kHullWhite * 0.95f, style.keel = kBoot * 0.8f;
    style.deck = [](const DeckLevel& d, float x, float z, vec3 plank) {
        const float side = std::abs(x);
        if (d.y == kSunDeck) return plank * vec3(1.18f, 1.10f, 0.98f);
        const bool tile = (static_cast<int>(std::floor(x / 0.5f)) + static_cast<int>(std::floor((z + 60.0f) / 0.5f))) % 2;
        if (d.y == kSalon) {
            if (z > kDeluxe && z < kObservation && side < kDeluxeWall) return kRoyal * (side > 2.0f ? 0.7f : 1.4f); // carpet
            if (z > kAtriumAft && z < kDeluxe && side < 3.9f) return tile ? kHullWhite * 0.85f : kRoyal * 1.3f;
            return plank * vec3(0.72f, 0.50f, 0.36f);
        }
        if (d.y == kCabin) {
            if (z > kAtriumAft && z < kHall) return tile ? kHullWhite * 0.85f : kRoyal * 1.3f;
            if (z > kCrew && z < kBosun && side < kCabinWall) return kRuby * (side > 1.85f ? 0.6f : 1.1f);
            return plank * vec3(0.84f, 0.70f, 0.56f);
        }
        if (z > kGalley && z < kDining) return tile ? kHullWhite * 0.8f : vec3(0.06f);
        if (z > kDining && z < kNemo) return side < 1.5f ? kRuby * (side > 1.25f ? 0.6f : 1.1f) : plank * vec3(0.70f, 0.48f, 0.35f);
        if (z > kNemo && z < kHold) return kTile * (tile ? 0.9f : 1.15f);
        return plank * vec3(0.62f, 0.52f, 0.43f);
    };
    style.ceiling = [](const DeckLevel&, float) { return kHullWhite * 0.95f; };
    const uint32_t shell = b.indexCount();
    hullShell(b, hull, plan().decks, plan().gates, style);
    for (const auto* list : {&upper(), &lower(), &deep()}) cutPortholes(b, hull, shell, *list);
    b.grainWood(shell, {1.0f, 1.0f, 3.0f}, true);
    const uint32_t rest = b.indexCount();
    portholes(b, hull, upper(), kGilt, kIvory, false);
    portholes(b, hull, lower(), kGilt * 0.9f, kIvory, false);
    portholes(b, hull, deep(), kGilt * 0.9f, kIvory, false);
    stern(b, hull);
    bow(b, hull);
    wale(b, hull, kRings, -47.9f, 46.6f, [](float) { return 4.0f; }, 0.035f, kGilt);
    wale(b, hull, kRings, -46.0f, 46.0f, [](float) { return 0.37f; }, 0.030f, kGilt);
    for (const auto& [z0, z1] : {std::pair(-47.9f, plan().gates[0].zMin - 0.3f), std::pair(plan().gates[0].zMax + 0.6f, 49.3f)}) wale(b, hull, kRings, z0, z1, underRail(hull, 0.24f), 0.045f, kGilt);
    ladderRungs(b, type, kTeak);
    for (const float side : {1.0f, -1.0f})
        for (const float z : {-26.0f, -14.0f, 4.0f, 16.0f}) { // fenders of rope against piers
            const HullSection s = hull.at(z);
            const vec3 c{side * (hull.halfWidth(z, 3.9f) + 0.14f), 1.75f, z};
            b.tube({c + vec3(0, 0.42f, 0), c + vec3(0, 0.25f, 0), c - vec3(0, 0.25f, 0), c - vec3(0, 0.42f, 0)}, {0.05f, 0.15f, 0.15f, 0.05f}, 10, [](int, int k) { return kRope * (k % 2 ? 0.75f : 0.95f); }, kStd);
            rod(b, {side * (s.halfBeam + 0.05f), s.rim, z}, c + vec3(0, 0.4f, 0), 0.014f, 0.014f, kRope * 0.8f, 4);
        }
    const auto plain = [](const Wall& w) { return w.bottom == kLower ? w.at < kDining - 1.0f || w.at > kHold - 0.1f : w.bottom == kCabin && (w.at < kCrew + 0.1f || w.at > kBosun - 0.1f); };
    walls(b, hull, plan(), {.color = wallColor, .trim = kMahogany * 1.25f}, [&](const Wall& w) { return !w.across || !plain(w); });
    walls(b, hull, plan(), {.color = wallColor, .trim = kPine * 0.8f}, [&](const Wall& w) { return w.across && plain(w); });
    stairs(b, plan(), kIvory, kMahogany * 1.4f);
    railings(b);
    onDeck(b, type);
    rigging(b, type);

    // Under the counter: the frame that holds the rudder, and a screw for calm days
    b.box({0, -3.42f, -41.6f}, {0.12f, 0.13f, 1.65f}, kBoot, kSteelwork);
    b.box({0, -2.05f, -43.02f}, {0.10f, 1.45f, 0.10f}, kBoot, kSteelwork);
    const vec3 hub{0, -2.35f, -41.75f};
    rod(b, hub + vec3(0, 0, 1.4f), hub - vec3(0, 0, 0.35f), 0.16f, 0.16f, kGilt * 0.8f, 12);
    for (int i = 0; i < 4; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 4.0f;
        const vec3 out{std::cos(a), std::sin(a), 0}, across = glm::normalize(vec3(-out.y, out.x, 0) + vec3(0, 0, 0.7f));
        const vec3 p = hub + out * 0.12f, q = hub + out * 0.90f;
        for (const float s : {1.0f, -1.0f}) b.flatQuad(p - s * across * 0.10f, p + s * across * 0.10f, q + s * across * 0.36f, q - s * across * 0.36f, kGilt * 0.85f, kSteelwork);
    }
    b.grainWood(rest);
}

// What belongs to the ship herself, furnished or not: lamps, curtains, columns, mouldings.
void meshRoyalClipperInterior(MeshBuilder& builder) {
    Painter b(builder, paint());
    static const BoatType type = royalClipper();
    const HullShape& hull = type.hull;
    const uint32_t first = b.indexCount();
    for (const CabinLight& l : type.cabinLights) cabinLantern(b, l.position, (l.position.y > kSalon ? kSunDeck : l.position.y > kCabin ? kSalon : kCabin) - kSlab);
    for (const Porthole& p : upper())
        for (const float side : {1.0f, -1.0f}) {
            const auto [c, n] = onSkin(hull, p.z, p.y, side, 0.23f);
            const vec3 fore = glm::normalize(glm::cross(vec3(0, 1, 0), n)), cloth = p.z > kDeluxe && p.z < kObservation ? kRuby * 1.5f : kRoyal * 1.7f;
            const float r = p.radius + 0.14f;
            rod(b, c - fore * (r + 0.10f) + vec3(0, r, 0), c + fore * (r + 0.10f) + vec3(0, r, 0), 0.012f, 0.012f, kGilt, 6);
            for (const float s : {1.0f, -1.0f}) b.tube({c + fore * s * r + vec3(0, r, 0), c + fore * s * (r - 0.01f), c + fore * s * (r + 0.04f) - vec3(0, 0.55f * r, 0), c + fore * s * (r + 0.01f) - vec3(0, 1.15f * r, 0)}, {0.080f, 0.065f, 0.035f, 0.065f}, 8, [&](int, int k) { return cloth * (k % 2 ? 1.15f : 0.88f); }, kStd);
        }
    // White and gold columns at the corners of the atrium, in line from the dining room to the salons
    for (const float side : {1.0f, -1.0f})
        for (const float deck : {kSalon, kCabin})
            for (const float z : {kWellAft - 0.1f, -10.1f, kWellFore + 0.1f}) {
                const vec3 p{side * (kWellHalf + 0.1f), deck, z};
                rod(b, p, p + vec3(0, 2.34f, 0), 0.080f, 0.072f, kHullWhite, 16);
                lathe(b, p, {{0.13f, 0.0f}, {0.13f, 0.07f}, {0.10f, 0.10f}, {0.08f, 0.17f}}, kGilt, 16);
                lathe(b, p + vec3(0, 2.06f, 0), {{0.075f, 0.0f}, {0.11f, 0.06f}, {0.09f, 0.10f}, {0.15f, 0.22f}, {0.17f, 0.28f}}, kGilt, 16);
            }
    // A gilded edge round both openings
    const auto edge = [&](float y, float z0, float z1) {
        for (const float side : {1.0f, -1.0f}) b.box({side * (kWellHalf - 0.02f), y - 0.5f * kSlab, 0.5f * (z0 + z1)}, {0.03f, 0.5f * kSlab + 0.02f, 0.5f * (z1 - z0)}, kGilt, kStd);
        for (const float z : {z0, z1}) b.box({0, y - 0.5f * kSlab - 0.02f, z}, {kWellHalf, 0.5f * kSlab - 0.02f, 0.025f}, kGilt, kStd);
    };
    edge(kSalon, kWellAft, kWellFore);
    edge(kCabin, kWellAft, kWellLower);
    // The backs of the stairs, panelled
    for (const Stairs& s : plan().stairs) {
        const float out = -s.direction, z = s.zTop + out * 0.012f, half = s.halfWidth - 0.14f, low = s.bottom + 0.16f, high = s.top - 0.46f;
        b.box({s.x, 0.5f * (low + high), z}, {half, 0.5f * (high - low), 0.014f}, kMahogany * 0.85f, kStd);
        for (const float side : {1.0f, -1.0f}) rod(b, {s.x + side * half, low, z + out * 0.014f}, {s.x + side * half, high, z + out * 0.014f}, 0.022f, 0.022f, kGilt, 6);
        for (const float y : {low, high}) rod(b, {s.x - half, y, z + out * 0.014f}, {s.x + half, y, z + out * 0.014f}, 0.022f, 0.022f, kGilt, 6);
        star(b, {s.x, 0.5f * (low + high) + 0.2f, z + out * 0.024f}, 0.16f, kGilt * 1.1f, {-out, 0, 0});
    }
    // Number plates over the cabin doors
    const auto plates = [&](std::span<const float> at, float wall, float deck, float door) {
        for (size_t i = 0; i + 1 < at.size(); ++i)
            for (const float side : {1.0f, -1.0f}) disc(b, {side * (wall - 0.11f), deck + 2.14f, at[i] + door}, {-side, 0, 0}, 0.0f, 0.075f, kGilt, kStd, 16);
    };
    plates(kDeluxeCabins, kDeluxeWall, kSalon, kDeluxeDoor);
    plates(kAftCabins, kCabinWall, kCabin, kCabinDoor);
    plates(kForeCabins, kCabinWall, kCabin, kCabinDoor);
    b.grainWood(first);
}

void meshRoyalClipperRudder(MeshBuilder& builder) { // hinge at the origin, y as in the ship
    Painter b(builder, paint());
    b.box({0, -2.05f, -0.72f}, {0.075f, 1.35f, 0.66f}, kBoot * 1.1f, kSteelwork);
    rod(b, {0, -3.45f, -0.04f}, {0, -0.35f, -0.04f}, 0.10f, 0.10f, kBoot * 0.8f, 10);
}

void meshRoyalClipperSail(MeshBuilder& builder, bool course) { meshSquareSail(builder, course, kSailcloth); }

} // namespace ocean
