#include "engine/audio/Sounds.hpp"

namespace ocean::sounds {
using namespace synth;

namespace {
void steel(Samples& out, Rng& rng, float at, float base, float tau, float gain) { // a blade rings high and unevenly
    for (const float ratio : {1.0f, 1.53f, 2.31f, 3.17f, 4.42f, 5.9f}) ring(out, at, base * ratio * rng.range(0.98f, 1.02f), tau * rng.range(0.6f, 1.1f) / std::sqrt(ratio), gain * rng.range(0.3f, 1.0f) / std::sqrt(ratio));
    puff(out, at, 0.0003f, 0.004f, 5200.0f, 0.6f, 0.8f * gain, rng.next());
}
void knock(Samples& out, Rng& rng, float at, float size, float gain) {
    for (int k = 0; k < 4; ++k) ring(out, at, (150.0f + 170.0f * static_cast<float>(k)) * rng.range(0.85f, 1.2f) / size, rng.range(0.03f, 0.07f) * size, gain * 0.6f / (1.0f + 0.5f * static_cast<float>(k)), 0.3f);
    puff(out, at, 0.0005f, 0.008f, rng.range(1400.0f, 2200.0f), 0.8f, gain, rng.next());
}
Clip gun(Rng& rng, float size) { // the lock, the crack, the thump behind it, and what the hills say
    Samples out = silence(2.4f);
    puff(out, 0.0f, 0.0003f, 0.006f, 4200.0f, 0.5f, 1.8f, rng.next());
    puff(out, 0.0f, 0.0006f, 0.045f * size, 900.0f / size, 0.5f, 2.3f, rng.next());
    puff(out, 0.003f, 0.002f, 0.12f * size, 260.0f / size, 0.6f, 2.2f * size, rng.next());
    ring(out, 0.0f, rng.range(82.0f, 96.0f) / size, 0.10f * size, 1.3f * size, 0.9f);
    for (int i = 0; i < 4; ++i) puff(out, 0.14f + 0.2f * static_cast<float>(i) + rng.range(0.0f, 0.1f), 0.05f, 0.2f, rng.range(260.0f, 560.0f), 0.6f, 0.30f / (1.0f + static_cast<float>(i)), rng.next());
    fadeOut(out, 0.8f);
    return {out, {}};
}
} // namespace

Clip musketFire(Rng& rng, int) { return gun(rng, 1.0f); }
Clip blunderbussFire(Rng& rng, int) { return gun(rng, 1.5f); }
Clip gunLoad(Rng& rng, int) { // the ramrod down the barrel
    Samples out = silence(0.5f);
    puff(out, 0.0f, 0.06f, 0.05f, rng.range(2200.0f, 3000.0f), 1.2f, 0.5f, rng.next());
    knock(out, rng, 0.13f, 0.7f, 0.5f);
    ring(out, 0.13f, rng.range(1500.0f, 1900.0f), 0.05f, 0.35f);
    fadeOut(out, 0.15f);
    return {out, {}};
}
Clip bowDraw(Rng& rng, int) { return {creak(rng, {.length = rng.range(0.45f, 0.6f), .slow = 30.0f, .fast = 75.0f, .low = 420.0f, .high = 2300.0f, .q = 12.0f}), {}}; }
Clip bowLoose(Rng& rng, int) {
    Samples out = silence(0.7f);
    const float f = rng.range(150.0f, 185.0f);
    for (int k = 1; k <= 5; ++k) ring(out, 0.0f, f * static_cast<float>(k) * rng.range(0.995f, 1.005f), 0.09f / std::sqrt(static_cast<float>(k)), 0.8f / static_cast<float>(k), 0.25f);
    puff(out, 0.0f, 0.001f, 0.012f, 2600.0f, 0.6f, 0.8f, rng.next());
    puff(out, 0.02f, 0.03f, 0.10f, 1700.0f, 0.7f, 0.5f, rng.next()); // the arrow leaving
    fadeOut(out, 0.2f);
    return {out, {}};
}
Clip arrowHit(Rng& rng, int) {
    Samples out = silence(0.6f);
    knock(out, rng, 0.0f, 1.0f, 1.0f);
    const float f = rng.range(48.0f, 62.0f); // and the shaft goes on trembling
    for (int i = 0; i < 9; ++i) puff(out, 0.02f + static_cast<float>(i) / f, 0.002f, 0.006f, 900.0f, 1.2f, 0.4f * std::exp(-0.3f * static_cast<float>(i)), rng.next());
    fadeOut(out, 0.2f);
    return {out, {}};
}
Clip ballHit(Rng& rng, int) {
    Samples out = silence(0.6f);
    knock(out, rng, 0.0f, rng.range(0.7f, 1.0f), 1.0f);
    puff(out, 0.0f, 0.0005f, 0.03f, 3000.0f, 0.5f, 0.8f, rng.next());
    for (int i = 0; i < 5; ++i) puff(out, rng.range(0.05f, 0.3f), 0.001f, 0.01f, rng.range(1800.0f, 4000.0f), 1.0f, 0.12f, rng.next());
    fadeOut(out, 0.2f);
    return {out, {}};
}
Clip bladeSwing(Rng& rng, int) {
    Samples out = silence(0.40f);
    White noise(rng.next());
    Filter f(900.0f, 1.6f);
    const float top = rng.range(2100.0f, 2900.0f), length = rng.range(0.20f, 0.27f);
    for (size_t i = 0; i < out.size(); ++i) {
        const float x = swell(seconds(i) / length);
        if (i % 16 == 0) f.set(500.0f + top * x * x, 1.6f);
        out[i] = f.band(noise()) * x * x;
    }
    return {out, {}};
}
Clip bladeHit(Rng& rng, int) {
    Samples out = silence(1.0f);
    steel(out, rng, 0.0f, rng.range(1150.0f, 1500.0f), 0.16f, 0.7f);
    knock(out, rng, 0.0f, 0.8f, 0.8f);
    fadeOut(out, 0.4f);
    return {out, {}};
}
Clip bladeDrawn(Rng& rng, int) {
    Samples out = silence(1.0f);
    puff(out, 0.0f, 0.16f, 0.06f, rng.range(4200.0f, 5200.0f), 1.8f, 0.6f, rng.next());
    steel(out, rng, 0.18f, rng.range(1900.0f, 2300.0f), 0.20f, 0.25f);
    fadeOut(out, 0.4f);
    return {out, {}};
}

} // namespace ocean::sounds
