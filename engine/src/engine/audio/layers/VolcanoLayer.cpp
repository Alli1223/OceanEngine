#include "engine/audio/Soundscape.hpp"

#include "engine/world/Volcano.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <vector>

// Volcanoes: lava that bubbles nearby, and the mountain when it throws rocks (WonderView.cpp shows them).
namespace ocean {
namespace {

class VolcanoLayer final : public SoundLayer {
public:
    void reset() override { m_lava.voice = 0, m_seed = 0, m_bombs.clear(); }

    void update(const SoundScene& scene, Stage& stage) override {
        const glm::vec2 here{scene.ear.position.x, scene.ear.position.z};
        const auto island = scene.world.nearestIsland(here, 900.0f);
        if (!island || island->craterRadius <= 0.0f || scene.submerged) return stage.stop(m_lava);

        // The nearest lava: the lake in the crater, or a stream
        glm::vec2 at = island->crater + glm::normalize(here - island->crater + glm::vec2(1e-3f, 0.0f)) * std::min(0.55f * island->craterRadius, glm::length(here - island->crater));
        float nearest = glm::length(at - here);
        const float along = glm::length(here - island->crater);
        for (uint32_t s = 0; s < island->streamCount; ++s)
            for (const float d : {along - 12.0f, along - 4.0f, along + 4.0f}) {
                const glm::vec2 p = WorldGenerator::lavaStream(*island, s, std::max(d, 1.0f));
                if (glm::length(p - here) < nearest && scene.world.lava(*island, p) > 0.0f && scene.world.height(*island, p) > 0.2f) nearest = glm::length(p - here), at = p;
            }
        if (nearest < soundDef(Sound::LavaBubble).far) stage.source(m_lava, {at.x, scene.world.height(*island, at) + 0.3f, at.y}, 1.0f);
        else stage.stop(m_lava);

        const auto eruption = eruptionAt(*island, scene.time);
        if (!eruption) return;
        if (eruption->seed != m_seed) {
            m_seed = eruption->seed, m_heard = eruption->age;
            m_bombs = lavaBombs(scene.world, *island, m_seed);
            if (eruption->age < 3.0f) stage.play(Sound::Rumble, {island->crater.x, island->lavaLevel, island->crater.y}, 1.0f, stage.rng().range(0.92f, 1.06f));
        }
        for (const LavaBomb& b : m_bombs)
            if (const float t = b.start + b.flight; t > m_heard && t <= eruption->age) stage.play(Sound::BallHit, b.at(t), 0.7f, std::clamp(0.7f / b.size + 0.2f, 0.35f, 1.0f));
        m_heard = eruption->age;
    }

private:
    Loop m_lava{Sound::LavaBubble};
    std::vector<LavaBomb> m_bombs;
    uint32_t m_seed = 0;
    float m_heard = 0.0f;
};

} // namespace

std::unique_ptr<SoundLayer> makeVolcanoLayer() { return std::make_unique<VolcanoLayer>(); }

} // namespace ocean
