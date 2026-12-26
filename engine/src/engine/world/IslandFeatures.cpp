#include "engine/world/IslandFeatures.hpp"
#include "engine/world/HouseType.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace ocean {

namespace {

constexpr float kTwoPi = glm::two_pi<float>();

glm::vec2 facing(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }

PropKind pickVariant(Rng& rng, const std::vector<FloraVariant>& variants) {
    float total = 0.0f;
    for (const FloraVariant& v : variants) total += v.weight;
    float x = rng.uniform() * total;
    for (const FloraVariant& v : variants)
        if ((x -= v.weight) < 0.0f) return v.kind;
    return variants.back().kind;
}

} // namespace

float yawFacing(glm::vec2 d) { return std::atan2(d.x, d.y); }

void LayoutContext::place(PropKind kind, glm::vec3 position, float yaw, float scale, float tint) {
    PropInstance inst;
    inst.positionScale = glm::vec4(position, scale);
    inst.rotation = yawQuaternion(yaw);
    inst.params = {rng.uniform(), tint, 1.0f, rng.range(0.0f, kTwoPi)};
    layout.props.push_back({kind, inst});
}

void LayoutContext::placeOnGround(PropKind kind, glm::vec2 p, float yaw, float scale, float sink) {
    place(kind, {p.x, height(p) - sink, p.y}, yaw, scale);
}

void LayoutContext::light(glm::vec3 position, const LightStyle& style) {
    PointLight l;
    l.position = position;
    l.color = style.color;
    l.radius = style.radius;
    l.intensity = style.intensity;
    l.flicker = style.flicker;
    l.dayFactor = style.dayFactor;
    l.seed = rng.uniform();
    layout.lights.push_back(l);
}

void LayoutContext::lantern(glm::vec3 position, float yaw) {
    place(PropKind::Lantern, position, yaw);
    // The lamp hangs from an arm along local +X.
    const glm::vec2 arm{std::cos(yaw), -std::sin(yaw)};
    light(position + glm::vec3(arm.x * 0.55f, 1.93f, arm.y * 0.55f));
    clear({position.x, position.z}, 1.2f);
}

void LayoutContext::campfire(glm::vec2 p) {
    placeOnGround(PropKind::Campfire, p, 0.0f, 1.0f, 0.0f);
    light({p.x, height(p) + 0.8f, p.y}, {.color = {1.0f, 0.42f, 0.12f}, .radius = 18.0f, .intensity = 10.0f, .flicker = 1.0f, .dayFactor = 0.3f});
    clear(p, 4.0f);
}

glm::vec2 LayoutContext::house(const HouseType& type, glm::vec3 position, float yaw) {
    place(type.outside, position, yaw);
    place(type.inside(), position, yaw);
    layout.props.back().instance.params = layout.props[layout.props.size() - 2].instance.params; // the same shade of paint
    const float c = std::cos(yaw), s = std::sin(yaw);
    auto toWorld = [&](glm::vec3 p) { return position + glm::vec3(c * p.x + s * p.z, p.y, -s * p.x + c * p.z); };
    for (PointLight l : houseLights(type)) {
        l.position = toWorld(l.position);
        l.seed = std::fmod(l.seed + rng.uniform(), 1.0f);
        layout.lights.push_back(l);
    }
    for (const Chimney& chimney : houseChimneys(type))
        if (rng.chance(0.75f)) place(PropKind::ChimneySmoke, toWorld(chimney.top + glm::vec3(0.0f, 0.4f, 0.0f)), yaw, chimney.pipe ? 0.6f : 1.0f);
    clear({position.x, position.z}, glm::length(type.half) + 0.6f);
    const glm::vec3 door = toWorld({type.mainDoor().at, 0.0f, type.half.y + type.porch + 0.32f * (type.floor / 0.24f) + 0.4f});
    clear({door.x, door.z}, 1.6f);
    return {door.x, door.z};
}

