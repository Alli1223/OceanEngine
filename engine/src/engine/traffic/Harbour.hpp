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
    std::optional<Berth> head;    // across the end of a grand pier: the crew's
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
// halfLength: of a ship that needs more room than most to turn.
std::vector<glm::vec2> planRoute(const WorldGenerator& world, glm::vec2 from, glm::vec2 to, std::span<const Shoal> shoals = {}, float halfLength = 0.0f);

// --- In and out of a berth

// A ship from above: a line along her keel, and half her beam round it
struct Outline {
    glm::vec2 a{0.0f}, b{0.0f};
    float radius = 0.0f;
};
Outline outline(glm::vec2 at, float heading, uint16_t type);
Outline outline(const BoatState& boat);
float gap(const Outline& p, const Outline& q); // between their sides; < 0 = they touch

// Where she lies at a pier: bow to the land, so that she can sail straight in.
struct BerthPlace {
    glm::vec2 at{0.0f}, abreast{0.0f}, gate{0.0f}; // made fast; off it, where she stops; and outside the piers
    glm::vec2 basin{0.0f};                         // in the middle of the channel, with room to turn round
    float heading = 0.0f;
};
BerthPlace placeAt(const Berth& berth, uint16_t type);

struct WarpLeg {
    glm::vec2 to{0.0f};
    std::optional<float> heading; // none: bow first
    float speed = 1.0f;
};
struct Approach {
    std::vector<WarpLeg> legs; // from the mouth of the harbour
    float side = 1.0f;         // the pier is to port, -1 = starboard
    Outline lies;              // once she is there
};
// For a ship of the crew's. Nothing: she does not fit in there, or it is too shallow for her.
std::optional<Approach> approachTo(const WorldGenerator& world, const Harbour& harbour, const Berth& berth, uint16_t type, float heading);
// From the berth she lies in to the mouth. Empty: she lies somewhere else.
std::vector<WarpLeg> wayOut(const Harbour& harbour, const BoatState& boat);

} // namespace ocean
