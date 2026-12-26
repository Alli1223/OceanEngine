#pragma once

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>

namespace ocean {

// Clip-space frustum planes (Gribb-Hartmann), for culling chunks and instances.
struct Frustum {
    std::array<glm::vec4, 6> planes{};

    static Frustum fromMatrix(const glm::mat4& m) {
        Frustum f;
        const glm::vec4 r0{m[0][0], m[1][0], m[2][0], m[3][0]};
        const glm::vec4 r1{m[0][1], m[1][1], m[2][1], m[3][1]};
        const glm::vec4 r2{m[0][2], m[1][2], m[2][2], m[3][2]};
        const glm::vec4 r3{m[0][3], m[1][3], m[2][3], m[3][3]};
        f.planes = {r3 + r0, r3 - r0, r3 + r1, r3 - r1, r2, r3 - r2}; // z in [0, 1]
        for (glm::vec4& p : f.planes) p /= glm::length(glm::vec3(p));
        return f;
    }

    bool intersectsBox(glm::vec3 min, glm::vec3 max) const {
        for (const glm::vec4& p : planes) {
            const glm::vec3 positive{p.x >= 0.0f ? max.x : min.x, p.y >= 0.0f ? max.y : min.y, p.z >= 0.0f ? max.z : min.z};
            if (glm::dot(glm::vec3(p), positive) + p.w < 0.0f) return false;
        }
        return true;
    }

    bool intersectsSphere(glm::vec3 c, float r) const {
        for (const glm::vec4& p : planes)
            if (glm::dot(glm::vec3(p), c) + p.w < -r) return false;
        return true;
    }
};

} // namespace ocean
