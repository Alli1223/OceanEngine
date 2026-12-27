#include "engine/ui/CanvasRenderer.hpp"

#include "engine/rhi/Device.hpp"
#include "engine/rhi/FrameResources.hpp"
#include "engine/ui/Canvas.hpp"

#include <algorithm>
#include <cmath>

namespace ocean::ui {

namespace {
struct Push {
    VkDeviceAddress vertices, shapes;
    glm::vec2 screen;  // in canvas units
    float pixel;       // size of one, in canvas units
};
} // namespace

CanvasRenderer::CanvasRenderer(const rhi::Device& device, VkFormat format)
    : m_device(device), m_samplers(device),
      m_pipeline(rhi::GraphicsPipelineBuilder{}
                     .shaders("ui.vert", "ui.frag")
                     .layout({sizeof(Push), {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER}})
                     .colorAttachment(format, rhi::BlendMode::Alpha)
                     .build(device, "ui")),
      m_font(device, {.extent = {FontAtlas::kSize, FontAtlas::kSize}, .format = VK_FORMAT_R8_UNORM, .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, .debugName = "ui.font"}) {}

void CanvasRenderer::uploadFonts(FontAtlas& fonts, rhi::UploadQueue& uploads) {
    if (fonts.takeDirty()) uploads.image(m_font, fonts.pixels().data(), fonts.pixels().size());
}

void CanvasRenderer::fill(rhi::Buffer& buffer, const void* data, VkDeviceSize size, VkBufferUsageFlags usage, const char* name) {
    if (!buffer || buffer.size() < size) buffer = rhi::Buffer(m_device, std::max<VkDeviceSize>(size + size / 2, 65536), usage, rhi::MemoryUsage::CpuToGpu, name);
    buffer.upload(m_device, data, size);
}

void CanvasRenderer::render(VkCommandBuffer cmd, uint32_t frameIndex, VkImageView target, VkExtent2D extent, const Canvas& canvas) {
    if (canvas.indices().empty()) return;
    Frame& f = m_frames[frameIndex];
    fill(f.vertices, canvas.vertices().data(), canvas.vertices().size() * sizeof(Canvas::Vertex), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, "ui.vertices");
    fill(f.shapes, canvas.shapes().data(), canvas.shapes().size() * sizeof(Canvas::Shape), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, "ui.shapes");
    fill(f.indices, canvas.indices().data(), canvas.indices().size() * sizeof(uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, "ui.indices");

    VkRenderingAttachmentInfo color{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    color.imageView = target;
    color.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    color.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
    rendering.renderArea = {{0, 0}, extent};
    rendering.layerCount = 1;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachments = &color;
    vkCmdBeginRendering(cmd, &rendering);

    const VkViewport viewport{0.0f, 0.0f, static_cast<float>(extent.width), static_cast<float>(extent.height), 0.0f, 1.0f};
    vkCmdSetViewport(cmd, 0, 1, &viewport);
    m_pipeline.bind(cmd);
    rhi::PushDescriptors{}.sampled(0, m_font.view(), m_samplers.linearClamp()).push(m_device, cmd, m_pipeline);
    m_pipeline.push(cmd, Push{f.vertices.address(), f.shapes.address(), canvas.screen(), 1.0f / canvas.scale()});
    vkCmdBindIndexBuffer(cmd, f.indices.handle(), 0, VK_INDEX_TYPE_UINT32);
    for (const Canvas::Command& c : canvas.commands()) {
        const glm::vec2 most{static_cast<float>(extent.width), static_cast<float>(extent.height)};
        const glm::vec2 lo = glm::clamp(glm::floor(c.clip.lo * canvas.scale()), glm::vec2(0.0f), most), hi = glm::clamp(glm::ceil(c.clip.hi * canvas.scale()), lo, most);
        if (hi.x <= lo.x || hi.y <= lo.y) continue;
        const VkRect2D scissor{{static_cast<int32_t>(lo.x), static_cast<int32_t>(lo.y)}, {static_cast<uint32_t>(hi.x - lo.x), static_cast<uint32_t>(hi.y - lo.y)}};
        vkCmdSetScissor(cmd, 0, 1, &scissor);
        vkCmdDrawIndexed(cmd, c.indexCount, 1, c.firstIndex, 0, 0);
    }
    vkCmdEndRendering(cmd);
}

} // namespace ocean::ui
