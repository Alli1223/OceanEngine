#include "engine/audio/Reverb.hpp"

#include "engine/audio/Synth.hpp"

#include <cmath>

namespace ocean {

using synth::kPi;
using synth::kRate;

Reverb::Reverb(float size, float seconds, float damping) {
    constexpr std::array<float, kLines> kMs{31.3f, 37.9f, 42.1f, 47.7f, 54.3f, 61.9f, 68.3f, 76.1f};
    for (size_t i = 0; i < kLines; ++i) {
        Line& l = m_lines[i];
        l.length = kMs[i] * size * 0.001f * kRate;
        l.buffer.assign(static_cast<size_t>(l.length) + 40, 0.0f);
        l.phase = static_cast<float>(i) * 0.7f;
        l.rate = 2.0f * kPi * (0.23f + 0.07f * static_cast<float>(i)) / kRate;
    }
    constexpr std::array<float, 4> kDiffuse{4.7f, 11.3f, 5.3f, 10.1f};
    for (size_t i = 0; i < 4; ++i) m_diffuse[i].buffer.assign(static_cast<size_t>(kDiffuse[i] * std::sqrt(size) * 0.001f * kRate) + 1, 0.0f);
    set(seconds, damping);
}

void Reverb::set(float seconds, float damping) {
    for (Line& l : m_lines) l.feedback = std::pow(10.0f, -3.0f * l.length / kRate / std::max(seconds, 0.05f));
    m_damping = 1.0f - std::exp(-2.0f * kPi * damping / kRate);
}

float Reverb::Allpass::process(float x) {
    const float delayed = buffer[at], v = x - 0.6f * delayed;
    buffer[at] = v;
    at = at + 1 < buffer.size() ? at + 1 : 0;
    return delayed + 0.6f * v;
}

void Reverb::process(const float* inLeft, const float* inRight, float* outLeft, float* outRight, int n, float gain) {
    for (int i = 0; i < n; ++i) {
        const float l = m_diffuse[1].process(m_diffuse[0].process(inLeft[i])), r = m_diffuse[3].process(m_diffuse[2].process(inRight[i]));
        std::array<float, kLines> tap;
        float sum = 0.0f;
        for (size_t k = 0; k < kLines; ++k) {
            Line& line = m_lines[k];
            // The echoes drift very slightly: no metallic ringing
            line.phase += line.rate;
            if (line.phase > 2.0f * kPi) line.phase -= 2.0f * kPi;
            const float p = line.phase / kPi - 1.0f, wave = 4.0f * p * (1.0f - std::abs(p));
            const float back = line.length + 6.0f * wave, size = static_cast<float>(line.buffer.size());
            float from = static_cast<float>(line.at) - back;
            if (from < 0.0f) from += size;
            const auto a = static_cast<size_t>(from), b = a + 1 < line.buffer.size() ? a + 1 : 0;
            const float t = from - static_cast<float>(a);
            const float x = line.buffer[a] + (line.buffer[b] - line.buffer[a]) * t;
            line.low += (x - line.low) * m_damping;
            tap[k] = line.low * line.feedback;
            sum += tap[k];
        }
        outLeft[i] += gain * (tap[0] - tap[2] + tap[4] - tap[6]);
        outRight[i] += gain * (tap[1] - tap[3] + tap[5] - tap[7]);
        sum *= 2.0f / static_cast<float>(kLines); // Householder: loses nothing, mixes everything
        for (size_t k = 0; k < kLines; ++k) {
            Line& line = m_lines[k];
            line.buffer[line.at] = tap[k] - sum + (k % 2 ? r : l) + 1e-18f;
            line.at = line.at + 1 < line.buffer.size() ? line.at + 1 : 0;
        }
    }
}

} // namespace ocean
