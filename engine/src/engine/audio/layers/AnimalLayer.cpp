#include "engine/audio/Soundscape.hpp"

#include "engine/items/AnimalVoice.hpp"
#include "engine/items/Music.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>

// The animals of one's own island, and the pets: now and then one of them has something to say.
namespace ocean {
namespace {

struct VoiceOf {
    Sound sound;
    float every, by; // seconds between two, on average, for one of them alone
    float gain, pitch;
};
constexpr std::array<VoiceOf, static_cast<size_t>(AnimalVoice::Count)> kVoices{{
    {Sound::Cluck, 9.0f, 5.0f, 1.0f, 1.0f},
    {Sound::Goat, 26.0f, 14.0f, 0.9f, 1.0f},
    {Sound::Sheep, 28.0f, 15.0f, 0.9f, 1.0f},
    {Sound::Cow, 38.0f, 18.0f, 1.0f, 1.0f},
    {Sound::Meow, 34.0f, 16.0f, 0.8f, 1.0f},
    {Sound::Bark, 45.0f, 20.0f, 0.8f, 1.0f},
}};

class AnimalLayer final : public SoundLayer {
public:
    void reset() override { m_purr.voice = 0, m_purring = 0.0f; }
    void update(const SoundScene& scene, Stage& stage) override {
        const NearAnimal* purrs = nullptr;
        for (const NearAnimal& a : scene.animals) {
            const VoiceOf& v = kVoices[static_cast<size_t>(a.voice)];
            if (a.voice == AnimalVoice::Cat && a.loved) {
                if (!purrs || stage.distance(a.at) < stage.distance(purrs->at)) purrs = &a;
                continue;
            }
            if (a.voice == AnimalVoice::Dog && stage.chance(1.0f / 11.0f) && scene.time > m_howled && std::ranges::any_of(scene.people, [&](const SoundPerson& p) { return p.instrument >= 0 && stage.distance(a.at) < 30.0f && near(scene, p, a.at); })) {
                stage.play(Sound::Howl, a.at, 1.0f, v.pitch); // it sings along, or thinks so
                m_howled = scene.time + 3.0;
            } else if (m_howled > scene.time + 60.0) m_howled = 0.0;
            const float stir = a.stir * (a.loved ? 14.0f : 1.0f) * (1.0f - 0.8f * scene.night);
            if (stage.chance(stir / v.every) && scene.time > m_quiet[static_cast<size_t>(a.voice)]) {
                stage.play(v.sound, a.at, v.gain, v.pitch);
                m_quiet[static_cast<size_t>(a.voice)] = scene.time + static_cast<double>(stir > 5.0f ? 0.7f : 0.25f * v.by);
            } else if (m_quiet[static_cast<size_t>(a.voice)] > scene.time + 60.0) m_quiet[static_cast<size_t>(a.voice)] = 0.0;
        }
        if (purrs) m_at = purrs->at;
        m_purring += ((purrs ? 1.0f : 0.0f) - m_purring) * std::min(3.0f * scene.dt, 1.0f);
        stage.source(m_purr, m_at, 2.2f * m_purring);
    }

private:
    static bool near(const SoundScene& scene, const SoundPerson& p, glm::vec3 at) {
        const BoatState* boat = p.state.boat ? findBoat(scene.boats, p.state.boat) : nullptr;
        return glm::length((boat ? boat->toWorld(p.state.position) : p.state.position) - at) < kEarshot;
    }
    double m_howled = 0.0;
    std::array<double, static_cast<size_t>(AnimalVoice::Count)> m_quiet{};
    Loop m_purr{Sound::CatPurr};
    glm::vec3 m_at{0.0f};
    float m_purring = 0.0f;
};

} // namespace

std::unique_ptr<SoundLayer> makeAnimalLayer() { return std::make_unique<AnimalLayer>(); }

} // namespace ocean
