#pragma once

#include "engine/boats/Boat.hpp"
#include "engine/core/Hash.hpp"
#include "engine/player/Player.hpp"

#include <glm/vec3.hpp>

#include <optional>

// Holes in the hull and the water that comes in through them. Hitting something hard, or a
// storm, stoves in the planks at one of the ship's leak sites (BoatType::leakSites). The crew
// nails planks over them, and pumps and bails. When she is full she founders.
// The server runs this; clients see BoatState::leaks and BoatState::water.
namespace ocean {

inline constexpr float kNailSeconds = 0.5f;      // per blow of the hammer
inline constexpr int kNailsPerSize = 3;          // blows to make a hole one size smaller
inline constexpr float kFounderSeconds = 18.0f;  // from full to gone
inline constexpr float kHarmlessBlow = 2.2f;     // m/s: what the hull shrugs off

int openLeaks(const BoatState& boat);
// Height of the water inside, boat space; nothing if she is dry.
std::optional<float> waterInside(const BoatState& boat);
// The open leak somebody could work on, or -1. Client and server ask the same question.
int leakInReach(const PlayerState& player, const BoatState& boat);
// Do they stand where there is water to scoop up?
bool canScoop(const PlayerState& player, const BoatState& boat);
// Would a bucket emptied now go over the side?
bool overboard(const PlayerState& player, const BoatState& boat);

// Opens or widens the leak nearest to a place (boat space). size: 1..3.
void springLeak(BoatState& boat, glm::vec3 near, int size);

enum class DamageEvent : uint8_t { None, Holed, Foundering, Lost };
// storm: 0..1 where she is. manned: is anybody aboard? Seams only open under way, not while everybody is ashore.
DamageEvent stepDamage(BoatState& boat, float storm, bool manned, Rng& rng, float dt);

// What one person's hands do to the hull, step by step.
struct HullWork {
    bool held = false;   // the button, during the last step
    float stroke = 0.0f; // seconds into this blow
    int nails = 0, leak = -1;
};
void workOnHull(HullWork& work, PlayerState& player, const PlayerInput& input, BoatState* boat, float dt, uint16_t* planks = nullptr); // planks: what is left of them, or there is no end to them. Without any it takes longer

} // namespace ocean
