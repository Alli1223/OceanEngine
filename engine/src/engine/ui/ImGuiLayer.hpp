#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/rhi/Vk.hpp"

namespace ocean {
class Window;
namespace rhi {
class Device;
class Swapchain;
} // namespace rhi

// Dear ImGui integration (GLFW + Vulkan dynamic rendering backends), for debugging
// windows only: what players see is drawn with ui::Ui.
class ImGuiLayer : NonMovable {
public:
    ImGuiLayer(const rhi::Device& device, const Window& window, const rhi::Swapchain& swapchain);
    ~ImGuiLayer();

    void beginFrame();
    void endFrameWithoutRendering();
    void render(VkCommandBuffer cmd, VkImageView target, VkExtent2D extent);

    bool wantsMouse() const;
    bool wantsKeyboard() const;
    void onSwapchainRecreated(const rhi::Swapchain& swapchain);
};

} // namespace ocean
