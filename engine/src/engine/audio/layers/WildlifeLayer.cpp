#include "engine/audio/Soundscape.hpp"

#include "engine/world/Fauna.hpp"
#include "engine/world/SeaLifeView.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

// Animals: the ones that can be seen call from where they are; crickets, frogs
// and owls belong to the night and the trees.
namespace ocean {
namespace {

class WildlifeLayer final : public SoundLayer {
public:
    void reset() override { m_crickets.voice = m_cicadas.voice = 0; }

    void update(const SoundScene& scene, Stage& stage) override {
        const float foul = std::max(glm::smoothstep(0.1f, 0.6f, scene.weather.z), glm::smoothstep(0.2f, 0.7f, scene.weather.x)); // they keep quiet in bad weather
        const float quiet = (1.0f - foul) * (scene.submerged ? 0.0f : 1.0f), green = scene.frozen ? 0.0f : std::clamp(0.45f * scene.land + 0.8f * scene.trees, 0.0f, 1.0f), low = std::exp(-std::max(scene.ear.position.y - std::max(scene.ground, 0.0f) - 4.0f, 0.0f) / 40.0f);
        stage.ambience(m_crickets, quiet * low * green * glm::smoothstep(0.35f, 0.9f, scene.night) * (scene.ground > 0.0f ? 1.0f : 0.5f));
        stage.ambience(m_cicadas, scene.tropical ? quiet * low * scene.trees * (1.0f - glm::smoothstep(0.02f, 0.3f, scene.night)) : 0.0f);

        if (scene.fauna) {
            call(scene, stage, m_gull, PropKind::Seagull, Sound::Gull, 2.2f, 8.0f, 0.4f + 0.6f * quiet, 0.0f);
            call(scene, stage, m_parrot, PropKind::Parrot, Sound::Parrot, 4.0f, 13.0f, quiet, 0.0f);
            call(scene, stage, m_penguin, PropKind::Penguin, Sound::Penguin, 1.6f + 8.0f * scene.night, 6.0f + 20.0f * scene.night, 0.5f + 0.5f * quiet, 0.7f);
            call(scene, stage, m_seal, PropKind::Seal, Sound::Seal, 4.0f + 10.0f * scene.night, 13.0f + 25.0f * scene.night, 0.5f + 0.5f * quiet, 0.6f);
            call(scene, stage, m_songbird, PropKind::Songbird, Sound::Songbird, 0.8f, 3.6f, quiet, 0.0f);
            call(scene, stage, m_sheep, PropKind::Sheep, Sound::Sheep, 5.0f + 25.0f * scene.night, 15.0f + 40.0f * scene.night, 0.5f + 0.5f * quiet, 0.8f);
            dolphins(scene, stage);
        }
        if (scene.seaLife) seaLife(scene, stage);
        if (scene.night > 0.6f && quiet > 0.3f && scene.trees > 0.05f) {
            m_frog -= scene.dt, m_owl -= scene.dt;
            if (m_frog < 0.0f && !scene.frozen) m_frog = stage.rng().range(1.5f, 7.0f), among(scene, stage, Sound::Frog, 10.0f, 45.0f, 0.3f, quiet);
            if (m_owl < 0.0f) m_owl = stage.rng().range(16.0f, 48.0f), among(scene, stage, Sound::Owl, 35.0f, 110.0f, 9.0f, quiet);
        }
    }

private:
    // One of the animals of a kind within earshot, the near ones rather than the far ones.
    void call(const SoundScene& scene, Stage& stage, float& wait, PropKind kind, Sound id, float soonest, float latest, float gain, float mouth) {
        wait -= scene.dt;
        if (wait > 0.0f) return;
        const float far = 0.9f * soundDef(id).far;
        m_near.clear();
        for (const PropInstance& i : scene.fauna->instances(kind))
            if (const glm::vec3 p{i.positionScale}; stage.distance(p) < far) m_near.push_back(p + glm::vec3(0.0f, mouth, 0.0f));
        if (m_near.empty() || gain < 0.05f) {
            wait = 1.0f;
            return;
        }
        // More of them talk more often
        wait = stage.rng().range(soonest, latest) * (0.6f + 2.5f / (1.5f + static_cast<float>(m_near.size())));
        auto any = [&] { return m_near[static_cast<size_t>(stage.rng().rangeInt(0, static_cast<int>(m_near.size()) - 1))]; };
        const glm::vec3 a = any(), b = any();
        stage.play(id, stage.distance(a) < stage.distance(b) ? a : b, gain, stage.rng().range(0.94f, 1.07f));
    }
    void among(const SoundScene& scene, Stage& stage, Sound id, float near, float far, float height, float gain) {
        for (int attempt = 0; attempt < 5; ++attempt) { // somewhere on land in the dark
            const float a = stage.rng().range(0.0f, glm::two_pi<float>()), r = stage.rng().range(near, far);
            const glm::vec2 p = glm::vec2(scene.ear.position.x, scene.ear.position.z) + glm::vec2(std::cos(a), std::sin(a)) * r;
            const float ground = scene.world.height(p);
            if (ground < 1.5f) continue;
            stage.play(id, {p.x, ground + height, p.y}, gain);
            return;
        }
    }
    void seaLife(const SoundScene& scene, Stage& stage) {
        for (const SeaLifeView::Heard& h : scene.seaLife->heard()) {
            if (h.deed == SeaLifeView::Deed::Blow) stage.play(Sound::WhaleBlow, h.position, std::min(0.25f + 0.75f * h.size, 1.0f), 1.0f + 0.55f * (1.0f - std::min(h.size, 1.0f)));
            else if (h.deed == SeaLifeView::Deed::Breach) stage.play(Sound::SplashBig, h.position, 1.0f, 0.62f), stage.play(Sound::WaveBreak, h.position, 1.0f, 0.8f);
            else if (stage.distance(h.position) < 90.0f) stage.play(Sound::SplashSmall, h.position, 0.8f, 0.85f);
        }
        // They sing and whistle under water; of dolphins one hears a little on deck as well
        m_song -= scene.dt, m_whistle -= scene.dt;
        for (const SeaLifeView::Singer& s : scene.seaLife->singers()) {
            float& wait = s.kind == SeaCreature::Dolphin ? m_whistle : m_song;
            if (wait > 0.0f || stage.distance(s.position) > 0.9f * soundDef(s.kind == SeaCreature::Dolphin ? Sound::DolphinCall : Sound::WhaleSong).far) continue;
            if (s.kind == SeaCreature::Dolphin) wait = stage.rng().range(1.6f, 6.0f), stage.play(Sound::DolphinCall, s.position, scene.submerged ? 1.0f : 0.40f, stage.rng().range(0.94f, 1.08f));
            else if (scene.submerged) wait = stage.rng().range(8.0f, 16.0f), stage.play(Sound::WhaleSong, s.position, s.kind == SeaCreature::Orca ? 0.7f : 1.0f, s.kind == SeaCreature::Orca ? 2.1f : 1.0f);
        }
    }
    void dolphins(const SoundScene& scene, Stage& stage) {
        m_dolphin -= scene.dt;
        if (m_dolphin > 0.0f) return;
        for (const PropInstance& i : scene.fauna->instances(PropKind::Dolphin)) {
            const glm::vec3 p{i.positionScale};
            if (std::abs(p.y) > 0.25f || stage.distance(p) > 160.0f) continue;
            m_dolphin = stage.rng().range(0.5f, 1.1f);
            stage.play(Sound::SplashBig, p, 0.55f, 1.2f);
            return;
        }
    }

    Loop m_crickets{Sound::Crickets}, m_cicadas{Sound::Cicadas};
    float m_gull = 1.0f, m_parrot = 3.0f, m_songbird = 0.5f, m_penguin = 1.5f, m_seal = 3.0f, m_sheep = 4.0f, m_frog = 2.0f, m_owl = 9.0f, m_dolphin = 0.0f, m_song = 1.0f, m_whistle = 1.0f;
    std::vector<glm::vec3> m_near; // scratch
};

} // namespace

std::unique_ptr<SoundLayer> makeWildlifeLayer() { return std::make_unique<WildlifeLayer>(); }

} // namespace ocean
