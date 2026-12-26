#include "engine/world/IslandType.hpp"

namespace ocean {

// Every island type in the game. Order only matters for the world seed.
std::vector<IslandType> defaultIslandTypes() { return {tropicalIsland(), temperateIsland()}; }

} // namespace ocean
