#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/rhi/Buffer.hpp"
#include "engine/rhi/Pipeline.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace ocean {
struct Heightfield;
namespace rhi {
class Device;
class GpuProfiler;
class UploadQueue;
class DeletionQueue;
} // namespace rhi

// Axis-aligned box the fluid lives in. It can be moved (see PbfSolver::moveDomain).
struct FluidDomain {
    glm::vec3 min{-22.0f, -4.0f, -22.0f};
    glm::vec3 max{22.0f, 3.5f, 22.0f};
    glm::vec3 center() const { return 0.5f * (min + max); }
    glm::vec3 size() const { return max - min; }
};

struct PbfSettings {
    // Resolution (changing these requires reset())
    float particleSpacing = 0.28f; // rest distance between particles, metres
    float kernelRatio = 2.0f;      // SPH smoothing radius h = kernelRatio * spacing

    // Solver
    int solverIterations = 4;
    float overRelaxation = 1.5f; // SOR factor on position corrections (>1 converges faster, <2 for stability)
    glm::vec3 gravity{0.0f, -9.81f, 0.0f};
    float relaxation = 0.02f;           // constraint softness (CFM), relative to the rest-state gradient norm
    float artificialPressure = 0.1f;    // s_corr k (Macklin & Mueller use 0.1)
    float artificialPressureDq = 0.25f; // s_corr reference distance, fraction of h
    float xsphViscosity = 0.05f;
    float vorticity = 0.4f;
    float terrainFriction = 4.0f; // 1/s, tangential damping at the ground
    float maxSpeed = 20.0f;       // m/s safety clamp

    // Coupling to the open-ocean wave field at the domain edges
    float boundaryWidth = 6.0f;    // metres
    float boundaryStrength = 6.0f; // relaxation rate (1/s) at the walls

    // Whitewater
    float foamRate = 6.0f;
    float foamDecay = 0.45f;
    float foamTrappedAirMin = 4.0f;
    float foamTrappedAirMax = 16.0f;
    float foamEnergyMin = 0.4f;
    float foamEnergyMax = 4.0f;
};

// What renderers need to draw the particles; no dependency on the solver itself.
struct FluidParticleView {
    VkDeviceAddress positions = 0;  // vec4: xyz, w = density ratio
    VkDeviceAddress velocities = 0; // vec4: xyz, w = foam
    VkBuffer indirectBuffer = VK_NULL_HANDLE; // VkDrawIndirectCommand for 4-vertex sprites, one per particle
    VkDeviceSize indirectOffset = 0;
    VkDeviceAddress state = 0; // uint[16]: [0] = particle count
    uint32_t capacity = 0;
    float spacing = 0.0f;
    bool active() const { return capacity > 0; }
};

// Open-ocean wave field the solver is coupled to (see OceanWaves).
struct WaveFieldRef {
    VkDeviceAddress components = 0;
    uint32_t count = 0;
    double baseTime = 0.0; // simulation time the component phases refer to
};

// GPU Position Based Fluids (Macklin & Mueller 2013) on Vulkan compute.
// Each step: predict -> uniform-grid counting sort -> N Jacobi iterations of the
// density constraint -> velocity update -> vorticity/XSPH/foam/boundary coupling
// -> write-back. All state stays on the GPU; the particle count lives in a GPU
// buffer and drives indirect dispatches, so the domain can move through the
// world (particles leaving it are compacted away, new water is spawned from the
// wave field) without any CPU readback.
class PbfSolver : NonMovable {
public:
    PbfSolver(const rhi::Device& device, rhi::DeletionQueue& deletions);

    void createPipelines(); // also used for shader hot-reload

    // Terrain the water collides with. Must cover every position the domain will
    // occupy until the next call. Takes effect at the next step.
    void setTerrain(const Heightfield& terrain);
    // (Re)allocates for the domain size and fills it with water from the wave field
    // at the next step. setTerrain() and setWaveField() must have been called.
    void reset(const FluidDomain& domain, const PbfSettings& settings);
    // Moves the domain (same size) at the next step.
    void moveDomain(glm::vec3 newMin);
    void setWaveField(const WaveFieldRef& waves) { m_waves = waves; }

    void step(VkCommandBuffer cmd, rhi::GpuProfiler& profiler, float dt);

    // Queues a radial velocity impulse for the next step.
    void addImpulse(glm::vec3 center, float radius, float strength);

