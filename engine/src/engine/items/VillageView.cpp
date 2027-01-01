#include "engine/items/ItemView.hpp"

#include "engine/characters/Outfits.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace ocean {

namespace {
constexpr glm::vec3 kX{1, 0, 0}, kY{0, 1, 0};
glm::quat turn(float angle, glm::vec3 axis) { return glm::angleAxis(angle, axis); }
constexpr float kFar = 220.0f, kFarIndoors = 45.0f;

// What somebody who minds a shop does there
Motion trade(PropKind by, float clock, float tint) {
    switch (by) {
    case PropKind::Smithy: return Motion::Forge;
    case PropKind::WeaversHouse: return Motion::Weave;
    case PropKind::StoneCottage: return Motion::Stir; // the bakery
    default: return std::fmod(clock + 40.0f * tint, 40.0f) < 24.0f ? Motion::Serve : Motion::ArmsFolded;
    }
}
} // namespace

// Flags and lights over the square, unless they hang there all year round, and music
void ItemView::decorate(const Island& island, const IslandLayout& layout, const VillageLife& life, const WorldGenerator& world, float clock) {
    constexpr int kPoles = 8;
    constexpr glm::vec4 kPlain{0.5f, 0.0f, 1.0f, 0.0f};
    add(itemTypes()[itemType("gramophone")].mesh, life.music, turn(life.musicYaw, kY), kPlain);
    const glm::vec3 middle{island.square.x, world.height(island.square) + 2.9f, island.square.y};
    for (int i = 0; i < 3; ++i) {
        const float a = glm::two_pi<float>() * static_cast<float>(i) / 3.0f;
        m_lights.push_back({.position = middle + 5.0f * glm::vec3(std::cos(a), 0.0f, std::sin(a)), .radius = 11.0f, .color = {1.0f, 0.62f, 0.30f}, .intensity = 3.4f, .flicker = 0.06f, .seed = 0.3f * static_cast<float>(i)});
    }
    const VillageStyle& style = world.type(island).village;
    const auto permanent = [&](const PlacedProp& p) { return p.kind == style.pole && glm::length(glm::vec2(p.instance.positionScale.x, p.instance.positionScale.z) - island.square) < 10.0f; };
    if (std::ranges::any_of(layout.props, permanent)) return;
    std::array<glm::vec3, kPoles> hook{};
    for (int i = 0; i < kPoles; ++i) {
        const float a = std::atan2(island.villageDir.y, island.villageDir.x) + glm::two_pi<float>() * (static_cast<float>(i) + 0.5f) / kPoles;
        const glm::vec2 p = island.square + 9.4f * glm::vec2(std::cos(a), std::sin(a));
        const glm::vec3 foot{p.x, world.height(p), p.y};
        add(style.pole, foot, turn(0.0f, kY), kPlain);
        hook[static_cast<size_t>(i)] = foot + glm::vec3(0.0f, 3.25f, 0.0f);
    }
    const auto string = [&](PropKind kind, glm::vec3 from, glm::vec3 to) { // they are 8 m long, along +Z
        const glm::vec3 d = to - from;
        const float sway = 0.03f * std::sin(1.3f * clock + from.x);
        add(kind, from, turn(std::atan2(d.x, d.z), kY) * turn(-std::atan2(d.y, glm::length(glm::vec2(d.x, d.z))), kX) * turn(sway, {0, 0, 1}), kPlain, glm::length(d) / 8.0f);
    };
    const bool fire = std::ranges::any_of(layout.props, [&](const PlacedProp& p) { return p.kind == PropKind::Campfire && glm::length(glm::vec2(p.instance.positionScale.x, p.instance.positionScale.z) - island.square) < 3.0f; });
    for (size_t i = 0; i < kPoles; ++i) {
        string(style.strings[i % 2], hook[i], hook[(i + 1) % kPoles]);
        if (fire || i >= kPoles / 2) continue; // not over an open fire
        const glm::vec3 far = hook[i + kPoles / 2], top = 0.5f * (hook[i] + far) + glm::vec3(0.0f, 0.35f, 0.0f);
        string(style.strings[1 - i % 2], hook[i], top);
        string(style.strings[1 - i % 2], far, top);
    }
}

