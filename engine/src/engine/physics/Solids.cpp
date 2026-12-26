#include "engine/physics/Solids.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace ocean {

glm::vec2 Solid::toLocal(glm::vec2 p) const {
    const glm::vec2 d = p - glm::vec2(center.x, center.z);
    const float c = std::cos(yaw), s = std::sin(yaw);
    return {c * d.x - s * d.y, s * d.x + c * d.y};
}
glm::vec2 Solid::directionToWorld(glm::vec2 d) const {
    const float c = std::cos(yaw), s = std::sin(yaw);
    return {c * d.x + s * d.y, -s * d.x + c * d.y};
}

float resolveSolids(std::span<const Solid> solids, const BodyShape& shape, Body& body) {
    float ground = -std::numeric_limits<float>::infinity();
    for (int pass = 0; pass < 2; ++pass) // corners need a second look
        for (const Solid& box : solids) {
            const float feet = body.position.y;
            const float reach = shape.radius + glm::length(glm::vec2(box.half.x, box.half.z));
            const glm::vec2 xz{body.position.x, body.position.z};
            if (glm::dot(xz - glm::vec2(box.center.x, box.center.z), xz - glm::vec2(box.center.x, box.center.z)) > reach * reach) continue;
            const glm::vec2 p = box.toLocal(xz), half{box.half.x, box.half.z};
            const glm::vec2 nearest = glm::clamp(p, -half, half), away = p - nearest;
            const float distance = glm::length(away);

            if (box.top() <= feet + shape.step) { // something to stand on
                if (distance < shape.radius * 0.6f) ground = std::max(ground, box.top());
                continue;
            }
            if (distance >= shape.radius || box.bottom() >= feet + shape.height) continue;
            const bool overhead = box.bottom() > feet + shape.height * 0.6f;
            // Bumped the head, or got it into a ceiling: down again, not out to the far edge of the deck.
            if (overhead && (distance < 1e-4f || (body.velocity.y > 0.0f && box.bottom() > feet + shape.height * 0.75f))) {
                body.velocity.y = std::min(body.velocity.y, 0.0f);
                body.position.y = box.bottom() - shape.height;
                continue;
            }
            glm::vec2 normal;
            float depth;
            if (distance > 1e-4f) {
                normal = away / distance;
                depth = shape.radius - distance;
            } else { // centre inside the box: out through the nearest side
                const glm::vec2 inside = half - glm::abs(p);
                normal = inside.x < inside.y ? glm::vec2(p.x < 0.0f ? -1.0f : 1.0f, 0.0f) : glm::vec2(0.0f, p.y < 0.0f ? -1.0f : 1.0f);
                depth = shape.radius + std::min(inside.x, inside.y);
            }
            const glm::vec2 n = box.directionToWorld(normal);
            body.position.x += n.x * depth;
            body.position.z += n.y * depth;
            const float into = body.velocity.x * n.x + body.velocity.z * n.y;
            if (into < 0.0f) {
                body.velocity.x -= n.x * into;
                body.velocity.z -= n.y * into;
            }
        }
    return ground;
}

} // namespace ocean
