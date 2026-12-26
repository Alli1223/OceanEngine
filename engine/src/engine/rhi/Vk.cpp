#include "engine/rhi/Vk.hpp"

#include "engine/core/Assert.hpp"
#include "engine/core/Log.hpp"

namespace ocean::rhi {

const char* toString(VkResult result) {
    switch (result) {
#define OCEAN_VK_CASE(x) case x: return #x;
        OCEAN_VK_CASE(VK_SUCCESS)
        OCEAN_VK_CASE(VK_NOT_READY)
        OCEAN_VK_CASE(VK_TIMEOUT)
        OCEAN_VK_CASE(VK_INCOMPLETE)
        OCEAN_VK_CASE(VK_SUBOPTIMAL_KHR)
        OCEAN_VK_CASE(VK_ERROR_OUT_OF_HOST_MEMORY)
        OCEAN_VK_CASE(VK_ERROR_OUT_OF_DEVICE_MEMORY)
        OCEAN_VK_CASE(VK_ERROR_INITIALIZATION_FAILED)
        OCEAN_VK_CASE(VK_ERROR_DEVICE_LOST)
        OCEAN_VK_CASE(VK_ERROR_MEMORY_MAP_FAILED)
        OCEAN_VK_CASE(VK_ERROR_LAYER_NOT_PRESENT)
        OCEAN_VK_CASE(VK_ERROR_EXTENSION_NOT_PRESENT)
        OCEAN_VK_CASE(VK_ERROR_FEATURE_NOT_PRESENT)
        OCEAN_VK_CASE(VK_ERROR_INCOMPATIBLE_DRIVER)
        OCEAN_VK_CASE(VK_ERROR_TOO_MANY_OBJECTS)
        OCEAN_VK_CASE(VK_ERROR_FORMAT_NOT_SUPPORTED)
        OCEAN_VK_CASE(VK_ERROR_SURFACE_LOST_KHR)
        OCEAN_VK_CASE(VK_ERROR_OUT_OF_DATE_KHR)
        OCEAN_VK_CASE(VK_ERROR_NATIVE_WINDOW_IN_USE_KHR)
#undef OCEAN_VK_CASE
    default: return "VK_ERROR_<unknown>";
    }
}

void throwVkError(VkResult result, const char* expression, std::source_location where) {
    log::error("Vulkan call failed: {} -> {} at {}:{}", expression, toString(result), where.file_name(),
               where.line());
    fatal("Vulkan error {} in {}", toString(result), expression);
}

} // namespace ocean::rhi
