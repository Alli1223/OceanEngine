#include "engine/world/Settlement.hpp"

#include "engine/core/Hash.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {

constexpr float kFrontage = 12.5f; // metres of street a house takes up
constexpr float kPitch = 27.0f;    // between streets with two rows of gardens in between
constexpr float kMargin = 14.0f;   // from a street to the edge of the level ground

template <class List, class Weight> size_t choose(const List& list, float u, Weight&& weight) {
    float total = 0.0f;
    for (const auto& e : list) total += weight(e);
    u *= total;
    for (size_t i = 0; i < list.size(); ++i)
        if ((u -= weight(list[i])) < 0.0f) return i;
    return 0;
}

// Streets in the frame of the village: x along the shore, y inland, the square at the origin.
struct Drawing {
    Rng& rng;
    std::vector<Street> streets{};

    void line(const std::vector<glm::vec2>& points, float width) {
        for (size_t i = 0; i + 1 < points.size(); ++i) streets.push_back({points[i], points[i + 1], width});
    }
    void square(glm::vec2 at, float width = 18.0f) { streets.push_back({at, at, width}); }

    void strand(float n) {
        const float half = n * kFrontage / 3.2f + 11.0f, bend = rng.range(0.05f, 0.3f) / half, lean = rng.range(-0.12f, 0.12f);
        std::vector<glm::vec2> way;
        const float shift = rng.range(-0.3f, 0.3f) * half; // more of it on one side
        for (int i = 0; i <= 6; ++i) {
            const float x = shift + half * (static_cast<float>(i) / 3.0f - 1.0f);
            way.emplace_back(x, lean * x - bend * x * x + 2.0f);
        }
        line(way, 4.4f);
    }
    void spine(float n) {
        const float deep = std::max(n * 3.0f + 12.0f, 46.0f), sway = rng.range(-0.22f, 0.22f) * deep;
        auto at = [&](float t) { return glm::vec2(sway * std::sin(t * glm::pi<float>()), deep * t); };
        std::vector<glm::vec2> way;
        for (int i = 0; i <= 4; ++i) way.push_back(at(static_cast<float>(i) / 4.0f));
        line(way, 5.2f);
        const int lanes = n > 22.0f ? 3 : 2;
        for (int k = 0; k < lanes; ++k) {
            const float t = (static_cast<float>(k) + 1.0f) / static_cast<float>(lanes) - 0.06f;
            const glm::vec2 c = at(t);
            const float left = rng.range(0.34f, 0.55f) * deep, right = rng.range(0.34f, 0.55f) * deep, slant = rng.range(-0.2f, 0.2f);
            line({c + glm::vec2(-left, slant * left - 0.1f * left), c, c + glm::vec2(right, -slant * right - 0.1f * right)}, 4.0f);
        }
        if (n > 20.0f) square(at(1.0f));
    }
    void terraces(float n) {
        const int rows = n <= 16.0f ? 2 : n <= 32.0f ? 3 : 4;
        const float half = std::max(n * kFrontage / (4.0f * 0.52f * static_cast<float>(rows)), 30.0f);
        const float bend = rng.range(0.04f, 0.24f) / half, lean = rng.range(-0.08f, 0.08f);
        const float last = static_cast<float>(rows - 1);
        auto at = [&](float x, float row) { return glm::vec2(x, kPitch * row + lean * x - bend * x * x + 1.0f); };
        for (int r = 0; r < rows; ++r) {
            const float row = static_cast<float>(r), l = half * rng.range(0.82f, 1.12f), o = half * rng.range(0.82f, 1.12f);
            std::vector<glm::vec2> way;
            for (int i = 0; i <= 4; ++i) way.push_back(at(std::lerp(-l, o, static_cast<float>(i) / 4.0f), row));
            line(way, r == 0 ? 5.4f : 4.2f);
        }
        line({at(0.0f, 0.0f), at(0.0f, last)}, 5.0f);
        if (n > 20.0f)
            for (const float s : {-1.0f, 1.0f}) {
                const float x = s * half * rng.range(0.5f, 0.68f);
                line({at(x, 0.0f), at(x + rng.range(-3.0f, 3.0f), last)}, 3.6f);
            }
        if (n > 26.0f) square(at(0.0f, last));
    }
    void fan(float n) {
        const int lanes = std::clamp(static_cast<int>(n / 6.5f), 3, 6);
        const float reach = 18.0f + n * kFrontage * 0.68f / static_cast<float>(lanes), ring = 0.62f * reach;
        std::vector<glm::vec2> round;
        glm::vec2 far{0.0f};
        for (int i = 0; i < lanes; ++i) {
            const float t = lanes > 1 ? static_cast<float>(i) / static_cast<float>(lanes - 1) : 0.5f;
            const float a = std::lerp(-0.08f, glm::pi<float>() + 0.08f, t) + rng.range(-0.07f, 0.07f), curl = rng.range(-0.22f, 0.22f), l = reach * rng.range(0.85f, 1.15f);
            const glm::vec2 end = glm::vec2(std::cos(a + curl), std::sin(a + curl)) * l, middle = glm::vec2(std::cos(a), std::sin(a)) * ring;
            line({glm::vec2(0.0f), middle, end}, 4.6f);
            if (i > 0) { // the ring road, bulging between the streets
                const glm::vec2 between = 0.5f * (round.back() + middle);
                round.push_back(glm::normalize(between) * ring * 1.0f);
            }
            round.push_back(middle);
            if (i == lanes / 2) far = end;
        }
        if (n > 13.0f) line(round, 4.2f);
        if (n > 26.0f) square(far);
    }
};

} // namespace

