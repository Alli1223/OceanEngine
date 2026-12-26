#pragma once

#include "engine/core/Hash.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

// Building blocks for making sounds out of nothing: noise, filters, ringing
// modes and bubbles. Used once per sound, when the bank is filled (sounds/).
namespace ocean::synth {

inline constexpr float kRate = 48000.0f;
inline constexpr float kPi = std::numbers::pi_v<float>;
using Samples = std::vector<float>;

struct Clip { // right is empty for mono: a sound that comes from somewhere
    Samples left, right;
};

inline size_t frames(float seconds) { return static_cast<size_t>(std::max(seconds, 0.0f) * kRate); }
inline Samples silence(float seconds) { return Samples(frames(seconds), 0.0f); }
inline float seconds(size_t i) { return static_cast<float>(i) / kRate; }
inline float step(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
// Rises smoothly in `attack` seconds, then dies away with time constant `tau`.
inline float hit(float t, float attack, float tau) { return t < 0.0f ? 0.0f : t < attack ? step(0.0f, attack, t) : std::exp(-(t - attack) / tau); }
inline float swell(float x) { return x <= 0.0f || x >= 1.0f ? 0.0f : std::sin(kPi * x); } // half a sine over 0..1

class White {
public:
    explicit White(uint32_t seed) : m_state(seed | 1u) {}
    float operator()() {
        m_state ^= m_state << 13;
        m_state ^= m_state >> 17;
        m_state ^= m_state << 5;
        return static_cast<float>(static_cast<int32_t>(m_state)) * (1.0f / 2147483648.0f);
    }

private:
    uint32_t m_state;
};
class Pink { // -3 dB per octave (Paul Kellet's filter)
public:
    explicit Pink(uint32_t seed) : m_white(seed) {}
    float operator()() {
        const float w = m_white();
        m_a = 0.99765f * m_a + w * 0.0990460f;
        m_b = 0.96300f * m_b + w * 0.2965164f;
        m_c = 0.57000f * m_c + w * 1.0526913f;
        return 0.25f * (m_a + m_b + m_c + w * 0.1848f);
    }

private:
    White m_white;
    float m_a = 0.0f, m_b = 0.0f, m_c = 0.0f;
};

// State variable filter that stays stable while its frequency moves.
class Filter {
public:
    Filter() { set(1000.0f, 0.7f); }
    Filter(float frequency, float q) { set(frequency, q); }
    void set(float frequency, float q) {
        const float x = kPi * std::clamp(frequency, 10.0f, 0.45f * kRate) / kRate;
        m_g = std::tan(x);
        m_k = 1.0f / q;
        m_a = 1.0f / (1.0f + m_g * (m_g + m_k));
    }
    float low(float x) { run(x); return m_low; }
    float band(float x) { run(x); return m_band * m_k; } // unity at the centre
    float high(float x) { run(x); return x - m_k * m_band - m_low; }

private:
    void run(float x) {
        const float v3 = x - m_s2;
        m_band = m_a * m_s1 + m_a * m_g * v3;
        m_low = m_s2 + m_g * m_band;
        m_s1 = 2.0f * m_band - m_s1;
        m_s2 = 2.0f * m_low - m_s2;
    }
    float m_g = 0.0f, m_k = 1.0f, m_a = 1.0f, m_s1 = 0.0f, m_s2 = 0.0f, m_band = 0.0f, m_low = 0.0f;
};

// A smooth random curve, 0..1, that ends where it began: phase 0..1.
class Wander {
public:
    Wander(Rng& rng, int points) {
        for (int i = 0; i < points; ++i) m_points.push_back(rng.uniform());
    }
    float operator()(float phase) const {
        const auto n = static_cast<float>(m_points.size());
        const float x = (phase - std::floor(phase)) * n, i = std::floor(x), t = x - i;
        const size_t a = static_cast<size_t>(i) % m_points.size(), b = (a + 1) % m_points.size();
        return m_points[a] + (m_points[b] - m_points[a]) * t * t * (3.0f - 2.0f * t);
    }

private:
    std::vector<float> m_points;
};

// A loop without a seam: make(phase) is asked for a little more than one round, and the rest fades into the start.
template <class F> Samples seamless(float length, F&& make) {
    const size_t n = frames(length), fade = std::min(frames(0.8f), n / 3);
    Samples out(n);
    for (size_t i = 0; i < n; ++i) out[i] = make(static_cast<float>(i) / static_cast<float>(n));
    for (size_t i = 0; i < fade; ++i) {
        const float x = static_cast<float>(i) / static_cast<float>(fade) * 0.5f * kPi;
        out[i] = out[i] * std::sin(x) + make(static_cast<float>(i) / static_cast<float>(n)) * std::cos(x);
    }
    return out;
}
// For things that are written into a buffer (drops, clicks): what runs over the end comes back at the start.
inline Samples wrapped(Samples in, size_t length) {
    for (size_t i = length; i < in.size(); ++i) in[i % length] += in[i];
    in.resize(length);
    return in;
}

// --- Written into a buffer at a time in seconds ---

// Something struck: a sine that dies away. bend: starts this much sharper, for a dull knock.
void ring(Samples& out, float at, float frequency, float tau, float gain, float bend = 0.0f);
// A puff of filtered noise.
void puff(Samples& out, float at, float attack, float tau, float frequency, float q, float gain, uint32_t seed);
// An air bubble in water: a short sine that rises as the bubble comes up. Water is mostly made of these.
void bubble(Samples& out, float at, float frequency, float gain, float rise = 0.12f);
void bubbles(Samples& out, Rng& rng, float from, float to, int count, float low, float high, float gain);
// Wood, rope or leather sticking and slipping: a train of clicks through the resonances of the material.
struct Creak {
    float length = 1.0f;
    float slow = 25.0f, fast = 70.0f; // clicks per second at the ends and in the middle
    float low = 180.0f, high = 1500.0f; // range of the resonances
    float q = 14.0f;
    int modes = 5;
};
Samples creak(Rng& rng, const Creak& c);
void mix(Samples& out, const Samples& in, float gain = 1.0f, float at = 0.0f);
// Ends in silence, however it was made.
void fadeOut(Samples& s, float length);

} // namespace ocean::synth
