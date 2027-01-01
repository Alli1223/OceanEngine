#include "engine/items/Item.hpp"

#include "engine/physics/SeaSurface.hpp"
#include "engine/player/Player.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {
constexpr float kGravity = 9.81f;

BodyShape shapeOf(const ItemType& type, float fall, float dt) { return {type.radius, type.height, (type.pet ? 0.34f : 0.06f) + 1.5f * std::max(fall, 0.0f) * dt}; }

void rub(glm::vec3& v, float amount) { // friction along the ground
    const float speed = glm::length(glm::vec2(v.x, v.z));
    const float left = speed > amount ? 1.0f - amount / speed : 0.0f;
    v.x *= left;
    v.z *= left;
}

// Rests on `ground`, or bounces a little.
bool settle(Body& body, float ground) {
    if (body.position.y > ground + 0.005f || body.velocity.y > 0.0f) return false;
    body.position.y = ground;
    body.velocity.y = body.velocity.y < -2.0f ? -0.22f * body.velocity.y : 0.0f;
    return true;
}
} // namespace

glm::vec3 worldPosition(const ItemState& item, std::span<const BoatState> boats) {
    const BoatState* boat = item.boat ? findBoat(boats, item.boat) : nullptr;
    return boat ? boat->toWorld(item.position) : item.position;
}

glm::vec3 wagonSpot(const PlayerState& by, const SeaSurface& sea, const WorldGenerator& world) {
    const ItemType& type = itemTypes()[by.carrying ? by.carrying - 1u : 0u];
    glm::vec3 spot = by.position + (type.wagon ? type.wagon->ahead() : 1.0f) * glm::vec3(std::sin(by.yaw), 0.0f, std::cos(by.yaw));
    if (by.boat || by.mode == PlayerMode::Climb) return spot;
    const glm::vec2 xz{spot.x, spot.z};
    if (by.mode == PlayerMode::Swim) spot.y = sea.height(xz) - type.draught; // it floats
    else if (const float ground = world.height(xz); std::abs(world.height({by.position.x, by.position.z}) - by.position.y) < 0.35f && std::abs(ground - by.position.y) < 0.9f) spot.y = ground; // not on a pier
    return spot;
}

void changeFrame(ItemState& item, uint16_t id, std::span<const BoatState> boats) {
    PlayerState p; // the same arithmetic as for people
    p.boat = item.boat;
    p.position = item.position;
    p.velocity = item.velocity;
    p.yaw = item.yaw;
    changeFrame(p, id, boats);
    item.boat = p.boat;
    item.position = p.position;
    item.velocity = p.velocity;
    item.yaw = p.yaw;
}

void stepItem(ItemState& item, const ItemEnvironment& env, float dt) {
    const ItemType& type = item.spec();
    if (const BoatState* boat = item.boat ? findBoat(env.boats, item.boat) : nullptr) {
        // Down is where the deck's own motion and gravity together point.
        glm::vec3 pull{0.0f, -kGravity, 0.0f};
        for (const BoatMotion& m : env.motions)
            if (m.boat == boat->id) {
                const glm::vec3 r = boat->rotation * item.position;
                pull -= m.acceleration + glm::cross(m.twist, r) + glm::cross(boat->spin, glm::cross(boat->spin, r));
            }
        pull = glm::conjugate(boat->rotation) * pull;
        pull.y = std::clamp(pull.y, -2.5f * kGravity, -0.35f * kGravity);
        const glm::vec2 along{pull.x, pull.z};

        Body body{item.position, item.velocity};
        const BodyShape shape = shapeOf(type, -item.velocity.y, dt);
        const std::span<const Solid> solids = boat->solids();
        const bool resting = resolveSolids(solids, shape, body) >= item.position.y - 0.02f && item.velocity.y <= 0.01f;
        const float grip = type.grip * -pull.y;
        if (resting && glm::length(glm::vec2(item.velocity.x, item.velocity.z)) < 0.06f && glm::length(along) < grip) {
            item.velocity = glm::vec3(0.0f);
            item.position = body.position;
            return;
        }
        body.velocity += pull * dt;
        if (resting) rub(body.velocity, 0.8f * grip * dt);
        body.position += body.velocity * dt;
        const float ground = resolveSolids(solids, shape, body);
        settle(body, ground);
        item.position = body.position;
        item.velocity = body.velocity;
        if (overTheSide(boat->spec(), item.position, 0.1f) || item.position.y < std::min(-3.0f, boatModel(boat->type).lowest - 0.5f)) changeFrame(item, 0, env.boats);
        return;
    }
    item.boat = 0;

    const glm::vec2 xz{item.position.x, item.position.z};
    const float bed = env.world.height(xz);
    if (item.velocity == glm::vec3(0.0f) && bed > 2.5f && item.position.y <= bed + 0.03f) return; // at rest, high and dry

    const SeaSample water = env.sea.sample(xz, 1.0f);
    const float depth = water.height - item.position.y;
    glm::vec3 v = item.velocity;
    if (depth > 0.0f) {
        const float in = std::min(depth / type.draught, 1.0f), ease = 1.0f - std::exp(-(1.0f + 5.0f * in) * dt);
        v.y += ((depth - type.draught) * 5.0f + water.velocity.y - v.y) * (1.0f - std::exp(-8.0f * in * dt));
        v.x += (0.7f * water.velocity.x - v.x) * ease * 0.5f;
        v.z += (0.7f * water.velocity.z - v.z) * ease * 0.5f;
        if (depth < type.draught) v.y -= kGravity * (1.0f - in) * dt;
    } else {
        v.y -= kGravity * dt;
    }
    Body body{item.position + v * dt, v};
    const BodyShape shape = shapeOf(type, -v.y, dt);
    thread_local std::vector<Solid> solids;
    solids.clear();
    env.colliders.gather({body.position.x, body.position.z}, type.radius + 0.3f, solids);
    float ground = std::max(resolveSolids(solids, shape, body), env.world.height({body.position.x, body.position.z}));

    uint16_t aboard = 0;
    for (const BoatState& boat : env.boats) {
        if (boat.awash() || glm::length(boat.position - body.position) > boatModel(boat.type).halfLength + 3.0f) continue;
        Body local{boat.toLocal(body.position), glm::conjugate(boat.rotation) * (body.velocity - boat.velocityAt(body.position))};
        const glm::vec3 before = local.position;
        const float deck = resolveSolids(boat.solids(), shape, local);
        if (local.position != before) {
            body.position = boat.toWorld(local.position);
            body.velocity = boat.rotation * local.velocity + boat.velocityAt(body.position);
        }
        if (!overTheSide(boat.spec(), local.position, 0.0f) && deck > -100.0f && local.position.y > deck - 0.3f && local.position.y < 24.0f) aboard = boat.id;
    }
    if (settle(body, ground)) rub(body.velocity, (depth > 0.0f ? 2.5f : 6.0f) * dt);
    if (glm::length(body.velocity) < 0.03f && depth <= 0.0f && body.position.y <= ground + 0.001f) body.velocity = glm::vec3(0.0f);
    item.position = body.position;
    item.velocity = body.velocity;
    if (aboard) changeFrame(item, aboard, env.boats);
}

