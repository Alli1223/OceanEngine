#pragma once

#include "engine/boats/BoatType.hpp"

#include <vector>

// The parts of a floor plan, for ships with rooms. A layout header (BargeLayout.hpp, JunkLayout.hpp)
// lists them once; addPlan makes the collision of them, meshes/PlanParts.hpp what one sees.
namespace ocean::ship_plan {

inline constexpr float kSlab = 0.16f; // thickness of a deck

// A flight of steps: from (x, top) at zTop, down towards +Z or -Z.
struct Stairs {
    float x, halfWidth, zTop, direction, run; // run per step
    float bottom, top;
    int risers; // the last one is the step onto the deck above
    glm::vec3 step(int i) const { // top centre of step i = 1 .. risers - 1, counted from below
        return {x, bottom + (top - bottom) * static_cast<float>(i) / static_cast<float>(risers), zTop + direction * run * (static_cast<float>(risers - i) - 0.5f)};
    }
};

struct Door {
    float at; // along the wall
    float half = 0.45f, height = 1.95f;
};
// Across the ship (at = z, from .. to = x) or along her (at = x, from .. to = z).
struct Wall {
    bool across = true;
    float at = 0.0f, from = -99.0f, to = 99.0f; // cut off where the hull is
    float bottom = 0.0f, top = 0.0f;
    std::vector<Door> doors{};
};
inline constexpr float kWallHalf = 0.07f;

struct Rail {
    glm::vec3 from, to;
};
inline constexpr float kRailHeight = 0.9f;

struct Plan {
    std::vector<DeckLevel> decks; // lowest first
    std::vector<HullGate> gates;
    std::vector<Stairs> stairs;
    std::vector<Wall> walls;
    std::vector<Rail> rails;
};

// Decks, skin, walls, stairs and rails of her, as things to walk on and bump into.
void addPlan(BoatType& type, const Plan& plan);
// A post, mast or block: foot, height, half width.
void addPost(BoatType& type, glm::vec3 foot, float height, glm::vec2 half);
// Boarding ladders on both sides at z, up to the deck.
void addBoardingLadders(BoatType& type, float z, float deck);

} // namespace ocean::ship_plan
