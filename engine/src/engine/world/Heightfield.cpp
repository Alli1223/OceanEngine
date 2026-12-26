#include "engine/world/Heightfield.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

float Heightfield::sample(glm::vec2 worldXZ) const {
    const glm::vec2 g = (worldXZ - origin) / spacing();
    const float maxIndex = static_cast<float>(resolution - 1);
    const float x = std::clamp(g.x, 0.0f, maxIndex);
    const float y = std::clamp(g.y, 0.0f, maxIndex);
    const auto i0 = static_cast<uint32_t>(std::min(std::floor(x), maxIndex - 1.0f));
    const auto j0 = static_cast<uint32_t>(std::min(std::floor(y), maxIndex - 1.0f));
    const float fx = x - static_cast<float>(i0);
    const float fy = y - static_cast<float>(j0);
    const float h00 = at(i0, j0), h10 = at(i0 + 1, j0), h01 = at(i0, j0 + 1), h11 = at(i0 + 1, j0 + 1);
    return std::lerp(std::lerp(h00, h10, fx), std::lerp(h01, h11, fx), fy);
}

glm::vec3 Heightfield::normal(glm::vec2 worldXZ) const {
    const float e = spacing();
    const float dx = sample(worldXZ + glm::vec2(e, 0)) - sample(worldXZ - glm::vec2(e, 0));
    const float dz = sample(worldXZ + glm::vec2(0, e)) - sample(worldXZ - glm::vec2(0, e));
    return glm::normalize(glm::vec3(-dx, 2.0f * e, -dz));
}

} // namespace ocean
