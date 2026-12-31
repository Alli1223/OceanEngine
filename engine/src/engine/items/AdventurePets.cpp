#include "engine/items/Adventure.hpp"
#include "engine/items/Pet.hpp"
#include "engine/homestead/Settler.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

// Cats and dogs: whom they run after, and how they get there.
namespace ocean {

namespace {
glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
constexpr float kHeel = 1.5f;        // metres at which they stop behind somebody
constexpr float kLosesSight = 16.0f; // further than that they are just there again, a moment later
constexpr float kLeads = 5.5f;       // how far ahead a dog runs that has smelled treasure
bool isPlayer(uint8_t id) { return id && !isHand(id) && !isSettler(id); }
} // namespace

std::optional<glm::vec2> sniffedOut(const ItemState& pet, std::span<const Hunt> hunts) {
    if (!pet.spec().pet || !pet.spec().pet->dog || pet.boat || pet.holder) return std::nullopt;
    std::optional<glm::vec2> best;
    float least = kSniffs;
    for (const Hunt& h : hunts)
        if (const float d = glm::length(h.spot - flat(pet.position)); d < least) least = d, best = h.spot;
    return best;
}

bool Adventure::petOrder(uint8_t id, PlayerState& p, Order what, uint16_t which, std::span<const BoatState> boats) {
    if (what != Order::StrokePet && what != Order::CallPet) return false;
    const auto pet = std::ranges::find(m_state.items, which, &ItemState::id);
    if (pet == m_state.items.end() || !pet->spec().pet || pet->holder || p.station >= 0 || glm::length(worldPosition(*pet, boats) - worldPose(p, boats).position) > kItemReach + 2.0f) return true;
    if (what == Order::StrokePet) tell(EventKind::PetStroked, id, pet->id);
    else {
        pet->follows = pet->follows == id ? uint8_t{0} : id;
        tell(pet->follows ? EventKind::PetComes : EventKind::PetStays, id, pet->id);
    }
    return true;
}

void Adventure::walkPet(ItemState& pet, std::span<const Person> people, std::span<const BoatState> boats, const ItemEnvironment& env, float dt) {
    const PetType& type = *pet.spec().pet;
    Trotting& t = m_pets[pet.id];
    const bool lost = pet.boat && !findBoat(boats, pet.boat); // that ship has sailed
    const bool swims = !pet.boat && env.sea.height(flat(pet.position)) > pet.position.y + 0.05f && env.world.height(flat(pet.position)) < pet.position.y - 0.3f;
    auto owner = std::ranges::find(people, pet.follows, &Person::id);
    if (owner == people.end()) pet.follows = 0;
    if (!pet.follows && (lost || swims)) { // somebody has to look after it
        const glm::vec3 here = worldPosition(pet, boats);
        float least = lost ? 1e9f : 120.0f;
        for (auto it = people.begin(); it != people.end(); ++it)
            if (const float d = glm::length(worldPose(*it->state, boats).position - here); isPlayer(it->id) && d < least) least = d, owner = it, pet.follows = it->id;
    }
    if (!pet.follows) return void(t = {});
    const PlayerState& who = *owner->state;
    const glm::vec3 to = lost ? glm::vec3(1e6f) : who.boat == pet.boat ? who.position - pet.position : worldPose(who, boats).position - worldPosition(pet, boats);
    const float far = glm::length(flat(to));
    const bool apart = lost || who.boat != pet.boat || far > kLosesSight || std::abs(to.y) > 2.6f;
    t.behind = apart || t.stuck > 2.4f ? t.behind + dt : 0.0f;
    if (t.behind > 0.9f && who.mode == PlayerMode::Walk && who.grounded) { // there it is again: nobody saw how it got up the ladder
        pet.boat = who.boat, pet.velocity = glm::vec3(0.0f), pet.yaw = who.yaw;
        const glm::vec3 from = who.position + glm::vec3(0.0f, 0.25f, 0.0f);
        letGo(pet, from, from - 0.85f * glm::vec3(std::sin(who.yaw + 0.5f), 0.0f, std::cos(who.yaw + 0.5f)), env);
        t = {};
        return;
    }
    if (apart) return; // it waits
    glm::vec2 goal = flat(who.position);
    float heel = kHeel;
    if (const auto spot = sniffedOut(pet, m_state.hunts)) // this way!
        if (const glm::vec2 on = *spot - goal; glm::length(goal - flat(pet.position)) < 11.0f) goal += on * std::min(1.0f, kLeads / std::max(glm::length(on), 0.01f)), heel = 0.35f;
    const glm::vec2 way = goal - flat(pet.position);
    const float left = glm::length(way);
    t.runs = left > (t.runs ? heel : heel + 0.7f);
    if (!t.runs) return void(t.stuck = 0.0f);
    const glm::vec2 dir = way / left;
    const float speed = std::clamp(2.4f * (left - 0.8f * heel) + 0.6f, 0.8f, type.speed);
    // Is it getting anywhere?
    const float made = glm::length(flat(pet.position) - t.at) / std::max(dt, 1e-3f);
    t.stuck = made < 0.3f * speed ? t.stuck + dt : std::max(t.stuck - 2.0f * dt, 0.0f);
    t.at = flat(pet.position);
    if ((t.hop -= dt) < 0.0f && t.stuck > 0.25f) pet.velocity.y = 3.6f, t.hop = 0.7f; // over it, then
    pet.velocity.x = dir.x * speed, pet.velocity.z = dir.y * speed;
    pet.yaw += std::clamp(std::remainder(std::atan2(dir.x, dir.y) - pet.yaw, 6.2831853f), -9.0f * dt, 9.0f * dt);
}

} // namespace ocean
