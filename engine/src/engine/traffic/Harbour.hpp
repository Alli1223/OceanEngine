#pragma once

#include "engine/boats/Mooring.hpp"

#include <glm/vec2.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// What a skipper has to know about the sea: where ships lie at a village, where they wait
// for a place, and the way from one island to another. Pure functions of the world, but not
// quick: TradeFleet has them worked out in the background.
namespace ocean {

class WorldGenerator;
struct Island;
struct IslandLayout;

struct Harbour {
    int32_t cellX = 0, cellZ = 0;
    std::vector<Berth> berths;    // their `head` reaches past all the piers, for ships to pass in front of them
    glm::vec2 sea{1.0f, 0.0f};    // out of the bay
    glm::vec2 mouth{0.0f};        // where every voyage begins and ends
    std::vector<glm::vec2> roads; // beside it, out of the way: ships lie at anchor here until there is a place
};
// Nothing if there is no pier, or no deep water in front of it.
std::optional<Harbour> surveyHarbour(const WorldGenerator& world, const Island& island, const IslandLayout& layout);

struct Shoal { // to be given a wide berth
    glm::vec2 at{0.0f};
    float radius = 0.0f;
};
// Round islands and shoals through deep water, keeping to starboard, `to` last. Empty = there is no way.
std::vector<glm::vec2> planRoute(const WorldGenerator& world, glm::vec2 from, glm::vec2 to, std::span<const Shoal> shoals = {});

} // namespace ocean
