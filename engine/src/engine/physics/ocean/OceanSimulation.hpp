#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/physics/fluid/PbfSolver.hpp"
#include "engine/physics/ocean/OceanWaves.hpp"
#include "engine/rhi/Buffer.hpp"
#include "engine/world/AsyncHeightfield.hpp"
#include "engine/world/Heightfield.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <memory>
#include <optional>

namespace ocean {

class JobSystem;
class WorldGenerator;
namespace rhi {
class Device;
class DeletionQueue;
class GpuProfiler;
} // namespace rhi

struct OceanSimulationSettings {
    // Experimental: replace the wave surface around the camera with the PBF solver.
    // Its particles are far coarser than the surf, so the wave surface looks better.
    bool particles = false;
    float domainHalfSize = 22.0f; // XZ half extent of the particle domain
    float domainBottom = -4.0f;
    float domainTop = 3.5f;
    float shiftStep = 4.0f;          // the domain moves in steps of this size
    float minShiftInterval = 0.12f;  // seconds between steps
    float focusMinDistance = 8.0f;   // keep the domain centre this far ahead of the camera...
    float focusMaxDistance = 30.0f;  // ...but not further
    float terrainWindow = 160.0f;    // size of the collision heightfield around the domain
    float terrainSpacing = 0.25f;
    bool followCamera = true;
};

// The sea of the whole world: a deterministic wave field everywhere (OceanWaves;
// the renderer adds shoaling, breaking surf, see shaders/include/surf.glsl) plus,
// optionally, a particle simulation (PbfSolver) in a box that follows the
// camera's point of interest. The box is driven by the wave field at its edges,
// so it carries on seamlessly as it moves; collision terrain around it is
// generated on worker threads ahead of time.
class OceanSimulation : NonMovable {
public:
    OceanSimulation(const rhi::Device& device, rhi::DeletionQueue& deletions, JobSystem& jobs,
                    std::shared_ptr<const WorldGenerator> world, uint32_t seed);
    ~OceanSimulation();

    void setWorld(std::shared_ptr<const WorldGenerator> world, uint32_t seed);
    void setWaveSettings(const WaveSpectrumSettings& settings);
    const OceanWaves& waves() const { return m_waves; }
    OceanSimulationSettings& settings() { return m_settings; }

    // Follow another clock (the multiplayer server's) instead of the frame time.
    // Ignored while the experimental particles run on their own steps.
    void setClock(double seconds) { m_clock = seconds; }

    // Main thread, once per frame before any GPU work: camera-driven domain
    // placement and terrain streaming.
    void update(glm::vec3 cameraPosition, glm::vec3 cameraForward, float dt);
    // After the frame fence: publishes this frame's wave phases and applies
    // pending terrain / domain changes. surfaceOffset: how far the rendered water
    // surface sits above the topmost particle centres.
    void beginFrame(uint32_t frameIndex, float surfaceOffset, float dt); // dt = 0 while paused
    void step(VkCommandBuffer cmd, rhi::GpuProfiler& profiler, float dt);
    void endFrame(VkCommandBuffer cmd, uint32_t frameIndex);

    // Restarts the particle simulation where it is (settings changes, R key).
    void resetParticles(const PbfSettings& settings);

    PbfSolver& solver() { return *m_solver; }
    const PbfSolver& solver() const { return *m_solver; }
    bool particlesActive() const { return m_settings.particles && m_started && m_solver->filled(); }
    double time() const { return m_started ? m_solver->simulationTime() : m_time; }
    VkDeviceAddress waveBuffer(uint32_t frameIndex) const { return m_waveBuffers[frameIndex].address(); }
    // Rendering samples the wave buffer at (simulation time - base time).
    float renderTimeOffset() const { return static_cast<float>(time() - m_waveBaseTime); }
    // Mean height of the simulated water relative to the analytic sea surface
    // (particle water settles slightly high); the far-field ocean is raised by it.
    float seaLevelOffset() const { return particlesActive() ? m_seaLevelOffset : 0.0f; }
    glm::vec3 focusPoint() const { return m_focus; }
    bool terrainPending() const { return m_window.busy(); }

private:
    void requestTerrainWindow(glm::vec2 center);
    void updateSeaLevel(uint32_t frameIndex, float surfaceOffset, float dt);
    FluidDomain domainAt(glm::vec2 minXZ) const;

    const rhi::Device& m_device;
    JobSystem& m_jobs;
    std::shared_ptr<const WorldGenerator> m_world;
    OceanSimulationSettings m_settings;
    PbfSettings m_pbfSettings;
    OceanWaves m_waves;
    uint32_t m_seed = 0;
    std::unique_ptr<PbfSolver> m_solver;
    std::array<rhi::Buffer, rhi::kFramesInFlight> m_waveBuffers;
    double m_waveBaseTime = 0.0;
    std::optional<double> m_clock;
    double m_time = 0.0; // sea clock while the particles are off

    AsyncHeightfield m_window;
    glm::vec2 m_windowCenter{0.0f};
    bool m_hasWindow = false;

    glm::vec3 m_focus{0.0f};
    glm::vec2 m_targetMin{0.0f};
    bool m_started = false;
    float m_shiftTimer = 0.0f;
    float m_seaLevelOffset = 0.25f;
};

} // namespace ocean
