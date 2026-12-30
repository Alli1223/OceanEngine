#pragma once

#include <glm/vec2.hpp>

// The shape of one flooded field, known to its mesh (meshes/Japan.cpp) and to those who walk into it
// (WorldColliders). Fields lie side by side in a grid, each level, and share the banks between them.
// Heights are from the prop's own origin; the water is as high as in a rock pool, which is what draws it.
namespace ocean {

inline constexpr glm::vec2 kPaddyHalf{3.5f, 2.6f}; // to the middle of the banks
inline constexpr float kPaddyMud = 0.21f, kPaddyBank = 0.50f, kPaddyFoot = -1.3f, kPaddyCrest = 0.24f; // half the width of a bank on top

} // namespace ocean
