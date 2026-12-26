#include "engine/rhi/Buffer.hpp"

#include "engine/core/Assert.hpp"
#include "engine/rhi/Device.hpp"

#include <cstring>
#include <utility>

namespace ocean::rhi {

Buffer::Buffer(const Device& device, VkDeviceSize size, VkBufferUsageFlags usage, MemoryUsage memory,
               const char* debugName)
    : m_allocator(device.allocator()), m_size(size) {
    OCEAN_ASSERT(size > 0, "zero-sized buffer");
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = size;
    info.usage = usage | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                 VK_BUFFER_USAGE_TRANSFER_SRC_BIT;

    VmaAllocationCreateInfo alloc{};
    alloc.usage = VMA_MEMORY_USAGE_AUTO;
    switch (memory) {
    case MemoryUsage::GpuOnly: alloc.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE; break;
    case MemoryUsage::CpuToGpu:
        alloc.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
        break;
    case MemoryUsage::GpuToCpu:
        alloc.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
        break;
    }

    VmaAllocationInfo allocInfo{};
    VK_CHECK(vmaCreateBuffer(m_allocator, &info, &alloc, &m_buffer, &m_allocation, &allocInfo));
    m_mapped = allocInfo.pMappedData;

    VkBufferDeviceAddressInfo addrInfo{VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO};
    addrInfo.buffer = m_buffer;
    m_address = vkGetBufferDeviceAddress(device.handle(), &addrInfo);
    device.setDebugName(m_buffer, VK_OBJECT_TYPE_BUFFER, debugName);
}

Buffer::~Buffer() { release(); }

Buffer::Buffer(Buffer&& other) noexcept { *this = std::move(other); }

Buffer& Buffer::operator=(Buffer&& other) noexcept {
    if (this != &other) {
        release();
        m_allocator = std::exchange(other.m_allocator, VK_NULL_HANDLE);
        m_buffer = std::exchange(other.m_buffer, VK_NULL_HANDLE);
        m_allocation = std::exchange(other.m_allocation, VK_NULL_HANDLE);
        m_address = std::exchange(other.m_address, 0);
        m_size = std::exchange(other.m_size, 0);
        m_mapped = std::exchange(other.m_mapped, nullptr);
    }
    return *this;
}

void Buffer::release() {
    if (m_buffer) vmaDestroyBuffer(m_allocator, m_buffer, m_allocation);
    m_buffer = VK_NULL_HANDLE;
    m_allocation = VK_NULL_HANDLE;
}

void Buffer::invalidate() const {
    if (m_allocation) vmaInvalidateAllocation(m_allocator, m_allocation, 0, VK_WHOLE_SIZE);
}

void Buffer::upload(const Device& device, const void* data, VkDeviceSize size, VkDeviceSize offset) {
    OCEAN_ASSERT(offset + size <= m_size, "buffer upload out of range");
    if (m_mapped) {
        std::memcpy(static_cast<std::byte*>(m_mapped) + offset, data, size);
        vmaFlushAllocation(m_allocator, m_allocation, offset, size);
        return;
    }
    Buffer staging(device, size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, MemoryUsage::CpuToGpu, "staging");
    staging.upload(device, data, size);
    device.immediateSubmit([&](VkCommandBuffer cmd) {
        VkBufferCopy region{0, offset, size};
        vkCmdCopyBuffer(cmd, staging.handle(), m_buffer, 1, &region);
    });
}

} // namespace ocean::rhi
