#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/physics/ocean/OceanWaves.hpp"
#include "engine/weather/Weather.hpp"
#include "engine/world/AsyncHeightfield.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <chrono>
#include <map>
#include <memory>
#include <utility>
#include <vector>

namespace ocean {

class JobSystem;
class WorldGenerator;

struct SeaSettings {
    WaveSpectrumSettings waves;
    float surfScale = 1.0f;  // breaker height multiplier
    float surfPeriod = 7.0f; // seconds between breakers
    WeatherSettings weather;
};
// Offshore height of the breakers for a sea state (shared by physics and rendering).
float surfHeight(const SeaSettings& settings, float significantHeight);

// Shore maps are built for fixed squares of the world, so everybody - server,
// clients and the renderer - gets exactly the same water wherever they stand.
inline constexpr uint32_t kShoreRegionResolution = 1024;
inline constexpr float kShoreRegionSpacing = 2.0f;
inline constexpr float kShoreRegionCell = 512.0f;
inline constexpr float kShoreRegionSize = kShoreRegionSpacing * static_cast<float>(kShoreRegionResolution - 1);
glm::vec2 shoreRegionOrigin(glm::ivec2 cell);
glm::ivec2 shoreRegionCell(glm::vec2 p);

struct SeaSample {
    float height = 0.0f;     // of the water surface above sea level
    glm::vec3 velocity{0.0f};
    float bed = -30.0f;      // terrain height
};

// The rendered sea, on the CPU: the same waves, shoaling and surf as
// shaders/include/surf.glsl, as a pure function of position and time. Boats and
// swimmers float on this. Not thread-safe: one instance per simulation thread.
class SeaSurface : NonMovable {
public:
    SeaSurface(std::shared_ptr<const WorldGenerator> world, JobSystem& jobs, uint32_t seed, const SeaSettings& settings);
    ~SeaSurface();

    void configure(const SeaSettings& settings);
    // All queries are for this moment. Cheap.
    void setTime(double seconds);
    double time() const { return m_time; }

    // Loads the shore map around p in the background; wait = true blocks until it is there.
    // Until then the sea near p is treated as deep water.
    void prefetch(glm::vec2 p, bool wait = false);

    // smoothing: waves shorter than this (metres) are left out; a hull averages over them.
    SeaSample sample(glm::vec2 xz, float smoothing = 2.4f) const;
    float height(glm::vec2 xz) const { return sample(xz).height; }
    glm::vec2 windDirection() const { return m_windDir; }
    float windSpeed(glm::vec2 p) const { return windSpeedAt(weather(p), m_settings.weather, m_settings.waves.windSpeed); }
    WeatherAmounts weather(glm::vec2 p) const { return weatherField(p).at(p); }
    const WeatherField& weatherField(glm::vec2 p) const; // for kilometres around p

private:
    struct Region {
        std::unique_ptr<AsyncHeightfield> job;
        std::shared_ptr<std::vector<glm::vec3>> map, next; // next: being worked out
        glm::vec2 origin{0.0f};
        bool ready = false;
        bool stale = false; // somebody has been digging there
        double lastUsed = 0.0;
    };
    struct Rest { // surface point by its undisplaced position
        glm::vec3 displacement{0.0f};
        glm::vec3 velocity{0.0f};
        float bed = -30.0f;
    };
    const Region* regionAt(glm::vec2 p) const;
    glm::vec3 shoreMap(const Region* region, glm::vec2 p) const;
    glm::vec3 surf(const Region* region, glm::vec2 x, float storm) const;
    Rest rest(const Region* region, glm::vec2 x0, float smoothing) const;

    std::shared_ptr<const WorldGenerator> m_world;
    JobSystem& m_jobs;
    uint32_t m_seed;
    SeaSettings m_settings;
    OceanWaves m_waves;
    float m_surfHeight = 0.0f;
    glm::vec2 m_windDir{1.0f, 0.0f};
    double m_time = 0.0;
    mutable WeatherField m_weather;
    mutable glm::ivec2 m_weatherCell{0};
    mutable bool m_weatherValid = false;
    std::map<std::pair<int, int>, Region> m_regions;
    void followEdits();
    uint64_t m_editsSeen = 0;
    std::chrono::steady_clock::time_point m_lastDug{};
};

} // namespace ocean
