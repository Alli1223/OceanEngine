#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/platform/Input.hpp"

#include <vulkan/vulkan.h>

#include <string>
#include <vector>

struct GLFWwindow;

namespace ocean {

struct WindowDesc {
    std::string title = "Fairwinds";
    int width = 1600;
    int height = 900;
};

class Window : NonMovable {
public:
    explicit Window(const WindowDesc& desc);
    ~Window();

    bool shouldClose() const;
    void pollEvents();
    void waitEvents() const;

    VkExtent2D framebufferExtent() const;
    float pixelsPerPoint() const; // mouse positions are in points
    bool isMinimized() const;
    bool consumeResized();

    GLFWwindow* handle() const { return m_window; }
    Input& input() { return m_input; }

    VkSurfaceKHR createSurface(VkInstance instance) const;
    static std::vector<const char*> requiredInstanceExtensions();

private:
    GLFWwindow* m_window = nullptr;
    Input m_input;
    bool m_resized = false;
};

} // namespace ocean
