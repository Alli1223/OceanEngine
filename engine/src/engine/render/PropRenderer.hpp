#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/render/SceneTextures.hpp"
#include "engine/rhi/Buffer.hpp"
#include "engine/rhi/Pipeline.hpp"
#include "engine/world/HouseType.hpp"
#include "engine/world/Props.hpp"
#include "engine/world/WorldStreamer.hpp"

#include <glm/vec3.hpp>

#include <array>
#include <map>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace ocean {

struct Frustum;
namespace rhi {
class Device;
class UploadQueue;
class DeletionQueue;
} // namespace rhi

// Instanced rendering of everything placed in the world: vegetation and props
// (static, per streamed chunk) and animals (dynamic, rewritten every frame).
// All meshes live in one vertex/index buffer; each (chunk, kind) pair is one
// instanced draw, culled by frustum and per-kind draw distance, with coarser
// meshes for distant chunks (PropCatalog.cpp).
class PropRenderer : NonMovable {
public:
    PropRenderer(const rhi::Device& device, rhi::UploadQueue& uploads, rhi::DeletionQueue& deletions);

    void createPipelines(VkFormat colorFormat, VkFormat depthFormat, VkFormat shadowFormat, VkFormat linearDepthFormat);
    void setChunk(ChunkKey key, const ChunkScatter& scatter);
    void removeChunk(ChunkKey key);
    void clear();
    void setMagnification(float m) { m_magnification = m; } // things are drawn as if they were that much nearer
    void setDrawDistance(float scale) { m_drawDistance = scale; } // of every kind, its shadow and its finer meshes

    // Animals etc. for this frame (frame slot buffers, no upload latency).
    void setDynamic(uint32_t frameIndex, PropKind kind, std::span<const PropInstance> instances, size_t shadowCasters = ~size_t{0}); // only the first so many throw shadows

    // A house without its roof and what is above that height, for whoever furnishes it. It throws no shadow and has daylight inside.
    struct Cut {
        glm::vec3 position{0.0f};
        float yaw = 0.0f;
        glm::vec2 half{0.0f};
        float above = 0.0f;
        bool covers(glm::vec3 p) const;
    };
    void setCut(const std::optional<Cut>& cut) { m_cut = cut; }
    const std::optional<Cut>& cut() const { return m_cut; }

    void setDynamicLights(std::vector<PointLight> lights) { m_dynamicLights = std::move(lights); } // moving lamps

    void draw(VkCommandBuffer cmd, uint32_t frameIndex, VkDeviceAddress frame, glm::vec3 camera, const Frustum& frustum,
              const SceneTextures& textures);
    // Water that lies about on land, into the normals and depths of the sea.
    void drawWater(VkCommandBuffer cmd, uint32_t frameIndex, VkDeviceAddress frame, glm::vec3 camera, const Frustum& frustum,
                   const SceneTextures& textures, VkImageView sceneDepth, VkSampler nearest);
    void drawShadow(VkCommandBuffer cmd, uint32_t frameIndex, VkDeviceAddress frame, uint32_t cascade, glm::vec3 camera,
                    const Frustum& frustum, float cascadeEnd);

    // The point lights of loaded chunks nearest to the camera.
    void gatherLights(glm::vec3 camera, size_t maxCount, std::vector<PointLight>& out) const;

    // The rooms of the houses nearest to the camera.
    void gatherRooms(glm::vec3 camera, size_t maxCount, std::vector<HouseRoom>& out) const;

    size_t chunkCount() const { return m_chunks.size(); }
    uint32_t drawCallsLastFrame() const { return m_drawCalls; }
    uint64_t instancesLastFrame() const { return m_instances; }
    uint32_t shadowDrawCallsLastFrame() const { return m_shadowDrawCalls; } // all cascades
    uint64_t shadowInstancesLastFrame() const { return m_shadowInstances; }
    uint64_t trianglesLastFrame() const { return m_triangles; }
    uint64_t shadowTrianglesLastFrame() const { return m_shadowTriangles; }

private:
    struct MeshRange {
        uint32_t firstIndex = 0, indexCount = 0;
        int32_t vertexOffset = 0;
        float radius = 1.0f;
    };
    struct GpuChunk {
        rhi::Buffer instances;
        std::array<std::pair<uint32_t, uint32_t>, kWorldKindCount> ranges{}; // first, count
        glm::vec3 min{0.0f}, max{0.0f};
        std::vector<PointLight> lights;
        std::vector<HouseRoom> rooms;
        std::vector<glm::vec4> spheres; // of the kinds drawn one by one: position and radius, in the order of the instances
        std::array<uint32_t, kWorldKindCount> firstSphere{};
    };
    struct DynamicSlot {
        rhi::Buffer buffer;
        std::array<std::pair<uint32_t, uint32_t>, kPropKindCount> ranges{};
        std::array<uint32_t, kPropKindCount> casters{}; // the first so many also throw shadows
        std::vector<glm::vec4> spheres; // bounds of each instance in the buffer, for culling
        uint32_t used = 0;
    };
    void drawKinds(VkCommandBuffer cmd, const rhi::Pipeline& pipeline, uint32_t frameIndex, VkDeviceAddress frame,
                   uint32_t cascade, glm::vec3 camera, const Frustum& frustum, bool shadow, float cascadeEnd, bool water = false);

    const rhi::Device& m_device;
    rhi::UploadQueue& m_uploads;
    rhi::DeletionQueue& m_deletions;
    rhi::Buffer m_vertices, m_indices;
    std::array<std::array<MeshRange, kPropLodCount>, kPropKindCount> m_meshes{};
    std::unordered_map<ChunkKey, GpuChunk, ChunkKeyHash> m_chunks;
    std::array<DynamicSlot, rhi::kFramesInFlight> m_dynamic;
    std::vector<PointLight> m_dynamicLights;
    struct OwnMesh { // of a house that somebody has added to: made when it is first seen
        rhi::Buffer vertices, indices;
    };
    std::map<size_t, OwnMesh> m_planned;
    void makePlanned(size_t kind);
    std::optional<Cut> m_cut;
    rhi::Pipeline m_pipeline, m_cutPipeline, m_shadowPipeline, m_waterPipeline;
    float m_magnification = 1.0f;
    float m_drawDistance = 1.0f;
    uint32_t m_drawCalls = 0, m_shadowDrawCalls = 0;
    uint64_t m_instances = 0, m_shadowInstances = 0;
    uint64_t m_triangles = 0, m_shadowTriangles = 0;
};

} // namespace ocean
