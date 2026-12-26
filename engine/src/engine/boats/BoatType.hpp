#pragma once

#include "engine/physics/Solids.hpp"
#include "engine/world/Props.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <string>
#include <vector>

// Data model of a boat type. To add a new kind of boat:
//   1. write a function returning a BoatType (see types/Sloop.cpp), with meshes
//      for its parts (world/meshes/Boats.cpp, PropCatalog.cpp),
//   2. list it in boatTypes() (BoatType.cpp).
// Mass, buoyancy, stability, hull collision, the hole the hull makes in the
// rendered water, controls and networking all follow from this data.
//
// Boat space: +Z is the bow, +Y up, +X port (left); y = 0 is the waterline at rest.
namespace ocean {

inline constexpr size_t kMaxSails = 4;

struct HullSection {
    float z;
    float halfBeam; // at the rim
    float keel;     // y of the lowest point
    float rim;      // y of the top of the bulwark
};
struct HullShape {
    std::vector<HullSection> sections; // stern to bow
    float fullness = 0.4f;             // cross-section: small = boxy, 1 = V-shaped

    HullSection at(float z) const;             // smooth in between
    float halfWidth(float z, float y) const;   // outer skin; 0 above, below, ahead or behind
    float zMin() const { return sections.front().z; }
    float zMax() const { return sections.back().z; }
};

struct SailSpec {
    glm::vec3 mast{0.0f};        // where the yard crosses the mast
    float share = 1.0f;          // of the boat's total sail power
    float maxAngle = 1.05f;      // the yard swings this far either way, radians
    float hoistSpeed = 0.28f, turnSpeed = 0.7f; // per second
};

enum class StationKind : uint8_t { Helm, Sail, Anchor };
struct StationSpec {
    StationKind kind = StationKind::Helm;
    glm::vec3 stand{0.0f}; // feet of the person using it
    float facing = 0.0f;   // yaw, 0 = towards the bow
    uint32_t index = 0;    // which sail
};

struct LadderSpec {
    glm::vec3 foot{0.0f}; // just outside the hull, under water
    float top = 1.0f;     // height of the deck it leads to
    glm::vec2 inward{1.0f, 0.0f}; // direction to step off at the top
};

// Visible pieces and what moves them.
enum class PartMotion : uint8_t { Fixed, Wheel, Rudder, Yard, SailCloth, Capstan, Anchor, Flag };
struct PartSpec {
    PropKind mesh;
    PartMotion motion = PartMotion::Fixed;
    glm::vec3 pivot{0.0f};
    uint32_t index = 0; // which sail
    float yaw = 0.0f, scale = 1.0f;
};

struct BoatType {
    std::string id, name;
    HullShape hull;

    // Handling
    float centreOfMass = -0.75f; // y; lower = stiffer (ballast)
    float rollDamping = 1.1f, pitchDamping = 3.0f; // per second
    float heaveDamping = 1.8f;  // per second; how closely she follows the sea up and down
    float flare = 4.0f;         // extra lift where the hull is pushed below its waterline
    float slam = 0.25f;         // resistance to dropping into the water
    float topSpeed = 9.0f;      // m/s, all sails full and set to a 7.5 m/s wind
    float acceleration = 0.7f;  // m/s^2, from standstill
    float drift = 0.35f;        // share of the speed the sails give without any help from the wind
    float turnRate = 0.36f;     // rad/s at speed
    float wheelSpeed = 0.65f;   // full lock per second
    float heel = 0.12f;         // sideways push of the wind relative to the drive

    std::vector<SailSpec> sails;
    glm::vec3 hawse{0.0f};      // where the anchor cable leaves the hull
    float cableSpeed = 7.0f, raiseSpeed = 2.4f, maxCable = 80.0f; // m/s, m/s per person, m

    std::vector<Solid> solids;  // decks, bulwarks, masts
    std::vector<LadderSpec> ladders;
    std::vector<StationSpec> stations;
    std::vector<glm::vec3> spawns;
    std::vector<PartSpec> parts;
    std::vector<glm::vec3> lanterns;
};

struct DeckLevel {
    float zMin, zMax, y;
};
struct HullGate { // opening in the bulwark on both sides
    float zMin, zMax;
};
// Collision for a hull: decks filling it at the given levels, and its skin up to the rim.
void addHullSolids(BoatType& type, const std::vector<DeckLevel>& decks, const std::vector<HullGate>& gates);

BoatType sloop();
// Every boat type in the game. The index is what goes over the network.
const std::vector<BoatType>& boatTypes();

} // namespace ocean
