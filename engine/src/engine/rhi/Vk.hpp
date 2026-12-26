#pragma once

// Single include point for Vulkan + VMA so configuration macros stay consistent.
#include <vulkan/vulkan.h>

#include <vk_mem_alloc.h>

#include <source_location>

namespace ocean::rhi {

const char* toString(VkResult result);

[[noreturn]] void throwVkError(VkResult result, const char* expression,
                               std::source_location where = std::source_location::current());

constexpr uint32_t kFramesInFlight = 2;

} // namespace ocean::rhi

#define VK_CHECK(expr)                                                                                  \
    do {                                                                                               \
        const VkResult vkCheckResult_ = (expr);                                                        \
        if (vkCheckResult_ != VK_SUCCESS) ::ocean::rhi::throwVkError(vkCheckResult_, #expr);           \
    } while (false)
