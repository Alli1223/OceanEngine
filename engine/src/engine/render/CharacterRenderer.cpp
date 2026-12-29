#include "engine/render/CharacterRenderer.hpp"

#include "engine/core/Log.hpp"
#include "engine/render/Frustum.hpp"
#include "engine/rhi/Device.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <thread>

namespace ocean {

namespace {
constexpr size_t kMaxBodies = 256, kMaxDraws = kMaxBodies * 32 * 3;
constexpr float kFarthest = 260.0f, kShadowFarthest = 90.0f;
constexpr std::array<float, 2> kLodDistance{9.0f, 32.0f};

struct CharacterPush {
    VkDeviceAddress frame, vertices, bodies, order;
    uint32_t cascade, pad;
};
} // namespace

CharacterRenderer::CharacterRenderer(const rhi::Device& device) : m_device(device) {
    const auto started = std::chrono::steady_clock::now();
    const size_t parts = characterParts().size(), count = parts * static_cast<size_t>(kCharacterLods);
    std::vector<CharacterMesh> made(count);
    std::atomic<size_t> next{0};
    {
        std::vector<std::jthread> workers;
        for (unsigned i = 0; i < std::clamp(std::thread::hardware_concurrency(), 1u, 16u); ++i)
            workers.emplace_back([&] {
                for (size_t k; (k = next++) < count;) made[k] = buildPart(k / kCharacterLods, static_cast<int>(k % kCharacterLods));
            });
    }
    std::vector<CharacterVertex> vertices;
    std::vector<uint32_t> indices;
    for (const CharacterMesh& mesh : made) {
        m_meshes.push_back({static_cast<uint32_t>(indices.size()), static_cast<uint32_t>(mesh.indices.size()), static_cast<int32_t>(vertices.size())});
        vertices.insert(vertices.end(), mesh.vertices.begin(), mesh.vertices.end());
        indices.insert(indices.end(), mesh.indices.begin(), mesh.indices.end());
    }
    m_vertices = rhi::Buffer(device, vertices.size() * sizeof(CharacterVertex), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, rhi::MemoryUsage::GpuOnly, "characters.vertices");
    m_vertices.upload(device, vertices.data(), m_vertices.size());
    m_indices = rhi::Buffer(device, indices.size() * sizeof(uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, rhi::MemoryUsage::GpuOnly, "characters.indices");
    m_indices.upload(device, indices.data(), m_indices.size());
    for (Slot& s : m_slots) {
        s.bodies = rhi::Buffer(device, kMaxBodies * sizeof(Body), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, rhi::MemoryUsage::CpuToGpu, "characters.bodies");
        s.order = rhi::Buffer(device, kMaxDraws * sizeof(uint32_t), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, rhi::MemoryUsage::CpuToGpu, "characters.order");
    }
    log::info("Characters: {} parts, {} vertices, {} triangles, made in {} ms", parts, vertices.size(), indices.size() / 3, std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
}

void CharacterRenderer::createPipelines(VkFormat colorFormat, VkFormat depthFormat, VkFormat shadowFormat) {
    m_pipeline = rhi::GraphicsPipelineBuilder().shaders("character.vert", "character.frag").layout({sizeof(CharacterPush), sceneBindings()}).depth(true, true).colorAttachment(colorFormat).depthAttachment(depthFormat).build(m_device, "characters");
    m_shadowPipeline = rhi::GraphicsPipelineBuilder().vertexOnly("character_shadow.vert").layout({sizeof(CharacterPush), {}}).depth(true, true, VK_COMPARE_OP_LESS_OR_EQUAL).depthBias(1.5f, 2.0f).depthAttachment(shadowFormat).build(m_device, "charactersShadow");
}

void CharacterRenderer::add(glm::vec3 position, const glm::quat& q, float scale, const std::array<SkinMatrix, kJointCount>& skin, const Dressed& look, Options options) {
    if (m_used == kMaxBodies) return;
    if (m_used == m_people.size()) m_people.emplace_back();
    Someone& s = m_people[m_used++]; // reused, so nothing is allocated every frame
    s.body = {glm::vec4(position, scale), glm::vec4(q.x, q.y, q.z, q.w), glm::vec4(0.0f), look.paints, skin};
    s.parts = look.parts, s.options = options;
}

void CharacterRenderer::prepare(uint32_t frameIndex, glm::vec3 camera, const Frustum& frustum) {
    Slot& slot = m_slots[frameIndex];
    auto* order = static_cast<uint32_t*>(slot.order.mapped());
    uint32_t used = 0;
    m_shown = 0, m_triangles = 0;
    auto gather = [&](std::vector<Call>& calls, auto&& lodFor) { // -1: not at all
        m_sorting.clear();
        for (size_t i = 0; i < m_used; ++i)
            if (const int lod = lodFor(m_people[i]); lod >= 0)
                for (const uint16_t part : m_people[i].parts) m_sorting.emplace_back(part * static_cast<uint32_t>(kCharacterLods) + static_cast<uint32_t>(lod), static_cast<uint32_t>(i));
        std::ranges::sort(m_sorting);
        calls.clear();
        for (const auto& [mesh, body] : m_sorting) {
            if (used == kMaxDraws) break;
            if (calls.empty() || calls.back().mesh != mesh) calls.push_back({mesh, used, 0});
            order[used++] = body, ++calls.back().count;
        }
    };
    auto distance = [&](const Someone& s) { return glm::length(glm::vec3(s.body.originScale) - camera); };
    auto lod = [&](float d) { return d < kLodDistance[0] ? 0 : d < kLodDistance[1] ? 1 : 2; };
    for (size_t i = 0; i < m_used; ++i) std::memcpy(static_cast<Body*>(slot.bodies.mapped()) + i, &m_people[i].body, sizeof(Body));
    gather(m_calls, [&](const Someone& s) {
        const float d = distance(s) / m_magnification;
        const glm::vec3 at = glm::vec3(s.body.originScale);
        if (s.options.shadowOnly || d > kFarthest || !frustum.intersectsBox(at - 2.0f, at + 2.0f)) return -1;
        ++m_shown;
        return lod(d);
    });
    gather(m_nearShadows, [&](const Someone& s) { const float d = distance(s); return !s.options.shadow || d > kShadowFarthest ? -1 : d < 14.0f ? 1 : 2; });
    gather(m_farShadows, [&](const Someone& s) { const float d = distance(s); return !s.options.shadow || d > kShadowFarthest || d < 8.0f ? -1 : 2; });
    for (const Call& c : m_calls) m_triangles += static_cast<size_t>(c.count) * m_meshes[c.mesh].indexCount / 3;
    m_used = 0;
}

void CharacterRenderer::run(VkCommandBuffer cmd, const rhi::Pipeline& pipeline, uint32_t frameIndex, VkDeviceAddress frame, uint32_t cascade, const std::vector<Call>& calls) {
    if (calls.empty()) return;
    const Slot& slot = m_slots[frameIndex];
    vkCmdBindIndexBuffer(cmd, m_indices.handle(), 0, VK_INDEX_TYPE_UINT32);
    pipeline.push(cmd, CharacterPush{frame, m_vertices.address(), slot.bodies.address(), slot.order.address(), cascade, 0});
    for (const Call& c : calls)
        if (const Range& m = m_meshes[c.mesh]; m.indexCount > 0) vkCmdDrawIndexed(cmd, m.indexCount, c.count, m.firstIndex, m.vertexOffset, c.first);
}

void CharacterRenderer::draw(VkCommandBuffer cmd, uint32_t frameIndex, VkDeviceAddress frame, const SceneTextures& textures) {
    m_pipeline.bind(cmd);
    rhi::PushDescriptors d;
    textures.bind(d).push(m_device, cmd, m_pipeline);
    run(cmd, m_pipeline, frameIndex, frame, 0, m_calls);
}

void CharacterRenderer::drawShadow(VkCommandBuffer cmd, uint32_t frameIndex, VkDeviceAddress frame, uint32_t cascade) {
    m_shadowPipeline.bind(cmd);
    run(cmd, m_shadowPipeline, frameIndex, frame, cascade, cascade < 2 ? m_nearShadows : m_farShadows);
}

} // namespace ocean
