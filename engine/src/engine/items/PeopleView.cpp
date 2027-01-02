#include "engine/items/PeopleView.hpp"

#include "engine/boats/Tender.hpp"
#include "engine/combat/Weapons.hpp"
#include "engine/items/Adventure.hpp"
#include "engine/items/Uses.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/world/WorldGenerator.hpp"
#include "engine/world/WorldColliders.hpp"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

using glm::vec3;

namespace {

constexpr vec3 kX{1, 0, 0}, kY{0, 1, 0}, kZ{0, 0, 1};
glm::quat turn(float angle, vec3 axis) { return glm::angleAxis(angle, axis); }

const PartSpec* partOf(const BoatType& type, PartMotion motion) {
    const auto it = std::ranges::find(type.parts, motion, &PartSpec::motion);
    return it != type.parts.end() ? &*it : nullptr;
}

// With a weapon: the motion follows what the hands are doing, and whoever aims points where they look.
void holdWeapon(Act& act, const PlayerState& p, float size) {
    const WeaponType& type = weapons()[p.weapon];
    const HoldStyle& style = holdStyle(type.hold);
    act.hands = p.aiming && type.kind != WeaponKind::Bow ? style.aim : style.rest;
    const auto follow = [&](Motion m) { act.hands = m, act.handsTime = p.ready * clip(m).length; };
    switch (p.handling) {
    case Handling::Swinging: follow(style.swings[static_cast<size_t>(p.salvo + 255 - (p.ready >= kSwingMeets ? 1 : 0)) % 255 % style.swings.size()]); break;
    case Handling::Loading: follow(style.load); break;
    case Handling::Drawing: follow(style.aim); break;
    case Handling::Recoil: follow(style.fire); break;
    default: break;
    }
    const bool points = type.kind != WeaponKind::Blade && (act.hands == style.aim || (act.hands == style.fire && p.ready < 0.6f));
    const bool still = glm::length(glm::vec2(p.velocity.x, p.velocity.z)) < 0.3f;
    act.rooted = still && (points || p.aiming || p.handling == Handling::Swinging);
    if (!points) return;
    // Both hands swing up and down about the shoulders with the eyes
    const glm::quat look = act.frame * turn(p.yaw, kY) * turn(-p.pitch, kX);
    const vec3 shoulders = act.position + act.frame * vec3(0.0f, 1.40f * size, 0.0f);
    const Controls pose = sample(clip(act.hands), act.handsTime.value_or(0.0f));
    for (const BodySide side : kBothSides) {
        if (type.hold == WeaponHold::Pistol && side == BodySide::Left) continue;
        const vec3 hand = pose.arm(side).hand;
        act.hold[static_cast<size_t>(side)] = shoulders + look * (size * vec3(sign(side) * hand.x, hand.y - 1.40f, hand.z));
    }
}

// Hands on the spokes: each keeps to the one nearest to where it is comfortable, and takes the next as the wheel turns
void holdWheel(Act& act, const BoatState& boat, const PartSpec& wheel) {
    constexpr float kSpoke = glm::two_pi<float>() / 10.0f; // meshShipWheel
    const float turned = boat.wheel * 7.0f + 0.25f * glm::two_pi<float>();
    for (const BodySide side : kBothSides) {
        const float easy = side == BodySide::Left ? 0.18f : glm::pi<float>() - 0.18f;
        const float a = easy + std::remainder(turned - easy, kSpoke);
        act.hold[static_cast<size_t>(side)] = boat.toWorld(wheel.pivot + turn(wheel.yaw, kY) * (wheel.scale * 0.55f * vec3(std::cos(a), std::sin(a), 0.0f)));
    }
}
void holdPump(Act& act, const BoatState& boat, const PartSpec& handle) {
    const glm::quat q = turn(handle.yaw, kY) * turn(0.38f * std::sin(boat.pump), kX);
    for (const BodySide side : kBothSides) act.hold[static_cast<size_t>(side)] = boat.toWorld(handle.pivot + q * (handle.scale * vec3(sign(side) * 0.11f, 0.0f, -0.55f)));
}

} // namespace

void PeopleView::begin() {
    for (auto& [key, p] : m_people) p.seen = false;
}
void PeopleView::end() {
    std::erase_if(m_people, [](const auto& e) { return !e.second.seen; });
}
const PeopleView::Person* PeopleView::find(uint32_t key) const {
    const auto it = m_people.find(key);
    return it != m_people.end() ? &it->second : nullptr;
}

