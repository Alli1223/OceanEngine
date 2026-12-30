#include "engine/world/HouseType.hpp"
#include "engine/world/IslandFeatures.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

// Puts up a village: pier, houses, market, lamps. Where the streets run was decided with the island (Settlement.cpp).
namespace ocean {

namespace {

constexpr float kTwoPi = glm::two_pi<float>();
constexpr float kDeck = 1.15f, kSection = 4.0f; // of a pier

glm::vec2 facing(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }

PropKind pickVariant(Rng& rng, const std::vector<FloraVariant>& variants) {
    float total = 0.0f;
    for (const FloraVariant& v : variants) total += v.weight;
    float x = rng.uniform() * total;
    for (const FloraVariant& v : variants)
        if ((x -= v.weight) < 0.0f) return v.kind;
    return variants.back().kind;
}


struct Village {
    LayoutContext& ctx;
    const VillageStyle& style;
    const Island& is = ctx.island;
    const SettlementType& size = is.town();
    Rng& rng = ctx.rng;
    const glm::vec2 sea = is.villageDir, along{-sea.y, sea.x}, square = is.square;
    const float seaAngle = std::atan2(sea.y, sea.x);
    struct Plot {
        glm::vec2 centre;
        float radius;
    };
    std::vector<Plot> plots{};
    std::vector<Townsperson> barbers{};
    std::optional<Townsperson> master{}; // of the harbour
    float lastGround = 0.0f; // what the house built last stands on
    float start = 0.0f; // of the pier, from the square
    glm::vec2 root{0.0f};

    bool taken(glm::vec2 p, float radius) const {
        return std::ranges::any_of(plots, [&](const Plot& q) { return glm::length(p - q.centre) < q.radius + radius; });
    }
    glm::vec2 toStreet(glm::vec2 p) const { // the nearest point on the edge of a street
        glm::vec2 best = square;
        float nearest = 1e9f;
        for (uint32_t i = 0; i < is.streetCount; ++i) {
            const Street& s = is.streets[i];
            const glm::vec2 ab = s.b - s.a;
            const glm::vec2 q = s.a + ab * std::clamp(glm::dot(p - s.a, ab) / std::max(glm::dot(ab, ab), 1e-3f), 0.0f, 1.0f);
            const float d = glm::length(p - q);
            if (d - 0.5f * s.width < nearest) nearest = d - 0.5f * s.width, best = d > 0.1f ? q + (p - q) * std::min(0.5f * s.width / d, 1.0f) : q;
        }
        return best;
    }

    // --- Pier: from the top of the beach to water deep enough for ships
    void lampOn(glm::vec2 post, glm::vec2 arm, float height = kDeck) { ctx.lantern({post.x, height, post.y}, std::atan2(-arm.y, arm.x)); }
    void bollards(glm::vec2 p, float yaw) { ctx.place(PropKind::Bollard, {p.x, kDeck, p.y}, yaw); }

    // Rowing boats lie at the shallow end, where no ship can go, on the side given. on(): sections along, metres aside.
    template <class On> void boatPlaces(const On& on, float half, float side, int shore, int count) {
        for (float s = 1.0f; s < static_cast<float>(shore) + 1.0f && count > 0; s += 0.25f) {
            const auto spot = [&](float ahead) { return on(s + ahead / kSection, side * (half + 1.45f)); };
            if (std::ranges::any_of(std::array{-3.2f, 0.0f, 3.2f}, [&](float a) { return ctx.height(spot(a)) > -1.1f; })) continue;
            const glm::vec2 post = on(s + 3.6f / kSection, side * (half - 0.23f)), p = spot(0.0f);
            bollards(post, yawFacing(sea));
            ctx.layout.boats.push_back({{p.x, 0.0f, p.y}, std::atan2(sea.x, sea.y), {post.x, kDeck + 0.36f, post.y}});
            --count, s += 1.75f; // 8 m to the next
        }
    }