    // Asynchronous water-height queries at fixed positions relative to the domain
    // (fractions of its XZ extent). heightQueryResults() returns what was measured
    // kFramesInFlight frames ago for the same frame slot (no stall).
    struct HeightSample {
        glm::vec2 xz;
        float height; // -1e9 if no water
    };
    void setHeightQueryPoints(std::span<const glm::vec2> domainFractions);
    void recordReadbacks(VkCommandBuffer cmd, uint32_t frameIndex);
    std::span<const HeightSample> heightQueryResults(uint32_t frameIndex);
    double readbackTime(uint32_t frameIndex) const { return m_readbackTime[frameIndex]; }

    // Blocking GPU->CPU copy of the particle state (debugging/tools; not for per-frame use).
    std::vector<glm::vec4> downloadPositions() const;
    std::vector<glm::vec4> downloadVelocities() const;

    PbfSettings& settings() { return m_settings; }
    const FluidDomain& domain() const { return m_domain; }
    FluidParticleView particles() const;
    uint32_t particleCount() const { return m_lastCount; } // from readback, a couple of frames old
    uint32_t capacity() const { return m_capacity; }
    double simulationTime() const { return m_pendingFill ? m_waves.baseTime : m_time; }
    // True once particles have been spawned on the GPU (indirect args are valid).
    bool filled() const { return m_filled; }
    float kernelRadius() const { return m_h; }
    bool terrainCovers(const FluidDomain& domain) const;

private:
    void computeKernelConstants();
    void dispatch(VkCommandBuffer cmd, const rhi::Pipeline& pipeline, const void* push, uint32_t pushSize,
                  uint32_t groups);
    void dispatchIndirect(VkCommandBuffer cmd, const rhi::Pipeline& pipeline, const void* push, uint32_t pushSize);
    void scan(VkCommandBuffer cmd, VkDeviceAddress input, VkDeviceAddress output, uint32_t count,
              std::vector<rhi::Buffer>& sums, uint32_t level);
    void allocateScanSums(std::vector<rhi::Buffer>& sums, uint32_t count, const char* name);
    void fillContext(struct SimContextGPU& ctx, float dt) const;
    void uploadContext(VkCommandBuffer cmd, const struct SimContextGPU& ctx);
    void recordShift(VkCommandBuffer cmd, const FluidDomain& from, bool keepOld);

    const rhi::Device& m_device;
    rhi::DeletionQueue& m_deletions;
    PbfSettings m_settings;
    FluidDomain m_domain;
    uint32_t m_capacity = 0;
    uint32_t m_cellCount = 0;
    glm::uvec3 m_grid{0};
    float m_h = 0.0f;
    float m_poly6 = 0.0f, m_spikyGrad = 0.0f, m_mass = 0.0f, m_gradNorm0 = 0.0f;
    glm::vec4 m_terrainInfo{0.0f};
    glm::vec2 m_terrainMin{0.0f}, m_terrainMax{0.0f};
    WaveFieldRef m_waves;

    double m_time = 0.0;
    glm::vec4 m_impulse{0.0f};
    float m_impulseRadius = 0.0f;
    bool m_pendingFill = false;
    std::optional<glm::vec3> m_pendingMove;
    uint32_t m_lastCount = 0;

    struct Pipelines {
        rhi::Pipeline predict, reorder, lambda, delta, velocity, vorticity, finalize, scanLocal, scanAdd, heightQuery;
        rhi::Pipeline shiftMark, shiftCompact, spawn, args;
    } m_pipelines;

    rhi::Buffer m_queryPoints;
    uint32_t m_queryCount = 0;
    std::array<rhi::Buffer, rhi::kFramesInFlight> m_queryResults;
    std::array<bool, rhi::kFramesInFlight> m_queryValid{};
    std::array<double, rhi::kFramesInFlight> m_readbackTime{};
    std::vector<HeightSample> m_samples;

    rhi::Buffer m_context, m_state;
    bool m_filled = false;
    bool m_gridValid = false; // context + cell grid written by a step since the last reallocation
    rhi::Buffer m_pendingTerrain; // staging copy, applied at the next step
    glm::vec4 m_pendingTerrainInfo{0.0f};
    rhi::Buffer m_pos, m_vel, m_sortedPos, m_sortedVel, m_predUnsorted, m_predA, m_predB, m_vorticity;
    rhi::Buffer m_lambda, m_density, m_particleCell, m_particleLocal, m_cellCountBuf, m_cellStart, m_heights;
    std::vector<rhi::Buffer> m_cellScanSums, m_particleScanSums;
};

} // namespace ocean
