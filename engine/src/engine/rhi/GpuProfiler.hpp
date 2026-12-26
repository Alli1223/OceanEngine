#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/rhi/Vk.hpp"

#include <array>
#include <string>
#include <vector>

namespace ocean::rhi {

class Device;

// GPU timings from timestamp queries. One query pool per frame in flight;
// results are read back when that frame slot is reused (its fence has signalled),
// so reading never stalls.
class GpuProfiler : NonMovable {
public:
    explicit GpuProfiler(const Device& device, uint32_t maxScopes = 32);
    ~GpuProfiler();

    void beginFrame(VkCommandBuffer cmd, uint32_t frameIndex);
    uint32_t beginScope(VkCommandBuffer cmd, const char* name);
    void endScope(VkCommandBuffer cmd, uint32_t scope);

    struct Entry {
        std::string name;
        float milliseconds = 0.0f; // exponentially smoothed
    };
    const std::vector<Entry>& results() const { return m_results; }

private:
    struct Slot {
        VkQueryPool pool = VK_NULL_HANDLE;
        std::vector<std::string> names;
        bool pending = false;
    };

    const Device& m_device;
    uint32_t m_maxScopes;
    bool m_enabled;
    float m_periodNs;
    std::array<Slot, kFramesInFlight> m_slots{};
    Slot* m_current = nullptr;
    std::vector<Entry> m_results;
};

// RAII scope: GPU timing + debug label (visible in RenderDoc/Nsight).
class GpuScope : NonMovable {
public:
    GpuScope(GpuProfiler& profiler, const Device& device, VkCommandBuffer cmd, const char* name);
    ~GpuScope();

private:
    GpuProfiler& m_profiler;
    const Device& m_device;
    VkCommandBuffer m_cmd;
    uint32_t m_scope;
};

} // namespace ocean::rhi