    void pier() {
        constexpr float kDeep = -4.8f; // a galleon draws 3.3 m
        constexpr int kBerth = 8;      // sections
        const bool grand = size.pier == PierKind::Grand;
        const float half = grand ? 3.75f : 1.25f;
        while (start < 90.0f && ctx.height(square + sea * start) > 0.95f) start += 0.5f;
        root = square + sea * (start - 1.0f);
        // Straight out until both sides are deep enough, then far enough for a galleon to lie there, bow to the sea.
        auto deep = [&](float s) {
            return std::ranges::all_of(std::array{-9.0f, -4.0f, 4.0f, 9.0f}, [&](float side) { return ctx.height(root + sea * s + along * (side + std::copysign(half - 1.25f, side))) < kDeep; });
        };
        int shore = 4;
        while (shore < 20 && !deep(kSection * static_cast<float>(shore))) ++shore;
        const int sections = shore + kBerth + (grand ? 3 : 0);
        const float yaw = yawFacing(sea);
        auto on = [&](float s, float side) { return root + sea * (kSection * s) + along * side; };
        for (int i = 0; i < sections; ++i) {
            const glm::vec2 p = on(static_cast<float>(i) + 0.5f, 0.0f);
            ctx.place(grand ? PropKind::PierDeck : PropKind::Dock, {p.x, kDeck, p.y}, yaw);
            if (i % 2 == 0) continue;
            for (const float side : {1.0f, -1.0f}) // lamp posts on alternating sides, arms over the deck; on a grand pier in pairs
                if (grand ? i % 4 == 1 : (i % 4 == 1) == (side > 0.0f)) lampOn(p + along * (side * (half - 0.15f)), -along * side);
        }
        for (int i = 0; i < sections; ++i) ctx.clear(on(static_cast<float>(i) + 0.5f, 0.0f), half + 3.5f); // no mangroves in the way
        const float last = static_cast<float>(sections);
        const glm::vec2 end = on(last, 0.0f);
        for (const float side : {-1.0f, 1.0f}) // lights for ships coming in
            lampOn(end - sea * 0.25f + along * (side * (half - 0.15f)), -along * side);
        ctx.placeOnGround(PropKind::Barrels, root - sea * 1.5f + along * (half + 1.45f), yaw, 0.9f);
        // Bollards along both edges, for ships to moor at.
        for (int i = shore - 2; i < shore + kBerth; ++i)
            for (const float side : {1.0f, -1.0f}) bollards(on(static_cast<float>(i) + 0.88f, side * (half - 0.23f)), yaw);
        const glm::vec2 berth = on(static_cast<float>(shore) + 0.5f * kBerth, half);
        ctx.layout.berth = Berth{{berth.x, kDeck, berth.y}, along, sea, kSection * (last - static_cast<float>(shore) - 0.5f * kBerth), grand ? 20.0f : 0.0f};
        ctx.layout.berths.push_back(*ctx.layout.berth);
        ctx.layout.piers.push_back({{root.x, kDeck, root.y}, sea, kSection * last, half});

        boatPlaces(on, half, -1.0f, shore, 2);
        // Arms at its head
        auto arm = [&](float side, int length) {
            const glm::vec2 from = end - sea * 1.25f + along * (side * half), way = along * side;
            for (int i = 0; i < length; ++i) {
                const glm::vec2 p = from + way * (kSection * (static_cast<float>(i) + 0.5f));
                ctx.place(PropKind::Dock, {p.x, kDeck, p.y}, yawFacing(way));
                if (i % 2 == 1) lampOn(p - sea * 1.1f, sea);
                bollards(p + way * 1.4f + sea * 1.02f, yaw);
            }
            ctx.layout.piers.push_back({{from.x, kDeck, from.y}, way, kSection * static_cast<float>(length), 1.25f});
        };
        if (size.pier == PierKind::Hooked) arm(-1.0f, rng.rangeInt(2, 4)); // on the side where no big ship lies
        if (!grand) return;
        for (const float side : {-1.0f, 1.0f}) arm(side, 5);
        ctx.layout.head = Berth{{end.x, kDeck, end.y}, sea, along, half + 5.0f * kSection, 0.0f, true}; // behind the arms a ship is hard to get out
        const glm::vec2 gate = on(0.6f, 0.0f);
        ctx.place(PropKind::PierGate, {gate.x, kDeck, gate.y}, yaw);
        for (const float side : {-1.0f, 1.0f}) ctx.light({gate.x + along.x * side * 3.0f, kDeck + 3.0f, gate.y + along.y * side * 3.0f}, {.radius = 11.0f, .intensity = 3.0f});
        const glm::vec2 crane = on(static_cast<float>(shore) - 0.5f, -2.3f);
        ctx.place(PropKind::HarbourCrane, {crane.x, kDeck, crane.y}, yawFacing(-along));
        // Along it: benches, cargo, and lights from lamp to lamp
        for (float s = 1.8f; s < last - 2.0f; s += 4.0f) {
            const glm::vec2 seat = on(s, -2.9f), cargo = on(s + 1.6f, 2.6f);
            if (std::abs(s - static_cast<float>(shore) + 0.5f) > 1.2f) ctx.place(PropKind::TownBench, {seat.x, kDeck, seat.y}, yawFacing(along));
            if (s + 1.6f < static_cast<float>(shore) - 1.0f) ctx.place(PropKind::Barrels, {cargo.x, kDeck, cargo.y}, rng.range(0.0f, kTwoPi), 0.75f);
        }
        for (const float side : {-1.0f, 1.0f})
            for (float s = 1.5f; s + 4.0f < last; s += 4.0f) {
                const glm::vec2 a = on(s, side * (half - 0.15f)), b = on(s + 4.0f, side * (half - 0.15f));
                ctx.strung(style.strings[static_cast<int>(s) % 8 == 1 ? 0 : 1], {a.x, kDeck + 2.3f, a.y}, {b.x, kDeck + 2.3f, b.y});
            }
    }

