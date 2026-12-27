#pragma once

#include "engine/world/IslandType.hpp"

#include <glm/vec2.hpp>

#include <array>
#include <cstdint>
#include <vector>

// How big a village is and how its streets run. A new size of place: a row in settlementTypes().
// A new way to lay out streets: name it in StreetPlan and write it in planSettlement(). Terrain,
// planting, houses (Village.cpp) and the people (VillageLife.cpp) all follow the streets.
namespace ocean {

struct Island;
struct WorldParams;

enum class StreetPlan : uint8_t {
    Ring,     // no streets: houses round the square
    Strand,   // one street along the shore
    Spine,    // one street inland from the square, with lanes across it
    Terraces, // rows along the shore, one above the other
    Fan,      // streets out from the square in all directions
    Count
};
enum class PierKind : uint8_t { Plain, Hooked, Grand }; // Hooked: with an arm at its head

struct SettlementType {
    const char* name;
    IntRange houses;
    float weight;     // relative frequency, on islands of a suitable size
    Range island;     // radius of those
    std::array<float, static_cast<size_t>(StreetPlan::Count)> plans; // weights
    PierKind pier;
    float bay;        // radius of the bay it lies on
    float channel;    // half width of the deep water in front of the pier
    Range rise;       // how steeply it climbs away from the sea
    int stalls;       // on the market
    float festoons;   // chance of lights over the square
    bool paved;
    float lamps;      // metres between street lights
    int people;       // at most
    std::array<float, 2> quays; // more piers for ships: metres to the side of the main one, 0 = none. Only where the bay is wide enough
};
const std::vector<SettlementType>& settlementTypes();

struct Street {
    glm::vec2 a{0.0f}, b{0.0f}; // the same: a small square
    float width = 4.6f;
    bool square() const { return a == b; }
};
inline constexpr size_t kMaxStreets = 26;

// Decides what lies on this island and where: type, houses, square, bay, streets, level ground.
void planSettlement(Island& island, const WorldParams& params);

} // namespace ocean
