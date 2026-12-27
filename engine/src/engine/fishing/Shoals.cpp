#include "engine/fishing/Shoals.hpp"

#include "engine/core/Hash.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace ocean {

namespace {
constexpr float kCell = 24.0f;       // metres
constexpr double kPeriod = 220.0;    // seconds until other fish come by
constexpr float kComing = 9.0f;      // seconds to rise out of the deep, or to go back there
constexpr float kReach = 9.0f;       // schools stray this far from their cell

struct Where {
    glm::vec3 position, velocity;
};
} // namespace

FishWaters habitatAt(const SimulationWorld& sim, glm::vec2 p, double time) {
    FishWaters h;
    h.depth = -sim.world->height(p);
    h.warmth = 0.5f;
    if (const auto island = sim.world->nearestIsland(p, 700.0f)) h.warmth = sim.world->type(*island).id == "tropical" ? 1.0f : 0.0f;
    const double hour = std::fmod(sim.clock.hoursAt(time), 24.0);
    h.night = hour < 5.5 || hour > 19.5;
    return h;
}

FishKind rollFish(const FishWaters& at, Rng& rng, const std::span<const float> taste) {
    std::array<float, kFishKindCount> share{};
    float all = 0.0f;
    for (size_t i = 0; i < kFishKindCount; ++i) all += share[i] = presence(static_cast<FishKind>(i), at) * (taste.empty() ? 1.0f : taste[i]);
    float left = rng.uniform() * all;
    for (size_t i = 0; i < kFishKindCount; ++i)
        if (share[i] > 0.0f && (left -= share[i]) <= 0.0f) return static_cast<FishKind>(i);
    return FishKind::Sardine;
}

float rollWeight(FishKind kind, Rng& rng) {
    const FishType& f = fishType(kind);
    return f.least * std::pow(f.most / f.least, std::pow(rng.uniform(), 1.5f));
}

const Shoals::Cell& Shoals::cell(const SimulationWorld& sim, int x, int z, double time, double& age) {
    const uint32_t seed = hash2i(x, z, hashCombine(sim.world->params().seed, 0xf154u));
    const double shifted = time + kPeriod * static_cast<double>(seed % 1024u) / 1024.0; // not all at once
    const int period = static_cast<int>(std::floor(shifted / kPeriod));
    age = shifted - period * kPeriod;
    Cell& c = m_cells[{x, z}];
    c.used = time;
    if (c.period == period) return c;
    c.period = period;
    c.schools.clear();
    Rng rng(hashCombine(seed, static_cast<uint32_t>(period)));
    const glm::vec2 corner = kCell * glm::vec2(x, z);
    for (int n = rng.chance(0.30f) ? 2 : rng.chance(0.75f) ? 1 : 0; n > 0; --n) {
        School s;
        s.centre = corner + kCell * glm::vec2(rng.uniform(), rng.uniform());
        const FishWaters at = habitatAt(sim, s.centre, time - age); // as it was when they came
        s.kind = rollFish(at, rng);
        s.seed = rng.next();
        const FishType& f = fishType(s.kind);
        s.radius = std::clamp(rng.range(2.6f, 6.0f) + 0.8f * f.length, 2.5f, 7.5f);
        s.turn = (rng.chance(0.5f) ? 1.0f : -1.0f) * std::clamp(0.35f * f.speed, 0.45f, 1.7f) / s.radius;
        s.phase = rng.range(0.0f, glm::two_pi<float>());
        const int count = rng.rangeInt(f.shoalLeast, f.shoalMost);
        for (int i = 0; i < count; ++i) s.weights.push_back(rollWeight(s.kind, rng));
        if (presence(s.kind, at) <= 0.0f) continue;
        float floor = -100.0f; // is there water all the way round?
        for (int i = 0; i < 8; ++i) {
            const float a = 0.25f * glm::pi<float>() * static_cast<float>(i);
            floor = std::max(floor, sim.world->height(s.centre + 1.3f * s.radius * glm::vec2(std::cos(a), std::sin(a))));
        }
        floor = std::max(floor, -at.depth);
        if (floor > -1.0f - 0.35f * f.length) continue;
        s.floor = floor + 0.15f + 0.12f * f.length;
        s.depth = f.depth > 50.0f ? -s.floor - 0.05f : std::min(f.depth * rng.range(0.75f, 1.3f), -s.floor);
        c.schools.push_back(std::move(s));
    }
    return c;
}

void Shoals::near(const SimulationWorld& sim, glm::vec2 p, float radius, double time, std::vector<Swimmer>& out) {
    if (m_world != sim.world.get()) m_cells.clear(), m_world = sim.world.get();
    if (m_cells.size() > 400) std::erase_if(m_cells, [&](const auto& c) { return std::abs(c.second.used - time) > 5.0; });
    const glm::ivec2 lo{glm::floor((p - radius - kReach) / kCell)}, hi{glm::floor((p + radius + kReach) / kCell)};
    for (int z = lo.y; z <= hi.y; ++z)
        for (int x = lo.x; x <= hi.x; ++x) {
            double age = 0.0;
            for (const School& s : cell(sim, x, z, time, age).schools) {
                if (glm::length(s.centre - p) > radius + kReach) continue;
                const auto since = static_cast<float>(age), left = static_cast<float>(kPeriod - age);
                const float away = 1.0f - glm::smoothstep(0.0f, kComing, std::min(since, left)); // down in the dark
                const float deepest = std::min(-s.floor, 7.0f);
                const auto at = [&](size_t i, float t) {
                    const auto k = static_cast<float>(i);
                    const float own = glm::fract(0.6180340f * k + static_cast<float>(s.seed % 97u) / 97.0f), a = s.phase + s.turn * t - std::copysign(1.0f, s.turn) * (0.10f + 0.04f * fishType(s.kind).length) * k;
                    const float r = s.radius * (1.0f + 0.22f * std::sin(0.23f * t + 6.0f * own) + 0.20f * (own - 0.5f));
                    const float wander = 0.8f * std::sin(0.17f * t + s.phase);
                    return glm::vec3(s.centre.x + r * std::cos(a) + wander, -glm::mix(s.depth * (0.85f + 0.3f * own), deepest, away) + 0.10f * std::sin(0.7f * t + 9.0f * own), s.centre.y + r * std::sin(a));
                };
                for (size_t i = 0; i < s.weights.size(); ++i) {
                    if (away > 0.97f) continue;
                    const glm::vec3 here = at(i, since);
                    if (glm::length(glm::vec2(here.x, here.z) - p) > radius) continue;
                    out.push_back({hashCombine(s.seed, static_cast<uint32_t>(i)) | 1u, s.kind, s.weights[i], here, (at(i, since + 0.1f) - here) * 10.0f});
                }
            }
        }
}

} // namespace ocean