    // --- Another pier, plain and straight, with room for a ship on its outer side
    void quay(float aside) {
        constexpr float kDeep = -4.8f, kHalf = 1.25f;
        constexpr int kBerth = 8;
        const float outer = aside < 0.0f ? -1.0f : 1.0f;
        float from = 0.0f;
        while (from < 140.0f && ctx.height(square + along * aside + sea * from) > 0.95f) from += 0.5f;
        const glm::vec2 foot = square + along * aside + sea * (from - 1.0f);
        auto on = [&](float s, float side) { return foot + sea * (kSection * s) + along * side; };
        auto deep = [&](int s) { return std::ranges::all_of(std::array{2.0f, 6.0f, 11.0f}, [&](float side) { return ctx.height(on(static_cast<float>(s), outer * side)) < kDeep; }); };
        int shore = 3;
        while (shore < 24 && !(deep(shore) && deep(shore + kBerth / 2) && deep(shore + kBerth))) ++shore;
        if (shore == 24) return; // no use to anybody
        const int sections = shore + kBerth;
        const float yaw = yawFacing(sea);
        for (int i = 0; i < sections; ++i) {
            const glm::vec2 p = on(static_cast<float>(i) + 0.5f, 0.0f);
            ctx.place(PropKind::Dock, {p.x, kDeck, p.y}, yaw);
            ctx.clear(p, kHalf + 3.5f);
            if (i % 4 == 1) lampOn(p - along * (outer * (kHalf - 0.15f)), along * outer);
            if (i >= shore - 2)
                for (const float side : {1.0f, -1.0f}) bollards(on(static_cast<float>(i) + 0.88f, side * (kHalf - 0.23f)), yaw);
        }
        boatPlaces(on, kHalf, -outer, shore, 1);
        const auto last = static_cast<float>(sections);
        for (const float side : {-1.0f, 1.0f}) lampOn(on(last, side * (kHalf - 0.15f)) - sea * 0.25f, -along * side);
        const glm::vec2 berth = on(static_cast<float>(shore) + 0.5f * kBerth, outer * kHalf);
        ctx.layout.berths.push_back({{berth.x, kDeck, berth.y}, along * outer, sea, kSection * 0.5f * kBerth});
        ctx.layout.piers.push_back({{foot.x, kDeck, foot.y}, sea, kSection * last, kHalf});
    }

