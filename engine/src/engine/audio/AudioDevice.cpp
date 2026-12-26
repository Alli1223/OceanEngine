#include "engine/audio/AudioDevice.hpp"

#include "engine/audio/MiniaudioConfig.h"
#include "engine/audio/Mixer.hpp"
#include "engine/audio/Synth.hpp"
#include "engine/core/Log.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace ocean {

struct AudioDevice::Impl {
    ma_device device{};
};

AudioDevice::AudioDevice(Mixer& mixer) {
    auto impl = std::make_unique<Impl>();
    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format = ma_format_f32;
    config.playback.channels = 2;
    config.sampleRate = static_cast<ma_uint32>(synth::kRate);
    config.pUserData = &mixer;
    config.dataCallback = [](ma_device* device, void* out, const void*, ma_uint32 frames) {
        static_cast<Mixer*>(device->pUserData)->render(static_cast<float*>(out), static_cast<int>(frames));
    };
    if (ma_device_init(nullptr, &config, &impl->device) != MA_SUCCESS) {
        log::warn("No sound card: playing in silence");
        return;
    }
    if (ma_device_start(&impl->device) != MA_SUCCESS) {
        log::warn("The sound card would not start: playing in silence");
        ma_device_uninit(&impl->device);
        return;
    }
    std::array<char, MA_MAX_DEVICE_NAME_LENGTH + 1> name{};
    ma_device_get_name(&impl->device, ma_device_type_playback, name.data(), name.size(), nullptr);
    log::info("Sound: {} ({})", name.data(), ma_get_backend_name(impl->device.pContext->backend));
    m_impl = std::move(impl);
}
AudioDevice::~AudioDevice() {
    if (m_impl) ma_device_uninit(&m_impl->device);
}

AudioRecorder::AudioRecorder(Mixer& mixer, const std::filesystem::path& path) : m_mixer(mixer), m_file(std::fopen(path.string().c_str(), "wb")) {
    if (m_file) header();
    else log::error("Cannot write {}", path.string());
}
AudioRecorder::~AudioRecorder() {
    if (!m_file) return;
    std::rewind(m_file);
    header();
    std::fclose(m_file);
}
void AudioRecorder::header() {
    const auto rate = static_cast<uint32_t>(synth::kRate);
    std::array<char, 44> h{};
    auto u32 = [&](size_t at, uint32_t v) { std::memcpy(h.data() + at, &v, 4); };
    auto u16 = [&](size_t at, uint16_t v) { std::memcpy(h.data() + at, &v, 2); };
    std::memcpy(h.data(), "RIFF", 4), u32(4, 36 + 4 * m_frames), std::memcpy(h.data() + 8, "WAVEfmt ", 8);
    u32(16, 16), u16(20, 1), u16(22, 2), u32(24, rate), u32(28, rate * 4), u16(32, 4), u16(34, 16);
    std::memcpy(h.data() + 36, "data", 4), u32(40, 4 * m_frames);
    std::fwrite(h.data(), 1, h.size(), m_file);
}
void AudioRecorder::advance(float seconds) {
    if (!m_file) return;
    m_owed += static_cast<double>(seconds * synth::kRate);
    const int n = static_cast<int>(m_owed);
    if (n <= 0) return;
    m_owed -= n;
    m_buffer.resize(static_cast<size_t>(n) * 2);
    m_packed.resize(m_buffer.size());
    m_mixer.render(m_buffer.data(), n);
    std::ranges::transform(m_buffer, m_packed.begin(), [](float x) { return static_cast<int16_t>(std::lround(std::clamp(x, -1.0f, 1.0f) * 32767.0f)); });
    m_frames += static_cast<uint32_t>(std::fwrite(m_packed.data(), 4, static_cast<size_t>(n), m_file));
}

} // namespace ocean
