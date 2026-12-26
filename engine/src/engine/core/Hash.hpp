#pragma once

#include <cstdint>

namespace ocean {

// Stateless integer hashing for deterministic procedural generation: the same
// (seed, coordinates) always produce the same values on every machine.
constexpr uint32_t hash32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

constexpr uint32_t hashCombine(uint32_t seed, uint32_t v) { return hash32(seed ^ (v + 0x9e3779b9U + (seed << 6) + (seed >> 2))); }

constexpr uint32_t hash2i(int32_t x, int32_t y, uint32_t seed) {
    return hashCombine(hashCombine(seed, static_cast<uint32_t>(x)), static_cast<uint32_t>(y));
}

// Small, fast PCG32 generator for per-chunk / per-island random streams.
class Rng {
public:
    explicit constexpr Rng(uint32_t seed, uint32_t stream = 0x5851f42dU)
        : m_state(0), m_inc((static_cast<uint64_t>(stream) << 1u) | 1u) {
        next();
        m_state += seed;
        next();
    }
    constexpr uint32_t next() {
        const uint64_t old = m_state;
        m_state = old * 6364136223846793005ULL + m_inc;
        const auto xorshifted = static_cast<uint32_t>(((old >> 18u) ^ old) >> 27u);
        const auto rot = static_cast<uint32_t>(old >> 59u);
        return (xorshifted >> rot) | (xorshifted << ((~rot + 1u) & 31u));
    }
    // Uniform in [0, 1).
    constexpr float uniform() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); }
    constexpr float range(float lo, float hi) { return lo + (hi - lo) * uniform(); }
    constexpr int rangeInt(int lo, int hiInclusive) {
        return lo + static_cast<int>(next() % static_cast<uint32_t>(hiInclusive - lo + 1));
    }
    constexpr bool chance(float p) { return uniform() < p; }

private:
    uint64_t m_state;
    uint64_t m_inc;
};

} // namespace ocean
