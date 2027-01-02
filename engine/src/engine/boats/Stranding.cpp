#include "engine/boats/Stranding.hpp"

#include "engine/player/Player.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

bool stranded(const BoatState& ship, const WorldGenerator& world, float water) {
    if (ship.spec().tender || ship.hang.ship || ship.awash() || glm::length(glm::vec2(ship.velocity.x, ship.velocity.z)) > 2.0f) return false;
    if (std::ranges::any_of(ship.lines, &MooringLine::tied)) return false; // she lies where she should
    return std::ranges::any_of(boatModel(ship.type).keelPoints, [&](const glm::vec3& k) {
        const glm::vec3 p = ship.toWorld(k);
        return p.y - world.height(glm::vec2(p.x, p.z)) < water;
    });
}

glm::vec2 wayOut(const BoatState& ship, const WorldGenerator& world) {
    const float half = boatModel(ship.type).halfLength;
    const glm::vec2 from{ship.position.x, ship.position.z};
    glm::vec2 best{0.0f, 1.0f};
    float least = 1e9f;
    for (int i = 0; i < 24; ++i) {
        const float a = glm::two_pi<float>() * static_cast<float>(i) / 24.0f;
        const glm::vec2 way{std::sin(a), std::cos(a)};
        float cost = 0.0f; // what lies nearest counts most
        for (float r = 4.0f; r < 1.5f * half + 40.0f; r += 4.0f) cost += std::max(world.height(from + r * way), -8.0f) / (12.0f + r);
        if (cost < least) least = cost, best = way;
    }
    return best;
}

const BoatState* pushable(const PlayerState& p, std::span<const BoatState> ships, const WorldGenerator& world, float water) {
    if (p.boat || p.carrying || p.use || p.mode == PlayerMode::Climb) return nullptr;
    for (const BoatState& ship : ships) {
        const BoatModel& m = boatModel(ship.type);
        if (ship.spec().tender || glm::length(ship.position - p.position) > m.halfLength + 6.0f) continue;
        const glm::vec3 q = ship.toLocal(p.position);
        float middle = 0.0f; // of her length: the stern need not be as far from the origin as the bow
        for (const glm::vec3& k : m.keelPoints) middle += k.z / static_cast<float>(m.keelPoints.size());
        if (std::abs(q.x) < m.halfBeam + 1.8f && std::abs(q.z - middle) < m.halfLength + 1.8f && stranded(ship, world, water)) return &ship;
    }
    return nullptr;
}

Shove shoveOf(const BoatState& ship, const WorldGenerator& world, int people) { return {wayOut(ship, world), 0.6f * std::sqrt(static_cast<float>(std::clamp(people, 1, 4)))}; }

} // namespace ocean
