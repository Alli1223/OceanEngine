#include "engine/render/WorldRenderer.hpp"

#include "engine/app/Application.hpp"
#include "engine/core/Log.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/render/Frustum.hpp"
#include "engine/rhi/Barriers.hpp"
#include "engine/rhi/Device.hpp"
#include "engine/rhi/FrameResources.hpp"
#include "engine/rhi/GpuProfiler.hpp"
#include "engine/world/ShoreMap.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/packing.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <span>
#include <vector>

namespace ocean {

namespace {

constexpr VkFormat kHdrFormat = VK_FORMAT_R16G16B16A16_SFLOAT;
constexpr VkFormat kDepthFormat = VK_FORMAT_D32_SFLOAT;
constexpr VkFormat kShadowFormat = VK_FORMAT_D32_SFLOAT;
constexpr VkFormat kLinearDepthFormat = VK_FORMAT_R32_SFLOAT;
constexpr VkFormat kThicknessFormat = VK_FORMAT_R16G16_SFLOAT;

constexpr VkExtent2D kSkyLutExtent{256, 128};
// The shore map is the one boats float on (SeaSurface): same squares of the world, same samples.
constexpr uint32_t kRegionResolution = kShoreRegionResolution;
constexpr float kRegionMargin = 40.0f; // how far the camera may leave its square before the map is regenerated
constexpr uint32_t kCausticsResolution = 256;
constexpr float kCausticsSize = 64.0f;
constexpr uint32_t kBloomLevels = 6;
constexpr uint32_t kMaxLights = 256;
constexpr size_t kMaxRooms = 32;
constexpr int kNearCells = 100, kNearWords = kMaxLights / 32 + 1; // see frame.glsl
constexpr float kNearCell = 8.0f;

// Open-ocean polar grid: ring i at radius a * (g^i - 1); ~0.06 m spacing at the
// centre growing to ~440 m at the horizon (~24 km). With less detail, fewer rings
// grow faster and reach the same horizon.
constexpr uint32_t kOceanRings = 500;
constexpr uint32_t kOceanSegments = 400;
constexpr float kOceanGrowth = 1.018f;
constexpr float kOceanRadiusScale = 3.33f;
constexpr float kRainDrops = 42'000.0f; // around the camera in a downpour
constexpr uint32_t kDrifting = 1u << 20; // rain.vert: from this instance on it is flakes, petals or ash
constexpr std::array<float, 4> kDrifts{0.0f, 26'000.0f, 1'500.0f, 2'600.0f}; // of each kind of Air, at most
constexpr uint32_t kSprayDroplets = 260'000; // candidates; only those on a breaking crest are visible

// Mirror of shaders/include/frame.glsl.
struct FrameDataGPU {
    glm::mat4 view, proj, viewProj, invView, invProj, invViewProj;
    glm::mat4 shadowMatrices[kShadowCascades];
    glm::vec4 cascadeSplits, cascadeTexel, shadowParams, cameraPos, lightDir, lightColor, sunDir, sunColor, moonDir,
        moonColor, resolution, projParams, fogParams, fogParams2, wind, waterAbsorption, waterScatter, fluidParams,
        simRegionMin, simRegionMax, oceanParams, regionInfo, causticsInfo, surfParams;
    glm::vec4 splashes[4];
    glm::vec4 spouts[8];
    glm::vec4 seaHere;
    glm::vec4 weatherEverywhere, weatherHere, weatherSea, lightning;
    glm::vec4 style, air;
    glm::uvec4 counts;
    VkDeviceAddress lights, waves, ambient, hulls, weather;
    glm::vec2 rainDrift;
    VkDeviceAddress rooms;
    uint32_t roomCount, roomPad;
    VkDeviceAddress near;
    glm::vec2 nearOrigin;
    glm::vec4 cut, cutFrame;
};
static_assert(sizeof(FrameDataGPU) == 10 * 64 + 43 * 16 + 16 + 80 + 32);

// One bit for every lamp and room in each cell of the ground it reaches.
void fillNearGrid(std::vector<uint32_t>& grid, glm::vec2 origin, std::span<const PointLight> lights, std::span<const HouseRoom> rooms) {
    grid.assign(static_cast<size_t>(kNearCells * kNearCells * kNearWords), 0u);
    auto mark = [&](glm::vec2 centre, float reach, size_t word, uint32_t bit) {
        const glm::ivec2 lo = glm::max(glm::ivec2(glm::floor((centre - reach - origin) / kNearCell)), 0), hi = glm::min(glm::ivec2(glm::floor((centre + reach - origin) / kNearCell)), kNearCells - 1);
        for (int z = lo.y; z <= hi.y; ++z)
            for (int x = lo.x; x <= hi.x; ++x) {
                const glm::vec2 corner = origin + glm::vec2(x, z) * kNearCell, d = centre - glm::clamp(centre, corner, corner + kNearCell);
                if (glm::dot(d, d) <= reach * reach) grid[static_cast<size_t>((z * kNearCells + x) * kNearWords) + word] |= bit;
            }
    };
    for (size_t i = 0; i < lights.size(); ++i) mark({lights[i].position.x, lights[i].position.z}, lights[i].radius, i / 32, 1u << (i % 32));
    for (size_t i = 0; i < rooms.size(); ++i) mark({rooms[i].origin.x, rooms[i].origin.z}, rooms[i].origin.w, kNearWords - 1, 1u << i);
}

struct FramePush {
    VkDeviceAddress frame;
};
struct SkyLutPush {
    VkDeviceAddress frame, pad;
    glm::vec4 sunIrradiance, moonIrradiance;
};
struct SkyAmbientPush {
    VkDeviceAddress frame, ambient;
};
struct OceanPush {
    VkDeviceAddress frame;
    uint32_t rings, segments;
    float radiusScale, growth;
    glm::vec2 center;
};
struct SpritePush {
    VkDeviceAddress frame, positions, velocities;
    uint32_t mode, pad;
};
struct SmoothPush {
    VkDeviceAddress frame;
    glm::ivec2 direction;
    float worldRadius;
    float depthFalloff;
    int32_t maxRadius;
    int32_t pad;
};
struct SplatPush {
    VkDeviceAddress positions, state;
    glm::vec4 region;
};
struct CausticsSurfacePush {
    VkDeviceAddress frame, pad;
    glm::vec4 region, fluid;
};
struct CausticsPush {
    VkDeviceAddress frame, pad;
    glm::vec4 region;
};
struct BloomDownPush {
    glm::vec2 srcTexel;
    float threshold, knee;
};
struct BloomUpPush {
    glm::vec2 coarseTexel;
    float radius, pad;
};
struct TonemapPush {
    VkDeviceAddress frame;
    float bloomStrength, vignette;
    float sharpen, pad;
};

constexpr rhi::ImageState kTransferDstGeneral{VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                              VK_IMAGE_LAYOUT_GENERAL};
constexpr rhi::ImageState kShadowRead{VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                                      VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
constexpr rhi::ImageState kAnyShaderRead{VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                                             VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT,
                                         VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};

VkRenderingAttachmentInfo colorAttachment(VkImageView view, VkAttachmentLoadOp load, VkClearColorValue clear = {}) {
    VkRenderingAttachmentInfo a{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    a.imageView = view;
    a.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    a.loadOp = load;
    a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    a.clearValue.color = clear;
    return a;
}

VkRenderingAttachmentInfo depthAttachment(VkImageView view, float clear = 0.0f) {
    VkRenderingAttachmentInfo a{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    a.imageView = view;
    a.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    a.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    a.clearValue.depthStencil = {clear, 0}; // reverse-Z: 0 is infinitely far
    return a;
}

void beginRendering(VkCommandBuffer cmd, VkExtent2D extent, std::span<const VkRenderingAttachmentInfo> colors,
                    const VkRenderingAttachmentInfo* depth) {
    VkRenderingInfo info{VK_STRUCTURE_TYPE_RENDERING_INFO};
    info.renderArea = {{0, 0}, extent};
    info.layerCount = 1;
    info.colorAttachmentCount = static_cast<uint32_t>(colors.size());
    info.pColorAttachments = colors.data();
    info.pDepthAttachment = depth;
    vkCmdBeginRendering(cmd, &info);
}

// Lamps in houses are told which room they are in; those whose room is not among the nearest go out.
void assignRooms(std::vector<PointLight>& lights, const std::vector<HouseRoom>& rooms) {
    std::erase_if(lights, [&](PointLight& l) {
        if (l.indoor < 1.5f) return false;
        for (size_t i = 0; i < rooms.size(); ++i) {
            const HouseRoom& r = rooms[i];
            const glm::vec3 d = l.position - glm::vec3(r.origin);
            const glm::vec2 q{r.frame.x * d.x - r.frame.y * d.z, r.frame.y * d.x + r.frame.x * d.z};
            if (std::abs(q.x) > r.frame.z || std::abs(q.y) > r.frame.w || d.y < r.heights.x || d.y > r.heights.y + r.heights.z) continue;
            l.indoor = static_cast<float>(i) + 2.0f;
            return false;
        }
        return true;
    });
}

uint32_t groups(uint32_t size, uint32_t local) { return (size + local - 1) / local; }

} // namespace

void applyQuality(RenderSettings& s, GraphicsQuality quality) {
    const RenderSettings full;
    switch (quality) {
    case GraphicsQuality::Low:
        s.shadowResolution = 1024;
        s.softShadows = false;
        s.shadowDistance = 140.0f; // about the same detail per metre as the full picture
        s.fogSteps = 14;
        s.oceanDetail = 0.5f;
        s.sprayAmount = 0.35f;
        s.drawDistance = 0.6f;
        s.maxPointLights = 32;
        s.smoothingIterations = 1;
        break;
    case GraphicsQuality::Medium:
        s.shadowResolution = 1536;
        s.softShadows = true;
        s.shadowDistance = 190.0f;
        s.fogSteps = 22;
        s.oceanDetail = 0.7f;
        s.sprayAmount = 0.6f;
        s.drawDistance = 0.8f;
        s.maxPointLights = 96;
        s.smoothingIterations = 2;
        break;
    case GraphicsQuality::High:
        s.shadowResolution = full.shadowResolution;
        s.softShadows = full.softShadows;
        s.shadowDistance = full.shadowDistance;
        s.fogSteps = full.fogSteps;
        s.oceanDetail = full.oceanDetail;
        s.sprayAmount = full.sprayAmount;
        s.drawDistance = full.drawDistance;
        s.maxPointLights = full.maxPointLights;
        s.smoothingIterations = full.smoothingIterations;
        break;
    }
}

WorldRenderer::WorldRenderer(const rhi::Device& device, rhi::UploadQueue& uploads, rhi::DeletionQueue& deletions,
                             JobSystem& jobs, VkFormat swapchainFormat)
    : m_device(device), m_uploads(uploads), m_deletions(deletions), m_swapchainFormat(swapchainFormat),
      m_samplers(device) {
    m_terrain = std::make_unique<TerrainRenderer>(device, uploads, deletions);
    m_props = std::make_unique<PropRenderer>(device, uploads, deletions);
    m_characters = std::make_unique<CharacterRenderer>(device);
    m_regionJob = std::make_unique<AsyncHeightfield>(jobs);

    for (auto& buffer : m_frameData)
        buffer = rhi::Buffer(device, sizeof(FrameDataGPU), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                             rhi::MemoryUsage::CpuToGpu, "frameData");
    for (auto& buffer : m_weather)
        buffer = rhi::Buffer(device, kMaxWeatherSystems * sizeof(WeatherSystem), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, rhi::MemoryUsage::CpuToGpu, "weather");
    for (auto& buffer : m_rooms)
        buffer = rhi::Buffer(device, kMaxRooms * sizeof(HouseRoom), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, rhi::MemoryUsage::CpuToGpu, "rooms");
    for (auto& buffer : m_near)
        buffer = rhi::Buffer(device, static_cast<size_t>(kNearCells * kNearCells * kNearWords) * sizeof(uint32_t), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, rhi::MemoryUsage::CpuToGpu, "nearGrid");
    for (auto& buffer : m_hulls)
        buffer = rhi::Buffer(device, kMaxHulls * sizeof(HullWater), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, rhi::MemoryUsage::CpuToGpu, "hulls");
    for (auto& buffer : m_lights)
        buffer = rhi::Buffer(device, kMaxLights * sizeof(PointLight), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                             rhi::MemoryUsage::CpuToGpu, "pointLights");
    m_ambient = rhi::Buffer(device, 64, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, rhi::MemoryUsage::GpuOnly, "ambient");

    const auto sampled = VK_IMAGE_USAGE_SAMPLED_BIT;
    const auto storage = VK_IMAGE_USAGE_STORAGE_BIT;
    m_skyLut = rhi::Image(device, {kSkyLutExtent, kHdrFormat, sampled | storage, "skyLut"});
    m_regionMap = rhi::Image(device, {{kRegionResolution, kRegionResolution},
                                      VK_FORMAT_R16G16B16A16_SFLOAT,
                                      sampled | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                                      "regionMap"});
    {
        // Valid contents before the first height map arrives (regionInfo.w = 0 keeps it unused).
        const std::vector<uint64_t> deep(size_t{kRegionResolution} * kRegionResolution,
                                         glm::packHalf4x16({-30.0f, 1000.0f, 1.0f, 0.0f}));
        m_uploads.image(m_regionMap, deep.data(), deep.size() * sizeof(uint64_t));
    }
    const VkExtent2D causticsExtent{kCausticsResolution, kCausticsResolution};
    m_causticsSplat = rhi::Image(device, {causticsExtent, VK_FORMAT_R32_UINT,
                                          storage | VK_IMAGE_USAGE_TRANSFER_DST_BIT, "caustics.splat"});
    m_causticsSurface = rhi::Image(device, {causticsExtent, VK_FORMAT_R32_SFLOAT, storage | sampled, "caustics.surface"});
    m_caustics = rhi::Image(device, {causticsExtent, VK_FORMAT_R32_SFLOAT, storage | sampled, "caustics"});

    updateTargets(); // the shadow map and the ocean grid; the screen-sized images come with resize()
    createPipelines();
}

WorldRenderer::~WorldRenderer() { m_regionJob->wait(); }

void WorldRenderer::buildOceanGrid(uint32_t rings, uint32_t segments) {
    // Indices only: the vertices come from gl_VertexIndex.
    std::vector<uint32_t> indices;
    indices.reserve(size_t{rings} * segments * 6);
    const uint32_t stride = segments + 1;
    for (uint32_t r = 0; r < rings; ++r)
        for (uint32_t s = 0; s < segments; ++s) {
            const uint32_t a = r * stride + s, b = a + 1, c = a + stride, d = c + 1;
            indices.insert(indices.end(), {a, c, b, b, c, d});
        }
    m_oceanIndices = rhi::Buffer(m_device, indices.size() * sizeof(uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                                 rhi::MemoryUsage::GpuOnly, "ocean.indices");
    m_oceanIndices.upload(m_device, indices.data(), m_oceanIndices.size());
    m_oceanIndexCount = static_cast<uint32_t>(indices.size());
    m_oceanRings = rings;
    m_oceanSegments = segments;
    // Same outer radius as the full grid: growth^rings stays the same.
    m_oceanGrowth = std::pow(kOceanGrowth, static_cast<float>(kOceanRings) / static_cast<float>(rings));
}

void WorldRenderer::updateTargets() {
    const RenderSettings& s = m_settings;
    const float scale = std::clamp(s.renderScale, 0.25f, 1.0f);
    const VkExtent2D extent{std::max(1u, static_cast<uint32_t>(std::lround(static_cast<float>(m_outputExtent.width) * scale))),
                            std::max(1u, static_cast<uint32_t>(std::lround(static_cast<float>(m_outputExtent.height) * scale)))};
    const uint32_t shadow = std::clamp(s.shadowResolution, 256u, 4096u);
    const float detail = std::clamp(s.oceanDetail, 0.25f, 1.0f);
    const auto rings = static_cast<uint32_t>(std::lround(kOceanRings * detail)), segments = static_cast<uint32_t>(std::lround(kOceanSegments * detail));

    const bool screen = m_outputExtent.width > 0 && (extent.width != m_extent.width || extent.height != m_extent.height);
    const bool shadows = shadow != m_shadowResolution, ocean = rings != m_oceanRings || segments != m_oceanSegments;
    if (!screen && !shadows && !ocean) return;
    // Rare (the window or the settings changed): let the frames in flight finish with the old ones.
    m_device.waitIdle();
    if (screen) createScreenTargets(extent);
    if (shadows) {
        m_shadowResolution = shadow;
        m_shadowMap = rhi::Image(m_device, {{shadow, shadow},
                                            kShadowFormat,
                                            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                                            "shadowMap",
                                            kShadowCascades});
    }
    if (ocean) buildOceanGrid(rings, segments);
}

void WorldRenderer::createPipelines() {
    using rhi::BlendMode;
    using rhi::GraphicsPipelineBuilder;
    using rhi::createComputePipeline;
    constexpr auto kSampled = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    constexpr auto kStorage = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    const rhi::PipelineLayoutDesc spriteLayout{sizeof(SpritePush), {kSampled}};

    m_pipelines.skyLut = createComputePipeline(m_device, "sky_lut.comp", {sizeof(SkyLutPush), {kStorage}});
    m_pipelines.skyAmbient = createComputePipeline(m_device, "sky_ambient.comp", {sizeof(SkyAmbientPush), {kSampled}});
    m_pipelines.sky = GraphicsPipelineBuilder()
                          .shaders("fullscreen.vert", "sky.frag")
                          .layout({sizeof(FramePush), sceneBindings()})
                          .colorAttachment(kHdrFormat)
                          .depthAttachment(kDepthFormat)
                          .build(m_device, "sky");
    m_pipelines.ocean = GraphicsPipelineBuilder()
                            .shaders("ocean.vert", "ocean.frag")
                            .layout({sizeof(OceanPush), sceneBindings({kSampled})})
                            .depth(true, true)
                            .colorAttachment(kHdrFormat)
                            .colorAttachment(kLinearDepthFormat)
                            .depthAttachment(kDepthFormat)
                            .build(m_device, "ocean");
    m_pipelines.particleDebug = GraphicsPipelineBuilder()
                                    .shaders("fluid_sprite.vert", "particle_debug.frag")
                                    .layout(spriteLayout)
                                    .topology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP)
                                    .depth(true, true)
                                    .colorAttachment(kHdrFormat)
                                    .depthAttachment(kDepthFormat)
                                    .build(m_device, "particleDebug");
    m_pipelines.fluidThickness = GraphicsPipelineBuilder()
                                     .shaders("fluid_sprite.vert", "fluid_thickness.frag")
                                     .layout(spriteLayout)
                                     .topology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP)
                                     .colorAttachment(kThicknessFormat, BlendMode::Additive)
                                     .build(m_device, "fluidThickness");
    m_pipelines.spray = GraphicsPipelineBuilder()
                            .shaders("spray.vert", "spray.frag")
                            .layout({sizeof(FramePush), sceneBindings({kSampled, kSampled})})
                            .topology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP)
                            .colorAttachment(kThicknessFormat, BlendMode::Additive)
                            .build(m_device, "spray");
    m_pipelines.rain = GraphicsPipelineBuilder()
                           .shaders("rain.vert", "rain.frag")
                           .layout({sizeof(FramePush), sceneBindings({kSampled, kSampled})})
                           .topology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP)
                           .colorAttachment(kHdrFormat, BlendMode::Alpha)
                           .build(m_device, "rain");
    m_pipelines.fluidDepth = GraphicsPipelineBuilder()
                                 .shaders("fluid_sprite.vert", "fluid_depth.frag")
                                 .layout(spriteLayout)
                                 .topology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP)
                                 .depth(true, true)
                                 .colorAttachment(kLinearDepthFormat)
                                 .depthAttachment(kDepthFormat)
                                 .build(m_device, "fluidDepth");
    m_pipelines.smooth = createComputePipeline(m_device, "fluid_smooth.comp", {sizeof(SmoothPush), {kStorage, kStorage}});
    m_pipelines.causticsSplat =
        createComputePipeline(m_device, "caustics_splat.comp", {sizeof(SplatPush), {kStorage}});
    m_pipelines.causticsSurface = createComputePipeline(
        m_device, "caustics_surface.comp", {sizeof(CausticsSurfacePush), sceneBindings({kStorage, kStorage})});
    m_pipelines.caustics =
        createComputePipeline(m_device, "caustics.comp", {sizeof(CausticsPush), sceneBindings({kSampled, kStorage})});
    m_pipelines.fog = createComputePipeline(
        m_device, "fog.comp", {sizeof(FramePush), sceneBindings({kSampled, kSampled, kSampled, kStorage, kStorage})});
    m_pipelines.composite =
        GraphicsPipelineBuilder()
            .shaders("fullscreen.vert", "composite.frag")
            .layout({sizeof(FramePush),
                     sceneBindings({kSampled, kSampled, kSampled, kSampled, kSampled, kSampled, kSampled, kSampled})})
            .colorAttachment(kHdrFormat)
            .build(m_device, "composite");
    m_pipelines.bloomDown =
        createComputePipeline(m_device, "bloom_down.comp", {sizeof(BloomDownPush), {kSampled, kStorage}});
    m_pipelines.bloomUp =
        createComputePipeline(m_device, "bloom_up.comp", {sizeof(BloomUpPush), {kSampled, kSampled, kStorage}});
    m_pipelines.tonemap = GraphicsPipelineBuilder()
                              .shaders("fullscreen.vert", "tonemap.frag")
                              .layout({sizeof(TonemapPush), {kSampled, kSampled}})
                              .colorAttachment(m_swapchainFormat)
                              .build(m_device, "tonemap");
    m_terrain->createPipelines(kHdrFormat, kDepthFormat, kShadowFormat);
    m_props->createPipelines(kHdrFormat, kDepthFormat, kShadowFormat, kLinearDepthFormat);
    m_characters->createPipelines(kHdrFormat, kDepthFormat, kShadowFormat);
}

void WorldRenderer::resize(VkExtent2D extent) {
    m_outputExtent = extent;
    updateTargets();
}

void WorldRenderer::createScreenTargets(VkExtent2D extent) {
    m_extent = extent;
    const auto sampled = VK_IMAGE_USAGE_SAMPLED_BIT;
    const auto color = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    const auto storage = VK_IMAGE_USAGE_STORAGE_BIT;
    const auto depth = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    m_sceneColor = rhi::Image(m_device, {extent, kHdrFormat, color | sampled, "sceneColor"});
    m_sceneDepth = rhi::Image(m_device, {extent, kDepthFormat, depth | sampled, "sceneDepth"});
    m_auxDepth = rhi::Image(m_device, {extent, kDepthFormat, depth, "auxDepth"});
    m_oceanNormal = rhi::Image(m_device, {extent, kHdrFormat, color | sampled, "oceanNormal"});
    m_oceanDepth = rhi::Image(m_device, {extent, kLinearDepthFormat, color | sampled, "oceanDepth"});
    m_fluidThickness = rhi::Image(m_device, {extent, kThicknessFormat, color | sampled, "fluidThickness"});
    for (auto& image : m_fluidDepth)
        image = rhi::Image(m_device, {extent, kLinearDepthFormat, color | storage | sampled, "fluidDepth"});
    m_hdr = rhi::Image(m_device, {extent, kHdrFormat, color | sampled, "hdr"});

    const VkExtent2D half{std::max(1u, extent.width / 2), std::max(1u, extent.height / 2)};
    m_fog = rhi::Image(m_device, {half, kHdrFormat, storage | sampled, "fog"});
    m_fogDepth = rhi::Image(m_device, {half, kLinearDepthFormat, storage | sampled, "fogDepth"});

    m_bloomDown.clear();
    m_bloomUp.clear();
    VkExtent2D e = half;
    for (uint32_t i = 0; i < kBloomLevels; ++i) {
        m_bloomDown.emplace_back(m_device, rhi::ImageDesc{e, kHdrFormat, storage | sampled, "bloomDown"});
        if (i + 1 < kBloomLevels) m_bloomUp.emplace_back(m_device, rhi::ImageDesc{e, kHdrFormat, storage | sampled, "bloomUp"});
        e = {std::max(1u, e.width / 2), std::max(1u, e.height / 2)};
    }
}

void WorldRenderer::setWorld(std::shared_ptr<const WorldGenerator> world) {
    m_regionJob->discard();
    m_world = std::move(world);
    m_editsSeen = 0, m_dug.reset();
    m_regionInfo.w = 0.0f;
}

SceneTextures WorldRenderer::sceneTextures() const {
    SceneTextures t;
    t.shadowMap = m_shadowMap.view();
    t.skyLut = m_skyLut.view();
    t.regionMap = m_regionMap.view();
    t.caustics = m_caustics.view();
    t.shadowSampler = m_samplers.shadowCompare();
    t.linearClamp = m_samplers.linearClamp();
    t.linearRepeat = m_samplers.linearRepeat();
    return t;
}

void WorldRenderer::setViewport(VkCommandBuffer cmd, VkExtent2D extent) const {
    const VkViewport viewport{0.0f, 0.0f, static_cast<float>(extent.width), static_cast<float>(extent.height), 0.0f, 1.0f};
    const VkRect2D scissor{{0, 0}, extent};
    vkCmdSetViewport(cmd, 0, 1, &viewport);
    vkCmdSetScissor(cmd, 0, 1, &scissor);
}

void WorldRenderer::updateRegionMap(glm::vec3 camera) {
    if (!m_world) return;
    if (auto hf = m_regionJob->take()) {
        m_uploads.image(m_regionMap, m_pendingShoreMap->data(), m_pendingShoreMap->size() * sizeof(uint64_t));
        m_pendingShoreMap.reset();
        m_regionInfo = m_pendingRegionInfo;
    }
    const float size = kShoreRegionSize;
    const glm::vec2 position{camera.x, camera.z};
    const glm::vec2 offset = glm::abs(position - (glm::vec2(m_regionInfo) + 0.5f * kShoreRegionSpacing * static_cast<float>(kRegionResolution)));
    for (const WorldEdits::Change& c : m_world->edits().changes(m_editsSeen))
        if (c.land && c.touches(glm::vec2(m_regionInfo), glm::vec2(m_regionInfo) + size)) m_dug = std::chrono::steady_clock::now();
    const bool dug = m_dug && std::chrono::steady_clock::now() - *m_dug > kDigPause;
    const bool needed = m_regionInfo.w < 0.5f || dug || std::max(offset.x, offset.y) > 0.5f * kShoreRegionCell + kRegionMargin;
    if (needed && !m_regionJob->busy() && !m_regionJob->ready()) {
        m_dug.reset();
        const glm::vec2 origin = shoreRegionOrigin(shoreRegionCell(position));
        m_pendingRegionInfo = {origin.x, origin.y, size, 1.0f};
        m_pendingShoreMap = std::make_shared<std::vector<uint64_t>>();
        m_regionJob->request(m_world, origin, size, kRegionResolution, 16,
                             [map = m_pendingShoreMap, seaLevel = m_world->seaLevel()](const Heightfield& hf) {
                                 *map = buildShoreMap(hf, seaLevel);
                             });
    }
}

void WorldRenderer::updateFrameData(const FrameContext& frame, const WorldView& view, const Environment& env,
                                    const WaterState& water) {
    const RenderSettings& s = m_settings;
    const SkyState& sky = env.sky;
    m_particleRadius = water.fluid.spacing * s.particleRadiusScale;

    // Fog banks drift with the wind; gusts travel across the vegetation.
    m_fogOffset -= env.windDirection * (env.windStrength * 1.6f * s.fogSpeed * view.deltaTime);
    m_gustPhase += view.deltaTime * 0.5f;

    const glm::mat4 invView = glm::inverse(view.view);
    m_cascades = fitShadowCascades(invView, view.fovY, view.aspect, view.nearPlane, s.shadowDistance, sky.lightDirection,
                                   m_shadowResolution);

    // Point lights nearest to the camera.
    m_props->gatherLights(view.cameraPosition, std::min<size_t>(static_cast<size_t>(s.maxPointLights), kMaxLights),
                          m_lightScratch);
    m_props->gatherRooms(view.cameraPosition, kMaxRooms, m_roomScratch);
    if (!m_roomScratch.empty()) std::memcpy(m_rooms[frame.frameIndex].mapped(), m_roomScratch.data(), m_roomScratch.size() * sizeof(HouseRoom));
    if (const auto& cut = m_props->cut()) // the house without a roof is no room now: its lamps stand in the open, those above are gone
        for (PointLight& l : m_lightScratch)
            if (l.indoor > 1.5f && cut->covers(l.position)) l.indoor = 0.0f;
    assignRooms(m_lightScratch, m_roomScratch);
    // Lamps switch off by day: don't make every lit pixel loop over dark lights.
    std::erase_if(m_lightScratch, [&](const PointLight& l) { return l.dayFactor + sky.lampFactor < 0.02f; });
    m_lightCount = static_cast<uint32_t>(m_lightScratch.size());
    if (m_lightCount > 0)
        std::memcpy(m_lights[frame.frameIndex].mapped(), m_lightScratch.data(), m_lightCount * sizeof(PointLight));

    const glm::vec2 nearOrigin = glm::floor(glm::vec2(view.cameraPosition.x, view.cameraPosition.z) / kNearCell) * kNearCell - 0.5f * kNearCell * static_cast<float>(kNearCells);
    fillNearGrid(m_nearScratch, nearOrigin, m_lightScratch, m_roomScratch);
    std::memcpy(m_near[frame.frameIndex].mapped(), m_nearScratch.data(), m_nearScratch.size() * sizeof(uint32_t));

    FrameDataGPU d{};
    d.near = m_near[frame.frameIndex].address();
    d.nearOrigin = nearOrigin;
    if (const auto& cut = m_props->cut()) d.cut = {cut->position.x, cut->position.z, cut->above, 0.0f}, d.cutFrame = {std::cos(cut->yaw), std::sin(cut->yaw), cut->half};
    d.view = view.view;
    d.proj = view.projection;
    d.viewProj = view.projection * view.view;
    d.invView = invView;
    d.invProj = glm::inverse(view.projection);
    d.invViewProj = glm::inverse(d.viewProj);
    for (int c = 0; c < kShadowCascades; ++c) d.shadowMatrices[c] = m_cascades.viewProj[static_cast<size_t>(c)];
    d.cascadeSplits = m_cascades.splits;
    d.cascadeTexel = m_cascades.texelWorld;
    d.shadowParams = {1.0f / static_cast<float>(m_shadowResolution), s.shadowStrength, s.shadowDistance, s.softShadows ? 1.0f : 0.0f};
    d.cameraPos = glm::vec4(view.cameraPosition, view.time);
    const bool sunIsLight = sky.lightDirection == sky.sunDirection;
    d.lightDir = glm::vec4(sky.lightDirection, sunIsLight ? 1.0f : 0.0f);
    d.lightColor = glm::vec4(sky.lightRadiance, sky.nightFactor);
    d.sunDir = glm::vec4(sky.sunDirection, sky.starVisibility);
    d.sunColor = glm::vec4(sky.sunRadiance, sky.moonPhase);
    d.moonDir = glm::vec4(sky.moonDirection, sky.lampFactor);
    d.moonColor = glm::vec4(sky.moonRadiance, sky.mistFactor);
    const auto w = static_cast<float>(m_extent.width), h = static_cast<float>(m_extent.height);
    d.resolution = {w, h, 1.0f / w, 1.0f / h};
    d.projParams = {view.nearPlane, view.projection[0][0], view.projection[1][1], sky.exposure};
    const float mist = sky.mistFactor;
    // Fog banks are thin by day and roll in at night and around dawn.
    const float bankFactor = env.fogBanks * std::min(0.12f + 0.55f * sky.nightFactor + 1.6f * mist, 2.0f);
    d.fogParams = {s.hazeDensity * (1.0f + 2.0f * mist), s.hazeFalloff, water.seaLevel, s.fogBankDensity * bankFactor};
    d.fogParams2 = {m_fogOffset.x, m_fogOffset.y, s.fogBankHeight * (1.0f + 0.5f * mist), s.fogBankScale};
    d.wind = {env.windDirection.x, env.windDirection.y, env.windStrength, m_gustPhase};
    d.waterAbsorption = glm::vec4(s.waterAbsorption, s.thicknessScale);
    d.waterScatter = glm::vec4(s.waterScatter, s.refraction);
    d.style = {s.cartoon, s.outlines, s.cartoonSaturation, static_cast<float>(std::clamp(s.fogSteps, 4, 64))};
    d.fluidParams = {m_particleRadius, s.foamIntensity, s.sprayDensity, static_cast<float>(s.debugView)};

    // The particle water is shown inside the domain minus a margin (its walls and
    // the relaxation zone), cross-faded into the analytic ocean over a band.
    const bool fluid = water.fluidActive && water.fluid.active();
    const float inset = 1.5f;
    d.simRegionMin = {water.domainMin.x + inset, fluid ? 1.0f : 0.0f, water.domainMin.z + inset, s.simBlendBand};
    // yw: how far the patches of rough and calm sea have drifted (as in SeaSurface::rest).
    const glm::dvec2 drift = glm::dvec2(env.windDirection) * (water.time * 2.0 * 0.006);
    d.simRegionMax = {water.domainMax.x - inset, static_cast<float>(drift.x), water.domainMax.z - inset, static_cast<float>(drift.y)};
    d.oceanParams = {water.waveTimeOffset, static_cast<float>(water.waveCount), s.whitecaps, s.skyIntensity};
    d.regionInfo = m_regionInfo;
    d.causticsInfo = {m_causticsOrigin.x, m_causticsOrigin.y, kCausticsSize, s.caustics ? s.causticsIntensity : 0.0f};
    // Wrapped so the shader keeps sub-millisecond precision; whole periods index individual waves.
    d.surfParams = {water.surfPeriod, water.surfHeight, s.spray,
                    static_cast<float>(std::fmod(water.time / static_cast<double>(water.surfPeriod), 512.0))};
    for (size_t i = 0; i < water.splashes.size(); ++i) d.splashes[i] = water.splashes[i];
    for (size_t i = 0; i < water.spouts.size(); ++i) d.spouts[i] = water.spouts[i];
    d.seaHere = glm::vec4(water.seaHere, 0.0f);
    const WeatherAmounts here = env.weather.at({view.cameraPosition.x, view.cameraPosition.z});
    const size_t systems = std::min(env.weather.systems.size(), kMaxWeatherSystems);
    if (systems > 0) std::memcpy(m_weather[frame.frameIndex].mapped(), env.weather.systems.data(), systems * sizeof(WeatherSystem));
    d.weather = m_weather[frame.frameIndex].address();
    d.weatherEverywhere = env.weather.everywhere;
    d.weatherHere = here;
    d.weatherHere.z *= 1.0f - env.snow; // it falls as snow
    d.weatherSea = {water.compression.x, water.compression.y, water.choppiness, env.windSpeed};
    if (env.lightning.age >= 0.0f) { // a stroke, then a few weaker ones down the same channel
        const float t = env.lightning.age, flicker = std::max(0.0f, std::sin(t * 38.0f + env.lightning.seed * 6.0f));
        d.lightning = {env.lightning.position.x, env.lightning.position.y, std::exp(-t * 9.0f) + 0.6f * flicker * std::exp(-t * 4.5f), env.lightning.seed};
    }
    m_rain = d.weatherHere.z;
    const bool snowing = env.snow > 0.0f;
    const float inAir = std::clamp(snowing ? env.drift * 0.30f + env.snow * here.z : env.drift * (1.0f - here.z), 0.0f, 1.0f);
    d.air = {static_cast<float>(env.air), inAir, env.aurora, env.snow};
    m_drifting = static_cast<uint32_t>(kDrifts[static_cast<size_t>(env.air)] * inAir);
    constexpr float kRainBox = 34.0f; // rain.vert
    m_rainDrift = glm::mod(m_rainDrift + env.windDirection * (0.55f * env.windSpeed * view.deltaTime), kRainBox);
    d.rainDrift = m_rainDrift;
    const size_t hulls = std::min(water.hulls.size(), kMaxHulls);
    if (hulls > 0) std::memcpy(m_hulls[frame.frameIndex].mapped(), water.hulls.data(), hulls * sizeof(HullWater));
    d.rooms = m_rooms[frame.frameIndex].address();
    d.roomCount = static_cast<uint32_t>(m_roomScratch.size());
    d.hulls = m_hulls[frame.frameIndex].address();
    d.counts = {m_lightCount, m_frameNumber, static_cast<uint32_t>(hulls), static_cast<uint32_t>(systems)};
    d.lights = m_lights[frame.frameIndex].address();
    d.waves = water.waves;
    d.ambient = m_ambient.address();

    rhi::Buffer& buffer = m_frameData[frame.frameIndex];
    std::memcpy(buffer.mapped(), &d, sizeof(d));
    m_currentFrameData = buffer.address();
}

void WorldRenderer::render(const FrameContext& frame, rhi::GpuProfiler& profiler, const WorldView& view,
                           const Environment& env, const WaterState& water) {
    VkCommandBuffer cmd = frame.cmd;
    ++m_frameNumber;
    updateTargets();
    m_props->setDrawDistance(m_settings.drawDistance);
    const float texel = kCausticsSize / kCausticsResolution;
    m_causticsOrigin =
        glm::floor(glm::vec2(view.cameraPosition.x, view.cameraPosition.z) / texel) * texel - 0.5f * kCausticsSize;
    updateRegionMap(view.cameraPosition);
    updateFrameData(frame, view, env, water);

    // Particle data from the simulation is read by the vertex and compute shaders below.
    rhi::memoryBarrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                       VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT |
                           VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT,
                       VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT);
    {
        rhi::GpuScope scope(profiler, m_device, cmd, "Atmosphere");
        atmospherePass(cmd, env);
    }
    {
        rhi::GpuScope scope(profiler, m_device, cmd, "Caustics");
        causticsPass(cmd, water);
    }
    {
        rhi::GpuScope scope(profiler, m_device, cmd, "Shadows");
        shadowPass(cmd, frame, view);
    }
    {
        rhi::GpuScope scope(profiler, m_device, cmd, "Scene");
        scenePass(cmd, frame, view, water);
    }
    {
        rhi::GpuScope scope(profiler, m_device, cmd, "Ocean");
        oceanPass(cmd, frame, view);
    }
    fluidPasses(cmd, profiler, water);
    {
        rhi::GpuScope scope(profiler, m_device, cmd, "Fog");
        fogPass(cmd);
    }
    {
        rhi::GpuScope scope(profiler, m_device, cmd, "Composite");
        compositePass(cmd);
    }
    {
        rhi::GpuScope scope(profiler, m_device, cmd, "Bloom");
        bloomPass(cmd);
    }
    {
        rhi::GpuScope scope(profiler, m_device, cmd, "Tonemap");
        tonemapPass(frame);
    }
}

