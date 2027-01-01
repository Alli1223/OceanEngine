#pragma once

#include "engine/characters/Actor.hpp"
#include "engine/world/Furniture.hpp"
#include "engine/world/Props.hpp"

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// What people can do with furniture, aboard and in the villages: sit, sleep, bathe, play. Every
// row is one place for one person; a sofa has three. To make something usable, give it a row in
// Uses.cpp. What it sounds like is in audio/layers/UseLayer.cpp, how they move in Motions.cpp.
namespace ocean {

struct BoatState;
struct FittedBoat;
struct PlayerState;
struct SimulationWorld;

struct FurnitureUse {
    std::optional<Furniture> kind;     // of the piece, or
    PropKind prop = PropKind::Count;   // what stands about outdoors
    const char* verb = "";             // "sit down": what the prompt says
    Stance stance = Stance::Sit;       // Foot: they stand at it, and walk away by just walking
    Motion hands = Motion::LapHands;
    // In the space of the piece. Sit: the seat is kSeat above it. Lie: under their heels, the head towards their own -Z.
    // Soak: on the bottom of the tub. Foot: where they stand.
    glm::vec3 at{0.0f};
    float yaw = 0.0f;
    PropKind held = PropKind::Count;   // in their right hand
    bool stool = false;                // they pull one up
    const char* leave = "get up";
    bool round = false;                // from whichever side they come
    int variant = -1;                  // of the piece; -1: any
};
inline constexpr float kSeat = 0.55f; // of somebody sitting: the seat above their origin

const std::vector<FurnitureUse>& uses(); // PlayerState::use is an index into it + 1
inline constexpr uint16_t kUsable = 0xff00; // PlayerInput::target with Grab: this and the index
inline bool restful(const FurnitureUse& u) { return u.stance != Stance::Foot; }
inline bool undressed(const FurnitureUse& u) { return u.stance == Stance::Lie || u.stance == Stance::Soak; } // hat, coat and boots come off
// A fire to cook on, for somebody with a fish in their arms
inline bool cooksOn(const FurnitureUse& u) { return u.hands == Motion::Cook || u.hands == Motion::WarmHands; }
glm::vec3 useFocus(const FurnitureUse& u, glm::vec3 size); // what one looks at to use it, in the space of the piece (half extents and height)
glm::vec3 useEye(const FurnitureUse& u); // from where they are, in their own space

// Somebody who is using something, and where: that place is taken. In the space of the boat, or the world.
struct Seat {
    uint16_t boat = 0;
    glm::vec3 position{0.0f};
    glm::vec3 piece{0.0f}; // where the furniture stands (the server knows)
};
struct UsePlace {
    uint8_t use = 0; // index
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    float aim = 0.0f; // how straight at it they look, -1..1
    glm::vec3 piece{0.0f}; // where the furniture itself stands
};
// What they look at, within reach and free. Client and server ask the same question.
// clock: sea time, for the villagers who may be there first.
std::optional<UsePlace> findUse(const PlayerState& player, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const SimulationWorld& sim, std::span<const Seat> taken, bool cooking = false);
// All they could use there, that one first. Of two chairs only the better one.
std::vector<UsePlace> findUses(const PlayerState& player, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const SimulationWorld& sim, std::span<const Seat> taken, bool cooking = false);
// Has a villager come to sit, or sleep, where this player is?
bool villagerAt(glm::vec3 place, const SimulationWorld& sim);

// Where the piece itself stands, from where somebody uses it.
glm::vec3 useOrigin(const FurnitureUse& u, glm::vec3 position, float yaw);

// A hammock swings with whoever lies in it.
struct Swing {
    glm::vec3 pivot{0.0f}; // the line it hangs from, along its own Z
    float angle = 0.0f;
};
Swing hammockSwing(glm::vec3 lying, float yaw, double time);

} // namespace ocean
