#include "engine/audio/Sounds.hpp"

// Whales and dolphins.
namespace ocean::sounds {

using namespace synth;

Clip whaleBlow(Rng& rng, int) { // a great breath out, hollow, and a shorter one in
    const float out = rng.range(0.8f, 1.1f), pause = rng.range(0.10f, 0.2f), in = rng.range(0.5f, 0.7f);
    Samples s = silence(out + pause + in + 0.9f);
    Pink a(rng.next());
    White w(rng.next());
    Filter chest(210.0f, 1.3f), throat(620.0f, 0.8f), air(2300.0f, 0.5f), draw(950.0f, 1.6f);
    for (size_t i = 0; i < s.size(); ++i) {
        const float t = seconds(i), x = t / out, y = (t - out - pause) / in;
        const float blow = x < 1.0f ? step(0.0f, 0.035f, x) * std::pow(1.0f - x, 1.4f) : 0.0f, suck = y > 0.0f && y < 1.0f ? 0.30f * std::pow(swell(y), 1.5f) : 0.0f;
        const float p = a(), n = w();
        s[i] = blow * (1.7f * chest.band(p) + 1.5f * throat.band(p) + 0.30f * air.band(n)) + suck * draw.band(n);
    }
    for (int i = 0; i < 26; ++i) puff(s, rng.range(0.25f, out + 0.7f), 0.002f, rng.range(0.008f, 0.02f), rng.range(2200.0f, 5200.0f), 1.5f, rng.range(0.01f, 0.05f), rng.next()); // drops fall back
    fadeOut(s, 0.2f);
    return {s, {}};
}

Clip whaleSong(Rng& rng, int variant) { // long notes that slide and moan, far away under water
    Samples s;
    const int notes = rng.rangeInt(2, 4);
    float at = 0.0f;
    for (int n = 0; n < notes; ++n) {
        const float length = rng.range(1.6f, 3.4f), low = rng.range(95.0f, 190.0f) * (variant % 3 == 2 ? 2.2f : 1.0f);
        const float up = rng.range(1.3f, 2.4f), bend = rng.range(0.25f, 0.75f);
        const bool falls = rng.chance(0.55f);
        Samples note = silence(length + 0.02f);
        double phase = 0.0;
        for (size_t i = 0; i < note.size(); ++i) {
            const float t = seconds(i), x = std::min(t / length, 1.0f), slide = step(bend - 0.25f, bend + 0.25f, x);
            const float f = low * std::pow(up, falls ? 1.0f - slide : slide) * (1.0f + 0.012f * std::sin(2.0f * kPi * 5.2f * t));
            phase += static_cast<double>(f / kRate);
            const auto p = static_cast<float>(phase - std::floor(phase)) * 2.0f * kPi;
            note[i] = (std::sin(p) + 0.45f * std::sin(2.0f * p) + 0.22f * std::sin(3.0f * p + 0.6f) + 0.10f * std::sin(5.0f * p)) * step(0.0f, 0.16f, x) * (1.0f - step(0.62f, 1.0f, x));
        }
        mix(s, note, 0.8f, at);
        mix(s, note, 0.22f, at + 0.43f), mix(s, note, 0.12f, at + 0.91f); // it comes back from the deep
        at += length + rng.range(0.15f, 0.7f);
    }
    s.resize(s.size() + frames(0.2f), 0.0f);
    fadeOut(s, 0.8f);
    return {s, {}};
}

Clip dolphinCall(Rng& rng, int variant) { // whistles, or a creaking run of clicks
    Samples s;
    if (variant % 3 == 2) {
        s = silence(1.1f);
        float t = 0.02f, gap = rng.range(0.045f, 0.06f);
        while (t < 0.95f) {
            ring(s, t, rng.range(2600.0f, 3400.0f), 0.0022f, 0.8f);
            t += gap, gap = std::max(gap * 0.94f, 0.008f);
        }
        fadeOut(s, 0.1f);
        return {s, {}};
    }
    float at = 0.0f;
    for (int n = rng.rangeInt(1, 3); n > 0; --n) {
        const float length = rng.range(0.28f, 0.6f), base = rng.range(2300.0f, 3400.0f), wide = rng.range(0.35f, 0.9f), turns = rng.range(0.5f, 1.4f), start = rng.range(0.0f, 1.0f);
        Samples note = silence(length + 0.02f);
        double phase = 0.0;
        for (size_t i = 0; i < note.size(); ++i) {
            const float x = std::min(seconds(i) / length, 1.0f);
            phase += static_cast<double>(base * (1.0f + 0.5f * wide * std::sin(2.0f * kPi * (turns * x + start))) / kRate);
            const auto p = static_cast<float>(phase - std::floor(phase)) * 2.0f * kPi;
            note[i] = (std::sin(p) + 0.12f * std::sin(2.0f * p)) * step(0.0f, 0.10f, x) * (1.0f - step(0.75f, 1.0f, x));
        }
        mix(s, note, 1.0f, at);
        at += length + rng.range(0.05f, 0.16f);
    }
    fadeOut(s, 0.05f);
    return {s, {}};
}

} // namespace ocean::sounds
