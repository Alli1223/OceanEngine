#pragma once

#include "engine/crew/CrewMind.hpp"
#include "engine/items/Fittings.hpp"
#include "engine/multiplayer/Protocol.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

// What the parts of CrewMind share: CrewMind.cpp (getting about, sailing, food, time off),
// CrewWork.cpp (hull, guns, ashore) and CrewLife.cpp (how they get on, and mutiny).
namespace ocean::mind {

using glm::vec2;
using glm::vec3;

inline constexpr float kLift = 40.0f;          // the walk map only knows places above the sea, and there are decks below it
inline constexpr float kHungry = 0.6f;
inline constexpr float kHungerSeconds = 700.0f; // from a full stomach to an empty one
inline constexpr float kMischiefSeconds = 75.0f;
inline constexpr size_t kEnoughFood = 8;       // cooked, in the chest
inline constexpr float kAnchorDepth = 62.0f;

inline vec2 flat(vec3 p) { return {p.x, p.z}; }
inline float apart(vec3 a, vec3 b) { return glm::length(flat(a) - flat(b)); }
inline vec3 ahead(float yaw) { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }
inline vec3 turned(vec3 v, float yaw) {
    const float c = std::cos(yaw), s = std::sin(yaw);
    return {c * v.x + s * v.z, v.y, -s * v.x + c * v.z};
}
inline float turn(float from, float to) { return std::remainder(to - from, glm::two_pi<float>()); }
inline bool heldFast(const BoatState& b) { return b.cable > 0.0f || b.dropping || b.holding || std::ranges::any_of(b.lines, &MooringLine::tied); }
inline bool cooked(uint16_t worth) { return fishDone(worth) == Doneness::Cooked; }
inline size_t cookedIn(const TackleBox& t) { return static_cast<size_t>(std::ranges::count_if(t.larder, [](const Stowed& f) { return cooked(f.worth); })); }

inline const Fitting* findFitting(const Adventure& a, uint16_t ship, uint16_t id) {
    const auto boat = std::ranges::find(a.ships(), ship, &FittedBoat::boat);
    if (boat == a.ships().end()) return nullptr;
    const auto it = std::ranges::find(boat->fittings, id, &Fitting::id);
    return it != boat->fittings.end() ? &*it : nullptr;
}
inline const FurniturePiece* pieceOf(const Fitting& f) { return f.spec().furniture() ? &kPieces[static_cast<size_t>(f.spec().piece)] : nullptr; }

} // namespace ocean::mind