    // --- Houses
    // way: where its path leads, instead of the nearest street. shore: down on the beach
    bool build(const HouseType& type, glm::vec2 p, float yaw, std::optional<glm::vec2> way = std::nullopt, bool shore = false) {
        const float footprint = type.footprint();
        const glm::vec2 front = facing(yaw), side{front.y, -front.x};
        // It stands level: on the highest corner, with its foundations reaching down to the lowest.
        float low = 1e9f, high = -1e9f;
        for (const float x : {-1.0f, 0.0f, 1.0f})
            for (const float z : {-1.0f, 0.0f, 1.0f}) {
                const float h = ctx.height(p + side * (x * type.half.x) + front * (z * type.half.y));
                low = std::min(low, h), high = std::max(high, h);
            }
        if (low < (shore ? 0.80f : 1.35f) || high - low > (shore ? 1.25f : 0.85f)) return false;
        const float ground = std::max(high - 0.3f * type.floor, ctx.height(p) - 0.1f);
        lastGround = ground;
        plots.push_back({p, footprint});
        const glm::vec2 door = ctx.house(type, {p.x, ground, p.y}, yaw);
        for (const Furnishing& f : type.furniture) // a barber stands behind their chair
            if (f.kind == Furniture::BarberChair) {
                const glm::vec2 local = glm::vec2(f.at.x, f.at.z) - 0.70f * facing(f.yaw), at = p + side * local.x + front * local.y;
                barbers.push_back({TownRole::Barber, {at.x, ground + f.at.y, at.y}, yaw + f.yaw, hashCombine(is.seed, 90 + static_cast<uint32_t>(plots.size()))});
            }

        // A path to the street or the square
        const glm::vec2 home = way ? *way : is.streetCount ? toStreet(door) : square + glm::normalize(door - square) * 8.0f, step = home - door;
        const float far = glm::length(step);
        for (float s = 0.5f; s < far; s += 1.55f) {
            const glm::vec2 q = door + step * (s / far);
            ctx.placeOnGround(PropKind::PavingStones, q, yawFacing(step) + rng.range(-0.12f, 0.12f), 1.0f, 0.0f);
            ctx.clear(q, 0.7f);
        }
        // Flowers and vegetables by the door, and the things of the house along its sides
        const float wall = type.half.y + type.porch, doorAt = type.mainDoor().at;
        for (const float s : {-1.0f, 1.0f}) {
            const float reach = s * type.half.x - doorAt; // room between the steps and the corner
            if (!style.gardens.empty() && std::abs(reach) > 2.3f && rng.chance(0.8f)) {
                const PropKind kind = style.gardens[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(style.gardens.size()) - 1))];
                const bool bed = kind == PropKind::FlowerBed;
                const glm::vec2 q = p + side * (s * type.half.x - s * (bed ? 0.9f : 0.6f)) + front * (wall + (bed ? 0.62f : 1.7f));
                if (is.streetDistance(q) < (bed ? 0.4f : 1.2f)) continue;
                ctx.placeOnGround(kind, q, yaw, bed ? std::min(1.0f, (std::abs(reach) - 1.0f) / 2.0f) : 0.8f);
                ctx.clear(q, 1.3f);
            }
            if (style.clutter.empty() || !rng.chance(0.7f)) continue;
            const PropKind kind = style.clutter[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(style.clutter.size()) - 1))];
            const bool flat = kind == PropKind::WoodPile; // stands against the wall
            const glm::vec2 q = p + side * (s * (type.half.x + (flat ? 0.55f : 1.35f))) + front * rng.range(-0.8f, 0.8f);
            if (is.streetDistance(q) < 1.0f) continue;
            if (std::ranges::any_of(plots, [&](const Plot& other) { return other.centre != p && glm::length(q - other.centre) < other.radius + 0.4f; })) continue;
            ctx.placeOnGround(kind, q, yaw + s * 0.5f * glm::pi<float>());
            ctx.clear(q, 1.6f);
            if (kind == PropKind::Torch)
                ctx.light({q.x, ctx.height(q) + 2.05f, q.y}, {.color = {1.0f, 0.5f, 0.17f}, .radius = 10.0f, .intensity = 6.0f, .flicker = 1.0f});
        }
        return true;
    }

    // --- The harbour master's office, on the beach beside the pier, and a paved way from there up to the square
    void harbour() {
        if (size.pier == PierKind::Plain) return; // only in towns
        const HouseType& type = *houseType(PropKind::HarbourOffice);
        const float half = size.pier == PierKind::Grand ? 3.75f : 1.25f, inland = start - 1.0f;
        const auto on = [&](float back, float aside) { return root - sea * back + along * aside; };
        for (float back = 4.5f; back < std::min(inland - 12.0f - type.footprint(), 30.0f) && !master; back += 0.75f) // as near to the water as it can stand
            for (const float side : {1.0f, -1.0f}) { // the merchant is on the other side
                const float aside = side * (half + type.half.y + type.porch + 3.4f);
                const glm::vec2 p = on(back, aside);
                if (is.streetDistance(p) < type.footprint()) continue;
                const float yaw = yawFacing(-along * side);
                const size_t before = plots.size();
                if (!build(type, p, yaw, on(back, side * 1.2f), true)) continue;
                const glm::vec2 front = facing(yaw), stand = p - front * 1.55f; // behind the counter
                master = Townsperson{TownRole::HarbourMaster, {stand.x, lastGround + type.floor, stand.y}, yaw, hashCombine(is.seed, 82)};
                plots[before].radius = type.footprint() + 0.6f;
                // Out in front, towards the water: a boat on the sand, and somewhere to sit and watch the ships
                const glm::vec2 boat = p + sea * (type.half.x + 2.6f) + along * side * 1.2f, seat = p + sea * (type.half.x + 0.75f) - along * side * 1.6f;
                if (ctx.height(boat) > 0.35f) ctx.placeOnGround(PropKind::Rowboat, boat, yawFacing(sea) + 0.4f * side, 1.0f, 0.05f), ctx.clear(boat, 2.5f);
                ctx.placeOnGround(PropKind::TownBench, seat, yawFacing(sea));
                const glm::vec2 cask = p - sea * (type.half.x + 0.9f) - along * side * 1.4f;
                ctx.placeOnGround(PropKind::Barrels, cask, yaw, 0.85f);
                const glm::vec2 lamp = on(back - type.half.x - 0.6f, side * (half + 1.0f));
                if (ctx.height(lamp) > 0.6f) lampOn(lamp, -along * side, ctx.height(lamp) - 0.05f);
                break;
            }
        if (!master) return;
        for (float s = 0.4f; s < inland - 9.2f; s += 1.55f) // two stones wide, from the planks of the pier to the square
            for (const float k : {-0.68f, 0.68f}) {
                const glm::vec2 q = on(s, k);
                ctx.placeOnGround(PropKind::PavingStones, q, yawFacing(sea) + rng.range(-0.1f, 0.1f), 1.1f, 0.0f);
                ctx.clear(q, 1.6f);
            }
    }

    void houses() {
        // Which house comes next: a tavern and a shop first, in a town more of them later on
        size_t landmark = 0, turn = 0;
        std::array<PropKind, 3> lately{PropKind::Count, PropKind::Count, PropKind::Count};
        const auto wanted = static_cast<size_t>(is.houses);
        auto next = [&]() -> const HouseType* {
            const bool special = landmark < style.landmarks.size() ? landmark * 2 < wanted : !style.landmarks.empty() && plots.size() >= 8 * landmark;
            PropKind kind = PropKind::Count;
            if (special) kind = style.landmarks[landmark++ % style.landmarks.size()];
            else
                for (int tries = 0; tries < 6; ++tries) // not the same again and again
                    if (kind = pickVariant(rng, style.houses); std::ranges::find(lately, kind) == lately.end()) break;
            lately[turn++ % lately.size()] = kind;
            return houseType(kind);
        };
        if (is.streetCount == 0) { // in rings around the square, open towards the sea
            const HouseType* type = nullptr;
            int misses = 0;
            for (int attempt = 0; attempt < 420 && plots.size() < wanted; ++attempt) {
                if (!type) type = next(), misses = 0;
                else if (++misses > 60) { // no room for this one
                    type = nullptr;
                    continue;
                }
                const float ring = std::min(1.0f, 0.4f * static_cast<float>(attempt) / 100.0f), radius = type->footprint(); // outwards as it fills up
                const float r = std::lerp(10.8f + radius, is.squareRadius * 0.98f + 2.0f, ring) + rng.range(-0.6f, 1.6f);
                const float a = seaAngle + rng.range(0.55f, kTwoPi - 0.55f);
                const glm::vec2 p = square + glm::vec2(std::cos(a), std::sin(a)) * r;
                if (taken(p, radius + 0.8f)) continue;
                if (build(*type, p, yawFacing(square - p) + rng.range(-0.2f, 0.2f))) type = nullptr;
            }
            return;
        }
        // Along both sides of every street, from the square outwards
        struct Front {
            glm::vec2 at, out; // on the edge of the street, and away from it
            float order;
        };
        std::vector<Front> fronts;
        for (uint32_t i = 0; i < is.streetCount; ++i) {
            const Street& s = is.streets[i];
            if (s.square()) continue;
            const float length = glm::length(s.b - s.a);
            const glm::vec2 d = (s.b - s.a) / length, side{-d.y, d.x};
            for (float t = 0.5f; t < length; t += 1.6f)
                for (const float k : {-1.0f, 1.0f}) {
                    const glm::vec2 at = s.a + d * t + side * (k * 0.5f * s.width);
                    fronts.push_back({at, side * k, glm::length(at - square) + rng.range(0.0f, 14.0f)});
                }
        }
        std::ranges::sort(fronts, {}, &Front::order);
        std::vector<uint8_t> gone(fronts.size(), 0);
        for (int misses = 0; plots.size() < wanted && misses < 12;) {
            const HouseType& type = *next();
            const float radius = type.footprint(), setback = type.half.y + type.porch + 1.0f + 0.9f * type.floor + rng.range(0.0f, 1.6f);
            bool found = false;
            for (size_t i = 0; i < fronts.size() && !found; ++i) {
                if (gone[i]) continue;
                const glm::vec2 p = fronts[i].at + fronts[i].out * setback;
                if (glm::length(p - square) < 11.5f + radius || taken(p, radius + 0.3f)) {
                    gone[i] = taken(p, 4.0f);
                    continue;
                }
                const glm::vec2 side{-fronts[i].out.y, fronts[i].out.x}; // clear of other streets at its corners
                bool free = true;
                for (const float x : {-1.0f, -0.5f, 0.0f, 0.5f, 1.0f}) // close enough together for the end of a lane not to slip through
                    for (const float z : {-1.0f, -0.4f, 0.3f, 1.0f}) free = free && is.streetDistance(p + side * (x * (type.half.x + 0.7f)) + fronts[i].out * (z * (type.half.y + 0.3f))) > 0.35f;
                if (!free) continue;
                found = build(type, p, yawFacing(-fronts[i].out) + rng.range(-0.06f, 0.06f));
                gone[i] = 1;
            }
            misses += !found;
        }
    }

    // --- Somewhere to try out a weapon: targets at the end of a strip of open ground
    void range() {
        constexpr float kLane = 13.0f, kHalf = 2.6f;
        for (float r = 15.0f; r < 60.0f; r += 1.5f)
            for (int i = 0; i < 40; ++i) { // from beside the landward side of the square outwards
                const float a = seaAngle + (i % 2 ? 1.0f : -1.0f) * (0.75f + 0.12f * static_cast<float>(i / 2));
                const glm::vec2 way{std::cos(a), std::sin(a)}, side{-way.y, way.x}, end = square + way * r;
                const float ground = ctx.height(end);
                auto open = [&](glm::vec2 p, float gap) {
                    return std::abs(ctx.height(p) - ground) < 1.1f && ctx.height(p) > 1.3f && !taken(p, gap) && (!is.streetCount || is.streetDistance(p) > 0.8f);
                };
                bool good = true;
                for (float s = -1.0f; good && s < std::min(kLane, r - 8.5f); s += 1.5f)
                    for (const float k : {-kHalf, 0.0f, kHalf}) good = good && open(end - way * s + side * k, 0.6f);
                if (!good || ctx.slope(end) > 0.12f) continue;
                for (const float k : {-1.7f, 0.0f, 1.7f}) {
                    const glm::vec2 p = end + side * k;
                    const float yaw = yawFacing(-way);
                    ctx.placeOnGround(k == 0.0f ? PropKind::TrainingDummy : PropKind::ArcheryTarget, p, yaw, 1.0f, 0.03f);
                    if (k != 0.0f) ctx.layout.targets.push_back({{p.x, ctx.height(p) + 1.07f, p.y}, yaw});
                }
                for (float s = 0.0f; s < kLane; s += 3.0f) ctx.clear(end - way * s, kHalf + 1.0f);
                return;
            }
    }

    // --- Market square, with whoever trades there
    void marketSquare() {
        std::vector<PropKind> market;
        for (int i = 0; i < size.stalls && !style.market.empty(); ++i) market.push_back(style.market[static_cast<size_t>(i) % style.market.size()]);
        if (static_cast<size_t>(size.stalls) == 3 && style.market.size() < 3) market.resize(style.market.size());
        const bool festoons = style.festoons && rng.chance(size.festoons);
        const float dockYaw = yawFacing(sea);
    // --- On the square: benches round the middle, stalls, and lights strung overhead -------
        auto around = [&](float angle, float radius) { return square + glm::vec2(std::cos(angle), std::sin(angle)) * radius; };
        for (int i = 0; i < 3; ++i) {
            const glm::vec2 p = around(seaAngle + kTwoPi * (static_cast<float>(i) + 0.5f) / 3.0f, 3.3f);
            ctx.placeOnGround(PropKind::TownBench, p, yawFacing(square - p));
        }
        for (size_t i = 0; i < market.size(); ++i) {
            const float a = seaAngle + 1.18f + (kTwoPi - 2.36f) * (static_cast<float>(i) + 0.5f) / static_cast<float>(market.size());
            const glm::vec2 p = around(a, 7.0f);
            ctx.placeOnGround(market[i], p, yawFacing(square - p) + rng.range(-0.15f, 0.15f));
            if (market[i] == PropKind::Cart) continue;
            const glm::vec2 lamp = p + glm::normalize(square - p) * 0.55f;
            ctx.light({lamp.x, ctx.height(p) + 1.9f, lamp.y}, {.radius = 6.5f, .intensity = 1.6f});
        }
        { // the treasure trader, next to the stall nearest the sea
            const float a = seaAngle + (market.empty() ? 1.0f : 1.18f + (kTwoPi - 2.36f) * 0.5f / static_cast<float>(market.size()) - 0.26f * std::min(1.0f, 3.0f / static_cast<float>(market.size())));
            const glm::vec2 p = around(a, 6.2f);
            ctx.layout.people.push_back({TownRole::TreasureTrader, {p.x, ctx.height(p), p.y}, yawFacing(square - p), hashCombine(is.seed, 77)});
            // and across the square, somebody who sells furniture
            const glm::vec2 q = around(2.0f * seaAngle - a, 6.2f);
            ctx.layout.people.push_back({TownRole::FurnitureSeller, {q.x, ctx.height(q), q.y}, yawFacing(square - q), hashCombine(is.seed, 78)});
        }
        { // The weaponsmith, on the seaward side: the first thing armed visitors come to
            const glm::vec2 stall = around(seaAngle - 0.62f, 7.1f), stand = around(seaAngle - 0.36f, 6.4f);
            ctx.placeOnGround(PropKind::WeaponStall, stall, yawFacing(square - stall));
            const glm::vec2 lamp = stall + glm::normalize(square - stall) * 0.55f;
            ctx.light({lamp.x, ctx.height(stall) + 1.9f, lamp.y}, {.radius = 6.5f, .intensity = 1.6f});
            ctx.layout.people.push_back({TownRole::Weaponsmith, {stand.x, ctx.height(stand), stand.y}, yawFacing(square - stand), hashCombine(is.seed, 81)});
        }
        range();
        if (festoons && style.centrepiece != PropKind::Campfire)
            ctx.light({square.x, ctx.height(square) + 2.9f, square.y}, {.color = {1.0f, 0.60f, 0.27f}, .radius = 12.0f, .intensity = 5.0f, .flicker = 0.05f});
        const glm::vec2 post = around(seaAngle + 0.36f, 8.2f);
        ctx.placeOnGround(PropKind::SignPost, post, dockYaw);
        { // The merchant, at the landward end of the pier: nobody carries a crate further than they must
            const glm::vec2 board = root - sea * 2.6f - along * 3.1f, stand = root - sea * 1.7f - along * 2.0f, face = glm::normalize(1.2f * along - sea);
            ctx.placeOnGround(PropKind::NoticeBoard, board, yawFacing(along));
            ctx.clear(stand, 2.6f);
            ctx.layout.people.push_back({TownRole::Merchant, {stand.x, std::max(ctx.height(stand), 0.0f), stand.y}, yawFacing(face), hashCombine(is.seed, 79)});
        }
        if (festoons) {
            constexpr int kPoles = 6;
            std::array<glm::vec3, kPoles> hook{};
            for (int i = 0; i < kPoles; ++i) {
                const glm::vec2 p = around(seaAngle + kTwoPi * (static_cast<float>(i) + 0.5f) / kPoles, 8.9f);
                ctx.placeOnGround(style.pole, p, 0.0f, 1.0f, 0.0f);
                hook[static_cast<size_t>(i)] = {p.x, ctx.height(p) + 3.25f, p.y};
            }
            for (size_t i = 0; i < kPoles; ++i) {
                const glm::vec3 a = hook[i], b = hook[(i + 1) % kPoles];
                ctx.strung(style.strings[i % 2], a, b);
                if (i < kPoles / 2) { // and across the middle
                    const glm::vec3 far = hook[i + kPoles / 2], top = 0.5f * (a + far) + glm::vec3(0.0f, 0.35f, 0.0f);
                    if (style.centrepiece == PropKind::Campfire) continue; // not over an open fire
                    ctx.strung(style.strings[0], a, top);
                    ctx.strung(style.strings[0], far, top);
                }
                if (i % 2 == 0) {
                    const glm::vec3 lamp = 0.5f * (a + b) - glm::vec3(0.0f, 0.6f, 0.0f);
                    ctx.light(lamp, {.color = {1.0f, 0.60f, 0.27f}, .radius = 8.0f, .intensity = 2.2f, .flicker = 0.05f});
                }
            }
        }
        const int posts = festoons ? 3 : 6; // the strings of lights do most of it
        for (int i = 0; i < posts; ++i) {
            const float a = seaAngle + kTwoPi * (static_cast<float>(i) + 0.5f) / static_cast<float>(posts);
            const glm::vec2 d{std::cos(a), std::sin(a)}, p = square + d * 10.2f;
            ctx.lantern({p.x, ctx.height(p) - 0.05f, p.y}, std::atan2(d.y, -d.x)); // arms point inwards
        }
    }

    // --- A well under strings of lights, further into the town
    void littleSquare(glm::vec2 at, float width) {
        ctx.placeOnGround(style.centrepiece == PropKind::Campfire ? PropKind::Well : style.centrepiece, at, rng.range(0.0f, kTwoPi));
        const float turn = rng.range(0.0f, kTwoPi), r = 0.5f * width - 0.8f;
        std::array<glm::vec3, 4> hook{};
        for (size_t i = 0; i < 4; ++i) {
            const float a = turn + 0.25f * kTwoPi * static_cast<float>(i);
            const glm::vec2 p = at + glm::vec2(std::cos(a), std::sin(a)) * r, seat = at + glm::vec2(std::cos(a + 0.785f), std::sin(a + 0.785f)) * (r - 2.2f);
            ctx.placeOnGround(style.pole, p, 0.0f, 1.0f, 0.0f);
            hook[i] = {p.x, ctx.height(p) + 3.25f, p.y};
            if (i < 3) ctx.placeOnGround(PropKind::TownBench, seat, yawFacing(at - seat));
            else if (!style.market.empty()) {
                ctx.placeOnGround(style.market.back(), seat, yawFacing(at - seat));
                ctx.light({seat.x, ctx.height(seat) + 1.9f, seat.y}, {.radius = 6.5f, .intensity = 1.6f});
            }
        }
        for (size_t i = 0; i < 4; ++i) ctx.strung(style.strings[1 - i % 2], hook[i], hook[(i + 1) % 4]);
        ctx.light({at.x, ctx.height(at) + 3.0f, at.y}, {.color = {1.0f, 0.60f, 0.27f}, .radius = 13.0f, .intensity = 4.5f, .flicker = 0.05f});
        ctx.clear(at, 0.5f * width);
    }

    // --- Paving, lamps and things left standing about
    void streets() {
        float lamp = 9.0f, thing = 5.0f, turnOf = 1.0f;
        for (uint32_t i = 0; i < is.streetCount; ++i) {
            const Street& s = is.streets[i];
            if (s.square()) {
                littleSquare(s.a, s.width);
                continue;
            }
            const float length = glm::length(s.b - s.a);
            const glm::vec2 d = (s.b - s.a) / length, side{-d.y, d.x};
            for (float t = 0.0f; t < length; t += 3.0f) ctx.clear(s.a + d * t, 0.5f * s.width + 0.7f);
            auto open = [&](glm::vec2 p, float gap) { // no house, door or other street there
                if (glm::length(p - square) < 12.0f || taken(p, gap)) return false;
                for (uint32_t k = 0; k < is.streetCount; ++k) {
                    const Street& o = is.streets[k];
                    if (k == i) continue;
                    const glm::vec2 ab = o.b - o.a;
                    const glm::vec2 q = o.a + ab * std::clamp(glm::dot(p - o.a, ab) / std::max(glm::dot(ab, ab), 1e-3f), 0.0f, 1.0f);
                    if (glm::length(p - q) < 0.5f * o.width + (o.b == s.a || o.a == s.b ? -0.2f : gap)) return false;
                }
                return ctx.height(p) > 1.3f;
            };
            if (size.paved && s.width > 4.3f)
                for (float t = 0.75f; t < length; t += 1.55f)
                    for (const float k : {-0.62f, 0.62f}) {
                        const glm::vec2 p = s.a + d * t + side * k;
                        if (glm::length(p - square) > 9.5f) ctx.placeOnGround(PropKind::PavingStones, p, yawFacing(d) + rng.range(-0.1f, 0.1f), 1.1f, 0.0f);
                    }
            for (lamp -= length; lamp < 0.0f; lamp += size.lamps) {
                const glm::vec2 p = s.b + d * lamp + side * (turnOf * (0.5f * s.width + 0.15f));
                if (!open(p, -0.5f)) continue;
                const glm::vec2 arm = -side * turnOf;
                lampOn(p, arm, ctx.height(p) - 0.05f);
                turnOf = -turnOf;
            }
            for (thing -= length; thing < 0.0f; thing += rng.range(9.0f, 17.0f)) {
                const float k = rng.chance(0.5f) ? 1.0f : -1.0f;
                const glm::vec2 p = s.b + d * thing + side * (k * (0.5f * s.width + 0.75f));
                if (!open(p, 0.5f) || !ctx.isClear(p, -0.5f)) continue;
                const float pick = rng.uniform();
                const PropKind kind = pick < 0.35f ? PropKind::TownBench : pick < 0.6f ? PropKind::Barrels : pick < 0.8f ? PropKind::FlowerBed : PropKind::Cart;
                ctx.placeOnGround(kind, p, yawFacing(-side * k), kind == PropKind::Barrels ? 0.8f : 1.0f);
                ctx.clear(p, 1.5f);
            }
        }
    }

    // --- The way down to the pier, and the beach
    void beach() {
        const float dockYaw = yawFacing(sea);
        if (style.gate != PropKind::Count) { // one walks up through it
            const glm::vec2 p = square + sea * std::clamp(0.55f * start, 12.5f, 22.0f);
            float low = ctx.height(p);
            for (const float side : {-1.7f, 1.7f}) low = std::min(low, ctx.height(p + along * side));
            if (!taken(p, 2.5f)) ctx.place(style.gate, {p.x, low, p.y}, dockYaw, 1.15f), ctx.clear(p, 3.0f);
        }
        for (float s = 17.0f; s < start - 2.0f; s += 9.0f) {
            const glm::vec2 p = square + sea * s + along * 2.3f;
            ctx.lantern({p.x, ctx.height(p) - 0.05f, p.y}, std::atan2(along.y, -along.x));
        }
        for (float s : {-34.0f, -21.0f, 21.0f, 34.0f}) {
            glm::vec2 p = square + along * s;
            for (int step = 0; step < 120 && ctx.height(p) > 1.35f; ++step) p += sea * 0.75f;
            const float h = ctx.height(p);
            if (h < 0.9f || h > 1.6f) continue;
            ctx.lantern({p.x, h - 0.05f, p.y}, std::atan2(-sea.y, sea.x));
        }
        if (style.beachedBoat)
            for (float s : {13.0f, -13.0f}) {
                glm::vec2 p = square + along * s;
                for (int step = 0; step < 120 && ctx.height(p) > 1.0f; ++step) p += sea * 0.75f;
                const float h = ctx.height(p);
                if (h < 0.6f || h > 1.2f) continue;
                ctx.placeOnGround(PropKind::Rowboat, p, dockYaw + 0.5f, 1.0f, 0.05f);
                ctx.clear(p, 2.5f);
                break;
            }
    }
};

} // namespace

void buildVillage(LayoutContext& ctx, const VillageStyle& style) {
    Village v{ctx, style};
    if (style.centrepiece == PropKind::Campfire) ctx.campfire(v.square);
    else ctx.placeOnGround(style.centrepiece, v.square, v.rng.range(0.0f, kTwoPi));
    if (style.campfire) ctx.campfire(v.square + v.along * 5.5f);
    ctx.clear(v.square, 8.5f);
    v.pier();
    const Rng asBefore = ctx.rng; // the rest of the village does not depend on how many piers there are
    for (const float aside : v.is.quays)
        if (aside != 0.0f) v.quay(aside);
    ctx.rng = asBefore;
    v.harbour();
    ctx.rng = asBefore; // nor on the harbour master
    v.houses();
    v.marketSquare();
    v.streets();
    v.beach();
    if (v.master) ctx.layout.people.push_back(*v.master);
    ctx.layout.people.insert(ctx.layout.people.end(), v.barbers.begin(), v.barbers.end());
}

} // namespace ocean
