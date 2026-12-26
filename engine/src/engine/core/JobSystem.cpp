#include "engine/core/JobSystem.hpp"

#include "engine/core/Log.hpp"

#include <algorithm>
#include <exception>

namespace ocean {

JobSystem::JobSystem(unsigned threadCount) {
    if (threadCount == 0) threadCount = std::clamp(std::thread::hardware_concurrency() / 2, 1u, 8u);
    for (unsigned i = 0; i < threadCount; ++i)
        m_threads.emplace_back([this](std::stop_token stop) { worker(stop); });
}

JobSystem::~JobSystem() {
    for (auto& t : m_threads) t.request_stop();
    m_cv.notify_all();
    m_threads.clear(); // joins
}

void JobSystem::submit(std::function<void()> job) {
    {
        std::scoped_lock lock(m_mutex);
        m_queue.push_back(std::move(job));
    }
    m_cv.notify_one();
}

size_t JobSystem::pending() const {
    std::scoped_lock lock(m_mutex);
    return m_queue.size();
}

void JobSystem::worker(std::stop_token stop) {
    while (true) {
        std::function<void()> job;
        {
            std::unique_lock lock(m_mutex);
            if (!m_cv.wait(lock, stop, [&] { return !m_queue.empty(); })) return;
            job = std::move(m_queue.front());
            m_queue.pop_front();
        }
        try {
            job();
        } catch (const std::exception& e) {
            log::error("Job failed: {}", e.what());
        }
    }
}

} // namespace ocean
