#pragma once

#include "engine/boats/Boat.hpp"

#include <span>

// Ships that have run on to a beach or a shoal. Whoever wades or swims beside one can push her off again,
// slowly, and faster if there are more of them (Order::PushShip, for as long as the key is held).
namespace ocean {

struct PlayerState;

bool stranded(const BoatState& ship, const WorldGenerator& world, float water = 0.6f); // less than that under her keel somewhere
glm::vec2 wayOut(const BoatState& ship, const WorldGenerator& world); // the direction in which it is deep soonest
// The stranded ship they can push from where they are, or null
const BoatState* pushable(const PlayerState& player, std::span<const BoatState> ships, const WorldGenerator& world, float water = 0.6f);
// Aboard one that is stranded: they have to get off to do that
inline constexpr double kPushLasts = 0.5; // seconds that one order counts for
Shove shoveOf(const BoatState& ship, const WorldGenerator& world, int people);

} // namespace ocean
