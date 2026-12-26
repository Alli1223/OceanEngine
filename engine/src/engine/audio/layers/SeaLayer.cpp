#include "engine/audio/Soundscape.hpp"

#include "engine/physics/SeaSurface.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

// The sea: a bed that grows with the waves, and breakers that are heard when and
// where they are seen, because they are triggered by the water itself.
namespace ocean {
namespace {

class SeaLayer final : public SoundLayer {
public:
    void reset() override {
        for (Breaker& b : m_breakers) b = {};
        for (Loop* l : {&m_calm, &m_rough, &m_wash, &m_deep}) l->voice = 0;
    }

    void update(const SoundScene& scene, Stage& stage) override {
        const glm::vec3 ear = scene.ear.position;
        const float over = scene.ground < 0.0f ? 1.0f : std::exp(-scene.shore / 75.0f);
        const float height = std::exp(-std::max(ear.y - 5.0f, 0.0f) / 70.0f), open = over * height * (scene.submerged ? 0.0f : 1.0f);
        const float rough = scene.roughness, breath = 0.85f + 0.3f * scene.gust;
        const float coast = std::exp(-scene.shore / 40.0f) * height * (scene.submerged ? 0.0f : 1.0f);
        stage.ambience(m_calm, open * (1.0f - 0.55f * rough) * (1.0f - 0.4f * coast) * breath, 1.0f);
        stage.ambience(m_rough, open * std::pow(rough, 1.2f) * breath, 0.92f + 0.12f * rough);
        stage.ambience(m_wash, coast * (0.7f + 0.8f * rough), 1.0f);
        stage.ambience(m_deep, scene.submerged ? 1.0f : 0.0f, 1.0f, 0.0f, true);

        breakers(scene, stage);
        crests(scene, stage);
        if (scene.shore < 45.0f && stage.chance(0.35f)) { // small water at the edge, between the waves
            const Breaker& b = m_breakers[static_cast<size_t>(stage.rng().rangeInt(0, kBreakers - 1))];
            if (b.found) stage.play(Sound::WaveLap, b.edge, 0.7f);
        }
    }

private:
    static constexpr int kBreakers = 16;
    struct Breaker { // a place on the coast where the waves are watched
        bool found = false;
        glm::vec3 edge{0.0f}; // the waterline
        glm::vec2 probe{0.0f}; // a little way out
        float lowest = 100.0f, last = 0.0f;
        double fired = -100.0;
    };

    // Finds the coast in one direction, and forgets it when the listener has moved on.
    void look(const SoundScene& scene, int k) {
        Breaker& b = m_breakers[static_cast<size_t>(k)];
        const float a = glm::two_pi<float>() * (static_cast<float>(k) + 0.5f) / kBreakers;
        const glm::vec2 here{scene.ear.position.x, scene.ear.position.z}, dir{std::cos(a), std::sin(a)};
        if (b.found && glm::length(glm::vec2(b.edge.x, b.edge.z) - here) < 150.0f && scene.time - b.fired < 9.0) return;
        const bool wet = scene.ground < 0.0f;
        float near = 0.0f, far = 0.0f;
        for (float r = 5.0f; r < 160.0f; r *= 1.3f) {
            if ((scene.world.height(here + dir * r) < 0.0f) != wet) {
                far = r;
                break;
            }
            near = r;
        }
        b.found = false;
        if (far <= 0.0f) return;
        for (int i = 0; i < 6; ++i) {
            const float mid = 0.5f * (near + far);
            ((scene.world.height(here + dir * mid) < 0.0f) == wet ? near : far) = mid;
        }
        const glm::vec2 edge = here + dir * near, sea = wet ? -dir : dir;
        for (float out = 1.0f; out < 16.0f; out += 1.5f) {
            const float depth = -scene.world.height(edge + sea * out);
            if (depth < 0.45f) continue;
            if (depth > 5.0f) return; // a cliff: nothing breaks here
            for (const Breaker& other : m_breakers)
                if (&other != &b && other.found && glm::length(other.probe - (edge + sea * out)) < 14.0f) return; // somebody else is watching
            b = {.found = true, .edge = {edge.x, 0.2f, edge.y}, .probe = edge + sea * out, .fired = scene.time - 3.0};
            return;
        }
    }

    void breakers(const SoundScene& scene, Stage& stage) {
        if (scene.shore < 200.0f || scene.ground > -4.0f) look(scene, m_turn % kBreakers);
        for (int k = m_turn % 3; k < kBreakers; k += 3) {
            Breaker& b = m_breakers[static_cast<size_t>(k)];
            if (!b.found) continue;
            const float level = scene.sea.height(b.probe);
            b.lowest = std::min(b.lowest + 0.002f, level);
            const float rise = level - b.lowest;
            // The front of a wave runs over the spot: it is about to break
            if (rise > 0.22f && level > b.last && scene.time - b.fired > 3.2 && scene.time - m_fired > 0.25) {
                b.fired = m_fired = scene.time;
                b.lowest = level;
                stage.play(Sound::WaveBreak, b.edge, std::clamp(0.3f + 0.75f * rise + 0.5f * scene.roughness, 0.3f, 1.25f), 1.08f - 0.2f * std::min(rise, 1.0f));
            }
            b.last = level;
        }
        ++m_turn;
    }

    // Out at sea the crests tumble here and there, more of them the harder it blows.
    void crests(const SoundScene& scene, Stage& stage) {
        if (!stage.chance(0.05f + 0.75f * scene.roughness)) return;
        const float a = stage.rng().range(0.0f, glm::two_pi<float>()), r = stage.rng().range(14.0f, 95.0f);
        const glm::vec2 p = glm::vec2(scene.ear.position.x, scene.ear.position.z) + glm::vec2(std::cos(a), std::sin(a)) * r;
        if (scene.world.height(p) < -3.0f) stage.play(Sound::Whitecap, {p.x, scene.sea.height(p), p.y}, 0.35f + 0.75f * scene.roughness, 1.05f - 0.2f * scene.roughness);
    }

    Loop m_calm{Sound::SeaCalm}, m_rough{Sound::SeaRough}, m_wash{Sound::ShoreWash}, m_deep{Sound::Underwater};
    std::array<Breaker, kBreakers> m_breakers{};
    int m_turn = 0;
    double m_fired = -100.0;
};

} // namespace

std::unique_ptr<SoundLayer> makeSeaLayer() { return std::make_unique<SeaLayer>(); }

} // namespace ocean
