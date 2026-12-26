#include "engine/rhi/Sampler.hpp"

#include "engine/rhi/Device.hpp"

namespace ocean::rhi {

namespace {
VkSampler makeSampler(VkDevice device, VkFilter filter, bool compare = false,
                      VkSamplerAddressMode address = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE) {
    VkSamplerCreateInfo info{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    info.magFilter = info.minFilter = filter;
    info.mipmapMode = filter == VK_FILTER_LINEAR ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    info.addressModeU = info.addressModeV = info.addressModeW = address;
    info.compareEnable = compare;
    info.compareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    info.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    info.maxLod = VK_LOD_CLAMP_NONE;
    VkSampler sampler = VK_NULL_HANDLE;
    VK_CHECK(vkCreateSampler(device, &info, nullptr, &sampler));
    return sampler;
}
} // namespace

Samplers::Samplers(const Device& device) : m_device(device.handle()) {
    m_linearClamp = makeSampler(m_device, VK_FILTER_LINEAR);
    m_nearestClamp = makeSampler(m_device, VK_FILTER_NEAREST);
    m_shadow = makeSampler(m_device, VK_FILTER_LINEAR, true);
    m_linearRepeat = makeSampler(m_device, VK_FILTER_LINEAR, false, VK_SAMPLER_ADDRESS_MODE_REPEAT);
}

Samplers::~Samplers() {
    vkDestroySampler(m_device, m_linearClamp, nullptr);
    vkDestroySampler(m_device, m_nearestClamp, nullptr);
    vkDestroySampler(m_device, m_shadow, nullptr);
    vkDestroySampler(m_device, m_linearRepeat, nullptr);
}

} // namespace ocean::rhi
