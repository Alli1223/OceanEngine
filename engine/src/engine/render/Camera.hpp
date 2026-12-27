#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace ocean {

class Input;

struct Ray {
    glm::vec3 origin;
    glm::vec3 direction;
};

// Free-flying camera: hold the right mouse button to look, WASD to move,
// Q/E (or Ctrl/Space) down/up, Shift to go faster, scroll wheel to change speed.
class FlyCamera {
public:
    void update(Input& input, float dt);
    // The same flight, for when somebody else decides whether the mouse turns the camera.
    void fly(const Input& input, float dt, bool looking);
    void lookAt(glm::vec3 position, glm::vec3 target, glm::vec3 up = {0.0f, 1.0f, 0.0f});

    glm::mat4 view() const;
    // Reverse-Z infinite perspective with Vulkan clip conventions (y down, z in [0,1]).
    glm::mat4 projection(float aspect) const;
    // Ray through a pixel (pixel coordinates, origin top-left).
    Ray screenRay(glm::vec2 pixel, glm::vec2 viewport) const;

    glm::vec3 position() const { return m_position; }
    glm::vec3 forward() const;
    float nearPlane() const { return m_near; }
    float fovY() const { return m_fovY; }
    float& fovY() { return m_fovY; }
    float speed() const { return m_speed; }
    float& speed() { return m_speed; }

private:
    glm::vec3 m_position{0.0f, 5.0f, 0.0f};
    glm::vec3 m_up{0.0f, 1.0f, 0.0f};
    float m_yaw = 0.0f;   // radians, around +Y; 0 looks down +X
    float m_pitch = 0.0f; // radians
    float m_fovY = 1.0f;  // ~57 degrees
    float m_near = 0.05f;
    float m_speed = 15.0f;
};

} // namespace ocean
