#include "engine/rhi/FrameResources.hpp"

#include "engine/rhi/Barriers.hpp"
#include "engine/rhi/Device.hpp"

#include <cstring>

namespace ocean::rhi {

void UploadQueue::buffer(const Buffer& dst, const void* data, VkDeviceSize size, VkDeviceSize offset) {
    if (size == 0) return;
    Pending p;
    p.staging = Buffer(m_device, size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, MemoryUsage::CpuToGpu, "upload.staging");
    std::memcpy(p.staging.mapped(), data, size);
    p.dstBuffer = dst.handle();
    p.size = size;
    p.offset = offset;
    m_pending.push_back(std::move(p));
}

void UploadQueue::image(Image& dst, const void* data, VkDeviceSize size) {
    Pending p;
    p.staging = Buffer(m_device, size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, MemoryUsage::CpuToGpu, "upload.staging");
    std::memcpy(p.staging.mapped(), data, size);
    p.dstImage = &dst;
    p.size = size;
    m_pending.push_back(std::move(p));
}

void UploadQueue::flush(VkCommandBuffer cmd, uint32_t frameIndex) {
    m_inFlight[frameIndex].clear(); // that slot's previous frame has completed
    m_bytesLastFlush = 0;
    if (m_pending.empty()) return;

    // Earlier frames' shader reads of the destinations must finish first.
    memoryBarrier(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
                  VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    constexpr ImageState transferDst{VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL};
    constexpr ImageState shaderRead{VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                                        VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT,
                                    VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    for (Pending& p : m_pending) {
        if (p.dstImage) {
            p.dstImage->discard();
            p.dstImage->transition(cmd, transferDst);
            VkBufferImageCopy region{};
            region.imageSubresource = {p.dstImage->aspect(), 0, 0, 1};
            region.imageExtent = {p.dstImage->extent().width, p.dstImage->extent().height, 1};
            vkCmdCopyBufferToImage(cmd, p.staging.handle(), p.dstImage->handle(),
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
            p.dstImage->transition(cmd, shaderRead);
        } else {
            const VkBufferCopy region{0, p.offset, p.size};
            vkCmdCopyBuffer(cmd, p.staging.handle(), p.dstBuffer, 1, &region);
        }
        m_bytesLastFlush += p.size;
        m_inFlight[frameIndex].push_back(std::move(p.staging));
    }
    m_pending.clear();
    memoryBarrier(cmd, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                  VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_INDEX_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
}

} // namespace ocean::rhi
