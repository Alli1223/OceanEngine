#include "engine/world/IslandFeatures.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

// Landmarks of the volcanic, the snowy and the cherry blossom islands.
namespace ocean {

namespace {
constexpr float kTwoPi = glm::two_pi<float>();
glm::vec2 way(float angle) { return {std::cos(angle), std::sin(angle)}; }

struct Level {
    float low, high;
};
Level level(const LayoutContext& ctx, glm::vec2 p, float radius) { // of the ground within
    Level l{ctx.height(p), ctx.height(p)};
    for (int i = 0; i < 12; ++i) {
        const float h = ctx.height(p + way(kTwoPi * static_cast<float>(i) / 12.0f) * (i % 2 ? radius : 0.55f * radius));
        l.low = std::min(l.low, h), l.high = std::max(l.high, h);
    }
    return l;
}
// A place for something round that has to stand level.
std::optional<glm::vec2> levelSpot(LayoutContext& ctx, float radius, float lowest, float highest, float uneven, float likesHeights) {
    return ctx.findSpot(400, [&](glm::vec2 p, float h) -> std::optional<float> {
        if (h < lowest || h > highest || ctx.slope(p) > 0.06f || !ctx.isClear(p, radius + 1.5f)) return std::nullopt;
        const Level l = level(ctx, p, radius);
        if (l.high - l.low > uneven) return std::nullopt;
        return l.high - l.low - likesHeights * h;
    });
}
} // namespace

void buildVolcano(LayoutContext& ctx) {
    const Island& is = ctx.island;
    if (is.craterRadius <= 0.0f || std::ranges::any_of(ctx.layout.props, [](const PlacedProp& p) { return p.kind == PropKind::CraterSmoke; })) return; // the big islands ask three times
    const LightStyle glow{.color = {1.0f, 0.30f, 0.06f}, .radius = 16.0f, .intensity = 9.0f, .flicker = 0.25f, .dayFactor = 0.25f};
    for (int i = 0; i < 5; ++i) {
        const glm::vec2 p = is.crater + way(1.257f * static_cast<float>(i)) * (0.24f * is.craterRadius);
        ctx.place(PropKind::CraterSmoke, {p.x, is.lavaLevel, p.y}, 0.0f, std::clamp(0.40f * is.craterRadius, 3.8f, 15.0f) * ctx.rng.range(0.75f, 1.25f));
    }
    LightStyle bowl = glow;
    bowl.radius = 2.6f * is.craterRadius, bowl.intensity = 11.0f * is.craterRadius;
    ctx.light({is.crater.x, is.lavaLevel + 0.55f * is.craterRadius, is.crater.y}, bowl);
    ctx.clear(is.crater, is.craterRadius * 0.9f);
    for (uint32_t i = 0; i < is.streamCount; ++i) {
        float lamp = 0.0f;
        for (float d = 0.8f * is.craterRadius; d < 1.5f * is.radius; d += 2.0f, lamp -= 2.0f) {
            const glm::vec2 p = WorldGenerator::lavaStream(is, i, d);
            const float h = ctx.height(p);
            if (h < 0.35f) { // where it meets the sea
                for (const float side : {-1.6f, 1.4f}) ctx.place(PropKind::Steam, {p.x + side, 0.0f, p.y - side}, 0.0f, ctx.rng.range(1.7f, 2.4f));
                break;
            }
            ctx.clear(p, 3.2f);
            if (lamp > 0.0f || ctx.world.lava(is, p) <= 0.0f) continue;
            lamp = 15.0f;
            ctx.light({p.x, h + 1.6f, p.y}, glow);
        }
    }
    for (int i = ctx.rng.rangeInt(2, 4); i > 0; --i) // and out of cracks in the slopes
        if (const auto p = ctx.findSpot(12, [&](glm::vec2 q, float h) -> std::optional<float> { return h > 7.0f && ctx.isClear(q, 3.0f) ? std::optional(glm::length(q - is.crater)) : std::nullopt; })) ctx.place(PropKind::Steam, {p->x, ctx.height(*p) - 0.2f, p->y}, 0.0f, ctx.rng.range(0.7f, 1.3f));
}

void buildHotSprings(LayoutContext& ctx) {
    for (int i = ctx.rng.rangeInt(2, 3); i > 0; --i) {
        const auto spot = levelSpot(ctx, 2.3f, 1.9f, 40.0f, 0.75f, 0.0f);
        if (!spot) return;
        const float y = level(ctx, *spot, 2.2f).high;
        const float turn = ctx.rng.range(0.0f, kTwoPi);
        ctx.place(PropKind::HotSpring, {spot->x, y, spot->y}, turn);
        for (int k = 0; k < 3; ++k) { // between the seats (Uses.cpp), not in anybody's face
            const float a = turn + 1.45f + 2.1f * static_cast<float>(k);
            ctx.place(PropKind::Steam, {spot->x + 1.75f * std::sin(a), y + 0.35f, spot->y + 1.75f * std::cos(a)}, 0.0f, 0.24f);
        }
        ctx.clear(*spot, 3.4f);
        if (i == 1) ctx.lantern({spot->x + 3.0f, ctx.height(*spot + glm::vec2(3.0f, 0.0f)) - 0.05f, spot->y}, glm::pi<float>());
    }
}

void buildSnowmen(LayoutContext& ctx) {
    const Island& is = ctx.island;
    for (int i = ctx.rng.rangeInt(2, 3), found = 0; i > 0; --i) {
        const auto spot = ctx.findSpot(160, [&](glm::vec2 p, float h) -> std::optional<float> { // where children would build one
            if (h < 2.0f || ctx.slope(p) > 0.05f || !ctx.isClear(p, 1.6f)) return std::nullopt;
            return is.village ? is.townDistance(p) : ctx.world.forest(is, p) * 10.0f + static_cast<float>(found);
        });
        if (!spot) return;
        ++found;
        ctx.placeOnGround(PropKind::Snowman, *spot, is.village ? yawFacing(is.square - *spot) : ctx.rng.range(0.0f, kTwoPi), ctx.rng.range(0.85f, 1.15f), 0.08f);
        ctx.clear(*spot, 1.4f);
    }
}

void buildKoiPond(LayoutContext& ctx) {
    const auto spot = levelSpot(ctx, 3.5f, 2.0f, 60.0f, 0.55f, 0.0f);
    if (!spot) return;
    const float y = level(ctx, *spot, 3.0f).high, turn = ctx.rng.range(0.0f, kTwoPi);
    ctx.place(PropKind::KoiPond, {spot->x, y, spot->y}, turn);
    ctx.layout.ponds.emplace_back(spot->x, y + 0.12f, spot->y);
    ctx.clear(*spot, 4.2f);
    for (const float a : {0.6f, 3.4f}) {
        const glm::vec2 p = *spot + way(turn + a) * 4.6f;
        ctx.lantern({p.x, ctx.height(p) - 0.05f, p.y}, turn);
    }
    const glm::vec2 across = way(turn + 1.3f);
    ctx.place(PropKind::ArchedBridge, {spot->x, y - 0.02f, spot->y}, yawFacing(across));
    for (const float s : {-4.8f, 4.8f}) ctx.clear(*spot + across * s, 1.6f);
    const glm::vec2 seat = *spot + way(turn + 2.0f) * 5.0f, tree = *spot + way(turn + 4.9f) * 6.2f;
    ctx.placeOnGround(PropKind::TownBench, seat, yawFacing(*spot - seat));
    ctx.clear(seat, 1.5f);
    ctx.placeOnGround(PropKind::WeepingCherry, tree, ctx.rng.range(0.0f, kTwoPi), 1.1f, 0.2f);
    const glm::vec2 maple = *spot + way(turn + 2.9f) * 5.6f;
    ctx.placeOnGround(PropKind::RedMaple, maple, ctx.rng.range(0.0f, kTwoPi), 1.0f, 0.15f);
    for (int i = 0; i < 5; ++i) {
        const glm::vec2 p = *spot + way(turn + 5.3f + 0.42f * static_cast<float>(i)) * ctx.rng.range(4.9f, 5.8f);
        ctx.placeOnGround(i % 2 ? PropKind::Fern : PropKind::Hydrangea, p, ctx.rng.range(0.0f, kTwoPi), ctx.rng.range(0.6f, 0.85f), 0.1f);
    }
}

// A gate on the shore or on a hill, looking out to sea, with lanterns on the way up to it.
void buildTorii(LayoutContext& ctx) {
    const Island& is = ctx.island;
    const auto spot = ctx.findSpot(260, [&](glm::vec2 p, float h) -> std::optional<float> {
        if (h < 1.8f || ctx.slope(p) > 0.07f || !ctx.isClear(p, 5.0f)) return std::nullopt;
        const glm::vec2 out = glm::normalize(p - is.center + glm::vec2(1e-3f, 0.0f));
        return ctx.slope(p) * 30.0f + 0.05f * std::abs(is.radius - glm::length(p - is.center)) + 0.3f * std::max(ctx.height(p + out * 12.0f) - h, 0.0f);
    });
    if (!spot) return;
    const glm::vec2 out = glm::normalize(*spot - is.center + glm::vec2(1e-3f, 0.0f)), side{-out.y, out.x};
    ctx.place(PropKind::Torii, {spot->x, level(ctx, *spot, 1.7f).low - 0.05f, spot->y}, yawFacing(out), 1.0f);
    ctx.clear(*spot, 3.4f);
    for (int i = 1; i <= 3; ++i)
        for (const float s : {-1.0f, 1.0f}) {
            const glm::vec2 p = *spot - out * (3.4f * static_cast<float>(i)) + side * (s * 1.9f);
            if (ctx.height(p) < 1.5f || ctx.slope(p) > 0.12f || !ctx.isClear(p, 0.3f)) continue;
            ctx.lantern({p.x, ctx.height(p) - 0.08f, p.y}, yawFacing(out));
        }
}

void buildPagoda(LayoutContext& ctx) {
    const auto spot = levelSpot(ctx, 4.4f, 4.0f, 1000.0f, 1.0f, 0.12f);
    if (!spot) return;
    const Level l = level(ctx, *spot, 3.6f);
    const float yaw = yawFacing(glm::normalize(*spot - ctx.island.center + glm::vec2(1e-3f, 0.0f)));
    ctx.place(PropKind::Pagoda, {spot->x, 0.5f * (l.low + l.high), spot->y}, yaw);
    ctx.light({spot->x, l.high + 5.0f, spot->y}, {.color = {1.0f, 0.70f, 0.38f}, .radius = 24.0f, .intensity = 14.0f, .flicker = 0.05f});
    ctx.clear(*spot, 5.5f);
    const glm::vec2 front{std::sin(yaw), std::cos(yaw)}, side{front.y, -front.x};
    for (const float s : {-1.0f, 1.0f}) {
        const glm::vec2 lamp = *spot + front * 5.4f + side * (s * 1.8f), tree = *spot - front * 3.0f + side * (s * 8.0f);
        ctx.lantern({lamp.x, ctx.height(lamp) - 0.05f, lamp.y}, yaw);
        if (ctx.slope(tree) < 0.2f) ctx.placeOnGround(PropKind::CherryTree, tree, ctx.rng.range(0.0f, kTwoPi), ctx.rng.range(0.9f, 1.2f), 0.25f);
    }
}

} // namespace ocean
