#include "engine/items/ItemView.hpp"

#include "engine/multiplayer/Protocol.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {
constexpr glm::vec3 kX{1, 0, 0}, kY{0, 1, 0};
glm::quat turn(float angle, glm::vec3 axis) { return glm::angleAxis(angle, axis); }
constexpr float kFar = 220.0f, kFarIndoors = 45.0f;
// The right arm: shoulder, and how far below it the hand is (meshes/Sailors.cpp). It moves as armAngle() in mesh.glsl says.
constexpr glm::vec3 kShoulder{-0.30f, 1.02f, 0.02f};
constexpr float kArm = 0.42f;

float rightArm(Posture posture, float phase, float stride) {
    switch (posture) {
    case Posture::Stand: return std::sin(phase) * stride * 0.9f;
    case Posture::Sit: return 0.62f;
    case Posture::Sip: return glm::mix(0.95f, 1.75f, glm::smoothstep(0.75f, 1.0f, std::sin(phase * 0.5f)));
    case Posture::Broom: return 0.95f + 0.22f * std::sin(phase * 1.5f);
    case Posture::Rod: return 1.05f + 0.03f * std::sin(phase);
    default: return 1.25f;
    }
}
} // namespace

void ItemView::villagers(const AdventureState& adventure, std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time, float dt) {
    const auto island = sim.world->nearestIsland({eye.position.x, eye.position.z}, 250.0f);
    const auto life = island && island->village ? sim.colliders->life(*island) : nullptr;
    if (!life) return;
    const auto clock = static_cast<float>(std::fmod(time, 3600.0));
    for (size_t i = 0; i < life->people.size(); ++i) {
        const Villager& v = life->people[i];
        const VillagerPose p = life->pose(i, villagerTime(adventure.chats, *island, i, time), sim.clock);
        const float away = glm::length(p.position - eye.position);
        if (away > (p.indoors ? kFarIndoors : kFar)) continue;
        const Chat* chat = chatWith(adventure.chats, *island, i);
        const bool stopped = chat && time < chat->until, talking = stopped && chat->line > 0 && p.doing != Doing::Sleep;
        const bool walking = p.walking && !stopped;

        // They look at whoever talks to them or comes close, unless they are busy
        float wanted = 0.0f, nearest = talking ? 4.0f : 2.6f;
        if (!walking && !p.lying && (talking || !p.seated()))
            for (const Person& person : people) {
                const glm::vec3 d = worldPose(person.state, boats).position - p.position;
                if (std::abs(d.y) < 1.5f && glm::length(d) < nearest) nearest = glm::length(d), wanted = std::remainder(std::atan2(d.x, d.z) - p.yaw, glm::two_pi<float>());
            }
        if (p.seated()) wanted = std::clamp(wanted, -0.7f, 0.7f);
        float& turned = m_turned.try_emplace(v.seed ^ 0x5a5au, 0.0f).first->second;
        turned += std::remainder(wanted - turned, glm::two_pi<float>()) * (1.0f - std::exp(-6.0f * dt));

        const float speed = walking ? p.speed : 0.0f;
        float stride = std::min(0.16f * speed / v.size + (walking ? 0.10f : 0.0f), 0.62f);
        const float phase = std::fmod((walking ? (2.6f + 2.4f * speed / v.size) : 2.0f) * clock + 6.0f * v.tint, 40.0f * glm::pi<float>());
        Posture posture = stopped && p.walking && !p.held ? Posture::Stand : p.posture;
        if (talking && posture == Posture::Stand) posture = Posture::Gesture;
        const glm::quat q = p.lying ? turn(p.yaw, kY) * turn(-0.5f * glm::pi<float>(), kX) : turn(p.yaw + turned, kY);
        const glm::vec3 at = p.position + glm::vec3(0.0f, walking ? 0.09f * stride * std::abs(std::cos(phase)) : p.lying ? 0.012f * std::sin(0.8f * phase) : 0.006f * std::sin(phase), 0.0f);
        if (p.seated() && posture == Posture::Rod && p.doing == Doing::Fish && !p.walking) stride = -0.01f; // sits on the edge
        add(v.look, at, q, {static_cast<float>(posture) + 0.5f, stride, 1.0f + v.tint, phase}, v.size);

        if (p.lying) add(PropKind::Blanket, p.position, turn(p.yaw, kY), {0.5f, 0.0f, 1.0f, 0.0f}, v.size);

        std::optional<PropKind> held = p.held;
        const bool lantern = v.job().lantern && !p.indoors && !p.seated() && (sim.clock.paused || !held);
        const double hours = sim.clock.hoursAt(time), hour = hours - 24.0 * std::floor(hours / 24.0);
        const bool dark = hour > 18.5 || hour < 6.5;
        if (lantern && dark) held = PropKind::HandLantern;
        if (!held || p.lying) continue;
        const float angle = rightArm(posture, phase, stride);
        const glm::vec3 hand = at + q * (v.size * (kShoulder + kArm * glm::vec3(0.0f, -std::cos(angle), std::sin(angle))));
        glm::quat hold = q;
        if (*held == PropKind::Broom) hold = q * turn(0.55f + 0.18f * std::sin(phase * 1.5f), kX) * turn(-0.25f, {0, 0, 1});
        if (*held == PropKind::WateringCan) hold = q * turn(p.walking ? 0.0f : 0.35f + 0.25f * std::sin(0.8f * phase), kX);
        if (*held == PropKind::Mug) hold = q * turn(-0.75f * glm::smoothstep(1.2f, 1.75f, angle), kX);
        add(*held, hand, hold, {0.5f, 0.0f, 1.0f, phase}, v.size);
        if (*held == PropKind::HandLantern) m_lights.push_back({.position = hand - glm::vec3(0.0f, 0.22f, 0.0f), .radius = 8.0f, .color = {1.0f, 0.62f, 0.32f}, .intensity = 2.2f, .flicker = 0.25f, .seed = v.tint});
        if (*held == PropKind::WateringCan && !p.walking && std::fmod(clock + 9.0f * v.tint, 9.0f) < 5.0f) // drops
            for (int k = 0; k < 7; ++k) {
                const float age = glm::fract(clock * 1.9f + static_cast<float>(k) / 7.0f) * 0.42f;
                const glm::vec3 from = hand + hold * glm::vec3(0.02f * static_cast<float>(k % 3 - 1), -0.06f, 0.31f);
                add(PropKind::WaterDrop, from + q * glm::vec3(0.0f, 0.0f, 0.7f * age) - glm::vec3(0.0f, 4.9f * age * age, 0.0f), glm::quat(1, 0, 0, 0), {0.4f, 0.0f, 1.0f, 0.0f}, 0.045f);
            }
    }
    for (size_t yard = 0; yard < life->hens.size(); ++yard) {
        if (glm::length(life->hens[yard] - eye.position) > 90.0f) continue;
        for (int k = 0; k < VillageLife::kHensPerYard; ++k)
            if (const auto h = life->hen(yard, k, time, sim.clock)) {
                glm::vec3 p = h->position;
                p.y = sim.world->height(glm::vec2(p.x, p.z));
                add(PropKind::Hen, p + glm::vec3(0.0f, 0.05f * h->peck, 0.0f), turn(h->yaw, kY) * turn(0.95f * h->peck, kX), {0.3f + 0.2f * static_cast<float>(k), h->stride, 1.0f, 11.0f * clock + static_cast<float>(k)}, 0.92f + 0.05f * static_cast<float>(k));
            }
    }
}

} // namespace ocean
