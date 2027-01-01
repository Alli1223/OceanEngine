#include "engine/audio/Sounds.hpp"

#include <array>
#include <span>

// What people make sound at home: plumbing, sleeping, eating, and music.
namespace ocean::sounds {
using namespace synth;

namespace {
struct Note {
    float beats;
    int key; // MIDI number, 0 = a rest
};
float pitchOf(int key) { return 440.0f * std::exp2(static_cast<float>(key - 69) / 12.0f); }

// A struck string: harmonics that are a little sharp, the high ones gone first.
void string(Samples& out, float at, int key, float gain, float length, float bright) {
    const float f = pitchOf(key);
    for (int h = 1; h <= 7; ++h) {
        const auto n = static_cast<float>(h);
        const float frequency = n * f * std::sqrt(1.0f + 0.0005f * n * n);
        if (frequency > 9000.0f) break;
        ring(out, at, frequency, length / (0.6f + 0.55f * n), gain * std::pow(bright, n - 1.0f) / n);
    }
}
float play(Samples& out, std::span<const Note> tune, float at, float beat, int shift, float gain, float length, float bright, Rng& rng) {
    for (const Note& n : tune) {
        if (n.key) string(out, at + rng.range(0.0f, 0.008f), n.key + shift, gain * rng.range(0.82f, 1.0f), length, bright);
        at += n.beats * beat;
    }
    return at;
}
void chords(Samples& out, float at, float beat, std::span<const std::array<int, 4>> bars, float gain, float length, float bright, Rng& rng) { // bass, and the chord after it
    for (const auto& bar : bars)
        for (int i = 0; i < 4; ++i, at += beat) {
            if (i % 2 == 0) string(out, at, bar[0] + (i == 2 ? 7 : 0), 0.8f * gain, length, bright);
            else
                for (size_t k = 1; k < 4; ++k) string(out, at + rng.range(0.0f, 0.01f), bar[k], 0.36f * gain, 0.45f * length, bright);
        }
}
} // namespace

Clip flush(Rng& rng, int) {
    // The chain, water rushing down the pipe, a gurgle, and the tank filling again
    Samples out = silence(5.2f);
    puff(out, 0.0f, 0.001f, 0.012f, 1900.0f, 2.0f, 0.5f, rng.next());
    ring(out, 0.05f, 240.0f, 0.05f, 0.5f, 0.3f);
    Pink noise(rng.next());
    Filter pipe(420.0f, 1.2f), spray(1700.0f, 0.7f), refill(2900.0f, 1.4f);
    const Wander churn(rng, 60);
    for (size_t i = frames(0.12f); i < out.size(); ++i) {
        const float t = seconds(i), rush = step(0.12f, 0.45f, t) * (1.0f - step(1.5f, 2.9f, t)), x = noise() * (0.7f + 0.6f * churn(t / 5.2f));
        pipe.set(420.0f + 260.0f * rush - 90.0f * step(1.4f, 2.8f, t), 1.3f);
        out[i] += rush * (1.5f * pipe.band(x) + 0.7f * spray.band(x)) + 0.10f * step(1.8f, 2.8f, t) * (1.0f - step(4.2f, 5.1f, t)) * refill.band(x);
    }
    bubbles(out, rng, 1.6f, 3.1f, 26, 160.0f, 520.0f, 0.24f);
    fadeOut(out, 0.4f);
    return {out, {}};
}

Clip snore(Rng& rng, int) { // in, rattling; out, a sigh
    Samples out = silence(3.0f);
    White a(rng.next());
    Filter nose(rng.range(300.0f, 380.0f), 2.2f), throat(780.0f, 1.8f), sigh(1100.0f, 0.8f);
    float phase = 0.0f;
    const float base = rng.range(27.0f, 34.0f);
    for (size_t i = 0; i < out.size(); ++i) {
        const float t = seconds(i), in = swell(t / 1.25f), away = swell((t - 1.55f) / 1.2f);
        phase = std::fmod(phase + (base + 9.0f * in) / kRate, 1.0f);
        const float x = a() * (0.12f + 1.1f * std::exp(-6.0f * phase));
        out[i] = in * (1.3f * nose.band(x) + 0.55f * throat.band(x)) + 0.09f * away * sigh.band(a());
    }
    fadeOut(out, 0.1f);
    return {out, {}};
}

Clip bite(Rng& rng, int) { // the crunch, and chewing on it
    Samples out = silence(2.3f);
    auto crackle = [&](float at, float length, int count, float gain, float low, float high) {
        for (int i = 0; i < count; ++i) puff(out, at + length * std::pow(rng.uniform(), 1.3f), 0.0005f, rng.range(0.002f, 0.008f), rng.range(low, high), 1.2f, gain * rng.range(0.3f, 1.0f), rng.next());
    };
    crackle(0.0f, 0.13f, 26, 0.9f, 900.0f, 4200.0f);
    for (int i = 0; i < 4; ++i) crackle(0.55f + 0.42f * static_cast<float>(i), 0.12f, 12, 0.22f, 500.0f, 2000.0f);
    return {out, {}};
}

Clip gulp(Rng& rng, int) {
    Samples out = silence(1.3f);
    for (int i = 0; i < 3; ++i) {
        const float at = 0.05f + 0.38f * static_cast<float>(i) * rng.range(0.95f, 1.05f);
        bubble(out, at, rng.range(230.0f, 290.0f), 0.8f, 0.5f);
        ring(out, at + 0.035f, rng.range(120.0f, 150.0f), 0.03f, 0.5f, 0.6f);
        puff(out, at + 0.02f, 0.004f, 0.014f, 800.0f, 1.0f, 0.18f, rng.next());
    }
    return {out, {}};
}

Clip clack(Rng& rng, int) {
    Samples out = silence(0.3f);
    const float size = rng.range(0.9f, 1.15f);
    ring(out, 0.0f, 620.0f * size, 0.018f, 0.7f, 0.2f);
    ring(out, 0.0f, 1480.0f * size, 0.010f, 0.4f, 0.1f);
    ring(out, 0.0f, 210.0f * size, 0.03f, 0.4f, 0.3f);
    puff(out, 0.0f, 0.0006f, 0.004f, 2600.0f, 0.8f, 0.4f, rng.next());
    return {out, {}};
}

// "What shall we do with the drunken sailor" (traditional): verse, and the chorus an octave up. The
// tempo is that of Motion::PlayPiano, a beat every half second.
Clip piano(Rng& rng, int) {
    constexpr float kBeat = 0.5f, kLength = 32.0f;
    constexpr std::array<Note, 36> kVerse{{{1, 69}, {.5f, 69}, {.5f, 69}, {1, 69}, {.5f, 69}, {.5f, 69}, {1, 69}, {1, 62}, {1, 65}, {1, 69},
                                          {1, 67}, {.5f, 67}, {.5f, 67}, {1, 67}, {.5f, 67}, {.5f, 67}, {1, 67}, {1, 60}, {1, 64}, {1, 67},
                                          {1, 69}, {.5f, 69}, {.5f, 69}, {1, 69}, {.5f, 69}, {.5f, 69}, {1, 69}, {1, 71}, {1, 72}, {1, 74},
                                          {1, 72}, {1, 69}, {1, 67}, {1, 64}, {2, 62}, {2, 62}}};
    constexpr std::array<Note, 26> kChorus{{{2, 69}, {1.5f, 69}, {.5f, 69}, {1, 69}, {1, 62}, {1, 65}, {1, 69}, {2, 67}, {1.5f, 67}, {.5f, 67}, {1, 67}, {1, 60}, {1, 64}, {1, 67},
                                            {2, 69}, {1.5f, 69}, {.5f, 69}, {1, 69}, {1, 71}, {1, 72}, {1, 74}, {1, 72}, {1, 69}, {1, 67}, {1, 64}, {4, 62}}};
    constexpr std::array<int, 4> kDm{38, 57, 62, 65}, kC{36, 55, 60, 64};
    constexpr std::array<std::array<int, 4>, 8> kBars{kDm, kDm, kC, kC, kDm, kDm, kC, kDm};
    Samples out = silence(kLength + 3.0f);
    const float middle = play(out, kVerse, 0.0f, kBeat, 0, 0.42f, 1.1f, 0.62f, rng);
    play(out, kChorus, middle, kBeat, 12, 0.36f, 1.1f, 0.6f, rng);
    play(out, kChorus, middle, kBeat, 0, 0.22f, 1.1f, 0.6f, rng);
    chords(out, 0.0f, kBeat, kBars, 0.42f, 1.0f, 0.55f, rng);
    chords(out, middle, kBeat, kBars, 0.42f, 1.0f, 0.55f, rng);
    return {wrapped(std::move(out), frames(kLength)), {}};
}

// A little dance on plucked strings and a reed, through a brass horn. The beat is that of Motion::Dance.
Clip gramophone(Rng& rng, int) {
    constexpr float kBeat = 0.5f, kLength = 32.0f;
    constexpr std::array<Note, 43> kTune{{{.5f, 67}, {.5f, 71}, {.5f, 74}, {.5f, 71}, {1, 79}, {1, 74}, {.5f, 76}, {.5f, 74}, {.5f, 72}, {.5f, 71}, {2, 69},
                                         {.5f, 66}, {.5f, 69}, {.5f, 72}, {.5f, 69}, {1, 78}, {1, 72}, {.5f, 74}, {.5f, 72}, {.5f, 71}, {.5f, 69}, {2, 67},
                                         {.5f, 67}, {.5f, 71}, {.5f, 74}, {.5f, 71}, {1, 79}, {1, 83}, {.5f, 81}, {.5f, 79}, {.5f, 76}, {.5f, 72}, {2, 76},
                                         {.5f, 74}, {.5f, 76}, {.5f, 74}, {.5f, 71}, {.5f, 72}, {.5f, 69}, {1, 66}, {1, 67}, {1, 71}, {2, 67}}};
    constexpr std::array<int, 4> kG{43, 59, 62, 67}, kC{36, 60, 64, 67}, kD{38, 57, 60, 66};
    constexpr std::array<std::array<int, 4>, 8> kBars{kG, kD, kD, kG, kG, kC, kD, kG};
    Samples music = silence(kLength + 2.0f);
    for (int round = 0; round < 2; ++round) {
        const float start = 16.0f * static_cast<float>(round);
        const auto tune = std::span(kTune);
        play(music, tune, start, kBeat, 0, 0.36f, 0.35f, 0.75f, rng);
        chords(music, start, kBeat, kBars, 0.42f, 0.4f, 0.55f, rng);
        if (round == 0) continue;
        float at = start; // the reed joins in
        for (const Note& n : tune) {
            const float length = n.beats * kBeat * 0.92f, f = pitchOf(n.key);
            for (size_t i = 0; seconds(i) < length; ++i) {
                const float t = seconds(i), e = step(0.0f, 0.03f, t) * (1.0f - step(length - 0.05f, length, t)), p = 2.0f * kPi * f * t + 0.35f * std::sin(2.0f * kPi * 5.5f * t);
                music[frames(at) + i] += 0.10f * e * (std::sin(p) + 0.5f * std::sin(3.0f * p) + 0.22f * std::sin(5.0f * p));
            }
            at += n.beats * kBeat;
        }
    }
    music = wrapped(std::move(music), frames(kLength));
    Filter low(480.0f, 0.8f), horn(1250.0f, 1.1f), top(3200.0f, 0.7f);
    Pink hiss(rng.next());
    for (float& x : music) {
        const float y = std::tanh(1.6f * x); // the needle does what it can
        x = top.low(0.5f * low.high(y) + 0.9f * horn.band(y)) + 0.012f * hiss();
    }
    for (int i = 0; i < 130; ++i) { // dust in the groove, and a scratch that comes round
        const float at = rng.range(0.0f, kLength - 0.05f);
        puff(music, at, 0.0003f, 0.0012f, rng.range(1800.0f, 4000.0f), 1.0f, rng.range(0.04f, 0.16f), rng.next());
    }
    for (float at = 0.31f; at < kLength - 0.05f; at += 0.7692f) puff(music, at, 0.0003f, 0.0016f, 2500.0f, 1.0f, 0.10f, rng.next()); // 78 a minute
    return {music, {}};
}

// A shanty of our own on a concertina: two reeds to a note, a hair apart. The beat is that of Motion::Dance and
// Motion::Concertina; the bellows turn every second beat.
Clip concertina(Rng& rng, int) {
    constexpr float kBeat = 0.5f, kLength = 32.0f;
    constexpr std::array<Note, 30> kVerse{{{.5f, 62}, {.5f, 64}, {1, 66}, {1, 69}, {1, 69}, {.5f, 71}, {.5f, 69}, {1, 66}, {1, 62}, {1, 64},
                                          {1, 67}, {.5f, 66}, {.5f, 64}, {1, 62}, {1, 61}, {2, 64}, {.5f, 62}, {.5f, 64}, {1, 66}, {1, 69},
                                          {1, 74}, {.5f, 73}, {.5f, 71}, {1, 69}, {1, 66}, {1, 67}, {1, 64}, {1, 61}, {1, 64}, {5, 62}}};
    constexpr std::array<Note, 27> kChorus{{{2, 74}, {1, 74}, {1, 73}, {1, 71}, {1, 69}, {2, 66}, {1, 67}, {.5f, 69}, {.5f, 71}, {1, 69}, {1, 66}, {2, 64}, {1, 61}, {1, 64},
                                            {2, 74}, {1, 74}, {1, 76}, {1, 78}, {1, 74}, {2, 71}, {.5f, 69}, {.5f, 71}, {.5f, 69}, {.5f, 67}, {1, 66}, {1, 64}, {4, 62}}};
    constexpr std::array<int, 4> kD{50, 57, 62, 66}, kG{43, 59, 62, 67}, kA{45, 57, 61, 64};
    constexpr std::array<std::array<int, 4>, 8> kUnder{kD, kD, kA, kA, kD, kD, kA, kD}, kLoud{kD, kD, kG, kA, kD, kG, kA, kD};
    Samples out = silence(kLength + 1.0f);
    const auto reed = [&](float at, float length, int key, float gain) {
        for (const float apart : {0.9985f, 1.0035f}) {
            const float f = pitchOf(key) * apart, start = rng.uniform();
            for (size_t i = 0; seconds(i) < length && frames(at) + i < out.size(); ++i) {
                const float t = seconds(i), e = step(0.0f, 0.035f, t) * (1.0f - step(length - 0.06f, length, t));
                const float bellows = 0.80f + 0.20f * std::sin(kPi * (at + t) / (2.0f * kBeat)), p = 2.0f * kPi * (f * t + start);
                out[frames(at) + i] += 0.5f * gain * e * bellows * (std::sin(p) + 0.62f * std::sin(2.0f * p) + 0.42f * std::sin(3.0f * p) + 0.22f * std::sin(4.0f * p) + 0.15f * std::sin(5.0f * p) + 0.07f * std::sin(7.0f * p));
            }
        }
    };
    const auto tune = [&](std::span<const Note> notes, float at, int shift, float gain) {
        const float end = at + 16.0f;
        for (const Note& n : notes) {
            const float length = std::min(n.beats * kBeat, end - at);
            if (length <= 0.0f) break;
            reed(at, 0.93f * length, n.key + shift, gain);
            at += length;
        }
    };
    const auto under = [&](std::span<const std::array<int, 4>> bars, float at) {
        for (const auto& bar : bars)
            for (int i = 0; i < 4; ++i, at += kBeat) {
                if (i % 2 == 0) reed(at, 0.75f * kBeat, bar[0], 0.20f);
                else
                    for (size_t k = 1; k < 4; ++k) reed(at, 0.42f * kBeat, bar[k], 0.085f);
            }
    };
    tune(kVerse, 0.0f, 0, 0.30f), under(kUnder, 0.0f);
    tune(kChorus, 16.0f, 0, 0.30f), tune(kChorus, 16.0f, -12, 0.13f), under(kLoud, 16.0f);
    Filter low(3400.0f, 0.7f);
    for (float& x : out) x = low.low(x);
    return {wrapped(std::move(out), frames(kLength)), {}};
}

} // namespace ocean::sounds
