#pragma once

#include "engine/characters/Motions.hpp"

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>

// Plays the part of one person: takes what they are doing, frame by frame, and works out the
// pose. Motions run into each other without a jump, the body leans into its movements, the feet
// find the ground and the eyes find whoever is talking.
namespace ocean {

enum class Stance : uint8_t { Foot, Air, Swim, Climb, Sit, Dangle, Lie, Soak };

struct Act {
    // Where they are. The frame is what they stand on: a ship's deck moves under them.
    glm::vec3 position{0.0f};
    glm::quat frame{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 velocity{0.0f}; // in the frame, m/s
    float heading = 0.0f, pitch = 0.0f; // where they look, in the frame; pitch > 0 = up
    float scale = 1.0f;
    Stance stance = Stance::Foot;
    // What they do
    Motion hands = Motion::None;
    std::optional<float> handsTime; // seconds into it; otherwise it just runs
    bool rooted = false;            // the body faces the heading at once: at work on something
    bool talking = false;
    bool idles = true;              // may fidget when there is nothing to do
    float tired = 0.0f, swagger = 1.0f;
    uint32_t seed = 0;
    // The world around them, all optional
    std::array<std::optional<glm::vec3>, 2> hold{}; // something a hand is on, in the world
    std::optional<glm::vec3> lookAt;                // in the world
    std::function<float(glm::vec3)> ground;         // height of the ground in the world at a point near a foot
};

class Actor {
public:
    void update(const Act& act, float dt, const Build& build = {});

    void place(glm::vec3 position, glm::quat rotation, float scale) { m_position = position, m_rotation = rotation, m_scale = scale; } // as they are, somewhere else

    glm::vec3 position() const { return m_position; }
    glm::quat rotation() const { return m_rotation; }
    float scale() const { return m_scale; }
    const Skeletal& bones() const { return m_bones; }
    const Controls& controls() const { return m_shown; }
    const std::array<SkinMatrix, kJointCount>& skin() const { return m_skin; }
    float phase() const { return m_phase; }
    // In the world: the middle of a fist, y along a stick held in it.
    Bone grip(BodySide side) const;
    glm::vec3 world(glm::vec3 p) const { return m_position + m_rotation * (p * m_scale); }

private:
    struct Spring {
        float at = 0.0f, speed = 0.0f;
        void step(float target, float stiffness, float damping, float dt);
    };
    Controls base(const Act& act, float dt, uint32_t& which);
    void inertia(const Controls& wanted, uint32_t which, float fade, float dt);

    bool m_fresh = true;
    glm::vec3 m_position{0.0f};
    glm::quat m_rotation{1.0f, 0.0f, 0.0f, 0.0f};
    float m_scale = 1.0f;

    float m_heading = 0.0f;                    // of the feet
    float m_turning = 0.0f, m_turnedFor = 0.0f; // stepping round on the spot
    float m_phase = 0.0f, m_moving = 0.0f, m_speed = 0.0f;
    glm::vec2 m_way{0.0f, 1.0f};
    float m_time = 0.0f, m_handsTime = 0.0f, m_airborne = 0.0f, m_falling = 0.0f, m_idle = 0.0f, m_fidgetTime = 0.0f, m_climb = 0.0f;
    Motion m_hands = Motion::None, m_fidget = Motion::None;
    Stance m_stance = Stance::Foot;
    uint32_t m_fidgets = 0;

    // The difference between what was shown and what is wanted, dying away
    uint32_t m_which = 0;
    float m_rate = 20.0f;
    Controls m_shown, m_offset, m_offsetSpeed, m_last;

    glm::vec3 m_velocity{0.0f};
    Spring m_leanX, m_leanZ, m_drop, m_hairX, m_hairZ, m_skirtX, m_skirtZ, m_lookX, m_lookY;
    std::array<float, 2> m_ground{}, m_hold{};
    std::array<glm::vec3, 2> m_held{};
    float m_effort = 0.0f, m_breath = 0.0f, m_blink = 2.0f, m_glance = 0.0f;
    glm::vec2 m_gaze{0.0f};

    Skeletal m_bones;
    std::array<SkinMatrix, kJointCount> m_skin{};
};

} // namespace ocean
