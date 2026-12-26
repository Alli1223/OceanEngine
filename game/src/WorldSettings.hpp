#pragma once

#include <engine/world/WorldGenerator.hpp>

#include <string>
#include <string_view>

namespace game {

// The island part of the settings window. Built from the island type data, so new
// types, plants and animals show up without changes here. Returns true when an edit
// is finished and the world should be regenerated.
bool drawWorldSettings(ocean::WorldParams& params);

// Command line: --world name=value. Returns false for unknown names or bad values.
//   home=temperate  cover=forest  village=1  size=200     the island at the start
//   barren=1 sparse=0 wooded=2 forest=5                   how common each cover is
//   tropical=1 temperate=0                                how common each type is
//   villages houses-min houses-max trees plants rocks marine landmarks coast chance spacing size-min size-max
bool setWorldParam(ocean::WorldParams& params, std::string_view name, std::string_view value);

// "Temperate, dense forest, village, 300 m across"
std::string describeIsland(const ocean::WorldGenerator& world, const ocean::Island& island);

} // namespace game
