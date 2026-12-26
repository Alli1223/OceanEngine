#include "engine/audio/Sounds.hpp"

namespace ocean::sounds {
using namespace synth;

namespace {
// Grit, sand or leaves under a sole: a burst made of many tiny grains.
void crunch(Samples& out, Rng& rng, float at, float length, float frequency, float q, float gain, float grains) {
    White a(rng.next()), g(rng.next());
    Filter band(frequency, q), grain(grains, 0.6f);
    const size_t first = frames(at), n = std::min(frames(length), out.size() - first);
    for (size_t i = 0; i < n; ++i) {
        const float x = static_cast<float>(i) / static_cast<float>(n);
        out[first + i] += band.band(a()) * gain * swell(std::pow(x, 0.55f)) * std::min(12.0f * std::abs(grain.low(g())), 2.5f);
    }
}
} // namespace

Clip stepWood(Rng& rng, int) {
    // Heel, then the ball of the foot, on hollow planks
    Samples out = silence(0.42f);
    const float board = rng.range(0.85f, 1.2f);
    for (const auto& [at, gain] : {std::pair{0.0f, 1.0f}, std::pair{rng.range(0.055f, 0.085f), rng.range(0.35f, 0.55f)}}) {
        ring(out, at, 96.0f * board, 0.045f, 0.75f * gain, 0.5f);
        ring(out, at, 187.0f * board * rng.range(0.95f, 1.05f), 0.032f, 0.5f * gain, 0.4f);
        ring(out, at, 335.0f * board * rng.range(0.9f, 1.1f), 0.018f, 0.24f * gain, 0.3f);
        puff(out, at, 0.0015f, 0.007f, rng.range(900.0f, 1500.0f), 0.8f, 0.4f * gain, rng.next());
    }
    crunch(out, rng, 0.02f, 0.12f, 2400.0f, 0.7f, 0.035f, 300.0f); // leather
    if (rng.chance(0.25f)) mix(out, creak(rng, {.length = 0.2f, .slow = 30.0f, .fast = 70.0f, .low = 260.0f, .high = 1300.0f, .q = 14.0f}), 0.12f, 0.05f);
    fadeOut(out, 0.1f);
    return {out, {}};
}
Clip stepSand(Rng& rng, int) {
    Samples out = silence(0.45f);
    puff(out, 0.0f, 0.012f, 0.03f, 130.0f, 0.7f, 0.9f, rng.next());
    crunch(out, rng, 0.0f, 0.16f, rng.range(900.0f, 1300.0f), 0.5f, 0.5f, 260.0f);
    crunch(out, rng, rng.range(0.09f, 0.13f), 0.22f, rng.range(1500.0f, 2300.0f), 0.5f, 0.35f, 340.0f);
    return {out, {}};
}
Clip stepGrass(Rng& rng, int) {
    Samples out = silence(0.45f);
    puff(out, 0.0f, 0.01f, 0.03f, 105.0f, 0.7f, 1.0f, rng.next());
    crunch(out, rng, 0.0f, 0.2f, rng.range(2300.0f, 3200.0f), 0.5f, 0.32f, 120.0f);
    crunch(out, rng, rng.range(0.1f, 0.15f), 0.24f, rng.range(3200.0f, 4600.0f), 0.5f, 0.24f, 90.0f);
    if (rng.chance(0.3f)) puff(out, rng.range(0.03f, 0.12f), 0.0004f, 0.004f, rng.range(1700.0f, 2600.0f), 2.0f, 0.35f, rng.next()); // a twig
    return {out, {}};
}
Clip stepStone(Rng& rng, int) {
    Samples out = silence(0.4f);
    for (const auto& [at, gain] : {std::pair{0.0f, 1.0f}, std::pair{rng.range(0.06f, 0.09f), 0.45f}}) {
        ring(out, at, rng.range(210.0f, 260.0f), 0.012f, 0.6f * gain, 0.5f);
        puff(out, at, 0.0007f, 0.006f, rng.range(1500.0f, 2300.0f), 0.8f, 0.8f * gain, rng.next());
        puff(out, at, 0.002f, 0.018f, 420.0f, 0.7f, 0.6f * gain, rng.next());
    }
    crunch(out, rng, 0.02f, 0.18f, rng.range(2600.0f, 3800.0f), 0.6f, 0.16f, 420.0f);
    return {out, {}};
}
Clip stepWater(Rng& rng, int) {
    Samples out = silence(0.95f);
    puff(out, 0.0f, 0.012f, 0.05f, rng.range(420.0f, 640.0f), 0.7f, 0.8f, rng.next());
    puff(out, 0.02f, 0.03f, 0.12f, rng.range(1500.0f, 2300.0f), 0.5f, 0.3f, rng.next());
    puff(out, 0.24f, 0.07f, 0.1f, rng.range(900.0f, 1400.0f), 0.6f, 0.2f, rng.next()); // pulled out again
    bubbles(out, rng, 0.02f, 0.55f, 34, 340.0f, 2300.0f, 0.17f);
    fadeOut(out, 0.3f);
    return {out, {}};
}
Clip land(Rng& rng, int) {
    Samples out = silence(0.6f);
    ring(out, 0.0f, rng.range(68.0f, 84.0f), 0.07f, 1.0f, 0.7f);
    ring(out, 0.004f, rng.range(150.0f, 185.0f), 0.04f, 0.5f, 0.4f);
    puff(out, 0.0f, 0.002f, 0.03f, 380.0f, 0.6f, 0.9f, rng.next());
    crunch(out, rng, 0.02f, 0.2f, 1600.0f, 0.5f, 0.15f, 260.0f);
    return {out, {}};
}
Clip bump(Rng& rng, int) {
    Samples out = silence(0.45f);
    ring(out, 0.0f, rng.range(100.0f, 130.0f), 0.045f, 0.8f, 0.4f);
    ring(out, 0.0f, rng.range(230.0f, 290.0f), 0.025f, 0.35f, 0.3f);
    puff(out, 0.0f, 0.006f, 0.03f, 300.0f, 0.6f, 0.8f, rng.next());
    crunch(out, rng, 0.02f, 0.16f, 1900.0f, 0.6f, 0.09f, 160.0f); // cloth
    return {out, {}};
}
Clip swim(Rng& rng, int) {
    Samples out = silence(1.3f);
    puff(out, 0.0f, 0.12f, 0.12f, rng.range(450.0f, 700.0f), 0.6f, 0.7f, rng.next());
    puff(out, 0.06f, 0.16f, 0.16f, rng.range(1500.0f, 2400.0f), 0.5f, 0.24f, rng.next());
    bubbles(out, rng, 0.1f, 0.9f, 48, 280.0f, 1900.0f, 0.13f);
    fadeOut(out, 0.4f);
    return {out, {}};
}
Clip ladder(Rng& rng, int) {
    Samples out = silence(0.45f);
    ring(out, 0.0f, rng.range(170.0f, 220.0f), 0.03f, 0.7f, 0.3f);
    ring(out, 0.0f, rng.range(390.0f, 480.0f), 0.02f, 0.35f, 0.2f);
    puff(out, 0.0f, 0.001f, 0.008f, 1300.0f, 0.8f, 0.4f, rng.next());
    mix(out, creak(rng, {.length = 0.22f, .slow = 40.0f, .fast = 90.0f, .low = 350.0f, .high = 1700.0f, .q = 11.0f}), 0.3f, 0.06f);
    return {out, {}};
}

} // namespace ocean::sounds
