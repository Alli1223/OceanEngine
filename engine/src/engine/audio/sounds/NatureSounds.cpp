#include "engine/audio/Sounds.hpp"

namespace ocean::sounds {
using namespace synth;

namespace {
// A throat: a buzzing source whose pitch follows a curve, through a mouth of two or three resonances.
struct Voice {
    float phase = 0.0f;
    float saw(float frequency) {
        phase += frequency / kRate;
        phase -= std::floor(phase);
        // The corner rounded off, against aliasing
        const float edge = std::min(frequency / kRate, 0.5f);
        float s = 2.0f * phase - 1.0f;
        if (phase < edge) { const float t = phase / edge; s -= t + t - t * t - 1.0f; }
        else if (phase > 1.0f - edge) { const float t = (phase - 1.0f) / edge; s -= t * t + t + t + 1.0f; }
        return s;
    }
};
} // namespace

Clip gull(Rng& rng, int variant) {
    // "Kyow... kyow, kyow-kyow": each cry jumps up, holds, and falls away
    Samples out;
    const bool laughing = variant % 3 == 2;
    const int cries = laughing ? rng.rangeInt(5, 8) : rng.rangeInt(1, 4);
    const float size = rng.range(0.9f, 1.15f);
    float at = 0.0f;
    for (int c = 0; c < cries; ++c) {
        const float length = laughing ? rng.range(0.15f, 0.21f) : rng.range(0.34f, 0.62f), top = size * rng.range(1150.0f, 1350.0f) * (1.0f - 0.03f * static_cast<float>(c)), loud = rng.range(0.7f, 1.0f);
        Samples cry = silence(length + 0.05f);
        Voice v;
        White white(rng.next());
        Filter mouth(2300.0f * size, 1.6f), chest(1250.0f * size, 1.3f), air(3300.0f, 1.0f);
        const float wobble = rng.range(38.0f, 55.0f);
        for (size_t i = 0; i < cry.size(); ++i) {
            const float t = seconds(i), x = t / length;
            const float f = top * (0.62f + 0.38f * step(0.0f, 0.16f, x) - 0.34f * step(0.35f, 1.0f, x));
            const float rough = 1.0f + 0.35f * step(0.1f, 0.5f, x) * std::sin(2.0f * kPi * wobble * t);
            const float s = v.saw(f);
            cry[i] = (mouth.band(s) + 0.7f * chest.band(s) + 0.10f * air.band(white())) * step(0.0f, 0.08f, x) * (1.0f - step(0.45f, 1.0f, x)) * rough * loud;
        }
        mix(out, cry, 1.0f, at);
        at += length + (laughing ? rng.range(0.02f, 0.05f) : rng.range(0.08f, 0.5f));
    }
    return {out, {}};
}
Clip songbird(Rng& rng, int variant) {
    // A short phrase of whistles: every variant is another tune
    Samples out;
    const float base = rng.range(2700.0f, 4100.0f);
    float at = 0.0f;
    const int parts = rng.rangeInt(2, 4);
    for (int p = 0; p < parts; ++p) {
        const int kind = (variant + p * 2 + rng.rangeInt(0, 1)) % 4, notes = kind == 2 ? rng.rangeInt(6, 11) : rng.rangeInt(1, 4);
        const float pitch = base * std::pow(2.0f, static_cast<float>(rng.rangeInt(-3, 5)) / 12.0f), length = kind == 2 ? rng.range(0.045f, 0.065f) : rng.range(0.09f, 0.24f), slide = rng.range(-0.3f, 0.35f);
        for (int n = 0; n < notes; ++n) {
            Samples note = silence(length);
            float phase = 0.0f;
            for (size_t i = 0; i < note.size(); ++i) {
                const float x = static_cast<float>(i) / static_cast<float>(note.size()), t = seconds(i);
                float f = pitch * (1.0f + slide * (x - 0.5f));
                if (kind == 1) f *= 1.0f + 0.05f * std::sin(2.0f * kPi * 32.0f * t); // trembling
                if (kind == 3) f *= 1.0f + 0.22f * swell(x);                          // up and over
                phase += 2.0f * kPi * f / kRate;
                if (phase > 2.0f * kPi) phase -= 2.0f * kPi;
                const float s = std::sin(phase);
                note[i] = (s + 0.07f * std::sin(2.0f * phase)) * std::pow(swell(x), 0.7f);
            }
            mix(out, note, rng.range(0.6f, 1.0f), at);
            at += length + (kind == 2 ? 0.018f : rng.range(0.03f, 0.09f));
        }
        at += rng.range(0.06f, 0.2f);
    }
    return {out, {}};
}
Clip parrot(Rng& rng, int) {
    Samples out;
    float at = 0.0f;
    for (int c = rng.rangeInt(2, 4); c > 0; --c) {
        const float length = rng.range(0.16f, 0.36f), top = rng.range(820.0f, 1100.0f);
        Samples cry = silence(length);
        Voice v;
        White white(rng.next());
        Filter a(1900.0f, 2.2f), b(3000.0f, 2.5f), breath(2500.0f, 0.8f), shake(120.0f, 0.7f);
        for (size_t i = 0; i < cry.size(); ++i) {
            const float x = static_cast<float>(i) / static_cast<float>(cry.size()), w = white();
            const float s = v.saw(top * (0.8f + 0.35f * swell(x)) * (1.0f + 3.5f * shake.low(w))) + 0.5f * w;
            cry[i] = (a.band(s) + 0.7f * b.band(s) + 0.2f * breath.band(w)) * step(0.0f, 0.1f, x) * (1.0f - step(0.55f, 1.0f, x));
        }
        mix(out, cry, rng.range(0.6f, 1.0f), at);
        at += length + rng.range(0.06f, 0.3f);
    }
    return {out, {}};
}
Clip bees(Rng& rng, int) { // a dozen of them, each going round on a note of its own
    constexpr float kLength = 8.0f;
    Clip clip{silence(kLength), silence(kLength)};
    for (int k = 0; k < 12; ++k) {
        const Wander note(rng, 14), near(rng, 11), aside(rng, 7);
        const float f = rng.range(190.0f, 265.0f), loud = rng.range(0.5f, 1.0f);
        const auto pitch = [&](size_t i) { return f * (0.90f + 0.20f * note(seconds(i) / kLength)); };
        double whole = 0.0; // turns, brought to a whole number so that the loop closes
        for (size_t i = 0; i < clip.left.size(); ++i) whole += static_cast<double>(pitch(i) * seconds(1));
        const double fit = std::round(whole) / whole;
        double turn = 0.0;
        for (size_t i = 0; i < clip.left.size(); ++i) {
            const float t = seconds(i) / kLength, closeness = near(t), side = aside(t);
            turn += fit * static_cast<double>(pitch(i) * seconds(1)), turn -= std::floor(turn);
            const auto phase = static_cast<float>(turn);
            float s = 0.0f;
            for (int h = 1; h <= 9; ++h) s += std::sin(2.0f * kPi * static_cast<float>(h) * phase + 0.7f * static_cast<float>(h * h)) / std::pow(static_cast<float>(h), h % 2 ? 1.0f : 0.7f);
            s *= loud * (0.12f + 0.88f * closeness * closeness);
            clip.left[i] += s * std::cos(0.5f * kPi * side), clip.right[i] += s * std::sin(0.5f * kPi * side);
        }
    }
    return clip;
}
Clip crickets(Rng& rng, int) {
    // A field of them: each with its own note, pace and place, and a pause now and then
    constexpr float kLength = 16.0f;
    Clip clip{silence(kLength + 0.3f), silence(kLength + 0.3f)};
    for (int k = 0; k < 13; ++k) {
        const float f = rng.range(3700.0f, 4900.0f), side = rng.uniform(), loud = 0.12f + 0.88f * rng.uniform() * rng.uniform(), chirps = std::round(kLength * rng.range(1.7f, 2.9f));
        const int pulses = rng.rangeInt(3, 4);
        const Wander singing(rng, 6);
        const float offset = rng.uniform();
        for (float c = 0.0f; c < chirps; c += 1.0f) {
            const float mood = step(0.25f, 0.45f, singing(c / chirps));
            if (mood <= 0.0f) continue;
            for (int p = 0; p < pulses; ++p) {
                const size_t first = frames(std::fmod((c + offset) * kLength / chirps, kLength) + 0.036f * static_cast<float>(p) + rng.range(0.0f, 0.002f)), n = frames(0.021f);
                const float gain = loud * mood * (0.6f + 0.15f * static_cast<float>(p));
                for (size_t i = 0; i < n && first + i < clip.left.size(); ++i) {
                    const float x = static_cast<float>(i) / static_cast<float>(n), s = std::sin(2.0f * kPi * f * seconds(i)) * swell(x) * gain;
                    clip.left[first + i] += s * std::cos(0.5f * kPi * side);
                    clip.right[first + i] += s * std::sin(0.5f * kPi * side);
                }
            }
        }
    }
    clip.left = wrapped(std::move(clip.left), frames(kLength));
    clip.right = wrapped(std::move(clip.right), frames(kLength));
    return clip;
}
Clip cicadas(Rng& rng, int) {
    Clip clip;
    const Wander together(rng, 6);
    for (Samples* side : {&clip.left, &clip.right}) {
        White white(rng.next());
        const Wander own(rng, 7);
        Filter a(4300.0f, 7.0f), b(5600.0f, 9.0f), c(3500.0f, 5.0f);
        float phase = 0.0f;
        *side = seamless(17.0f, [&](float p) {
            const float level = 0.2f + 0.8f * together(p) * (0.4f + 0.6f * own(p)), w = white();
            phase += (92.0f + 10.0f * own(p)) / kRate;
            phase -= std::floor(phase);
            const float buzz = 0.35f + 0.65f * swell(phase);
            return (a.band(w) + 0.6f * b.band(w) + 0.35f * c.band(w)) * buzz * level * level;
        });
    }
    return clip;
}
Clip frog(Rng& rng, int) {
    Samples out;
    float at = 0.0f;
    const float pitch = rng.range(85.0f, 130.0f), mouth = rng.range(620.0f, 900.0f);
    for (int c = rng.rangeInt(1, 4); c > 0; --c) {
        const float length = rng.range(0.16f, 0.30f);
        Samples croak = silence(length);
        Voice v;
        Filter a(mouth, 4.0f), b(mouth * 2.2f, 5.0f);
        for (size_t i = 0; i < croak.size(); ++i) {
            const float x = static_cast<float>(i) / static_cast<float>(croak.size());
            const float s = v.saw(pitch * (0.9f + 0.25f * x));
            croak[i] = (a.band(s) + 0.5f * b.band(s)) * swell(std::pow(x, 0.7f));
        }
        mix(out, croak, 1.0f, at);
        at += length + rng.range(0.12f, 0.35f);
    }
    return {out, {}};
}
Clip owl(Rng& rng, int) {
    Samples out;
    const float pitch = rng.range(330.0f, 390.0f);
    for (const auto& [at, length, gain] : {std::tuple{0.0f, 0.75f, 0.8f}, std::tuple{1.9f, 0.16f, 0.5f}, std::tuple{2.2f, 0.16f, 0.6f}, std::tuple{2.5f, 1.2f, 1.0f}}) {
        Samples hoo = silence(length);
        Pink breath(rng.next());
        Filter air(pitch * 1.5f, 1.5f);
        float phase = 0.0f;
        for (size_t i = 0; i < hoo.size(); ++i) {
            const float x = static_cast<float>(i) / static_cast<float>(hoo.size()), t = seconds(i);
            const float tremble = length > 1.0f ? 0.025f * step(0.2f, 0.6f, x) * std::sin(2.0f * kPi * 7.5f * t) : 0.0f;
            phase += 2.0f * kPi * pitch * (0.93f + 0.07f * step(0.0f, 0.25f, x) - 0.07f * step(0.7f, 1.0f, x) + tremble) / kRate;
            if (phase > 2.0f * kPi) phase -= 2.0f * kPi;
            hoo[i] = (std::sin(phase) + 0.10f * std::sin(2.0f * phase) + 0.05f * std::sin(3.0f * phase) + 0.25f * air.band(breath())) * std::pow(swell(x), 0.6f) * (1.0f + 6.0f * tremble) * gain;
        }
        mix(out, hoo, 1.0f, at);
    }
    return {out, {}};
}
Clip sheep(Rng& rng, int variant) {
    const float length = rng.range(0.65f, 1.15f), pitch = variant % 3 == 0 ? rng.range(300.0f, 360.0f) : rng.range(165.0f, 230.0f); // lambs are higher
    Samples out = silence(length);
    Voice v;
    White white(rng.next());
    Filter a(740.0f, 3.5f), b(1450.0f, 4.0f), c(2600.0f, 4.0f), nose(260.0f, 1.0f);
    const float shake = rng.range(7.0f, 9.5f);
    for (size_t i = 0; i < out.size(); ++i) {
        const float x = static_cast<float>(i) / static_cast<float>(out.size()), t = seconds(i), tremble = std::sin(2.0f * kPi * shake * t) * step(0.1f, 0.3f, x);
        const float s = v.saw(pitch * (0.94f + 0.10f * step(0.0f, 0.2f, x) - 0.12f * step(0.6f, 1.0f, x) + 0.03f * tremble)) + 0.12f * white();
        if (i % 32 == 0) a.set(380.0f + 420.0f * step(0.03f, 0.2f, x), 3.5f); // the lips open: m-eh
        const float open = step(0.05f, 0.22f, x);
        out[i] = (a.band(s) + open * (0.6f * b.band(s) + 0.3f * c.band(s)) + 0.5f * (1.0f - open) * nose.band(s)) * step(0.0f, 0.08f, x) * (1.0f - step(0.72f, 1.0f, x)) * (1.0f + 0.4f * tremble);
    }
    return {out, {}};
}

Clip fire(Rng& rng, int) {
    // A soft roar, sap hissing, and wood snapping: many small cracks and few big ones
    constexpr float kLength = 13.0f;
    const Wander draught(rng, 17), hissing(rng, 11);
    Pink a(rng.next()), b(rng.next());
    Filter low(115.0f, 0.6f), mid(420.0f, 0.6f), high(4200.0f, 0.6f);
    Samples out = seamless(kLength, [&](float phase) {
        const float d = draught(phase), h = hissing(phase), x = b();
        return low.band(a()) * (0.5f + 0.6f * d) * 0.8f + mid.band(x) * (0.2f + 0.35f * d) + high.band(x) * h * h * h * 0.3f;
    });
    const size_t length = out.size();
    out.resize(length + frames(0.4f), 0.0f);
    for (int i = 0; i < 170; ++i) {
        const float u = rng.uniform(), size = u * u * u * u, at = rng.uniform() * kLength;
        const int splits = size > 0.4f ? rng.rangeInt(2, 5) : 1;
        for (int k = 0; k < splits; ++k)
            puff(out, at + 0.014f * static_cast<float>(k) * rng.range(0.5f, 1.5f), 0.0003f, rng.range(0.0015f, 0.004f) + 0.008f * size, rng.range(900.0f, 4600.0f) * (1.0f - 0.45f * size), 1.0f, (0.12f + 1.3f * size) * rng.range(0.6f, 1.0f), rng.next());
        if (size > 0.5f) ring(out, at, rng.range(240.0f, 420.0f), 0.014f, 0.35f * size, 0.3f);
    }
    return {wrapped(std::move(out), length), {}};
}
Clip catPurr(Rng& rng, int) {
    // Breathing in and out, 25 beats a second
    constexpr float kLength = 9.6f;
    Pink noise(rng.next());
    Filter chest(150.0f, 1.0f), nose(520.0f, 1.0f);
    float phase = 0.0f;
    return {seamless(kLength, [&](float p) {
                const float breath = p * 4.0f - std::floor(p * 4.0f);
                const bool in = breath < 0.45f;
                const float level = in ? swell(breath / 0.45f) * 0.75f : swell((breath - 0.48f) / 0.52f);
                phase += (in ? 27.0f : 24.0f) / kRate;
                phase -= std::floor(phase);
                const float beat = std::exp(-7.0f * phase), x = noise() + 0.6f * beat;
                return (chest.band(x * beat) * 2.0f + nose.band(x * beat) * 0.5f) * std::pow(std::max(level, 0.0f), 0.6f);
            }),
            {}};
}

Clip goat(Rng& rng, int) { // narrower than a sheep, and shaking harder: "me-e-e-eh"
    const float length = rng.range(0.55f, 0.95f), pitch = rng.range(270.0f, 360.0f), shake = rng.range(10.0f, 13.0f);
    Samples out = silence(length);
    Voice v;
    White white(rng.next());
    Filter a(880.0f, 4.0f), b(1850.0f, 4.5f), c(2900.0f, 4.0f), nose(320.0f, 1.2f);
    for (size_t i = 0; i < out.size(); ++i) {
        const float x = static_cast<float>(i) / static_cast<float>(out.size()), t = seconds(i), tremble = std::sin(2.0f * kPi * shake * t) * step(0.08f, 0.22f, x);
        const float s = v.saw(pitch * (0.90f + 0.14f * step(0.0f, 0.15f, x) - 0.16f * step(0.5f, 1.0f, x) + 0.05f * tremble)) + 0.10f * white();
        if (i % 32 == 0) a.set(480.0f + 460.0f * step(0.03f, 0.16f, x), 4.0f);
        const float open = step(0.04f, 0.16f, x);
        out[i] = (a.band(s) + open * (0.75f * b.band(s) + 0.35f * c.band(s)) + 0.5f * (1.0f - open) * nose.band(s)) * step(0.0f, 0.06f, x) * (1.0f - step(0.70f, 1.0f, x)) * (1.0f + 0.65f * tremble);
    }
    return {out, {}};
}
Clip cow(Rng& rng, int) { // the lips closed at first: "mmm-ooooh"
    const float length = rng.range(1.5f, 2.3f), pitch = rng.range(88.0f, 112.0f);
    Samples out = silence(length);
    Voice v, low;
    White white(rng.next());
    Filter a(330.0f, 3.0f), b(720.0f, 3.2f), c(2300.0f, 3.0f), chest(170.0f, 1.0f);
    for (size_t i = 0; i < out.size(); ++i) {
        const float x = static_cast<float>(i) / static_cast<float>(out.size()), t = seconds(i);
        const float f = pitch * (0.86f + 0.30f * step(0.05f, 0.45f, x) - 0.26f * step(0.68f, 1.0f, x) + 0.008f * std::sin(2.0f * kPi * 5.0f * t));
        const float open = step(0.14f, 0.36f, x) * (1.0f - 0.7f * step(0.75f, 0.98f, x)), s = v.saw(f) + 0.25f * low.saw(0.5f * f) + 0.05f * white();
        if (i % 32 == 0) a.set(250.0f + 230.0f * open, 3.0f), b.set(560.0f + 330.0f * open, 3.2f);
        out[i] = (0.9f * chest.band(s) + a.band(s) + open * (0.7f * b.band(s) + 0.12f * c.band(s))) * step(0.0f, 0.10f, x) * (1.0f - step(0.80f, 1.0f, x)) * (0.55f + 0.45f * open);
    }
    return {out, {}};
}
Clip meow(Rng& rng, int variant) { // "mi-aow", or only a short "mrr?"
    const bool small = variant % 3 == 0;
    const float length = small ? rng.range(0.25f, 0.35f) : rng.range(0.55f, 0.9f), pitch = rng.range(480.0f, 640.0f);
    Samples out = silence(length);
    Voice v;
    White white(rng.next());
    Filter a(900.0f, 3.5f), b(2300.0f, 4.0f), nose(420.0f, 1.0f);
    for (size_t i = 0; i < out.size(); ++i) {
        const float x = static_cast<float>(i) / static_cast<float>(out.size()), t = seconds(i);
        const float f = small ? pitch * (0.72f + 0.45f * step(0.1f, 0.9f, x)) * (1.0f + 0.07f * std::sin(2.0f * kPi * 27.0f * t)) : pitch * (0.80f + 0.42f * step(0.0f, 0.35f, x) - 0.45f * step(0.45f, 1.0f, x));
        const float open = small ? 0.2f : step(0.10f, 0.40f, x) * (1.0f - 0.8f * step(0.6f, 1.0f, x)), s = v.saw(f) + 0.06f * white();
        if (i % 32 == 0) a.set(620.0f + 700.0f * open, 3.5f), b.set(2700.0f - 900.0f * step(0.4f, 0.9f, x), 4.0f);
        out[i] = (a.band(s) + 0.5f * b.band(s) + 0.6f * (1.0f - open) * nose.band(s)) * step(0.0f, 0.12f, x) * (1.0f - step(0.62f, 1.0f, x));
    }
    return {out, {}};
}
Clip bark(Rng& rng, int variant) { // "Wuff!", mostly twice
    Samples out;
    const float pitch = rng.range(185.0f, 235.0f);
    float at = 0.0f;
    for (int n = 0, count = variant % 3 == 0 ? 1 : variant % 3 + 1; n < count; ++n) {
        const float length = rng.range(0.15f, 0.21f);
        Samples one = silence(length + 0.03f);
        Voice v;
        White breath(rng.next());
        Filter mouth(700.0f, 2.2f), front(1500.0f, 2.4f), chest(240.0f, 0.9f), air(3200.0f, 0.8f);
        for (size_t i = 0; i < one.size(); ++i) {
            const float t = seconds(i), x = t / length, w = breath();
            const float s = v.saw(pitch * (1.0f + 0.75f * step(0.0f, 0.22f, x) - 0.95f * step(0.25f, 1.0f, x))) + 0.35f * w;
            if (i % 32 == 0) mouth.set(450.0f + 560.0f * step(0.0f, 0.25f, x) - 420.0f * step(0.35f, 1.0f, x), 2.2f);
            one[i] = std::tanh(1.6f * (mouth.band(s) + 0.6f * front.band(s) + 0.8f * chest.band(s) + 0.10f * air.band(w))) * step(0.0f, 0.05f, x) * (1.0f - step(0.35f, 1.0f, x));
        }
        mix(out, one, n ? 0.85f : 1.0f, at);
        at += length + rng.range(0.10f, 0.22f);
    }
    return {out, {}};
}

} // namespace ocean::sounds
