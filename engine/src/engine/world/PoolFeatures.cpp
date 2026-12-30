#include "engine/world/IslandFeatures.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

// Rock pools: groups of them on a gentle beach, each at the height of the sand where it lies, so
// that they step down towards the sea.
namespace ocean {

namespace {
constexpr float kTwoPi = glm::two_pi<float>();
glm::vec2 way(float angle) { return {std::cos(angle), std::sin(angle)}; }

struct Lie {
    float low = 1e9f, high = -1e9f;
};
Lie lie(const LayoutContext& ctx, glm::vec2 p, float radius) { // of the sand
    Lie l;
    for (int i = 0; i < 16; ++i) {
        const float h = ctx.height(p + way(kTwoPi * static_cast<float>(i) / 16.0f) * (i % 2 ? radius : 0.5f * radius));
        l.low = std::min(l.low, h), l.high = std::max(l.high, h);
    }
    return l;
}
} // namespace

void buildRockPools(LayoutContext& ctx) {
    const int groups = ctx.rng.chance(0.55f) ? 2 : 1;
    for (int g = 0; g < groups; ++g) {
        const auto spot = ctx.findSpot(700, [&](glm::vec2 p, float h) -> std::optional<float> {
            if (h < 0.50f || h > 1.15f || ctx.slope(p) > 0.03f || !ctx.isClear(p, 7.0f)) return std::nullopt;
            const Lie l = lie(ctx, p, 2.4f);
            if (l.high - l.low > 0.55f || l.low < 0.3f) return std::nullopt;
            return std::abs(h - 0.70f) + (l.high - l.low);
        });
        if (!spot) return;
        std::vector<std::pair<glm::vec2, float>> placed; // and how wide
        const auto put = [&](size_t size, glm::vec2 p) {
            const float r = kPoolRadius[size];
            const Lie l = lie(ctx, p, 1.1f * r);
            if (l.low < 0.28f || l.high > 1.8f || l.high - l.low > 0.5f) return false;
            for (const auto& [q, other] : placed)
                if (glm::length(p - q) < 1.12f * (r + other) + 0.80f) return false;
            const RockPool pool{.foot = {p.x, l.high - 0.02f, p.y}, .yaw = ctx.rng.range(0.0f, kTwoPi), .size = static_cast<uint8_t>(size), .seed = static_cast<uint32_t>(ctx.rng.next())};
            for (const PropKind first : {PropKind::PoolLarge, PropKind::PoolWaterLarge}) {
                ctx.place(static_cast<PropKind>(static_cast<size_t>(first) + size), pool.foot, pool.yaw);
                ctx.layout.props.back().instance.params.x += kInPool;
            }
            ctx.layout.rockPools.push_back(pool);
            if (size < 2) ctx.light(pool.foot + glm::vec3(0.0f, kPoolWater + 0.28f, 0.0f), {.color = {0.16f, 0.80f, 0.82f}, .radius = 2.2f * r, .intensity = size ? 0.30f : 0.42f, .flicker = 0.05f});
            placed.emplace_back(p, r);
            return true;
        };
        if (!put(0, *spot)) continue;
        const float turn = ctx.rng.range(0.0f, kTwoPi);
        size_t next = 1;
        for (int i = 0; i < 26 && next < 6; ++i) {
            constexpr std::array<size_t, 6> kSizes{0, 1, 2, 1, 2, 2};
            const size_t size = kSizes[next];
            const auto& [from, wide] = placed[static_cast<size_t>(i) % std::min<size_t>(placed.size(), 2)];
            if (put(size, from + way(turn + 2.4f * static_cast<float>(i)) * (1.12f * (kPoolRadius[size] + wide) + ctx.rng.range(0.82f, 1.15f)))) ++next;
        }
        // Loose rocks between them and around
        for (int i = 0; i < 11; ++i) {
            const glm::vec2 p = *spot + way(turn + 0.571f * static_cast<float>(i)) * ctx.rng.range(3.2f, 6.8f);
            if (std::ranges::any_of(placed, [&](const auto& q) { return glm::length(p - q.first) < 1.15f * q.second + 0.95f; }) || ctx.height(p) < -0.2f) continue;
            ctx.placeOnGround(ctx.rng.chance(0.5f) ? PropKind::Rock0 : PropKind::Rock1, p, ctx.rng.range(0.0f, kTwoPi), ctx.rng.range(0.28f, 0.75f), 0.12f);
        }
        for (const auto& [p, r] : placed) ctx.clear(p, 1.1f * r + 1.0f);
        ctx.clear(*spot, 3.5f);
    }
}

} // namespace ocean
