#include "engine/rhi/Swapchain.hpp"

#include "engine/core/Assert.hpp"
#include "engine/core/Log.hpp"
#include "engine/rhi/Device.hpp"

#include <algorithm>

namespace ocean::rhi {

namespace {
VkPresentModeKHR toVk(PresentMode m) {
    switch (m) {
    case PresentMode::Mailbox: return VK_PRESENT_MODE_MAILBOX_KHR;
    case PresentMode::Immediate: return VK_PRESENT_MODE_IMMEDIATE_KHR;
    case PresentMode::Fifo: break;
    }
    return VK_PRESENT_MODE_FIFO_KHR;
}
} // namespace

Swapchain::Swapchain(Device& device, VkExtent2D extent, PresentMode mode) : m_device(device) {
    create(extent, mode, VK_NULL_HANDLE);
}

Swapchain::~Swapchain() {
    destroyViews();
    if (m_swapchain) vkDestroySwapchainKHR(m_device.handle(), m_swapchain, nullptr);
}

void Swapchain::recreate(VkExtent2D extent, PresentMode mode) {
    m_device.waitIdle();
    destroyViews();
    VkSwapchainKHR old = m_swapchain;
    create(extent, mode, old);
    vkDestroySwapchainKHR(m_device.handle(), old, nullptr);
}

void Swapchain::destroyViews() {
    for (VkImageView v : m_views) vkDestroyImageView(m_device.handle(), v, nullptr);
    for (VkSemaphore s : m_renderFinished) vkDestroySemaphore(m_device.handle(), s, nullptr);
    m_views.clear();
    m_renderFinished.clear();
}

void Swapchain::create(VkExtent2D extent, PresentMode mode, VkSwapchainKHR old) {
    VkPhysicalDevice gpu = m_device.physicalDevice();
    VkSurfaceKHR surface = m_device.surface();

    VkSurfaceCapabilitiesKHR caps;
    VK_CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surface, &caps));

    uint32_t formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &formatCount, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &formatCount, formats.data());

    // sRGB swapchain: shaders write linear colour and the hardware encodes it.
    VkSurfaceFormatKHR chosen = formats.front();
    for (const auto& f : formats) {
        if ((f.format == VK_FORMAT_B8G8R8A8_SRGB || f.format == VK_FORMAT_R8G8B8A8_SRGB) &&
            f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            chosen = f;
            break;
        }
    }
    if (m_format != VK_FORMAT_UNDEFINED && chosen.format != m_format)
        log::warn("Swapchain format changed on recreate; pipelines may need rebuilding");
    m_format = chosen.format;

    uint32_t modeCount = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, &modeCount, nullptr);
    std::vector<VkPresentModeKHR> modes(modeCount);
    vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, &modeCount, modes.data());
    VkPresentModeKHR presentMode = toVk(mode);
    const auto supported = [&](VkPresentModeKHR m) { return std::ranges::find(modes, m) != modes.end(); };
    if (!supported(presentMode) && mode == PresentMode::Mailbox && supported(VK_PRESENT_MODE_IMMEDIATE_KHR)) {
        presentMode = VK_PRESENT_MODE_IMMEDIATE_KHR; // not waiting for the screen matters more than tearing
        mode = PresentMode::Immediate;
    }
    if (!supported(presentMode)) {
        presentMode = VK_PRESENT_MODE_FIFO_KHR; // always supported
        mode = PresentMode::Fifo;
    }
    m_mode = mode;

    if (caps.currentExtent.width != UINT32_MAX) {
        m_extent = caps.currentExtent;
    } else {
        m_extent.width = std::clamp(extent.width, caps.minImageExtent.width, caps.maxImageExtent.width);
        m_extent.height = std::clamp(extent.height, caps.minImageExtent.height, caps.maxImageExtent.height);
    }

    uint32_t imageCount = std::max(caps.minImageCount + 1, 3u);
    if (caps.maxImageCount > 0) imageCount = std::min(imageCount, caps.maxImageCount);
    m_minImageCount = caps.minImageCount;

    VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    info.surface = surface;
    info.minImageCount = imageCount;
    info.imageFormat = chosen.format;
    info.imageColorSpace = chosen.colorSpace;
    info.imageExtent = m_extent;
    info.imageArrayLayers = 1;
    info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                      (caps.supportedUsageFlags & (VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT));
    info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.preTransform = caps.currentTransform;
    info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    info.presentMode = presentMode;
    info.clipped = VK_TRUE;
    info.oldSwapchain = old;
    VK_CHECK(vkCreateSwapchainKHR(m_device.handle(), &info, nullptr, &m_swapchain));

    uint32_t count = 0;
    vkGetSwapchainImagesKHR(m_device.handle(), m_swapchain, &count, nullptr);
    m_images.resize(count);
    vkGetSwapchainImagesKHR(m_device.handle(), m_swapchain, &count, m_images.data());

    m_views.resize(count);
    m_renderFinished.resize(count);
    for (uint32_t i = 0; i < count; ++i) {
        VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        viewInfo.image = m_images[i];
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = m_format;
        viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VK_CHECK(vkCreateImageView(m_device.handle(), &viewInfo, nullptr, &m_views[i]));

        VkSemaphoreCreateInfo semInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VK_CHECK(vkCreateSemaphore(m_device.handle(), &semInfo, nullptr, &m_renderFinished[i]));
    }
    log::info("Swapchain {}x{}, {} images, {}", m_extent.width, m_extent.height, count,
              m_mode == PresentMode::Fifo ? "waiting for the screen" : m_mode == PresentMode::Mailbox ? "mailbox" : "immediate");
}

bool Swapchain::acquire(VkSemaphore imageAvailable, uint32_t& imageIndex) {
    const VkResult r = vkAcquireNextImageKHR(m_device.handle(), m_swapchain, UINT64_MAX, imageAvailable,
                                             VK_NULL_HANDLE, &imageIndex);
    if (r == VK_ERROR_OUT_OF_DATE_KHR) return false;
    if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) throwVkError(r, "vkAcquireNextImageKHR");
    return true;
}

bool Swapchain::present(uint32_t imageIndex) {
    VkPresentInfoKHR info{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    info.waitSemaphoreCount = 1;
    info.pWaitSemaphores = &m_renderFinished[imageIndex];
    info.swapchainCount = 1;
    info.pSwapchains = &m_swapchain;
    info.pImageIndices = &imageIndex;
    const VkResult r = vkQueuePresentKHR(m_device.queue(), &info);
    if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_SUBOPTIMAL_KHR) return false;
    if (r != VK_SUCCESS) throwVkError(r, "vkQueuePresentKHR");
    return true;
}

} // namespace ocean::rhi
