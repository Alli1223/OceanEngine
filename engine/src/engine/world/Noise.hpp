#pragma once

#include <glm/vec2.hpp>

#include <cstdint>

namespace ocean {

// Seeded 2D gradient noise without a permutation table, so it never repeats
// across an unbounded world. Output roughly in [-0.7, 0.7].
class Noise2D {
public:
    explicit Noise2D(uint32_t seed = 0) : m_seed(seed) {}

    float operator()(glm::vec2 p) const;
    float fbm(glm::vec2 p, int octaves, float lacunarity = 2.0f, float gain = 0.5f) const;
    // Sharp crests (mountain ridges), in [0, ~1].
    float ridged(glm::vec2 p, int octaves) const;

private:
    uint32_t m_seed;
};

float smoothstep(float edge0, float edge1, float x);

} // namespace ocean
