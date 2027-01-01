#pragma once

#include "engine/world/IslandType.hpp"
#include "engine/render/CharacterRenderer.hpp"
#include "engine/render/HullWater.hpp"
#include "engine/core/NonCopyable.hpp"
#include "engine/physics/fluid/PbfSolver.hpp"
#include "engine/render/PropRenderer.hpp"
#include "engine/render/ShadowCascades.hpp"
#include "engine/render/TerrainRenderer.hpp"
#include "engine/rhi/Buffer.hpp"
#include "engine/rhi/Image.hpp"
#include "engine/rhi/Pipeline.hpp"
#include "engine/rhi/Sampler.hpp"
#include "engine/weather/Weather.hpp"
#include "engine/world/AsyncHeightfield.hpp"
#include "engine/world/DayNightCycle.hpp"
#include "engine/world/HouseType.hpp"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <span>
#include <optional>
#include <chrono>
#include <memory>
#include <vector>

namespace ocean {

struct FrameContext;
class JobSystem;
class WorldGenerator;
namespace rhi {
class Device;
class GpuProfiler;
class UploadQueue;
class DeletionQueue;
} // namespace rhi

enum class DebugView : int { Final = 0, Particles, Normals, Thickness, Foam };

struct RenderSettings {
    // Water optics
    glm::vec3 waterAbsorption{0.42f, 0.085f, 0.065f}; // per metre (red is absorbed first)
    glm::vec3 waterScatter{0.03f, 0.16f, 0.19f};
    float thicknessScale = 0.55f;
    float refraction = 1.0f;
    float foamIntensity = 2.5f;
    float whitecaps = 0.6f;
    float spray = 1.0f;

    // Screen-space fluid surface reconstruction
    float particleRadiusScale = 1.1f; // sprite radius as a multiple of particle spacing
    int smoothingIterations = 3;
    float smoothingRadius = 3.0f; // in particle radii
    float depthFalloff = 2.5f;    // in particle radii
    int maxSmoothingPixels = 64;
    float sprayDensity = 0.35f;   // particles below this density ratio render as spray
    float simBlendBand = 5.0f;    // metres over which particle water fades into the open ocean

    // Atmosphere and fog
    float skyIntensity = 3.0f; // single scattering is too dark on its own: stands in for multiple scattering
    float hazeDensity = 0.0007f;
    float hazeFalloff = 0.05f;
    float fogBankDensity = 0.018f; // rolling fog banks (scaled up at dawn by the mist factor)
    float fogBankHeight = 16.0f;
    float fogBankScale = 0.012f;
    float fogSpeed = 1.0f;

    // Lighting
    float shadowDistance = 260.0f;
    float shadowStrength = 1.0f;
    bool caustics = true;
    float causticsIntensity = 1.0f;
    int maxPointLights = 256;

    // Cartoon look: 0 = natural, 1 = full cel shading (see toon.glsl).
    float cartoon = 1.0f;
    float outlines = 0.8f;
    float cartoonSaturation = 1.22f;

    // Post
    float bloomStrength = 0.06f;
    float bloomThreshold = 1.2f;
    float vignette = 0.25f;

    // What a slower GPU can do without (see applyQuality). The defaults are the full picture.
    float renderScale = 1.0f;          // the world is drawn at this fraction of the window's size, then scaled up
    uint32_t shadowResolution = 2048;  // of each cascade
    bool softShadows = true;           // 3x3 filtered taps, else one
    int fogSteps = 36;                 // along each ray through the fog
    float oceanDetail = 1.0f;          // fraction of the ocean grid's rings and segments
    float sprayAmount = 1.0f;          // fraction of the droplets thrown up by breaking waves
    float drawDistance = 1.0f;         // trees, rocks, houses and their shadows are drawn this much as far

