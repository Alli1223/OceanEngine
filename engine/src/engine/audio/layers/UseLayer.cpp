#include "engine/audio/Soundscape.hpp"

#include "engine/items/Uses.hpp"

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

// People at a piece of furniture (items/Uses.hpp): what they do can be heard, in time with how they
// move (characters/Motions.cpp).
namespace ocean {
namespace {

class UseLayer final : public SoundLayer {
public:
    void reset() override { m_people.clear(); }

    void update(const SoundScene& scene, Stage& stage) override {
        for (const SoundPerson& person : scene.people) {
            const PlayerState& p = person.state;
            const auto [it, fresh] = m_people.try_emplace(person.id);
            Doing& d = it->second;
            if (d.use != p.use) {
                stage.stop(d.music);
                if (!fresh && d.use) leave(stage, uses()[d.use - 1u], d);
                d = {.use = p.use, .shanty = d.shanty, .dance = d.dance, .boat = p.boat, .at = p.position};
                if (p.use && !fresh) begin(stage, uses()[p.use - 1u], d);
            }
            if (person.plays) d.shanty.id = Sound::Concertina, stage.source(d.shanty, feet(scene, p) + glm::vec3(0.0f, 1.1f, 0.0f), 1.0f);
            else stage.stop(d.shanty);
            if (person.dances) {
                const float before = std::exchange(d.dance, d.dance + scene.dt);
                if (std::floor(d.dance / 0.5f) > std::floor(before / 0.5f)) stage.play(Sound::StepWood, p.position, 0.40f, 1.1f, p.boat);
            } else d.dance = 0.0f;
            if (!p.use) continue;
            d.before = d.time;
            d.time += scene.dt;
            carryOn(scene, stage, uses()[p.use - 1u], p, d);
        }
        std::erase_if(m_people, [&](auto& entry) {
            const bool gone = std::ranges::none_of(scene.people, [&](const SoundPerson& p) { return p.id == entry.first; });
            if (gone) stage.stop(entry.second.music), stage.stop(entry.second.shanty);
            return gone;
        });
    }

private:
    struct Doing {
        uint8_t use = 0;
        float time = 0.0f, before = 0.0f; // since they began
        Loop music{}, shanty{};
        float dance = 0.0f;
        uint16_t boat = 0;
        glm::vec3 at{0.0f};
    };
    static glm::vec3 feet(const SoundScene& scene, const PlayerState& p) {
        const BoatState* boat = p.boat ? findBoat(scene.boats, p.boat) : nullptr;
        return boat ? boat->toWorld(p.position) : p.position;
    }
    static bool lies(const FurnitureUse& u) { return u.stance == Stance::Lie; }

