#include "engine/physics/ocean/OceanSimulation.hpp"

#include "engine/core/JobSystem.hpp"
#include "engine/core/Log.hpp"
#include "engine/rhi/Device.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <thread>
#include <vector>

namespace ocean {

namespace {
constexpr uint32_t kMaxWaveComponents = 160;
}

OceanSimulation::OceanSimulation(const rhi::Device& device, rhi::DeletionQueue& deletions, JobSystem& jobs,
                                 std::shared_ptr<const WorldGenerator> world, uint32_t seed)
    : m_device(device), m_jobs(jobs), m_world(std::move(world)), m_seed(seed), m_window(jobs) {
    m_solver = std::make_unique<PbfSolver>(device, deletions);
    for (auto& b : m_waveBuffers)
        b = rhi::Buffer(device, kMaxWaveComponents * sizeof(WaveComponentGPU), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        rhi::MemoryUsage::CpuToGpu, "ocean.waves");
    m_waves.generate(seed, WaveSpectrumSettings{});

    // Surface probes on a grid over the domain (fractions of its extent): they
    // measure how high the particle water stands relative to the wave field.
    std::vector<glm::vec2> probes;
    for (int z = 0; z < 9; ++z)
        for (int x = 0; x < 9; ++x)
            probes.emplace_back(0.04f + 0.92f * static_cast<float>(x) / 8.0f, 0.04f + 0.92f * static_cast<float>(z) / 8.0f);
    m_solver->setHeightQueryPoints(probes);
}

OceanSimulation::~OceanSimulation() { m_window.wait(); }

void OceanSimulation::setWorld(std::shared_ptr<const WorldGenerator> world, uint32_t seed) {
    m_window.discard();
    m_world = std::move(world);
    m_seed = seed;
    m_waves.generate(seed, m_waves.settings());
    m_hasWindow = false;
    m_started = false;
}

void OceanSimulation::setWaveSettings(const WaveSpectrumSettings& settings) { m_waves.generate(m_seed, settings); }

void OceanSimulation::resetParticles(const PbfSettings& settings) {
    m_pbfSettings = settings;
    m_started = false; // re-filled at the next beginFrame from the wave field
}

FluidDomain OceanSimulation::domainAt(glm::vec2 minXZ) const {
    const float size = 2.0f * m_settings.domainHalfSize;
    FluidDomain d;
    d.min = {minXZ.x, m_settings.domainBottom, minXZ.y};
    d.max = {minXZ.x + size, m_settings.domainTop, minXZ.y + size};
    return d;
}

void OceanSimulation::requestTerrainWindow(glm::vec2 center) {
    const float spacing = m_settings.terrainSpacing;
    // Snap so consecutive windows sample identical world positions.
    center = glm::round(center / spacing) * spacing;
    const auto resolution = static_cast<uint32_t>(m_settings.terrainWindow / spacing) + 1;
    const float size = spacing * static_cast<float>(resolution - 1);
    m_windowCenter = center;
    m_window.request(m_world, center - 0.5f * size, size, resolution);
}

void OceanSimulation::update(glm::vec3 cam, glm::vec3 forward, float dt) {
    m_shiftTimer += dt;
    const OceanSimulationSettings& s = m_settings;

    // Point of interest: where the view ray meets the sea, kept within a band
    // in front of the camera so the detailed water is always in view.
    glm::vec2 fwd{forward.x, forward.z};
    const float fwdLen = glm::length(fwd);
    fwd = fwdLen > 1e-3f ? fwd / fwdLen : glm::vec2(1.0f, 0.0f);
    float ahead = s.focusMaxDistance;
    if (forward.y < -0.02f && cam.y > 0.0f) ahead = (cam.y / -forward.y) * fwdLen;
    ahead = std::clamp(ahead, s.focusMinDistance, s.focusMaxDistance);
    const glm::vec2 focus = glm::vec2(cam.x, cam.z) + fwd * ahead;
    m_focus = {focus.x, 0.0f, focus.y};

    if (!s.particles || (!s.followCamera && m_started)) return;
    m_targetMin = glm::round((focus - s.domainHalfSize) / s.shiftStep) * s.shiftStep;
    const glm::vec2 targetCenter = m_targetMin + s.domainHalfSize;

    // Stream the collision terrain ahead of the domain.
    const float reach = 0.5f * s.terrainWindow - s.domainHalfSize - 2.0f * s.shiftStep;
    const glm::vec2 offset = glm::abs(targetCenter - m_windowCenter);
    const bool needWindow = !m_hasWindow || std::max(offset.x, offset.y) > reach;
    if (needWindow && !m_window.busy() && !m_window.ready()) requestTerrainWindow(targetCenter);
}

void OceanSimulation::beginFrame(uint32_t frameIndex, float surfaceOffset, float dt) {
    // Without the solver's fixed steps the sea advances by the exact frame time.
    m_time = m_started ? m_solver->simulationTime() : m_clock ? *m_clock : m_time + static_cast<double>(dt);
    m_clock.reset();
    if (!m_settings.particles) m_started = false;
    if (auto window = m_window.take()) {
        m_solver->setTerrain(*window);
        m_hasWindow = true;
    }

    // This frame's wave phases (double-precision clock -> float phases).
    m_waveBaseTime = m_time;
    m_waves.setTime(m_waveBaseTime);
    const auto gpu = m_waves.gpuData();
    const size_t count = std::min<size_t>(gpu.size(), kMaxWaveComponents);
    std::memcpy(m_waveBuffers[frameIndex].mapped(), gpu.data(), count * sizeof(WaveComponentGPU));
    m_solver->setWaveField({m_waveBuffers[frameIndex].address(), std::min(static_cast<uint32_t>(count), m_waves.fairCount()), m_waveBaseTime});

    if (!m_settings.particles) return;
    if (m_hasWindow) {
        const FluidDomain target = domainAt(m_targetMin);
        if (!m_started) {
            if (m_solver->terrainCovers(target)) {
                m_solver->reset(target, m_pbfSettings);
                m_started = true;
                m_shiftTimer = 0.0f;
            }
        } else if (m_shiftTimer >= m_settings.minShiftInterval) {
            const glm::vec3 current = m_solver->domain().min;
            const bool moved = std::abs(current.x - target.min.x) > 1e-3f || std::abs(current.z - target.min.z) > 1e-3f;
            if (moved && m_solver->terrainCovers(target)) {
                // Large jumps (teleports) re-fill; small ones keep the overlapping water.
                m_solver->moveDomain(target.min);
                m_shiftTimer = 0.0f;
            }
        }
    }
    updateSeaLevel(frameIndex, surfaceOffset, dt);
}

void OceanSimulation::step(VkCommandBuffer cmd, rhi::GpuProfiler& profiler, float dt) {
    if (m_started) m_solver->step(cmd, profiler, dt);
}

void OceanSimulation::endFrame(VkCommandBuffer cmd, uint32_t frameIndex) {
    if (m_started) m_solver->recordReadbacks(cmd, frameIndex);
}

void OceanSimulation::updateSeaLevel(uint32_t frameIndex, float surfaceOffset, float dt) {
    const auto samples = m_solver->heightQueryResults(frameIndex);
    if (samples.empty()) return;
    const float timeOffset = static_cast<float>(m_solver->readbackTime(frameIndex) - m_waveBaseTime);
    std::vector<float> offsets;
    for (const auto& s : samples) {
        if (s.height < -1e8f) continue;
        offsets.push_back(s.height + surfaceOffset - m_waves.heightAt(s.xz, timeOffset));
    }
    if (offsets.size() < 6) return;
    // Median: robust against breaking waves, splashes and wave set-up near shores.
    std::nth_element(offsets.begin(), offsets.begin() + static_cast<std::ptrdiff_t>(offsets.size() / 2), offsets.end());
    const float target = std::clamp(offsets[offsets.size() / 2], -0.5f, 1.0f);
    m_seaLevelOffset += (target - m_seaLevelOffset) * std::min(dt * 0.7f, 1.0f);
}

} // namespace ocean