    DebugView debugView = DebugView::Final;
};

// The picture's detail, from what an integrated GPU manages to the full picture.
enum class GraphicsQuality : int { Low = 0, Medium, High };
inline constexpr const char* kGraphicsQualityNames[] = {"Low", "Medium", "High"};
// Sets the costly parts of the picture; leaves the look (cartoon, fog colour, render scale...) alone.
void applyQuality(RenderSettings& settings, GraphicsQuality quality);

struct WorldView {
    glm::mat4 view{1.0f};
    glm::mat4 projection{1.0f};
    glm::vec3 cameraPosition{0.0f};
    float nearPlane = 0.05f;
    float fovY = 1.0f;
    float aspect = 1.0f;
    float time = 0.0f; // animation time
    float deltaTime = 0.0f;
};

struct WaterState {
    VkDeviceAddress waves = 0; // WaveComponentGPU[]
    uint32_t waveCount = 0;
    float waveTimeOffset = 0.0f;
    double time = 0.0;          // sea clock, seconds
    float surfPeriod = 7.0f;    // seconds between breakers
    float surfHeight = 1.0f;    // breaker height before shoaling, metres
    glm::vec3 seaHere{-1e4f, 0.0f, 0.0f}; // height of the sea at the camera, and its slope
    std::array<glm::vec4, 8> spouts = [] { std::array<glm::vec4, 8> none; none.fill({0, 0, -1, 0}); return none; }(); // breath and splashes of whales (frame.glsl)
    std::array<glm::vec4, 4> splashes{glm::vec4(0, 0, -1, 0), glm::vec4(0, 0, -1, 0), glm::vec4(0, 0, -1, 0),
                                      glm::vec4(0, 0, -1, 0)}; // xy = position, z = age, w = strength
    glm::vec2 compression{0.0f}; // OceanWaves::compression()
    float choppiness = 1.0f;
    std::span<const HullWater> hulls; // boats
    float seaLevel = 0.0f;      // rendered mean height of the open ocean
    FluidParticleView fluid;    // simulated water (capacity 0 = none)
    bool fluidActive = false;
    glm::vec3 domainMin{0.0f}, domainMax{0.0f};
    float surfaceOffset = 0.0f; // rendered surface above particle centres
};

struct Environment {
    SkyState sky;
    glm::vec3 sunIrradiance{3.0f};  // outside the atmosphere
    glm::vec3 moonIrradiance{0.1f};
    glm::vec2 windDirection{1.0f, 0.0f};
    float windStrength = 1.0f; // of fair weather: moves vegetation and fog
    float windSpeed = 7.5f;    // here, m/s
    float fogBanks = 1.0f;     // strong winds blow the patchy fog away
    WeatherField weather;
    Lightning lightning;
    Air air = Air::Clear; // what drifts about, and how much of it
    float drift = 0.0f;
    float snow = 0.0f;    // instead of rain
    float aurora = 0.0f;
};

// Renders the open world: sky, shadowed terrain and props, the open ocean and
// the particle water, caustics, volumetric fog and bloom, in HDR, tone mapped
// to the swapchain. Owns the terrain and prop renderers, which the game feeds
// with streamed chunks.
//
// Frame: sky LUT -> ambient -> caustics -> shadow cascades -> scene (sky,
// terrain, props) -> ocean surface -> fluid sprites + smoothing -> fog ->
// composite -> bloom -> tone map.
class WorldRenderer : NonMovable {
public:
    WorldRenderer(const rhi::Device& device, rhi::UploadQueue& uploads, rhi::DeletionQueue& deletions, JobSystem& jobs,
                  VkFormat swapchainFormat);
    ~WorldRenderer();

    void createPipelines(); // also used for shader hot-reload
    void resize(VkExtent2D extent);
    void setWorld(std::shared_ptr<const WorldGenerator> world); // restarts the region height map

    TerrainRenderer& terrain() { return *m_terrain; }
    PropRenderer& props() { return *m_props; }
    CharacterRenderer& characters() { return *m_characters; }

    void render(const FrameContext& frame, rhi::GpuProfiler& profiler, const WorldView& view, const Environment& env,
                const WaterState& water);

