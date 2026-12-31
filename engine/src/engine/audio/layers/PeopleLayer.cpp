#include "engine/audio/Soundscape.hpp"

#include "engine/characters/Motions.hpp"
#include "engine/combat/Weapons.hpp"
#include "engine/items/ItemType.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>

// People: footsteps on whatever is under them, jumping, bumping into things, swimming and climbing.
namespace ocean {
namespace {

class PeopleLayer final : public SoundLayer {
public:
    void reset() override { m_walkers.clear(); }

    void update(const SoundScene& scene, Stage& stage) override {
        for (const SoundPerson& person : scene.people) {
            const PlayerState& p = person.state;
            const auto [it, fresh] = m_walkers.try_emplace(person.id);
            Walker& w = it->second;
            const glm::vec3 feet = worldPose(p, scene.boats).position;
            if (stage.distance(feet) < 60.0f && !fresh) {
                const float gain = person.self ? 0.85f : 1.0f; // one's own steps are nothing new
                move(scene, stage, p, w, feet, gain);
                handle(stage, p, w.before, p.boat ? p.position : feet, gain);
            }
            w.before = p;
        }
        std::erase_if(m_walkers, [&](const auto& entry) { return std::ranges::none_of(scene.people, [&](const SoundPerson& p) { return p.id == entry.first; }); });
    }

private:
    struct Walker {
        PlayerState before;
        float phase = 0.0f, airborne = 0.0f, falling = 0.0f, climbed = 0.0f, sinceBump = 1.0f, held = 0.0f;
    };

    static Sound under(const SoundScene& scene, const PlayerState& p, glm::vec3 feet) {
        if (p.boat) return Sound::StepWood;
        const glm::vec2 xz{feet.x, feet.z};
        const float ground = scene.world.height(xz);
        if (feet.y > ground + 0.12f) { // on something built: a pier, a floor, a rock
            std::vector<Solid> solids;
            scene.colliders.gather(xz, 0.3f, solids);
            for (const Solid& s : solids)
                if (std::abs(s.top() - feet.y) < 0.15f && std::min(s.half.x, s.half.z) < 0.6f && s.half.y > 0.6f) return Sound::StepStone;
            return Sound::StepWood;
        }
        if (scene.sea.height(xz) > feet.y + 0.07f && ground < 1.2f) return Sound::StepWater;
        if (ground < 1.7f) return Sound::StepSand;
        const auto island = scene.world.nearestIsland(xz, 400.0f);
        if (!island) return Sound::StepSand;
        if (scene.world.type(*island).snow) return Sound::StepSand; // it crunches the same
        if (island->village && (glm::length(xz - island->square) < 11.0f || (island->town().paved && island->streetDistance(xz) < 0.0f))) return Sound::StepStone;
        return scene.world.normal(xz).y < 0.72f || scene.world.groundCover(*island, xz) < 0.4f ? Sound::StepStone : Sound::StepGrass;
    }

    void step(const SoundScene& scene, Stage& stage, const PlayerState& p, glm::vec3 feet, float gain) {
        stage.play(under(scene, p, feet), p.boat ? p.position : feet, gain, 1.0f, p.boat);
    }

