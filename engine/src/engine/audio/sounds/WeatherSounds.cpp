#include "engine/audio/Sounds.hpp"

namespace ocean::sounds {
using namespace synth;

namespace {
struct Air {
    float low, mid, high;     // gains
    float pitch, sweep;       // Hz of the middle band, and how far gusts lift it (octaves)
    float lull;               // how quiet it gets between the gusts, 0..1
    int gusts;
};
Clip wind(Rng& rng, float length, const Air& air) {
    Clip clip;
    const Wander slow(rng, air.gusts), quick(rng, air.gusts * 4 + 1), tone(rng, air.gusts * 2 + 1);
    for (Samples* side : {&clip.left, &clip.right}) {
        Pink a(rng.next()), b(rng.next()), c(rng.next());
        const Wander own(rng, air.gusts * 3);
        Filter low(95.0f, 0.7f), mid(air.pitch, 1.1f), upper(air.pitch * 2.3f, 1.6f), high(2600.0f, 0.5f);
        int n = 0;
        *side = seamless(length, [&](float phase) {
            const float gust = air.lull + (1.0f - air.lull) * (0.62f * slow(phase) + 0.2f * quick(phase) + 0.18f * own(phase));
            if (n++ % 32 == 0) {
                const float f = air.pitch * std::pow(2.0f, air.sweep * (0.7f * gust + 0.3f * tone(phase)));
                mid.set(f, 1.1f);
                upper.set(f * 2.3f, 1.6f);
            }
            const float x = b();
            return air.low * low.band(a()) * (0.5f + 0.5f * gust) * 1.5f + air.mid * (mid.band(x) + 0.35f * upper.band(x)) * gust * gust * 3.4f + air.high * high.high(c()) * gust * gust * gust * 1.6f;
        });
    }
    return clip;
}

struct Drops {
    int perSecond;
    float low, high;   // pitch, Hz
    float ring;        // seconds one sounds
    float gain;
    float q;
};
void addDrops(Clip& clip, Rng& rng, float length, const Drops& d) {
    for (Samples* side : {&clip.left, &clip.right}) {
        Samples drops = silence(length + 0.2f);
        const int count = static_cast<int>(static_cast<float>(d.perSecond) * length);
        for (int i = 0; i < count; ++i) {
            const float loud = rng.uniform(), at = rng.uniform() * length, f = d.low * std::pow(d.high / d.low, rng.uniform());
            const float gain = d.gain * (0.12f + loud * loud * loud);
            // A tick and, for some, the little bubble it leaves in a puddle.
            Filter tick(f, d.q);
            White white(rng.next());
            const size_t first = frames(at), n = std::min(frames(6.0f * d.ring), drops.size() - first);
            float level = gain;
            const float fall = std::exp(-1.0f / (d.ring * kRate));
            for (size_t k = 0; k < n; ++k, level *= fall) drops[first + k] += tick.band(white()) * level;
        }
        drops = wrapped(std::move(drops), frames(length));
        if (side->empty()) *side = std::move(drops);
        else mix(*side, drops);
    }
}
Clip rainBed(Rng& rng, float length, float low, float body, float hiss) {
    Clip clip;
    const Wander uneven(rng, 7);
    for (Samples* side : {&clip.left, &clip.right}) {
        Pink a(rng.next()), b(rng.next());
        Filter bass(210.0f, 0.5f), mid(1500.0f, 0.4f), high(3800.0f, 0.5f), top(11000.0f, 0.6f);
        *side = seamless(length, [&](float phase) {
            const float level = 0.75f + 0.5f * uneven(phase), x = b();
            return (low * bass.band(a()) * 1.5f + body * mid.band(x) + hiss * top.low(high.high(x)) * 1.2f) * level;
        });
    }
    return clip;
}

// Thunder: many claps along the crooked path of the lightning, the far ones later, duller and softer.
Clip thunder(Rng& rng, float length, float crack, float dark) {
    Clip clip;
    const int claps = rng.rangeInt(7, 12);
    struct Clap { float at, gain, tau; };
    std::vector<Clap> all;
    float at = 0.04f;
    for (int i = 0; i < claps; ++i) {
        all.push_back({at, rng.range(0.35f, 1.0f) * std::exp(-at / (0.33f * length)), rng.range(0.25f, 0.9f)});
        at += rng.range(0.12f, 0.85f) * (0.5f + 0.09f * static_cast<float>(i));
    }
    for (Samples* side : {&clip.left, &clip.right}) {
        Pink deep(rng.next()), mid(rng.next());
        Filter low(72.0f, 0.7f), body(200.0f, 0.5f), rough(9.0f, 0.7f);
        White slow(rng.next());
        *side = silence(length);
        float held = 0.0f;
        const float shift = side == &clip.right ? rng.range(0.004f, 0.02f) : 0.0f;
        for (size_t i = 0; i < side->size(); ++i) {
            const float t = seconds(i) - shift, x = t / length;
            if (i % 8 == 0) {
                held = 0.28f * step(0.0f, 0.06f, x) * std::exp(-t / (0.34f * length));
                for (const Clap& c : all) held += c.gain * hit(t - c.at, 0.05f + 0.1f * dark, c.tau);
            }
            if (i % 32 == 0) body.set(90.0f + (dark > 0.5f ? 160.0f : 520.0f) * std::exp(-t / (0.2f * length)), 0.5f);
            const float rolling = 1.0f + 18.0f * rough.low(slow());
            (*side)[i] = (2.8f * low.band(deep()) + (2.4f - 1.0f * dark) * body.low(mid())) * held * std::clamp(rolling, 0.25f, 2.2f);
        }
        if (crack > 0.0f) { // the bolt itself: tearing, then the bang
            float when = shift;
            for (int i = 0; i < 26; ++i) {
                puff(*side, when, 0.0006f, rng.range(0.006f, 0.03f), rng.range(900.0f, 4200.0f), 0.5f, crack * rng.range(0.25f, 0.9f) * (1.0f - 0.02f * static_cast<float>(i)), rng.next());
                when += rng.range(0.002f, 0.022f);
            }
            puff(*side, 0.07f + shift, 0.002f, 0.16f, 650.0f, 0.4f, 1.5f * crack, rng.next());
            puff(*side, 0.09f + shift, 0.004f, 0.35f, 210.0f, 0.5f, 2.0f * crack, rng.next());
        }
        fadeOut(*side, 0.4f * length);
    }
    return clip;
}
} // namespace

Clip windBreeze(Rng& rng, int) { return wind(rng, 21.0f, {.low = 0.45f, .mid = 0.8f, .high = 0.22f, .pitch = 260.0f, .sweep = 0.9f, .lull = 0.3f, .gusts = 5}); }
Clip windStrong(Rng& rng, int) { return wind(rng, 18.0f, {.low = 1.0f, .mid = 1.1f, .high = 0.35f, .pitch = 230.0f, .sweep = 1.5f, .lull = 0.4f, .gusts = 6}); }
Clip leaves(Rng& rng, int) {
    // Thousands of leaves: noise broken into grains, swelling with the gusts
    Clip clip;
    const Wander slow(rng, 5), quick(rng, 17);
    for (Samples* side : {&clip.left, &clip.right}) {
        White a(rng.next()), g(rng.next());
        const Wander own(rng, 13);
        Filter band(3000.0f, 0.45f), warm(900.0f, 0.5f), grain(70.0f, 0.6f), top(9500.0f, 0.6f);
        *side = seamless(17.0f, [&](float phase) {
            const float gust = 0.25f + 0.75f * (0.55f * slow(phase) + 0.25f * quick(phase) + 0.2f * own(phase)), w = a();
            return (top.low(band.band(w)) * (0.4f + 6.0f * std::abs(grain.low(g()))) + 0.3f * warm.band(w)) * gust * gust;
        });
    }
    return clip;
}
Clip windHowl(Rng& rng, int) {
    // Air whistling past ropes and spars: a few narrow notes that slide with the gusts and fade in and out
    Clip clip;
    struct Voice { Wander pitch, level; float base; };
    std::vector<Voice> voices;
    for (const float base : {205.0f, 310.0f, 415.0f, 590.0f}) voices.push_back({Wander(rng, 7), Wander(rng, 9), base});
    const Wander gusts(rng, 6);
    for (Samples* side : {&clip.left, &clip.right}) {
        Pink a(rng.next());
        std::vector<Filter> bank(voices.size() * 2);
        const float offset = side == &clip.right ? 0.004f : 0.0f;
        int n = 0;
        *side = seamless(20.0f, [&](float phase) {
            const float p = phase + offset, gust = gusts(p);
            const bool retune = n++ % 32 == 0;
            const float x = a();
            float sum = 0.0f;
            for (size_t k = 0; k < voices.size(); ++k) {
                const Voice& v = voices[k];
                if (retune) {
                    const float f = v.base * std::pow(2.0f, 0.55f * gust + 0.3f * v.pitch(p));
                    bank[2 * k].set(f, 13.0f);
                    bank[2 * k + 1].set(f * 1.004f, 9.0f);
                }
                const float l = v.level(p);
                sum += bank[2 * k + 1].band(bank[2 * k].band(x)) * l * l * (1.0f - 0.14f * static_cast<float>(k));
            }
            return sum * (0.15f + gust * gust) * 3.0f;
        });
    }
    return clip;
}
Clip rainLight(Rng& rng, int) {
    Clip clip = rainBed(rng, 11.0f, 0.02f, 0.05f, 0.14f);
    addDrops(clip, rng, 11.0f, {.perSecond = 130, .low = 1700.0f, .high = 7000.0f, .ring = 0.0022f, .gain = 1.1f, .q = 2.0f});
    addDrops(clip, rng, 11.0f, {.perSecond = 26, .low = 700.0f, .high = 1900.0f, .ring = 0.006f, .gain = 0.55f, .q = 5.0f});
    return clip;
}
Clip rainHeavy(Rng& rng, int) {
    Clip clip = rainBed(rng, 13.0f, 0.3f, 0.6f, 0.45f);
    addDrops(clip, rng, 13.0f, {.perSecond = 420, .low = 1100.0f, .high = 6500.0f, .ring = 0.0026f, .gain = 0.8f, .q = 1.6f});
    return clip;
}
Clip rainRoof(Rng& rng, int) {
    Clip clip = rainBed(rng, 12.0f, 0.7f, 0.3f, 0.05f);
    addDrops(clip, rng, 12.0f, {.perSecond = 190, .low = 260.0f, .high = 950.0f, .ring = 0.009f, .gain = 0.9f, .q = 3.0f});
    addDrops(clip, rng, 12.0f, {.perSecond = 45, .low = 900.0f, .high = 2300.0f, .ring = 0.004f, .gain = 0.35f, .q = 3.0f});
    return clip;
}
Clip thunderNear(Rng& rng, int) { return thunder(rng, rng.range(7.5f, 10.0f), 1.0f, 0.1f); }
Clip thunderFar(Rng& rng, int) { return thunder(rng, rng.range(8.0f, 12.0f), 0.0f, 0.9f); }
Clip fogHorn(Rng& rng, int) {
    Samples out = silence(4.6f);
    Pink breath(rng.next());
    Filter tone(420.0f, 0.7f), air(300.0f, 1.2f);
    float a = 0.0f, b = 0.0f;
    for (size_t i = 0; i < out.size(); ++i) {
        const float t = seconds(i), level = step(0.0f, 0.5f, t) * (1.0f - step(2.9f, 4.2f, t));
        const float f = 98.0f * (0.985f + 0.015f * step(0.0f, 0.6f, t)) * (1.0f - 0.03f * step(3.0f, 4.2f, t));
        a += f / kRate, b += f * 1.502f / kRate;
        a -= std::floor(a), b -= std::floor(b);
        const float reed = (2.0f * a - 1.0f) + 0.45f * (2.0f * b - 1.0f);
        out[i] = (tone.low(reed) + 0.5f * air.band(breath())) * level;
    }
    return {out, {}};
}

} // namespace ocean::sounds
