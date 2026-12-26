#include "engine/render/Camera.hpp"

#include "engine/platform/Input.hpp"

#include <GLFW/glfw3.h>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

glm::vec3 FlyCamera::forward() const {
    return {std::cos(m_pitch) * std::cos(m_yaw), std::sin(m_pitch), std::cos(m_pitch) * std::sin(m_yaw)};
}

void FlyCamera::lookAt(glm::vec3 position, glm::vec3 target, glm::vec3 up) {
    m_up = up;
    m_position = position;
    const glm::vec3 d = glm::normalize(target - position);
    m_yaw = std::atan2(d.z, d.x);
    m_pitch = std::asin(std::clamp(d.y, -1.0f, 1.0f));
}

void FlyCamera::update(Input& input, float dt) {
    const bool looking = input.mouseDown(GLFW_MOUSE_BUTTON_RIGHT);
    input.setCursorCaptured(looking);
    fly(input, dt, looking);
}

void FlyCamera::fly(const Input& input, float dt, bool looking) {
    m_up = {0.0f, 1.0f, 0.0f};
    if (looking) {
        const glm::vec2 delta = input.mouseDelta();
        constexpr float kSensitivity = 0.0025f;
        m_yaw += delta.x * kSensitivity;
        m_pitch = std::clamp(m_pitch - delta.y * kSensitivity, -1.55f, 1.55f);
    }
    if (input.scrollDelta() != 0.0f) m_speed = std::clamp(m_speed * std::pow(1.15f, input.scrollDelta()), 0.5f, 200.0f);

    const glm::vec3 fwd = forward();
    const glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0, 1, 0)));
    glm::vec3 move{0.0f};
    if (input.keyDown(GLFW_KEY_W)) move += fwd;
    if (input.keyDown(GLFW_KEY_S)) move -= fwd;
    if (input.keyDown(GLFW_KEY_D)) move += right;
    if (input.keyDown(GLFW_KEY_A)) move -= right;
    if (input.keyDown(GLFW_KEY_E) || input.keyDown(GLFW_KEY_SPACE)) move.y += 1.0f;
    if (input.keyDown(GLFW_KEY_Q) || input.keyDown(GLFW_KEY_LEFT_CONTROL)) move.y -= 1.0f;
    if (glm::dot(move, move) > 0.0f) {
        const float boost = input.keyDown(GLFW_KEY_LEFT_SHIFT) ? 4.0f : 1.0f;
        m_position += glm::normalize(move) * m_speed * boost * dt;
    }
}

glm::mat4 FlyCamera::view() const { return glm::lookAt(m_position, m_position + forward(), m_up); }

glm::mat4 FlyCamera::projection(float aspect) const {
    const float f = 1.0f / std::tan(m_fovY * 0.5f);
    glm::mat4 p(0.0f);
    p[0][0] = f / aspect;
    p[1][1] = -f;     // Vulkan: +Y is down in clip space
    p[2][3] = -1.0f;  // w = -z_view
    p[3][2] = m_near; // z = near  ->  depth = near / distance (1 at near plane, 0 at infinity)
    return p;
}

Ray FlyCamera::screenRay(glm::vec2 pixel, glm::vec2 viewport) const {
    const glm::vec2 ndc = pixel / viewport * 2.0f - 1.0f;
    const glm::mat4 invViewProj = glm::inverse(projection(viewport.x / viewport.y) * view());
    const glm::vec4 nearPoint = invViewProj * glm::vec4(ndc, 1.0f, 1.0f);
    return {m_position, glm::normalize(glm::vec3(nearPoint) / nearPoint.w - m_position)};
}

} // namespace ocean
