#include "engine/audio/Soundscape.hpp"

#include "engine/physics/SeaSurface.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

namespace ocean {

namespace {
float wave(double time, double period, uint32_t seed) { // smooth noise in time, 0..1
    const double x = time / period, i = std::floor(x);
    auto at = [&](double k) { return static_cast<float>(hashCombine(seed, static_cast<uint32_t>(static_cast<int64_t>(k)))) / 4294967296.0f; };
    const auto t = static_cast<float>(x - i);
    return std::lerp(at(i), at(i + 1.0), t * t * (3.0f - 2.0f * t));
}
} // namespace

Soundscape::Soundscape(Mixer& mixer) : m_mixer(mixer), m_stage(mixer) {
    m_layers.push_back(makeSeaLayer());
    m_layers.push_back(makeWeatherLayer());
    m_layers.push_back(makeShipLayer());
    m_layers.push_back(makeShotLayer());
    m_layers.push_back(makePeopleLayer());
    m_layers.push_back(makeUseLayer());
    m_layers.push_back(makeFishingLayer());
    m_layers.push_back(makeItemLayer());
    m_layers.push_back(makeBeeLayer());
    m_layers.push_back(makeWildlifeLayer());
    m_layers.push_back(makeVillageLayer());
    m_layers.push_back(makeVolcanoLayer());
    m_layers.push_back(makeAnimalLayer());
    m_layers.push_back(makeMusicLayer());
}
Soundscape::~Soundscape() = default;

void Soundscape::reset() {
    m_stage.clear();
    for (auto& layer : m_layers) layer->reset();
    m_sights.fill({});
    m_fresh = true;
}

void Soundscape::survey(SoundScene& scene) {
    const glm::vec2 here{scene.ear.position.x, scene.ear.position.z};
    std::optional<Island> island;
    std::vector<Island> found;
    scene.world.islandsInBox(here, here, found);
    if (!found.empty()) island = *std::ranges::min_element(found, {}, [&](const Island& is) { return glm::length(is.center - here) - is.radius; });
    scene.ground = scene.world.height(here);

    for (size_t step = 0; step < (m_fresh ? kDirections : 1); ++step) {
        const size_t direction = (m_next * 7) % kDirections; // jumping about: soon a little of every side
        const float a = glm::two_pi<float>() * static_cast<float>(direction) / static_cast<float>(kDirections);
        const glm::vec2 dir{std::cos(a), std::sin(a)};
        Sight& sight = m_sights[direction];
        m_next = (m_next + 1) % kDirections;
        sight = {};
        float last = scene.ground;
        for (float r = 4.0f; r < 220.0f; r *= 1.32f) {
            const glm::vec2 p = here + dir * r;
            const float h = island ? scene.world.height(p) : -20.0f, weight = std::exp(-r / 45.0f) * 0.32f;
            if ((h > 0.0f) != (last > 0.0f) && sight.shore > 500.0f) sight.shore = r * 0.87f;
            last = h;
            if (h > 0.3f) sight.land += weight;
            if (island && h > 1.5f) sight.trees += weight * scene.world.forest(*island, p);
            sight.hill = std::max(sight.hill, (h - scene.ear.position.y) / (r + 15.0f));
        }
    }
    float shore = 1000.0f, land = 0.0f, trees = 0.0f, hills = 0.0f;
    for (const Sight& s : m_sights) {
        shore = std::min(shore, s.shore);
        land += s.land / kDirections, trees += s.trees / kDirections, hills += std::min(s.hill, 0.6f) / kDirections;
    }
    const float ease = m_fresh ? 1.0f : 1.0f - std::exp(-2.5f * scene.dt);
    m_shore += (shore - m_shore) * ease;
    m_land += (std::min(land, 1.0f) - m_land) * ease;
    m_trees += (std::min(trees, 1.0f) - m_trees) * ease;
    m_hills += (hills - m_hills) * ease;
    m_fresh = false;
    scene.shore = m_shore;
    scene.land = m_land;
    scene.trees = m_trees;
    scene.tropical = island && scene.world.type(*island).warmth > 0.9f;
    scene.frozen = island && scene.world.type(*island).snow;

    // Gusts are the same at any moment for everybody, like the weather.
    scene.gust = 0.5f * wave(scene.time, 7.0, 11) + 0.32f * wave(scene.time, 2.9, 12) + 0.18f * wave(scene.time, 1.1, 13);
    scene.roughness = std::clamp(std::max(glm::smoothstep(0.02f, 0.9f, scene.weather.x), glm::smoothstep(8.0f, 24.0f, scene.windSpeed)), 0.0f, 1.0f);
    scene.submerged = scene.ground < scene.ear.position.y && scene.ear.position.y < scene.sea.height(here) - 0.15f;
}

void Soundscape::update(SoundScene scene) {
    survey(scene);
    m_stage.begin(scene);
    for (auto& layer : m_layers) layer->update(scene, m_stage);
    m_stage.end();
    m_acoustics.room = m_stage.inside();
    m_acoustics.open = std::clamp(0.12f + 0.45f * scene.trees + 1.6f * m_hills + 0.12f * scene.land, 0.0f, 0.95f);
    m_mixer.configure(m_settings, m_acoustics);
}

} // namespace ocean
