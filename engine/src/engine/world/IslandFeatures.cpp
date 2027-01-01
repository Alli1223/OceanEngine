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

void LayoutContext::lay(PropKind kind, glm::vec2 p, float yaw, glm::vec2 half, float lift) {
    const glm::vec2 z{std::sin(yaw), std::cos(yaw)}, x{z.y, -z.x};
    std::array<float, 9> ground{};
    for (int i = 0; i < 9; ++i) ground[static_cast<size_t>(i)] = height(p + x * (half.x * static_cast<float>(i % 3 - 1)) + z * (half.y * static_cast<float>(i / 3 - 1)));
    const auto g = [&](int across, int along) { return ground[static_cast<size_t>(across + 1 + 3 * (along + 1))]; };
    const float slopeX = (g(1, -1) + g(1, 0) + g(1, 1) - g(-1, -1) - g(-1, 0) - g(-1, 1)) / (6.0f * half.x), slopeZ = (g(-1, 1) + g(0, 1) + g(1, 1) - g(-1, -1) - g(0, -1) - g(1, -1)) / (6.0f * half.y);
    float y = -1e9f; // so that the ground comes through nowhere
    for (int i = 0; i < 9; ++i) y = std::max(y, ground[static_cast<size_t>(i)] - slopeX * half.x * static_cast<float>(i % 3 - 1) - slopeZ * half.y * static_cast<float>(i / 3 - 1));
    place(kind, {p.x, std::min(y, g(0, 0) + 0.12f) + lift, p.y}, yaw);
    layout.props.back().instance.rotation = multiplyQuaternions(yawQuaternion(yaw), quaternionFromTo({0, 1, 0}, glm::normalize(glm::vec3(-slopeX, 1.0f, -slopeZ))));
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
    if (world.type(island).village.streetLight == PropKind::StoneLantern) {
        place(PropKind::StoneLantern, position, yaw);
        light(position + glm::vec3(0.0f, 1.25f, 0.0f), {.radius = 11.0f, .intensity = 3.6f, .flicker = 0.2f});
        return clear({position.x, position.z}, 0.8f);
    }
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
    layout.props[layout.props.size() - 2].instance.params.y = 0.999f * rng.uniform(); // the colours it is painted in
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
        if (h < 0.5f || (island.village && island.townDistance(p) < 14.0f) || (island.craterRadius > 0.0f && world.lava(island, p) > -9.0f)) continue;
        const auto s = score(p, h);
        if (s && *s < bestScore) {
            bestScore = *s;
            best = p;
        }
    }
    return best;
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

// A few straw hives in a row at the edge of the woods, facing the open.
void buildBeehives(LayoutContext& ctx) {
    const auto spot = ctx.findSpot(200, [&](glm::vec2 p, float h) -> std::optional<float> {
        const float slope = ctx.slope(p);
        if (h < 2.2f || h > 22.0f || slope > 0.10f || !ctx.isClear(p, 5.0f)) return std::nullopt;
        return slope * 20.0f + 2.0f * std::abs(ctx.world.forest(ctx.island, p) - 0.5f);
    });
    if (!spot) return;
    float open = ctx.rng.range(0.0f, kTwoPi), least = 2.0f;
    for (int i = 0; i < 8; ++i) {
        const float a = 0.125f * kTwoPi * static_cast<float>(i);
        if (const float trees = ctx.world.forest(ctx.island, *spot + 14.0f * glm::vec2(std::sin(a), std::cos(a))); trees < least) least = trees, open = a;
    }
    const glm::vec2 along{std::cos(open), -std::sin(open)};
    const int count = ctx.rng.rangeInt(3, 4);
    for (int i = 0; i < count; ++i) {
        const glm::vec2 p = *spot + along * (1.7f * (static_cast<float>(i) - 0.5f * static_cast<float>(count - 1))) + glm::vec2(ctx.rng.range(-0.2f, 0.2f), ctx.rng.range(-0.2f, 0.2f));
        const float yaw = open + ctx.rng.range(-0.2f, 0.2f);
        ctx.placeOnGround(PropKind::Beehive, p, yaw, 1.0f, 0.0f);
        ctx.layout.hives.emplace_back(p.x, ctx.height(p), p.y, yaw);
    }
    ctx.clear(*spot, 3.6f);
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
