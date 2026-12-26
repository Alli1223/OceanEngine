#pragma once

#include "engine/core/NonCopyable.hpp"

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <stop_token>
#include <thread>
#include <vector>

namespace ocean {

// Minimal thread pool for background work (terrain generation, etc.). Jobs must
// not touch Vulkan objects; they produce CPU data that the main thread uploads.
class JobSystem : NonMovable {
public:
    explicit JobSystem(unsigned threadCount = 0);
    ~JobSystem();

    void submit(std::function<void()> job);
    size_t pending() const;

private:
    void worker(std::stop_token stop);

    mutable std::mutex m_mutex;
    std::condition_variable_any m_cv;
    std::deque<std::function<void()>> m_queue;
    std::vector<std::jthread> m_threads;
};

} // namespace ocean
