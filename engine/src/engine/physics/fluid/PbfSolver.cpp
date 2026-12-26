#include "engine/physics/fluid/PbfSolver.hpp"

#include "engine/core/Assert.hpp"
#include "engine/core/Log.hpp"
#include "engine/rhi/Barriers.hpp"
#include "engine/rhi/Device.hpp"
#include "engine/rhi/FrameResources.hpp"
#include "engine/rhi/GpuProfiler.hpp"
#include "engine/world/Heightfield.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <cmath>
#include <cstddef>
#include <cstring>

namespace ocean {

namespace {

constexpr uint32_t kWorkgroupSize = 128; // SIM_WORKGROUP_SIZE in sim_common.glsl
constexpr uint32_t kScanBlock = 512;     // elements per scan workgroup
constexpr uint32_t kMaxParticles = 2'000'000;
constexpr uint32_t kStateWords = 16;

} // namespace

// GPU mirrors of shaders/include/sim_common.glsl. Every member is 16 bytes
// (std430 vec4) or an 8-byte device address, so C++ and GLSL layouts agree.
struct SimParamsGPU {
    glm::vec4 domainMin, domainMax, gravity;
    glm::uvec4 grid;
    glm::vec4 kernel, solver, viscosity, coupling, foam, foam2, terrain, impulse, impulse2, spawn, oldDomainMin,
        oldDomainMax;
};

struct SimContextGPU {
    SimParamsGPU p;
    VkDeviceAddress pos, vel, sortedPos, sortedVel, predUnsorted, predA, predB, vorticity;
    VkDeviceAddress lambda, density, particleCell, particleLocal, cellCount, cellStart, heights, waves, state;
};
static_assert(sizeof(SimParamsGPU) == 16 * 16);
static_assert(offsetof(SimContextGPU, pos) == sizeof(SimParamsGPU));
static_assert(sizeof(SimContextGPU) % 4 == 0 && sizeof(SimContextGPU) <= 65536);

namespace {

struct SimPush {
    VkDeviceAddress ctx, predIn, predOut;
    uint32_t count, pad;
};

struct QueryPush {
    VkDeviceAddress ctx, queries, results;
    uint32_t count, pad;
};

struct ScanPush {
    VkDeviceAddress input, output, blockSums;
    uint32_t count, pad;
};

uint32_t divUp(uint32_t a, uint32_t b) { return (a + b - 1) / b; }

} // namespace

PbfSolver::PbfSolver(const rhi::Device& device, rhi::DeletionQueue& deletions) : m_device(device), m_deletions(deletions) {
    createPipelines();
    m_context = rhi::Buffer(device, sizeof(SimContextGPU), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, rhi::MemoryUsage::GpuOnly,
                            "pbf.context");
    m_state = rhi::Buffer(device, kStateWords * sizeof(uint32_t),
                          VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT |
                              VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                          rhi::MemoryUsage::GpuOnly, "pbf.state");
    // Indirect draws read this before the first fill: it must start as zero particles.
    const std::array<uint32_t, kStateWords> zeros{};
    m_state.upload(device, zeros.data(), sizeof(zeros));
}

void PbfSolver::createPipelines() {
    const rhi::PipelineLayoutDesc simLayout{sizeof(SimPush), {}};
    const rhi::PipelineLayoutDesc scanLayout{sizeof(ScanPush), {}};
    auto& p = m_pipelines;
    p.predict = rhi::createComputePipeline(m_device, "pbf_predict.comp", simLayout);
    p.reorder = rhi::createComputePipeline(m_device, "pbf_reorder.comp", simLayout);
    p.lambda = rhi::createComputePipeline(m_device, "pbf_lambda.comp", simLayout);
    p.delta = rhi::createComputePipeline(m_device, "pbf_delta.comp", simLayout);
    p.velocity = rhi::createComputePipeline(m_device, "pbf_velocity.comp", simLayout);
    p.vorticity = rhi::createComputePipeline(m_device, "pbf_vorticity.comp", simLayout);
    p.finalize = rhi::createComputePipeline(m_device, "pbf_finalize.comp", simLayout);
    p.shiftMark = rhi::createComputePipeline(m_device, "pbf_shift_mark.comp", simLayout);
    p.shiftCompact = rhi::createComputePipeline(m_device, "pbf_shift_compact.comp", simLayout);
    p.spawn = rhi::createComputePipeline(m_device, "pbf_spawn.comp", simLayout);
    p.args = rhi::createComputePipeline(m_device, "pbf_args.comp", simLayout);
    p.scanLocal = rhi::createComputePipeline(m_device, "scan_local.comp", scanLayout);
    p.scanAdd = rhi::createComputePipeline(m_device, "scan_add.comp", scanLayout);
    p.heightQuery = rhi::createComputePipeline(m_device, "pbf_height_query.comp", {sizeof(QueryPush), {}});
}

void PbfSolver::computeKernelConstants() {
    const float d = m_settings.particleSpacing;
    m_h = m_settings.kernelRatio * d;
    const float h = m_h, h2 = h * h;
    const float pi = glm::pi<float>();
    m_poly6 = 315.0f / (64.0f * pi * std::pow(h, 9.0f));
    m_spikyGrad = -45.0f / (pi * std::pow(h, 6.0f));

    // Calibrate against a particle in a perfect lattice at rest spacing: its
    // density defines rho_0 = 1 (which fixes the particle mass), and its
    // constraint-gradient norm sets the scale for relaxation and s_corr.
    double sumW = 0.0, sumGrad2 = 0.0;
    const int n = static_cast<int>(std::ceil(h / d));
    for (int z = -n; z <= n; ++z)
        for (int y = -n; y <= n; ++y)
            for (int x = -n; x <= n; ++x) {
                const glm::vec3 r = d * glm::vec3(x, y, z);
                const float r2 = glm::dot(r, r);
                if (r2 >= h2) continue;
                const float w = h2 - r2;
                sumW += static_cast<double>(m_poly6 * w * w * w);
                const float len = std::sqrt(r2);
                if (len > 0.0f) {
                    const glm::vec3 g = (m_spikyGrad * (h - len) * (h - len) / len) * r;
                    sumGrad2 += static_cast<double>(glm::dot(g, g));
                }
            }
    m_mass = static_cast<float>(1.0 / sumW);
    m_gradNorm0 = static_cast<float>(sumGrad2) * m_mass * m_mass;
}

void PbfSolver::allocateScanSums(std::vector<rhi::Buffer>& sums, uint32_t count, const char* name) {
    for (auto& b : sums) m_deletions.push(std::move(b));
    sums.clear();
    for (uint32_t n = count;;) {
        const uint32_t blocks = divUp(n, kScanBlock);
        sums.emplace_back(m_device, VkDeviceSize{blocks} * 4, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, rhi::MemoryUsage::GpuOnly,
                          name);
        if (blocks <= 1) break;
        n = blocks;
    }
}

void PbfSolver::setTerrain(const Heightfield& terrain) {
    const VkDeviceSize bytes = terrain.heights.size() * sizeof(float);
    m_pendingTerrain = rhi::Buffer(m_device, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, rhi::MemoryUsage::CpuToGpu,
                                   "pbf.terrainStaging");
    std::memcpy(m_pendingTerrain.mapped(), terrain.heights.data(), bytes);
    m_pendingTerrainInfo = {terrain.origin.x, terrain.origin.y, terrain.size, static_cast<float>(terrain.resolution)};
    // Bounds used for coverage checks take effect immediately: callers only move
    // the domain inside the new terrain after this call.
    m_terrainMin = terrain.origin;
    m_terrainMax = terrain.origin + terrain.size;
}

bool PbfSolver::terrainCovers(const FluidDomain& domain) const {
    const float margin = 2.0f * m_h;
    return domain.min.x - margin >= m_terrainMin.x && domain.min.z - margin >= m_terrainMin.y &&
           domain.max.x + margin <= m_terrainMax.x && domain.max.z + margin <= m_terrainMax.y;
}

void PbfSolver::reset(const FluidDomain& domain, const PbfSettings& settings) {
    m_settings = settings;
    m_domain = domain;
    m_gridValid = false; // buffers may be reallocated below
    computeKernelConstants();

    const glm::vec3 size = domain.max - domain.min;
    m_grid = glm::uvec3(glm::ceil(size / m_h));
    m_cellCount = m_grid.x * m_grid.y * m_grid.z;
    // Room for the domain filled up to well above sea level (wave crests).
    const float d = settings.particleSpacing;
    const float waterColumn = std::min(-domain.min.y + 2.0f, size.y);
    m_capacity = std::min(static_cast<uint32_t>(size.x * size.z * waterColumn / (d * d * d)), kMaxParticles);
    log::info("PBF: capacity {} particles, spacing {:.3f} m, h {:.3f} m, grid {}x{}x{} ({} cells)", m_capacity, d, m_h,
              m_grid.x, m_grid.y, m_grid.z, m_cellCount);

    const auto vec4Bytes = VkDeviceSize{m_capacity} * sizeof(glm::vec4);
    const auto u32Bytes = VkDeviceSize{m_capacity} * sizeof(uint32_t);
    const auto storage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    const auto gpu = rhi::MemoryUsage::GpuOnly;
    auto replace = [&](rhi::Buffer& b, VkDeviceSize bytes, const char* name) {
        m_deletions.push(std::move(b));
        b = rhi::Buffer(m_device, bytes, storage, gpu, name);
    };
    replace(m_pos, vec4Bytes, "pbf.pos");
    replace(m_vel, vec4Bytes, "pbf.vel");
    replace(m_sortedPos, vec4Bytes, "pbf.sortedPos");
    replace(m_sortedVel, vec4Bytes, "pbf.sortedVel");
    replace(m_predUnsorted, vec4Bytes, "pbf.predUnsorted");
    replace(m_predA, vec4Bytes, "pbf.predA");
    replace(m_predB, vec4Bytes, "pbf.predB");
    replace(m_vorticity, vec4Bytes, "pbf.vorticity");
    replace(m_lambda, u32Bytes, "pbf.lambda");
    replace(m_density, u32Bytes, "pbf.density");
    replace(m_particleCell, u32Bytes, "pbf.particleCell");
    replace(m_particleLocal, u32Bytes, "pbf.particleLocal");
    replace(m_cellCountBuf, VkDeviceSize{m_cellCount} * 4, "pbf.cellCount");
    replace(m_cellStart, VkDeviceSize{m_cellCount} * 4, "pbf.cellStart");
    allocateScanSums(m_cellScanSums, m_cellCount, "pbf.cellScanSums");
    allocateScanSums(m_particleScanSums, m_capacity, "pbf.particleScanSums");

    m_impulse = glm::vec4(0.0f);
    m_queryValid.fill(false);
    m_pendingFill = true;
    m_pendingMove.reset();
}

void PbfSolver::moveDomain(glm::vec3 newMin) { m_pendingMove = newMin; }

void PbfSolver::addImpulse(glm::vec3 center, float radius, float strength) {
    m_impulse = glm::vec4(center, strength);
    m_impulseRadius = radius;
}

namespace {
std::vector<glm::vec4> download(const rhi::Device& device, const rhi::Buffer& src, uint32_t count) {
    std::vector<glm::vec4> out(count);
    if (count == 0) return out;
    rhi::Buffer staging(device, VkDeviceSize{count} * sizeof(glm::vec4), 0, rhi::MemoryUsage::GpuToCpu, "pbf.readback");
    device.immediateSubmit([&](VkCommandBuffer cmd) {
        rhi::memoryBarrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                           VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
        const VkBufferCopy region{0, 0, staging.size()};
        vkCmdCopyBuffer(cmd, src.handle(), staging.handle(), 1, &region);
    });
    staging.invalidate();
    std::memcpy(out.data(), staging.mapped(), out.size() * sizeof(glm::vec4));
    return out;
}
} // namespace

void PbfSolver::setHeightQueryPoints(std::span<const glm::vec2> points) {
    m_device.waitIdle();
    m_queryCount = static_cast<uint32_t>(points.size());
    m_queryValid.fill(false);
    if (m_queryCount == 0) return;
    std::vector<glm::vec4> padded;
    for (glm::vec2 p : points) padded.emplace_back(p, 0.0f, 0.0f);
    m_queryPoints = rhi::Buffer(m_device, padded.size() * sizeof(glm::vec4), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                rhi::MemoryUsage::GpuOnly, "pbf.queryPoints");
    m_queryPoints.upload(m_device, padded.data(), m_queryPoints.size());
    for (auto& results : m_queryResults)
        results = rhi::Buffer(m_device, VkDeviceSize{3 * m_queryCount + 1} * sizeof(float),
                              VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, rhi::MemoryUsage::GpuToCpu, "pbf.queryResults");
}

void PbfSolver::recordReadbacks(VkCommandBuffer cmd, uint32_t frameIndex) {
    // The query walks the particle grid and context, which only exist after a step.
    if (m_queryCount == 0 || m_capacity == 0 || !m_gridValid) return;
    const QueryPush push{m_context.address(), m_queryPoints.address(), m_queryResults[frameIndex].address(), m_queryCount,
                         0};
    m_pipelines.heightQuery.bind(cmd);
    vkCmdPushConstants(cmd, m_pipelines.heightQuery.layout(), VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
    vkCmdDispatch(cmd, divUp(m_queryCount, 64), 1, 1);
    rhi::memoryBarrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                       VK_PIPELINE_STAGE_2_HOST_BIT, VK_ACCESS_2_HOST_READ_BIT);
    m_queryValid[frameIndex] = true;
    m_readbackTime[frameIndex] = m_time;
}

std::span<const PbfSolver::HeightSample> PbfSolver::heightQueryResults(uint32_t frameIndex) {
    m_samples.clear();
    if (m_queryCount == 0 || !m_queryValid[frameIndex]) return {};
    const rhi::Buffer& results = m_queryResults[frameIndex];
    results.invalidate();
    const auto* data = static_cast<const float*>(results.mapped());
    m_lastCount = static_cast<uint32_t>(data[m_queryCount]);
    for (uint32_t i = 0; i < m_queryCount; ++i)
        m_samples.push_back({{data[m_queryCount + 1 + i], data[2 * m_queryCount + 1 + i]}, data[i]});
    return m_samples;
}

std::vector<glm::vec4> PbfSolver::downloadPositions() const { return download(m_device, m_pos, m_lastCount); }
std::vector<glm::vec4> PbfSolver::downloadVelocities() const { return download(m_device, m_vel, m_lastCount); }

FluidParticleView PbfSolver::particles() const {
    FluidParticleView v;
    v.positions = m_pos.address();
    v.velocities = m_vel.address();
    v.indirectBuffer = m_state.handle();
    v.indirectOffset = 4 * sizeof(uint32_t);
    v.state = m_state.address();
    v.capacity = m_capacity;
    v.spacing = m_settings.particleSpacing;
    return v;
}

void PbfSolver::dispatch(VkCommandBuffer cmd, const rhi::Pipeline& pipeline, const void* push, uint32_t pushSize,
                         uint32_t groups) {
    pipeline.bind(cmd);
    vkCmdPushConstants(cmd, pipeline.layout(), VK_SHADER_STAGE_COMPUTE_BIT, 0, pushSize, push);
    vkCmdDispatch(cmd, groups, 1, 1);
    rhi::computeToComputeBarrier(cmd);
}

void PbfSolver::dispatchIndirect(VkCommandBuffer cmd, const rhi::Pipeline& pipeline, const void* push,
                                 uint32_t pushSize) {
    pipeline.bind(cmd);
    vkCmdPushConstants(cmd, pipeline.layout(), VK_SHADER_STAGE_COMPUTE_BIT, 0, pushSize, push);
    vkCmdDispatchIndirect(cmd, m_state.handle(), sizeof(uint32_t));
    rhi::computeToComputeBarrier(cmd);
}

void PbfSolver::scan(VkCommandBuffer cmd, VkDeviceAddress input, VkDeviceAddress output, uint32_t count,
                     std::vector<rhi::Buffer>& sums, uint32_t level) {
    const uint32_t blocks = divUp(count, kScanBlock);
    const VkDeviceAddress sumsAddress = sums[level].address();
    const ScanPush local{input, output, sumsAddress, count, 0};
    dispatch(cmd, m_pipelines.scanLocal, &local, sizeof(local), blocks);
    if (blocks > 1) {
        scan(cmd, sumsAddress, sumsAddress, blocks, sums, level + 1);
        const ScanPush add{0, output, sumsAddress, count, 0};
        dispatch(cmd, m_pipelines.scanAdd, &add, sizeof(add), blocks);
    }
}

void PbfSolver::fillContext(SimContextGPU& ctx, float dt) const {
    const PbfSettings& s = m_settings;
    const float dq = s.artificialPressureDq * m_h;
    const float wdq = m_poly6 * std::pow(m_h * m_h - dq * dq, 3.0f);
    SimParamsGPU& p = ctx.p;
    p.domainMin = glm::vec4(m_domain.min, m_h);
    p.domainMax = glm::vec4(m_domain.max, 0.5f * s.particleSpacing);
    p.gravity = glm::vec4(s.gravity, dt);
    p.grid = glm::uvec4(m_grid, m_capacity);
    p.kernel = glm::vec4(m_poly6, m_spikyGrad, m_mass, 1.0f / m_h);
    p.solver = glm::vec4(s.relaxation * m_gradNorm0, s.artificialPressure / m_gradNorm0, 1.0f / wdq, s.maxSpeed);
    p.viscosity = glm::vec4(s.xsphViscosity, s.vorticity, s.terrainFriction, s.overRelaxation);
    p.coupling = glm::vec4(s.boundaryWidth, s.boundaryStrength, static_cast<float>(m_time - m_waves.baseTime),
                           static_cast<float>(m_waves.count));
    p.foam = glm::vec4(s.foamRate, s.foamDecay, s.foamTrappedAirMin, s.foamTrappedAirMax);
    p.foam2 = glm::vec4(s.foamEnergyMin, s.foamEnergyMax, 0.0f, 0.0f);
    p.terrain = m_terrainInfo;
    p.impulse = m_impulse;
    p.impulse2 = glm::vec4(m_impulseRadius, 0.0f, 0.0f, 0.0f);
    const glm::uvec3 lattice = glm::uvec3(glm::ceil((m_domain.max - m_domain.min) / s.particleSpacing));
    p.spawn = glm::vec4(s.particleSpacing, static_cast<float>(lattice.x), static_cast<float>(lattice.y),
                        static_cast<float>(lattice.z));
    ctx.pos = m_pos.address();
    ctx.vel = m_vel.address();
    ctx.sortedPos = m_sortedPos.address();
    ctx.sortedVel = m_sortedVel.address();
    ctx.predUnsorted = m_predUnsorted.address();
    ctx.predA = m_predA.address();
    ctx.predB = m_predB.address();
    ctx.vorticity = m_vorticity.address();
    ctx.lambda = m_lambda.address();
    ctx.density = m_density.address();
    ctx.particleCell = m_particleCell.address();
    ctx.particleLocal = m_particleLocal.address();
    ctx.cellCount = m_cellCountBuf.address();
    ctx.cellStart = m_cellStart.address();
    ctx.heights = m_heights.address();
    ctx.waves = m_waves.components;
    ctx.state = m_state.address();
}

void PbfSolver::uploadContext(VkCommandBuffer cmd, const SimContextGPU& ctx) {
    // Previous readers of the context must finish before it is overwritten.
    rhi::memoryBarrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_READ_BIT,
                       VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    vkCmdUpdateBuffer(cmd, m_context.handle(), 0, sizeof(ctx), &ctx);
    rhi::memoryBarrier(cmd, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                       VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                       VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
}

void PbfSolver::recordShift(VkCommandBuffer cmd, const FluidDomain& from, bool keepOld) {
    SimContextGPU ctx{};
    fillContext(ctx, 0.0f);
    ctx.p.oldDomainMin = glm::vec4(from.min, keepOld ? 1.0f : 0.0f);
    ctx.p.oldDomainMax = glm::vec4(from.max, 0.0f);
    uploadContext(cmd, ctx);

    const VkDeviceAddress context = m_context.address();
    SimPush push{context, 0, 0, m_capacity, 0};
    const uint32_t capacityGroups = divUp(m_capacity, kWorkgroupSize);
    dispatch(cmd, m_pipelines.shiftMark, &push, sizeof(push), capacityGroups);
    scan(cmd, m_particleCell.address(), m_particleLocal.address(), m_capacity, m_particleScanSums, 0);
    dispatch(cmd, m_pipelines.shiftCompact, &push, sizeof(push), capacityGroups);
    const uint32_t latticeCount = static_cast<uint32_t>(ctx.p.spawn.y * ctx.p.spawn.z * ctx.p.spawn.w);
    push.count = latticeCount;
    dispatch(cmd, m_pipelines.spawn, &push, sizeof(push), divUp(latticeCount, kWorkgroupSize));
    dispatch(cmd, m_pipelines.args, &push, sizeof(push), 1);

    // Compacted + spawned particles live in the sorted buffers: swap roles.
    std::swap(m_pos, m_sortedPos);
    std::swap(m_vel, m_sortedVel);
}

void PbfSolver::step(VkCommandBuffer cmd, rhi::GpuProfiler& profiler, float dt) {
    if (m_capacity == 0 || m_waves.components == 0) return;
    rhi::GpuScope scope(profiler, m_device, cmd, "Fluid simulation");
    const PbfSettings& s = m_settings;

    // Previous readers of the particle state (last frame's rendering) must finish
    // before it is modified.
    rhi::memoryBarrier(cmd,
                       VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT |
                           VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT,
                       VK_ACCESS_2_NONE, VK_PIPELINE_STAGE_2_TRANSFER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                       VK_ACCESS_2_TRANSFER_WRITE_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);

    if (m_pendingTerrain) {
        if (!m_heights || m_heights.size() != m_pendingTerrain.size()) {
            m_deletions.push(std::move(m_heights));
            m_heights = rhi::Buffer(m_device, m_pendingTerrain.size(), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                    rhi::MemoryUsage::GpuOnly, "pbf.heights");
        }
        const VkBufferCopy region{0, 0, m_pendingTerrain.size()};
        vkCmdCopyBuffer(cmd, m_pendingTerrain.handle(), m_heights.handle(), 1, &region);
        m_deletions.push(std::move(m_pendingTerrain));
        m_terrainInfo = m_pendingTerrainInfo;
    }

    if (m_pendingFill) {
        vkCmdFillBuffer(cmd, m_state.handle(), 0, VK_WHOLE_SIZE, 0);
        m_time = m_waves.baseTime;
    }
    if (m_pendingFill || m_pendingMove) {
        const FluidDomain from = m_domain;
        if (m_pendingMove) {
            const glm::vec3 size = m_domain.size();
            m_domain.min = *m_pendingMove;
            m_domain.max = *m_pendingMove + size;
        }
        rhi::memoryBarrier(cmd, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                           VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                           VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
        recordShift(cmd, from, !m_pendingFill);
        if (m_pendingFill) m_filled = true;
        m_pendingFill = false;
        m_pendingMove.reset();
    }

    SimContextGPU ctx{};
    fillContext(ctx, dt);
    m_impulse = glm::vec4(0.0f); // one-shot
    uploadContext(cmd, ctx);
    rhi::memoryBarrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                       VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                       VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT);
    vkCmdFillBuffer(cmd, m_cellCountBuf.handle(), 0, VK_WHOLE_SIZE, 0);
    rhi::memoryBarrier(cmd, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                       VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                       VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);

    const VkDeviceAddress context = m_context.address();
    auto simPush = [&](VkDeviceAddress in, VkDeviceAddress out) { return SimPush{context, in, out, m_capacity, 0}; };

    SimPush push = simPush(0, 0);
    dispatchIndirect(cmd, m_pipelines.predict, &push, sizeof(push));
    scan(cmd, m_cellCountBuf.address(), m_cellStart.address(), m_cellCount, m_cellScanSums, 0);
    push = simPush(0, m_predA.address());
    dispatchIndirect(cmd, m_pipelines.reorder, &push, sizeof(push));

    VkDeviceAddress current = m_predA.address(), other = m_predB.address();
    for (int it = 0; it < s.solverIterations; ++it) {
        push = simPush(current, 0);
        dispatchIndirect(cmd, m_pipelines.lambda, &push, sizeof(push));
        push = simPush(current, other);
        dispatchIndirect(cmd, m_pipelines.delta, &push, sizeof(push));
        std::swap(current, other);
    }

    push = simPush(current, 0);
    dispatchIndirect(cmd, m_pipelines.velocity, &push, sizeof(push));
    dispatchIndirect(cmd, m_pipelines.vorticity, &push, sizeof(push));
    dispatchIndirect(cmd, m_pipelines.finalize, &push, sizeof(push));

    m_time += static_cast<double>(dt);
    m_gridValid = true;
}

} // namespace ocean
