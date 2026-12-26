#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/world/Heightfield.hpp"

#include <glm/vec2.hpp>

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>

namespace ocean {

class JobSystem;
class WorldGenerator;

// Generates a world heightfield on worker threads (split into row bands).
// `finish` runs on a worker once all rows are filled, before the result is published.
// One request at a time; poll take() from the main thread.
class AsyncHeightfield : NonMovable {
public:
    explicit AsyncHeightfield(JobSystem& jobs) : m_jobs(jobs) {}
    ~AsyncHeightfield() { wait(); }

    bool busy() const { return m_state->inFlight.load() > 0; }
    bool ready() const;
    void request(std::shared_ptr<const WorldGenerator> world, glm::vec2 origin, float size, uint32_t resolution,
                 uint32_t bands = 8, std::function<void(const Heightfield&)> finish = {});
    std::unique_ptr<Heightfield> take();
    void wait() const;
    void discard();

private:
    struct State {
        std::mutex mutex;
        std::unique_ptr<Heightfield> result;
        std::atomic<int> inFlight{0};
        std::atomic<int> bandsLeft{0};
    };
    JobSystem& m_jobs;
    std::shared_ptr<State> m_state = std::make_shared<State>();
};

} // namespace ocean
