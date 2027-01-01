#include "engine/audio/Scores.hpp"
#include "engine/audio/Sounds.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

// Every instrument plays every tune (audio/Scores.cpp), as long and as fast as all the others: they fit together
// when they begin at the same moment. The first is that of Motion::Concertina, a beat every half second.
namespace ocean::sounds {
using namespace synth;

namespace {
constexpr float kHalf = 16.0f; // seconds
float pitchOf(int key) { return 440.0f * std::exp2(static_cast<float>(key - 69) / 12.0f); }

// each(at, length, key, which) for every note of the melody
template <class F> void melody(const Score& s, F&& each) {
    int which = 0;
    for (int half = 0; half < 2; ++half) {
        float at = 0.0f;
        for (const Note& n : half ? s.second : s.first) {
            const float length = std::min(n.beats * s.beat, kHalf - at);
            if (length <= 0.001f) continue;
            if (n.key) each(kHalf * static_cast<float>(half) + at, length, n.key, which++);
            at += length;
        }
    }
}
// each(at, bar's chord, pulse, beat) for every beat
template <class F> void beats(const Score& s, F&& each) {
    const int inHalf = static_cast<int>(std::lround(kHalf / s.beat));
    for (int i = 0; i < 2 * inHalf; ++i) {
        const auto& bars = i < inHalf ? s.under : s.louder;
        const auto bar = static_cast<size_t>(i % inHalf / s.inBar);
        if (bar < bars.size()) each(static_cast<float>(i) * s.beat, bars[bar], pulse(s, i % inHalf), i);
    }
}
Clip whole(Samples out) { return {wrapped(std::move(out), frames(2.0f * kHalf)), {}}; }
} // namespace

// Two reeds to a note, a hair apart; the bellows turn every second.
Clip concertina(Rng& rng, int tune) {
    const Score& s = score(tune);
    Samples out = silence(2.0f * kHalf + 1.0f);
    const auto reed = [&](float at, float length, int key, float gain) {
        for (const float apart : {0.9985f, 1.0035f}) {
            const float f = pitchOf(key) * apart, start = rng.uniform();
            for (size_t i = 0; seconds(i) < length && frames(at) + i < out.size(); ++i) {
                const float t = seconds(i), e = step(0.0f, 0.035f, t) * (1.0f - step(length - 0.06f, length, t));
                const float bellows = 0.80f + 0.20f * std::sin(kPi * (at + t)), p = 2.0f * kPi * std::fmod(f * t + start, 1.0f);
                out[frames(at) + i] += 0.5f * gain * e * bellows * (std::sin(p) + 0.62f * std::sin(2.0f * p) + 0.42f * std::sin(3.0f * p) + 0.22f * std::sin(4.0f * p) + 0.15f * std::sin(5.0f * p) + 0.07f * std::sin(7.0f * p));
            }
        }
    };
    melody(s, [&](float at, float length, int key, int) {
        reed(at, 0.93f * length, key, 0.30f);
        if (at >= kHalf) reed(at, 0.93f * length, key - 12, 0.13f);
    });
    beats(s, [&](float at, const std::array<int, 4>& bar, Pulse what, int) {
        const float room = s.inBar == 6 ? 0.24f : s.beat;
        if (what == Pulse::Bass) reed(at, 0.75f * room, bar[0], 0.20f);
        else if (what == Pulse::Chord)
            for (size_t k = 1; k < 4; ++k) reed(at, 0.42f * room, bar[k], 0.085f);
    });
    Filter low(3400.0f, 0.7f);
    for (float& x : out) x = low.low(x);
    return whole(std::move(out));
}

// A bow on gut: a rich, uneven tone through a small wooden body, a second string below it now and then.
Clip fiddle(Rng& rng, int tune) {
    const Score& s = score(tune);
    Samples out = silence(2.0f * kHalf + 1.0f), rosin = silence(2.0f * kHalf + 1.0f);
    White white(rng.next());
    const auto bow = [&](float at, float length, int key, float gain, bool falls) {
        const float f = pitchOf(key), slide = falls ? 0.035f : 0.0f, wobble = rng.range(5.2f, 6.2f);
        float phase = rng.uniform();
        for (size_t i = 0; seconds(i) < length + 0.03f && frames(at) + i < out.size(); ++i) {
            const float t = seconds(i), e = step(0.0f, 0.045f, t) * (1.0f - step(length - 0.03f, length + 0.03f, t));
            const float shake = 0.0065f * step(0.16f, 0.42f, t) * std::sin(2.0f * kPi * wobble * t);
            const float now = f * (1.0f + shake - slide * (1.0f - step(0.0f, 0.06f, t)));
            phase = std::fmod(phase + now / kRate, 1.0f);
            // A saw with its corners taken off, or it would whine
            const float corner = std::clamp(now * 3.0f / kRate, 0.004f, 0.08f), saw = phase < 1.0f - corner ? 2.0f * phase / (1.0f - corner) - 1.0f : 1.0f - 2.0f * (phase - 1.0f + corner) / corner;
            const float press = 0.80f + 0.20f * std::sin(kPi * std::min(t / length, 1.0f)) + 0.25f * hit(t, 0.02f, 0.05f);
            out[frames(at) + i] += gain * e * press * saw;
            rosin[frames(at) + i] += gain * e * (0.10f + 0.55f * hit(t, 0.004f, 0.018f)) * white();
        }
    };
    melody(s, [&](float at, float length, int key, int which) {
        const bool slurred = s.inBar == 6 && which % 3 == 1; // two on one bow
        bow(at, slurred ? length : 0.94f * length, key, 0.34f, length > 0.6f);
        if (length >= 0.45f && key >= 69 && which % 2 == 0) bow(at, 0.9f * length, key - (key % 12 == 2 ? 12 : 7), 0.11f, false); // the string below
    });
    std::array<Filter, 5> body{Filter{285.0f, 2.2f}, {465.0f, 2.6f}, {980.0f, 1.6f}, {1750.0f, 1.8f}, {2900.0f, 1.5f}};
    constexpr std::array<float, 5> kAnswers{0.75f, 0.85f, 0.70f, 0.42f, 0.40f};
    Filter air(3600.0f, 0.8f), top(5200.0f, 0.7f), rumble(170.0f, 0.7f);
    for (size_t i = 0; i < out.size(); ++i) {
        const float x = rumble.high(out[i]);
        float y = 0.22f * x + 0.35f * air.band(rosin[i]);
        for (size_t k = 0; k < body.size(); ++k) y += kAnswers[k] * body[k].band(x);
        out[i] = top.low(y);
    }
    return whole(std::move(out));
}

// Nearly a pure tone an octave up, with breath round it and a flick of the finger before a note.
Clip whistle(Rng& rng, int tune) {
    const Score& s = score(tune);
    Samples out = silence(2.0f * kHalf + 1.0f), breath = silence(2.0f * kHalf + 1.0f);
    White white(rng.next());
    float phase = 0.0f;
    const auto blow = [&](float at, float length, int key, float gain) {
        const float f = pitchOf(key + 12);
        for (size_t i = 0; seconds(i) < length && frames(at) + i < out.size(); ++i) {
            const float t = seconds(i), e = step(0.0f, 0.018f, t) * (1.0f - step(length - 0.025f, length, t));
            const float waver = std::sin(2.0f * kPi * 5.0f * t) * step(0.25f, 0.55f, t);
            phase = std::fmod(phase + f * (1.0f + 0.003f * waver - 0.012f * std::exp(-t / 0.02f)) / kRate, 1.0f);
            const float p = 2.0f * kPi * phase;
            out[frames(at) + i] += gain * e * (1.0f + 0.12f * waver) * (std::sin(p) + 0.16f * std::sin(2.0f * p) + 0.07f * std::sin(3.0f * p));
            breath[frames(at) + i] += gain * e * (0.10f + 0.5f * std::exp(-t / 0.012f)) * white();
        }
    };
    melody(s, [&](float at, float length, int key, int which) {
        const bool flick = length > 0.2f && which % 3 == 0;
        if (flick) blow(at, 0.045f, key + 2, 0.24f);
        blow(at + (flick ? 0.045f : 0.0f), 0.92f * length - (flick ? 0.045f : 0.0f), key, 0.30f);
    });
    Filter hiss(3800.0f, 0.9f);
    for (size_t i = 0; i < out.size(); ++i) out[i] += 0.5f * hiss.band(breath[i]);
    return whole(std::move(out));
}

// A skin on a wooden hoop, struck with a short stick: deep in the middle, dry at the edge.
Clip handDrum(Rng& rng, int tune) {
    const Score& s = score(tune);
    Samples out = silence(2.0f * kHalf + 1.0f);
    const auto deep = [&](float at, float gain) {
        ring(out, at, rng.range(84.0f, 90.0f), 0.13f, 0.9f * gain, 0.55f);
        ring(out, at, 151.0f, 0.07f, 0.40f * gain, 0.25f);
        ring(out, at, 236.0f, 0.04f, 0.22f * gain, 0.1f);
        puff(out, at, 0.001f, 0.012f, 900.0f, 0.8f, 0.28f * gain, rng.next());
    };
    const auto edge = [&](float at, float gain) {
        ring(out, at, rng.range(330.0f, 350.0f), 0.030f, 0.34f * gain, 0.1f);
        ring(out, at, 720.0f, 0.014f, 0.24f * gain);
        puff(out, at, 0.0006f, 0.010f, 2300.0f, 1.0f, 0.36f * gain, rng.next());
    };
    beats(s, [&](float at, const std::array<int, 4>&, Pulse what, int i) {
        at += rng.range(0.0f, 0.006f);
        const int bar = i / s.inBar, in = i % s.inBar;
        if (what == Pulse::Bass) deep(at, in == 0 ? 1.0f : 0.72f);
        else if (what == Pulse::Chord) edge(at, s.inBar == 3 ? 0.55f : 0.8f);
        else edge(at, 0.32f);
        if (s.inBar == 4 && in % 2 == 1) edge(at + 0.5f * s.beat, 0.42f);
        if (s.inBar == 4 && in == 2) edge(at + 0.5f * s.beat, 0.30f);
        if (bar % 4 == 3 && in == s.inBar - 1) // a roll into the next line
            for (int k = 1; k < 4; ++k) edge(at + 0.25f * static_cast<float>(k) * s.beat, 0.35f + 0.12f * static_cast<float>(k));
    });
    return whole(std::move(out));
}

Clip howl(Rng& rng, int) { // of a dog that has been moved by the music
    const float length = rng.range(1.6f, 2.4f), pitch = rng.range(340.0f, 420.0f);
    Samples out = silence(length);
    White white(rng.next());
    Filter a(620.0f, 3.0f), b(1250.0f, 3.0f);
    float phase = 0.0f;
    for (size_t i = 0; i < out.size(); ++i) {
        const float x = static_cast<float>(i) / static_cast<float>(out.size()), t = seconds(i);
        const float f = pitch * (0.72f + 0.34f * step(0.0f, 0.28f, x) - 0.22f * step(0.62f, 1.0f, x)) * (1.0f + 0.010f * std::sin(2.0f * kPi * 5.5f * t));
        phase = std::fmod(phase + f / kRate, 1.0f);
        const float p = 2.0f * kPi * phase, tone = std::sin(p) + 0.5f * std::sin(2.0f * p) + 0.25f * std::sin(3.0f * p) + 0.05f * white();
        out[i] = (0.5f * tone + a.band(tone) + 0.4f * b.band(tone)) * step(0.0f, 0.12f, x) * (1.0f - step(0.66f, 1.0f, x));
    }
    return {out, {}};
}

} // namespace ocean::sounds
