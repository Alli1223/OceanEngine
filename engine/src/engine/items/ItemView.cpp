#include "engine/items/ItemView.hpp"

#include "engine/items/Fittings.hpp"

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
    m_casters.fill(~size_t{0});
    m_lights.clear();
}

void ItemView::shine(const ItemType& type, glm::vec3 p, const glm::quat& q, bool indoors, float seed) {
    if (!type.furniture()) return;
    const Furniture kind = kPieces[static_cast<size_t>(type.piece)].kind;
    if (const auto l = furnitureLight(kind))
        m_lights.push_back({.position = p + q * (l->at - glm::vec3(0.0f, furnitureLift(kind), 0.0f)), .radius = l->radius, .color = l->color, .intensity = l->intensity, .flicker = l->flicker, .seed = seed, .dayFactor = indoors ? l->dayFactor : 0.4f, .indoor = indoors ? 1.0f : 0.0f});
}

void ItemView::furnish(std::span<const FittedBoat> ships, std::span<const BoatState> boats, const Eye& eye, const std::optional<Preview>& held) {
    struct Placed {
        PropKind kind;
        glm::vec3 position;
        glm::quat rotation;
        bool open;
    };
    std::vector<Placed> all;
    auto put = [&](const ItemType& type, const BoatState& boat, glm::vec3 at, float yaw, float seed) {
        const auto inRoom = [&](const Room& r) { return at.z > r.zMin && at.z < r.zMax && at.y > r.yMin - 0.1f && at.y < r.yMax; };
        const bool open = std::ranges::none_of(boat.spec().rooms, inRoom);
        const glm::vec3 p = boat.toWorld(at);
        const glm::quat q = boat.rotation * turn(yaw, kY);
        const bool cute = boat.spec().id.ends_with("80s");
        all.push_back({type.look(cute ? ShipStyle::Cute80s : ShipStyle::Wooden), p, q, open});
        shine(type, p, q, !open, seed);
    };
    for (const FittedBoat& ship : ships) {
        const BoatState* boat = findBoat(boats, ship.boat);
        if (!boat || glm::length(boat->position - eye.position) > 90.0f) continue;
        for (const Fitting& f : ship.fittings) put(f.spec(), *boat, f.position, f.yaw, static_cast<float>(f.id));
    }
    if (held)
        if (const BoatState* boat = findBoat(boats, held->boat)) put(*held->type, *boat, held->where.position, held->where.yaw, 0.5f);
    // Out in the open first: only that needs to be drawn into the shadow maps.
    std::ranges::stable_partition(all, &Placed::open);
    for (const Placed& p : all) {
        const auto k = static_cast<size_t>(p.kind);
        if (!p.open && m_casters[k] == ~size_t{0}) m_casters[k] = m_instances[k].size();
        add(p.kind, p.position, p.rotation);
    }
}

void ItemView::show(uint8_t type, const Eye& eye, double time) {
    const ItemType& t = itemTypes()[type];
    const glm::vec3 size = t.extent();
    const float reach = std::max({std::hypot(size.x, size.z), 0.5f * size.y, 0.12f});
    const glm::vec3 right = glm::normalize(glm::cross(eye.forward, eye.up)), up = glm::cross(right, eye.forward);
    const float scale = 0.42f / reach; // everything fills the same space, close enough that nothing gets in the way
    const glm::vec3 middle = eye.position + 1.35f * eye.forward + 0.50f * right;
    const float lift = t.mount() == Mount::Floor ? -0.5f : t.mount() == Mount::Ceiling ? 0.5f : 0.0f;
    const float angle = (t.mount() == Mount::Wall ? 0.5f : 0.95f) * static_cast<float>(std::sin(time * 0.8)); // there is nothing to see at the back
    const glm::quat q = glm::quat_cast(glm::mat3(-right, up, eye.forward)) * turn(-0.22f, kX) * turn(glm::pi<float>() + angle, kY);
    const PropKind kind = t.look(ShipStyle::Wooden);
    m_casters[static_cast<size_t>(kind)] = 0;
    add(kind, middle + up * (lift * size.y * scale), q, {0.5f, 0.0f, 1.0f, 0.0f}, scale);
    m_lights.push_back({.position = eye.position + 0.3f * up + 0.1f * right, .radius = 3.2f, .color = {1.0f, 0.86f, 0.70f}, .intensity = 0.22f, .seed = 1.0f, .dayFactor = 6.0f, .indoor = 1.0f});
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
        add(item.spec().look(ShipStyle::Wooden), p + glm::vec3(0.0f, item.spec().mount() == Mount::Wall ? 0.5f * item.spec().extent().y : item.spec().mount() == Mount::Ceiling ? item.spec().extent().y : 0.0f, 0.0f), base * turn(item.yaw, kY));
        shine(item.spec(), p, base, false, static_cast<float>(item.id));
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
    if (held && held->spec().furniture()) {
        const ItemType& type = held->spec();
        if (person.placing) return; // shown where it would go
        const glm::vec3 size = type.extent();
        const float scale = std::min(1.0f, 0.42f / std::max({size.x, size.z, 0.5f * size.y})); // nobody could see past a piano
        const float middle = type.mount() == Mount::Floor ? 0.5f * size.y : type.mount() == Mount::Ceiling ? -0.5f * size.y : 0.0f;
        const glm::vec3 hands = at + q * (own ? glm::vec3(0.0f, -0.78f - scale * middle, 0.95f) : glm::vec3(0.0f, 1.05f - scale * middle, 0.30f + scale * size.z));
        add(type.look(ShipStyle::Wooden), hands, q * turn(glm::pi<float>(), kY), {0.5f, 0.0f, 1.0f, 0.0f}, scale);
        shine(type, hands, q, false, 0.5f);
    } else if (held) {
        if (person.placing) return;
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
