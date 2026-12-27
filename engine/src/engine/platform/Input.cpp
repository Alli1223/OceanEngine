#include "engine/platform/Input.hpp"

#include <GLFW/glfw3.h>

#include <utility>

namespace ocean {

void Input::attach(GLFWwindow* window) {
    m_window = window;
    glfwSetScrollCallback(window, &Input::scrollCallback);
    glfwSetKeyCallback(window, &Input::keyCallback);
    glfwSetCharCallback(window, &Input::charCallback);
}

void Input::keyCallback(GLFWwindow* window, int key, int /*scancode*/, int action, int mods) {
    auto* self = static_cast<Input*>(glfwGetWindowUserPointer(window));
    if (self && action != GLFW_RELEASE) self->m_pendingKeys.push_back({key, mods, action == GLFW_REPEAT});
}

void Input::charCallback(GLFWwindow* window, unsigned int codepoint) {
    auto* self = static_cast<Input*>(glfwGetWindowUserPointer(window));
    if (self) self->m_pendingTyped.push_back(static_cast<char32_t>(codepoint));
}

void Input::scrollCallback(GLFWwindow* window, double /*x*/, double y) {
    // The window user pointer is the owning Window; Input is reached through it.
    auto* self = static_cast<Input*>(glfwGetWindowUserPointer(window));
    if (self) self->m_pendingScroll += static_cast<float>(y);
}

void Input::update() {
    m_prevKeys = m_keys;
    m_prevButtons = m_buttons;
    for (int key = GLFW_KEY_SPACE; key < kMaxKeys; ++key)
        m_keys[static_cast<std::size_t>(key)] = glfwGetKey(m_window, key) == GLFW_PRESS;
    for (int b = 0; b < kMaxButtons; ++b)
        m_buttons[static_cast<std::size_t>(b)] = glfwGetMouseButton(m_window, b) == GLFW_PRESS;

    double x = 0.0, y = 0.0;
    glfwGetCursorPos(m_window, &x, &y);
    const glm::vec2 pos{static_cast<float>(x), static_cast<float>(y)};
    m_mouseDelta = m_firstSample ? glm::vec2(0.0f) : pos - m_mousePos;
    m_mousePos = pos;
    m_firstSample = false;

    m_scroll = m_pendingScroll;
    m_pendingScroll = 0.0f;
    m_keyEvents = std::exchange(m_pendingKeys, {});
    m_typed = std::exchange(m_pendingTyped, {});
}

bool Input::keyDown(int key) const {
    return !m_keyboardBlocked && key >= 0 && key < kMaxKeys && m_keys[static_cast<std::size_t>(key)];
}

bool Input::keyPressed(int key) const {
    if (m_keyboardBlocked || key < 0 || key >= kMaxKeys) return false;
    const auto k = static_cast<std::size_t>(key);
    return m_keys[k] && !m_prevKeys[k];
}

bool Input::mouseDown(int button) const {
    if (button < 0 || button >= kMaxButtons) return false;
    // A captured cursor means gameplay owns the mouse, even if the UI is hovered.
    return (m_cursorCaptured || !m_mouseBlocked) && m_buttons[static_cast<std::size_t>(button)];
}

bool Input::mousePressed(int button) const {
    if (m_mouseBlocked || button < 0 || button >= kMaxButtons) return false;
    const auto b = static_cast<std::size_t>(button);
    return m_buttons[b] && !m_prevButtons[b];
}

void Input::setCursorCaptured(bool captured) {
    if (captured == m_cursorCaptured) return;
    m_cursorCaptured = captured;
    glfwSetInputMode(m_window, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    if (glfwRawMouseMotionSupported())
        glfwSetInputMode(m_window, GLFW_RAW_MOUSE_MOTION, captured ? GLFW_TRUE : GLFW_FALSE);
}

} // namespace ocean
