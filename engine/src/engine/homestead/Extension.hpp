#pragma once

#include "engine/homestead/Homestead.hpp"
#include "engine/homestead/Office.hpp"
#include "engine/world/HousePlan.hpp"

// Adding rooms and floors to a home on one's own island, or taking them off again. Client and
// server ask the same question: what would it take?
namespace ocean {

struct Extension {
    Obstacle obstacle = Obstacle::None; // in the way of it; what is in the yard is another question: affordable()
    Price price, back;                  // what it costs, or what one gets for what is taken off
    Built now;                          // the piece as it would be: it reaches further on one side, so its middle moves
    std::vector<uint16_t> away;         // furniture there is no room for any more: into the yard
};
Extension extension(const Homestead& h, const WorldGenerator& world, const Island& island, const Built& house, HousePlan plan);

} // namespace ocean
