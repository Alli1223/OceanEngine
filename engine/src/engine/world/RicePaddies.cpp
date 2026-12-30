#include "engine/world/IslandFeatures.hpp"
#include "engine/world/RicePaddy.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

// Rice: a grid of flooded fields along a gentle slope, every one level, stepping down with the ground.
namespace ocean {

namespace {
constexpr float kTwoPi = glm::two_pi<float>();
constexpr int kReach = 3; // fields to either side of the first

struct Grid {
    glm::vec2 middle, along, up; // `along` keeps to one height
    glm::vec2 at(float i, float j) const { return middle + along * (2.0f * kPaddyHalf.x * i) + up * (2.0f * kPaddyHalf.y * j); }
};

// How high the ground of a field comes, if one can be made there.
std::optional<float> field(const LayoutContext& ctx, const Grid& grid, int i, int j) {
    float low = 1e9f, high = -1e9f;
    for (const float x : {-0.55f, 0.0f, 0.55f})
        for (const float z : {-0.55f, 0.0f, 0.55f}) {
            const float h = ctx.height(grid.at(static_cast<float>(i) + x, static_cast<float>(j) + z));
            low = std::min(low, h), high = std::max(high, h);
        }
    const glm::vec2 p = grid.at(static_cast<float>(i), static_cast<float>(j));
    if (low < 1.7f || high - low > 1.0f || !ctx.isClear(p, 4.2f)) return std::nullopt;
    if (ctx.island.village && ctx.island.townDistance(p) < 9.0f) return std::nullopt;
    return high;
}
Grid gridAt(const LayoutContext& ctx, glm::vec2 p) {
    constexpr float kFar = 7.0f;
    const glm::vec2 climb{ctx.height(p + glm::vec2(kFar, 0.0f)) - ctx.height(p - glm::vec2(kFar, 0.0f)), ctx.height(p + glm::vec2(0.0f, kFar)) - ctx.height(p - glm::vec2(0.0f, kFar))};
    const glm::vec2 up = glm::length(climb) > 0.02f ? glm::normalize(climb) : glm::vec2(1.0f, 0.0f);
    return {p, {-up.y, up.x}, up};
}
} // namespace

void buildRicePaddies(LayoutContext& ctx) {
    const auto spot = ctx.findSpot(420, [&](glm::vec2 p, float h) -> std::optional<float> {
        if (h < 2.0f || ctx.slope(p) > 0.05f) return std::nullopt;
        const Grid grid = gridAt(ctx, p);
        if (!field(ctx, grid, 0, 0)) return std::nullopt;
        int fields = 0;
        for (int j = -2; j <= 2; ++j)
            for (int i = -2; i <= 2; ++i) fields += field(ctx, grid, i, j).has_value();
        return fields < 7 ? std::nullopt : std::optional(-static_cast<float>(fields));
    });
    if (!spot) return;
    const Grid grid = gridAt(ctx, *spot);
    const float yaw = yawFacing(grid.up);

    // Outwards from the first, only to neighbours of what is there already
    struct Field {
        int i, j;
        float ground;
    };
    std::vector<Field> fields{{0, 0, *field(ctx, grid, 0, 0)}};
    const size_t most = static_cast<size_t>(ctx.rng.rangeInt(10, 16));
    for (size_t k = 0; k < fields.size() && fields.size() < most; ++k)
        for (const glm::ivec2 step : {glm::ivec2(1, 0), {-1, 0}, {0, 1}, {0, -1}}) {
            const int i = fields[k].i + step.x, j = fields[k].j + step.y;
            if (std::abs(i) > kReach || std::abs(j) > kReach || fields.size() >= most || std::ranges::any_of(fields, [&](const Field& f) { return f.i == i && f.j == j; })) continue;
            if (const auto ground = field(ctx, grid, i, j)) fields.push_back({i, j, *ground});
        }
    std::vector<glm::vec3> origins;
    for (const Field& f : fields) {
        const glm::vec2 p = grid.at(static_cast<float>(f.i), static_cast<float>(f.j));
        // In steps, so that neighbours share a level; never quite the same, or their banks would flicker
        const float y = 0.2f * std::ceil((f.ground - kPaddyMud + 0.05f) / 0.2f) + 0.006f * static_cast<float>(((f.i + 8) % 2) + 2 * ((f.j + 8) % 2));
        const bool lush = ctx.rng.chance(0.62f);
        for (const PropKind kind : {lush ? PropKind::PaddyLush : PropKind::PaddyYoung, PropKind::PaddyWater}) {
            ctx.place(kind, {p.x, y, p.y}, yaw);
            ctx.layout.props.back().instance.params.x += kInPool;
        }
        origins.emplace_back(p.x, y, p.y);
    }
    const auto on = [&](size_t k, glm::vec2 local) { return glm::vec2(origins[k].x, origins[k].z) + grid.along * local.x + grid.up * local.y; };
    // Somebody to frighten the birds, and the birds
    for (size_t k = 1; k < origins.size(); k += 6) {
        const glm::vec2 p = on(k, {ctx.rng.range(-1.5f, 1.5f), ctx.rng.range(-0.8f, 0.8f)});
        ctx.place(PropKind::Scarecrow, {p.x, origins[k].y + kPaddyMud, p.y}, ctx.rng.range(0.0f, kTwoPi));
    }
    for (size_t k = 4; k < origins.size(); k += 5) {
        const glm::vec2 p = on(k, {ctx.rng.range(-2.4f, 2.4f), ctx.rng.range(-1.6f, 1.6f)});
        ctx.place(PropKind::Crane, {p.x, origins[k].y + kPaddyMud, p.y}, ctx.rng.range(0.0f, kTwoPi), ctx.rng.range(0.9f, 1.05f));
    }
    // Lanterns at two of the outer corners
    int lamps = 0;
    for (size_t k = origins.size(); k-- > 0 && lamps < 2;) {
        const glm::vec2 p = on(k, {-kPaddyHalf.x, -kPaddyHalf.y});
        ctx.lantern({p.x, origins[k].y + kPaddyBank - 0.04f, p.y}, yaw), ++lamps;
    }
    for (const glm::vec3& o : origins) ctx.clear({o.x, o.z}, 4.7f);
}

} // namespace ocean
