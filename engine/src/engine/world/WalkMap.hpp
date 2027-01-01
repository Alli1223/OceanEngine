#pragma once

#include "engine/physics/Solids.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace ocean {

// Where somebody can walk in a small part of the world, made from the ground and the collision
// boxes: over the terrain, up steps and stairs, along piers, through doors and on upper floors.
// Every cell of a grid has a node for each level one can stand on.
class WalkMap {
public:
    static constexpr float kStride = 0.3f, kRadius = 0.24f, kClimb = 0.36f;
    struct Site {
        glm::vec2 min{0.0f}, max{0.0f};
        std::function<float(glm::vec2)> ground;
        std::span<const Solid> solids;
        std::span<const glm::vec3> paths; // xz and radius: people like to walk here
        std::span<const glm::vec3> avoid; // fires and flower beds
        glm::vec3 centre{0.0f};           // only what can be reached from here counts
        float radius = kRadius;           // of whoever walks there
        float climb = kClimb;             // the highest step they take; in the narrow stairs of ships a cell may skip one
        float knee = 0.0f;                // things no higher than this may be brushed against: without it nobody gets up the stairs of houses
        float step = 0.0f;                // the highest single step they can really take, if that is less than `climb`: then there has to be a tread in between
        float toes = 0.0f;                // ...and so far over the edge of something they can stand: the last step up is a gap
    };
    explicit WalkMap(const Site& site);

    // The nearest place to stand within `reach`, on about the same level.
    std::optional<glm::vec3> nearest(glm::vec3 p, float reach) const;
    // From one place to another, a point every kStride metres; empty if there is no way.
    std::vector<glm::vec3> route(glm::vec3 from, glm::vec3 to) const;
    size_t size() const { return m_nodes.size(); }


private:
    static constexpr float kCell = 0.25f;
    static constexpr uint32_t kNone = ~uint32_t{0};
    struct Node {
        float height;
        float cost;
        int32_t cell;
        bool reached;
        uint8_t shut = 0; // bit per direction, as in kAround: too high a step
    };
    int cellAt(glm::vec2 p) const; // -1 = outside
    glm::vec3 position(const Node& n) const;
    uint32_t nodeAt(glm::vec2 p, float height, float tolerance) const;
    uint32_t nodeNear(glm::vec3 p, float reach) const;
    uint32_t beside(uint32_t node, int direction) const; // the level of the next cell that is nearest in height
    template <class F> void neighbours(uint32_t node, F&& visit) const;
    bool straight(glm::vec3 a, glm::vec3 b, float cost) const;

    glm::vec2 m_min;
    float m_climb;
    bool m_strict; // Site::step matters
    int m_nx = 0, m_nz = 0;
    std::vector<uint32_t> m_first; // of each cell, and one more
    std::vector<Node> m_nodes;
};

} // namespace ocean
