#include "engine/rhi/GpuProfiler.hpp"

#include "engine/rhi/Device.hpp"

#include <algorithm>

namespace ocean::rhi {

GpuProfiler::GpuProfiler(const Device& device, uint32_t maxScopes)
    : m_device(device), m_maxScopes(maxScopes), m_enabled(device.timestampsSupported()),
      m_periodNs(device.properties().limits.timestampPeriod) {
    if (!m_enabled) return;
    for (Slot& slot : m_slots) {
        VkQueryPoolCreateInfo info{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        info.queryType = VK_QUERY_TYPE_TIMESTAMP;
        info.queryCount = maxScopes * 2;
        VK_CHECK(vkCreateQueryPool(device.handle(), &info, nullptr, &slot.pool));
        vkResetQueryPool(device.handle(), slot.pool, 0, info.queryCount);
    }
}

GpuProfiler::~GpuProfiler() {
    for (Slot& slot : m_slots)
        if (slot.pool) vkDestroyQueryPool(m_device.handle(), slot.pool, nullptr);
}

void GpuProfiler::beginFrame(VkCommandBuffer cmd, uint32_t frameIndex) {
    if (!m_enabled) return;
    Slot& slot = m_slots[frameIndex];
    if (slot.pending && !slot.names.empty()) {
        std::vector<uint64_t> stamps(slot.names.size() * 2);
        const VkResult r = vkGetQueryPoolResults(m_device.handle(), slot.pool, 0,
                                                 static_cast<uint32_t>(stamps.size()),
                                                 stamps.size() * sizeof(uint64_t), stamps.data(),
                                                 sizeof(uint64_t), VK_QUERY_RESULT_64_BIT);
        if (r == VK_SUCCESS) {
            for (std::size_t i = 0; i < slot.names.size(); ++i) {
                const float ms = static_cast<float>(stamps[i * 2 + 1] - stamps[i * 2]) * m_periodNs * 1e-6f;
                auto it = std::ranges::find(m_results, slot.names[i], &Entry::name);
                if (it == m_results.end()) m_results.push_back({slot.names[i], ms});
                else it->milliseconds += (ms - it->milliseconds) * 0.05f;
            }
        }
    }
    vkCmdResetQueryPool(cmd, slot.pool, 0, m_maxScopes * 2);
    slot.names.clear();
    slot.pending = true;
    m_current = &slot;
}

uint32_t GpuProfiler::beginScope(VkCommandBuffer cmd, const char* name) {
    if (!m_enabled || !m_current || m_current->names.size() >= m_maxScopes) return UINT32_MAX;
    const auto index = static_cast<uint32_t>(m_current->names.size());
    m_current->names.emplace_back(name);
    vkCmdWriteTimestamp2(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, m_current->pool, index * 2);
    return index;
}

void GpuProfiler::endScope(VkCommandBuffer cmd, uint32_t scope) {
    if (scope == UINT32_MAX || !m_current) return;
    vkCmdWriteTimestamp2(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, m_current->pool, scope * 2 + 1);
}

GpuScope::GpuScope(GpuProfiler& profiler, const Device& device, VkCommandBuffer cmd, const char* name)
    : m_profiler(profiler), m_device(device), m_cmd(cmd) {
    m_device.beginLabel(cmd, name);
    m_scope = m_profiler.beginScope(cmd, name);
}

GpuScope::~GpuScope() {
    m_profiler.endScope(m_cmd, m_scope);
    m_device.endLabel(m_cmd);
}

} // namespace ocean::rhi
