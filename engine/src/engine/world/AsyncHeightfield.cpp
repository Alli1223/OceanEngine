#include "engine/world/AsyncHeightfield.hpp"

#include "engine/core/JobSystem.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <algorithm>
#include <chrono>
#include <thread>

namespace ocean {

bool AsyncHeightfield::ready() const {
    std::scoped_lock lock(m_state->mutex);
    return m_state->result != nullptr;
}

void AsyncHeightfield::request(std::shared_ptr<const WorldGenerator> world, glm::vec2 origin, float size,
                               uint32_t resolution, uint32_t bands,
                               std::function<void(const Heightfield&)> finish) {
    if (busy()) return;
    auto hf = std::make_shared<Heightfield>();
    hf->resolution = resolution;
    hf->origin = origin;
    hf->size = size;
    hf->heights.resize(size_t{resolution} * resolution);
    bands = std::max(1u, std::min(bands, resolution));
    m_state->bandsLeft = static_cast<int>(bands);
    m_state->inFlight += static_cast<int>(bands);
    const uint32_t rows = (resolution + bands - 1) / bands;
    for (uint32_t b = 0; b < bands; ++b) {
        const uint32_t r0 = std::min(resolution, b * rows), r1 = std::min(resolution, r0 + rows);
        // The job owns shared state, so it stays valid even if this object is destroyed first.
        m_jobs.submit([state = m_state, world, hf, r0, r1, finish] {
            world->fillHeightfield(*hf, r0, r1);
            if (--state->bandsLeft == 0) {
                if (finish) finish(*hf);
                std::scoped_lock lock(state->mutex);
                state->result = std::make_unique<Heightfield>(std::move(*hf));
            }
            --state->inFlight;
        });
    }
}

std::unique_ptr<Heightfield> AsyncHeightfield::take() {
    std::scoped_lock lock(m_state->mutex);
    return std::move(m_state->result);
}

void AsyncHeightfield::wait() const {
    while (m_state->inFlight.load() > 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

void AsyncHeightfield::discard() {
    wait();
    std::scoped_lock lock(m_state->mutex);
    m_state->result.reset();
}

} // namespace ocean