void LayoutContext::strung(PropKind kind, glm::vec3 from, glm::vec3 to) {
    const glm::vec3 d = to - from;
    const float length = glm::length(d);
    place(kind, from, 0.0f, length / 8.0f);
    layout.props.back().instance.rotation = multiplyQuaternions(yawQuaternion(yawFacing({d.x, d.z})), quaternionFromTo({0, 0, 1}, glm::vec3(0.0f, d.y, glm::length(glm::vec2(d.x, d.z)))));
}

bool LayoutContext::isClear(glm::vec2 p, float radius) const {
    return std::none_of(layout.clearings.begin(), layout.clearings.end(),
                        [&](const glm::vec3& c) { return glm::length(p - glm::vec2(c)) < c.z + radius; });
}

std::optional<glm::vec2> LayoutContext::findSpot(int tries, const std::function<std::optional<float>(glm::vec2, float)>& score) {
    std::optional<glm::vec2> best;
    float bestScore = 1e9f;
    for (int i = 0; i < tries; ++i) {
        const float a = rng.range(0.0f, kTwoPi), r = island.radius * 1.35f * std::sqrt(rng.uniform());
        const glm::vec2 p = island.center + glm::vec2(std::cos(a), std::sin(a)) * r;
        const float h = height(p);
        if (h < 0.5f || (island.village && glm::length(p - island.square) < island.squareRadius * 1.4f)) continue;
        const auto s = score(p, h);
        if (s && *s < bestScore) {
            bestScore = *s;
            best = p;
        }
    }
    return best;
}

