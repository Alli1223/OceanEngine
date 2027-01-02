#pragma once

#include "engine/world/Props.hpp"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <string_view>

// Lanterns to hold out in the dark. To add one: a row in lanterns() and a mesh that hangs from a ring at the
// origin (world/meshes/Lanterns.cpp). It is an item, a tool and for sale by itself.
namespace ocean {

struct LanternType {
    std::string_view id;   // of the item, in saved worlds: never change it
    std::string_view name; // with its article
    std::string_view about;
    uint16_t price = 0;    // in gold
    bool market = false;   // merchants have it too; the others are only sold in offices
    PropKind mesh{};
    float hangs = 0.32f;   // from the ring down to its underside, metres
    glm::vec3 color{1.0f, 0.62f, 0.32f};
    float radius = 8.0f, intensity = 2.2f, flicker = 0.3f;
    float throws = 0.0f;   // metres ahead of them that the light falls
    bool wet = false;      // burns in the sea as well
};
std::span<const LanternType> lanterns();

} // namespace ocean