void ItemView::villagers(const AdventureState& adventure, std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim, const Eye& eye, double time, float dt) {
    const auto island = sim.world->nearestIsland({eye.position.x, eye.position.z}, 250.0f);
    const auto life = island && island->village ? sim.colliders->life(*island) : nullptr;
    if (!life) return;
    const auto clock = static_cast<float>(std::fmod(time, 3600.0));
    if (sim.celebrating(*island, time))
        if (const auto layout = sim.colliders->layoutIfReady(*island)) decorate(*island, *layout, *life, *sim.world, clock);
    for (size_t i = 0; i < life->people.size(); ++i) {
        const Villager& v = life->people[i];
        const VillagerPose p = sim.pose(*island, *life, i, villagerTime(adventure.chats, *island, i, time));
        const float away = glm::length(p.position - eye.position);
        if (away > (p.indoors ? kFarIndoors : kFar)) continue;
        const Chat* chat = chatWith(adventure.chats, *island, i);
        const bool stopped = chat && time < chat->until, talking = stopped && chat->line > 0 && p.doing != Doing::Sleep;
        const bool walking = p.walking && !stopped;

        Act act;
        act.position = p.position, act.heading = p.yaw, act.scale = v.size, act.seed = v.seed, act.talking = talking;
        act.velocity = walking ? p.speed * glm::vec3(std::sin(p.yaw), 0.0f, std::cos(p.yaw)) : glm::vec3(0.0f);
        const Calling& job = v.job();
        const bool old = job.looks.front() == Outfit::Elder && !job.lantern;
        act.tired = old && (v.look == Outfit::Elder || v.look == Outfit::Granny) ? 0.6f : 0.0f;
        act.swagger = job.child ? 1.35f : 0.8f + 0.4f * v.tint;
        const bool settled = !p.walking, edge = settled && p.doing == Doing::Fish, sits = settled && (p.posture == Posture::Sit || p.posture == Posture::Sip);
        if (p.lying) act.stance = Stance::Lie, act.heading = 0.0f, act.frame = turn(p.yaw, kY) * turn(-0.5f * glm::pi<float>(), kX), act.position.y += 0.05f;
        else if (edge) act.stance = Stance::Dangle;
        else if (sits) act.stance = Stance::Sit;

        if (sits || edge) act.position.y += 0.55f * (1.0f - v.size * heightOf(dress(v.look, v.seed))); // hips on the seat, however tall

        // They look at whoever talks to them or comes close, and turn to them unless they are busy
        float nearest = talking ? 4.0f : 2.6f;
        if (!p.lying)
            for (const Person& person : people) {
                const glm::vec3 d = worldPose(person.state, boats).position - p.position;
                if (std::abs(d.y) > 1.5f || glm::length(d) >= nearest) continue;
                nearest = glm::length(d), act.lookAt = p.position + d + glm::vec3(0.0f, 1.45f, 0.0f);
                if (!walking && !sits && !edge && (talking || (p.doing != Doing::Keep && p.doing != Doing::Dance))) act.heading = std::atan2(d.x, d.z);
            }

        // --- What the hands do
        std::optional<PropKind> held = p.lying ? std::nullopt : p.held;
        const double hours = sim.clock.hoursAt(time), hour = hours - 24.0 * std::floor(hours / 24.0);
        if (job.lantern && !p.indoors && !p.seated() && (sim.clock.paused || !held) && (hour > 18.5 || hour < 6.5)) held = PropKind::HandLantern;
        using enum Motion;
        if (p.lying) held.reset();
        else if (held == PropKind::HandLantern) act.hands = Lantern;
        else if (held == PropKind::Broom) act.hands = settled ? Broom : HammerRest;
        else if (held == PropKind::WateringCan) act.hands = settled ? WateringCan : BucketRest;
        else if (held == PropKind::FishingRod) act.hands = settled ? Fishing : HammerRest;
        else if (held == PropKind::Basket) act.hands = Basket;
        else if (held == PropKind::Mug) act.hands = Drink;
        else if (talking) act.hands = Talk;
        else if (settled && !stopped) {
            const bool speaks = (static_cast<uint32_t>(clock / 5.0f) + v.seed) % 3u == 0u;
            switch (p.doing) {
            case Doing::Keep: act.hands = trade(p.by, clock, v.tint); break;
            case Doing::Cook: act.hands = Stir; break;
            case Doing::Tend: act.hands = p.by == PropKind::Well ? Ropes : p.by == PropKind::Rowboat || p.by == PropKind::Count ? Hammer : Weave; break;
            case Doing::Chat: act.hands = speaks ? Talk : Listen, act.talking = speaks; break;
            case Doing::Bench:
            case Doing::Rest: act.hands = LapHands; break;
            case Doing::Look: act.hands = v.tint < 0.35f ? HandsOnHips : None; break;
            case Doing::Dance: act.hands = Dance; break;
            case Doing::Play: act.hands = p.posture == Posture::Wave && v.tint < 0.6f ? Wave : None; break;
            default: break;
            }
        }
        // Music nearby: whoever has their hands free makes something of it
        const bool idle = !held && !p.lying && !talking && !walking && !p.indoors && (stopped || p.doing == Doing::Chat || p.doing == Doing::Look || p.doing == Doing::Play || p.doing == Doing::Bench || p.doing == Doing::Rest || p.doing == Doing::Browse || p.doing == Doing::Garden);
        if (const Gesture* g = idle ? gestureNear(m_gestures, p.position, time) : nullptr) act.hands = (sits || edge) && g->motion == Bow ? Wave : g->motion, act.handsTime = static_cast<float>(time - g->since - 0.9);
        else if (const MusicAt* music = idle ? musicNear(m_music, p.position) : nullptr) {
            act.hands = sits || edge ? Clap : movedBy(*music, v.seed), act.handsTime = static_cast<float>(std::fmod(std::max(time - music->since, 0.0), static_cast<double>(clip(act.hands).length)));
            if (!sits && !edge) act.heading = std::atan2(music->at.x - p.position.x, music->at.z - p.position.z), act.rooted = true;
        }
        if (act.hands == Hammer) held = PropKind::Hammer;
        if (act.hands == Forge) held = PropKind::Hammer;

        Appearance look = dress(v.look, v.seed);
        if (p.lying) look[Feature::Hat] = look[Feature::Over] = look[Feature::Neck] = look[Feature::Eyewear] = 0; // hung over a chair for the night
        const PeopleView::Person& who = m_people.play(PeopleView::kVillagers + v.seed % 0x0fff'ffffu, look, act, dt);
        const Actor& body = who.actor;
        const float size = body.scale();
        constexpr BodySide kRight = BodySide::Right;
        if (p.lying) add(PropKind::Blanket, p.position, turn(p.yaw, kY), {0.5f, 0.0f, 1.0f, 0.0f}, v.size);
        const PropKind thing = held.value_or(PropKind::Count);
        if (thing == PropKind::Count) continue;
        const Held fist = inFist(body, kRight);
        Held at = hanging(body, kRight);
        switch (thing) {
        case PropKind::Broom:
            at = act.hands == Broom ? between(body, kRight, 0.50f * size, false) : fist;
            if (act.hands == Broom) at.rotation = at.rotation * turn(glm::pi<float>(), kX); // twigs down
            break;
        case PropKind::FishingRod: at = act.hands == Fishing ? between(body, BodySide::Left, 0.14f * size, true) : Held{fist.position, fist.rotation * turn(-0.5f * glm::pi<float>(), kX)}; break;
        case PropKind::Mug: at = {fist.position + fist.rotation * glm::vec3(0.080f * size, 0.0f, 0.0f), fist.rotation * turn(-0.5f * glm::pi<float>(), kY)}; break; // the fist is round its handle
        case PropKind::Hammer: at = fist; break;
        case PropKind::WateringCan: at.rotation = at.rotation * turn(settled ? 0.35f + 0.25f * std::sin(1.6f * clock) : 0.0f, kX); break;
        default: break;
        }
        add(thing, at.position, at.rotation, {0.5f, 0.0f, 1.0f, 0.0f}, size);
        if (thing == PropKind::HandLantern) m_lights.push_back({.position = at.position - glm::vec3(0.0f, 0.22f, 0.0f), .radius = 8.0f, .color = {1.0f, 0.62f, 0.32f}, .intensity = 2.2f, .flicker = 0.25f, .seed = v.tint});
        if (thing == PropKind::WateringCan && settled && std::fmod(clock + 9.0f * v.tint, 9.0f) < 5.0f) // drops
            for (int k = 0; k < 7; ++k) {
                const float age = glm::fract(clock * 1.9f + static_cast<float>(k) / 7.0f) * 0.42f;
                const glm::vec3 from = at.position + at.rotation * glm::vec3(0.02f * static_cast<float>(k % 3 - 1), -0.06f, 0.31f);
                add(PropKind::WaterDrop, from + body.rotation() * glm::vec3(0.0f, 0.0f, 0.7f * age) - glm::vec3(0.0f, 4.9f * age * age, 0.0f), glm::quat(1, 0, 0, 0), {0.4f, 0.0f, 1.0f, 0.0f}, 0.045f);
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
