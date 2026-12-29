#pragma once

#include "engine/characters/Rig.hpp"

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <optional>

// One's own arms as seen from one's own eyes. The body is only a shadow in that view, and its
// hands are not where the thing in them is drawn, so this is a second pair: the same rig, brought
// to wherever the thing is held, with everything but the arms left out.
namespace ocean {

class OwnArms {
public:
    // In the view: x to the left, y up, z ahead, metres from the eye.
    struct Hand {
        glm::vec3 at{0.0f};               // the middle of the fist
        glm::vec3 thumb{0.0f, 1.0f, 0.0f}; // along what is held, out past the thumb
        glm::vec3 knuckles{0.0f, 0.0f, 1.0f}; // the way they point, as far as the thumb lets them
        float natural = 1.0f;             // how much rather the knuckles go on where the forearm points
        float grip = 0.92f;               // 0 = flat hand, 1 = fist
        float elbow = 0.0f;               // degrees outwards, < 0: tucked in below
    };

    void rest() { m_seen = false; } // until the next pose(): not there
    void pose(glm::vec3 eye, const glm::quat& view, const Build& build, const Hand& left, const Hand& right);

    bool seen() const { return m_seen; }
    glm::vec3 position() const { return m_position; }
    const glm::quat& rotation() const { return m_rotation; }
    const std::array<SkinMatrix, kJointCount>& skin() const { return m_skin; }
    const Skeletal& bones() const { return m_bones; }

private:
    bool m_seen = false;
    glm::vec3 m_position{0.0f};
    glm::quat m_rotation{1.0f, 0.0f, 0.0f, 0.0f};
    Skeletal m_bones;
    std::array<SkinMatrix, kJointCount> m_skin{};
};

} // namespace ocean
