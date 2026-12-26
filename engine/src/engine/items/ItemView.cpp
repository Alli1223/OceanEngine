#include "engine/items/ItemView.hpp"

#include "engine/multiplayer/Protocol.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {
constexpr glm::vec3 kX{1, 0, 0}, kY{0, 1, 0};
glm::quat turn(float angle, glm::vec3 axis) { return glm::angleAxis(angle, axis); }
// 0 = raised, 1 = in the ground: a slow lift and a quick thrust
float thrust(float phase) { return phase < 0.45f ? glm::smoothstep(0.15f, 0.42f, phase) : 1.0f - glm::smoothstep(0.58f, 1.0f, phase); }
} // namespace

void ItemView::add(PropKind kind, glm::vec3 position, const glm::quat& q, glm::vec4 params, float scale) {
    m_instances[static_cast<size_t>(kind)].push_back({glm::vec4(position, scale), {q.x, q.y, q.z, q.w}, params});
}

void ItemView::clear() {
    for (auto& list : m_instances) list.clear();
}

void ItemView::update(const AdventureState& adventure, std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time, float dt) {
    clear();
    const auto lean = [&](glm::vec2 p) { return glm::rotation(kY, sim.world->normal(p)); };
    for (const ItemState& item : adventure.items) {
        if (item.holder && std::ranges::any_of(people, [&](const Person& p) { return p.id == item.holder; })) continue; // drawn with them
        const BoatState* boat = item.boat ? findBoat(boats, item.boat) : nullptr;
        const glm::vec3 p = worldPosition(item, boats);
        const glm::vec2 xz{p.x, p.z};
        const glm::quat base = boat ? boat->rotation : std::abs(p.y - sim.world->height(xz)) < 0.05f ? lean(xz) : glm::quat(1, 0, 0, 0);
        add(item.spec().mesh, p, base * turn(item.yaw, kY));
    }
    for (const Hole& h : adventure.holes) add(PropKind::DugHole, h.position, lean({h.position.x, h.position.z}), {0.5f, 0.0f, 1.0f, 0.0f}, 0.4f + 0.6f * std::min(static_cast<float>(h.depth) / kDigStrokes, 1.0f));
    for (const Person& person : people) {
        const auto held = std::ranges::find(adventure.items, person.id, &ItemState::holder);
        inHands(person, held != adventure.items.end() ? &*held : nullptr, boats, eye, dt);
    }

    const auto island = sim.world->nearestIsland({eye.position.x, eye.position.z}, 250.0f);
    const auto village = island && island->village ? sim.colliders->layoutIfReady(*island) : nullptr;
    if (!village) return;
    for (const Townsperson& t : village->people) {
        float wanted = t.yaw, nearest = 6.0f;
        for (const Person& person : people) { // they look at whoever comes up to them
            const glm::vec3 d = worldPose(person.state, boats).position - t.position;
            if (glm::length(d) < nearest) nearest = glm::length(d), wanted = std::atan2(d.x, d.z);
        }
        float& yaw = m_turned.try_emplace(t.seed, t.yaw).first->second;
        yaw += std::remainder(wanted - yaw, glm::two_pi<float>()) * (1.0f - std::exp(-5.0f * dt));
        const auto phase = static_cast<float>(std::fmod(time * 2.0, 6.283185307179586));
        constexpr std::array kLooks{PropKind::SailorBeard, PropKind::SailorStraw, PropKind::SailorBandana};
        add(kLooks[t.seed / 8 % kLooks.size()], t.position + glm::vec3(0.0f, 0.006f * std::sin(phase), 0.0f), turn(yaw, kY), {0.5f, 0.0f, 0.09f, phase});
    }
}

void ItemView::inHands(const Person& person, const ItemState* held, std::span<const BoatState> boats, const Eye& eye, float dt) {
    const PlayerState& p = person.state;
    float& phase = m_dig[person.id];
    phase = p.acting && p.tool == Tool::Shovel ? std::fmod(phase + dt / kDigSeconds, 1.0f) : 0.0f;
    const float push = p.acting ? thrust(phase) : 0.0f;

    // Where the hands are: in front of the camera, or of the body
    glm::quat q;
    glm::vec3 at;
    if (person.throughTheirEyes) {
        const glm::vec3 right = glm::normalize(glm::cross(eye.forward, eye.up)), up = glm::cross(right, eye.forward);
        q = glm::quat_cast(glm::mat3(-right, up, eye.forward));
        at = eye.position;
    } else {
        const BoatState* boat = p.boat ? findBoat(boats, p.boat) : nullptr;
        q = (boat ? boat->rotation : glm::quat(1, 0, 0, 0)) * turn(p.yaw, kY);
        at = worldPose(p, boats).position;
    }
    const bool own = person.throughTheirEyes;
    if (held) {
        const float half = 0.5f * held->spec().height;
        add(held->spec().mesh, at + q * (own ? glm::vec3(0.0f, -0.56f - half, 0.74f) : glm::vec3(0.0f, 0.93f - half, 0.24f + held->spec().radius)), q * turn(glm::pi<float>(), kY));
    } else if (p.tool == Tool::Shovel && p.station < 0 && p.mode == PlayerMode::Walk) {
        if (own) add(PropKind::Shovel, at + q * glm::vec3(-0.24f, -0.36f - 0.10f * push, 0.18f + 0.22f * push), q * turn(0.18f, {0, 0, 1}) * turn(1.02f + 0.95f * push, kX), {0.5f, 0.0f, 1.0f, 0.0f}, 0.8f);
        else add(PropKind::Shovel, at + q * glm::vec3(0.0f, 1.18f - 0.16f * push, 0.20f), q * turn(2.05f + 0.55f * push, kX), {0.5f, 0.0f, 1.0f, 0.0f}, 0.95f);
    } else if (p.tool == Tool::Map && p.station < 0 && p.mode == PlayerMode::Walk && !own) { // one's own is drawn large on the screen
        add(PropKind::MapScroll, at + q * glm::vec3(0.0f, 1.02f, 0.46f), q * turn(-0.5f, kX), {0.5f, 0.0f, 1.0f, 0.0f}, 1.15f);
    }
}

} // namespace ocean
