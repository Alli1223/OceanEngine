#pragma once

#include "engine/core/NonCopyable.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <vector>

namespace ocean {

class Mixer;

// Plays the mixer on the default sound card, on a thread of its own.
class AudioDevice : NonMovable {
public:
    explicit AudioDevice(Mixer& mixer);
    ~AudioDevice();
    bool working() const { return m_impl != nullptr; } // false: no sound card; the game goes on in silence

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

// Writes it to a WAV file instead, as fast as it is asked to.
class AudioRecorder : NonMovable {
public:
    AudioRecorder(Mixer& mixer, const std::filesystem::path& path);
    ~AudioRecorder();
    void advance(float seconds);

private:
    void header();
    Mixer& m_mixer;
    std::FILE* m_file = nullptr;
    std::vector<float> m_buffer;
    std::vector<int16_t> m_packed;
    double m_owed = 0.0;
    uint32_t m_frames = 0;
};

} // namespace ocean
