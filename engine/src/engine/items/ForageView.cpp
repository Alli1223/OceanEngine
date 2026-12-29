#include "engine/items/ItemView.hpp"

#include "engine/multiplayer/Protocol.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cmath>

// What is there to be gathered, and the bees.
namespace ocean {

void ItemView::forage(const AdventureState& adventure, std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time) {
    constexpr float kSeen = 55.0f, kBeesSeen = 22.0f;
    const glm::vec2 here{eye.position.x, eye.position.z};
    std::vector<FindSpot> spots;
    if (sim.world->nearestIsland(here, kSeen)) sim.forage->near(sim, here, kSeen, spots);
    const auto clock = static_cast<float>(std::fmod(time, 3600.0));
    const auto bee = [&](glm::vec3 about, float reach, float speed, uint32_t seed) { // round and round, never twice the same way
        const auto r = [&](uint32_t k) { return static_cast<float>(hashCombine(seed, k) % 1000u) / 1000.0f; };
        const auto at = [&](float t) {
            const float a = glm::two_pi<float>() * r(1) + t * speed * (0.7f + 0.6f * r(2)) * (r(3) < 0.5f ? 1.0f : -1.0f), out = reach * (0.55f + 0.45f * std::sin(1.7f * t + 6.0f * r(4)));
            return about + glm::vec3(out * std::cos(a), 0.45f * reach * std::sin(2.3f * t + 6.0f * r(5)), out * std::sin(a));
        };
        const glm::vec3 p = at(clock), way = at(clock + 0.03f) - p;
        const auto k = static_cast<size_t>(PropKind::Bee);
        add(PropKind::Bee, p, glm::length(way) > 1e-5f ? glm::rotation(glm::vec3(0, 0, 1), glm::normalize(way)) : glm::quat(1, 0, 0, 0), {r(6), 1.0f, 1.0f, std::fmod(clock * 95.0f + 6.0f * r(7), glm::two_pi<float>())}, 1.3f);
        m_casters[k] = 0;
    };
    m_hive.reset();
    for (const FindSpot& s : spots) {
        const bool gone = !present(sim, s);
        const float far = glm::length(s.position - eye.position);
        if (s.hive && far < kBeesSeen && !beesAsleep(sim, here)) {
            if (!m_hive || far < glm::length(*m_hive - eye.position)) m_hive = s.position;
            for (uint32_t i = 0; i < 6; ++i) bee(s.position + glm::vec3(0.0f, 0.25f, 0.0f), 0.55f, 2.2f, hashCombine(s.key, i));
        }
        if (gone) continue;
        const FindType& type = findType(s.kind);
        if (type.wild() || s.pool) {
            const FindNow now = findNow(sim, s, time);
            const bool jelly = s.kind == FindKind::MoonJelly;
            const float beat = type.habit == Habit::Dart ? 70.0f : type.habit == Habit::Drift ? 55.0f : 17.0f, phase = 0.01f * static_cast<float>(s.key % 628u);
            const glm::vec4 params{0.5f + (s.pool ? kInPool : 0.0f), type.habit == Habit::Dart ? 0.45f : type.habit == Habit::Swim ? now.effort : 1.05f, s.kind == FindKind::Firefly ? 1.0f : 0.0f, std::fmod(clock * (type.habit == Habit::Swim ? 6.0f + 14.0f * now.effort : beat) + phase, glm::two_pi<float>())};
            const float scale = s.scale * (s.pool ? 1.0f : 1.3f) * (jelly ? 1.0f + 0.07f * std::sin(2.2f * clock + phase) : 1.0f);
            add(findMesh(s.kind), now.position, now.rotation, params, scale);
            if ((s.kind == FindKind::Firefly || jelly || s.kind == FindKind::EmberMoth) && far < 40.0f)
                m_lights.push_back({.position = now.position + glm::vec3(0.0f, 0.1f, 0.0f), .radius = jelly ? 1.8f : 2.6f, .color = jelly ? glm::vec3(0.45f, 0.65f, 1.0f) : s.kind == FindKind::Firefly ? glm::vec3(0.75f, 1.0f, 0.25f) : glm::vec3(1.0f, 0.42f, 0.10f), .intensity = jelly ? 0.8f : 0.9f, .flicker = 0.1f, .seed = phase});
            else if (type.hours == UpAt::Night && !s.pool && far < 30.0f) // or nobody would ever see it
                m_lights.push_back({.position = now.position + glm::vec3(0.0f, 0.35f, 0.0f), .radius = 1.7f, .color = {0.62f, 0.72f, 1.0f}, .intensity = 0.32f, .flicker = 0.0f, .seed = phase});
            continue;
        }
        const glm::quat lean = s.hive ? glm::quat(1, 0, 0, 0) : glm::rotation(glm::vec3(0, 1, 0), glm::normalize(glm::mix(glm::vec3(0, 1, 0), sim.world->normal({s.position.x, s.position.z}), 0.7f)));
        add(findMesh(s.kind), s.position, lean * glm::angleAxis(s.yaw, glm::vec3(0, 1, 0)), {0.5f, 0.0f, 1.0f, 0.0f}, (s.hive ? 0.8f : 1.35f) * s.scale);
    }
    // Now and then one catches the light, or nobody would find them in the shade of the woods
    m_casters[static_cast<size_t>(PropKind::Glint)] = 0;
    for (const FindSpot& s : spots) {
        const glm::vec3 to = eye.position - s.position;
        if (glm::length(to) > 32.0f || !present(sim, s) || findType(s.kind).habit == Habit::Swim) continue;
        const float phase = std::fmod(clock + 0.01f * static_cast<float>(s.key % 997u), 3.6f) / 0.9f;
        if (phase >= 1.0f) continue;
        const float size = std::sin(glm::pi<float>() * phase) * std::clamp(glm::length(to) / 9.0f, 0.55f, 2.2f);
        const glm::quat facing = glm::angleAxis(std::atan2(to.x, to.z), glm::vec3(0, 1, 0)) * glm::angleAxis(-std::atan2(to.y, std::hypot(to.x, to.z)), glm::vec3(1, 0, 0)) * glm::angleAxis(0.6f * phase, glm::vec3(0, 0, 1));
        add(PropKind::Glint, findNow(sim, s, time).position + glm::vec3(0.0f, 1.1f * findType(s.kind).size + 0.06f, 0.0f) + 0.15f * glm::normalize(to), facing, {0.5f, 0.0f, 1.0f, 0.0f}, size);
    }
    for (const Swarm& swarm : adventure.swarms) {
        const auto who = std::ranges::find(people, swarm.player, &Person::id);
        if (who == people.end()) continue;
        for (uint32_t i = 0; i < 18; ++i) bee(worldPose(who->state, boats).position + glm::vec3(0.0f, 1.45f, 0.0f), 0.95f, 5.0f, hashCombine(swarm.player * 77u, i));
    }
}

} // namespace ocean