    void move(const SoundScene& scene, Stage& stage, const PlayerState& p, Walker& w, glm::vec3 feet, float gain) {
        const PlayerState& old = w.before;
        const float speed = glm::length(glm::vec2(p.velocity.x, p.velocity.z)), before = glm::length(glm::vec2(old.velocity.x, old.velocity.z));
        const bool same = old.boat == p.boat;
        w.sinceBump += scene.dt;
        const glm::vec3 at = p.boat ? p.position : feet;

        if (p.air < old.air) { // under water
            if (std::fmod(w.held, 3.4f) < 0.5f && std::fmod(w.held + scene.dt, 3.4f) >= 0.5f) stage.play(Sound::Bubbles, feet + glm::vec3(0.0f, kEyeHeight, 0.0f), gain);
            w.held += scene.dt;
        } else if (p.air > old.air) {
            if (w.held > 5.0f) stage.play(Sound::Gasp, at + glm::vec3(0.0f, kEyeHeight, 0.0f), gain * (p.air < 12.0f ? 1.25f : 0.8f));
            w.held = 0.0f;
        }
        if (p.mode == PlayerMode::Swim) {
            if (old.mode != PlayerMode::Swim) stage.play(w.falling > 3.0f ? Sound::SplashBig : Sound::SplashSmall, feet + glm::vec3(0.0f, 1.3f, 0.0f), std::clamp(0.35f + 0.12f * w.falling, 0.4f, 1.1f));
            w.phase += (1.1f + 0.75f * speed) * scene.dt;
            if (w.phase > glm::pi<float>()) {
                w.phase = 0.0f;
                stage.play(speed > 0.7f ? Sound::Swim : Sound::WaveLap, feet + glm::vec3(0.0f, 1.3f, 0.0f), gain * (p.under ? 0.35f : speed > 0.7f ? 0.9f : 0.6f));
            }
            w.falling = 0.0f;
            return;
        }
        if (p.mode == PlayerMode::Climb) {
            if (same) w.climbed += std::abs(p.position.y - old.position.y);
            if (w.climbed > 0.42f) w.climbed = 0.0f, stage.play(Sound::Ladder, at + glm::vec3(0.0f, 0.8f, 0.0f), gain, 1.0f, p.boat);
            w.falling = 0.0f;
            return;
        }
        if (!p.grounded) {
            w.airborne += scene.dt;
            w.falling = std::max(-p.velocity.y, 0.0f);
            if (old.grounded && p.velocity.y > 2.0f) step(scene, stage, p, feet, 0.8f * gain); // pushes off
            return;
        }
        if (w.airborne > 0.12f && w.falling > 1.8f) {
            const float hard = std::clamp((w.falling - 1.0f) / 7.0f, 0.15f, 1.2f);
            const Sound ground = under(scene, p, feet);
            if (ground == Sound::StepWater) stage.play(Sound::SplashSmall, feet, 0.4f + 0.6f * hard);
            else if (ground != Sound::StepSand) stage.play(Sound::Land, at, hard * gain, ground == Sound::StepWood ? 1.0f : 0.85f, p.boat);
            stage.play(ground, at, gain * (0.7f + 0.5f * hard), 0.94f, p.boat);
            w.phase = 0.0f;
        }
        w.airborne = w.falling = 0.0f;
        if (p.station >= 0) {
            if (old.station < 0) stage.play(Sound::Bump, at + glm::vec3(0.0f, 1.0f, 0.0f), 0.3f * gain, 1.25f, p.boat); // hands on the wheel
            return;
        }
        // Stopped dead: walked into something. Letting go of the keys is gentler than this.
        if (same && old.grounded && before > 2.4f && speed < 0.38f * before && w.sinceBump > 0.6f) {
            w.sinceBump = 0.0f;
            stage.play(Sound::Bump, at + glm::vec3(0.0f, 0.9f, 0.0f), gain * std::clamp(before / 5.0f, 0.4f, 1.1f), 1.0f, p.boat);
        }
        if (speed < 0.35f) {
            w.phase = 2.4f; // the first step comes soon after setting off
            return;
        }
        w.phase += glm::pi<float>() * stepsPerSecond(speed) * scene.dt; // in step with the legs
        if (w.phase > glm::pi<float>()) {
            w.phase -= glm::pi<float>();
            step(scene, stage, p, feet, gain * std::clamp(0.55f + 0.1f * speed, 0.5f, 1.15f));
        }
    }

    // With a weapon in the hands. What it fires is heard in ShotLayer.cpp
    static void handle(Stage& stage, const PlayerState& p, const PlayerState& old, glm::vec3 feet, float gain) {
        if (p.tool != Tool::Weapon) return;
        const WeaponType& type = weapons()[p.weapon];
        const glm::vec3 at = feet + glm::vec3(0.0f, 1.2f, 0.0f);
        const bool began = p.handling != old.handling || p.ready < old.ready;
        if (began && p.handling == Handling::Raising && type.kind == WeaponKind::Blade) stage.play(Sound::BladeDrawn, at, gain, 1.0f, p.boat);
        if (began && p.handling == Handling::Drawing) stage.play(Sound::BowDraw, at, gain, 1.0f, p.boat);
        if (p.handling == Handling::Swinging && p.ready >= 0.16f && (old.handling != Handling::Swinging || old.ready < 0.16f || old.ready > p.ready)) stage.play(Sound::BladeSwing, at, gain, 0.62f / std::sqrt(std::max(type.length, 0.3f) * std::max(type.stats.ready, 0.2f)), p.boat);
        if (p.handling == Handling::Loading)
            for (const float when : {0.25f, 0.55f, 0.75f, 0.93f})
                if (old.handling == Handling::Loading && old.ready < when && p.ready >= when) stage.play(Sound::GunLoad, at, gain, when > 0.9f ? 1.5f : 1.0f, p.boat);
    }

    std::map<uint8_t, Walker> m_walkers;
};

} // namespace

std::unique_ptr<SoundLayer> makePeopleLayer() { return std::make_unique<PeopleLayer>(); }

} // namespace ocean
