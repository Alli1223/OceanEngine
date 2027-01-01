#include "engine/boats/BoatType.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <cmath>

// What stands on her decks or above them and is the same on every ship.
namespace ocean {

Shroud shroudOf(const HullShape& hull, const CrowsNest& nest, float side, float offset) {
    const HullSection s = hull.at(nest.floor.z + offset);
    return {{side * (s.halfBeam + 0.06f), s.rim - 0.15f, nest.floor.z + offset}, {side * (nest.radius - 0.04f), nest.floor.y + 0.02f, nest.floor.z + 0.25f * offset}};
}

void addCrowsNest(BoatType& type, const CrowsNest& nest) {
    type.nests.push_back(nest);
    const glm::vec3 c = nest.floor;
    type.solids.push_back({c - glm::vec3(0.0f, 0.06f, 0.0f), {nest.radius, 0.06f, nest.radius}});
    type.solids.push_back({c + glm::vec3(0.0f, 1.2f, 0.0f), {nest.mast, 1.2f, nest.mast}});
    constexpr int kSides = 8;
    for (int i = 0; i < kSides; ++i) {
        const float a = glm::two_pi<float>() * static_cast<float>(i) / kSides;
        type.solids.push_back({c + glm::vec3(std::sin(a) * nest.radius, 0.5f * nest.rail, std::cos(a) * nest.radius), {nest.radius * std::tan(glm::pi<float>() / kSides) + 0.03f, 0.5f * nest.rail, 0.04f}, a});
    }
    // One climbs on the outside, where the shrouds lean away from the climber.
    for (const float side : {1.0f, -1.0f}) {
        constexpr float kOutside = 0.24f;
        const Shroud s = shroudOf(type.hull, nest, side, nest.shrouds[nest.shrouds.size() / 2]);
        LadderSpec l;
        l.rigging = true;
        l.foot = s.foot + glm::vec3(side * kOutside, 0.15f, 0.0f);
        l.top = c.y;
        l.lean = glm::vec2(s.head.x - s.foot.x, s.head.z - s.foot.z) / (s.head.y - s.foot.y);
        l.inward = {-side, 0.0f};
        l.step = std::abs(l.at(l.top).x) - 0.5f * (nest.radius + nest.mast);
        type.ladders.push_back(l);
    }
}

void addCompass(BoatType& type, float deck, float wheelZ) {
    constexpr float kScale = 1.2f;
    const glm::vec3 at{-0.90f, deck, wheelZ + 0.40f}; // past the rim of the wheel, as the helmsman sees it
    type.solids.push_back({at + glm::vec3(0.0f, 0.68f, 0.0f), {0.22f, 0.68f, 0.22f}});
    type.parts.push_back({PropKind::Binnacle, PartMotion::Fixed, at, 0, 0.0f, kScale});
    type.parts.push_back({PropKind::CompassCard, PartMotion::Compass, at + glm::vec3(0.0f, 1.13f * kScale, 0.0f), 0, 0.0f, kScale, 0.60f});
    type.parts.push_back({PropKind::CoursePointer, PartMotion::Course, at + glm::vec3(0.0f, 1.13f * kScale, 0.0f), 0, 0.0f, kScale, 0.60f});
}

void addBell(BoatType& type, glm::vec3 foot) {
    type.bell = foot + glm::vec3(0.0f, 1.52f, 0.0f);
    type.solids.push_back({foot + glm::vec3(0.0f, 0.85f, 0.0f), {0.30f, 0.85f, 0.07f}});
    type.parts.push_back({PropKind::Belfry, PartMotion::Fixed, foot});
    type.parts.push_back({PropKind::ShipBell, PartMotion::Bell, *type.bell});
}

void addCrewBoard(BoatType& type, glm::vec3 foot, float yaw) {
    type.crewBoard = glm::vec4(foot, yaw);
    type.solids.push_back({foot + glm::vec3(0.0f, 0.95f, 0.0f), {0.62f, 0.95f, 0.07f}, yaw});
    type.parts.push_back({PropKind::CrewBoard, PartMotion::Fixed, foot, 0, yaw});
}

void addManifest(BoatType& type, glm::vec3 foot, float yaw) {
    type.manifest = glm::vec4(foot, yaw);
    type.solids.push_back({foot + glm::vec3(0.0f, 0.95f, 0.0f), {0.62f, 0.95f, 0.07f}, yaw});
    type.parts.push_back({PropKind::ManifestBoard, PartMotion::Fixed, foot, 0, yaw});
}

void addCannon(BoatType& type, float deck, float z, float side) {
    const float width = type.hull.halfWidth(z, deck + 0.56f);
    const auto index = static_cast<uint32_t>(type.guns.size());
    const glm::vec3 trunnion{side * (width - 0.62f), deck + 0.56f, z};
    type.guns.push_back({.trunnion = trunnion, .side = side});
    type.parts.push_back({PropKind::GunCarriage, PartMotion::GunCarriage, trunnion - glm::vec3(0.0f, 0.56f, 0.0f), index});
    type.parts.push_back({PropKind::GunBarrel, PartMotion::Gun, trunnion, index});
    type.solids.push_back({{side * (width - 0.75f), deck + 0.4f, z}, {0.75f, 0.4f, 0.38f}});
    type.stations.push_back({StationKind::Cannon, {side * (width - 2.55f), deck, z}, side * 1.5707963f, index});
}

} // namespace ocean
