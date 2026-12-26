#include "engine/physics/ocean/OceanWaves.hpp"

#include "engine/core/Hash.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {
constexpr float kGravity = 9.81f;

// Waves can't be made higher without making them longer: steeper than about 1 in 10 they
// break. So a sea that is scaled up keeps its shape, and only the ripples keep their size.
float growth(float wavelength, float scale) {
    const float t = std::clamp((wavelength - 1.5f) / 16.0f, 0.0f, 1.0f);
    return 1.0f + (std::max(scale, 1.0f) - 1.0f) * t * t * (3.0f - 2.0f * t);
}
}

void OceanWaves::generate(uint32_t seed, const WaveSpectrumSettings& s) {
    m_settings = s;
    m_components.clear();
    Rng rng(hashCombine(seed, 0x0ceau));

    const float twoPi = glm::two_pi<float>();
    // Pierson-Moskowitz base spectrum: S(w) = a g^2 / w^5 * exp(-b (w0 / w)^4), w0 = g / U(19.5 m).
    const float u195 = std::max(s.windSpeed, 0.5f) * 1.026f;
    const float w0 = kGravity / u195;
    const float longest = 1.3f * twoPi * kGravity / (0.877f * 0.877f * w0 * w0); // room for the peak of a strong wind
    const float wMin = std::sqrt(kGravity * twoPi / std::max(s.maxWavelength, longest));
    const float wMax = std::sqrt(kGravity * twoPi / s.minWavelength);
    const float alpha = 8.1e-3f, beta = 0.74f;
    const float windDir = s.windDirectionDeg * glm::pi<float>() / 180.0f;
    const int n = std::max(s.componentCount, 4);

    float variance = 0.0f;
    const float logMin = std::log(wMin), logMax = std::log(wMax);
    for (int i = 0; i < n; ++i) {
        // Log-spaced frequency bins with jitter: no two waves share a frequency,
        // so the pattern never visibly repeats.
        const float t0 = static_cast<float>(i) / static_cast<float>(n);
        const float t1 = static_cast<float>(i + 1) / static_cast<float>(n);
        const float lo = std::exp(logMin + (logMax - logMin) * t0);
        const float hi = std::exp(logMin + (logMax - logMin) * t1);
        const float w = lo + (hi - lo) * rng.range(0.2f, 0.8f);
        // JONSWAP peak enhancement: a wind sea that is still growing has a pronounced dominant wave.
        const float wPeak = 0.877f * w0, peakWidth = (w < wPeak ? 0.07f : 0.09f) * wPeak;
        const float r = (w - wPeak) / peakWidth;
        const float peak = std::pow(3.3f, std::exp(-0.5f * r * r));
        const float S = peak * alpha * kGravity * kGravity / std::pow(w, 5.0f) * std::exp(-beta * std::pow(w0 / w, 4.0f));
        const float grown = growth(twoPi * kGravity / (w * w), s.amplitudeScale);
        const float amplitude = std::sqrt(2.0f * S * (hi - lo)) * std::min(s.amplitudeScale, 1.0f) * grown;

        // Direction: around the wind, wider for short waves (approximate tri-modal sum of uniforms).
        const float shortness = std::clamp((w - wMin) / (wMax - wMin), 0.0f, 1.0f);
        const float g = (rng.uniform() + rng.uniform() + rng.uniform() - 1.5f) * 1.4f;
        const float theta = windDir + g * s.spread * (0.6f + 1.2f * shortness);

        Component c;
        c.dir = {std::cos(theta), std::sin(theta)};
        c.omega = w / std::sqrt(grown);
        c.k = w * w / (kGravity * grown); // deep-water dispersion
        c.amplitude = amplitude;
        c.phase0 = rng.range(0.0f, twoPi);
        m_components.push_back(c);
        variance += 0.5f * amplitude * amplitude;
    }

    // Swell trains: a few neighbouring wavelengths each, so they beat into sets of
    // larger and smaller waves.
    struct Train {
        float height, wavelength, angle, spread;
        int count;
    };
    const float swellLength = std::max(s.swellWavelength, 15.0f * s.swellHeight);
    const Train trains[] = {{s.swellHeight, swellLength, -0.15f, 0.10f, 6},
                            {s.swellHeight * 0.5f, swellLength * 0.42f, 0.75f, 0.14f, 5}};
    for (const Train& train : trains) {
        // Hs = 4 sqrt(sum A^2 / 2), shared equally between the components.
        const float amplitude = train.height / 4.0f * std::sqrt(2.0f / static_cast<float>(train.count)) * std::min(s.amplitudeScale, 1.0f);
        for (int i = 0; i < train.count; ++i) {
            const float t = (static_cast<float>(i) + rng.range(0.2f, 0.8f)) / static_cast<float>(train.count);
            const float wavelength = train.wavelength * (0.78f + 0.5f * t);
            const float theta = windDir + train.angle + rng.range(-1.0f, 1.0f) * train.spread;
            Component c;
            c.dir = {std::cos(theta), std::sin(theta)};
            const float grown = growth(wavelength, s.amplitudeScale);
            c.k = twoPi / (wavelength * grown);
            c.omega = std::sqrt(kGravity * c.k);
            c.amplitude = amplitude * grown;
            c.phase0 = rng.range(0.0f, twoPi);
            m_components.push_back(c);
            variance += 0.5f * c.amplitude * c.amplitude;
        }
    }
    m_hs = 4.0f * std::sqrt(variance);
    const float wp = 0.877f * w0;
    m_peakWavelength = twoPi * kGravity / (wp * wp);

    m_fairCount = static_cast<uint32_t>(m_components.size());

    // Storm waves: long and very high, a broad band around a wavelength that grows with their height.
    constexpr int kStormWaves = 20;
    const float stormLength = std::max(14.0f * s.stormHeight, 50.0f);
    float share[kStormWaves], total = 0.0f;
    for (int i = 0; i < kStormWaves; ++i) {
        const float t = (static_cast<float>(i) + rng.range(0.2f, 0.8f)) / kStormWaves;
        const float octave = -0.9f + 1.5f * t; // natural logarithm of the wavelength over the typical one
        share[i] = std::exp(-octave * octave / (2.0f * 0.38f * 0.38f));
        total += share[i];
        const float theta = windDir + (rng.uniform() + rng.uniform() - 1.0f) * 0.55f;
        Component c;
        c.dir = {std::cos(theta), std::sin(theta)};
        c.k = twoPi / (stormLength * std::exp(octave));
        c.omega = std::sqrt(kGravity * c.k);
        c.amplitude = 0.0f;
        c.phase0 = rng.range(0.0f, twoPi);
        m_components.push_back(c);
    }
    for (size_t i = 0; i < kStormWaves; ++i) // Hs = 4 sqrt(sum A^2 / 2)
        m_components[m_fairCount + i].amplitude = s.stormHeight / 4.0f * std::sqrt(2.0f * share[i] / total);

    m_compression = glm::vec2(0.0f);
    for (size_t i = 0; i < m_components.size(); ++i) {
        const Component& c = m_components[i];
        (i < m_fairCount ? m_compression.x : m_compression.y) += 0.5f * c.k * c.k * c.amplitude * c.amplitude;
    }
    m_chop = chop({1.0f, 0.0f});

    m_gpu.resize(m_components.size());
    setTime(m_time);
}

