#include "engine/items/ItemView.hpp"

#include "engine/multiplayer/Protocol.hpp"
#include "engine/world/Scatter.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

// What moves on the islands by itself: rocks thrown out of a volcano, and koi in the ponds.
namespace ocean {

void ItemView::wonders(const SimulationWorld& sim, const Eye& eye, double time) {
    const glm::vec2 here{eye.position.x, eye.position.z};
    const auto island = sim.world->nearestIsland(here, 900.0f);
    if (!island) return;
    if (const auto eruption = eruptionAt(*island, time)) {
        if (m_eruption != eruption->seed) m_eruption = eruption->seed, m_bombs = lavaBombs(*sim.world, *island, eruption->seed);
        int lamps = 0;
        for (const LavaBomb& b : m_bombs) {
            const float t = eruption->age - b.start, landed = t - b.flight;
            if (t < 0.0f || landed > 8.0f) continue;
            const glm::vec3 p = b.at(eruption->age);
            if (landed > 0.0f && p.y < 0.2f) continue; // the sea has it
            const float shrink = 1.0f - glm::smoothstep(5.0f, 8.0f, landed);
            add(PropKind::LavaBomb, p, glm::angleAxis(std::min(t, b.flight) * (3.0f + b.size), glm::normalize(glm::vec3(b.velocity.z, 0.3f, -b.velocity.x))), {0.5f, 0.0f, 1.0f, 6.0f * b.size}, b.size * shrink);
            if (lamps++ < 10) m_lights.push_back({.position = p + glm::vec3(0.0f, 0.4f, 0.0f), .radius = 10.0f + 5.0f * b.size, .color = {1.0f, 0.35f, 0.08f}, .intensity = 7.0f * b.size * shrink, .flicker = 0.6f, .seed = 0.1f * b.size, .dayFactor = 0.3f});
        }
    }
    if (const auto layout = sim.colliders->layoutIfReady(*island)) {
        const auto clock = static_cast<float>(std::fmod(time, 3600.0));
        for (const SunkenSite& site : layout->sunken) { // the chests nobody has brought up yet
            if (std::ranges::contains(sim.salvaged, site.key) || glm::length(site.chest() - eye.position) > 90.0f) continue;
            const float tilt = site.kind == SunkenSite::Kind::Wreck ? 0.10f : 0.0f;
            add(itemTypes()[site.tier].look(ShipStyle::Wooden), site.chest(), glm::angleAxis(site.yaw + 0.25f, glm::vec3(0, 1, 0)) * glm::angleAxis(tilt, glm::vec3(0, 0, 1)));
        }
        for (const glm::vec3& pond : layout->ponds) {
            if (glm::length(pond - eye.position) > 60.0f) continue;
            for (int i = 0; i < 8; ++i) {
                const float k = static_cast<float>(i), dir = i % 3 ? 1.0f : -1.0f, speed = 0.16f + 0.03f * k;
                const auto at = [&](float t) {
                    const float a = dir * speed * t + 0.8f * k + 0.5f * std::sin(0.31f * t + k), r = kPondRadius * (0.40f + 0.065f * k) * (1.0f + 0.18f * std::sin(0.23f * t + 2.0f * k));
                    return pond + glm::vec3(r * std::cos(a), 0.012f + 0.010f * std::sin(0.5f * t + 1.9f * k), r * std::sin(a));
                };
                const glm::vec3 p = at(clock), way = at(clock + 0.1f) - p;
                add(PropKind::Koi, p, glm::angleAxis(std::atan2(way.x, way.z), glm::vec3(0, 1, 0)), {0.12f * k, 0.0f, 0.0f, k}, 0.95f + 0.09f * static_cast<float>(i % 5));
            }
        }
    }
}

} // namespace ocean
