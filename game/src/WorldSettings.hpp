#pragma once

#include <engine/world/WorldGenerator.hpp>

#include <string>

namespace game {

// The island part of the settings window. Built from the island type data, so new
// types, plants and animals show up without changes here. Returns true when an edit
// is finished and the world should be regenerated.
bool drawWorldSettings(ocean::WorldParams& params);

// "Temperate, dense forest, village, 300 m across"
std::string describeIsland(const ocean::WorldGenerator& world, const ocean::Island& island);

} // namespace game
