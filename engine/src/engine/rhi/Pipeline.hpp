#pragma once

#include "engine/rhi/Vk.hpp"

#include <array>
#include <string>
#include <vector>

namespace ocean::rhi {

class Device;

// Pipelines share one binding model: buffers are reached through device
// addresses passed in push constants; images are bound with push descriptors
// (set 0). No descriptor pools or long-lived descriptor sets are needed.
struct PipelineLayoutDesc {
    uint32_t pushConstantSize = 0;
    std::vector<VkDescriptorType> imageBindings; // binding i has type imageBindings[i]
};

class Pipeline {
public:
    Pipeline() = default;
    ~Pipeline();
    Pipeline(Pipeline&& other) noexcept;
    Pipeline& operator=(Pipeline&& other) noexcept;
    Pipeline(const Pipeline&) = delete;
    Pipeline& operator=(const Pipeline&) = delete;

    void bind(VkCommandBuffer cmd) const;
    template <typename T> void push(VkCommandBuffer cmd, const T& constants) const {
        static_assert(sizeof(T) <= 128, "push constants above the guaranteed 128 bytes");
        vkCmdPushConstants(cmd, m_layout, m_pushStages, 0, sizeof(T), &constants);
    }

    VkPipeline handle() const { return m_pipeline; }
    VkPipelineLayout layout() const { return m_layout; }
    VkPipelineBindPoint bindPoint() const { return m_bindPoint; }
    explicit operator bool() const { return m_pipeline != VK_NULL_HANDLE; }

private:
    friend Pipeline createComputePipeline(const Device&, const std::string&, const PipelineLayoutDesc&);
    friend class GraphicsPipelineBuilder;
    void createLayout(const Device& device, const PipelineLayoutDesc& desc, VkShaderStageFlags stages);
    void release();

    VkDevice m_device = VK_NULL_HANDLE;
    VkPipeline m_pipeline = VK_NULL_HANDLE;
    VkPipelineLayout m_layout = VK_NULL_HANDLE;
    VkDescriptorSetLayout m_setLayout = VK_NULL_HANDLE;
    VkShaderStageFlags m_pushStages = 0;
    VkPipelineBindPoint m_bindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
};

// `shader` is the source file name, e.g. "pbf_lambda.comp".
Pipeline createComputePipeline(const Device& device, const std::string& shader, const PipelineLayoutDesc& layout);

enum class BlendMode { None, Additive, Alpha };

class GraphicsPipelineBuilder {
public:
    GraphicsPipelineBuilder& shaders(std::string vertex, std::string fragment);
    GraphicsPipelineBuilder& layout(PipelineLayoutDesc desc);
    GraphicsPipelineBuilder& topology(VkPrimitiveTopology t);
    GraphicsPipelineBuilder& cullMode(VkCullModeFlags mode);
    GraphicsPipelineBuilder& depth(bool test, bool write, VkCompareOp op = VK_COMPARE_OP_GREATER_OR_EQUAL);
    GraphicsPipelineBuilder& colorAttachment(VkFormat format, BlendMode blend = BlendMode::None);
    GraphicsPipelineBuilder& depthAttachment(VkFormat format);
    GraphicsPipelineBuilder& depthBias(float constant, float slope);
    GraphicsPipelineBuilder& vertexOnly(std::string vertex); // depth-only pipelines (shadow maps)
    Pipeline build(const Device& device, const char* debugName) const;

private:
    std::string m_vertex, m_fragment;
    PipelineLayoutDesc m_layout;
    VkPrimitiveTopology m_topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkCullModeFlags m_cull = VK_CULL_MODE_NONE;
    bool m_depthTest = false, m_depthWrite = false;
    VkCompareOp m_depthOp = VK_COMPARE_OP_GREATER_OR_EQUAL; // reverse-Z
    std::vector<VkFormat> m_colorFormats;
    std::vector<BlendMode> m_blend;
    VkFormat m_depthFormat = VK_FORMAT_UNDEFINED;
    bool m_depthBias = false;
    float m_biasConstant = 0.0f, m_biasSlope = 0.0f;
};

// Accumulates image writes and pushes them with vkCmdPushDescriptorSetKHR.
class PushDescriptors {
public:
    PushDescriptors& sampled(uint32_t binding, VkImageView view, VkSampler sampler,
                             VkImageLayout layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    PushDescriptors& storage(uint32_t binding, VkImageView view);
    void push(const Device& device, VkCommandBuffer cmd, const Pipeline& pipeline);

private:
    static constexpr uint32_t kMax = 24;
    std::array<VkDescriptorImageInfo, kMax> m_infos{};
    std::array<VkWriteDescriptorSet, kMax> m_writes{};
    uint32_t m_count = 0;
};

} // namespace ocean::rhi
