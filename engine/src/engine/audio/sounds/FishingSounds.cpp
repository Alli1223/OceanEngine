#include "engine/audio/Sounds.hpp"

#include <array>
#include <utility>

namespace ocean::sounds {

using namespace synth;

Clip rodSwish(Rng& rng, int) { // the rod through the air, then the line running off the reel
    Samples out = silence(1.0f);
    White air(rng.next()), line(rng.next());
    Filter sweep(700.0f, 1.6f), hiss(3800.0f, 1.2f);
    const float fast = rng.range(0.9f, 1.15f);
    for (size_t i = 0; i < out.size(); ++i) {
        const float t = seconds(i) * fast, x = swell(t / 0.26f);
        sweep.set(500.0f + 1500.0f * x, 1.6f);
        out[i] = 0.8f * x * x * sweep.band(air()) + 0.10f * step(0.14f, 0.24f, t) * (1.0f - step(0.35f, 0.95f, t)) * hiss.band(line()) * (0.7f + 0.3f * std::sin(2.0f * kPi * 95.0f * t));
    }
    fadeOut(out, 0.1f);
    return {out, {}};
}

Clip plop(Rng& rng, int) {
    Samples out = silence(0.5f);
    const float size = rng.range(0.85f, 1.2f);
    bubble(out, 0.012f, 420.0f * size, 0.7f, 0.5f);
    bubble(out, 0.055f, 760.0f * size, 0.28f, 0.4f);
    bubbles(out, rng, 0.06f, 0.28f, 7, 900.0f, 2600.0f, 0.10f);
    puff(out, 0.0f, 0.001f, 0.012f, 1500.0f, 0.7f, 0.25f, rng.next());
    fadeOut(out, 0.1f);
    return {out, {}};
}

Clip reelClicks(Rng& rng, int) { // a pawl on a ratchet, 22 a second
    constexpr float kLength = 2.0f;
    constexpr int kTeeth = 44;
    Samples out = silence(kLength + 0.2f);
    for (int i = 0; i < kTeeth; ++i) {
        const float at = kLength * static_cast<float>(i) / kTeeth + 0.002f * rng.uniform(), loud = rng.range(0.75f, 1.0f) * (i % 11 ? 1.0f : 1.2f);
        ring(out, at, 2350.0f * rng.range(0.97f, 1.03f), 0.006f, 0.35f * loud, 0.1f);
        ring(out, at, 5200.0f, 0.003f, 0.16f * loud);
        ring(out, at, 830.0f, 0.009f, 0.20f * loud, 0.2f);
        puff(out, at, 0.0003f, 0.0015f, 4200.0f, 0.8f, 0.3f * loud, rng.next());
    }
    return {wrapped(out, frames(kLength)), {}};
}

Clip lineSnap(Rng& rng, int) {
    Samples out = silence(0.9f);
    puff(out, 0.0f, 0.0003f, 0.004f, 3200.0f, 0.7f, 1.0f, rng.next());
    ring(out, 0.0f, 900.0f, 0.05f, 0.6f, 1.6f); // twang
    ring(out, 0.004f, 1370.0f, 0.12f, 0.22f, 0.3f);
    ring(out, 0.03f, 240.0f, 0.14f, 0.35f, 0.4f); // the rod springs back
    fadeOut(out, 0.2f);
    return {out, {}};
}

Clip catchTune(Rng&, int) { // a hornpipe's last bar, plucked
    Samples out = silence(1.9f);
    constexpr std::array<std::pair<float, float>, 6> kNotes{{{0.0f, 523.3f}, {0.11f, 659.3f}, {0.22f, 784.0f}, {0.36f, 698.5f}, {0.47f, 784.0f}, {0.62f, 1046.5f}}};
    for (const auto& [at, f] : kNotes) {
        ring(out, at, f, 0.30f, 0.30f), ring(out, at, 2.0f * f, 0.16f, 0.12f), ring(out, at, 3.01f * f, 0.08f, 0.06f);
        ring(out, at, 0.5f * f, 0.22f, 0.12f);
    }
    fadeOut(out, 0.4f);
    return {out, {}};
}

Clip sizzle(Rng& rng, int) { // fat spitting in a pan
    constexpr float kLength = 9.0f;
    const Wander heat(rng, 13);
    White a(rng.next());
    Filter high(5200.0f, 0.6f), mid(2300.0f, 0.8f);
    Samples out = seamless(kLength, [&](float phase) { const float x = a(); return (0.35f + 0.4f * heat(phase)) * (0.55f * high.band(x) + 0.25f * mid.band(x)); });
    const size_t length = out.size();
    out.resize(length + frames(0.2f), 0.0f);
    for (int i = 0; i < 260; ++i) puff(out, rng.uniform() * kLength, 0.0004f, rng.range(0.002f, 0.009f), rng.range(2200.0f, 7500.0f), 1.5f, 0.7f * rng.uniform() * rng.uniform(), rng.next());
    return {wrapped(out, length), {}};
}

} // namespace ocean::sounds