const std::vector<SettlementType>& settlementTypes() {
    //                         houses    weight  island            ring  strand spine terraces fan   pier               bay   channel rise            stalls festoons paved lamps people quays
    static const std::vector<SettlementType> list{
        {"hamlet",             {4, 6},   0.32f, {0.0f, 260.0f},    {0.5f, 0.5f, 0.0f, 0.0f, 0.0f},  PierKind::Plain,  48.0f, 17.0f, {0.0f, 0.05f},   1, 0.35f, false, 26.0f, 12, {}},
        {"village",            {7, 14},  0.45f, {115.0f, 480.0f},  {0.4f, 0.25f, 0.25f, 0.1f, 0.1f}, PierKind::Plain, 48.0f, 17.0f, {0.0f, 0.05f},   3, 0.85f, false, 24.0f, 16, {24.0f, 0.0f}},
        {"town",               {16, 30}, 0.60f, {200.0f, 480.0f},  {0.0f, 0.1f, 0.3f, 0.3f, 0.3f},  PierKind::Hooked, 58.0f, 20.0f, {0.015f, 0.055f}, 5, 1.0f, true, 21.0f, 28, {28.0f, 0.0f}},
        {"harbour town",       {36, 50}, 1.00f, {480.0f, 1.0e6f},  {0.0f, 0.0f, 0.0f, 0.5f, 0.5f},  PierKind::Grand,  138.0f, 66.0f, {0.03f, 0.06f}, 6, 1.0f, true, 19.0f, 44, {88.0f, -88.0f}},
    };
    return list;
}

