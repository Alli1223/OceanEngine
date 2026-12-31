#include "engine/audio/Sounds.hpp"

// Holding one's breath, and coming up again.
namespace ocean::sounds {

using namespace synth;

Clip gasp(Rng& rng, int) { // air at last: in, sharply, and out
    const float in = rng.range(0.34f, 0.46f), pause = 0.09f, out = rng.range(0.45f, 0.6f);
    Samples s = silence(in + pause + out + 0.15f);
    White w(rng.next());
    Pink a(rng.next());
    Filter mouth(rng.range(1250.0f, 1500.0f), 1.6f), throat(rng.range(620.0f, 760.0f), 1.8f), air(3400.0f, 0.7f);
    for (size_t i = 0; i < s.size(); ++i) {
        const float t = seconds(i), x = t / in, y = (t - in - pause) / out;
        const float suck = x < 1.0f ? std::pow(x, 0.6f) * step(0.0f, 0.12f, 1.0f - x) : 0.0f, blow = y > 0.0f && y < 1.0f ? 0.55f * std::pow(1.0f - y, 1.3f) * step(0.0f, 0.1f, y) : 0.0f;
        const float n = w(), p = a();
        s[i] = suck * (1.1f * mouth.band(n) + 0.35f * air.band(n)) + blow * (1.9f * throat.band(p) + 0.5f * mouth.band(p));
    }
    fadeOut(s, 0.05f);
    return {s, {}};
}

Clip breathBubbles(Rng& rng, int) { // each rings, higher the smaller it is, and rises a little
    Samples s = silence(1.3f);
    const int count = rng.rangeInt(7, 13);
    float at = 0.02f;
    for (int n = 0; n < count && at < 1.05f; ++n) {
        const float f = rng.range(260.0f, 900.0f), length = 0.03f + 28.0f / f, loud = rng.range(0.3f, 1.0f);
        const auto begin = static_cast<size_t>(at * kRate);
        double phase = 0.0;
        for (size_t i = 0; begin + i < s.size() && seconds(i) < length; ++i) {
            const float x = seconds(i) / length;
            phase += static_cast<double>(f * (1.0f + 0.35f * x) / kRate);
            s[begin + i] += loud * std::sin(2.0f * kPi * static_cast<float>(phase - std::floor(phase))) * step(0.0f, 0.12f, x) * std::pow(1.0f - x, 2.0f);
        }
        at += rng.range(0.03f, 0.17f);
    }
    fadeOut(s, 0.1f);
    return {s, {}};
}

} // namespace ocean::sounds