void WorldRenderer::atmospherePass(VkCommandBuffer cmd, const Environment& env) {
    m_skyLut.discard();
    m_skyLut.transition(cmd, rhi::states::ComputeGeneral);
    m_pipelines.skyLut.bind(cmd);
    m_pipelines.skyLut.push(cmd, SkyLutPush{m_currentFrameData, 0, glm::vec4(env.sunIrradiance, m_settings.skyIntensity),
                                            glm::vec4(env.moonIrradiance, 0.0f)});
    rhi::PushDescriptors().storage(0, m_skyLut.view()).push(m_device, cmd, m_pipelines.skyLut);
    vkCmdDispatch(cmd, groups(kSkyLutExtent.width, 8), groups(kSkyLutExtent.height, 8), 1);
    m_skyLut.transition(cmd, kAnyShaderRead);

    // The previous frame's readers of the ambient buffer are done (same queue, fenced
    // slot), but order against them anyway: this buffer is shared between slots.
    rhi::memoryBarrier(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_SHADER_STORAGE_READ_BIT,
                       VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    m_pipelines.skyAmbient.bind(cmd);
    m_pipelines.skyAmbient.push(cmd, SkyAmbientPush{m_currentFrameData, m_ambient.address()});
    rhi::PushDescriptors().sampled(0, m_skyLut.view(), m_samplers.linearRepeat()).push(m_device, cmd, m_pipelines.skyAmbient);
    vkCmdDispatch(cmd, 1, 1, 1);
    rhi::memoryBarrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                       VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
}

void WorldRenderer::causticsPass(VkCommandBuffer cmd, const WaterState& water) {
    const glm::vec4 region{m_causticsOrigin.x, m_causticsOrigin.y, kCausticsSize, 0.0f};
    const bool fluid = water.fluidActive && water.fluid.active();
    // The caustics passes write the map the scene binding 3 normally samples: bind a stand-in there.
    SceneTextures textures = sceneTextures();
    textures.caustics = m_regionMap.view();

    // 1. Highest particle per texel.
    m_causticsSplat.discard();
    m_causticsSplat.transition(cmd, kTransferDstGeneral);
    const VkClearColorValue zero{};
    const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdClearColorImage(cmd, m_causticsSplat.handle(), VK_IMAGE_LAYOUT_GENERAL, &zero, 1, &range);
    m_causticsSplat.transition(cmd, rhi::states::ComputeGeneral);
    if (fluid) {
        m_pipelines.causticsSplat.bind(cmd);
        m_pipelines.causticsSplat.push(cmd, SplatPush{water.fluid.positions, water.fluid.state, region});
        rhi::PushDescriptors().storage(0, m_causticsSplat.view()).push(m_device, cmd, m_pipelines.causticsSplat);
        vkCmdDispatch(cmd, groups(water.fluid.capacity, 128), 1, 1);
        m_causticsSplat.transition(cmd, rhi::states::ComputeGeneral);
    }

    // 2. Water surface heights (particles inside the domain, waves outside).
    m_causticsSurface.discard();
    m_causticsSurface.transition(cmd, rhi::states::ComputeGeneral);
    m_pipelines.causticsSurface.bind(cmd);
    m_pipelines.causticsSurface.push(
        cmd, CausticsSurfacePush{m_currentFrameData, 0, region, {water.surfaceOffset, fluid ? 1.0f : 0.0f, 0.0f, 0.0f}});
    {
        rhi::PushDescriptors d;
        textures.bind(d)
            .storage(4, m_causticsSplat.view())
            .storage(5, m_causticsSurface.view())
            .push(m_device, cmd, m_pipelines.causticsSurface);
    }
    vkCmdDispatch(cmd, groups(kCausticsResolution, 8), groups(kCausticsResolution, 8), 1);
    m_causticsSurface.transition(cmd, rhi::states::ComputeRead);

    // 3. Refracted-ray area ratio.
    m_caustics.discard();
    m_caustics.transition(cmd, rhi::states::ComputeGeneral);
    m_pipelines.caustics.bind(cmd);
    m_pipelines.caustics.push(cmd, CausticsPush{m_currentFrameData, 0, region});
    {
        rhi::PushDescriptors d;
        textures.bind(d)
            .sampled(4, m_causticsSurface.view(), m_samplers.nearestClamp())
            .storage(5, m_caustics.view())
            .push(m_device, cmd, m_pipelines.caustics);
    }
    vkCmdDispatch(cmd, groups(kCausticsResolution, 8), groups(kCausticsResolution, 8), 1);
    m_caustics.transition(cmd, kAnyShaderRead);
}

void WorldRenderer::shadowPass(VkCommandBuffer cmd, const FrameContext& frame, const WorldView& view) {
    m_characters->prepare(frame.frameIndex, view.cameraPosition, Frustum::fromMatrix(view.projection * view.view));
    m_shadowMap.discard();
    m_shadowMap.transition(cmd, rhi::states::DepthAttachment);
    const VkExtent2D extent{m_shadowResolution, m_shadowResolution};
    for (uint32_t c = 0; c < kShadowCascades; ++c) {
        const VkRenderingAttachmentInfo depth = depthAttachment(m_shadowMap.layerView(c), 1.0f);
        beginRendering(cmd, extent, {}, &depth);
        setViewport(cmd, extent);
        const Frustum frustum = Frustum::fromMatrix(m_cascades.viewProj[c]);
        m_terrain->drawShadow(cmd, m_currentFrameData, c, frustum);
        m_props->drawShadow(cmd, frame.frameIndex, m_currentFrameData, c, view.cameraPosition, frustum,
                            m_cascades.splits[static_cast<int>(c)]);
        m_characters->drawShadow(cmd, frame.frameIndex, m_currentFrameData, c);
        vkCmdEndRendering(cmd);
    }
    m_shadowMap.transition(cmd, kShadowRead);
}

void WorldRenderer::scenePass(VkCommandBuffer cmd, const FrameContext& frame, const WorldView& view,
                              const WaterState& water) {
    m_sceneColor.discard();
    m_sceneColor.transition(cmd, rhi::states::ColorAttachment);
    m_sceneDepth.discard();
    m_sceneDepth.transition(cmd, rhi::states::DepthAttachment);

    const VkRenderingAttachmentInfo color = colorAttachment(m_sceneColor.view(), VK_ATTACHMENT_LOAD_OP_DONT_CARE);
    const VkRenderingAttachmentInfo depth = depthAttachment(m_sceneDepth.view());
    beginRendering(cmd, m_extent, {&color, 1}, &depth);
    setViewport(cmd, m_extent);

    const SceneTextures textures = sceneTextures();
    m_pipelines.sky.bind(cmd);
    m_pipelines.sky.push(cmd, FramePush{m_currentFrameData});
    {
        rhi::PushDescriptors d;
        textures.bind(d).push(m_device, cmd, m_pipelines.sky);
    }
    vkCmdDraw(cmd, 3, 1, 0, 0);

    const Frustum frustum = Frustum::fromMatrix(view.projection * view.view);
    m_terrain->draw(cmd, m_currentFrameData, frustum, textures);
    m_props->draw(cmd, frame.frameIndex, m_currentFrameData, view.cameraPosition, frustum, textures);
    m_characters->draw(cmd, frame.frameIndex, m_currentFrameData, textures);

    if (m_settings.debugView == DebugView::Particles && water.fluid.active()) {
        m_pipelines.particleDebug.bind(cmd);
        m_pipelines.particleDebug.push(
            cmd, SpritePush{m_currentFrameData, water.fluid.positions, water.fluid.velocities, 2, 0});
        vkCmdDrawIndirect(cmd, water.fluid.indirectBuffer, water.fluid.indirectOffset, 1, 0);
    }
    vkCmdEndRendering(cmd);

    m_sceneColor.transition(cmd, kAnyShaderRead);
    m_sceneDepth.transition(cmd, kAnyShaderRead);
}

void WorldRenderer::oceanPass(VkCommandBuffer cmd, const FrameContext& frame, const WorldView& view) {
    m_oceanNormal.discard();
    m_oceanNormal.transition(cmd, rhi::states::ColorAttachment);
    m_oceanDepth.discard();
    m_oceanDepth.transition(cmd, rhi::states::ColorAttachment);
    m_auxDepth.discard();
    m_auxDepth.transition(cmd, rhi::states::DepthAttachment);
    const std::array<VkRenderingAttachmentInfo, 2> colors{
        colorAttachment(m_oceanNormal.view(), VK_ATTACHMENT_LOAD_OP_CLEAR, {{0.0f, 1.0f, 0.0f, 0.0f}}),
        colorAttachment(m_oceanDepth.view(), VK_ATTACHMENT_LOAD_OP_CLEAR, {{0.0f, 0.0f, 0.0f, 0.0f}})};
    const VkRenderingAttachmentInfo depth = depthAttachment(m_auxDepth.view());
    beginRendering(cmd, m_extent, colors, &depth);
    setViewport(cmd, m_extent);
    m_pipelines.ocean.bind(cmd);
    const glm::vec2 centre = glm::round(glm::vec2(view.cameraPosition.x, view.cameraPosition.z));
    m_pipelines.ocean.push(cmd, OceanPush{m_currentFrameData, m_oceanRings, m_oceanSegments, kOceanRadiusScale,
                                          m_oceanGrowth, centre});
    {
        rhi::PushDescriptors d;
        sceneTextures().bind(d).sampled(4, m_sceneDepth.view(), m_samplers.nearestClamp()).push(m_device, cmd,
                                                                                                m_pipelines.ocean);
    }
    vkCmdBindIndexBuffer(cmd, m_oceanIndices.handle(), 0, VK_INDEX_TYPE_UINT32);
    vkCmdDrawIndexed(cmd, m_oceanIndexCount, 1, 0, 0, 0);
    m_props->drawWater(cmd, frame.frameIndex, m_currentFrameData, view.cameraPosition, Frustum::fromMatrix(view.projection * view.view), sceneTextures(), m_sceneDepth.view(), m_samplers.nearestClamp());
    vkCmdEndRendering(cmd);
    m_oceanNormal.transition(cmd, kAnyShaderRead);
    m_oceanDepth.transition(cmd, kAnyShaderRead);
}

void WorldRenderer::fluidPasses(VkCommandBuffer cmd, rhi::GpuProfiler& profiler, const WaterState& water) {
    const FluidParticleView& fluid = water.fluid;
    const bool draw = water.fluidActive && fluid.active();
    const SpritePush thicknessPush{m_currentFrameData, fluid.positions, fluid.velocities, 0, 0};
    const SpritePush depthPush{m_currentFrameData, fluid.positions, fluid.velocities, 1, 0};
    {
        rhi::GpuScope scope(profiler, m_device, cmd, "Fluid thickness");
        m_fluidThickness.discard();
        m_fluidThickness.transition(cmd, rhi::states::ColorAttachment);
        const VkRenderingAttachmentInfo color =
            colorAttachment(m_fluidThickness.view(), VK_ATTACHMENT_LOAD_OP_CLEAR, {{0.0f, 0.0f, 0.0f, 0.0f}});
        beginRendering(cmd, m_extent, {&color, 1}, nullptr);
        setViewport(cmd, m_extent);
        if (draw) {
            m_pipelines.fluidThickness.bind(cmd);
            m_pipelines.fluidThickness.push(cmd, thicknessPush);
            rhi::PushDescriptors()
                .sampled(0, m_sceneDepth.view(), m_samplers.nearestClamp())
                .push(m_device, cmd, m_pipelines.fluidThickness);
            vkCmdDrawIndirect(cmd, fluid.indirectBuffer, fluid.indirectOffset, 1, 0);
        }
        // Droplets thrown up by breaking waves and splashes (positions come from the wave field).
        if (m_settings.spray > 0.0f) {
            m_pipelines.spray.bind(cmd);
            m_pipelines.spray.push(cmd, FramePush{m_currentFrameData});
            rhi::PushDescriptors d;
            sceneTextures()
                .bind(d)
                .sampled(4, m_sceneDepth.view(), m_samplers.nearestClamp())
                .sampled(5, m_oceanDepth.view(), m_samplers.nearestClamp())
                .push(m_device, cmd, m_pipelines.spray);
            // The splashes take the front of the range (kSplashDroplets in spray.vert); fewer leaves out crest droplets.
            constexpr uint32_t kSplashes = (4 + 8) * 700;
            const auto droplets = static_cast<uint32_t>(static_cast<float>(kSprayDroplets) * std::clamp(m_settings.sprayAmount, 0.0f, 1.0f));
            vkCmdDraw(cmd, 4, std::max(droplets, kSplashes), 0, 0);
        }
        vkCmdEndRendering(cmd);
        m_fluidThickness.transition(cmd, kAnyShaderRead);
    }
    {
        rhi::GpuScope scope(profiler, m_device, cmd, "Fluid depth");
        m_fluidDepth[0].discard();
        m_fluidDepth[0].transition(cmd, rhi::states::ColorAttachment);
        m_auxDepth.discard();
        m_auxDepth.transition(cmd, rhi::states::DepthAttachment);
        const VkRenderingAttachmentInfo color =
            colorAttachment(m_fluidDepth[0].view(), VK_ATTACHMENT_LOAD_OP_CLEAR, {{0.0f, 0.0f, 0.0f, 0.0f}});
        const VkRenderingAttachmentInfo depth = depthAttachment(m_auxDepth.view());
        beginRendering(cmd, m_extent, {&color, 1}, &depth);
        setViewport(cmd, m_extent);
        if (draw) {
            m_pipelines.fluidDepth.bind(cmd);
            m_pipelines.fluidDepth.push(cmd, depthPush);
            rhi::PushDescriptors()
                .sampled(0, m_sceneDepth.view(), m_samplers.nearestClamp())
                .push(m_device, cmd, m_pipelines.fluidDepth);
            vkCmdDrawIndirect(cmd, fluid.indirectBuffer, fluid.indirectOffset, 1, 0);
        }
        vkCmdEndRendering(cmd);
    }
    if (draw) {
        rhi::GpuScope scope(profiler, m_device, cmd, "Fluid smoothing");
        m_fluidDepth[0].transition(cmd, rhi::states::ComputeGeneral);
        m_fluidDepth[1].discard();
        m_fluidDepth[1].transition(cmd, rhi::states::ComputeGeneral);
        m_pipelines.smooth.bind(cmd);
        const uint32_t gx = groups(m_extent.width, 16), gy = groups(m_extent.height, 16);
        SmoothPush push{m_currentFrameData,
                        {1, 0},
                        m_particleRadius * m_settings.smoothingRadius,
                        m_particleRadius * m_settings.depthFalloff,
                        m_settings.maxSmoothingPixels,
                        0};
        for (int i = 0; i < m_settings.smoothingIterations; ++i) {
            for (int pass = 0; pass < 2; ++pass) {
                const int src = pass, dst = 1 - pass;
                push.direction = pass == 0 ? glm::ivec2(1, 0) : glm::ivec2(0, 1);
                m_pipelines.smooth.push(cmd, push);
                rhi::PushDescriptors()
                    .storage(0, m_fluidDepth[static_cast<size_t>(src)].view())
                    .storage(1, m_fluidDepth[static_cast<size_t>(dst)].view())
                    .push(m_device, cmd, m_pipelines.smooth);
                vkCmdDispatch(cmd, gx, gy, 1);
                m_fluidDepth[static_cast<size_t>(dst)].transition(cmd, rhi::states::ComputeGeneral);
            }
        }
    }
    m_fluidDepth[0].transition(cmd, kAnyShaderRead);
}

void WorldRenderer::fogPass(VkCommandBuffer cmd) {
    m_fog.discard();
    m_fog.transition(cmd, rhi::states::ComputeGeneral);
    m_fogDepth.discard();
    m_fogDepth.transition(cmd, rhi::states::ComputeGeneral);
    m_pipelines.fog.bind(cmd);
    m_pipelines.fog.push(cmd, FramePush{m_currentFrameData});
    {
        rhi::PushDescriptors d;
        sceneTextures()
            .bind(d)
            .sampled(4, m_sceneDepth.view(), m_samplers.nearestClamp())
            .sampled(5, m_oceanDepth.view(), m_samplers.nearestClamp())
            .sampled(6, m_fluidDepth[0].view(), m_samplers.nearestClamp())
            .storage(7, m_fog.view())
            .storage(8, m_fogDepth.view())
            .push(m_device, cmd, m_pipelines.fog);
    }
    const VkExtent2D e = m_fog.extent();
    vkCmdDispatch(cmd, groups(e.width, 8), groups(e.height, 8), 1);
    m_fog.transition(cmd, rhi::states::FragmentRead);
    m_fogDepth.transition(cmd, rhi::states::FragmentRead);
}

void WorldRenderer::compositePass(VkCommandBuffer cmd) {
    m_hdr.discard();
    m_hdr.transition(cmd, rhi::states::ColorAttachment);
    const VkRenderingAttachmentInfo color = colorAttachment(m_hdr.view(), VK_ATTACHMENT_LOAD_OP_DONT_CARE);
    beginRendering(cmd, m_extent, {&color, 1}, nullptr);
    setViewport(cmd, m_extent);
    m_pipelines.composite.bind(cmd);
    m_pipelines.composite.push(cmd, FramePush{m_currentFrameData});
    {
        rhi::PushDescriptors d;
        sceneTextures()
            .bind(d)
            .sampled(4, m_sceneColor.view(), m_samplers.linearClamp())
            .sampled(5, m_sceneDepth.view(), m_samplers.nearestClamp())
            .sampled(6, m_oceanNormal.view(), m_samplers.nearestClamp())
            .sampled(7, m_oceanDepth.view(), m_samplers.nearestClamp())
            .sampled(8, m_fluidDepth[0].view(), m_samplers.nearestClamp())
            .sampled(9, m_fluidThickness.view(), m_samplers.linearClamp())
            .sampled(10, m_fog.view(), m_samplers.linearClamp())
            .sampled(11, m_fogDepth.view(), m_samplers.nearestClamp())
            .push(m_device, cmd, m_pipelines.composite);
    }
    vkCmdDraw(cmd, 3, 1, 0, 0);
    if (m_rain > 0.02f || m_drifting > 0) {
        m_pipelines.rain.bind(cmd);
        m_pipelines.rain.push(cmd, FramePush{m_currentFrameData});
        rhi::PushDescriptors d;
        sceneTextures()
            .bind(d)
            .sampled(4, m_sceneDepth.view(), m_samplers.nearestClamp())
            .sampled(5, m_oceanDepth.view(), m_samplers.nearestClamp())
            .push(m_device, cmd, m_pipelines.rain);
        if (m_rain > 0.02f) vkCmdDraw(cmd, 4, static_cast<uint32_t>(kRainDrops * m_rain), 0, 0);
        if (m_drifting > 0) vkCmdDraw(cmd, 4, m_drifting, 0, kDrifting);
    }
    vkCmdEndRendering(cmd);
    m_hdr.transition(cmd, kAnyShaderRead);
}

void WorldRenderer::bloomPass(VkCommandBuffer cmd) {
    // Downsample chain (the first step thresholds).
    m_pipelines.bloomDown.bind(cmd);
    for (uint32_t i = 0; i < kBloomLevels; ++i) {
        const rhi::Image& src = i == 0 ? m_hdr : m_bloomDown[i - 1];
        rhi::Image& dst = m_bloomDown[i];
        dst.discard();
        dst.transition(cmd, rhi::states::ComputeGeneral);
        const VkExtent2D se = src.extent();
        const float threshold = i == 0 ? m_settings.bloomThreshold : -1.0f;
        m_pipelines.bloomDown.push(
            cmd, BloomDownPush{{1.0f / static_cast<float>(se.width), 1.0f / static_cast<float>(se.height)}, threshold,
                               m_settings.bloomThreshold * 0.5f});
        rhi::PushDescriptors()
            .sampled(0, src.view(), m_samplers.linearClamp())
            .storage(1, dst.view())
            .push(m_device, cmd, m_pipelines.bloomDown);
        vkCmdDispatch(cmd, groups(dst.extent().width, 8), groups(dst.extent().height, 8), 1);
        dst.transition(cmd, rhi::states::ComputeRead);
    }
    // Upsample chain: up[i] = down[i] + tent(up[i+1] or the coarsest down).
    m_pipelines.bloomUp.bind(cmd);
    for (int i = static_cast<int>(kBloomLevels) - 2; i >= 0; --i) {
        const auto ui = static_cast<size_t>(i);
        const rhi::Image& coarse = ui + 1 == kBloomLevels - 1 ? m_bloomDown[ui + 1] : m_bloomUp[ui + 1];
        rhi::Image& dst = m_bloomUp[ui];
        dst.discard();
        dst.transition(cmd, rhi::states::ComputeGeneral);
        const VkExtent2D ce = coarse.extent();
        m_pipelines.bloomUp.push(
            cmd, BloomUpPush{{1.0f / static_cast<float>(ce.width), 1.0f / static_cast<float>(ce.height)}, 1.0f, 0.0f});
        rhi::PushDescriptors()
            .sampled(0, coarse.view(), m_samplers.linearClamp())
            .sampled(1, m_bloomDown[ui].view(), m_samplers.linearClamp())
            .storage(2, dst.view())
            .push(m_device, cmd, m_pipelines.bloomUp);
        vkCmdDispatch(cmd, groups(dst.extent().width, 8), groups(dst.extent().height, 8), 1);
        dst.transition(cmd, i == 0 ? rhi::states::FragmentRead : rhi::states::ComputeRead);
    }
}

void WorldRenderer::tonemapPass(const FrameContext& frame) {
    VkCommandBuffer cmd = frame.cmd;
    rhi::imageBarrier(cmd, frame.swapchainImage, VK_IMAGE_ASPECT_COLOR_BIT, rhi::states::SwapchainAcquired,
                      rhi::states::ColorAttachment);
    // To the window's size: the world may have been drawn smaller (render scale).
    const VkRenderingAttachmentInfo color = colorAttachment(frame.swapchainView, VK_ATTACHMENT_LOAD_OP_DONT_CARE);
    beginRendering(cmd, frame.extent, {&color, 1}, nullptr);
    setViewport(cmd, frame.extent);
    m_pipelines.tonemap.bind(cmd);
    // Scaled up, the picture is soft: sharpen it back, more the more it was scaled.
    const float upscale = static_cast<float>(frame.extent.width) / static_cast<float>(std::max(m_extent.width, 1u));
    const float sharpen = std::clamp((upscale - 1.0f) * 0.6f, 0.0f, 0.5f);
    m_pipelines.tonemap.push(cmd, TonemapPush{m_currentFrameData, m_settings.bloomStrength, m_settings.vignette, sharpen, 0.0f});
    rhi::PushDescriptors()
        .sampled(0, m_hdr.view(), m_samplers.linearClamp())
        .sampled(1, m_bloomUp[0].view(), m_samplers.linearClamp())
        .push(m_device, cmd, m_pipelines.tonemap);
    vkCmdDraw(cmd, 3, 1, 0, 0);
    vkCmdEndRendering(cmd);
}

} // namespace ocean
