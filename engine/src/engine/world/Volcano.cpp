#include "engine/world/Volcano.hpp"

#include "engine/core/Hash.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {
constexpr double kEvery = 165.0; // seconds
constexpr float kGravity = 9.8f;
} // namespace

std::optional<Eruption> eruptionAt(const Island& island, double time) {
    if (island.craterRadius <= 0.0f) return std::nullopt;
    const double shifted = time + static_cast<double>(island.seed % 1000u) * 0.001 * kEvery, turn = std::floor(shifted / kEvery);
    const uint32_t seed = hashCombine(hashCombine(island.seed, 0x1a7au), static_cast<uint32_t>(static_cast<int64_t>(turn)));
    Rng rng(seed);
    const float age = static_cast<float>(shifted - turn * kEvery) - rng.range(0.0f, static_cast<float>(kEvery) - kEruptionSeconds);
    if (!rng.chance(0.8f) || age < 0.0f || age > kEruptionSeconds) return std::nullopt;
    return Eruption{age, seed};
}

glm::vec3 LavaBomb::at(float age) const {
    const float t = std::clamp(age - start, 0.0f, flight);
    return from + velocity * t - glm::vec3(0.0f, 0.5f * kGravity * t * t, 0.0f);
}

std::vector<LavaBomb> lavaBombs(const WorldGenerator& world, const Island& island, uint32_t seed) {
    Rng rng(hashCombine(seed, 1));
    std::vector<LavaBomb> bombs;
    const float reach = std::sqrt(island.craterRadius); // bigger ones throw further
    for (int i = rng.rangeInt(16, 26); i > 0; --i) {
        const float a = rng.range(0.0f, glm::two_pi<float>()), out = reach * rng.range(0.4f, 2.6f);
        LavaBomb b{.from = {island.crater.x, island.lavaLevel, island.crater.y}, .velocity = {out * std::cos(a), reach * rng.range(3.4f, 5.4f), out * std::sin(a)}, .start = 1.2f + 6.0f * rng.uniform() * rng.uniform(), .size = rng.range(0.8f, 1.9f) * (0.7f + 0.055f * island.craterRadius)};
        for (b.flight = 1.0f; b.flight < 12.0f; b.flight += 0.05f) {
            const glm::vec3 p = b.from + b.velocity * b.flight - glm::vec3(0.0f, 0.5f * kGravity * b.flight * b.flight, 0.0f);
            if (p.y < std::max(world.height(island, {p.x, p.z}), -0.3f)) break;
        }
        bombs.push_back(b);
    }
    return bombs;
}

} // namespace ocean
