#include "engine/rhi/Image.hpp"

#include "engine/rhi/Device.hpp"

#include <utility>

namespace ocean::rhi {

bool isDepthFormat(VkFormat format) {
    switch (format) {
    case VK_FORMAT_D16_UNORM:
    case VK_FORMAT_D32_SFLOAT:
    case VK_FORMAT_D24_UNORM_S8_UINT:
    case VK_FORMAT_D32_SFLOAT_S8_UINT: return true;
    default: return false;
    }
}

Image::Image(const Device& device, const ImageDesc& desc)
    : m_device(device.handle()), m_allocator(device.allocator()), m_format(desc.format), m_extent(desc.extent),
      m_layers(desc.layers), m_mips(desc.mipLevels) {
    m_aspect = isDepthFormat(desc.format) ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;

    VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = desc.format;
    info.extent = {desc.extent.width, desc.extent.height, 1};
    info.mipLevels = desc.mipLevels;
    info.arrayLayers = desc.layers;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = desc.usage;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VmaAllocationCreateInfo alloc{};
    alloc.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    // Render targets get their own allocation: they are large and recreated on resize.
    alloc.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;
    VK_CHECK(vmaCreateImage(m_allocator, &info, &alloc, &m_image, &m_allocation, nullptr));

    auto makeView = [&](VkImageViewType type, uint32_t baseMip, uint32_t mipCount, uint32_t baseLayer,
                        uint32_t layerCount) {
        VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        viewInfo.image = m_image;
        viewInfo.viewType = type;
        viewInfo.format = desc.format;
        viewInfo.subresourceRange = {m_aspect, baseMip, mipCount, baseLayer, layerCount};
        VkImageView view = VK_NULL_HANDLE;
        VK_CHECK(vkCreateImageView(m_device, &viewInfo, nullptr, &view));
        return view;
    };
    m_view = makeView(desc.layers > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D, 0, desc.mipLevels, 0,
                      desc.layers);
    if (desc.layers > 1)
        for (uint32_t l = 0; l < desc.layers; ++l) m_layerViews.push_back(makeView(VK_IMAGE_VIEW_TYPE_2D, 0, 1, l, 1));
    if (desc.mipLevels > 1)
        for (uint32_t m = 0; m < desc.mipLevels; ++m) m_mipViews.push_back(makeView(VK_IMAGE_VIEW_TYPE_2D, m, 1, 0, 1));

    device.setDebugName(m_image, VK_OBJECT_TYPE_IMAGE, desc.debugName);
}

Image::~Image() { release(); }

Image::Image(Image&& other) noexcept { *this = std::move(other); }

Image& Image::operator=(Image&& other) noexcept {
    if (this != &other) {
        release();
        m_device = std::exchange(other.m_device, VK_NULL_HANDLE);
        m_allocator = std::exchange(other.m_allocator, VK_NULL_HANDLE);
        m_image = std::exchange(other.m_image, VK_NULL_HANDLE);
        m_allocation = std::exchange(other.m_allocation, VK_NULL_HANDLE);
        m_view = std::exchange(other.m_view, VK_NULL_HANDLE);
        m_layerViews = std::exchange(other.m_layerViews, {});
        m_mipViews = std::exchange(other.m_mipViews, {});
        m_layers = other.m_layers;
        m_mips = other.m_mips;
        m_format = other.m_format;
        m_extent = other.m_extent;
        m_aspect = other.m_aspect;
        m_state = other.m_state;
    }
    return *this;
}

void Image::release() {
    for (VkImageView v : m_layerViews) vkDestroyImageView(m_device, v, nullptr);
    for (VkImageView v : m_mipViews) vkDestroyImageView(m_device, v, nullptr);
    m_layerViews.clear();
    m_mipViews.clear();
    if (m_view) vkDestroyImageView(m_device, m_view, nullptr);
    if (m_image) vmaDestroyImage(m_allocator, m_image, m_allocation);
    m_view = VK_NULL_HANDLE;
    m_image = VK_NULL_HANDLE;
}

void Image::transition(VkCommandBuffer cmd, const ImageState& to) {
    imageBarrier(cmd, m_image, m_aspect, m_state, to);
    m_state = to;
}

} // namespace ocean::rhi
