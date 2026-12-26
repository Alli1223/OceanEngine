#pragma once

#include "engine/rhi/Vk.hpp"

#include <span>

namespace ocean::rhi {

class Device;

enum class MemoryUsage {
    GpuOnly,  // device-local, written by the GPU or via staging uploads
    CpuToGpu, // host-visible, persistently mapped, written every frame by the CPU
    GpuToCpu, // host-visible readback
};

// RAII GPU buffer. Every buffer is created with SHADER_DEVICE_ADDRESS so shaders
// access it through buffer references (bindless), never through descriptors.
class Buffer {
public:
    Buffer() = default;
    Buffer(const Device& device, VkDeviceSize size, VkBufferUsageFlags usage, MemoryUsage memory,
           const char* debugName);
    ~Buffer();

    Buffer(Buffer&& other) noexcept;
    Buffer& operator=(Buffer&& other) noexcept;
    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;

    // Copies data into the buffer: memcpy when mapped, staging + blocking copy otherwise.
    void upload(const Device& device, const void* data, VkDeviceSize size, VkDeviceSize offset = 0);
    template <typename T> void upload(const Device& device, std::span<const T> data) {
        upload(device, data.data(), data.size_bytes());
    }

    // Makes GPU writes visible to the CPU for non-coherent host-visible memory.
    void invalidate() const;

    VkBuffer handle() const { return m_buffer; }
    VkDeviceAddress address() const { return m_address; }
    VkDeviceSize size() const { return m_size; }
    void* mapped() const { return m_mapped; }
    explicit operator bool() const { return m_buffer != VK_NULL_HANDLE; }

private:
    void release();

    VmaAllocator m_allocator = VK_NULL_HANDLE;
    VkBuffer m_buffer = VK_NULL_HANDLE;
    VmaAllocation m_allocation = VK_NULL_HANDLE;
    VkDeviceAddress m_address = 0;
    VkDeviceSize m_size = 0;
    void* m_mapped = nullptr;
};

} // namespace ocean::rhi
