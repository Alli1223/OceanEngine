#pragma once

#include "engine/boats/Boat.hpp"
#include "engine/items/ItemType.hpp"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace ocean {

class SeaSurface;
class WorldColliders;
class WorldGenerator;
struct PlayerState;

// Something in a wagon
struct Loaded {
    uint8_t type = 0;
    uint16_t worth = 0; // of a chest

    const ItemType& spec() const { return itemTypes()[type]; }
};

// Aboard, everything is in the boat's space, like people are.
struct ItemState {
    uint16_t id = 0;
    uint8_t type = 0;
    uint8_t holder = 0;  // player carrying it, 0 = nobody
    uint16_t boat = 0;   // 0 = in the world
    uint16_t worth = 0;  // gold
    glm::vec3 position{0.0f}; // middle of its underside
    glm::vec3 velocity{0.0f};
    float yaw = 0.0f;
    std::vector<Loaded> load; // of a wagon, the latest last
    uint8_t follows = 0;      // a pet: the player it runs after

    const ItemType& spec() const { return itemTypes()[type]; }
};
glm::vec3 worldPosition(const ItemState& item, std::span<const BoatState> boats);
// Where the wagon is that somebody pushes, in their own space: before them, on the ground
glm::vec3 wagonSpot(const PlayerState& by, const SeaSurface& sea, const WorldGenerator& world);
void changeFrame(ItemState& item, uint16_t boat, std::span<const BoatState> boats);

// How a boat is being thrown about: what is loose on her deck feels it.
struct BoatMotion {
    uint16_t boat = 0;
    glm::vec3 acceleration{0.0f}, twist{0.0f}; // linear and angular, world space
};

struct ItemEnvironment {
    std::span<const BoatState> boats;
    std::span<const BoatMotion> motions;
    const SeaSurface& sea; // at the time of the step
    const WorldGenerator& world;
    const WorldColliders& colliders;
};
// Loose items: they fall, slide, bounce off walls, float and drift.
void stepItem(ItemState& item, const ItemEnvironment& env, float dt);
// Two of them don't fit in the same place.
void separateItems(std::span<ItemState> items);
// From somebody's hands to a spot in front of them, without passing through a wall.
void letGo(ItemState& item, glm::vec3 from, glm::vec3 to, const ItemEnvironment& env);

// Between two moments, for showing.
ItemState interpolateItems(const ItemState& a, const ItemState& b, float t, std::span<const BoatState> boats);

} // namespace ocean
