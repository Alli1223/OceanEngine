#include "engine/audio/Soundscape.hpp"

#include "engine/items/Music.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

// Everybody who plays something. All that is in earshot goes by one clock, so a band stays together.
namespace ocean {
namespace {

constexpr std::array kVoices{Sound::Concertina, Sound::Fiddle, Sound::Whistle, Sound::HandDrum}; // as instruments()

class MusicLayer final : public SoundLayer {
public:
    void reset() override { m_playing.clear(); }
    void update(const SoundScene& scene, Stage& stage) override {
        for (auto& [id, p] : m_playing) p.heard = false;
        for (const SoundPerson& person : scene.people) {
            if (person.instrument < 0 || static_cast<size_t>(person.instrument) >= kVoices.size()) continue;
            const BoatState* boat = person.state.boat ? findBoat(scene.boats, person.state.boat) : nullptr;
            const glm::vec3 feet = boat ? boat->toWorld(person.state.position) : person.state.position;
            Playing& p = m_playing[person.id];
            const Sound sound = kVoices[static_cast<size_t>(person.instrument)];
            const double into = std::fmod(std::max(scene.time - person.since, 0.0), kTuneSeconds);
            p.into = std::fmod(p.into + static_cast<double>(scene.dt), kTuneSeconds);
            // Another tune, or the clock has jumped: begin again, at the right place
            const bool off = std::abs(std::remainder(p.into - into, kTuneSeconds)) > 0.08;
            if (p.loop.voice && (p.loop.id != sound || p.loop.variant != person.tune || off)) stage.stop(p.loop);
            if (!p.loop.voice) p.into = into;
            p.loop.id = sound, p.loop.variant = person.tune, p.loop.from = static_cast<float>(into);
            p.heard = true;
            stage.source(p.loop, feet + glm::vec3(0.0f, 1.2f, 0.0f), 1.0f);
        }
        std::erase_if(m_playing, [&](auto& entry) {
            if (!entry.second.heard) stage.stop(entry.second.loop);
            return !entry.second.heard;
        });
    }

private:
    struct Playing {
        Loop loop{Sound::Concertina};
        double into = 0.0; // seconds, by the clock of the sound card
        bool heard = false;
    };
    std::map<uint8_t, Playing> m_playing;
};

} // namespace

std::unique_ptr<SoundLayer> makeMusicLayer() { return std::make_unique<MusicLayer>(); }

} // namespace ocean
