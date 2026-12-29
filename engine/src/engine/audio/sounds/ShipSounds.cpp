#include "engine/audio/Sounds.hpp"

#include <tuple>

namespace ocean::sounds {
using namespace synth;

namespace {
// Something heavy meeting planks: low modes of the hull, a knock and a rattle.
void thud(Samples& out, Rng& rng, float at, float size, float gain) {
    for (int k = 0; k < 5; ++k) {
        const float f = (52.0f + 47.0f * static_cast<float>(k)) * rng.range(0.85f, 1.2f) / size;
        ring(out, at, f, rng.range(0.07f, 0.16f) * size, gain * 0.55f / (1.0f + 0.6f * static_cast<float>(k)), 0.35f);
    }
    puff(out, at, 0.001f, 0.012f, rng.range(700.0f, 1300.0f), 0.8f, 0.7f * gain, rng.next());
    puff(out, at, 0.003f, 0.06f, 240.0f, 0.6f, 0.9f * gain, rng.next());
}
// Iron on iron: high modes that don't fit together, quickly over.
void clink(Samples& out, Rng& rng, float at, float base, float tau, float gain) {
    for (const float ratio : {1.0f, 1.47f, 2.09f, 2.76f, 3.61f}) ring(out, at, base * ratio * rng.range(0.97f, 1.03f), tau * rng.range(0.6f, 1.1f) / std::sqrt(ratio), gain * rng.range(0.25f, 1.0f) / ratio);
    puff(out, at, 0.0004f, 0.003f, 3800.0f, 0.6f, 0.5f * gain, rng.next());
}
} // namespace

Clip hullWash(Rng& rng, int) {
    // The bow parting the water: a steady rush with a gurgle in it
    const Wander uneven(rng, 19), gurgle(rng, 31);
    Pink a(rng.next()), b(rng.next());
    Filter low(230.0f, 0.5f), mid(900.0f, 0.6f), high(3000.0f, 0.5f), top(8500.0f, 0.6f);
    int n = 0;
    Samples out = seamless(11.0f, [&](float phase) {
        const float u = uneven(phase), g = gurgle(phase), x = b();
        if (n++ % 32 == 0) mid.set(550.0f + 700.0f * g, 0.8f);
        return low.band(a()) * (0.7f + 0.4f * u) + mid.band(x) * (0.35f + 0.65f * g) * 1.5f + top.low(high.high(x)) * (0.3f + 0.5f * u) * 1.1f;
    });
    const size_t length = out.size();
    out.resize(length + frames(0.4f), 0.0f);
    bubbles(out, rng, 0.0f, 11.0f, 520, 300.0f, 2200.0f, 0.06f);
    return {wrapped(std::move(out), length), {}};
}
Clip bowSlam(Rng& rng, int) {
    Samples out = silence(4.2f);
    thud(out, rng, 0.0f, rng.range(1.5f, 2.0f), 1.0f);
    ring(out, 0.0f, rng.range(34.0f, 44.0f), 0.28f, 1.1f, 0.6f);
    puff(out, 0.01f, 0.03f, 0.22f, 480.0f, 0.4f, 1.6f, rng.next()); // the wave thrown aside
    puff(out, 0.05f, 0.09f, 0.45f, 1500.0f, 0.4f, 0.95f, rng.next());
    puff(out, 0.16f, 0.22f, 0.55f, 4200.0f, 0.4f, 0.34f, rng.next());
    for (int i = 0; i < 3; ++i) puff(out, rng.range(0.6f, 1.4f), 0.12f, 0.28f, rng.range(2200.0f, 4200.0f), 0.5f, 0.2f, rng.next()); // spray coming down on deck
    bubbles(out, rng, 0.2f, 2.4f, 130, 380.0f, 3200.0f, 0.06f);
    fadeOut(out, 1.4f);
    return {out, {}};
}
Clip hullCreak(Rng& rng, int) {
    return {creak(rng, {.length = rng.range(0.45f, 1.5f), .slow = rng.range(16.0f, 30.0f), .fast = rng.range(45.0f, 95.0f), .low = rng.range(170.0f, 300.0f), .high = rng.range(1100.0f, 1900.0f), .q = 13.0f}), {}};
}
Clip timberGroan(Rng& rng, int) {
    Samples out = creak(rng, {.length = rng.range(1.5f, 2.9f), .slow = rng.range(11.0f, 17.0f), .fast = rng.range(24.0f, 42.0f), .low = rng.range(70.0f, 110.0f), .high = rng.range(520.0f, 800.0f), .q = 11.0f, .modes = 6});
    mix(out, creak(rng, {.length = rng.range(0.6f, 1.2f), .slow = 22.0f, .fast = 60.0f, .low = 240.0f, .high = 1300.0f, .q = 15.0f}), 0.25f, rng.range(0.2f, 0.9f));
    return {out, {}};
}
Clip ropeCreak(Rng& rng, int) {
    return {creak(rng, {.length = rng.range(0.22f, 0.65f), .slow = rng.range(45.0f, 70.0f), .fast = rng.range(100.0f, 170.0f), .low = rng.range(420.0f, 600.0f), .high = rng.range(2000.0f, 2900.0f), .q = 8.0f, .modes = 5}), {}};
}
Clip sailFlap(Rng& rng, int) {
    Samples out = silence(1.5f);
    float at = 0.0f;
    for (int i = rng.rangeInt(1, 4); i > 0; --i) {
        const float size = rng.range(0.45f, 1.0f);
        puff(out, at, 0.02f, 0.07f, rng.range(110.0f, 190.0f), 0.7f, 1.7f * size, rng.next());
        puff(out, at + 0.012f, 0.012f, 0.045f, rng.range(420.0f, 800.0f), 0.6f, 0.8f * size, rng.next());
        puff(out, at + 0.02f, 0.004f, 0.02f, rng.range(1500.0f, 2600.0f), 0.6f, 0.3f * size, rng.next());
        at += rng.range(0.11f, 0.24f);
    }
    fadeOut(out, 0.4f);
    return {out, {}};
}
Clip halyard(Rng& rng, int) {
    // Rope running through blocks, cloth rustling, sheaves ticking round
    const Wander uneven(rng, 13);
    White a(rng.next());
    Pink b(rng.next());
    Filter rope(1500.0f, 1.0f), cloth(520.0f, 0.6f);
    Samples out = seamless(6.0f, [&](float phase) {
        const float u = 0.5f + 0.5f * uneven(phase);
        return rope.band(a()) * 0.22f * u + cloth.band(b()) * (1.2f - 0.6f * u);
    });
    const size_t length = out.size();
    out.resize(length + frames(0.4f), 0.0f);
    for (float t = 0.0f; t < 6.0f; t += rng.range(0.085f, 0.125f)) {
        ring(out, t, rng.range(620.0f, 760.0f), 0.008f, 0.11f, 0.2f);
        puff(out, t, 0.001f, 0.006f, 2100.0f, 1.0f, 0.1f, rng.next());
    }
    return {wrapped(std::move(out), length), {}};
}
Clip wheelCreak(Rng& rng, int) {
    Samples out = creak(rng, {.length = rng.range(0.25f, 0.5f), .slow = 30.0f, .fast = rng.range(60.0f, 90.0f), .low = 320.0f, .high = 1700.0f, .q = 14.0f});
    ring(out, rng.range(0.02f, 0.1f), rng.range(300.0f, 380.0f), 0.02f, 0.25f, 0.2f);
    return {out, {}};
}
Clip capstanClank(Rng& rng, int) {
    Samples out = silence(0.7f);
    clink(out, rng, 0.0f, rng.range(560.0f, 700.0f), 0.045f, 0.55f);
    ring(out, 0.0f, rng.range(150.0f, 190.0f), 0.05f, 0.8f, 0.3f);
    ring(out, 0.0f, rng.range(310.0f, 370.0f), 0.03f, 0.5f, 0.3f);
    puff(out, 0.0f, 0.001f, 0.02f, 900.0f, 0.7f, 0.5f, rng.next());
    fadeOut(out, 0.2f);
    return {out, {}};
}
Clip chainRun(Rng& rng, int) {
    constexpr float kLength = 5.0f;
    Pink deep(rng.next());
    Filter low(190.0f, 0.8f);
    Samples out = seamless(kLength, [&](float) { return 1.3f * low.band(deep()); });
    const size_t length = out.size();
    out.resize(length + frames(0.4f), 0.0f);
    for (float t = 0.0f; t < kLength; t += rng.range(0.045f, 0.075f)) { // every link over the lip of the hawse
        clink(out, rng, t, rng.range(780.0f, 1250.0f), 0.022f, rng.range(0.25f, 0.5f));
        ring(out, t, rng.range(170.0f, 260.0f), 0.03f, 0.3f, 0.3f);
    }
    return {wrapped(std::move(out), length), {}};
}
Clip anchorThud(Rng& rng, int) {
    Samples out = silence(1.4f);
    ring(out, 0.0f, rng.range(48.0f, 60.0f), 0.16f, 1.0f, 0.5f);
    ring(out, 0.01f, rng.range(110.0f, 140.0f), 0.08f, 0.5f, 0.3f);
    puff(out, 0.0f, 0.01f, 0.16f, 260.0f, 0.5f, 0.8f, rng.next());
    bubbles(out, rng, 0.1f, 0.9f, 20, 240.0f, 800.0f, 0.08f);
    fadeOut(out, 0.4f);
    return {out, {}};
}
Clip hullCrash(Rng& rng, int) {
    Samples out = silence(2.8f);
    thud(out, rng, 0.0f, 1.7f, 1.2f);
    thud(out, rng, rng.range(0.05f, 0.11f), 1.1f, 0.6f);
    for (int i = 0; i < 9; ++i) { // planks cracking and things falling about below
        const float at = 0.01f + 0.5f * rng.uniform() * rng.uniform();
        puff(out, at, 0.0005f, rng.range(0.004f, 0.018f), rng.range(700.0f, 2600.0f), 1.2f, rng.range(0.2f, 0.7f), rng.next());
        ring(out, at, rng.range(240.0f, 900.0f), rng.range(0.015f, 0.04f), 0.25f, 0.2f);
    }
    mix(out, creak(rng, {.length = rng.range(0.7f, 1.3f), .slow = 20.0f, .fast = 75.0f, .low = 130.0f, .high = 1500.0f, .q = 10.0f, .modes = 6}), 1.1f, 0.05f);
    fadeOut(out, 0.8f);
    return {out, {}};
}
Clip hullScrape(Rng& rng, int) {
    const Wander push(rng, 17), slide(rng, 9);
    Pink a(rng.next());
    White b(rng.next()), jitter(rng.next());
    Filter low(105.0f, 1.2f), body(340.0f, 2.5f), upper(820.0f, 3.0f), grit(2300.0f, 0.6f), rough(26.0f, 0.8f);
    return {seamless(8.0f, [&](float phase) {
                const float p = 0.35f + 0.65f * push(phase), stick = std::clamp(0.5f + 14.0f * rough.low(jitter()), 0.05f, 1.6f), x = a();
                return (1.7f * low.band(x) + 1.0f * body.band(x) * stick + 0.7f * upper.band(x) * stick * slide(phase) + 0.10f * grit.band(b()) * stick) * p;
            }),
            {}};
}
Clip ropeTie(Rng& rng, int) {
    Samples out = silence(1.3f);
    puff(out, 0.0f, 0.06f, 0.05f, rng.range(700.0f, 1000.0f), 0.8f, 0.4f, rng.next()); // thrown
    thud(out, rng, 0.24f, 0.7f, 0.4f);
    for (int i = 0; i < 3; ++i) puff(out, 0.36f + 0.2f * static_cast<float>(i), 0.03f, 0.04f, rng.range(1100.0f, 1700.0f), 1.0f, 0.4f, rng.next()); // turns round the cleat
    mix(out, creak(rng, {.length = 0.3f, .slow = 60.0f, .fast = 120.0f, .low = 450.0f, .high = 2100.0f, .q = 8.0f}), 0.7f, 0.85f);
    return {out, {}};
}

// Trouble
Clip leakGush(Rng& rng, int) {
    Clip clip;
    const Wander surge(rng, 9), pitch(rng, 7);
    White noise(rng.next());
    Pink deep(rng.next());
    Filter body(620.0f, 0.6f), spray(2600.0f, 0.5f), top(7000.0f, 0.6f), low(170.0f, 0.7f);
    int n = 0;
    clip.left = seamless(4.0f, [&](float phase) {
        if (n++ % 32 == 0) body.set(520.0f + 260.0f * pitch(phase), 0.6f);
        const float w = noise(), s = 0.65f + 0.35f * surge(phase);
        return s * (0.9f * body.band(w) + 0.45f * top.low(spray.band(w)) + 1.3f * low.band(deep()));
    });
    return clip;
}
Clip nailBlow(Rng& rng, int) {
    Samples out = silence(0.45f);
    const float f = rng.range(2050.0f, 2500.0f);
    ring(out, 0.0f, f, 0.035f, 0.30f);
    ring(out, 0.0f, 1.71f * f, 0.016f, 0.16f);
    ring(out, 0.0f, rng.range(235.0f, 290.0f), 0.045f, 0.75f, 0.25f); // the plank
    ring(out, 0.0f, rng.range(120.0f, 140.0f), 0.05f, 0.5f, 0.3f);
    puff(out, 0.0f, 0.0006f, 0.008f, 1900.0f, 0.7f, 0.8f, rng.next());
    fadeOut(out, 0.15f);
    return {out, {}};
}
Clip pumpStroke(Rng& rng, int) {
    Samples out = silence(0.75f);
    ring(out, 0.0f, rng.range(150.0f, 180.0f), 0.04f, 0.5f, 0.3f);           // the handle at its stop
    puff(out, 0.05f, 0.10f, 0.10f, rng.range(480.0f, 620.0f), 0.8f, 0.55f, rng.next()); // sucking
    puff(out, 0.24f, 0.05f, 0.13f, rng.range(1300.0f, 1700.0f), 0.6f, 0.40f, rng.next()); // and out
    for (int i = 0; i < 9; ++i) bubble(out, 0.20f + 0.35f * rng.uniform(), rng.range(420.0f, 1100.0f), 0.10f);
    fadeOut(out, 0.2f);
    return {out, {}};
}
Clip shipBell(Rng&, int) { // two pairs, quickly
    Samples out = silence(3.2f);
    for (const float at : {0.0f, 0.26f, 0.72f, 0.98f})
        for (const auto& [ratio, tau, gain] : {std::tuple(1.0f, 0.65f, 0.20f), std::tuple(1.006f, 0.6f, 0.10f), std::tuple(2.01f, 0.4f, 0.15f), std::tuple(2.76f, 0.22f, 0.10f), std::tuple(4.1f, 0.10f, 0.06f)}) ring(out, at, 830.0f * ratio, tau, gain);
    fadeOut(out, 0.9f);
    return {out, {}};
}
Clip bellStroke(Rng& rng, int) { // the same bell, once, left to ring
    Samples out = silence(4.5f);
    for (const auto& [ratio, tau, gain] : {std::tuple(0.5f, 1.3f, 0.07f), std::tuple(1.0f, 1.0f, 0.21f), std::tuple(1.006f, 0.95f, 0.11f), std::tuple(2.01f, 0.55f, 0.14f), std::tuple(2.76f, 0.28f, 0.10f), std::tuple(4.1f, 0.11f, 0.06f)}) ring(out, 0.0f, 830.0f * ratio, tau * rng.range(0.93f, 1.07f), gain * rng.range(0.8f, 1.2f));
    fadeOut(out, 1.5f);
    return {out, {}};
}

Clip cannonFire(Rng& rng, int) {
    // The crack, the boom that is felt more than heard, and the roll that comes back over the water
    Samples out = silence(4.2f);
    puff(out, 0.0f, 0.0004f, 0.010f, 2600.0f, 0.5f, 1.6f, rng.next());
    puff(out, 0.0f, 0.001f, 0.09f, 420.0f, 0.5f, 2.4f, rng.next());
    puff(out, 0.005f, 0.004f, 0.30f, 130.0f, 0.6f, 3.0f, rng.next());
    ring(out, 0.0f, rng.range(44.0f, 52.0f), 0.28f, 1.7f, 0.9f);
    ring(out, 0.0f, rng.range(76.0f, 88.0f), 0.16f, 1.0f, 0.7f);
    for (int i = 0; i < 6; ++i) puff(out, 0.25f + 0.32f * static_cast<float>(i) + rng.range(0.0f, 0.15f), 0.08f, 0.35f, rng.range(90.0f, 210.0f), 0.6f, 0.7f / (1.0f + 0.7f * static_cast<float>(i)), rng.next());
    fadeOut(out, 1.2f);
    return {out, {}};
}
Clip cannonLoad(Rng& rng, int) {
    Samples out = silence(0.8f);
    puff(out, 0.0f, 0.09f, 0.05f, rng.range(800.0f, 1200.0f), 0.8f, 0.35f, rng.next()); // the rammer slides in
    thud(out, rng, 0.17f, 0.8f, 0.6f);
    clink(out, rng, 0.18f, rng.range(520.0f, 700.0f), 0.05f, 0.25f);
    fadeOut(out, 0.2f);
    return {out, {}};
}

} // namespace ocean::sounds
