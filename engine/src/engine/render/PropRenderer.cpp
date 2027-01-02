#include "engine/render/PropRenderer.hpp"

#include "engine/core/Log.hpp"
#include "engine/render/Frustum.hpp"
#include "engine/rhi/Device.hpp"
#include "engine/rhi/FrameResources.hpp"
#include "engine/world/HousePlan.hpp"
#include "engine/world/ProceduralMeshes.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <cstring>

namespace ocean {

namespace {
constexpr uint32_t kMaxDynamicInstances = 8192;

struct MeshPush {
    VkDeviceAddress frame, vertices, instances;
    uint32_t cascade, pad;
};
} // namespace

PropRenderer::PropRenderer(const rhi::Device& device, rhi::UploadQueue& uploads, rhi::DeletionQueue& deletions)
    : m_device(device), m_uploads(uploads), m_deletions(deletions) {
    std::vector<MeshVertex> vertices;
    std::vector<uint32_t> indices;
    size_t triangles = 0;
    for (size_t k = 0; k < kPropKindCount; ++k) {
        if (isPlanned(static_cast<PropKind>(k))) continue; // makePlanned()
        const PropDef& def = propDef(static_cast<PropKind>(k));
        for (int lod = 0; lod < kPropLodCount; ++lod) {
            MeshRange& r = m_meshes[k][static_cast<size_t>(lod)];
            if ((lod == 1 && def.lod1 <= 0.0f) || (lod == 2 && def.lod2 <= 0.0f)) {
                r = m_meshes[k][static_cast<size_t>(lod) - 1]; // no coarser version
                continue;
            }
            const MeshData mesh = buildPropMesh(static_cast<PropKind>(k), lod);
            r.firstIndex = static_cast<uint32_t>(indices.size());
            r.indexCount = static_cast<uint32_t>(mesh.indices.size());
            r.vertexOffset = static_cast<int32_t>(vertices.size());
            r.radius = mesh.boundingRadius;
            vertices.insert(vertices.end(), mesh.vertices.begin(), mesh.vertices.end());
            indices.insert(indices.end(), mesh.indices.begin(), mesh.indices.end());
            triangles += mesh.indices.size() / 3;
        }
    }
    log::info("Prop meshes: {} kinds, {} vertices, {} triangles", kPropKindCount, vertices.size(), triangles);
    m_vertices = rhi::Buffer(device, vertices.size() * sizeof(MeshVertex), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                             rhi::MemoryUsage::GpuOnly, "props.vertices");
    m_vertices.upload(device, vertices.data(), m_vertices.size());
    m_indices = rhi::Buffer(device, indices.size() * sizeof(uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                            rhi::MemoryUsage::GpuOnly, "props.indices");
    m_indices.upload(device, indices.data(), m_indices.size());
    for (auto& slot : m_dynamic)
        slot.buffer = rhi::Buffer(device, kMaxDynamicInstances * sizeof(PropInstance), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                  rhi::MemoryUsage::CpuToGpu, "props.dynamic");
}

bool PropRenderer::Cut::covers(glm::vec3 p) const {
    const glm::vec3 d = p - position;
    const float c = std::cos(yaw), s = std::sin(yaw);
    return std::abs(c * d.x - s * d.z) < half.x && std::abs(s * d.x + c * d.z) < half.y;
}

void PropRenderer::makePlanned(size_t k) {
    const auto kind = static_cast<PropKind>(k);
    if (!isPlanned(kind) || m_planned.contains(k)) return;
    const PropDef& def = propDef(kind);
    std::vector<MeshVertex> vertices;
    std::vector<uint32_t> indices;
    for (int lod = 0; lod < kPropLodCount; ++lod) {
        MeshRange& r = m_meshes[k][static_cast<size_t>(lod)];
        if ((lod == 1 && def.lod1 <= 0.0f) || (lod == 2 && def.lod2 <= 0.0f)) {
            r = m_meshes[k][static_cast<size_t>(lod) - 1];
            continue;
        }
        const MeshData mesh = buildPropMesh(kind, lod);
        r = {static_cast<uint32_t>(indices.size()), static_cast<uint32_t>(mesh.indices.size()), static_cast<int32_t>(vertices.size()), mesh.boundingRadius};
        vertices.insert(vertices.end(), mesh.vertices.begin(), mesh.vertices.end());
        indices.insert(indices.end(), mesh.indices.begin(), mesh.indices.end());
    }
    if (indices.empty()) return; // nobody has planned it yet
    OwnMesh own;
    own.vertices = rhi::Buffer(m_device, vertices.size() * sizeof(MeshVertex), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, rhi::MemoryUsage::GpuOnly, "props.planned.vertices");
    own.indices = rhi::Buffer(m_device, indices.size() * sizeof(uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, rhi::MemoryUsage::GpuOnly, "props.planned.indices");
    m_uploads.buffer(own.vertices, vertices.data(), own.vertices.size());
    m_uploads.buffer(own.indices, indices.data(), own.indices.size());
    m_planned.emplace(k, std::move(own));
}

void PropRenderer::createPipelines(VkFormat colorFormat, VkFormat depthFormat, VkFormat shadowFormat, VkFormat linearDepthFormat) {
    m_waterPipeline = rhi::GraphicsPipelineBuilder()
                          .shaders("mesh.vert", "pool.frag")
                          .layout({sizeof(MeshPush), sceneBindings({VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER})})
                          .depth(true, true)
                          .colorAttachment(colorFormat)
                          .colorAttachment(linearDepthFormat)
                          .depthAttachment(depthFormat)
                          .build(m_device, "poolWater");
    m_pipeline = rhi::GraphicsPipelineBuilder()
                     .shaders("mesh.vert", "mesh.frag")
                     .layout({sizeof(MeshPush), sceneBindings()})
                     .depth(true, true)
                     .colorAttachment(colorFormat)
                     .depthAttachment(depthFormat)
                     .build(m_device, "props");
    m_cutPipeline = rhi::GraphicsPipelineBuilder()
                        .shaders("mesh.vert", "mesh_cut.frag")
                        .layout({sizeof(MeshPush), sceneBindings()})
                        .depth(true, true)
                        .colorAttachment(colorFormat)
                        .depthAttachment(depthFormat)
                        .build(m_device, "propsCut");
    m_shadowPipeline = rhi::GraphicsPipelineBuilder()
                           .vertexOnly("mesh_shadow.vert")
                           .layout({sizeof(MeshPush), {}})
                           .depth(true, true, VK_COMPARE_OP_LESS_OR_EQUAL)
                           .depthBias(1.5f, 2.0f)
                           .depthAttachment(shadowFormat)
                           .build(m_device, "propsShadow");
}

void PropRenderer::setChunk(ChunkKey key, const ChunkScatter& scatter) {
    removeChunk(key);
    const size_t total = scatter.totalInstances();
    if (total == 0 && scatter.lights.empty()) return;
    GpuChunk gpu;
    std::vector<PropInstance> all;
    all.reserve(total);
    gpu.min = glm::vec3(1e9f);
    gpu.max = glm::vec3(-1e9f);
    for (size_t k = 0; k < kWorldKindCount; ++k) {
        const auto& list = scatter.instances[k];
        gpu.ranges[k] = {static_cast<uint32_t>(all.size()), static_cast<uint32_t>(list.size())};
        if (!list.empty()) makePlanned(k);
        const float r = m_meshes[k][0].radius;
        const bool apart = propDef(static_cast<PropKind>(k)).apart;
        gpu.firstSphere[k] = static_cast<uint32_t>(gpu.spheres.size());
        for (const PropInstance& inst : list) {
            const glm::vec3 p{inst.positionScale};
            const float rr = r * inst.positionScale.w;
            gpu.min = glm::min(gpu.min, p - rr);
            gpu.max = glm::max(gpu.max, p + rr);
            all.push_back(inst);
            if (apart) gpu.spheres.emplace_back(p, rr);
            if (const HouseType* house = houseType(static_cast<PropKind>(k)))
                std::ranges::copy(houseRooms(*house, p, 2.0f * std::atan2(inst.rotation.y, inst.rotation.w)), std::back_inserter(gpu.rooms));
        }
    }
    if (!all.empty()) {
        gpu.instances = rhi::Buffer(m_device, all.size() * sizeof(PropInstance), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                    rhi::MemoryUsage::GpuOnly, "props.chunk");
        m_uploads.buffer(gpu.instances, all.data(), all.size() * sizeof(PropInstance));
    }
    gpu.lights = scatter.lights;
    m_chunks.emplace(key, std::move(gpu));
}

void PropRenderer::removeChunk(ChunkKey key) {
    auto it = m_chunks.find(key);
    if (it == m_chunks.end()) return;
    m_deletions.push(std::move(it->second.instances));
    m_chunks.erase(it);
}

void PropRenderer::clear() {
    for (auto& [key, chunk] : m_chunks) m_deletions.push(std::move(chunk.instances));
    m_chunks.clear();
}

void PropRenderer::setDynamic(uint32_t frameIndex, PropKind kind, std::span<const PropInstance> instances, size_t shadowCasters) {
    DynamicSlot& slot = m_dynamic[frameIndex];
    const auto k = static_cast<size_t>(kind);
    if (!instances.empty()) makePlanned(k);
    const uint32_t count = std::min(static_cast<uint32_t>(instances.size()), kMaxDynamicInstances - slot.used);
    slot.ranges[k] = {slot.used, count};
    slot.casters[k] = static_cast<uint32_t>(std::min<size_t>(count, shadowCasters));
    std::memcpy(static_cast<PropInstance*>(slot.buffer.mapped()) + slot.used, instances.data(),
                count * sizeof(PropInstance));
    // Bounds with room to spare: some sway, flap or ride up and down on the waves in the vertex shader.
    slot.spheres.resize(slot.used + count);
    const float radius = m_meshes[k][0].radius;
    for (uint32_t i = 0; i < count; ++i) {
        const glm::vec4& p = instances[i].positionScale;
        slot.spheres[slot.used + i] = {glm::vec3(p), radius * p.w * 1.25f + 3.0f};
    }
    slot.used += count;
}

void PropRenderer::drawKinds(VkCommandBuffer cmd, const rhi::Pipeline& pipeline, uint32_t frameIndex, VkDeviceAddress frame,
                             uint32_t cascade, glm::vec3 camera, const Frustum& frustum, bool shadow, float cascadeEnd, bool water) {
    // Every planned house has buffers of its own; all the rest is in one
    const OwnMesh* bound = nullptr;
    vkCmdBindIndexBuffer(cmd, m_indices.handle(), 0, VK_INDEX_TYPE_UINT32);
    const auto bind = [&](size_t k, VkDeviceAddress instances, bool pushed) { // false: it has no mesh yet
        const auto it = isPlanned(static_cast<PropKind>(k)) ? m_planned.find(k) : m_planned.end();
        const OwnMesh* own = it == m_planned.end() ? nullptr : &it->second;
        if (!own && isPlanned(static_cast<PropKind>(k))) return false;
        if (own != bound) vkCmdBindIndexBuffer(cmd, own ? own->indices.handle() : m_indices.handle(), 0, VK_INDEX_TYPE_UINT32);
        if (own != bound || !pushed) pipeline.push(cmd, MeshPush{frame, own ? own->vertices.address() : m_vertices.address(), instances, cascade, 0});
        bound = own;
        return true;
    };
    for (const auto& [key, chunk] : m_chunks) {
        if (!chunk.instances || !frustum.intersectsBox(chunk.min, chunk.max)) continue;
        const glm::vec3 closest = glm::clamp(camera, chunk.min, chunk.max);
        const float dist = glm::length(closest - camera) / (shadow ? 1.0f : m_magnification);
        bool pushed = false;
        for (size_t k = 0; k < kWorldKindCount; ++k) {
            const auto [first, count] = chunk.ranges[k];
            if (count == 0) continue;
            const PropDef& def = propDef(static_cast<PropKind>(k));
            if (def.water != water) continue;
            const float limit = (shadow ? def.shadowDistance : def.drawDistance) * m_drawDistance;
            if (dist > limit && !(m_cut && def.apart)) continue;
            // Small things don't cast shadows into the distant cascades.
            if (shadow && dist > cascadeEnd + 50.0f && def.shadowDistance < 200.0f) continue;
            if (!bind(k, chunk.instances.address(), pushed)) continue;
            pushed = true;
            if (def.apart) {
                for (uint32_t i = 0; i < count; ++i) {
                    const glm::vec4 sphere = chunk.spheres[chunk.firstSphere[k] + i];
                    const glm::vec3 at{sphere};
                    const float away = glm::length(at - camera) / (shadow ? 1.0f : m_magnification);
                    const bool open = m_cut && glm::length(at - m_cut->position) < 0.3f; // seen from above, in full
                    if (open && shadow) continue;
                    if ((away > limit && !open) || !frustum.intersectsBox(at - sphere.w, at + sphere.w)) continue;
                    const MeshRange& m = m_meshes[k][shadow && def.openings ? 2 : def.lod1 > 0.0f && away > def.lod1 * m_drawDistance && !open ? 1 : 0];
                    vkCmdDrawIndexed(cmd, m.indexCount, 1, m.firstIndex, m.vertexOffset, first + i);
                    ++m_drawCalls;
                    ++m_instances;
                    m_triangles += m.indexCount / 3;
                }
                continue;
            }
            // Less detail sooner when things are drawn less far.
            size_t lod = def.lod2 > 0.0f && dist > def.lod2 * m_drawDistance ? 2 : def.lod1 > 0.0f && dist > def.lod1 * m_drawDistance ? 1 : 0;
            if (shadow) lod = cascade >= 2 ? kPropLodCount - 1 : std::min<size_t>(lod + 1, kPropLodCount - 1);
            const MeshRange& m = m_meshes[k][lod];
            vkCmdDrawIndexed(cmd, m.indexCount, count, m.firstIndex, m.vertexOffset, first);
            ++m_drawCalls;
            m_instances += count;
            m_triangles += uint64_t{m.indexCount / 3} * count;
        }
    }
    // Ships, animals and what people carry: they move, so they are culled one by one, and each
    // unbroken run of visible ones is still a single draw.
    if (water) return;
    const DynamicSlot& slot = m_dynamic[frameIndex];
    bool pushed = false;
    for (size_t k = 0; k < kPropKindCount; ++k) {
        const uint32_t first = slot.ranges[k].first, count = shadow ? slot.casters[k] : slot.ranges[k].second;
        const PropDef& def = propDef(static_cast<PropKind>(k));
        if (count == 0 || (shadow && def.shadowDistance <= 0.0f)) continue;
        const float limit = (shadow ? def.shadowDistance : def.drawDistance) * m_drawDistance;
        const MeshRange& m = m_meshes[k][0];
        uint32_t run = first;
        const auto drawRun = [&](uint32_t end) {
            if (end > run) {
                if (!bind(k, slot.buffer.address(), pushed)) return;
                pushed = true;
                vkCmdDrawIndexed(cmd, m.indexCount, end - run, m.firstIndex, m.vertexOffset, run);
                ++m_drawCalls;
                m_instances += end - run;
                m_triangles += uint64_t{m.indexCount / 3} * (end - run);
            }
            run = end + 1;
        };
        for (uint32_t i = first; i < first + count; ++i) {
            const glm::vec4 s = slot.spheres[i];
            const float away = std::max(glm::length(glm::vec3(s) - camera) - s.w, 0.0f) / (shadow ? 1.0f : m_magnification);
            if (away > limit || !frustum.intersectsSphere(glm::vec3(s), s.w)) drawRun(i);
        }
        drawRun(first + count);
    }
}

void PropRenderer::draw(VkCommandBuffer cmd, uint32_t frameIndex, VkDeviceAddress frame, glm::vec3 camera,
                        const Frustum& frustum, const SceneTextures& textures) {
    m_drawCalls = 0;
    m_instances = 0;
    m_triangles = 0;
    const rhi::Pipeline& pipeline = m_cut ? m_cutPipeline : m_pipeline;
    pipeline.bind(cmd);
    rhi::PushDescriptors d;
    textures.bind(d).push(m_device, cmd, pipeline);
    drawKinds(cmd, pipeline, frameIndex, frame, 0, camera, frustum, false, 0.0f);
    // The slot is rewritten next time this frame index comes around.
    m_dynamic[frameIndex].used = 0;
}

void PropRenderer::drawWater(VkCommandBuffer cmd, uint32_t frameIndex, VkDeviceAddress frame, glm::vec3 camera, const Frustum& frustum,
                             const SceneTextures& textures, VkImageView sceneDepth, VkSampler nearest) {
    m_waterPipeline.bind(cmd);
    rhi::PushDescriptors d;
    textures.bind(d).sampled(4, sceneDepth, nearest).push(m_device, cmd, m_waterPipeline);
    drawKinds(cmd, m_waterPipeline, frameIndex, frame, 0, camera, frustum, false, 0.0f, true);
}

void PropRenderer::drawShadow(VkCommandBuffer cmd, uint32_t frameIndex, VkDeviceAddress frame, uint32_t cascade,
                              glm::vec3 camera, const Frustum& frustum, float cascadeEnd) {
    m_shadowPipeline.bind(cmd);
    if (cascade == 0) m_shadowDrawCalls = 0, m_shadowInstances = 0, m_shadowTriangles = 0;
    const uint32_t calls = m_drawCalls;
    const uint64_t instances = m_instances, triangles = m_triangles;
    drawKinds(cmd, m_shadowPipeline, frameIndex, frame, cascade, camera, frustum, true, cascadeEnd);
    // drawKinds counts into the main pass's totals: move these over
    m_shadowDrawCalls += m_drawCalls - calls, m_shadowInstances += m_instances - instances, m_shadowTriangles += m_triangles - triangles;
    m_drawCalls = calls, m_instances = instances, m_triangles = triangles;
}

void PropRenderer::gatherRooms(glm::vec3 camera, size_t maxCount, std::vector<HouseRoom>& out) const {
    out.clear();
    for (const auto& [key, chunk] : m_chunks)
        for (const HouseRoom& r : chunk.rooms)
            if (const float near = glm::length(glm::vec3(r.origin) - camera) - r.origin.w - r.heights.y - r.heights.z; near < 70.0f && !(m_cut && glm::length(glm::vec3(r.origin) - m_cut->position) < 0.3f)) {
                out.push_back(r);
                out.back().count.y = near;
            }
    std::ranges::sort(out, {}, [](const HouseRoom& r) { return r.count.y; });
    if (out.size() > maxCount) out.resize(maxCount);
}

void PropRenderer::gatherLights(glm::vec3 camera, size_t maxCount, std::vector<PointLight>& out) const {
    out = m_dynamicLights;
    for (const auto& [key, chunk] : m_chunks)
        for (const PointLight& l : chunk.lights)
            if (glm::length(l.position - camera) < 400.0f) out.push_back(l);
    if (out.size() > maxCount) {
        std::nth_element(out.begin(), out.begin() + static_cast<std::ptrdiff_t>(maxCount), out.end(),
                         [&](const PointLight& a, const PointLight& b) {
                             return glm::length(a.position - camera) < glm::length(b.position - camera);
                         });
        out.resize(maxCount);
    }
}

} // namespace ocean
