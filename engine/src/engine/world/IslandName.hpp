#pragma once

#include <string>

namespace ocean {

struct Island;
class WorldGenerator;

// What people call an island: always the same for the same one.
std::string islandName(const WorldGenerator& world, const Island& island);

} // namespace ocean