    RenderSettings& settings() { return m_settings; }
    uint32_t pointLightCount() const { return m_lightCount; }
    float particleRenderRadius() const { return m_particleRadius; }

private:
    void updateRegionMap(glm::vec3 camera);
    void updateFrameData(const FrameContext& frame, const WorldView& view, const Environment& env,
                         const WaterState& water);
    void atmospherePass(VkCommandBuffer cmd, const Environment& env);
    void causticsPass(VkCommandBuffer cmd, const WaterState& water);
    void shadowPass(VkCommandBuffer cmd, const FrameContext& frame, const WorldView& view);
    void scenePass(VkCommandBuffer cmd, const FrameContext& frame, const WorldView& view, const WaterState& water);
    void oceanPass(VkCommandBuffer cmd, const FrameContext& frame, const WorldView& view);
    void fluidPasses(VkCommandBuffer cmd, rhi::GpuProfiler& profiler, const WaterState& water);
    void fogPass(VkCommandBuffer cmd);
    void compositePass(VkCommandBuffer cmd);
    void bloomPass(VkCommandBuffer cmd);
    void tonemapPass(const FrameContext& frame);
    void updateTargets(); // follows the window size, render scale, shadow resolution and ocean detail
    void createScreenTargets(VkExtent2D extent);
    void buildOceanGrid(uint32_t rings, uint32_t segments);
    void setViewport(VkCommandBuffer cmd, VkExtent2D extent) const;
    SceneTextures sceneTextures() const;

    const rhi::Device& m_device;
    rhi::UploadQueue& m_uploads;
    rhi::DeletionQueue& m_deletions;
    VkFormat m_swapchainFormat;
    RenderSettings m_settings;
    rhi::Samplers m_samplers;
    VkExtent2D m_outputExtent{}; // the window's
    VkExtent2D m_extent{};       // the world's: the window's times the render scale
    uint32_t m_shadowResolution = 0;
    uint32_t m_oceanRings = 0, m_oceanSegments = 0;
    float m_oceanGrowth = 1.0f;
    float m_particleRadius = 0.1f;
    uint32_t m_frameNumber = 0;

    std::unique_ptr<TerrainRenderer> m_terrain;
    std::unique_ptr<PropRenderer> m_props;
    std::unique_ptr<CharacterRenderer> m_characters;

    // Per frame slot (CPU written)
    std::array<rhi::Buffer, rhi::kFramesInFlight> m_frameData, m_lights, m_hulls, m_rooms, m_weather, m_near;
    VkDeviceAddress m_currentFrameData = 0;
    uint32_t m_lightCount = 0;
    std::vector<PointLight> m_lightScratch;
    std::vector<HouseRoom> m_roomScratch;
    std::vector<uint32_t> m_nearScratch;
    rhi::Buffer m_ambient; // written on the GPU

    // View-independent resources
    rhi::Image m_skyLut, m_shadowMap, m_regionMap;
    rhi::Image m_causticsSplat, m_causticsSurface, m_caustics;
    rhi::Buffer m_oceanIndices;
    uint32_t m_oceanIndexCount = 0;
    ShadowCascades m_cascades;
    glm::vec2 m_causticsOrigin{0.0f};
    glm::vec2 m_fogOffset{0.0f};
    float m_gustPhase = 0.0f;
    float m_rain = 0.0f;
    uint32_t m_drifting = 0; // here
    glm::vec2 m_rainDrift{0.0f};

    // Terrain height and wave travel time to the shore around the camera (for the ocean's shoaling, caustics, fog).
    std::shared_ptr<const WorldGenerator> m_world;
    std::unique_ptr<AsyncHeightfield> m_regionJob;
    uint64_t m_editsSeen = 0;
    std::optional<std::chrono::steady_clock::time_point> m_dug; // the land in the region was changed then, and it has not been made anew
    glm::vec4 m_regionInfo{0.0f};
    glm::vec4 m_pendingRegionInfo{0.0f};
    std::shared_ptr<std::vector<uint64_t>> m_pendingShoreMap; // written by the region job

    // Screen targets (recreated on resize)
    rhi::Image m_sceneColor, m_sceneDepth, m_auxDepth, m_oceanNormal, m_oceanDepth, m_fluidThickness, m_hdr;
    std::array<rhi::Image, 2> m_fluidDepth;
    rhi::Image m_fog, m_fogDepth;
    std::vector<rhi::Image> m_bloomDown, m_bloomUp;

    struct Pipelines {
        rhi::Pipeline skyLut, skyAmbient, sky, ocean, particleDebug, fluidThickness, fluidDepth, smooth, spray, rain;
        rhi::Pipeline causticsSplat, causticsSurface, caustics, fog, composite, bloomDown, bloomUp, tonemap;
    } m_pipelines;
};

} // namespace ocean