PeopleView::Person& PeopleView::play(uint32_t key, const Appearance& look, const Act& act, float dt) {
    Person& p = m_people[key];
    if (p.look.look != look) p.look = Dressed(look);
    p.act = act;
    p.act.scale = act.scale * p.look.height;
    p.seen = true, p.fromInside = false;
    p.actor.update(p.act, dt, p.look.build);
    return p;
}

PeopleView::Person& PeopleView::sailor(uint32_t id, const PlayerState& p, const Appearance& look, const Work& work, std::span<const BoatState> boats, const SimulationWorld& sim, bool fromInside, float dt) {
    const BoatState* boat = p.boat ? findBoat(boats, p.boat) : nullptr;
    Act act;
    act.position = worldPose(p, boats).position;
    act.frame = boat ? boat->rotation : glm::quat(1, 0, 0, 0);
    act.velocity = p.velocity;
    if (const Person* before = find(id); before && dt > 0.0f && work.held && work.held->spec().wagon && p.mode == PlayerMode::Walk) { // walks round the wheels as it turns
        const float rate = std::clamp(std::remainder(p.yaw - before->act.heading, glm::two_pi<float>()) / dt, -3.0f, 3.0f);
        act.velocity -= work.held->spec().wagon->pivot() * rate * vec3(std::cos(p.yaw), 0.0f, -std::sin(p.yaw));
    }
    act.heading = p.yaw, act.pitch = p.pitch;
    act.seed = 7919u * id + 13u;
    act.talking = work.talking;
    if (p.mode == PlayerMode::Swim) {
        act.stance = Stance::Swim;
        if (p.under) { // the body points the way they go
            const float flat = glm::length(glm::vec2(p.velocity.x, p.velocity.z)), speed = glm::length(p.velocity);
            const float tilt = -std::clamp(std::atan2(p.velocity.y, std::max(flat, 0.3f)), -1.25f, 1.25f) * glm::smoothstep(0.2f, 1.0f, speed);
            const glm::quat lean = turn(p.yaw, kY) * turn(tilt, kX) * turn(-p.yaw, kY);
            const vec3 middle{0.0f, 1.25f, 0.0f};
            act.position += middle - lean * middle;
            act.frame = lean;
            act.velocity = glm::inverse(lean) * p.velocity;
            act.pitch = 0.0f;
        }
    }
    else if (p.mode == PlayerMode::Climb) {
        act.stance = Stance::Climb;
        if (boat) {
            const LadderSpec& l = boat->spec().ladders[p.ladder % boat->spec().ladders.size()];
            act.heading = std::atan2(l.inward.x, l.inward.y);
            if (l.rigging) act.frame = act.frame * turn(act.heading, kY) * turn(std::atan(glm::length(l.lean)), kX) * turn(-act.heading, kY);
        } else if (const auto ladder = sim.colliders->ladder({p.position.x, p.position.z}, 1.5f)) act.heading = std::atan2(-ladder->out.x, -ladder->out.y); // of a pier
    } else if (p.station >= 0) act.velocity = vec3(0.0f);
    else if (!p.grounded) act.stance = Stance::Air;

    if (!boat && act.stance == Stance::Foot) // piers and floors are not known to the terrain: there the ground is level
        act.ground = [&world = *sim.world, y = act.position.y](vec3 at) {
            const float h = world.height({at.x, at.z});
            return std::abs(h - y) < 0.34f ? h : y;
        };

    using enum Motion;
    Appearance worn = look;
    if (p.under) worn[Feature::Hat] = 0; // it would float away
    if (p.use) {
        const FurnitureUse& u = uses()[p.use - 1u];
        act.stance = u.stance, act.hands = u.hands, act.heading = p.useYaw, act.rooted = true, act.velocity = vec3(0.0f), act.ground = nullptr;
        if (undressed(u))
            for (const Feature f : {Feature::Hat, Feature::Over, Feature::Neck, Feature::Eyewear, Feature::Shoes}) worn[f] = 0;
        if (u.stance == Stance::Sit) act.position += act.frame * vec3(0.0f, kSeat * (1.0f - heightOf(look)), 0.0f); // hips on the seat, however tall
        if (u.stance == Stance::Lie) {
            if (boat && u.kind == Furniture::Hammock) {
                const Swing s = hammockSwing(p.position, p.useYaw, work.time);
                const glm::quat roll = turn(p.useYaw, kY) * turn(s.angle, kZ) * turn(-p.useYaw, kY);
                act.position = boat->toWorld(s.pivot + roll * (p.position - s.pivot));
                act.frame = act.frame * roll;
            }
            act.position += act.frame * vec3(0.0f, 0.05f, 0.0f);
            act.frame = act.frame * turn(p.useYaw, kY) * turn(-0.5f * glm::pi<float>(), kX), act.heading = 0.0f, act.pitch = 0.0f;
        } else if (const float view = std::remainder(p.yaw - p.useYaw, glm::two_pi<float>()); restful(u) && u.hands != Privy && u.hands != PlayPiano && u.hands != Chess && std::abs(view) < 1.7f) {
            act.lookAt = act.position + act.frame * (vec3(0.0f, 1.3f, 0.0f) + 8.0f * vec3(std::sin(p.yaw) * std::cos(p.pitch), std::sin(p.pitch), std::cos(p.yaw) * std::cos(p.pitch)));
        } else act.pitch = 0.0f;
    } else if (boat && p.station >= 0) { // faces the work, not where they look
        const StationSpec& s = boat->spec().stations[static_cast<size_t>(p.station) % boat->spec().stations.size()];
        act.rooted = true;
        const float view = std::remainder(p.yaw - s.facing, glm::two_pi<float>());
        act.heading = s.facing;
        if (std::abs(view) < 2.0f) act.lookAt = act.position + act.frame * (vec3(0.0f, 1.42f, 0.0f) + 8.0f * vec3(std::sin(p.yaw) * std::cos(p.pitch), std::sin(p.pitch), std::cos(p.yaw) * std::cos(p.pitch)));
        switch (s.kind) {
        case StationKind::Helm:
            act.hands = Helm;
            if (const PartSpec* wheel = partOf(boat->spec(), PartMotion::Wheel)) {
                const vec3 ahead{std::sin(s.facing), 0.0f, std::cos(s.facing)};
                act.position += act.frame * (std::max(glm::dot(wheel->pivot - s.stand, ahead) - 0.43f, 0.0f) * ahead); // within reach of it
                holdWheel(act, *boat, *wheel);
            }
            break;
        case StationKind::Sail: act.hands = Ropes; break;
        case StationKind::Oars:
            act.stance = Stance::Sit, act.hands = LapHands;
            act.position += act.frame * vec3(0.0f, 0.36f - kSeat, 0.0f);
            for (size_t side = 0; side < 2; ++side) act.hold[side] = boat->toWorld(oarPose(boat->spec(), boat->strokes[s.index], s.index, side, 1.0f).handle());
            break;
        case StationKind::Anchor: act.hands = Capstan; break;
        case StationKind::Cannon: act.hands = p.acting && boat->guns[s.index].load < 1.0f ? Ropes : None; break;
        case StationKind::Pump:
            act.hands = Pump;
            act.handsTime = clip(Pump).length * (0.5f + 0.5f * std::remainder(boat->pump + 0.5f * glm::pi<float>(), glm::two_pi<float>()) / glm::pi<float>());
            if (const PartSpec* handle = partOf(boat->spec(), PartMotion::Pump)) holdPump(act, *boat, *handle);
            break;
        }
    } else if (act.stance == Stance::Foot || act.stance == Stance::Air) {
        if (work.held) {
            act.hands = work.placing ? Talk : Carry;
            if (work.placing) act.hands = None;
            if (work.held->spec().wagon && !p.use) {
                act.hands = Push;
                const Held wagon = wagonPose(p, boats, sim);
                for (const BodySide side : kBothSides) act.hold[static_cast<size_t>(side)] = wagon.position + wagon.rotation * (work.held->spec().wagon->handle() * vec3(sign(side), 1.0f, 1.0f));
            }
        } else switch (p.tool) {
            case Tool::Shovel:
                act.hands = work.busy ? Dig : HammerRest;
                if (work.busy) act.handsTime = work.stroke * clip(Dig).length;
                break;
            case Tool::Hammer:
                act.hands = work.busy ? Hammer : HammerRest;
                if (work.busy) act.handsTime = work.stroke * clip(Hammer).length;
                break;
            case Tool::Bucket:
                act.hands = work.swing < clip(Bucket).length ? Bucket : BucketRest;
                if (act.hands == Bucket) act.handsTime = work.swing;
                break;
            case Tool::WateringCan: act.hands = work.busy ? WateringCan : BucketRest; break;
            case Tool::Spyglass: act.hands = p.acting ? Spyglass : SpyglassRest; break;
            case Tool::Map: act.hands = ReadMap; break;
            case Tool::Lantern: act.hands = Lantern; break;
            case Tool::Instrument: act.hands = Carry; break;
            case Tool::Rod:
                act.hands = p.charge > 0.0f || work.sinceCast < 0.45f ? Cast : p.lineOut && p.acting ? Reel : Fishing;
                if (act.hands == Cast) act.handsTime = p.charge > 0.0f ? 0.55f * p.charge : 0.55f + work.sinceCast;
                break;
            case Tool::Net: // over the head and down, or across the shoulder
                act.hands = work.net < kNetSeconds ? GreatswordChop : GreatswordRest;
                if (work.net < kNetSeconds) act.handsTime = work.net / kNetSeconds * clip(GreatswordChop).length;
                break;
            case Tool::Axe:
            case Tool::Pickaxe: { // down on it when the server says so
                act.hands = work.busy ? GreatswordChop : HammerRest;
                constexpr float kLands = kChopLands / kChopSeconds, kMeets = 0.46f; // of the motion
                if (work.busy) act.handsTime = (work.stroke < kLands ? work.stroke / kLands * kMeets : kMeets + (work.stroke - kLands) / (1.0f - kLands) * (1.0f - kMeets)) * clip(GreatswordChop).length;
                break;
            }
            case Tool::Weapon: holdWeapon(act, p, heightOf(look)); break;
            default: break;
            }
        if (work.pose != None && !work.held && p.tool != Tool::Weapon && act.stance == Stance::Foot && glm::length(glm::vec2(p.velocity.x, p.velocity.z)) < 0.35f) act.hands = work.pose, act.rooted = work.pose == Dance;
        if (work.performs != None && act.stance == Stance::Foot) {
            const Clip& c = clip(work.performs);
            const auto gone = static_cast<float>(std::fmod(std::max(work.time - work.since, 0.0), c.loops ? static_cast<double>(c.length) : 1e6));
            act.hands = work.performs, act.rooted = work.still, act.handsTime = std::min(gone, c.length);
            act.lookAt.reset();
        }
        if (p.tool != Tool::Weapon && (work.busy || p.lineOut || (p.tool == Tool::Spyglass && p.acting))) act.rooted = glm::length(glm::vec2(p.velocity.x, p.velocity.z)) < 0.3f;
    }
    if (work.eating && act.stance != Stance::Lie && act.stance != Stance::Soak) act.hands = Eat; // at the table too
    Person& person = play(kPlayers + id, worn, act, dt);
    person.fromInside = fromInside;
    return person;
}

