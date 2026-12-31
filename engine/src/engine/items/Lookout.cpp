#include "engine/items/Lookout.hpp"

#include "engine/items/ItemType.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/player/Player.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ocean {

float sightRange(float eyeHeight, bool spyglass, float fog) {
    const float clear = std::min(900.0f + 65.0f * std::max(eyeHeight - 5.0f, 0.0f), kFurthest / kSpyglassReach) * (spyglass ? kSpyglassReach : 1.0f);
    return clear * (1.0f - 0.8f * std::clamp(fog, 0.0f, 1.0f));
}

Sight lookOut(glm::vec3 eye, glm::vec3 direction, bool spyglass, uint16_t aboard, std::span<const BoatState> boats, const WorldGenerator& world, const SeaSurface& sea) {
    const glm::vec2 here{eye.x, eye.z}, flat{direction.x, direction.z};
    const float level = glm::length(flat);
    const glm::vec2 ahead = level > 1e-3f ? flat / level : glm::vec2(0.0f, 1.0f);
    const float range = sightRange(eye.y, spyglass, sea.weather(here).y);

    // Where they point, if there is nothing there
    Sight best;
    const float down = -direction.y / std::max(level, 1e-3f);
    best.distance = std::clamp(down > 1e-3f ? eye.y / down : range, 3.0f, range);
    best.position = here + ahead * best.distance;
    if (direction.y < -0.75f || direction.y > 0.6f) return best;

    // How far off the line of sight something is, in radians, less the angle it takes up itself
    auto aside = [&](glm::vec2 at, float radius, float distance) {
        const float angle = std::acos(std::clamp(glm::dot(at - here, ahead) / std::max(distance, 1e-3f), -1.0f, 1.0f));
        return angle - std::atan2(radius, std::max(distance, 1.0f));
    };
    const float slack = spyglass ? 0.02f : 0.05f;

    for (const BoatState& boat : boats) {
        const glm::vec2 at{boat.position.x, boat.position.z};
        const float distance = glm::length(at - here);
        if (boat.id == aboard || distance > range || aside(at, boatModel(boat.type).halfLength, distance) > slack) continue;
        if (best.kind == SightKind::Ship && best.distance < distance) continue;
        best = {SightKind::Ship, at, distance, distance < 0.6f * range, {}, boat.id, {}};
    }
    std::vector<Island> islands;
    world.islandsInBox(here - 1.5f * range, here + 1.5f * range, islands);
    for (const Island& island : islands) {
        const float centre = glm::length(island.center - here), distance = std::max(centre - island.radius, 0.0f);
        if (distance > range || centre < 0.8f * island.radius || aside(island.center, 0.9f * island.radius, centre) > slack) continue;
        if (best.kind != SightKind::Spot && best.distance < distance) continue; // hidden behind something nearer
        best = {SightKind::Land, island.center, distance, distance < 0.72f * range, island, 0, {}};
    }
    // Whales, when they come up to breathe
    const float blows = std::min(range, spyglass ? 1500.0f : 900.0f);
    std::vector<Pod> pods;
    podsNear(world, here, blows, pods);
    for (const Pod& pod : pods) {
        const glm::vec2 at = podPosition(pod, sea.time());
        const float distance = glm::length(at - here);
        if (pod.kind == SeaCreature::Dolphin || distance > blows || aside(at, 26.0f, distance) > slack || !podShows(pod, sea.time())) continue;
        if (best.kind != SightKind::Spot && best.distance < distance) continue;
        best = {SightKind::Whales, at, distance, true, {}, 0, pod};
    }
    if (best.kind != SightKind::Spot) return best;

    // Weather towers over the sea: seen from further off, but only from outside
    float darkest = 0.0f;
    for (const WeatherSystem& s : sea.weatherField(here).systems) {
        const float storm = s.amounts.x, fog = s.amounts.y, much = std::max(storm, fog), distance = glm::length(s.center - here);
        if (much < 0.4f || much <= darkest || distance < 0.75f * s.radius || distance - s.radius > 2.2f * range || aside(s.center, 0.7f * s.radius, distance) > slack) continue;
        darkest = much;
        best = {storm >= fog ? SightKind::Storm : SightKind::Fog, s.center, std::max(distance - s.radius, 0.0f), true, {}, 0, {}};
    }
    return best;
}

Sight lookOut(const PlayerState& p, std::span<const BoatState> boats, const WorldGenerator& world, const SeaSurface& sea) {
    const PlayerPose pose = worldPose(p, boats);
    const glm::vec3 direction{std::cos(p.pitch) * std::sin(pose.yaw), std::sin(p.pitch), std::cos(p.pitch) * std::cos(pose.yaw)};
    return lookOut(pose.position + glm::vec3(0.0f, kEyeHeight, 0.0f), direction, p.acting && p.tool == Tool::Spyglass, p.boat, boats, world, sea);
}

} // namespace ocean
