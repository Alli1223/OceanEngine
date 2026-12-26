#pragma once

#include <glm/vec2.hpp>

#include <array>

struct GLFWwindow;

namespace ocean {

// Keys and mouse buttons use GLFW codes (GLFW_KEY_*, GLFW_MOUSE_BUTTON_*).
// State is sampled once per frame by Input::update(), so "pressed this frame"
// queries are stable for the whole frame regardless of when they are made.
class Input {
public:
    void attach(GLFWwindow* window);
    void update();

    bool keyDown(int key) const;
    bool keyPressed(int key) const;
    bool mouseDown(int button) const;
    bool mousePressed(int button) const;

    glm::vec2 mousePosition() const { return m_mousePos; }
    glm::vec2 mouseDelta() const { return m_mouseDelta; }
    float scrollDelta() const { return m_scroll; }

    // Set by the UI layer when it owns the keyboard/mouse (e.g. hovering a window),
    // so gameplay input is suppressed.
    void setBlocked(bool keyboard, bool mouse) {
        m_keyboardBlocked = keyboard;
        m_mouseBlocked = mouse;
    }

    void setCursorCaptured(bool captured);

private:
    static void scrollCallback(GLFWwindow* window, double x, double y);

    static constexpr int kMaxKeys = 349; // GLFW_KEY_LAST + 1
    static constexpr int kMaxButtons = 8;

    GLFWwindow* m_window = nullptr;
    std::array<bool, kMaxKeys> m_keys{}, m_prevKeys{};
    std::array<bool, kMaxButtons> m_buttons{}, m_prevButtons{};
    glm::vec2 m_mousePos{0.0f}, m_mouseDelta{0.0f};
    float m_scroll = 0.0f, m_pendingScroll = 0.0f;
    bool m_firstSample = true;
    bool m_keyboardBlocked = false, m_mouseBlocked = false;
    bool m_cursorCaptured = false;
};

} // namespace ocean
