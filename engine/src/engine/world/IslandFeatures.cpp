#include "engine/world/IslandFeatures.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {

constexpr float kTwoPi = glm::two_pi<float>();
constexpr float kFloats = 2.0f; // PropInstance::params.y: rides on the waves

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

    // --- Dock: from the top of the beach to water deep enough for the boats ------------
    constexpr float kDeck = 1.15f, kSection = 4.0f;
    float start = 0.0f;
    while (start < 90.0f && ctx.height(square + sea * start) > 0.95f) start += 0.5f;
    const glm::vec2 root = square + sea * (start - 1.0f);
    int sections = 0;
    while (sections < 16) {
        ++sections;
        if (sections >= 6 && ctx.height(root + sea * (kSection * static_cast<float>(sections))) < -2.6f) break;
    }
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
    const glm::vec2 end = root + sea * (kSection * static_cast<float>(sections) + 1.2f);
    for (float s : {-1.0f, 0.0f, 1.0f}) { // T-shaped head
        const glm::vec2 p = end + along * (s * kSection);
        ctx.place(PropKind::Dock, {p.x, kDeck, p.y}, yawFacing(along));
        if (s != 0.0f) {
            const glm::vec2 post = p + sea * 1.1f + along * (s * 1.4f);
            const glm::vec2 arm = -sea;
            ctx.lantern({post.x, kDeck, post.y}, std::atan2(-arm.y, arm.x));
        }
    }
    ctx.place(PropKind::Barrels, {end.x + along.x * 4.6f, kDeck, end.y + along.y * 4.6f}, dockYaw, 0.8f);
    for (size_t i = 0; i < style.boats.size(); ++i) {
        const bool sail = style.boats[i] == PropKind::Sailboat;
        // The first lies along the outer side of the head, the others on either side of the pier.
        const float side = i % 2 == 0 ? 1.0f : -1.0f, back = 6.5f + 3.0f * static_cast<float>(i - (i > 0 ? 1 : 0));
        const glm::vec2 p = i == 0 ? end + sea * (sail ? 2.7f : 2.2f) : end - sea * back + along * (side * (sail ? 2.7f : 2.2f));
        if (ctx.height(p) > (sail ? -1.0f : -0.5f)) continue; // too shallow
        const float yaw = (i == 0 ? yawFacing(along) : dockYaw) + rng.range(-0.05f, 0.05f) + (rng.chance(0.5f) ? glm::pi<float>() : 0.0f);
        ctx.place(style.boats[i], {p.x, sail ? 0.0f : 0.02f, p.y}, yaw, 1.0f, kFloats);
    }

    // --- Houses in rings around the square, open towards the sea ------------------------
    std::vector<glm::vec2> homes;
    const int wanted = std::min(houses, static_cast<int>(is.squareRadius * is.squareRadius / 75.0f) + 2);
    for (int attempt = 0; attempt < 260 && static_cast<int>(homes.size()) < wanted; ++attempt) {
        const float ring = std::min(1.0f, 0.4f * static_cast<float>(attempt) / 100.0f); // outwards as it fills up
        const float r = std::lerp(14.5f, is.squareRadius * 0.98f, ring) + rng.range(-1.0f, 1.5f);
        const float a = seaAngle + rng.range(0.5f, kTwoPi - 0.5f);
        const glm::vec2 p = square + glm::vec2(std::cos(a), std::sin(a)) * r;
        const float h = ctx.height(p);
        if (h < 1.45f || ctx.slope(p) > 0.12f) continue;
        if (std::any_of(homes.begin(), homes.end(), [&](glm::vec2 q) { return glm::length(p - q) < 10.0f; })) continue;
        homes.push_back(p);

        const float yaw = yawFacing(square - p) + rng.range(-0.22f, 0.22f);
        const glm::vec2 front = facing(yaw), side{front.y, -front.x};
        ctx.placeOnGround(pickVariant(rng, style.houses), p, yaw, rng.range(0.94f, 1.06f), 0.1f);
        const glm::vec2 door = p + front * 3.7f;
        ctx.light({door.x, h + 2.2f, door.y}, {.color = {1.0f, 0.66f, 0.36f}, .radius = 8.0f, .intensity = 1.8f, .flicker = 0.2f});
        ctx.clear(p, 5.2f);
        if (!style.clutter.empty() && rng.chance(0.75f)) {
            const PropKind kind = style.clutter[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(style.clutter.size()) - 1))];
            const glm::vec2 q = p + side * (rng.chance(0.5f) ? 4.7f : -4.7f) + front * rng.range(0.5f, 2.0f);
            ctx.placeOnGround(kind, q, yaw);
            if (kind == PropKind::Torch)
                ctx.light({q.x, ctx.height(q) + 2.05f, q.y}, {.color = {1.0f, 0.5f, 0.17f}, .radius = 10.0f, .intensity = 6.0f, .flicker = 1.0f});
        }
    }

    // --- Street lights: around the square, down to the dock and along the beach ----------
    const int posts = 6;
    for (int i = 0; i < posts; ++i) {
        const float a = seaAngle + kTwoPi * (static_cast<float>(i) + 0.5f) / posts;
        const glm::vec2 d{std::cos(a), std::sin(a)}, p = square + d * 9.6f;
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
    if (!style.boats.empty()) // one boat pulled up on the sand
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
