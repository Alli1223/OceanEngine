#include "engine/audio/Soundscape.hpp"

#include "engine/fishing/Fishing.hpp"
#include "engine/items/ItemType.hpp"
#include "engine/items/Uses.hpp"

#include <algorithm>
#include <cmath>
#include <map>

// Lines whistling out, bobbers, reels, and fish in the pan.
namespace ocean {
namespace {

class FishingLayer final : public SoundLayer {
public:
    void reset() override { m_people.clear(); }

    void update(const SoundScene& scene, Stage& stage) override {
        for (const SoundPerson& person : scene.people) {
            const PlayerState& p = person.state;
            Angler& a = m_people[person.id];
            const glm::vec3 feet = worldPose(p, scene.boats).position, hands = feet + glm::vec3(0.0f, 1.1f, 0.0f);
            const auto line = std::ranges::find(scene.lines, person.id, &FishingLine::player);
            const bool out = line != scene.lines.end();
            float turning = 0.0f, pitch = 1.0f;
            if (out) {
                if (!a.out) stage.play(Sound::RodSwish, hands, person.self ? 0.9f : 1.0f);
                else if (line->phase != a.phase) enter(stage, *line, a.phase);
                // Click by click: slowly when somebody winds, screaming when a fish takes line
                const float rate = scene.dt > 0.0f && a.out ? (line->length - a.length) / scene.dt : 0.0f;
                a.rate += (rate - a.rate) * (1.0f - std::exp(-10.0f * scene.dt));
                if (line->phase == LinePhase::Fight && a.rate > 0.4f) turning = 1.0f, pitch = std::clamp(1.0f + 0.16f * a.rate, 1.0f, 2.0f);
                else if (a.rate < -0.15f) turning = 0.55f, pitch = std::clamp(0.55f + 0.14f * -a.rate, 0.6f, 1.2f);
                a.phase = line->phase, a.length = line->length;
            } else a.rate = 0.0f;
            a.out = out;
            if (turning > 0.0f) stage.source(a.reel, hands, turning, pitch);
            else stage.stop(a.reel);
            if (p.use && p.carrying && itemTypes()[p.carrying - 1u].isFish() && cooksOn(uses()[p.use - 1u])) stage.source(a.pan, feet + glm::vec3(0.0f, 0.9f, 0.0f), 1.0f, 1.0f);
            else stage.stop(a.pan);
        }
        std::erase_if(m_people, [&](auto& entry) {
            const bool gone = std::ranges::none_of(scene.people, [&](const SoundPerson& p) { return p.id == entry.first; });
            if (gone) stage.stop(entry.second.reel), stage.stop(entry.second.pan);
            return gone;
        });
    }

private:
    struct Angler {
        bool out = false;
        LinePhase phase = LinePhase::Flight;
        float length = 0.0f, rate = 0.0f;
        Loop reel{Sound::ReelClicks}, pan{Sound::Sizzle};
    };
    static void enter(Stage& stage, const FishingLine& l, LinePhase before) {
        const float size = std::clamp(0.35f + 0.25f * std::log1p(fishWeight(l.weight)), 0.4f, 1.3f);
        if (before == LinePhase::Flight) stage.play(Sound::Plop, l.bobber);
        else if (l.phase == LinePhase::Nibble) stage.play(Sound::Plop, l.bobber, 0.5f, 1.5f);
        else if (l.phase == LinePhase::Bite) stage.play(Sound::Plop, l.bobber, 1.5f, 0.75f), stage.play(Sound::SplashSmall, l.bobber, 0.8f, 1.2f);
        else if (l.phase == LinePhase::Fight) stage.play(size > 0.9f ? Sound::SplashBig : Sound::SplashSmall, l.fish, size);
        else if (l.phase == LinePhase::Landing) stage.play(Sound::SplashBig, l.fish, 0.7f * size, 1.2f);
    }
    std::map<uint8_t, Angler> m_people;
};

} // namespace

std::unique_ptr<SoundLayer> makeFishingLayer() { return std::make_unique<FishingLayer>(); }

} // namespace ocean
