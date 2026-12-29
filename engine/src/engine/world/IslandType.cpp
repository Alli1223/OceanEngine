#include "engine/world/IslandType.hpp"

namespace ocean {

// Every island type in the game. New ones go to the end: worlds saved before they existed know the
// others by their place, and go on without them (serializeWorld in Protocol.cpp).
std::vector<IslandType> defaultIslandTypes() { return {tropicalIsland(), temperateIsland(), volcanicIsland(), snowyIsland(), cherryIsland()}; }

} // namespace ocean
