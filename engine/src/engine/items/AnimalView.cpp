#include "engine/homestead/Livestock.hpp"
#include "engine/homestead/Homestead.hpp"
#include "engine/items/ItemView.hpp"
#include "engine/items/Pet.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

// The animals in the pens, and cats and dogs: how they stand, walk, graze and wag.
namespace ocean {

namespace {
constexpr glm::vec3 kX{1, 0, 0}, kY{0, 1, 0};
glm::quat turn(float angle, glm::vec3 axis) { return glm::angleAxis(angle, axis); }
constexpr double kHearts = 2.4; // seconds that they rise
glm::vec4 gait(float stride, float phase) { return {0.5f, stride, 1.0f, phase}; }
} // namespace

void ItemView::hearts(glm::vec3 from, double since, double time) {
    for (int i = 0; i < 4; ++i) {
        const auto age = static_cast<float>(time - since) - 0.28f * static_cast<float>(i);
        if (age < 0.0f || age > 1.4f) continue;
        const float side = 0.16f * std::sin(2.4f * static_cast<float>(i) + 1.0f) + 0.04f * std::sin(5.0f * age + static_cast<float>(i));
        const glm::vec3 p = from + glm::vec3(side, 0.12f + 0.45f * age, 0.10f * std::cos(2.1f * static_cast<float>(i)));
        add(PropKind::Heart, p, turn(std::atan2(m_eye.x - p.x, m_eye.z - p.z), kY), gait(0.0f, 0.0f), 0.075f * glm::smoothstep(0.0f, 0.18f, age) * (1.0f - glm::smoothstep(1.0f, 1.4f, age)));
    }
}

void ItemView::beasts(const Homestead& h, const SimulationWorld& sim, const Eye& eye, double time) {
    m_eye = eye.position;
    for (const Built& pen : h.pieces) {
        const PenType* type = penOf(pen);
        if (!type || glm::length(pen.position - eye.position) > 170.0f) continue;
        const glm::quat frame = turn(pen.yaw, kY);
        const auto there = beastsIn(h, pen.id);
        int laid = 0;
        float fed = 0.0f;
        for (const Beast* b : there) {
            const LivestockType& kind = b->spec();
            fed = std::max(fed, b->fedAt(time) / kFedSeconds);
            if (kind.together && b->ripeAt(time)) ++laid;
            const BeastPose pose = beastPose(*b, pen, time, sim.clock);
            Walker& w = m_beasts[uint64_t{pen.id} << 32 | uint64_t{static_cast<uint16_t>(h.cellX * 31 + h.cellZ)} << 16 | b->id];
            if (w.seen < time - 1.0 || w.seen > time) w.at = pose.position, w.yaw = pose.yaw;
            const auto dt = static_cast<float>(std::clamp(time - w.seen, 0.0, 0.1));
            w.seen = time;
            if (pose.away) {
                w.at = pose.position;
                continue;
            }
            // Eased, so that nobody sees it when somebody stops one in the middle of its way
            const glm::vec3 before = w.at;
            w.at += (pose.position - w.at) * (1.0f - std::exp(-7.0f * dt));
            w.yaw += std::remainder(pose.yaw - w.yaw, glm::two_pi<float>()) * (1.0f - std::exp(-5.0f * dt));
            const float size = b->sizeAt(time), made = glm::length(glm::vec2(w.at.x - before.x, w.at.z - before.z));
            w.phase = std::fmod(w.phase + made / (0.42f * kind.leg * size), glm::two_pi<float>());
            w.stride += ((dt > 0.0f && made / dt > 0.12f ? 0.42f : 0.0f) - w.stride) * (1.0f - std::exp(-8.0f * dt));
            w.graze += (pose.graze - w.graze) * (1.0f - std::exp(-4.0f * dt));
            const auto clock = static_cast<float>(std::fmod(time, 3600.0)) + 1.7f * static_cast<float>(b->id);
            const bool full = b->grownAt(time) >= 0.5f || b->young(time);
            const PropKind body = full ? kind.body : kind.bare;
            if (!kind.head) { // a hen pecks with all of her
                const float peck = w.graze * std::max(std::sin(6.5f * clock), 0.0f) * (std::sin(0.9f * clock) > -0.2f ? 1.0f : 0.0f);
                add(body, w.at + glm::vec3(0.0f, 0.05f * peck, 0.0f), turn(w.yaw, kY) * turn(0.95f * peck, kX), {0.25f + 0.17f * static_cast<float>(b->seed % 4u), w.stride, 1.0f, w.phase}, size);
            } else {
                const float breath = 1.0f + 0.006f * std::sin(1.9f * clock), bob = 0.012f * w.stride * std::sin(2.0f * w.phase);
                const glm::quat q = turn(w.yaw, kY);
                add(body, w.at + glm::vec3(0.0f, bob, 0.0f), q, gait(w.stride, w.phase), size * breath);
                const float chew = w.graze * 0.05f * std::sin(7.0f * clock), nod = 0.05f * w.stride * std::sin(w.phase), look = (1.0f - w.graze) * (time < b->calm ? 0.0f : 0.38f * std::sin(0.37f * clock) * std::sin(0.11f * clock));
                add(*kind.head, w.at + q * (size * kind.neck) + glm::vec3(0.0f, bob, 0.0f), q * turn(look, kY) * turn(kind.grazes * w.graze + chew + nod, kX), gait(0.0f, 0.0f), size * (b->young(time) ? 1.12f : 1.0f));
            }
            const glm::vec3 head = w.at + glm::vec3(0.0f, 2.0f * kind.leg * size, 0.0f);
            const double stroked = b->calm - 6.0;
            if (time > stroked && time < stroked + kHearts) hearts(head, stroked, time);
            if (glm::length(head - eye.position) < 45.0f) m_animals.push_back({kind.voice, head, time < b->calm ? 2.0f : 1.0f, false});
        }
        // What they have laid, and what is left to eat
        for (int i = 0; i < std::min(2 * laid, 9); ++i)
            add(PropKind::Egg, pen.position + frame * (type->nests + glm::vec3(0.115f * static_cast<float>(i % 3 - 1), -0.045f, 0.16f * static_cast<float>(i / 3 - 1) + 0.02f)), frame * turn(1.9f * static_cast<float>(i), kY), {0.5f, 0.0f, 1.0f, 0.0f}, 1.25f);
        if (fed > 0.02f && !there.empty() && !type->indoors) add(PropKind::HayHeap, pen.position + frame * (type->trough + glm::vec3(0.0f, 0.24f, 0.05f)), frame, {0.5f, 0.0f, 1.0f, 0.0f}, 0.55f + 0.45f * fed);
    }
}

// Sitting, lying or on its way: in its own frame, for a deck that moves is no reason to walk
void ItemView::pet(const ItemState& item, const Held& at, std::span<const Hunt> hunts, const glm::vec3& eye, double time, float dt) {
    const PetType& type = *item.spec().pet;
    m_eye = eye;
    Walker& w = m_petWalks[item.id];
    if (w.seen < time - 1.0 || w.seen > time) w.at = item.position, w.yaw = item.yaw;
    const glm::vec3 way = item.position - w.at;
    const float made = glm::length(glm::vec2(way.x, way.z));
    const bool jumped = made > 1.5f;
    w.at = item.position, w.seen = time;
    const float speed = dt > 0.0f && !jumped ? made / dt : 0.0f, leg = type.dog ? 0.32f : 0.18f;
    w.pace += (speed - w.pace) * (1.0f - std::exp(-10.0f * dt));
    const bool walks = w.pace > 0.22f;
    w.still = walks ? 0.0f : w.still + dt;
    const float reach = 0.38f + 0.07f * std::min(w.pace, 5.0f);
    if (!jumped) w.phase = std::fmod(w.phase + made / (reach * leg), glm::two_pi<float>());
    w.stride += ((walks ? reach : 0.0f) - w.stride) * (1.0f - std::exp(-12.0f * dt));
    const auto clock = static_cast<float>(std::fmod(time, 3600.0)) + 2.3f * static_cast<float>(item.id % 50u);
    const auto spot = sniffedOut(item, hunts);
    const bool loved = time >= w.loved && time < w.loved + kHearts;
    PetPose pose = petPose(type, item.id, time);
    if (item.follows && pose.kind == PetPose::Kind::Lie) pose = {}; // ready to be off
    if (w.still < (item.follows ? 1.3f : 0.6f) || spot || (loved && type.dog)) pose = {PetPose::Kind::Stand};
    else if (loved) pose = {};
    float yaw = item.yaw;
    if (spot && !walks) yaw = std::atan2(spot->x - at.position.x, spot->y - at.position.z);
    w.yaw += std::remainder(yaw - w.yaw, glm::two_pi<float>()) * (1.0f - std::exp(-12.0f * dt));
    const glm::quat q = at.rotation * turn(w.yaw, kY);
    const float hop = pose.kind == PetPose::Kind::Stand ? std::abs(std::sin(w.phase)) * (type.dog ? 0.030f : 0.012f) * glm::smoothstep(1.5f, 4.5f, w.pace) : 0.0f;
    const glm::vec3 base = at.position + at.rotation * glm::vec3(0.0f, hop, 0.0f);
    const float wash = pose.busy * 0.05f * std::sin(9.0f * clock), breath = 1.0f + (pose.kind == PetPose::Kind::Lie ? 0.014f : 0.006f) * std::sin(1.7f * clock);
    add(pose.kind == PetPose::Kind::Stand ? type.stands : pose.kind == PetPose::Kind::Sit ? type.sits : type.lies, base, q * turn(wash, kX), gait(w.stride, w.phase), breath);
    if (pose.kind != PetPose::Kind::Lie) {
        const bool sits = pose.kind == PetPose::Kind::Sit, glad = loved || spot;
        const float wag = type.dog ? (glad ? 0.75f * std::sin(17.0f * clock) : (item.follows ? 0.40f : 0.20f) * std::sin(8.0f * clock) * (0.6f + 0.4f * std::sin(0.8f * clock))) : 0.28f * std::sin(1.6f * clock) + 0.10f * std::sin(3.7f * clock);
        const float down = sits ? (type.dog ? -0.55f : -0.85f) : type.dog ? 0.0f : 0.10f * std::sin(1.1f * clock) + (glad ? 0.25f : 0.0f);
        add(type.tail, base + q * (sits ? type.tailSitting : type.tailStanding), q * turn(wag, kY) * turn(down, kX), gait(0.0f, 0.0f));
    }
    const glm::vec3 head = at.position + at.rotation * glm::vec3(0.0f, type.dog ? 0.62f : 0.38f, 0.0f);
    if (loved) hearts(head, w.loved, time);
    if (glm::length(head - eye) < 45.0f) m_animals.push_back({type.dog ? AnimalVoice::Dog : AnimalVoice::Cat, head, spot ? 9.0f : pose.kind == PetPose::Kind::Lie ? 0.15f : item.follows ? 1.4f : 0.8f, loved});
}

void ItemView::love(const AdventureState& adventure, double time) {
    for (const AdventureEvent& e : adventure.events) {
        if (static_cast<int16_t>(e.sequence - m_lastLove) <= 0) continue;
        m_lastLove = e.sequence;
        if (e.kind == EventKind::PetStroked) m_petWalks[e.value].loved = time;
    }
    std::erase_if(m_petWalks, [&](const auto& w) { return w.second.seen < time - 60.0 && w.second.loved < time - 60.0; });
    std::erase_if(m_beasts, [&](const auto& w) { return w.second.seen < time - 60.0 || w.second.seen > time + 1.0; });
}

} // namespace ocean
