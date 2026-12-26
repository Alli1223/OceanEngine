#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/render/SceneTextures.hpp"
#include "engine/rhi/Buffer.hpp"
#include "engine/rhi/Pipeline.hpp"
#include "engine/world/WorldStreamer.hpp"

#include <glm/vec3.hpp>

#include <array>
#include <unordered_map>

namespace ocean {

struct Frustum;
namespace rhi {
class Device;
class UploadQueue;
class DeletionQueue;
} // namespace rhi

// GPU side of the streamed terrain: one vertex buffer per chunk, index buffers
// shared per level of detail; frustum-culled draws for the camera and shadows.
class TerrainRenderer : NonMovable {
public:
    TerrainRenderer(const rhi::Device& device, rhi::UploadQueue& uploads, rhi::DeletionQueue& deletions);

    void createPipelines(VkFormat colorFormat, VkFormat depthFormat, VkFormat shadowFormat);
    // Ground colours per island type. The GPU must be idle.
    void setPalettes(const std::vector<IslandType>& types);
    void setChunk(const ChunkData& chunk);
    void removeChunk(ChunkKey key);
    void clear();

    void draw(VkCommandBuffer cmd, VkDeviceAddress frame, const Frustum& frustum, const SceneTextures& textures);
    void drawShadow(VkCommandBuffer cmd, VkDeviceAddress frame, uint32_t cascade, const Frustum& frustum);

    size_t chunkCount() const { return m_chunks.size(); }
    uint32_t drawnLastFrame() const { return m_drawn; }

private:
    struct GpuChunk {
        rhi::Buffer vertices;
        int lod = 0;
        glm::vec3 min{0.0f}, max{0.0f};
    };
    const rhi::Device& m_device;
    rhi::UploadQueue& m_uploads;
    rhi::DeletionQueue& m_deletions;
    rhi::Buffer m_palettes;
    std::array<rhi::Buffer, 4> m_indices;
    std::array<uint32_t, 4> m_indexCounts{};
    std::unordered_map<ChunkKey, GpuChunk, ChunkKeyHash> m_chunks;
    rhi::Pipeline m_pipeline, m_shadowPipeline;
    uint32_t m_drawn = 0;
};

} // namespace ocean
