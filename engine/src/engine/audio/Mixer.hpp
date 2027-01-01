#pragma once

#include "engine/audio/Reverb.hpp"
#include "engine/audio/SoundBank.hpp"

#include <glm/vec3.hpp>

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>

namespace ocean {

using VoiceId = uint32_t; // 0 = none

// How a voice should sound right now. Changes are smoothed.
struct VoiceState {
    float gain = 1.0f, pitch = 1.0f;
    glm::vec3 position{0.0f}; // relative to the listener: x = right, y = up, z = ahead
    float cutoff = 20000.0f;  // Hz: walls, distance and water take the high notes
    float reverb = 0.0f;
    float from = -1.0f; // for a loop that begins: seconds into it; < 0: anywhere
};

struct MixerSettings {
    float volume = 0.8f;
    std::array<float, kSoundGroupCount> groups{1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    float reverb = 1.0f;
    bool muted = false;
};

// Surroundings of the listener.
struct Acoustics {
    float room = 0.0f; // 0 = under the open sky, 1 = in a room
    float open = 0.3f; // how much the land around throws back (outdoors)
};

// Mixes everything that is playing into stereo. play(), set(), stop() are called
// from the game's thread, render() from the sound card's; neither waits for the
// other for longer than it takes to swap a list.
class Mixer : NonMovable {
public:
    static constexpr int kMaxVoices = 96;

    explicit Mixer(const SoundBank& bank) : m_bank(bank), m_voices(kMaxVoices) {}

    // 0 if the sound isn't made yet. Loops start anywhere in the loop, faded in.
    VoiceId play(Sound id, int variant, const VoiceState& state);
    void set(VoiceId voice, const VoiceState& state);
    void stop(VoiceId voice); // fades out
    void stopAll();
    void configure(const MixerSettings& settings, const Acoustics& acoustics);

    void render(float* stereo, int frames); // interleaved, 48 kHz

    int voices() const { return m_active.load(std::memory_order_relaxed); }
    float level() const { return m_level.load(std::memory_order_relaxed); } // recent peak of the output, 1 = full scale
    float load() const { return m_load.load(std::memory_order_relaxed); }    // share of the time available that mixing takes

private:
    static constexpr int kBlock = 128;
    struct Command {
        enum class Kind : uint8_t { Play, Set, Stop, StopAll } kind;
        VoiceId voice;
        const SoundData* data;
        SoundGroup group;
        VoiceState state;
    };
    struct Ear {
        float gain = 0.0f, delay = 0.0f, open = 1.0f; // open: coefficient of the low-pass
        float low1 = 0.0f, low2 = 0.0f;
    };
    struct Voice {
        VoiceId id = 0;
        const SoundData* data = nullptr;
        SoundGroup group = SoundGroup::Sea;
        VoiceState state;
        double at = 0.0;
        float pitch = 1.0f, fade = 0.0f, reverb = 0.0f; // where the smoothing has got to
        bool stopping = false, fresh = true;
        std::array<Ear, 2> ears;
    };
    void apply(const Command& command);
    bool mix(Voice& voice, int n); // false when it has ended
    void master(float* stereo, int n);

    const SoundBank& m_bank;
    std::mutex m_mutex; // of the next two
    std::vector<Command> m_commands;
    MixerSettings m_settings;
    Acoustics m_acoustics;
    VoiceId m_next = 1; // game thread

    // Sound thread only
    std::vector<Command> m_taken;
    MixerSettings m_now;
    Acoustics m_around;
    std::vector<Voice> m_voices;
    std::array<float, kSoundGroupCount> m_groups{};
    std::array<std::array<float, kBlock>, 2> m_dry{}, m_send{};
    Reverb m_room{0.34f, 0.42f, 4200.0f}, m_outdoors{1.75f, 2.3f, 1900.0f};
    float m_volume = 0.0f, m_roomGain = 0.0f, m_openGain = 0.0f;
    // Master: gentle compression, then a limiter that sees peaks coming
    static constexpr int kLookAhead = 96;
    std::array<std::array<float, kLookAhead>, 2> m_delay{};
    int m_delayAt = 0;
    float m_power = 0.0f, m_duck = 1.0f, m_limit = 1.0f, m_hold = 0.0f;
    int m_holdFor = 0;
    std::array<float, 2> m_dcIn{}, m_dcOut{};

    std::atomic<int> m_active{0};
    std::atomic<float> m_level{0.0f}, m_load{0.0f};
};

} // namespace ocean
