#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/rhi/Vk.hpp"

#include <vector>

namespace ocean::rhi {

class Device;

enum class PresentMode { Fifo, Mailbox, Immediate };

class Swapchain : NonMovable {
public:
    Swapchain(Device& device, VkExtent2D extent, PresentMode mode);
    ~Swapchain();

    void recreate(VkExtent2D extent, PresentMode mode);

    // Returns false if the swapchain is out of date and must be recreated.
    bool acquire(VkSemaphore imageAvailable, uint32_t& imageIndex);
    // Waits on renderFinished(imageIndex). Returns false if out of date/suboptimal.
    bool present(uint32_t imageIndex);

    VkFormat format() const { return m_format; }
    VkExtent2D extent() const { return m_extent; }
    uint32_t imageCount() const { return static_cast<uint32_t>(m_images.size()); }
    uint32_t minImageCount() const { return m_minImageCount; }
    VkImage image(uint32_t i) const { return m_images[i]; }
    VkImageView view(uint32_t i) const { return m_views[i]; }
    // One semaphore per swapchain image: the presentation engine may still hold it
    // after the frame's fence signals, so it cannot be owned by the frame.
    VkSemaphore renderFinished(uint32_t i) const { return m_renderFinished[i]; }
    PresentMode presentMode() const { return m_mode; }

private:
    void create(VkExtent2D extent, PresentMode mode, VkSwapchainKHR old);
    void destroyViews();

    Device& m_device;
    VkSwapchainKHR m_swapchain = VK_NULL_HANDLE;
    VkFormat m_format = VK_FORMAT_UNDEFINED;
    VkExtent2D m_extent{};
    PresentMode m_mode = PresentMode::Fifo;
    uint32_t m_minImageCount = 2;
    std::vector<VkImage> m_images;
    std::vector<VkImageView> m_views;
    std::vector<VkSemaphore> m_renderFinished;
};

} // namespace ocean::rhi
