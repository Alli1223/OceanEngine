#include "engine/audio/Sounds.hpp"

namespace ocean::sounds {
using namespace synth;

namespace {
// Slow surges of water: several swells of noise that come and go independently, the highs a little after the lows.
struct SeaTone {
    float rumble, body, wash, hiss;     // gains
    float bodyPitch, washPitch, depth;  // Hz, Hz, how far it sinks between the swells
    int swells;                         // per loop
};
Clip sea(Rng& rng, float length, const SeaTone& tone) {
    Clip clip;
    const Wander a(rng, tone.swells), b(rng, tone.swells + 3), c(rng, tone.swells * 2 + 1), pitch(rng, tone.swells + 1);
    for (Samples* side : {&clip.left, &clip.right}) {
        Pink deep(rng.next()), mid(rng.next());
        White high(rng.next());
        Filter deepest(105.0f, 0.7f), body(tone.bodyPitch, 0.55f), wash(tone.washPitch, 0.5f), hiss(3200.0f, 0.6f), top(9000.0f, 0.6f);
        const float offset = side == &clip.right ? 0.035f : 0.0f; // the swells pass from one ear to the other
        int n = 0;
        *side = seamless(length, [&](float phase) {
            const float p = phase + offset;
            if (n++ % 32 == 0) body.set(tone.bodyPitch * (0.75f + 0.6f * pitch(p)), 0.55f);
            const float s1 = 1.0f - tone.depth + tone.depth * a(p), s2 = 1.0f - tone.depth + tone.depth * b(p + 0.3f), late = c(p - 0.012f);
            const float w = high();
            return tone.rumble * deepest.band(deep()) * s1 * 2.0f + tone.body * body.band(mid()) * s2 * s1 * 1.6f + tone.wash * wash.band(w) * s2 * (0.4f + 0.6f * late) * 1.3f +
                   tone.hiss * top.low(hiss.high(w)) * late * late * s1 * 0.6f;
        });
    }
    return clip;
}
// Water falling: noise whose filter sweeps down, foam that fizzes out, and a spray of bubbles.
struct Fall {
    float length, at;              // when it comes down
    float attack, crash, foam;     // seconds
    float bright, boom, bubble;    // gains
};
Clip fall(Rng& rng, const Fall& f) {
    Samples out = silence(f.length);
    White white(rng.next()), foamy(rng.next());
    Pink deep(rng.next());
    Filter sweep(900.0f, 0.5f), boom(95.0f, 0.8f), foam(3600.0f, 0.4f), grain(45.0f, 0.7f), top(11000.0f, 0.5f);
    const Wander uneven(rng, 14);
    const float peak = rng.range(1500.0f, 2300.0f) * (0.6f + 0.4f * f.bright);
    for (size_t i = 0; i < out.size(); ++i) {
        const float t = seconds(i) - f.at, x = seconds(i) / f.length, lumps = 0.55f + 0.9f * uneven(x);
        const float gather = step(-f.at - 1e-3f, 0.0f, t), crash = t < 0.0f ? 0.22f * gather * gather : 0.22f * std::exp(-t / 0.5f) + hit(t, f.attack, f.crash);
        if (i % 32 == 0) sweep.set(320.0f + (peak - 320.0f) * (t < 0.0f ? 0.25f * gather : hit(t, f.attack * 0.7f, f.crash * 1.4f)), 0.5f);
        const float w = white(), fizz = 0.35f + 2.6f * std::abs(grain.low(foamy()));
        out[i] = sweep.low(w) * crash * lumps * 1.7f + f.boom * boom.band(deep()) * (0.4f * gather * std::exp(-std::max(t, 0.0f) / 0.7f) + 1.3f * hit(t, f.attack * 0.6f, 0.45f * f.crash)) * 1.8f +
                 f.bright * top.low(foam.high(w)) * hit(t - 0.1f, f.attack * 2.0f, f.foam) * fizz * lumps * 0.42f;
    }
    if (f.bubble > 0.0f) bubbles(out, rng, f.at + 0.05f, f.at + f.crash + 0.8f * f.foam, static_cast<int>(90.0f * f.foam), 420.0f, 3400.0f, 0.075f * f.bubble);
    fadeOut(out, 0.35f * f.length);
    return {out, {}};
}
} // namespace

Clip seaCalm(Rng& rng, int) { return sea(rng, 19.0f, {.rumble = 0.35f, .body = 1.0f, .wash = 0.34f, .hiss = 0.16f, .bodyPitch = 330.0f, .washPitch = 1100.0f, .depth = 0.9f, .swells = 5}); }
Clip seaRough(Rng& rng, int) { return sea(rng, 17.0f, {.rumble = 1.0f, .body = 1.5f, .wash = 0.5f, .hiss = 0.28f, .bodyPitch = 260.0f, .washPitch = 1300.0f, .depth = 0.65f, .swells = 6}); }
Clip shoreWash(Rng& rng, int) {
    Clip clip = sea(rng, 15.0f, {.rumble = 0.15f, .body = 0.7f, .wash = 0.42f, .hiss = 0.38f, .bodyPitch = 480.0f, .washPitch = 1900.0f, .depth = 0.9f, .swells = 4});
    for (Samples* side : {&clip.left, &clip.right}) { // water trickling back over the stones
        const size_t n = side->size();
        side->resize(n + frames(0.5f), 0.0f);
        bubbles(*side, rng, 0.0f, 15.0f, 420, 700.0f, 4200.0f, 0.03f);
        *side = wrapped(std::move(*side), n);
    }
    return clip;
}
Clip waveBreak(Rng& rng, int) {
    return fall(rng, {.length = rng.range(5.6f, 7.0f), .at = rng.range(0.7f, 1.1f), .attack = rng.range(0.16f, 0.32f), .crash = rng.range(0.65f, 1.0f), .foam = rng.range(1.2f, 1.8f), .bright = rng.range(0.7f, 1.0f), .boom = rng.range(0.8f, 1.2f), .bubble = 1.0f});
}
Clip whitecap(Rng& rng, int) {
    return fall(rng, {.length = rng.range(3.0f, 4.2f), .at = rng.range(0.5f, 0.8f), .attack = rng.range(0.35f, 0.55f), .crash = rng.range(0.6f, 0.9f), .foam = rng.range(0.6f, 0.9f), .bright = 0.7f, .boom = 0.4f, .bubble = 0.5f});
}
Clip waveLap(Rng& rng, int) {
    Samples out = silence(1.3f);
    const int slaps = rng.rangeInt(1, 3);
    float at = 0.02f;
    for (int i = 0; i < slaps; ++i) {
        const float size = rng.range(0.5f, 1.0f);
        puff(out, at, 0.03f, 0.09f * size, rng.range(380.0f, 720.0f), 0.8f, 0.5f * size, rng.next());
        puff(out, at + 0.02f, 0.05f, 0.14f, rng.range(1500.0f, 2600.0f), 0.6f, 0.09f * size, rng.next());
        bubbles(out, rng, at, at + 0.28f, 14, 260.0f, 1500.0f, 0.2f * size);
        at += rng.range(0.18f, 0.34f);
    }
    fadeOut(out, 0.3f);
    return {out, {}};
}
Clip splashSmall(Rng& rng, int) {
    Samples out = silence(1.5f);
    puff(out, 0.0f, 0.004f, 0.05f, rng.range(500.0f, 800.0f), 0.7f, 1.0f, rng.next());
    puff(out, 0.01f, 0.02f, 0.16f, rng.range(1900.0f, 2900.0f), 0.5f, 0.4f, rng.next());
    puff(out, 0.05f, 0.06f, 0.30f, 5200.0f, 0.5f, 0.12f, rng.next());
    bubble(out, 0.03f, rng.range(210.0f, 330.0f), 0.55f, 0.5f); // the plop
    bubbles(out, rng, 0.04f, 0.7f, 46, 380.0f, 3000.0f, 0.16f);
    fadeOut(out, 0.4f);
    return {out, {}};
}
Clip splashBig(Rng& rng, int) {
    Clip clip = fall(rng, {.length = 3.6f, .at = 0.0f, .attack = 0.018f, .crash = rng.range(0.32f, 0.45f), .foam = rng.range(0.7f, 1.0f), .bright = 1.0f, .boom = 1.4f, .bubble = 1.6f});
    ring(clip.left, 0.0f, rng.range(62.0f, 82.0f), 0.13f, 0.7f, 0.8f);
    return clip;
}
Clip underwater(Rng& rng, int) {
    Clip clip = sea(rng, 14.0f, {.rumble = 1.6f, .body = 0.5f, .wash = 0.0f, .hiss = 0.0f, .bodyPitch = 170.0f, .washPitch = 600.0f, .depth = 0.5f, .swells = 5});
    for (Samples* side : {&clip.left, &clip.right}) {
        const size_t n = side->size();
        side->resize(n + frames(0.6f), 0.0f);
        for (int stream = 0; stream < 9; ++stream) {
            const float from = rng.range(0.0f, 13.0f);
            bubbles(*side, rng, from, from + 0.6f, 14, 260.0f, 1200.0f, 0.09f);
        }
        *side = wrapped(std::move(*side), n);
    }
    return clip;
}

} // namespace ocean::sounds
