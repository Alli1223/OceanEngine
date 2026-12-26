#include "engine/world/Noise.hpp"

#include "engine/core/Hash.hpp"

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {

float gradDot(uint32_t h, float x, float y) {
    // 8 evenly spread unit gradients.
    constexpr float k = 0.70710678f;
    switch (h & 7u) {
    case 0: return x;
    case 1: return -x;
    case 2: return y;
    case 3: return -y;
    case 4: return (x + y) * k;
    case 5: return (-x + y) * k;
    case 6: return (x - y) * k;
    default: return (-x - y) * k;
    }
}

} // namespace

float Noise2D::operator()(glm::vec2 p) const {
    const float fx = std::floor(p.x), fy = std::floor(p.y);
    const auto ix = static_cast<int32_t>(fx), iy = static_cast<int32_t>(fy);
    const float x = p.x - fx, y = p.y - fy;
    const float ux = x * x * x * (x * (x * 6.0f - 15.0f) + 10.0f);
    const float uy = y * y * y * (y * (y * 6.0f - 15.0f) + 10.0f);
    const float a = gradDot(hash2i(ix, iy, m_seed), x, y);
    const float b = gradDot(hash2i(ix + 1, iy, m_seed), x - 1.0f, y);
    const float c = gradDot(hash2i(ix, iy + 1, m_seed), x, y - 1.0f);
    const float d = gradDot(hash2i(ix + 1, iy + 1, m_seed), x - 1.0f, y - 1.0f);
    const float ab = a + (b - a) * ux;
    const float cd = c + (d - c) * ux;
    return ab + (cd - ab) * uy;
}

float Noise2D::fbm(glm::vec2 p, int octaves, float lacunarity, float gain) const {
    float sum = 0.0f, amp = 0.5f;
    for (int o = 0; o < octaves; ++o) {
        sum += amp * (*this)(p);
        // Rotate between octaves to hide grid alignment.
        p = glm::vec2(0.8f * p.x - 0.6f * p.y, 0.6f * p.x + 0.8f * p.y) * lacunarity + glm::vec2(17.13f, -9.71f);
        amp *= gain;
    }
    return sum;
}

float Noise2D::ridged(glm::vec2 p, int octaves) const {
    float sum = 0.0f, amp = 0.5f, prev = 1.0f;
    for (int o = 0; o < octaves; ++o) {
        float n = 1.0f - std::abs((*this)(p) * 1.4f);
        n *= n;
        sum += n * amp * prev;
        prev = std::clamp(n, 0.0f, 1.0f);
        p = glm::vec2(0.8f * p.x - 0.6f * p.y, 0.6f * p.x + 0.8f * p.y) * 2.03f + glm::vec2(-5.3f, 11.7f);
        amp *= 0.5f;
    }
    return sum;
}

float smoothstep(float edge0, float edge1, float x) {
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

} // namespace ocean
