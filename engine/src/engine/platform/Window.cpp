#include "engine/platform/Window.hpp"

#include "engine/core/Assert.hpp"
#include "engine/core/Log.hpp"

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

namespace ocean {

namespace {
void glfwErrorCallback(int code, const char* description) {
    log::error("GLFW error {}: {}", code, description);
}
} // namespace

Window::Window(const WindowDesc& desc) {
    glfwSetErrorCallback(glfwErrorCallback);
    if (!glfwInit()) fatal("Failed to initialise GLFW");
    if (!glfwVulkanSupported()) fatal("GLFW reports that Vulkan is not supported on this system");

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
    m_window = glfwCreateWindow(desc.width, desc.height, desc.title.c_str(), nullptr, nullptr);
    if (!m_window) fatal("Failed to create window");

    // Input's scroll callback finds its state through the user pointer.
    glfwSetWindowUserPointer(m_window, &m_input);
    m_input.attach(m_window);
    // Resizes are detected in pollEvents() by comparing framebuffer sizes, which
    // avoids needing a second user pointer for a framebuffer-size callback.
}

Window::~Window() {
    if (m_window) glfwDestroyWindow(m_window);
    glfwTerminate();
}

bool Window::shouldClose() const { return glfwWindowShouldClose(m_window) != 0; }

void Window::pollEvents() {
    const VkExtent2D before = framebufferExtent();
    glfwPollEvents();
    const VkExtent2D after = framebufferExtent();
    if (before.width != after.width || before.height != after.height) m_resized = true;
    m_input.update();
}

void Window::waitEvents() const { glfwWaitEvents(); }

VkExtent2D Window::framebufferExtent() const {
    int w = 0, h = 0;
    glfwGetFramebufferSize(m_window, &w, &h);
    return {static_cast<uint32_t>(w), static_cast<uint32_t>(h)};
}

float Window::pixelsPerPoint() const {
    int w = 0, h = 0;
    glfwGetWindowSize(m_window, &w, &h);
    return w > 0 ? static_cast<float>(framebufferExtent().width) / static_cast<float>(w) : 1.0f;
}

bool Window::isMinimized() const {
    const VkExtent2D e = framebufferExtent();
    return e.width == 0 || e.height == 0;
}

bool Window::consumeResized() {
    const bool r = m_resized;
    m_resized = false;
    return r;
}

VkSurfaceKHR Window::createSurface(VkInstance instance) const {
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    if (glfwCreateWindowSurface(instance, m_window, nullptr, &surface) != VK_SUCCESS)
        fatal("Failed to create Vulkan window surface");
    return surface;
}

std::vector<const char*> Window::requiredInstanceExtensions() {
    uint32_t count = 0;
    const char** names = glfwGetRequiredInstanceExtensions(&count);
    return {names, names + count};
}

} // namespace ocean
