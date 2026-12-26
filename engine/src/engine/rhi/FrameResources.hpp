#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/rhi/Buffer.hpp"
#include "engine/rhi/Image.hpp"
#include "engine/rhi/Vk.hpp"

#include <array>
#include <span>
#include <vector>

namespace ocean::rhi {

class Device;

// Keeps GPU objects alive until every frame that may still reference them has
// finished. Objects pushed during frame slot N are destroyed the next time slot N
// begins, i.e. after its fence has been waited on.
class DeletionQueue : NonCopyable {
public:
    void push(Buffer&& buffer) {
        if (buffer) m_slots[m_current].buffers.push_back(std::move(buffer));
    }
    void push(Image&& image) {
        if (image) m_slots[m_current].images.push_back(std::move(image));
    }
    // Called by the application after the frame fence of `frameIndex` was waited on.
    void beginFrame(uint32_t frameIndex) {
        m_current = frameIndex;
        m_slots[frameIndex].buffers.clear();
        m_slots[frameIndex].images.clear();
    }

private:
    struct Slot {
        std::vector<Buffer> buffers;
        std::vector<Image> images;
    };
    std::array<Slot, kFramesInFlight> m_slots;
    uint32_t m_current = 0;
};

// Batches CPU -> GPU uploads into the frame's command buffer instead of blocking
// submits. Data is copied into staging memory immediately; copies are recorded at
// the start of the next frame and complete before any shader of that frame runs.
class UploadQueue : NonCopyable {
public:
    explicit UploadQueue(const Device& device) : m_device(device) {}

    void buffer(const Buffer& dst, const void* data, VkDeviceSize size, VkDeviceSize offset = 0);
    template <typename T> void buffer(const Buffer& dst, std::span<const T> data, VkDeviceSize offset = 0) {
        buffer(dst, data.data(), data.size_bytes(), offset);
    }
    // Whole-image upload of tightly packed texels (single layer, mip 0). The image
    // ends in a shader-readable state (fragment + compute).
    void image(Image& dst, const void* data, VkDeviceSize size);

    // Records all pending copies. Call once per frame, before other GPU work.
    void flush(VkCommandBuffer cmd, uint32_t frameIndex);
    bool empty() const { return m_pending.empty(); }
    VkDeviceSize bytesLastFlush() const { return m_bytesLastFlush; }

private:
    struct Pending {
        Buffer staging;
        VkBuffer dstBuffer = VK_NULL_HANDLE;
        Image* dstImage = nullptr;
        VkDeviceSize size = 0, offset = 0;
    };
    const Device& m_device;
    std::vector<Pending> m_pending;
    std::array<std::vector<Buffer>, kFramesInFlight> m_inFlight;
    VkDeviceSize m_bytesLastFlush = 0;
};

} // namespace ocean::rhi