// The compression of the surface at a crest is a sum of many independent waves, so it
// is bounded statistically: folding (loops) would take a 4.5 sigma event even in the
// roughest patches of sea (gain 1.4).
float OceanWaves::chop(glm::vec2 gains) const {
    const float sigma = std::sqrt(gains.x * gains.x * m_compression.x + gains.y * gains.y * m_compression.y);
    return std::clamp(m_settings.choppiness, 0.0f, 1.0f) * std::min(1.4f, 1.0f / (4.5f * 1.4f * std::max(sigma, 1e-3f)));
}

void OceanWaves::setTime(double seconds) {
    m_time = seconds;
    const double twoPi = 6.283185307179586;
    for (size_t i = 0; i < m_components.size(); ++i) {
        const Component& c = m_components[i];
        const double phase = std::fmod(static_cast<double>(c.omega) * seconds - static_cast<double>(c.phase0), twoPi);
        m_gpu[i].a = glm::vec4(c.dir, c.k, c.amplitude);
        m_gpu[i].b = glm::vec4(c.omega, static_cast<float>(phase), m_chop, i < m_fairCount ? 0.0f : std::max(m_settings.stormHeight, 0.1f));
    }
}

glm::vec3 OceanWaves::displacement(glm::vec2 x0, float timeOffset) const {
    glm::vec3 d{0.0f};
    for (const WaveComponentGPU& w : std::span(m_gpu).first(m_fairCount)) {
        const float theta = w.a.z * glm::dot(glm::vec2(w.a.x, w.a.y), x0) - (w.b.y + w.b.x * timeOffset);
        const float s = std::sin(theta), c = std::cos(theta);
        d.x -= w.b.z * w.a.w * w.a.x * s;
        d.z -= w.b.z * w.a.w * w.a.y * s;
        d.y += w.a.w * c;
    }
    return d;
}

float OceanWaves::heightAt(glm::vec2 xz, float timeOffset) const {
    // Find the rest position whose displaced point lands on xz (fixed point).
    glm::vec2 x0 = xz;
    for (int it = 0; it < 4; ++it) {
        const glm::vec3 d = displacement(x0, timeOffset);
        x0 = xz - glm::vec2(d.x, d.z);
    }
    return displacement(x0, timeOffset).y;
}

glm::vec3 OceanWaves::velocity(glm::vec3 p, float timeOffset) const {
    glm::vec3 v{0.0f};
    for (const WaveComponentGPU& w : std::span(m_gpu).first(m_fairCount)) {
        const float theta = w.a.z * glm::dot(glm::vec2(w.a.x, w.a.y), glm::vec2(p.x, p.z)) - (w.b.y + w.b.x * timeOffset);
        const float decay = std::exp(w.a.z * std::min(p.y, 0.0f));
        const float speed = w.b.x * w.a.w * decay;
        v.x += speed * std::cos(theta) * w.a.x;
        v.z += speed * std::cos(theta) * w.a.y;
        v.y += speed * std::sin(theta);
    }
    return v;
}

} // namespace ocean
