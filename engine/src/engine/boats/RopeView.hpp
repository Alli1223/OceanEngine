#pragma once

#include "engine/boats/Boat.hpp"

#include <array>
#include <map>
#include <span>
#include <utility>
#include <vector>

namespace ocean {

class SeaSurface;

// Simulates how mooring lines hang, swing, are thrown and are hauled back in: a chain of
// points (Verlet integration) between cleat and bollard. Every client does this for itself.
class RopeView {
public:
    static constexpr size_t kTow = 100; // in place of the cleat: the rope from a ship to a rowing boat
    static constexpr size_t kPoints = 18;
    struct Rope {
        std::array<glm::vec3, kPoints> at{}, before{};
        glm::vec3 cleat{0.0f}, from{0.0f}, post{0.0f}; // from: where it leaves the edge of the rail; post: the bollard
        float length = 0.0f;              // of all the rope that is out
        float thrown = 0.0f;              // 0 = leaves the hand, 1 = on the bollard
        bool tied = false;
        bool seen = false;
    };
    void update(std::span<const BoatState> boats, float dt, glm::vec2 wind, const SeaSurface* sea);
    const std::map<std::pair<uint16_t, size_t>, Rope>& ropes() const { return m_ropes; }

private:
    void follow(std::pair<uint16_t, size_t> key, bool tied, glm::vec3 cleat, glm::vec3 edge, glm::vec3 post, float length, float dt, glm::vec2 wind, const SeaSurface* sea);
    std::map<std::pair<uint16_t, size_t>, Rope> m_ropes; // by boat and cleat
};

} // namespace ocean
