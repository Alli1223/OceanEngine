#include "engine/render/ShadowCascades.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

ShadowCascades fitShadowCascades(const glm::mat4& invView, float fovY, float aspect, float nearPlane, float shadowDistance,
                                 glm::vec3 lightDir, uint32_t resolution, float splitLambda) {
    ShadowCascades out;
    // Practical split scheme: blend of logarithmic and uniform splits.
    std::array<float, kShadowCascades + 1> splits{};
    const float n = std::max(nearPlane, 0.1f), f = shadowDistance;
    splits[0] = n;
    for (int i = 1; i <= kShadowCascades; ++i) {
        const float s = static_cast<float>(i) / kShadowCascades;
        const float logSplit = n * std::pow(f / n, s);
        const float uniSplit = n + (f - n) * s;
        splits[static_cast<size_t>(i)] = splitLambda * logSplit + (1.0f - splitLambda) * uniSplit;
    }

    const float tanY = std::tan(fovY * 0.5f), tanX = tanY * aspect;
    const glm::vec3 L = glm::normalize(lightDir);
    const glm::vec3 up = std::abs(L.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
    constexpr float kCasterReach = 400.0f; // casters this far towards the light still land in the map

    for (int c = 0; c < kShadowCascades; ++c) {
        const float d0 = splits[static_cast<size_t>(c)], d1 = splits[static_cast<size_t>(c + 1)];
        // Bounding sphere of the frustum slice (rotation invariant: no shimmering when turning).
        const float centreDepth = std::min(0.5f * (d0 + d1) * (1.0f + tanX * tanX + tanY * tanY), d1);
        const glm::vec3 centreView{0.0f, 0.0f, -centreDepth};
        const glm::vec3 farCorner{tanX * d1, tanY * d1, -d1};
        const glm::vec3 nearCorner{tanX * d0, tanY * d0, -d0};
        float radius = std::max(glm::length(farCorner - centreView), glm::length(nearCorner - centreView));
        radius = std::ceil(radius * 16.0f) / 16.0f;
        glm::vec3 centre = glm::vec3(invView * glm::vec4(centreView, 1.0f));

        // Snap the centre to whole shadow texels in light space.
        const glm::mat4 lightRot = glm::lookAt(glm::vec3(0.0f), -L, up);
        const float texel = 2.0f * radius / static_cast<float>(resolution);
        glm::vec3 ls = glm::vec3(lightRot * glm::vec4(centre, 1.0f));
        ls.x = std::floor(ls.x / texel) * texel;
        ls.y = std::floor(ls.y / texel) * texel;
        centre = glm::vec3(glm::inverse(lightRot) * glm::vec4(ls, 1.0f));

        const glm::vec3 eye = centre + L * (radius + kCasterReach);
        const glm::mat4 view = glm::lookAt(eye, centre, up);
        const glm::mat4 proj = glm::ortho(-radius, radius, -radius, radius, 0.0f, 2.0f * radius + kCasterReach);
        out.viewProj[static_cast<size_t>(c)] = proj * view;
        out.splits[c] = d1;
        out.texelWorld[c] = texel;
        out.centers[static_cast<size_t>(c)] = centre;
        out.radii[static_cast<size_t>(c)] = radius;
    }
    return out;
}

} // namespace ocean
