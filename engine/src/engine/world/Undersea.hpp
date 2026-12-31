#pragma once

#include "engine/physics/Solids.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

// What there is to dive for around an island: wrecks on the slope of the sea floor, and hollow
// rocks with a way in under water. Each has a chest in it. They follow from the world alone.
namespace ocean {

class WorldGenerator;
struct Island;

struct SunkenSite {
    enum class Kind : uint8_t { Wreck, Cave } kind = Kind::Wreck;
    glm::vec3 position{0.0f}; // of a wreck: on the sea floor; of a cave: its middle, at the level of the sea
    float yaw = 0.0f;         // her bow, or the way in
    uint32_t key = 0;         // of its chest, never 0
    uint8_t tier = 1;         // of the chest, as of treasure maps; also its ItemType

    glm::vec3 toWorld(glm::vec3 local) const;
    glm::vec3 chest() const; // the middle of its underside
};
// Where a swimmer's feet go from open water to the chest, in the space of the site.
std::span<const glm::vec3> wayIn(SunkenSite::Kind kind);
std::vector<SunkenSite> sunkenSites(const WorldGenerator& world, const Island& island);

inline constexpr float kCaveReach = 14.0f; // of the rock, from its middle
std::span<const Solid> wreckSolids(); // in the space of their meshes
std::span<const Solid> caveSolids();

// The shape of the rock, shared by its mesh and its solids. Angles: 0 = the way in (+Z), towards +X
namespace cave {
inline constexpr float kInside = 8.4f, kWall = 2.6f, kFoot = -13.0f; // metres
inline constexpr float kDoor = 0.235f;                               // half its width, radians
inline constexpr float kDoorTop = -1.7f, kVault = 5.6f;              // the ceiling, above the sea
inline constexpr float kSkylight = 1.15f;                            // radius of the hole in it
inline constexpr float kLedge = 0.75f;                               // where one stands
inline constexpr int kSteps = 8; // the lowest within reach from the trough of a wave
struct Step {
    float z, top; // its front edge; they go up towards -Z
};
Step step(int i);
} // namespace cave

} // namespace ocean
