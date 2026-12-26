#include "engine/weather/Weather.hpp"

#include "engine/core/Hash.hpp"
#include "engine/world/Noise.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {

constexpr double kCell = 2600.0;    // metres; at most one weather system in each
constexpr double kLifetime = 900.0; // seconds
constexpr double kDrift = 4.0;      // m/s
constexpr double kTransition = 25.0; // seconds to change over between forced weathers
constexpr double kStrikeInterval = 4.5;

WeatherAmounts forced(WeatherMode mode) {
    switch (mode) {
    case WeatherMode::Rain: return {0.12f, 0.12f, 0.6f, 0.85f};
    case WeatherMode::Gale: return {0.5f, 0.0f, 0.3f, 0.85f};
    case WeatherMode::Storm: return {1.0f, 0.0f, 1.0f, 1.0f};
    case WeatherMode::Fog: return {0.0f, 1.0f, 0.0f, 0.5f};
    default: return WeatherAmounts(0.0f);
    }
}
float dynamicShare(WeatherMode mode) { return mode == WeatherMode::Dynamic ? 1.0f : 0.0f; }
glm::dvec2 drifted(glm::vec2 wind, double time) { return glm::dvec2(wind) * (kDrift * time); }

} // namespace

const char* weatherModeName(WeatherMode mode) {
    constexpr const char* names[] = {"dynamic", "clear", "rain", "gale", "storm", "fog"};
    return names[std::min(static_cast<size_t>(mode), std::size(names) - 1)];
}

WeatherAmounts WeatherField::at(glm::vec2 p) const {
    WeatherAmounts free = 1.0f - everywhere;
    for (const WeatherSystem& s : systems) {
        const float inside = 1.0f - glm::length(p - s.center) / s.radius;
        if (inside <= 0.0f) continue;
        const float core = smoothstep(0.0f, 0.55f, inside), edge = smoothstep(0.0f, 0.25f, inside); // the clouds come first
        free *= 1.0f - s.amounts * glm::vec4(core, core, core, edge);
    }
    return 1.0f - free;
}

glm::ivec2 weatherCell(glm::vec2 p, double time, glm::vec2 wind) { return glm::ivec2(glm::floor((glm::dvec2(p) - drifted(wind, time)) / kCell)); }

WeatherField weatherAround(uint32_t seed, const WeatherSettings& settings, glm::vec2 wind, glm::ivec2 cell, double time) {
    WeatherField field;
    const auto change = static_cast<float>(glm::smoothstep(0.0, kTransition, time - settings.changedAt));
    field.everywhere = glm::mix(forced(settings.previous), forced(settings.mode), change);
    // Fair weather for the first minutes of a session.
    const float share = glm::mix(dynamicShare(settings.previous), dynamicShare(settings.mode), change) * static_cast<float>(glm::smoothstep(60.0, 240.0, time));
    if (share <= 0.0f) return field;

    const glm::dvec2 drift = drifted(wind, time);
    for (int j = -kWeatherReach; j <= kWeatherReach; ++j)
        for (int i = -kWeatherReach; i <= kWeatherReach; ++i) {
            const glm::ivec2 c = cell + glm::ivec2(i, j);
            const uint32_t place = hash2i(c.x, c.y, hashCombine(seed, 0x5707u));
            const double age = time / kLifetime + static_cast<double>(place >> 8) / 16777216.0, life = std::floor(age);
            const auto f = static_cast<float>(age - life);
            Rng rng(hashCombine(place, static_cast<uint32_t>(static_cast<int64_t>(life))));
            const float strength = share * smoothstep(0.0f, 0.2f, f) * (1.0f - smoothstep(0.8f, 1.0f, f));
            const float kind = rng.uniform(), power = rng.uniform();
            const glm::dvec2 at{rng.range(0.3f, 0.7f), rng.range(0.3f, 0.7f)};
            const float size = rng.uniform();
            const float storm = 0.26f * settings.storms, gale = storm + 0.1f * settings.storms, fog = gale + 0.28f * settings.fog, rain = fog + 0.12f;
            WeatherSystem s;
            if (kind < storm) {
                const float p = std::lerp(0.75f, 1.0f, power);
                s.amounts = {p, 0.0f, p, 1.0f};
                s.radius = std::lerp(950.0f, 1300.0f, size);
            } else if (kind < gale) {
                s.amounts = {std::lerp(0.35f, 0.55f, power), 0.0f, 0.3f, 0.8f};
                s.radius = std::lerp(700.0f, 1200.0f, size);
            } else if (kind < fog) {
                s.amounts = {0.0f, std::lerp(0.6f, 1.0f, power), 0.0f, 0.5f};
                s.radius = std::lerp(750.0f, 1250.0f, size);
            } else if (kind < rain) {
                s.amounts = {0.15f, 0.12f, std::lerp(0.4f, 0.8f, power), 0.85f};
                s.radius = std::lerp(500.0f, 900.0f, size);
            } else {
                continue;
            }
            s.amounts *= strength;
            if (strength <= 0.002f) continue;
            s.center = glm::vec2((glm::dvec2(c) + at) * kCell + drift);
            field.systems.push_back(s);
        }
    return field;
}

glm::vec2 seaGains(const WeatherAmounts& w) { return {(1.0f + 0.5f * w.x) * (1.0f - 0.5f * w.y), w.x}; }

float windSpeedAt(const WeatherAmounts& w, const WeatherSettings& settings, float fair) {
    return std::lerp(fair, std::max(fair, settings.stormWind), w.x) * (1.0f - 0.35f * w.y);
}

Lightning lightningAt(uint32_t seed, const WeatherField& field, glm::vec2 observer, double time) {
    const double slot = std::floor(time / kStrikeInterval);
    Rng rng(hashCombine(hashCombine(seed, 0x11647u), static_cast<uint32_t>(static_cast<int64_t>(slot))));
    const double age = time - (slot + static_cast<double>(rng.range(0.0f, 0.75f))) * kStrikeInterval;
    if (age < 0.0 || age > 1.2) return {};
    // Anywhere over the nearest few kilometres; it strikes where there is storm enough.
    constexpr float kArea = 1500.0f;
    const glm::vec2 centre = glm::round(observer / kArea) * kArea;
    for (int i = 0; i < 4; ++i) {
        const glm::vec2 p = centre + glm::vec2(rng.range(-1.6f, 1.6f), rng.range(-1.6f, 1.6f)) * kArea;
        const float storm = field.at(p).x;
        if (rng.uniform() < (storm - 0.35f) * 0.8f && glm::length(p - observer) > 120.0f) return {p, static_cast<float>(age), rng.uniform()};
    }
    return {};
}

} // namespace ocean
