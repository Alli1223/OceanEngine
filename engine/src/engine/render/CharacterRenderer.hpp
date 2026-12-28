#pragma once

#include "engine/characters/Actor.hpp"
#include "engine/characters/Appearance.hpp"
#include "engine/core/NonCopyable.hpp"
#include "engine/render/SceneTextures.hpp"
#include "engine/rhi/Buffer.hpp"
#include "engine/rhi/FrameResources.hpp"
#include "engine/rhi/Pipeline.hpp"

#include <array>
#include <vector>

namespace ocean {

struct Frustum;

// Draws people: every part (characters/parts/) is one mesh with a few levels of detail, and is
// drawn once for everybody who wears it. The bones move it in the vertex shader.
class CharacterRenderer : NonMovable {
public:
    explicit CharacterRenderer(const rhi::Device& device);
    void createPipelines(VkFormat colorFormat, VkFormat depthFormat, VkFormat shadowFormat);
    void setMagnification(float m) { m_magnification = m; }

    // Everybody who is to be seen in the next frame
    struct Options {
        bool shadowOnly = false; // one's own body, seen from inside
        bool shadow = true;
    };
    void add(const Actor& actor, const Dressed& look, Options options) { add(actor.position(), actor.rotation(), actor.scale(), actor.skin(), look, options); }
    void add(glm::vec3 position, const glm::quat& rotation, float scale, const std::array<SkinMatrix, kJointCount>& skin, const Dressed& look, Options options);
    void add(const Actor& actor, const Dressed& look) { add(actor, look, Options{}); }

    void prepare(uint32_t frameIndex, glm::vec3 camera, const Frustum& frustum); // before drawing any of it
    void draw(VkCommandBuffer cmd, uint32_t frameIndex, VkDeviceAddress frame, const SceneTextures& textures);
    void drawShadow(VkCommandBuffer cmd, uint32_t frameIndex, VkDeviceAddress frame, uint32_t cascade);

    size_t count() const { return m_shown; }
    size_t triangles() const { return m_triangles; }

private:
    struct Body { // shaders/include/character.glsl
        glm::vec4 originScale, rotation, extra;
        std::array<glm::vec4, static_cast<size_t>(Paint::Count)> paints;
        std::array<SkinMatrix, kJointCount> joints;
    };
    struct Someone {
        Body body;
        std::vector<uint16_t> parts;
        Options options;
    };
    struct Range {
        uint32_t firstIndex = 0, indexCount = 0;
        int32_t vertexOffset = 0;
    };
    struct Call {
        uint32_t mesh, first, count;
    };
    struct Slot {
        rhi::Buffer bodies, order;
    };
    void run(VkCommandBuffer cmd, const rhi::Pipeline& pipeline, uint32_t frameIndex, VkDeviceAddress frame, uint32_t cascade, const std::vector<Call>& calls);

    const rhi::Device& m_device;
    rhi::Buffer m_vertices, m_indices;
    std::vector<Range> m_meshes; // part * kCharacterLods + lod
    std::vector<Someone> m_people;
    size_t m_used = 0, m_shown = 0, m_triangles = 0;
    std::vector<std::pair<uint32_t, uint32_t>> m_sorting; // mesh, body
    std::vector<Call> m_calls, m_nearShadows, m_farShadows;
    std::array<Slot, rhi::kFramesInFlight> m_slots;
    rhi::Pipeline m_pipeline, m_shadowPipeline;
    float m_magnification = 1.0f;
};

} // namespace ocean