void buildVillage(LayoutContext& ctx, const VillageStyle& style, int houses) {
    const Island& is = ctx.island;
    Rng& rng = ctx.rng;
    const glm::vec2 sea = is.villageDir, along{-sea.y, sea.x}, square = is.square;
    const float seaAngle = std::atan2(sea.y, sea.x);

    // --- Square -----------------------------------------------------------------------
    if (style.centrepiece == PropKind::Campfire) ctx.campfire(square);
    else ctx.placeOnGround(style.centrepiece, square, rng.range(0.0f, kTwoPi));
    if (style.campfire) ctx.campfire(square + along * 5.5f);
    ctx.clear(square, 8.5f);

    // --- Dock: from the top of the beach to water deep enough for ships ----------------
    constexpr float kDeck = 1.15f, kSection = 4.0f, kDeep = -4.8f; // a galleon draws 3.3 m
    constexpr int kBerth = 8; // sections
    float start = 0.0f;
    while (start < 90.0f && ctx.height(square + sea * start) > 0.95f) start += 0.5f;
    const glm::vec2 root = square + sea * (start - 1.0f);
    // Straight out until both sides are deep enough, then far enough for a galleon to lie there, bow to the sea.
    auto deep = [&](float s) {
        return std::ranges::all_of(std::array{-9.0f, -4.0f, 4.0f, 9.0f}, [&](float side) { return ctx.height(root + sea * s + along * side) < kDeep; });
    };
    int shore = 4;
    while (shore < 20 && !deep(kSection * static_cast<float>(shore))) ++shore;
    const int sections = shore + kBerth;
    const float dockYaw = yawFacing(sea);
    for (int i = 0; i < sections; ++i) {
        const glm::vec2 p = root + sea * (kSection * (static_cast<float>(i) + 0.5f));
        ctx.place(PropKind::Dock, {p.x, kDeck, p.y}, dockYaw);
        if (i % 2 == 1) { // lamp posts on alternating sides, arms over the deck
            const float side = i % 4 == 1 ? 1.0f : -1.0f;
            const glm::vec2 post = p + along * (side * 1.1f);
            const glm::vec2 arm = -along * side;
            ctx.lantern({post.x, kDeck, post.y}, std::atan2(-arm.y, arm.x));
        }
    }
    const glm::vec2 end = root + sea * (kSection * static_cast<float>(sections));
    for (const float side : {-1.0f, 1.0f}) { // lights for ships coming in
        const glm::vec2 post = end - sea * 0.25f + along * (side * 1.1f), arm = -along * side;
        ctx.lantern({post.x, kDeck, post.y}, std::atan2(-arm.y, arm.x));
    }
    ctx.placeOnGround(PropKind::Barrels, root - sea * 1.5f + along * 2.7f, dockYaw, 0.9f);
    // Bollards along both edges, for ships to moor at.
    for (int i = shore - 2; i < sections; ++i)
        for (const float side : {1.0f, -1.0f}) {
            const glm::vec2 p = root + sea * (kSection * (static_cast<float>(i) + 0.88f)) + along * (side * 1.02f);
            ctx.place(PropKind::Bollard, {p.x, kDeck, p.y}, dockYaw);
        }
    const glm::vec2 berth = end - sea * (0.5f * kSection * kBerth) + along * 1.25f;
    ctx.layout.berth = Berth{{berth.x, kDeck, berth.y}, along};

    // --- Houses in rings around the square, open towards the sea ------------------------
    struct Plot {
        glm::vec2 centre;
        float radius;
    };
    std::vector<Plot> plots;
    const int wanted = std::min(houses, static_cast<int>(is.squareRadius * is.squareRadius / 75.0f) + 2);
    const HouseType* next = nullptr;
    int misses = 0;
    size_t landmark = 0;
    for (int attempt = 0; attempt < 420 && static_cast<int>(plots.size()) < wanted; ++attempt) {
        if (!next) {
            const bool special = landmark < style.landmarks.size() && static_cast<int>(landmark) * 2 < wanted;
            next = houseType(special ? style.landmarks[landmark++] : pickVariant(rng, style.houses));
            misses = 0;
        } else if (++misses > 60) { // no room for this one
            next = nullptr;
            continue;
        }
        const float size = next->footprint();
        const float ring = std::min(1.0f, 0.4f * static_cast<float>(attempt) / 100.0f); // outwards as it fills up
        const float r = std::lerp(10.8f + size, is.squareRadius * 0.98f + 2.0f, ring) + rng.range(-0.6f, 1.6f);
        const float a = seaAngle + rng.range(0.55f, kTwoPi - 0.55f);
        const glm::vec2 p = square + glm::vec2(std::cos(a), std::sin(a)) * r;
        if (std::ranges::any_of(plots, [&](const Plot& q) { return glm::length(p - q.centre) < q.radius + size + 0.8f; })) continue;
        const float yaw = yawFacing(square - p) + rng.range(-0.2f, 0.2f);
        const glm::vec2 front = facing(yaw), side{front.y, -front.x};
        // It stands level: on the highest corner, with its foundations reaching down to the lowest.
        float low = 1e9f, high = -1e9f;
        for (const float x : {-1.0f, 0.0f, 1.0f})
            for (const float z : {-1.0f, 0.0f, 1.0f}) {
                const float h = ctx.height(p + side * (x * next->half.x) + front * (z * next->half.y));
                low = std::min(low, h), high = std::max(high, h);
            }
        if (low < 1.35f || high - low > 0.8f) continue;
        const float ground = std::max(high - 0.3f * next->floor, ctx.height(p) - 0.1f);
        plots.push_back({p, size});
        const glm::vec2 door = ctx.house(*next, {p.x, ground, p.y}, yaw);

        // A path to the square
        const glm::vec2 home = square + glm::normalize(door - square) * 8.0f, step = home - door;
        const float far = glm::length(step);
        for (float s = 0.5f; s < far; s += 1.55f) {
            const glm::vec2 q = door + step * (s / far);
            ctx.placeOnGround(PropKind::PavingStones, q, yawFacing(step) + rng.range(-0.12f, 0.12f), 1.0f, 0.0f);
            ctx.clear(q, 0.7f);
        }
        // Flowers and vegetables by the door, and the things of the house along its sides
        const float wall = next->half.y + next->porch, doorAt = next->mainDoor().at;
        for (const float s : {-1.0f, 1.0f}) {
            const float reach = s * next->half.x - doorAt; // room between the steps and the corner
            if (!style.gardens.empty() && std::abs(reach) > 2.3f && rng.chance(0.8f)) {
                const PropKind kind = style.gardens[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(style.gardens.size()) - 1))];
                const bool bed = kind == PropKind::FlowerBed;
                const glm::vec2 q = p + side * (s * next->half.x - s * (bed ? 0.9f : 0.6f)) + front * (wall + (bed ? 0.62f : 1.7f));
                ctx.placeOnGround(kind, q, yaw, bed ? std::min(1.0f, (std::abs(reach) - 1.0f) / 2.0f) : 0.8f);
                ctx.clear(q, 1.3f);
            }
            if (style.clutter.empty() || !rng.chance(0.7f)) continue;
            const PropKind kind = style.clutter[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(style.clutter.size()) - 1))];
            const bool flat = kind == PropKind::WoodPile; // stands against the wall
            const glm::vec2 q = p + side * (s * (next->half.x + (flat ? 0.55f : 1.35f))) + front * rng.range(-0.8f, 0.8f);
            if (std::ranges::any_of(plots, [&](const Plot& other) { return other.centre != p && glm::length(q - other.centre) < other.radius + 0.4f; })) continue;
            ctx.placeOnGround(kind, q, yaw + s * 0.5f * glm::pi<float>());
            ctx.clear(q, 1.6f);
            if (kind == PropKind::Torch)
                ctx.light({q.x, ctx.height(q) + 2.05f, q.y}, {.color = {1.0f, 0.5f, 0.17f}, .radius = 10.0f, .intensity = 6.0f, .flicker = 1.0f});
        }
        next = nullptr;
    }

    // --- On the square: benches round the middle, stalls, and lights strung overhead -------
    auto around = [&](float angle, float radius) { return square + glm::vec2(std::cos(angle), std::sin(angle)) * radius; };
    for (int i = 0; i < 3; ++i) {
        const glm::vec2 p = around(seaAngle + kTwoPi * (static_cast<float>(i) + 0.5f) / 3.0f, 3.3f);
        ctx.placeOnGround(PropKind::TownBench, p, yawFacing(square - p));
    }
    for (size_t i = 0; i < style.market.size(); ++i) {
        const float a = seaAngle + 1.18f + (kTwoPi - 2.36f) * (static_cast<float>(i) + 0.5f) / static_cast<float>(style.market.size());
        const glm::vec2 p = around(a, 7.0f);
        ctx.placeOnGround(style.market[i], p, yawFacing(square - p) + rng.range(-0.15f, 0.15f));
        if (style.market[i] == PropKind::Cart) continue;
        const glm::vec2 lamp = p + glm::normalize(square - p) * 0.55f;
        ctx.light({lamp.x, ctx.height(p) + 1.9f, lamp.y}, {.radius = 6.5f, .intensity = 1.6f});
    }
    { // the treasure trader, next to the stall nearest the sea
        const float a = seaAngle + (style.market.empty() ? 1.0f : 1.18f + (kTwoPi - 2.36f) * 0.5f / static_cast<float>(style.market.size()) - 0.26f);
        const glm::vec2 p = around(a, 6.2f);
        ctx.layout.people.push_back({TownRole::TreasureTrader, {p.x, ctx.height(p), p.y}, yawFacing(square - p), hashCombine(is.seed, 77)});
        // and across the square, somebody who sells furniture
        const glm::vec2 q = around(2.0f * seaAngle - a, 6.2f);
        ctx.layout.people.push_back({TownRole::FurnitureSeller, {q.x, ctx.height(q), q.y}, yawFacing(square - q), hashCombine(is.seed, 78)});
    }
    if (style.festoons && style.centrepiece != PropKind::Campfire)
        ctx.light({square.x, ctx.height(square) + 2.9f, square.y}, {.color = {1.0f, 0.60f, 0.27f}, .radius = 12.0f, .intensity = 5.0f, .flicker = 0.05f});
    const glm::vec2 post = around(seaAngle + 0.36f, 8.2f);
    ctx.placeOnGround(PropKind::SignPost, post, dockYaw);
    { // The merchant, at the landward end of the pier: nobody carries a crate further than they must
        const glm::vec2 board = root - sea * 2.6f - along * 3.1f, stand = root - sea * 1.7f - along * 2.0f, face = glm::normalize(1.2f * along - sea);
        ctx.placeOnGround(PropKind::NoticeBoard, board, yawFacing(along));
        ctx.clear(stand, 2.6f);
        ctx.layout.people.push_back({TownRole::Merchant, {stand.x, std::max(ctx.height(stand), 0.0f), stand.y}, yawFacing(face), hashCombine(is.seed, 79)});
    }
    if (style.festoons) {
        constexpr int kPoles = 6;
        std::array<glm::vec3, kPoles> hook{};
        for (int i = 0; i < kPoles; ++i) {
            const glm::vec2 p = around(seaAngle + kTwoPi * (static_cast<float>(i) + 0.5f) / kPoles, 8.9f);
            ctx.placeOnGround(PropKind::FestoonPole, p, 0.0f, 1.0f, 0.0f);
            hook[static_cast<size_t>(i)] = {p.x, ctx.height(p) + 3.25f, p.y};
        }
        for (size_t i = 0; i < kPoles; ++i) {
            const glm::vec3 a = hook[i], b = hook[(i + 1) % kPoles];
            ctx.strung(i % 2 ? PropKind::BuntingLine : PropKind::StringLights, a, b);
            if (i < kPoles / 2) { // and across the middle
                const glm::vec3 far = hook[i + kPoles / 2], top = 0.5f * (a + far) + glm::vec3(0.0f, 0.35f, 0.0f);
                if (style.centrepiece == PropKind::Campfire) continue; // not over an open fire
                ctx.strung(PropKind::StringLights, a, top);
                ctx.strung(PropKind::StringLights, far, top);
            }
            if (i % 2 == 0) {
                const glm::vec3 lamp = 0.5f * (a + b) - glm::vec3(0.0f, 0.6f, 0.0f);
                ctx.light(lamp, {.color = {1.0f, 0.60f, 0.27f}, .radius = 8.0f, .intensity = 2.2f, .flicker = 0.05f});
            }
        }
    }

    // --- Street lights: around the square, down to the dock and along the beach ----------
    const int posts = style.festoons ? 3 : 6; // the strings of lights do most of it
    for (int i = 0; i < posts; ++i) {
        const float a = seaAngle + kTwoPi * (static_cast<float>(i) + 0.5f) / static_cast<float>(posts);
        const glm::vec2 d{std::cos(a), std::sin(a)}, p = square + d * 10.2f;
        ctx.lantern({p.x, ctx.height(p) - 0.05f, p.y}, std::atan2(d.y, -d.x)); // arms point inwards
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

void buildLighthouse(LayoutContext& ctx) {
    const Island& is = ctx.island;
    // High ground right by the sea.
    const auto spot = ctx.findSpot(300, [&](glm::vec2 p, float h) -> std::optional<float> {
        if (h < 2.0f || ctx.slope(p) > 0.14f) return std::nullopt;
        const glm::vec2 out = glm::normalize(p - is.center + glm::vec2(1e-3f, 0.0f));
        if (ctx.height(p + out * 22.0f) > -0.3f) return std::nullopt;
        return -h - 0.06f * glm::length(p - is.center);
    });
    if (!spot) return;
    const glm::vec2 inland = is.center - *spot;
    const float h = ctx.height(*spot);
    ctx.placeOnGround(PropKind::Lighthouse, *spot, yawFacing(inland), 1.0f, 0.4f);
    ctx.light({spot->x, h + 14.8f, spot->y}, {.color = {1.0f, 0.85f, 0.55f}, .radius = 60.0f, .intensity = 90.0f, .flicker = 0.0f});
    const glm::vec2 door = *spot + glm::normalize(inland) * 5.0f;
    ctx.lantern({door.x, ctx.height(door) - 0.05f, door.y}, 0.0f);
    ctx.clear(*spot, 7.0f);
}

void buildStoneCircle(LayoutContext& ctx) {
    const auto spot = ctx.findSpot(160, [&](glm::vec2 p, float h) -> std::optional<float> {
        const float slope = ctx.slope(p);
        if (h < 3.0f || slope > 0.12f || !ctx.isClear(p, 9.0f)) return std::nullopt;
        return slope * 60.0f - h * 0.3f;
    });
    if (!spot) return;
    const int stones = ctx.rng.rangeInt(9, 13);
    for (int i = 0; i < stones; ++i) {
        if (ctx.rng.chance(0.12f)) continue; // some have fallen or gone
        const float a = kTwoPi * static_cast<float>(i) / static_cast<float>(stones);
        const glm::vec2 d{std::cos(a), std::sin(a)};
        ctx.placeOnGround(PropKind::StandingStone, *spot + d * 6.5f, yawFacing(d), ctx.rng.range(0.75f, 1.2f), 0.3f);
    }
    ctx.placeOnGround(PropKind::StandingStone, *spot, 0.0f, 1.35f, 0.3f);
    ctx.clear(*spot, 9.0f);
}

void buildStatues(LayoutContext& ctx) {
    const Island& is = ctx.island;
    const auto spot = ctx.findSpot(160, [&](glm::vec2 p, float h) -> std::optional<float> {
        const float slope = ctx.slope(p);
        if (h < 1.6f || h > 14.0f || slope > 0.12f || !ctx.isClear(p, 8.0f)) return std::nullopt;
        return slope * 20.0f - glm::length(p - is.center) / is.radius;
    });
    if (!spot) return;
    const glm::vec2 out = glm::normalize(*spot - is.center + glm::vec2(1e-3f, 0.0f)), along{-out.y, out.x};
    const int count = ctx.rng.rangeInt(3, 6);
    for (int i = 0; i < count; ++i) {
        const glm::vec2 p = *spot + along * (3.6f * (static_cast<float>(i) - 0.5f * static_cast<float>(count - 1)));
        if (ctx.height(p) < 1.2f) continue;
        ctx.placeOnGround(PropKind::Statue, p, yawFacing(out) + ctx.rng.range(-0.1f, 0.1f), ctx.rng.range(0.85f, 1.35f), 0.3f);
        ctx.clear(p, 3.0f);
    }
}

void buildCamp(LayoutContext& ctx) {
    const auto spot = ctx.findSpot(120, [&](glm::vec2 p, float h) -> std::optional<float> {
        const float slope = ctx.slope(p);
        if (h < 1.5f || h > 6.0f || slope > 0.1f || !ctx.isClear(p, 6.0f)) return std::nullopt;
        return h + slope * 30.0f;
    });
    if (!spot) return;
    ctx.campfire(*spot);
    const float a = ctx.rng.range(0.0f, kTwoPi);
    for (int i = 0; i < 2; ++i) {
        const float b = a + 1.5f * static_cast<float>(i);
        const glm::vec2 d{std::cos(b), std::sin(b)};
        ctx.placeOnGround(PropKind::Tent, *spot + d * 4.2f, yawFacing(-d));
    }
    const glm::vec2 seat{std::cos(a + 3.4f), std::sin(a + 3.4f)};
    ctx.placeOnGround(PropKind::Log, *spot + seat * 2.4f, yawFacing({-seat.y, seat.x}), 0.8f);
    ctx.placeOnGround(PropKind::Barrels, *spot + glm::vec2(-seat.y, seat.x) * 4.4f, a);
    ctx.clear(*spot, 7.0f);
}

} // namespace ocean
