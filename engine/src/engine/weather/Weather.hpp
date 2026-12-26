#pragma once

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <cstdint>
#include <vector>

// Weather: storms, gales, showers and fog banks that form, drift with the wind and
// die out. A pure function of seed, settings, place and time, so the server, every
// client and the renderer agree on it without exchanging anything.
namespace ocean {

enum class WeatherMode : uint8_t { Dynamic, Clear, Rain, Gale, Storm, Fog, Count };
const char* weatherModeName(WeatherMode mode);

struct WeatherSettings {
    WeatherMode mode = WeatherMode::Dynamic; // anything but Dynamic: the same weather everywhere
    WeatherMode previous = WeatherMode::Dynamic; // what it is changing from...
    double changedAt = -1e9;                 // ...since then (sea clock)
    float storms = 1.0f;                     // how common they are; 0 = none
    float fog = 1.0f;
    float stormWind = 24.0f;                 // m/s in the heart of a storm

    void change(WeatherMode to, double time) {
        previous = mode;
        mode = to;
        changedAt = time;
    }
};

// x = storm (wind and sea), y = fog, z = rain, w = cloud; each 0..1.
using WeatherAmounts = glm::vec4;

struct WeatherSystem { // GPU layout: shaders/include/frame.glsl
    glm::vec2 center{0.0f};
    float radius = 0.0f, pad = 0.0f;
    WeatherAmounts amounts{0.0f};
};

inline constexpr int kWeatherReach = 2; // cells to every side of the observer
inline constexpr size_t kMaxWeatherSystems = (2 * kWeatherReach + 1) * (2 * kWeatherReach + 1);

// The weather for several kilometres around a place at one moment.
struct WeatherField {
    WeatherAmounts everywhere{0.0f};
    std::vector<WeatherSystem> systems;

    WeatherAmounts at(glm::vec2 p) const; // counterpart: weatherAt() in frame.glsl
};
glm::ivec2 weatherCell(glm::vec2 p, double time, glm::vec2 windDirection);
WeatherField weatherAround(uint32_t seed, const WeatherSettings& settings, glm::vec2 windDirection, glm::ivec2 cell, double time);

// How the weather acts on the open sea (counterpart: seaGains() in surf.glsl):
// x = gain of the ordinary waves, y = gain of the storm waves.
glm::vec2 seaGains(const WeatherAmounts& w);
float windSpeedAt(const WeatherAmounts& w, const WeatherSettings& settings, float fairWind);

struct Lightning {
    glm::vec2 position{0.0f};
    float age = -1.0f; // seconds since it struck, < 0 = none
    float seed = 0.0f;
};
Lightning lightningAt(uint32_t seed, const WeatherField& field, glm::vec2 observer, double time);

} // namespace ocean
