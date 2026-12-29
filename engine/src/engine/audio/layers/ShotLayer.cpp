#include "engine/audio/Soundscape.hpp"

#include "engine/combat/Shots.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <map>

// Shots: the report, and where they end. Far away the flash comes first and the bang later.
namespace ocean {
namespace {

constexpr float kSpeedOfSound = 340.0f;
constexpr double kNews = 0.6; // seconds: what is older than this was fired before we came

class ShotLayer final : public SoundLayer {
public:
    void reset() override { m_known.clear(); }

    void update(const SoundScene& scene, Stage& stage) override {
        for (const Shot& shot : scene.shots) {
            const double age = scene.time - shot.fired;
            if (age < 0.0) continue;
            const ShotType& type = shotType(shot.kind);
            auto [it, fresh] = m_known.try_emplace(shot.id);
            Known& known = it->second;
            if (fresh || known.fired != shot.fired) {
                known = {.fired = shot.fired, .ended = false};
                if (age < kNews) play(stage, type.report, shot.from, 1.0f, 1.0f);
            }
            const double since = age - static_cast<double>(shot.flight);
            if (shot.end == ShotEnd::Flying || since < 0.0 || known.ended) continue;
            known.ended = true;
            if (since > kNews) continue;
            const glm::vec3 at = shot.at(shot.flight);
            if (shot.end == ShotEnd::Water && type.splash > 0.0f) play(stage, Sound::SplashBig, at, 0.5f + 0.7f * type.splash, 1.0f);
            else if (shot.end == ShotEnd::Ship) play(stage, Sound::HullCrash, at, 0.3f + type.chips, 1.15f);
            else if (shot.end == ShotEnd::Ground) play(stage, Sound::AnchorThud, at, type.chips, 1.1f);
        }
        std::erase_if(m_known, [&](const auto& e) { return std::ranges::find(scene.shots, e.first, &Shot::id) == scene.shots.end(); });
    }

private:
    struct Known {
        double fired = 0.0;
        bool ended = false;
    };
    static void play(Stage& stage, Sound id, glm::vec3 at, float gain, float pitch) { stage.play(id, at, gain, pitch * stage.rng().range(0.94f, 1.06f), 0, stage.distance(at) / kSpeedOfSound); }
    std::map<uint16_t, Known> m_known;
};

} // namespace

std::unique_ptr<SoundLayer> makeShotLayer() { return std::make_unique<ShotLayer>(); }

} // namespace ocean
