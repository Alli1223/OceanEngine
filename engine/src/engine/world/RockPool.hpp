#pragma once

#include <glm/common.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cmath>
#include <cstdint>

// The shape of a rock pool, known to its mesh (meshes/RockPools.cpp), to those who walk into it
// (WorldColliders) and to what lives in it (foraging/Foraging.cpp).
namespace ocean {

inline constexpr size_t kPoolSizes = 3; // large, middling, small
inline constexpr std::array<float, kPoolSizes> kPoolRadius{1.85f, 1.25f, 0.80f};
inline constexpr std::array<float, kPoolSizes> kPoolBottom{0.02f, 0.03f, 0.10f}; // above the ground, in the middle
inline constexpr float kPoolWater = 0.37f, kPoolRim = 0.43f;                     // likewise

struct RockPool {
    glm::vec3 foot{0.0f}; // on the ground, in the middle
    float yaw = 0.0f;
    uint8_t size = 0;
    uint32_t seed = 0;
};

// From its middle to the rim, in the direction (cos angle, sin angle) of its own space.
inline float poolEdge(size_t size, float angle) {
    const float s = 1.9f * static_cast<float>(size);
    return kPoolRadius[size] * (1.0f + 0.11f * std::sin(2.0f * angle + s) + 0.065f * std::sin(3.0f * angle + 1.7f * s + 0.6f) + 0.035f * std::sin(5.0f * angle + 2.3f));
}
// How high its bed is, `t` of the way to the rim.
inline float poolBed(size_t size, float angle, float t) {
    const float ledge = 0.05f * std::sin(3.0f * angle + 1.3f) * glm::smoothstep(0.35f, 0.65f, t) * (1.0f - glm::smoothstep(0.75f, 0.95f, t));
    return glm::mix(kPoolBottom[size], kPoolRim, std::pow(t, 3.4f)) + ledge;
}
// A place in it, in its own space
inline glm::vec3 poolPoint(size_t size, float angle, float t, float above = 0.0f) {
    const float r = t * poolEdge(size, angle);
    return {r * std::cos(angle), poolBed(size, angle, t) + above, r * std::sin(angle)};
}
inline glm::vec3 poolToWorld(const RockPool& pool, glm::vec3 p) {
    const float c = std::cos(pool.yaw), s = std::sin(pool.yaw);
    return pool.foot + glm::vec3(c * p.x + s * p.z, p.y, -s * p.x + c * p.z);
}

} // namespace ocean
