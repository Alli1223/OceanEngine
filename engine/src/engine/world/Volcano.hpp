#pragma once

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <vector>

// Now and then a volcano clears its throat: it rumbles, and glowing rocks fly out of the crater. Nobody
// is hurt by them. When and how follows from the island and the time, so it is the same for everybody.
namespace ocean {

class WorldGenerator;
struct Island;

inline constexpr float kEruptionSeconds = 22.0f; // until the last rock has gone cold
struct Eruption {
    float age = 0.0f; // seconds
    uint32_t seed = 0;
};
std::optional<Eruption> eruptionAt(const Island& island, double time);

struct LavaBomb {
    glm::vec3 from, velocity;
    float start = 0.0f, flight = 0.0f; // seconds after the eruption began, and until it lands
    float size = 1.0f;
    glm::vec3 at(float age) const; // while it flies, and where it came down
};
std::vector<LavaBomb> lavaBombs(const WorldGenerator& world, const Island& island, uint32_t seed);

} // namespace ocean
