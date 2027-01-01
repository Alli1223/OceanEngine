#pragma once

#include "engine/items/ItemType.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

// Things that have been put in their place aboard: furniture above all. They stay there,
// whatever the sea does, until somebody takes them up again. People bump into them.
namespace ocean {

struct BoatState;

inline constexpr size_t kMaxFittings = 640; // per ship. A big one comes furnished with hundreds

inline constexpr float kFittingReach = 120.0f; // fore and aft of the middle of the ship

struct Fitting {
    uint16_t id = 0; // shares its numbers with ItemState
    uint8_t type = 0;
    uint16_t worth = 0;
    glm::vec3 position{0.0f}; // boat space. Of the underside; the back on a wall; the hook on a ceiling
    float yaw = 0.0f;

    const ItemType& spec() const { return itemTypes()[type]; }
};
struct FittedBoat {
    uint16_t boat = 0;
    uint32_t revision = 0; // goes up with every change
    std::string title;     // of a ship that somebody has designed
    std::vector<Fitting> fittings;
};

// As exactly as it travels over the network, so that both sides collide with the same thing.
Fitting rounded(Fitting f);
std::vector<Fitting> deliveredWith(const BoatType& type); // without ids
// Ships that were furnished before the fish chest had its place in the galley: there it goes, unless somebody has moved it, and an ice box beside it.
// Shelves for food and wood, in ships from before there were any, where new ships have them. Casks and crates that stood there
// make room, as does a shelf with no place of its own: returns what has to go into the store instead.
std::vector<uint8_t> addShelves(const BoatType& type, std::vector<Fitting>& fittings, const std::function<uint16_t()>& newId);
void moveFishChest(const BoatType& type, std::vector<Fitting>& fittings, const std::function<uint16_t()>& newId);
// The ship's own solids, then one for every fitting that has any.
std::shared_ptr<const std::vector<Solid>> solidsWith(const BoatType& type, std::span<const Fitting> fittings);
// The room it takes up. Rests on it, hangs from it or leans on it.
Solid roomOf(const ItemType& type, glm::vec3 position, float yaw);

// The top of whatever is under a point, or minus infinity. slack: how far beyond its edges still counts.
float floorUnder(std::span<const Solid> solids, glm::vec3 p, float slack = 0.0f);
// How to move a level to have it clear of b, if they overlap.
std::optional<glm::vec2> pushOut(const Solid& a, const Solid& b);

struct RayHit {
    float distance = 0.0f;
    glm::vec3 point{0.0f}, normal{0.0f};
    size_t solid = 0;
};
std::optional<RayHit> castRay(std::span<const Solid> solids, glm::vec3 from, glm::vec3 direction, float reach);

// Where somebody's eyes are and what they look at, in the ship's space. The view does not lean
// with the ship, so this is not simply their yaw and pitch.
struct Gaze {
    glm::vec3 eye{0.0f}, look{0.0f, 0.0f, 1.0f};
};
struct PlayerState;
Gaze gazeAboard(const PlayerState& player, const BoatState& boat);

inline constexpr float kFitReach = 3.4f;   // from the eyes
inline constexpr int kTurnSteps = 24;      // of 15 degrees
struct Placement {
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    bool fits = false;
};
// Where a thing would go if somebody put it down now. Client and server ask the same question.
// turn: steps away from facing them, or from facing away from the wall. people: whose toes to mind.
Placement placementFor(const ItemType& type, int turn, const Gaze& gaze, const BoatType& ship, std::span<const Fitting> fittings, std::span<const glm::vec3> people);
// What they are looking at within reach, if nothing else is in between.
const Fitting* fittingInView(const Gaze& gaze, const BoatType& ship, std::span<const Fitting> fittings);
// After one has gone: whatever stood on it comes down.
void settleFittings(const Fitting& gone, const BoatType& ship, std::vector<Fitting>& fittings);

} // namespace ocean