void planSettlement(Island& is, const WorldParams& params) {
    Rng rng(hashCombine(is.seed, 5));
    const float R = is.radius, heading = rng.range(0.0f, glm::two_pi<float>());
    is.villageDir = {std::cos(heading), std::sin(heading)};
    const auto& types = settlementTypes();
    is.settlement = static_cast<uint8_t>(choose(types, rng.uniform(), [&](const SettlementType& t) { return R >= t.island.min && R < t.island.max ? t.weight : 0.0f; }));
    const SettlementType& type = types[is.settlement];
    const IntRange limit{params.villageHouses.min, std::max(params.villageHouses.min, params.villageHouses.max)};
    const int room = std::max(static_cast<int>(R * R / 720.0f), 3);
    is.houses = std::min(std::clamp(rng.rangeInt(type.houses.min, type.houses.max), limit.min, limit.max), room);
    if (is.cellX == 0 && is.cellZ == 0 && params.homeHouses > 0 && is.giant()) is.houses = std::min(params.homeHouses, room);
    is.plan = static_cast<StreetPlan>(choose(type.plans, rng.uniform(), [](float w) { return w; }));
    if (is.plan == StreetPlan::Ring && is.houses > 14) is.plan = StreetPlan::Terraces;
    is.rise = rng.range(type.rise.min, type.rise.max);
    is.channel = type.channel;
    if (is.largeHarbour()) {
        is.beachWidth = std::clamp(is.beachWidth, 18.0f, 20.0f); // the quay is made for a beach like that
        is.quayWall = (is.cellX == 0 && is.cellZ == 0) || Rng(hashCombine(is.seed, 92)).chance(0.6f);
    }

    const auto n = static_cast<float>(is.houses);
    const bool ring = is.plan == StreetPlan::Ring;
    is.squareRadius = ring ? std::min(13.0f + 7.5f * std::sqrt(n), 46.0f) : 40.0f;
    is.bayRadius = std::clamp(R * 0.27f, 24.0f, type.bay);
    is.bay = is.center + is.villageDir * R * 0.92f;
    for (size_t i = 0; i < is.quays.size(); ++i) is.quays[i] = std::abs(type.quays[i]) + 22.0f <= is.bayRadius ? type.quays[i] : 0.0f;
    // The square lies far enough from the water for a beach in between.
    is.square = is.bay - is.villageDir * (is.bayRadius + is.squareRadius * 0.55f + is.beachWidth);
    is.townCentre = is.square;
    is.townHalf = glm::vec2(0.0f);
    is.townRound = is.squareRadius;
    if (ring) return;

    Drawing d{rng};
    switch (is.plan) {
    case StreetPlan::Strand: d.strand(n); break;
    case StreetPlan::Spine: d.spine(n); break;
    case StreetPlan::Terraces: d.terraces(n); break;
    default: d.fan(n); break;
    }
    const bool mirrored = rng.chance(0.5f);
    glm::vec2 lo(-22.0f, -20.0f), hi(22.0f, 22.0f);
    const glm::vec2 along{-is.villageDir.y, is.villageDir.x};
    auto toWorld = [&](glm::vec2 p) { return is.square + along * p.x - is.villageDir * p.y; };
    for (Street s : d.streets) {
        if (is.streetCount == is.streets.size()) break;
        if (mirrored) s.a.x = -s.a.x, s.b.x = -s.b.x;
        for (const glm::vec2 p : {s.a, s.b}) lo = glm::min(lo, p - kMargin), hi = glm::max(hi, p + kMargin);
        is.streets[is.streetCount++] = {toWorld(s.a), toWorld(s.b), s.width};
    }
    is.townRound = kMargin;
    is.townHalf = glm::max(0.5f * (hi - lo) - is.townRound, 0.0f);
    is.townCentre = toWorld(0.5f * (lo + hi));
}

float Island::townDistance(glm::vec2 p) const {
    const glm::vec2 d = p - townCentre;
    const glm::vec2 q = glm::abs(glm::vec2(glm::dot(d, glm::vec2(-villageDir.y, villageDir.x)), glm::dot(d, villageDir))) - townHalf;
    return glm::length(glm::max(q, 0.0f)) + std::min(std::max(q.x, q.y), 0.0f) - townRound;
}

float Island::bayDistance(glm::vec2 p) const {
    const glm::vec2 d = p - bay;
    return glm::length(d - villageDir * std::clamp(glm::dot(d, villageDir), 0.0f, radius)) - bayRadius;
}

bool Island::largeHarbour() const { return village && town().pier == PierKind::Grand; }

float Island::streetDistance(glm::vec2 p) const {
    float nearest = 1e9f;
    for (uint32_t i = 0; i < streetCount; ++i) {
        const Street& s = streets[i];
        const glm::vec2 ab = s.b - s.a;
        const float len2 = glm::dot(ab, ab), t = len2 > 1e-6f ? std::clamp(glm::dot(p - s.a, ab) / len2, 0.0f, 1.0f) : 0.0f;
        nearest = std::min(nearest, glm::length(p - s.a - ab * t) - 0.5f * s.width);
    }
    return nearest;
}

const SettlementType& Island::town() const { return settlementTypes()[settlement]; }

} // namespace ocean
