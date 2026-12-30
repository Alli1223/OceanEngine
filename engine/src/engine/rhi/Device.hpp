#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/rhi/Vk.hpp"

#include <functional>
#include <string>

namespace ocean {
class Window;
}

namespace ocean::rhi {

struct DeviceDesc {
    std::string appName = "Fairwinds";
    bool enableValidation = false;
};

// Owns the instance, surface, physical/logical device, the universal queue and
// the memory allocator. Everything else in the RHI borrows from it, so it must
// outlive every other GPU object.
class Device : NonMovable {
public:
    Device(const DeviceDesc& desc, const Window& window);
    ~Device();

    VkInstance instance() const { return m_instance; }
    VkPhysicalDevice physicalDevice() const { return m_physicalDevice; }
    VkDevice handle() const { return m_device; }
    VkSurfaceKHR surface() const { return m_surface; }
    VmaAllocator allocator() const { return m_allocator; }
    VkQueue queue() const { return m_queue; }
    uint32_t queueFamily() const { return m_queueFamily; }
    const VkPhysicalDeviceProperties& properties() const { return m_properties; }
    bool timestampsSupported() const { return m_timestampsSupported; }

    void waitIdle() const;

    // Records and synchronously executes one-off work (uploads, init-time clears).
    void immediateSubmit(const std::function<void(VkCommandBuffer)>& record) const;

    // Debug names and labels show up in validation messages, RenderDoc and Nsight.
    void setDebugName(VkObjectType type, uint64_t handle, const char* name) const;
    template <typename T> void setDebugName(T handle, VkObjectType type, const char* name) const {
        setDebugName(type, reinterpret_cast<uint64_t>(handle), name);
    }
    void beginLabel(VkCommandBuffer cmd, const char* name) const;
    void endLabel(VkCommandBuffer cmd) const;

    void pushDescriptorSet(VkCommandBuffer cmd, VkPipelineBindPoint bindPoint, VkPipelineLayout layout,
                           uint32_t set, uint32_t writeCount, const VkWriteDescriptorSet* writes) const;

private:
    void createInstance(const DeviceDesc& desc);
    void pickPhysicalDevice();
    void createLogicalDevice();
    void createAllocator();

    VkInstance m_instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT m_messenger = VK_NULL_HANDLE;
    VkSurfaceKHR m_surface = VK_NULL_HANDLE;
    VkPhysicalDevice m_physicalDevice = VK_NULL_HANDLE;
    VkPhysicalDeviceProperties m_properties{};
    VkDevice m_device = VK_NULL_HANDLE;
    VkQueue m_queue = VK_NULL_HANDLE;
    uint32_t m_queueFamily = 0;
    VmaAllocator m_allocator = VK_NULL_HANDLE;
    VkCommandPool m_uploadPool = VK_NULL_HANDLE;
    bool m_debugUtils = false;
    bool m_timestampsSupported = false;

    PFN_vkSetDebugUtilsObjectNameEXT m_setObjectName = nullptr;
    PFN_vkCmdBeginDebugUtilsLabelEXT m_cmdBeginLabel = nullptr;
    PFN_vkCmdEndDebugUtilsLabelEXT m_cmdEndLabel = nullptr;
    PFN_vkCmdPushDescriptorSetKHR m_cmdPushDescriptorSet = nullptr;
};

} // namespace ocean::rhi
