#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace ocean {

struct WaveSpectrumSettings {
    float windSpeed = 7.5f;          // m/s at 10 m height (JONSWAP wind sea)
    float windDirectionDeg = 20.0f;  // direction the waves travel towards (0 = +X, 90 = +Z)
    float spread = 0.5f;             // directional spread (radians, short waves spread more)
    float choppiness = 0.8f;         // horizontal (Gerstner) displacement, 0..1
    float amplitudeScale = 1.0f;
    float minWavelength = 1.6f;
    float maxWavelength = 110.0f;
    int componentCount = 44;
    // Swell: long, regular waves from distant storms, independent of the local wind.
    // The primary train runs roughly with the wind, a shorter one crosses it.
    float swellHeight = 1.9f;       // significant height, metres
    float swellWavelength = 48.0f;  // of the primary train
    // Storm waves: only where the weather brings them (Weather.hpp).
    float stormHeight = 12.0f;       // significant height in the heart of a storm; single waves reach twice that
};

// GPU layout: shaders/include/waves.glsl (WaveComponent).
struct WaveComponentGPU {
    glm::vec4 a; // xy = direction, z = wavenumber k, w = amplitude
    glm::vec4 b; // x = angular frequency, y = phase at the frame time (mod 2pi), z = choppiness, w = height of the storm sea it belongs to, 0 for ordinary waves
};

// Open-ocean surface shared by the whole world: a deterministic sum of
// travelling waves sampled from a wind-sea spectrum. It is a pure function of
// (seed, position, time), so every place in the unbounded world has a
// consistent sea state, the renderer and the CPU agree on it, and the local
// particle simulation can be driven by it at its boundaries.
class OceanWaves {
public:
    void generate(uint32_t seed, const WaveSpectrumSettings& settings);
    // Phases are advanced in double precision so they stay exact for hours.
    void setTime(double seconds);

    std::span<const WaveComponentGPU> gpuData() const { return m_gpu; }
    // Ordinary waves come first, storm waves after them.
    uint32_t count() const { return static_cast<uint32_t>(m_gpu.size()); }
    uint32_t fairCount() const { return m_fairCount; }
    // Mean squared compression at full horizontal displacement, ordinary (x) and storm waves (y).
    glm::vec2 compression() const { return m_compression; }
    // Horizontal displacement for these gains (counterpart: waveChop() in surf.glsl).
    float chop(glm::vec2 gains) const;
    const WaveSpectrumSettings& settings() const { return m_settings; }
    double time() const { return m_time; }
    float significantHeight() const { return m_hs; }
    float peakWavelength() const { return m_peakWavelength; }

    // Without storm waves. All queries accept a time offset (seconds) relative to the last setTime().
    // Gerstner displacement of the surface point that is at rest at x0.
    glm::vec3 displacement(glm::vec2 x0, float timeOffset = 0.0f) const;
    // Height of the displaced surface above the world position xz (sea level 0).
    float heightAt(glm::vec2 xz, float timeOffset = 0.0f) const;
    // Linear (Airy) water-particle velocity at a point below/at the surface.
    glm::vec3 velocity(glm::vec3 p, float timeOffset = 0.0f) const;

private:
    struct Component {
        glm::vec2 dir;
        float k, amplitude, omega, phase0;
    };
    WaveSpectrumSettings m_settings;
    std::vector<Component> m_components;
    std::vector<WaveComponentGPU> m_gpu;
    float m_chop = 0.0f;
    uint32_t m_fairCount = 0;
    glm::vec2 m_compression{0.0f};
    float m_hs = 0.0f, m_peakWavelength = 0.0f;
    double m_time = 0.0;
};

} // namespace ocean
