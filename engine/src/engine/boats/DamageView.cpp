#include "engine/boats/BoatView.hpp"
#include "engine/boats/Damage.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cmath>

// Holes and patches, the water that spouts in, what has gathered inside, and what the pump throws out.
namespace ocean {

namespace {
constexpr glm::vec3 kZ{0, 0, 1};
constexpr glm::vec4 kStill{0.5f, 0.0f, 1.0f, 0.0f};
float scatter(size_t i, float k) { return glm::fract(std::sin(static_cast<float>(i + 1) * k) * 4375.85f); }
} // namespace

// Drops along the arc they would fly: from, velocity in the world.
void BoatView::addJet(glm::vec3 from, glm::vec3 velocity, float width, float life, size_t drops, double time, float floor) {
    for (size_t i = 0; i < drops; ++i) {
        const float own = 0.85f + 0.3f * scatter(i, 12.9f);
        const auto age = static_cast<float>(std::fmod(time / static_cast<double>(life) + static_cast<double>(i) / static_cast<double>(drops), 1.0)) * life;
        const glm::vec3 spread = 0.12f * glm::length(velocity) * glm::vec3(scatter(i, 78.2f) - 0.5f, scatter(i, 37.7f) - 0.5f, scatter(i, 93.1f) - 0.5f);
        const glm::vec3 v0 = velocity * own + spread, v = v0 - glm::vec3(0.0f, 9.0f * age, 0.0f);
        const glm::vec3 p = from + v0 * age - glm::vec3(0.0f, 4.5f * age * age, 0.0f);
        if (p.y < floor) continue;
        const float speed = glm::length(v);
        add(PropKind::WaterDrop, p, speed > 0.01f ? glm::rotation(kZ, v / speed) : glm::quat(1, 0, 0, 0), {0.3f + 0.5f * scatter(i, 5.1f), 0.0f, 1.0f, 0.0f}, width * (0.7f + 0.6f * scatter(i, 51.3f)) * (0.75f + 0.8f * age / life));
    }
}

void BoatView::addDamage(const BoatState& boat, double time, float dt) {
    const BoatType& type = boat.spec();
    const auto level = waterInside(boat);
    for (size_t i = 0; i < std::min(type.leakSites.size(), kMaxLeaks); ++i) {
        const uint8_t leak = boat.leaks[i];
        if (leak == 0) continue;
        const LeakSite& site = type.leakSites[i];
        const glm::vec3 at = boat.toWorld(site.position), normal = boat.rotation * site.normal;
        // Its own up is as near to the ship's up (or bow) as it can be
        const glm::vec3 hint = std::abs(site.normal.y) > 0.8f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
        const glm::vec3 x = glm::normalize(glm::cross(hint, site.normal)), y = glm::cross(site.normal, x);
        const glm::quat q = boat.rotation * glm::quat_cast(glm::mat3(x, y, site.normal));
        if (leak == kPatched) {
            add(PropKind::LeakPatch, at, q, kStill);
            continue;
        }
        const auto size = static_cast<float>(leak);
        add(PropKind::LeakHole, at, q, kStill, 0.55f + 0.22f * size);
        const bool floor = site.normal.y > 0.8f, drowned = level && *level > site.position.y + 0.1f;
        const float force = (floor ? 1.7f : 1.9f) + 0.45f * size;
        const float lowest = boat.toWorld(glm::vec3(site.position.x, level.value_or(type.flood.floor), site.position.z)).y - (floor ? 0.05f : 0.0f);
        if (drowned && !floor) addJet(at + glm::vec3(0.0f, *level - site.position.y, 0.0f), glm::vec3(0.0f, 0.9f, 0.0f), 0.05f + 0.012f * size, 0.22f, 16, time, lowest); // it boils up
        else addJet(at, normal * force + (floor ? glm::vec3(0.0f) : glm::vec3(0.0f, 0.5f, 0.0f)), 0.045f + 0.014f * size, floor ? 0.62f : 0.75f, static_cast<size_t>(34 + 14 * leak), time + static_cast<double>(i), lowest);
    }
    if (level) { // the vertex shader fits it into the hull and keeps it level (mesh.vert)
        const Flood& f = type.flood;
        m_instances[static_cast<size_t>(PropKind::BilgeWater)].push_back({glm::vec4(boat.position, 1.0f), {boat.rotation.x, boat.rotation.y, boat.rotation.z, boat.rotation.w}, {f.zMin, 0.0f, f.zMax, *level}});
    }

    // The pump spouts while somebody works it and there is something to pump
    auto& [last, flow] = m_pumps[boat.id];
    const bool works = boat.pump > last + 0.2f * dt && boat.water > 0.0f && boat.water < 1.0f;
    last = boat.pump;
    flow += ((works ? 1.0f : 0.0f) - flow) * (1.0f - std::exp(-6.0f * dt));
    if (flow > 0.05f)
        for (const PartSpec& part : type.parts)
            if (part.mesh == PropKind::BilgePump) {
                const glm::vec3 spout = boat.toWorld(part.pivot + glm::vec3(0.36f, 0.62f, 0.0f)); // out over the deck, and through the scuppers
                addJet(spout, boat.rotation * glm::vec3(0.8f + 0.7f * flow * (0.6f + 0.4f * std::sin(boat.pump)), 0.1f, 0.0f), 0.05f, 0.42f, static_cast<size_t>(30.0f * flow), time, boat.toWorld(part.pivot).y);
            }
}

} // namespace ocean