// --- Holding things

Held wagonPose(const PlayerState& by, std::span<const BoatState> boats, const SimulationWorld& sim) {
    const vec3 spot = wagonSpot(by, *sim.sea, *sim.world);
    const BoatState* boat = by.boat ? findBoat(boats, by.boat) : nullptr;
    if (boat) return {boat->toWorld(spot), boat->rotation * turn(by.yaw, kY)};
    const glm::vec2 xz{spot.x, spot.z};
    const bool ground = std::abs(sim.world->height(xz) - spot.y) < 0.05f;
    return {spot, (ground ? glm::rotation(kY, sim.world->normal(xz)) : glm::quat(1, 0, 0, 0)) * turn(by.yaw, kY)};
}

Held inFist(const Actor& who, BodySide side) {
    const Bone g = who.grip(side);
    return {g.position, g.rotation};
}
Held hanging(const Actor& who, BodySide side) { return {who.grip(side).position, who.rotation()}; }

Held between(const Actor& who, BodySide from, float reach, bool alongZ) {
    const vec3 a = who.grip(from).position, b = who.grip(from == BodySide::Left ? BodySide::Right : BodySide::Left).position;
    const vec3 way = glm::length(b - a) > 1e-3f ? glm::normalize(b - a) : who.rotation() * kZ;
    const vec3 front = who.rotation() * (alongZ ? kY : kZ);
    const vec3 other = glm::normalize(front - way * glm::dot(front, way));
    const glm::mat3 axes = alongZ ? glm::mat3(glm::cross(other, way), other, way) : glm::mat3(glm::cross(way, other), way, other);
    return {a + way * reach, glm::quat_cast(axes)};
}

Held spread(const Actor& who) {
    const vec3 l = who.grip(BodySide::Left).position, r = who.grip(BodySide::Right).position, middle = 0.5f * (l + r);
    const vec3 x = glm::normalize(l - r), eye = who.world({0.0f, 1.45f, 0.10f}), off = middle - eye;
    const vec3 z = glm::normalize(off - x * glm::dot(off, x));
    return {middle, glm::quat_cast(glm::mat3(x, glm::cross(z, x), z))};
}

} // namespace ocean
