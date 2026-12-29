#include "engine/audio/Soundscape.hpp"

#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

// Wind, rain, thunder and fog.
namespace ocean {
namespace {

class WeatherLayer final : public SoundLayer {
public:
    void reset() override {
        for (Loop* l : {&m_breeze, &m_gale, &m_howl, &m_leaves, &m_drizzle, &m_downpour, &m_roof}) l->voice = 0;
    }

    void update(const SoundScene& scene, Stage& stage) override {
        const float air = scene.submerged ? 0.0f : 1.0f, gust = scene.gust;
        // Trees give shelter; high up there is none.
        const float exposed = std::clamp(1.0f - 0.45f * scene.trees + 0.004f * std::max(scene.ear.position.y - 10.0f, 0.0f), 0.4f, 1.4f) * air;
        const float speed = scene.windSpeed, strong = glm::smoothstep(8.0f, 23.0f, speed);
        const glm::vec3 f = scene.ear.forward;
        const float lean = -0.35f * std::clamp(scene.windDirection.y * f.x - scene.windDirection.x * f.z, -1.0f, 1.0f); // it comes from one side
        stage.ambience(m_breeze, exposed * std::min(speed / 9.0f, 1.2f) * (0.35f + 0.9f * gust) * (1.0f - 0.6f * strong), 0.95f + 0.12f * gust, lean);
        stage.ambience(m_gale, exposed * strong * (0.25f + 1.15f * gust), 0.9f + 0.16f * gust + 0.06f * strong, lean);

        // Ropes and spars whistle when it blows hard
        float rigging = 0.0f;
        for (const BoatState& boat : scene.boats) rigging = std::max(rigging, 1.0f - glm::smoothstep(8.0f, 45.0f, stage.distance(boat.position + glm::vec3(0.0f, 6.0f, 0.0f))));
        stage.ambience(m_howl, air * (0.25f + 0.75f * rigging) * glm::smoothstep(9.0f, 24.0f, speed) * (0.25f + 1.0f * gust), 0.92f + 0.18f * gust, lean);
        stage.ambience(m_leaves, air * scene.trees * std::clamp(speed / 11.0f, 0.15f, 1.7f) * (0.35f + 0.95f * gust), 0.96f + 0.08f * gust, 0.5f * lean);

        const float rain = scene.frozen ? 0.0f : scene.weather.z * air; // snow makes no sound
        stage.ambience(m_drizzle, glm::smoothstep(0.03f, 0.35f, rain) * (1.0f - 0.65f * glm::smoothstep(0.45f, 1.0f, rain)), 1.0f, 0.5f * lean);
        stage.ambience(m_downpour, glm::smoothstep(0.3f, 0.95f, rain) * (0.82f + 0.3f * gust), 0.97f + 0.05f * gust, 0.5f * lean);
        stage.ambience(m_roof, stage.inside() * glm::smoothstep(0.03f, 0.8f, rain), 1.0f, 0.0f, true); // drumming overhead

        thunder(scene, stage);
        fog(scene, stage);
    }

private:
    void thunder(const SoundScene& scene, Stage& stage) {
        const Lightning& l = scene.lightning;
        if (l.age < 0.0f || l.seed == m_struck) return;
        m_struck = l.seed;
        const glm::vec3 at{l.position.x, 220.0f, l.position.y};
        const float distance = stage.distance(at), wait = std::max(distance / 343.0f - l.age, 0.0f); // light is quicker
        if (distance < 1100.0f) stage.play(Sound::ThunderNear, at, 1.0f, 1.0f, 0, wait);
        if (distance > 600.0f) stage.play(Sound::ThunderFar, at, 1.6f, 1.0f, 0, wait + 0.2f); // it rolls on over the sea
    }

    // Somewhere along the nearest coast they sound a horn when nobody can see it.
    void fog(const SoundScene& scene, Stage& stage) {
        m_horn += scene.dt;
        if (scene.weather.y < 0.5f || m_horn < 27.0f) return;
        m_horn = 0.0f;
        const auto island = scene.world.nearestIsland({scene.ear.position.x, scene.ear.position.z}, 1200.0f);
        if (!island) return;
        const glm::vec2 p = island->village ? island->bay : island->center;
        stage.play(Sound::FogHorn, {p.x, 12.0f, p.y}, 1.0f + 2.0f * glm::smoothstep(100.0f, 900.0f, glm::length(p - glm::vec2(scene.ear.position.x, scene.ear.position.z))));
    }

    Loop m_breeze{Sound::WindBreeze}, m_gale{Sound::WindStrong}, m_howl{Sound::WindHowl}, m_leaves{Sound::Leaves}, m_drizzle{Sound::RainLight}, m_downpour{Sound::RainHeavy}, m_roof{Sound::RainRoof};
    float m_struck = -1.0f, m_horn = 18.0f;
};

} // namespace

std::unique_ptr<SoundLayer> makeWeatherLayer() { return std::make_unique<WeatherLayer>(); }

} // namespace ocean
