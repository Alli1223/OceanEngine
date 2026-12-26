#pragma once

#include "engine/rhi/Barriers.hpp"
#include "engine/rhi/Vk.hpp"

#include <algorithm>
#include <vector>

namespace ocean::rhi {

class Device;

struct ImageDesc {
    VkExtent2D extent{};
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkImageUsageFlags usage = 0;
    const char* debugName = nullptr;
    uint32_t layers = 1;    // >1 creates a 2D array (e.g. shadow cascades)
    uint32_t mipLevels = 1; // >1 for mip chains (e.g. bloom)
};

// RAII 2D image + default view. Tracks its last known state so passes can
// request a transition with only the destination usage.
class Image {
public:
    Image() = default;
    Image(const Device& device, const ImageDesc& desc);
    ~Image();

    Image(Image&& other) noexcept;
    Image& operator=(Image&& other) noexcept;
    Image(const Image&) = delete;
    Image& operator=(const Image&) = delete;

    void transition(VkCommandBuffer cmd, const ImageState& to);
    // Forget the contents (next transition uses UNDEFINED as the old layout).
    void discard() { m_state = states::Undefined; }

    VkImage handle() const { return m_image; }
    VkImageView view() const { return m_view; } // all layers/mips
    VkImageView layerView(uint32_t layer) const { return m_layerViews.empty() ? m_view : m_layerViews[layer]; }
    VkImageView mipView(uint32_t mip) const { return m_mipViews.empty() ? m_view : m_mipViews[mip]; }
    uint32_t layers() const { return m_layers; }
    uint32_t mipLevels() const { return m_mips; }
    VkExtent2D mipExtent(uint32_t mip) const {
        return {std::max(1u, m_extent.width >> mip), std::max(1u, m_extent.height >> mip)};
    }
    VkFormat format() const { return m_format; }
    VkExtent2D extent() const { return m_extent; }
    VkImageAspectFlags aspect() const { return m_aspect; }
    explicit operator bool() const { return m_image != VK_NULL_HANDLE; }

private:
    void release();

    VkDevice m_device = VK_NULL_HANDLE;
    VmaAllocator m_allocator = VK_NULL_HANDLE;
    VkImage m_image = VK_NULL_HANDLE;
    VmaAllocation m_allocation = VK_NULL_HANDLE;
    VkImageView m_view = VK_NULL_HANDLE;
    std::vector<VkImageView> m_layerViews, m_mipViews;
    VkFormat m_format = VK_FORMAT_UNDEFINED;
    VkExtent2D m_extent{};
    uint32_t m_layers = 1, m_mips = 1;
    VkImageAspectFlags m_aspect = VK_IMAGE_ASPECT_COLOR_BIT;
    ImageState m_state{};
};

bool isDepthFormat(VkFormat format);

} // namespace ocean::rhi
