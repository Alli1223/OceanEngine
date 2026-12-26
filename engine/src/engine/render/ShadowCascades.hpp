#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cstdint>

namespace ocean {

inline constexpr int kShadowCascades = 4;

struct ShadowCascades {
    std::array<glm::mat4, kShadowCascades> viewProj{};
    glm::vec4 splits{0.0f};      // far view depth of each cascade
    glm::vec4 texelWorld{0.0f};  // world size of one texel
    std::array<glm::vec3, kShadowCascades> centers{};
    std::array<float, kShadowCascades> radii{};
};

// Fits stable (texel-snapped, rotation-invariant) cascades to the view frustum.
ShadowCascades fitShadowCascades(const glm::mat4& invView, float fovY, float aspect, float nearPlane, float shadowDistance,
                                 glm::vec3 lightDir, uint32_t resolution, float splitLambda = 0.82f);

} // namespace ocean
