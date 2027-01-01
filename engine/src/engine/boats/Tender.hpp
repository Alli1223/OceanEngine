#pragma once

#include "engine/boats/Boat.hpp"

#include <optional>
#include <span>
#include <vector>

// Rowing boats: rowed by up to two people, towed by a ship on a rope, or hung in her davits.
//
//   tied    a rope from the ring in the bow to a place on the ship (tiePoints). It pulls on both
//           of them (TowLine, Boat.cpp). Under way the crew walks it aft, so that she is towed astern.
//   hung    in davits (BoatType::davits): lifted off the deck, swung out and lowered, and back.
//
// The server decides about both; "use" does what reachableTender() says.
namespace ocean {

class SeaSurface;
struct PlayerState;

// --- Where a rope can be made fast: at the stern, by each boarding ladder, under each pair of davits
struct TiePoint {
    glm::vec3 at{0.0f};
    int ladder = -1; // index into BoatType::ladders
    int davit = -1;
    bool stern() const { return ladder < 0 && davit < 0; }
};
const std::vector<TiePoint>& tiePoints(uint16_t type); // the first is the stern

// --- Davits
struct HangPose {
    glm::vec3 position{0.0f}; // of the boat, in the ship
    float swing = 0.0f;       // of the davits: 0 = inboard, pi = out over the water
};
HangPose hangPose(const DavitSpec& davit, float out); // out: metres of the way from the deck to the water
float lengthOfWay(const DavitSpec& davit);
inline constexpr float kDavitReach = 1.75f, kDavitHigh = 2.66f; // of the arm, from its foot (meshDavit)
// Moves her with the ship. True when she has just been set afloat.
bool stepHanging(BoatState& boat, const BoatState& ship, const SeaSurface& sea, float dt);
void stow(BoatState& boat, const BoatState& ship, uint8_t davit); // on deck at once
bool davitFree(std::span<const BoatState> boats, const BoatState& ship, size_t davit);

// --- The rope
// What the crew does with it. rank: how many others are towed on shorter ropes.
void tendRope(BoatState& boat, const BoatState& ship, int rank, float dt);
TowLine towLine(const BoatState& boat, const BoatState& ship);
void tieTo(BoatState& boat, const BoatState& ship, uint8_t point); // with as much rope as it takes
void streamAstern(BoatState& boat, const BoatState& ship, int rank); // put there at once
bool holds(const BoatState& ship, const BoatState& boat); // tied to her or hung on her

// --- Oars
inline constexpr float kOarIn = 0.72f, kOarOut = 1.80f; // metres from the rowlock to the handle, and to the end of the blade
struct OarPose {
    glm::vec3 lock{0.0f}, along{1.0f, 0.0f, 0.0f}; // along: towards the blade
    glm::vec3 handle() const { return lock - along * (kOarIn - 0.08f); }
};
// side: 0 = port, 1 = starboard. out: 0 = laid in the boat, 1 = in the rowlock.
OarPose oarPose(const BoatType& type, const Stroke& stroke, size_t rower, size_t side, float out);

// --- What pressing "use" would do
struct TenderAction {
    enum class Kind : uint8_t {
        Tie,       // boat to the point of the ship
        CastOff,
        Lower,     // out of the davits
        Raise,     // back up, half way down
        Hoist,     // from the water into the davits
        Bring,     // from the stern to the ladder
        ClimbDown, // into her, by the ladder: the player does that themselves
    } kind{};
    uint16_t boat = 0, ship = 0;
    uint8_t point = 0; // tie point; Lower, Raise, Hoist: davit; ClimbDown: ladder
};
std::optional<TenderAction> reachableTender(const PlayerState& player, std::span<const BoatState> boats, bool chosen = false); // chosen: even if a station is nearer
// Under the davits she can be hoisted, which is what reachableTender() says, but her rope can be cast off as well.
std::optional<TenderAction> reachableRope(const PlayerState& player, std::span<const BoatState> boats);
// On a ship, a mooring line within reach comes before a rope to a boat.
bool yieldsToMooring(const TenderAction& action, const PlayerState& player);
void applyTender(std::span<BoatState> boats, const TenderAction& action);

// A rowing boat that lies in the water within `reach` of a point (in the world), seen from above
const BoatState* tenderBeside(std::span<const BoatState> boats, glm::vec3 at, float reach);

} // namespace ocean
