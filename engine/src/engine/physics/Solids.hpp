#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <span>

namespace ocean {

// Collision box, rotated about the vertical axis only. In world space for
// buildings, docks and trees; in the boat's own space for decks and railings.
struct Solid {
    glm::vec3 center{0.0f};
    glm::vec3 half{0.5f};
    float yaw = 0.0f; // the box's local +Z faces (sin yaw, cos yaw)

    float top() const { return center.y + half.y; }
    float bottom() const { return center.y - half.y; }
    glm::vec2 toLocal(glm::vec2 p) const;      // horizontal position in the box's frame
    glm::vec2 directionToWorld(glm::vec2 d) const;
};

// A standing person: feet position, vertical cylinder.
struct Body {
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
};
struct BodyShape {
    float radius = 0.3f, height = 1.75f, step = 0.48f;
};

// Pushes the body out of the boxes horizontally (stepping onto low ones) and
// returns the highest surface it can stand on, or -infinity.
float resolveSolids(std::span<const Solid> solids, const BodyShape& shape, Body& body);

} // namespace ocean
