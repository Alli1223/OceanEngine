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

// Things in people's hands
namespace ocean::sounds {
using namespace synth;

Clip dig(Rng& rng, int) {
    Samples out = silence(0.95f);
    // The blade goes in, and the sand slides off it
    puff(out, 0.0f, 0.02f, 0.05f, rng.range(1500.0f, 2100.0f), 0.6f, 0.8f, rng.next());
    puff(out, 0.02f, 0.012f, 0.05f, 150.0f, 0.7f, 0.9f, rng.next());
    ring(out, 0.015f, rng.range(900.0f, 1250.0f), 0.03f, 0.07f);
    puff(out, 0.36f, 0.08f, 0.10f, rng.range(1000.0f, 1500.0f), 0.5f, 0.45f, rng.next());
    puff(out, 0.50f, 0.05f, 0.09f, rng.range(2400.0f, 3400.0f), 0.5f, 0.28f, rng.next());
    fadeOut(out, 0.25f);
    return {out, {}};
}
Clip paper(Rng& rng, int) {
    Samples out = silence(0.8f);
    for (int i = 0; i < 26; ++i) {
        const float x = rng.uniform();
        puff(out, 0.02f + 0.55f * x, 0.002f, rng.range(0.004f, 0.02f), rng.range(1800.0f, 5200.0f), 1.2f, 0.45f * (1.0f - 0.6f * x), rng.next());
    }
    puff(out, 0.0f, 0.15f, 0.15f, 2600.0f, 0.5f, 0.12f, rng.next());
    fadeOut(out, 0.2f);
    return {out, {}};
}
Clip cluck(Rng& rng, int variant) { // "bok, bok... b'gok"
    Samples out = silence(1.3f);
    const int soft = rng.rangeInt(1, 3);
    float at = 0.0f;
    for (int i = 0; i <= soft; ++i) {
        const bool last = i == soft && variant % 2 == 0;
        const float length = last ? 0.24f : rng.range(0.055f, 0.085f), top = rng.range(560.0f, 660.0f) * (last ? 1.5f : 1.0f);
        float phase = 0.0f;
        White white(rng.next());
        Filter throat(1150.0f, 2.2f), beak(2500.0f, 1.8f);
        for (size_t k = 0; seconds(k) < length; ++k) {
            const float x = seconds(k) / length, f = top * (last ? 0.72f + 0.5f * x - 0.28f * x * x : 1.0f - 0.35f * x), e = step(0.0f, 0.10f, x) * (1.0f - step(0.45f, 1.0f, x));
            phase = std::fmod(phase + f / kRate, 1.0f);
            const float s = 1.0f - 2.0f * phase + 0.12f * white();
            const size_t to = k + frames(at);
            if (to < out.size()) out[to] += e * (last ? 1.0f : 0.6f) * (throat.band(s) + 0.5f * beak.band(s));
        }
        at += length + rng.range(0.07f, 0.22f);
    }
    fadeOut(out, 0.1f);
    return {out, {}};
}
Clip hail(Rng& rng, int variant) { // "land ho": a short call, then a long one that rises and falls away
    Samples out = silence(1.7f);
    struct Call {
        float at, length, from, to, first, second, gain;
    };
    const float base = 205.0f * rng.range(0.94f, 1.08f), lift = variant % 2 ? 1.50f : 1.34f;
    float phase = 0.0f;
    White breath(rng.next());
    for (const Call& c : {Call{0.02f, 0.20f, base, 1.08f * base, 690.0f, 1250.0f, 0.75f}, Call{0.27f, 0.80f + 0.05f * static_cast<float>(variant % 3), lift * base, 0.92f * lift * base, 480.0f, 860.0f, 1.0f}}) {
        Filter mouth(c.first, 4.0f), front(c.second, 5.0f), top(2600.0f, 2.0f), chest(300.0f, 1.0f);
        for (size_t k = 0; seconds(k) < c.length; ++k) {
            const float x = seconds(k) / c.length, e = step(0.0f, 0.10f, x) * (1.0f - step(0.55f, 1.0f, x));
            const float wobble = 0.012f * std::sin(seconds(k) * 2.0f * kPi * 5.6f) * step(0.3f, 0.6f, x);
            phase = std::fmod(phase + (c.from + (c.to - c.from) * x) * (1.0f + 0.05f * std::sin(x * kPi) + wobble) / kRate, 1.0f);
            const float glottis = 1.0f - 2.0f * phase + 0.10f * breath();
            const size_t to = k + frames(c.at);
            if (to < out.size()) out[to] += c.gain * e * (0.80f * mouth.band(glottis) + 0.50f * front.band(glottis) + 0.12f * top.band(glottis) + 0.22f * chest.low(glottis));
        }
    }
    fadeOut(out, 0.1f);
    return {out, {}};
}

Clip mumble(Rng& rng, int variant) { // the tune of a sentence without its words
    Samples out = silence(1.9f);
    constexpr std::array<std::pair<float, float>, 6> kVowels{{{640.0f, 1150.0f}, {470.0f, 1750.0f}, {330.0f, 2050.0f}, {480.0f, 880.0f}, {350.0f, 780.0f}, {560.0f, 1450.0f}}}; // formants
    const int syllables = 3 + variant % 5;
    const bool question = variant % 3 == 2;
    float at = 0.02f, phase = 0.0f;
    White breath(rng.next());
    for (int i = 0; i < syllables; ++i) {
        const auto& [f1, f2] = kVowels[static_cast<size_t>(rng.rangeInt(0, 5))];
        const float x0 = static_cast<float>(i) / static_cast<float>(syllables), last = i + 1 == syllables ? 1.0f : 0.0f;
        const float length = rng.range(0.10f, 0.16f) + 0.08f * last, base = 168.0f * (1.10f - 0.20f * x0) * rng.range(0.94f, 1.08f), stress = rng.range(0.65f, 1.0f);
        Filter mouth(f1, 3.2f), front(f2, 4.5f), chest(230.0f, 1.0f);
        for (size_t k = 0; seconds(k) < length; ++k) {
            const float x = seconds(k) / length, e = step(0.0f, 0.22f, x) * (1.0f - step(0.55f, 1.0f, x));
            const float f = base * (1.0f + 0.06f * std::sin(x * kPi) + last * (question ? 0.35f * x : -0.12f * x));
            phase = std::fmod(phase + f / kRate, 1.0f);
            const float glottis = 1.0f - 2.0f * phase + 0.05f * breath(); // soft: the filters take the edge off
            const size_t to = k + frames(at);
            if (to < out.size()) out[to] += stress * e * (0.75f * mouth.band(glottis) + 0.30f * front.band(glottis) + 0.35f * chest.low(glottis));
        }
        at += length * rng.range(0.92f, 1.15f) + (rng.chance(0.18f) ? 0.09f : 0.0f);
    }
    fadeOut(out, 0.1f);
    return {out, {}};
}
Clip pluck(Rng& rng, int) { // leaves aside, and off it comes
    Samples out = silence(0.55f);
    for (int i = 0; i < 26; ++i) puff(out, 0.24f * rng.uniform(), 0.002f, rng.range(0.006f, 0.02f), rng.range(2200.0f, 6500.0f), 1.0f, 0.16f * rng.range(0.3f, 1.0f), rng.next());
    puff(out, 0.27f, 0.0005f, 0.007f, rng.range(1300.0f, 1900.0f), 1.6f, 1.0f, rng.next());
    ring(out, 0.27f, rng.range(330.0f, 430.0f), 0.035f, 0.5f, 0.5f);
    for (int i = 0; i < 12; ++i) puff(out, 0.29f + 0.14f * rng.uniform(), 0.002f, 0.012f, rng.range(2500.0f, 6000.0f), 1.0f, 0.10f, rng.next());
    fadeOut(out, 0.05f);
    return {out, {}};
}
Clip coins(Rng& rng, int) {
    Samples out = silence(1.3f);
    for (int i = 0; i < 15; ++i) {
        const float at = 0.62f * std::pow(rng.uniform(), 1.4f), f = rng.range(2300.0f, 4300.0f), g = rng.range(0.08f, 0.24f);
        ring(out, at, f, rng.range(0.05f, 0.14f), g);
        ring(out, at, f * 1.53f, 0.05f, 0.5f * g);
        ring(out, at, f * 2.31f, 0.025f, 0.3f * g);
        puff(out, at, 0.0004f, 0.003f, 5200.0f, 0.8f, 0.5f * g, rng.next());
    }
    puff(out, 0.0f, 0.01f, 0.06f, 500.0f, 0.6f, 0.12f, rng.next()); // the purse
    fadeOut(out, 0.4f);
    return {out, {}};
}
Clip chestThud(Rng& rng, int) {
    Samples out = silence(0.9f);
    for (const auto& [at, gain] : {std::pair{0.0f, 1.0f}, std::pair{rng.range(0.05f, 0.09f), 0.4f}}) { // one edge, then flat
        ring(out, at, rng.range(82.0f, 98.0f), 0.07f, 0.9f * gain, 0.5f);
        ring(out, at, rng.range(190.0f, 230.0f), 0.04f, 0.45f * gain, 0.3f);
        puff(out, at, 0.0015f, 0.02f, 620.0f, 0.6f, 0.6f * gain, rng.next());
    }
    for (int i = 0; i < 5; ++i) ring(out, 0.02f + 0.16f * rng.uniform(), rng.range(2100.0f, 3700.0f), 0.05f, 0.022f); // something shifts inside
    fadeOut(out, 0.3f);
    return {out, {}};
}
Clip discovery(Rng&, int) { // a small rising phrase on something like a glockenspiel and a low string
    Samples out = silence(3.4f);
    constexpr std::array<std::pair<float, float>, 6> kNotes{{{0.0f, 392.0f}, {0.14f, 493.9f}, {0.28f, 587.3f}, {0.46f, 784.0f}, {0.46f, 987.8f}, {0.66f, 1174.7f}}};
    for (const auto& [at, f] : kNotes) {
        ring(out, at, f, 0.75f, 0.24f);
        ring(out, at, 2.756f * f, 0.16f, 0.055f);
        ring(out, at, 5.40f * f, 0.05f, 0.022f);
    }
    for (size_t i = 0; i < out.size(); ++i) {
        const float t = seconds(i), e = step(0.0f, 0.35f, t) * (1.0f - step(1.2f, 3.0f, t));
        for (const float f : {98.0f, 196.4f, 293.9f}) out[i] += 0.045f * e * std::sin(2.0f * kPi * f * t);
    }
    fadeOut(out, 0.8f);
    return {out, {}};
}

} // namespace ocean::sounds
