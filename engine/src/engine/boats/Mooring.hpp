#pragma once

#include "engine/boats/Boat.hpp"

#include <glm/vec2.hpp>

#include <optional>
#include <span>

// Mooring lines: rope from a cleat on a ship's rail to a bollard on a pier.
// The server ties and casts them off and lets them pull on the ship (Boat.cpp);
// how the rope hangs is only for show (RopeView).
namespace ocean {

class WorldColliders;
struct PlayerState;

inline constexpr float kThrow = 12.0f; // metres a line can be thrown

// What pressing "use" would do for somebody standing by a cleat or a bollard.
struct MooringAction {
    uint16_t boat = 0;
    uint8_t line = 0;     // index into BoatType::cleats
    bool castOff = false; // otherwise: tie it to
    glm::vec3 post{0.0f};
};
std::optional<MooringAction> reachableMooring(const PlayerState& player, std::span<const BoatState> boats, const WorldColliders& colliders, bool chosen = false); // chosen: even if a station is nearer
void applyMooring(BoatState& boat, const MooringAction& action);

size_t linesTied(const BoatState& boat);
// Any bollard a line could reach?
bool pierWithinReach(const BoatState& boat, const WorldColliders& colliders);

// Where a pier has room for a ship: a point on its edge, and the way out to sea.
struct Berth {
    glm::vec3 edge{0.0f};
    glm::vec2 out{0.0f, 1.0f};
    glm::vec2 sea{1.0f, 0.0f}; // along the pier, away from the land
    float head = 16.0f;        // metres from here to the end of the pier
    float arm = 0.0f;          // how far the pier's arm reaches out there, past her side
    bool across = false;       // at the very end of it: deep water both ways
    float longest = 200.0f;    // metres of ship there is room for
};
float mooredFurther(uint16_t type, const Berth& berth); // metres out from the middle of it: a very long ship
bool fits(uint16_t type, const Berth& berth); // short enough for it, and to lie clear of the arm
// Port side to the pier, all lines on that side made fast, anchor up.
void moorAlongside(BoatState& boat, const Berth& berth, const WorldColliders& colliders);
// All lines on one side, to whatever bollards they reach. side: 1 = port, -1 = starboard.
void tieAlongside(BoatState& boat, float side, const WorldColliders& colliders);

} // namespace ocean
