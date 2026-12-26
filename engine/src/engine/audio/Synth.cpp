#include "engine/audio/Synth.hpp"

namespace ocean::synth {

void ring(Samples& out, float at, float frequency, float tau, float gain, float bend) {
    const size_t first = frames(at), last = std::min(out.size(), first + frames(7.0f * tau));
    float phase = 0.0f, level = gain, pitch = bend;
    const float fall = std::exp(-1.0f / (tau * kRate)), settle = std::exp(-1.0f / (0.012f * kRate));
    for (size_t i = first; i < last; ++i) {
        const float in = std::min(static_cast<float>(i - first) / 24.0f, 1.0f); // no click
        out[i] += std::sin(phase) * level * in;
        phase += 2.0f * kPi * frequency * (1.0f + pitch) / kRate;
        if (phase > 2.0f * kPi) phase -= 2.0f * kPi;
        level *= fall;
        pitch *= settle;
    }
}

void puff(Samples& out, float at, float attack, float tau, float frequency, float q, float gain, uint32_t seed) {
    White white(seed);
    Filter f(frequency, q);
    const size_t first = frames(at), last = std::min(out.size(), first + frames(attack + 7.0f * tau));
    for (size_t i = first; i < last; ++i) out[i] += f.band(white()) * gain * hit(seconds(i - first), attack, tau);
}

void bubble(Samples& out, float at, float frequency, float gain, float rise) {
    const float tau = 1.0f / (0.13f * frequency + 0.0072f * std::pow(frequency, 1.5f)) * 2.2f;
    const size_t first = frames(at), last = std::min(out.size(), first + frames(6.0f * tau));
    float phase = 0.0f;
    for (size_t i = first; i < last; ++i) {
        const float t = seconds(i - first);
        out[i] += std::sin(phase) * gain * hit(t, 0.0012f, tau);
        phase += 2.0f * kPi * frequency * (1.0f + rise * t / tau) / kRate;
    }
}

void bubbles(Samples& out, Rng& rng, float from, float to, int count, float low, float high, float gain) {
    for (int i = 0; i < count; ++i) {
        const float u = rng.uniform(), f = low * std::pow(high / low, u);
        const float loud = rng.uniform();
        bubble(out, rng.range(from, to), f, gain * (0.15f + 0.85f * loud * loud) * std::pow(low / f, 0.35f), rng.range(0.03f, 0.22f));
    }
}

Samples creak(Rng& rng, const Creak& c) {
    Samples out = silence(c.length + 0.15f);
    std::vector<Filter> bank;
    std::vector<float> loud;
    for (int k = 0; k < c.modes; ++k) {
        const float u = (static_cast<float>(k) + rng.range(0.1f, 0.9f)) / static_cast<float>(c.modes);
        bank.emplace_back(c.low * std::pow(c.high / c.low, u), c.q * rng.range(0.7f, 1.5f));
        loud.push_back(rng.range(0.4f, 1.0f) * (1.0f - 0.55f * u));
    }
    const Wander pace(rng, 5), strength(rng, 7);
    float phase = 1.0f, click = 0.0f, next = 1.0f;
    White white(rng.next());
    for (size_t i = 0; i < out.size(); ++i) {
        const float x = seconds(i) / c.length;
        const float shape = step(0.0f, 0.12f, x) * (1.0f - step(0.6f, 1.0f, x));
        phase += (c.slow + (c.fast - c.slow) * swell(x) * (0.4f + 0.9f * pace(x * 0.8f))) / kRate;
        if (phase >= next) { // slips
            phase = 0.0f;
            next = rng.range(0.78f, 1.25f);
            click = rng.range(0.5f, 1.0f) * shape * (0.35f + 0.65f * strength(x * 0.85f));
        }
        const float force = click * (0.75f + 0.25f * white());
        click *= 0.93f;
        float sum = 0.0f;
        for (size_t k = 0; k < bank.size(); ++k) sum += bank[k].band(force) * loud[k];
        out[i] = sum;
    }
    fadeOut(out, 0.1f);
    return out;
}

void mix(Samples& out, const Samples& in, float gain, float at) {
    const size_t first = frames(at);
    if (out.size() < first + in.size()) out.resize(first + in.size(), 0.0f);
    for (size_t i = 0; i < in.size(); ++i) out[first + i] += in[i] * gain;
}

void fadeOut(Samples& s, float length) {
    const size_t n = std::min(frames(length), s.size());
    for (size_t i = 0; i < n; ++i) s[s.size() - 1 - i] *= step(0.0f, 1.0f, static_cast<float>(i) / static_cast<float>(n));
}

} // namespace ocean::synth
