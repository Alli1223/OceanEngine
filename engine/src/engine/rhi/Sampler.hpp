#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/rhi/Vk.hpp"

namespace ocean::rhi {

class Device;

// The few samplers the renderer needs, created once.
class Samplers : NonMovable {
public:
    explicit Samplers(const Device& device);
    ~Samplers();

    VkSampler linearClamp() const { return m_linearClamp; }
    VkSampler nearestClamp() const { return m_nearestClamp; }
    VkSampler shadowCompare() const { return m_shadow; } // hardware PCF, depth <= stored passes
    VkSampler linearRepeat() const { return m_linearRepeat; }

private:
    VkDevice m_device;
    VkSampler m_linearClamp = VK_NULL_HANDLE;
    VkSampler m_nearestClamp = VK_NULL_HANDLE;
    VkSampler m_shadow = VK_NULL_HANDLE;
    VkSampler m_linearRepeat = VK_NULL_HANDLE;
};

} // namespace ocean::rhi
