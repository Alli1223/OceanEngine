#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <vector>

namespace ocean {

// Square, regularly sampled terrain height map in world space (Y up).
// Sample (i, j) sits at origin + (i, j) * spacing.
struct Heightfield {
    uint32_t resolution = 0; // samples per side
    glm::vec2 origin{0.0f};  // world XZ of sample (0, 0)
    float size = 0.0f;       // world extent of one side
    std::vector<float> heights;

    float spacing() const { return size / static_cast<float>(resolution - 1); }
    float at(uint32_t i, uint32_t j) const { return heights[j * resolution + i]; }
    // Bilinear height at a world XZ position (clamped to the edges).
    float sample(glm::vec2 worldXZ) const;
    glm::vec3 normal(glm::vec2 worldXZ) const;
};

} // namespace ocean
