#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/rhi/Buffer.hpp"
#include "engine/rhi/Image.hpp"
#include "engine/rhi/Pipeline.hpp"
#include "engine/rhi/Sampler.hpp"
#include "engine/rhi/Vk.hpp"

#include <array>

namespace ocean {
namespace rhi {
class Device;
class UploadQueue;
} // namespace rhi

namespace ui {

class Canvas;
class FontAtlas;

// Puts a Canvas on the screen, over whatever is there.
class CanvasRenderer : NonMovable {
public:
    CanvasRenderer(const rhi::Device& device, VkFormat format);

    // Before the frame's uploads are flushed
    void uploadFonts(FontAtlas& fonts, rhi::UploadQueue& uploads);
    // After the frame's fence has been waited for
    void render(VkCommandBuffer cmd, uint32_t frameIndex, VkImageView target, VkExtent2D extent, const Canvas& canvas);

private:
    struct Frame {
        rhi::Buffer vertices, indices, shapes;
    };
    void fill(rhi::Buffer& buffer, const void* data, VkDeviceSize size, VkBufferUsageFlags usage, const char* name);

    const rhi::Device& m_device;
    rhi::Samplers m_samplers;
    rhi::Pipeline m_pipeline;
    rhi::Image m_font;
    std::array<Frame, rhi::kFramesInFlight> m_frames;
};

} // namespace ui
} // namespace ocean
