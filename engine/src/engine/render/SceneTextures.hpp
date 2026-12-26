#pragma once

#include "engine/rhi/Pipeline.hpp"

#include <initializer_list>
#include <vector>

namespace ocean {

// The textures every lit pass samples (set 0, bindings 0-3; see shaders/include/scene.glsl).
struct SceneTextures {
    VkImageView shadowMap = VK_NULL_HANDLE;
    VkImageView skyLut = VK_NULL_HANDLE;
    VkImageView regionMap = VK_NULL_HANDLE;
    VkImageView caustics = VK_NULL_HANDLE;
    VkSampler shadowSampler = VK_NULL_HANDLE;
    VkSampler linearClamp = VK_NULL_HANDLE;
    VkSampler linearRepeat = VK_NULL_HANDLE;

    rhi::PushDescriptors& bind(rhi::PushDescriptors& d) const {
        return d.sampled(0, shadowMap, shadowSampler)
            .sampled(1, skyLut, linearRepeat)
            .sampled(2, regionMap, linearClamp)
            .sampled(3, caustics, linearClamp);
    }
};

// Descriptor types of the scene bindings, followed by a pass's own bindings.
inline std::vector<VkDescriptorType> sceneBindings(std::initializer_list<VkDescriptorType> extra = {}) {
    std::vector<VkDescriptorType> b(4, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER);
    b.insert(b.end(), extra.begin(), extra.end());
    return b;
}

} // namespace ocean
