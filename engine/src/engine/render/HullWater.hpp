#pragma once

#include <glm/vec4.hpp>

#include <array>
#include <cstdint>

namespace ocean {

// What a boat does to the rendered water: the hole its hull makes, foam along the
// waterline and the wake behind it. GPU layout: shaders/include/hull.glsl (Hull).
inline constexpr size_t kHullSections = 32, kHullRooms = 4, kWakePoints = 40, kMaxHulls = 8, kHullSlams = 4;
struct HullWater {
    glm::vec4 position{0.0f}; // w = speed through the water, m/s
    glm::vec4 rotation{0.0f, 0.0f, 0.0f, 1.0f};
    glm::vec4 extent{0.0f};   // x = z of the stern, y = z of the bow, z = fullness, w = number of wake points
    glm::vec4 bounds{0.0f};   // area touched by hull and wake: min xz, max xz
    std::array<glm::vec4, kHullSections> sections{}; // evenly spaced, stern to bow: x = half beam, y = keel, z = rim, w = how high the water is piled up against it
    std::array<glm::vec4, kWakePoints> wake{};       // newest first: xy = position, z = age, w = strength
    // The bow crashing into waves: where (w = seconds ago, < 0 = unused), and xz = heading, y = strength, w = speed.
    std::array<glm::vec4, kHullSlams> slams{glm::vec4(-1.0f), glm::vec4(-1.0f), glm::vec4(-1.0f), glm::vec4(-1.0f)}, slamMotion{};
    std::array<glm::vec4, kHullRooms> rooms{}; // z min, z max, y min, y max
};
static_assert(sizeof(HullWater) == 88 * 16);

} // namespace ocean
