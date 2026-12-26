#include "engine/rhi/Pipeline.hpp"

#include "engine/core/Assert.hpp"
#include "engine/core/FileSystem.hpp"
#include "engine/rhi/Device.hpp"

#include <optional>
#include <utility>

namespace ocean::rhi {

namespace {

class ShaderModule {
public:
    ShaderModule(const Device& device, const std::string& name) : m_device(device.handle()) {
        const auto code = fs::readSpirv(fs::shaderPath(name));
        VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        info.codeSize = code.size() * sizeof(uint32_t);
        info.pCode = code.data();
        VK_CHECK(vkCreateShaderModule(m_device, &info, nullptr, &m_module));
    }
    ~ShaderModule() { vkDestroyShaderModule(m_device, m_module, nullptr); }
    ShaderModule(const ShaderModule&) = delete;
    ShaderModule& operator=(const ShaderModule&) = delete;
    VkShaderModule handle() const { return m_module; }

private:
    VkDevice m_device;
    VkShaderModule m_module = VK_NULL_HANDLE;
};

} // namespace

// ---------------------------------------------------------------------------------------------
// Pipeline

Pipeline::~Pipeline() { release(); }

Pipeline::Pipeline(Pipeline&& other) noexcept { *this = std::move(other); }

Pipeline& Pipeline::operator=(Pipeline&& other) noexcept {
    if (this != &other) {
        release();
        m_device = std::exchange(other.m_device, VK_NULL_HANDLE);
        m_pipeline = std::exchange(other.m_pipeline, VK_NULL_HANDLE);
        m_layout = std::exchange(other.m_layout, VK_NULL_HANDLE);
        m_setLayout = std::exchange(other.m_setLayout, VK_NULL_HANDLE);
        m_pushStages = other.m_pushStages;
        m_bindPoint = other.m_bindPoint;
    }
    return *this;
}

void Pipeline::release() {
    if (!m_device) return;
    if (m_pipeline) vkDestroyPipeline(m_device, m_pipeline, nullptr);
    if (m_layout) vkDestroyPipelineLayout(m_device, m_layout, nullptr);
    if (m_setLayout) vkDestroyDescriptorSetLayout(m_device, m_setLayout, nullptr);
    m_pipeline = VK_NULL_HANDLE;
    m_layout = VK_NULL_HANDLE;
    m_setLayout = VK_NULL_HANDLE;
}

void Pipeline::bind(VkCommandBuffer cmd) const { vkCmdBindPipeline(cmd, m_bindPoint, m_pipeline); }

void Pipeline::createLayout(const Device& device, const PipelineLayoutDesc& desc, VkShaderStageFlags stages) {
    m_device = device.handle();
    m_pushStages = stages;

    std::vector<VkDescriptorSetLayoutBinding> bindings;
    for (uint32_t i = 0; i < desc.imageBindings.size(); ++i)
        bindings.push_back({i, desc.imageBindings[i], 1, stages, nullptr});

    if (!bindings.empty()) {
        VkDescriptorSetLayoutCreateInfo setInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        setInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR;
        setInfo.bindingCount = static_cast<uint32_t>(bindings.size());
        setInfo.pBindings = bindings.data();
        VK_CHECK(vkCreateDescriptorSetLayout(m_device, &setInfo, nullptr, &m_setLayout));
    }

    VkPushConstantRange range{stages, 0, desc.pushConstantSize};
    VkPipelineLayoutCreateInfo info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    info.setLayoutCount = m_setLayout ? 1u : 0u;
    info.pSetLayouts = &m_setLayout;
    info.pushConstantRangeCount = desc.pushConstantSize > 0 ? 1u : 0u;
    info.pPushConstantRanges = &range;
    VK_CHECK(vkCreatePipelineLayout(m_device, &info, nullptr, &m_layout));
}

Pipeline createComputePipeline(const Device& device, const std::string& shader, const PipelineLayoutDesc& layout) {
    Pipeline p;
    p.m_bindPoint = VK_PIPELINE_BIND_POINT_COMPUTE;
    p.createLayout(device, layout, VK_SHADER_STAGE_COMPUTE_BIT);

    ShaderModule module(device, shader);
    VkComputePipelineCreateInfo info{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    info.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    info.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    info.stage.module = module.handle();
    info.stage.pName = "main";
    info.layout = p.m_layout;
    VK_CHECK(vkCreateComputePipelines(device.handle(), VK_NULL_HANDLE, 1, &info, nullptr, &p.m_pipeline));
    device.setDebugName(p.m_pipeline, VK_OBJECT_TYPE_PIPELINE, shader.c_str());
    return p;
}

// ---------------------------------------------------------------------------------------------
// GraphicsPipelineBuilder

GraphicsPipelineBuilder& GraphicsPipelineBuilder::shaders(std::string vertex, std::string fragment) {
    m_vertex = std::move(vertex);
    m_fragment = std::move(fragment);
    return *this;
}
GraphicsPipelineBuilder& GraphicsPipelineBuilder::layout(PipelineLayoutDesc desc) {
    m_layout = std::move(desc);
    return *this;
}
GraphicsPipelineBuilder& GraphicsPipelineBuilder::topology(VkPrimitiveTopology t) {
    m_topology = t;
    return *this;
}
GraphicsPipelineBuilder& GraphicsPipelineBuilder::cullMode(VkCullModeFlags mode) {
    m_cull = mode;
    return *this;
}
GraphicsPipelineBuilder& GraphicsPipelineBuilder::depth(bool test, bool write, VkCompareOp op) {
    m_depthTest = test;
    m_depthWrite = write;
    m_depthOp = op;
    return *this;
}
GraphicsPipelineBuilder& GraphicsPipelineBuilder::colorAttachment(VkFormat format, BlendMode blend) {
    m_colorFormats.push_back(format);
    m_blend.push_back(blend);
    return *this;
}
GraphicsPipelineBuilder& GraphicsPipelineBuilder::depthAttachment(VkFormat format) {
    m_depthFormat = format;
    return *this;
}
GraphicsPipelineBuilder& GraphicsPipelineBuilder::depthBias(float constant, float slope) {
    m_depthBias = true;
    m_biasConstant = constant;
    m_biasSlope = slope;
    return *this;
}
GraphicsPipelineBuilder& GraphicsPipelineBuilder::vertexOnly(std::string vertex) {
    m_vertex = std::move(vertex);
    m_fragment.clear();
    return *this;
}

Pipeline GraphicsPipelineBuilder::build(const Device& device, const char* debugName) const {
    OCEAN_ASSERT(!m_vertex.empty(), "graphics pipeline needs a vertex shader");
    Pipeline p;
    p.m_bindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    p.createLayout(device, m_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT);

    ShaderModule vs(device, m_vertex);
    std::optional<ShaderModule> fs;
    if (!m_fragment.empty()) fs.emplace(device, m_fragment);
    std::array<VkPipelineShaderStageCreateInfo, 2> stages{};
    stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vs.handle();
    stages[0].pName = "main";
    stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fs ? fs->handle() : VK_NULL_HANDLE;
    stages[1].pName = "main";

    // Vertex data is pulled from buffers in the shader; no fixed-function input.
    VkPipelineVertexInputStateCreateInfo vertexInput{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = m_topology;
    VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = m_cull;
    raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    raster.lineWidth = 1.0f;
    raster.depthBiasEnable = m_depthBias;
    raster.depthBiasConstantFactor = m_biasConstant;
    raster.depthBiasSlopeFactor = m_biasSlope;
    VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depth.depthTestEnable = m_depthTest;
    depth.depthWriteEnable = m_depthWrite;
    depth.depthCompareOp = m_depthOp;

    std::vector<VkPipelineColorBlendAttachmentState> blends;
    for (BlendMode mode : m_blend) {
        VkPipelineColorBlendAttachmentState b{};
        b.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT |
                           VK_COLOR_COMPONENT_A_BIT;
        if (mode == BlendMode::Additive) {
            b.blendEnable = VK_TRUE;
            b.srcColorBlendFactor = b.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
            b.srcAlphaBlendFactor = b.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            b.colorBlendOp = b.alphaBlendOp = VK_BLEND_OP_ADD;
        } else if (mode == BlendMode::Alpha) {
            b.blendEnable = VK_TRUE;
            b.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            b.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            b.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            b.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            b.colorBlendOp = b.alphaBlendOp = VK_BLEND_OP_ADD;
        }
        blends.push_back(b);
    }
    VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = static_cast<uint32_t>(blends.size());
    blend.pAttachments = blends.data();

    const std::array<VkDynamicState, 2> dynamicStates{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
    dynamic.pDynamicStates = dynamicStates.data();

    VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    rendering.colorAttachmentCount = static_cast<uint32_t>(m_colorFormats.size());
    rendering.pColorAttachmentFormats = m_colorFormats.data();
    rendering.depthAttachmentFormat = m_depthFormat;

    VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    info.pNext = &rendering;
    info.stageCount = fs ? 2u : 1u;
    info.pStages = stages.data();
    info.pVertexInputState = &vertexInput;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &multisample;
    info.pDepthStencilState = &depth;
    info.pColorBlendState = &blend;
    info.pDynamicState = &dynamic;
    info.layout = p.m_layout;
    VK_CHECK(vkCreateGraphicsPipelines(device.handle(), VK_NULL_HANDLE, 1, &info, nullptr, &p.m_pipeline));
    device.setDebugName(p.m_pipeline, VK_OBJECT_TYPE_PIPELINE, debugName);
    return p;
}

// ---------------------------------------------------------------------------------------------
// PushDescriptors

PushDescriptors& PushDescriptors::sampled(uint32_t binding, VkImageView view, VkSampler sampler,
                                          VkImageLayout layout) {
    OCEAN_ASSERT(m_count < kMax, "too many push descriptors");
    m_infos[m_count] = {sampler, view, layout};
    VkWriteDescriptorSet& w = m_writes[m_count];
    w = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    w.dstBinding = binding;
    w.descriptorCount = 1;
    w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    w.pImageInfo = &m_infos[m_count];
    ++m_count;
    return *this;
}

PushDescriptors& PushDescriptors::storage(uint32_t binding, VkImageView view) {
    OCEAN_ASSERT(m_count < kMax, "too many push descriptors");
    m_infos[m_count] = {VK_NULL_HANDLE, view, VK_IMAGE_LAYOUT_GENERAL};
    VkWriteDescriptorSet& w = m_writes[m_count];
    w = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    w.dstBinding = binding;
    w.descriptorCount = 1;
    w.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    w.pImageInfo = &m_infos[m_count];
    ++m_count;
    return *this;
}

void PushDescriptors::push(const Device& device, VkCommandBuffer cmd, const Pipeline& pipeline) {
    device.pushDescriptorSet(cmd, pipeline.bindPoint(), pipeline.layout(), 0, m_count, m_writes.data());
    m_count = 0;
}

} // namespace ocean::rhi