void separateItems(std::span<ItemState> items) {
    for (size_t i = 0; i < items.size(); ++i)
        for (size_t k = i + 1; k < items.size(); ++k) {
            ItemState &a = items[i], &b = items[k];
            if (a.holder || b.holder || a.boat != b.boat) continue;
            const float room = a.spec().radius + b.spec().radius;
            glm::vec2 d{b.position.x - a.position.x, b.position.z - a.position.z};
            const float distance = glm::length(d);
            if (distance >= room || a.position.y > b.position.y + b.spec().height || b.position.y > a.position.y + a.spec().height) continue;
            d = distance > 1e-3f ? d / distance : glm::vec2(1.0f, 0.0f);
            const glm::vec2 push = d * std::min(0.5f * (room - distance), 0.03f);
            a.position -= glm::vec3(push.x, 0.0f, push.y);
            b.position += glm::vec3(push.x, 0.0f, push.y);
            // The faster one hands on its speed
            const float closing = glm::dot(glm::vec2(a.velocity.x - b.velocity.x, a.velocity.z - b.velocity.z), d);
            if (closing > 0.0f) {
                const glm::vec3 change = 0.6f * closing * glm::vec3(d.x, 0.0f, d.y);
                a.velocity -= change;
                b.velocity += change;
            }
        }
}

void letGo(ItemState& item, glm::vec3 from, glm::vec3 to, const ItemEnvironment& env) {
    const ItemType& type = item.spec();
    const BoatState* boat = item.boat ? findBoat(env.boats, item.boat) : nullptr;
    std::vector<Solid> solids;
    if (!boat) env.colliders.gather({from.x, from.z}, 2.0f, solids);
    const std::span<const Solid> around = boat ? boat->solids() : solids;
    Body body{from, {}};
    constexpr int kSteps = 6;
    for (int i = 0; i < kSteps; ++i) {
        body.position += (to - from) / static_cast<float>(kSteps);
        const float ground = resolveSolids(around, {type.radius, type.height, 0.1f}, body);
        body.position.y = std::max(body.position.y, ground);
        if (!boat) body.position.y = std::max(body.position.y, env.world.height({body.position.x, body.position.z}));
    }
    item.position = body.position;
}

ItemState interpolateItems(const ItemState& a, const ItemState& b, float t, std::span<const BoatState> boats) {
    ItemState from = a, out = b;
    changeFrame(from, b.boat, boats);
    if (glm::length(from.position - b.position) > 4.0f) return b;
    out.position = glm::mix(from.position, b.position, t);
    out.velocity = glm::mix(from.velocity, b.velocity, t);
    out.yaw = from.yaw + std::remainder(b.yaw - from.yaw, 6.2831853f) * t;
    return out;
}

} // namespace ocean
