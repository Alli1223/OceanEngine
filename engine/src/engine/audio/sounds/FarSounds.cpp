#include "engine/audio/Sounds.hpp"

// The volcanic and the snowy islands.
namespace ocean::sounds {

using namespace synth;

Clip rumble(Rng& rng, int) { // the ground shakes, stones rattle down
    const float length = rng.range(8.0f, 11.0f);
    Samples out = silence(length);
    const Wander heave(rng, 9), grind(rng, 23);
    Pink deep(rng.next()), mid(rng.next());
    White slow(rng.next());
    Filter low(58.0f, 0.8f), body(150.0f, 0.6f), rough(13.0f, 0.7f);
    for (size_t i = 0; i < out.size(); ++i) {
        const float x = static_cast<float>(i) / static_cast<float>(out.size());
        const float level = step(0.0f, 0.14f, x) * (1.0f - step(0.55f, 1.0f, x)) * (0.45f + 0.75f * heave(x));
        out[i] = (3.0f * low.band(deep()) + (0.5f + 0.9f * grind(x)) * body.low(mid())) * std::clamp(1.0f + 12.0f * rough.low(slow()), 0.4f, 1.9f) * level;
    }
    for (int i = 0; i < 34; ++i) puff(out, length * rng.range(0.12f, 0.8f), 0.001f, rng.range(0.008f, 0.04f), rng.range(240.0f, 1300.0f), 1.2f, rng.range(0.02f, 0.12f), rng.next());
    fadeOut(out, 0.4f);
    return {out, {}};
}

Clip lavaBubble(Rng& rng, int) { // thick and slow: big bubbles that swell and burst
    constexpr float kLength = 9.0f;
    const Wander surge(rng, 11);
    Pink a(rng.next());
    Filter low(85.0f, 0.7f), hiss(1900.0f, 0.5f);
    Samples bed = seamless(kLength, [&](float phase) {
        const float x = a();
        return 0.55f * low.band(x) * (0.5f + 0.7f * surge(phase)) + 0.045f * hiss.band(x);
    });
    Samples blobs = silence(kLength + 1.0f);
    for (int i = 0; i < 44; ++i) {
        const float at = rng.range(0.0f, kLength), big = rng.uniform();
        bubble(blobs, at, 75.0f + 190.0f * (1.0f - big) * (1.0f - big), 0.25f + 0.35f * big, 0.35f);
        puff(blobs, at + 0.05f, 0.004f, 0.03f + 0.05f * big, 260.0f + 240.0f * (1.0f - big), 0.9f, 0.12f + 0.20f * big, rng.next());
    }
    mix(bed, wrapped(blobs, bed.size()));
    return {bed, {}};
}

namespace {
struct Reed { // a buzzing throat
    float phase = 0.0f;
    float operator()(float f) { return phase += f / kRate, phase -= std::floor(phase), 2.0f * phase - 1.0f; }
};
} // namespace

Clip penguin(Rng& rng, int variant) { // a small trumpet, in a stutter
    Samples out;
    const int notes = variant % 3 == 0 ? 1 : rng.rangeInt(3, 6);
    const float pitch = rng.range(330.0f, 430.0f);
    float at = 0.0f;
    for (int n = 0; n < notes; ++n) {
        const float length = notes == 1 ? rng.range(0.5f, 0.75f) : rng.range(0.13f, 0.22f), buzz = rng.range(24.0f, 34.0f);
        Samples call = silence(length + 0.02f);
        Reed r;
        White breath(rng.next());
        Filter beak(1250.0f, 2.2f), throat(700.0f, 1.8f), air(2600.0f, 1.0f);
        for (size_t i = 0; i < call.size(); ++i) {
            const float t = seconds(i), x = t / length;
            const float s = r(pitch * (0.80f + 0.26f * step(0.0f, 0.35f, x) - 0.16f * step(0.6f, 1.0f, x)));
            call[i] = (beak.band(s) + 0.8f * throat.band(s) + 0.10f * air.band(breath())) * step(0.0f, 0.10f, x) * (1.0f - step(0.65f, 1.0f, x)) * (1.0f + 0.65f * std::sin(2.0f * kPi * buzz * t));
        }
        mix(out, call, 1.0f, at);
        at += length + rng.range(0.03f, 0.09f);
    }
    return {out, {}};
}

Clip seal(Rng& rng, int variant) { // "Arf, arf!"
    Samples out;
    const int barks = variant % 2 ? rng.rangeInt(2, 4) : 1;
    const float pitch = rng.range(190.0f, 260.0f);
    float at = 0.0f;
    for (int n = 0; n < barks; ++n) {
        const float length = barks == 1 ? rng.range(0.55f, 0.8f) : rng.range(0.24f, 0.34f);
        Samples bark = silence(length + 0.02f);
        Reed r;
        White breath(rng.next());
        Filter mouth(620.0f, 2.6f), front(1150.0f, 2.8f), chest(260.0f, 1.0f);
        for (size_t i = 0; i < bark.size(); ++i) {
            const float t = seconds(i), x = t / length;
            const float s = r(pitch * (0.78f + 0.34f * step(0.0f, 0.22f, x) - 0.40f * step(0.35f, 1.0f, x))) + 0.22f * breath();
            if (i % 32 == 0) mouth.set(430.0f + 420.0f * step(0.02f, 0.25f, x) - 200.0f * step(0.5f, 1.0f, x), 2.6f);
            bark[i] = (mouth.band(s) + 0.55f * front.band(s) + 0.6f * chest.band(s)) * step(0.0f, 0.07f, x) * (1.0f - step(0.5f, 1.0f, x)) * (1.0f + 0.3f * std::sin(2.0f * kPi * 43.0f * t));
        }
        mix(out, bark, 1.0f, at);
        at += length + rng.range(0.06f, 0.20f);
    }
    return {out, {}};
}

} // namespace ocean::sounds
