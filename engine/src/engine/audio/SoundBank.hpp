#pragma once

#include "engine/audio/Sounds.hpp"
#include "engine/core/NonCopyable.hpp"

#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace ocean {

class JobSystem;

// Finished sound, 16 bit, brought to the loudness its SoundDef asks for.
// Guard samples at both ends (the other end of a loop, or silence) let the mixer
// read a little outside without checking.
struct SoundData {
    static constexpr size_t kGuard = 64;
    std::vector<int16_t> left, right; // right empty = mono
    size_t length = 0;                // without the guards
    float scale = 1.0f;               // stored value -> sample
    bool loop = false;
};

// Loudness in dB, roughly LUFS: the average of a loop, the loudest tenth of a second of anything else.
float loudness(const synth::Clip& clip, bool loop);

// Makes all sounds in the background when the game starts (about a second).
class SoundBank : NonMovable {
public:
    SoundBank();
    ~SoundBank();

    // Null while it is still being made. The data never changes or moves afterwards.
    const SoundData* get(Sound id, int variant) const {
        return m_ready[slot(id, variant)].load(std::memory_order_acquire);
    }
    bool ready() const { return m_left.load() == 0; }
    void wait() const;
    size_t bytes() const;

private:
    static constexpr size_t kMaxVariants = 12;
    static size_t slot(Sound id, int variant) { return static_cast<size_t>(id) * kMaxVariants + static_cast<size_t>(variant); }

    std::array<SoundData, kSoundCount * kMaxVariants> m_data;
    std::array<std::atomic<const SoundData*>, kSoundCount * kMaxVariants> m_ready{};
    std::atomic<int> m_left{0};
    std::unique_ptr<JobSystem> m_jobs; // last: its threads write to the rest
};

} // namespace ocean
