#include "engine/render/TerrainRenderer.hpp"

#include "engine/render/Frustum.hpp"
#include "engine/rhi/Device.hpp"
#include "engine/rhi/FrameResources.hpp"

#include <vector>

namespace ocean {

namespace {
struct TerrainPush {
    VkDeviceAddress frame, vertices;
    uint32_t cascade, pad;
    VkDeviceAddress palettes;
};

// GPU layout: shaders/terrain.frag (Palette).
struct PaletteGPU {
    glm::vec4 sand, grassDark, grassLight, forestFloor, bare, rock, seabed;
};
} // namespace

TerrainRenderer::TerrainRenderer(const rhi::Device& device, rhi::UploadQueue& uploads, rhi::DeletionQueue& deletions)
    : m_device(device), m_uploads(uploads), m_deletions(deletions) {
    // Index buffers per LOD: the grid, then skirt strips along the four edges
    // (vertex layout matches WorldStreamer::runJob).
    for (int lod = 0; lod < 4; ++lod) {
        const uint32_t n = WorldStreamer::resolutionForLod(lod);
        std::vector<uint32_t> idx;
        for (uint32_t j = 0; j + 1 < n; ++j)
            for (uint32_t i = 0; i + 1 < n; ++i) {
                const uint32_t a = j * n + i, b = a + 1, c = a + n, d = c + 1;
                idx.insert(idx.end(), {a, c, b, b, c, d});
            }
        const uint32_t skirt = n * n;
        auto strip = [&](uint32_t edgeStart, auto gridIndex, bool flip) {
            for (uint32_t k = 0; k + 1 < n; ++k) {
                const uint32_t g0 = gridIndex(k), g1 = gridIndex(k + 1);
                const uint32_t s0 = skirt + edgeStart + k, s1 = s0 + 1;
                if (flip) idx.insert(idx.end(), {g0, g1, s0, s0, g1, s1});
                else idx.insert(idx.end(), {g0, s0, g1, g1, s0, s1});
            }
        };
        strip(0, [&](uint32_t k) { return k; }, false);                     // j = 0
        strip(n, [&](uint32_t k) { return (n - 1) * n + k; }, true);        // j = n-1
        strip(2 * n, [&](uint32_t k) { return k * n; }, true);              // i = 0
        strip(3 * n, [&](uint32_t k) { return k * n + (n - 1); }, false);   // i = n-1
        m_indices[static_cast<size_t>(lod)] = rhi::Buffer(device, idx.size() * sizeof(uint32_t),
                                                          VK_BUFFER_USAGE_INDEX_BUFFER_BIT, rhi::MemoryUsage::GpuOnly,
                                                          "terrain.indices");
        m_indices[static_cast<size_t>(lod)].upload(device, idx.data(), idx.size() * sizeof(uint32_t));
        m_indexCounts[static_cast<size_t>(lod)] = static_cast<uint32_t>(idx.size());
    }
}

void TerrainRenderer::createPipelines(VkFormat colorFormat, VkFormat depthFormat, VkFormat shadowFormat) {
    m_pipeline = rhi::GraphicsPipelineBuilder()
                     .shaders("terrain.vert", "terrain.frag")
                     .layout({sizeof(TerrainPush), sceneBindings()})
                     .depth(true, true)
                     .colorAttachment(colorFormat)
                     .depthAttachment(depthFormat)
                     .build(m_device, "terrain");
    m_shadowPipeline = rhi::GraphicsPipelineBuilder()
                           .vertexOnly("terrain_shadow.vert")
                           .layout({sizeof(TerrainPush), {}})
                           .depth(true, true, VK_COMPARE_OP_LESS_OR_EQUAL)
                           .depthBias(1.5f, 2.0f)
                           .depthAttachment(shadowFormat)
                           .build(m_device, "terrainShadow");
}

void TerrainRenderer::setPalettes(const std::vector<IslandType>& types) {
    std::vector<PaletteGPU> data;
    for (const IslandType& type : types) {
        const GroundPalette& g = type.ground;
        auto v = [](glm::vec3 c) { return glm::vec4(c, 1.0f); };
        data.push_back({v(g.sand), v(g.grassDark), v(g.grassLight), v(g.forestFloor), v(g.bare), v(g.rock), v(g.seabed)});
    }
    const VkDeviceSize bytes = data.size() * sizeof(PaletteGPU);
    m_palettes = rhi::Buffer(m_device, bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, rhi::MemoryUsage::GpuOnly, "terrain.palettes");
    m_palettes.upload(m_device, data.data(), bytes);
}

void TerrainRenderer::setChunk(const ChunkData& chunk) {
    GpuChunk gpu;
    const VkDeviceSize bytes = chunk.mesh.vertices.size() * sizeof(glm::vec4);
    gpu.vertices = rhi::Buffer(m_device, bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, rhi::MemoryUsage::GpuOnly,
                               "terrain.chunk");
    m_uploads.buffer(gpu.vertices, chunk.mesh.vertices.data(), bytes);
    gpu.lod = chunk.lod;
    gpu.min = {chunk.origin.x, chunk.mesh.minHeight - 3.0f, chunk.origin.y};
    gpu.max = {chunk.origin.x + chunk.size, chunk.mesh.maxHeight, chunk.origin.y + chunk.size};
    auto it = m_chunks.find(chunk.key);
    if (it != m_chunks.end()) {
        m_deletions.push(std::move(it->second.vertices));
        it->second = std::move(gpu);
    } else {
        m_chunks.emplace(chunk.key, std::move(gpu));
    }
}

void TerrainRenderer::removeChunk(ChunkKey key) {
    auto it = m_chunks.find(key);
    if (it == m_chunks.end()) return;
    m_deletions.push(std::move(it->second.vertices));
    m_chunks.erase(it);
}

void TerrainRenderer::clear() {
    for (auto& [key, chunk] : m_chunks) m_deletions.push(std::move(chunk.vertices));
    m_chunks.clear();
}

void TerrainRenderer::draw(VkCommandBuffer cmd, VkDeviceAddress frame, const Frustum& frustum,
                           const SceneTextures& textures) {
    m_drawn = 0;
    if (m_chunks.empty()) return;
    m_pipeline.bind(cmd);
    rhi::PushDescriptors d;
    textures.bind(d).push(m_device, cmd, m_pipeline);
    int boundLod = -1;
    for (const auto& [key, chunk] : m_chunks) {
        if (!frustum.intersectsBox(chunk.min, chunk.max)) continue;
        if (chunk.lod != boundLod) {
            vkCmdBindIndexBuffer(cmd, m_indices[static_cast<size_t>(chunk.lod)].handle(), 0, VK_INDEX_TYPE_UINT32);
            boundLod = chunk.lod;
        }
        m_pipeline.push(cmd, TerrainPush{frame, chunk.vertices.address(), 0, 0, m_palettes.address()});
        vkCmdDrawIndexed(cmd, m_indexCounts[static_cast<size_t>(chunk.lod)], 1, 0, 0, 0);
        ++m_drawn;
    }
}

void TerrainRenderer::drawShadow(VkCommandBuffer cmd, VkDeviceAddress frame, uint32_t cascade, const Frustum& frustum) {
    if (m_chunks.empty()) return;
    m_shadowPipeline.bind(cmd);
    int boundLod = -1;
    for (const auto& [key, chunk] : m_chunks) {
        if (chunk.max.y < -6.0f) continue; // deep seabed never shadows anything visible
        if (!frustum.intersectsBox(chunk.min, chunk.max)) continue;
        // Coarser meshes are fine for shadows of distant cascades.
        if (chunk.lod != boundLod) {
            vkCmdBindIndexBuffer(cmd, m_indices[static_cast<size_t>(chunk.lod)].handle(), 0, VK_INDEX_TYPE_UINT32);
            boundLod = chunk.lod;
        }
        m_shadowPipeline.push(cmd, TerrainPush{frame, chunk.vertices.address(), cascade, 0, 0});
        vkCmdDrawIndexed(cmd, m_indexCounts[static_cast<size_t>(chunk.lod)], 1, 0, 0, 0);
    }
}

} // namespace ocean