    static void begin(Stage& stage, const FurnitureUse& u, const Doing& d) {
        const glm::vec3 seat = d.at + glm::vec3(0.0f, 0.5f, 0.0f);
        if (u.stance == Stance::Soak) stage.play(Sound::SplashBig, seat, 0.35f, 1.25f, d.boat);
        else if (u.kind == Furniture::Hammock) stage.play(Sound::RopeCreak, seat, 0.9f, 1.0f, d.boat);
        else if (lies(u)) stage.play(Sound::HullCreak, seat, 0.5f, 1.5f, d.boat);
        else if (u.stance == Stance::Sit) stage.play(Sound::Bump, seat, 0.35f, 1.3f, d.boat);
    }
    static void leave(Stage& stage, const FurnitureUse& u, const Doing& d) {
        const glm::vec3 seat = d.at + glm::vec3(0.0f, 0.5f, 0.0f);
        if (u.hands == Motion::Privy) stage.play(Sound::Flush, seat, 1.0f, u.kind == Furniture::HighTankToilet ? 0.88f : 1.0f, d.boat);
        else if (u.stance == Stance::Soak) stage.play(Sound::SplashSmall, seat, 0.7f, 0.9f, d.boat);
        else if (lies(u)) stage.play(u.kind == Furniture::Hammock ? Sound::RopeCreak : Sound::HullCreak, seat, 0.45f, 1.4f, d.boat);
    }
    static void carryOn(const SoundScene& scene, Stage& stage, const FurnitureUse& u, const PlayerState& p, Doing& d) {
        // Did the clock pass this moment of a movement that takes so long?
        const auto at = [&](float moment, float length) { return std::floor((d.time - moment) / length) > std::floor((d.before - moment) / length) && d.time >= moment; };
        const glm::vec3 ahead = p.position + glm::angleAxis(p.useYaw, glm::vec3(0.0f, 1.0f, 0.0f)) * glm::vec3(0.0f, 1.0f, 0.4f);
        const auto play = [&](Sound s, float gain = 1.0f, float pitch = 1.0f) { stage.play(s, ahead, gain, pitch, p.boat); };
        const auto world = [&](glm::vec3 q) {
            const BoatState* boat = p.boat ? findBoat(scene.boats, p.boat) : nullptr;
            return boat ? boat->toWorld(q) : q;
        };
        if (u.stance == Stance::Soak) {
            if (at(2.4f, 6.0f)) play(Sound::WaveLap, 0.7f, 1.3f);
            if (at(4.9f, 6.0f)) play(Sound::SplashSmall, 0.25f, 1.6f);
        }
        if (lies(u)) {
            if (u.kind == Furniture::Hammock && at(1.0f, 4.05f)) play(Sound::RopeCreak, 0.5f, 0.9f);
            if (at(7.0f, 4.4f)) stage.play(Sound::Snore, p.position + glm::angleAxis(p.useYaw, glm::vec3(0.0f, 1.0f, 0.0f)) * glm::vec3(0.0f, 0.15f, -1.4f), 1.0f, 0.92f + 0.05f * static_cast<float>(d.use % 4), p.boat);
        }
        switch (u.hands) {
        case Motion::PlayPiano: d.music.id = Sound::Piano, stage.source(d.music, world(ahead), 1.0f); break;
        case Motion::Dance:
            d.music.id = Sound::Gramophone, stage.source(d.music, world(useOrigin(u, p.position, p.useYaw) + glm::vec3(0.0f, 1.0f, 0.0f)), 1.0f);
            if (at(0.02f, 0.5f)) stage.play(Sound::StepWood, p.position, 0.45f, 1.1f, p.boat);
            break;
        case Motion::Pet: d.music.id = Sound::CatPurr, stage.source(d.music, world(useOrigin(u, p.position, p.useYaw) + glm::vec3(0.0f, 0.2f, 0.0f)), 1.3f); break;
        case Motion::Chess: if (at(6.5f, 9.0f)) play(Sound::Clack); break;
        case Motion::Read: if (at(6.6f, 8.0f)) play(Sound::Paper, 0.6f, 1.2f); break;
        case Motion::Eat: if (at(0.65f, 3.6f)) play(Sound::Bite); break;
        case Motion::Drink: if (at(5.6f, 7.5f)) play(Sound::Gulp); break;
        case Motion::WashFace:
            if (at(0.6f, 4.0f)) play(Sound::SplashSmall, 0.35f, 1.6f);
            if (at(1.5f, 4.0f)) play(Sound::SplashSmall, 0.25f, 1.9f);
            break;
        case Motion::Cook: if (at(0.3f, 3.0f)) play(Sound::WaveLap, 0.45f, 1.5f); break;
        case Motion::Forge: if (at(0.02f, 1.25f)) play(Sound::NailBlow, 0.9f, 1.25f); break;
        case Motion::Weave: if (at(0.05f, 1.1f)) play(Sound::Clack, 0.8f, 0.7f); break;
        case Motion::Rummage:
            if (u.kind == Furniture::Treasure && at(0.3f, 0.9f)) play(Sound::Coins, 0.5f);
            if (u.kind != Furniture::Treasure && at(0.3f, 0.9f)) play(Sound::Bump, 0.18f, 0.9f);
            break;
        default: break;
        }
    }

    std::map<uint8_t, Doing> m_people;
};

} // namespace

std::unique_ptr<SoundLayer> makeUseLayer() { return std::make_unique<UseLayer>(); }

} // namespace ocean
