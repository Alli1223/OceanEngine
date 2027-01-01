#include "engine/crew/MindTools.hpp"

#include "engine/boats/Damage.hpp"
#include "engine/boats/Gunnery.hpp"
#include "engine/items/Trade.hpp"
#include "engine/world/Scatter.hpp"
#include "engine/world/WorldColliders.hpp"

#include <array>
#include <ranges>

// The hired hands at work on the hull and the guns, and ashore: digging, carrying, trading.
namespace ocean {

using namespace mind;

namespace {

constexpr float kAshoreReach = 900.0f; // how far from the ship the shore party follows

// From the deck over the side to the merchant, as a line of points in the world. Nothing if she does not lie at a pier.
std::vector<vec3> gangway(const BoatState& boat, const IslandLayout& layout, bool toMerchant) {
    const BoatType& type = boat.spec();
    const LadderSpec* gate = nullptr;
    const IslandLayout::Pier* at = nullptr;
    float nearest = 13.0f;
    for (const LadderSpec& l : type.ladders) {
        if (l.rigging) continue;
        const vec3 rail = boat.toWorld({l.foot.x, l.top, l.foot.z});
        for (const IslandLayout::Pier& p : layout.piers) {
            const float along = std::clamp(glm::dot(flat(rail) - flat(p.root), p.way), 0.0f, p.length);
            if (const float away = glm::length(flat(rail) - flat(p.root) - p.way * along); away < nearest) nearest = away, gate = &l, at = &p;
        }
    }
    if (!gate) return {};
    const vec3 inside{gate->foot.x + 1.0f * gate->inward.x, gate->top, gate->foot.z + 1.0f * gate->inward.y};
    const vec3 rail = boat.toWorld({gate->foot.x, gate->top + 0.02f, gate->foot.z});
    const float along = std::clamp(glm::dot(flat(rail) - flat(at->root), at->way), 0.5f, at->length - 0.5f);
    const vec3 pier{at->root.x + at->way.x * along, at->root.y, at->root.z + at->way.y * along};
    std::vector<vec3> way{boat.toWorld(inside), rail, pier};
    if (toMerchant)
        for (const Townsperson& t : layout.people)
            if (t.role == TownRole::Merchant) {
                way.push_back(at->root);
                way.push_back(t.position + 1.3f * ahead(t.yaw));
                return way;
            }
    return toMerchant ? std::vector<vec3>{} : way;
}

std::shared_ptr<const IslandLayout> harbourOf(const BoatState& boat, const SimulationWorld& sim) {
    const auto island = sim.world->nearestIsland(flat(boat.position), 260.0f);
    return island && island->village ? sim.colliders->layoutSoon(*island) : nullptr;
}

} // namespace

// Moves them along a line of points: over the side, along a pier. True once they are at the end of it.
bool CrewMind::along(Act& a, const std::vector<vec3>& way, bool back, float pace) {
    float length = 0.0f;
    for (size_t i = 0; i + 1 < way.size(); ++i) length += glm::length(way[i + 1] - way[i]);
    Mind& m = a.mind;
    m.ashore = true;
    m.gone = std::min(m.gone + pace * a.dt, length);
    float left = back ? length - m.gone : m.gone;
    PlayerState& p = a.body;
    for (size_t i = 0; i + 1 < way.size(); ++i) {
        const vec3 d = way[i + 1] - way[i];
        const float leg = std::max(glm::length(d), 1e-3f);
        if (left > leg && i + 2 < way.size()) {
            left -= leg;
            continue;
        }
        if (p.boat) changeFrame(p, 0, a.around.boats);
        p.position = way[i] + d * std::min(left / leg, 1.0f);
        const float ground = a.around.sim.world->height(flat(p.position));
        if (i >= 2 && ground > p.position.y - 1.5f) p.position.y = std::max(p.position.y, ground);
        const vec2 to = (back ? -1.0f : 1.0f) * flat(d) / leg;
        const float yaw = std::atan2(to.x, to.y);
        p.yaw += std::clamp(turn(p.yaw, yaw), -7.0f * a.dt, 7.0f * a.dt);
        p.pitch = 0.0f, p.velocity = m.gone < length ? pace * vec3(to.x, 0.0f, to.y) : vec3(0.0f);
        p.mode = PlayerMode::Walk, p.grounded = true, p.station = -1, p.use = 0, p.acting = false;
        break;
    }
    return m.gone >= length;
}

void CrewMind::aboard(Act& a) { // the last step over the rail
    PlayerState& p = a.body;
    const BoatType& type = a.boat.spec();
    const LadderSpec* gate = nullptr;
    const vec3 here = a.boat.toLocal(p.position);
    for (const LadderSpec& l : type.ladders)
        if (!l.rigging && (!gate || apart(l.foot, here) < apart(gate->foot, here))) gate = &l;
    p.boat = a.boat.id;
    p.position = gate && apart(gate->foot, here) < 4.0f ? vec3(gate->foot.x + gate->inward.x, gate->top + 0.03f, gate->foot.z + gate->inward.y) : type.spawns[static_cast<size_t>(a.hand.id) % type.spawns.size()];
    p.velocity = vec3(0.0f), p.yaw -= a.boat.heading();
    p.mode = PlayerMode::Walk, p.grounded = true;
    a.mind.way.clear(), a.mind.ashore = false;
}

// --- The hull

bool CrewMind::repair(Act& a) {
    const BoatState& boat = a.boat;
    const BoatType& type = boat.spec();
    Hand& h = a.hand;
    Mind& m = a.mind;
    PlayerState& p = a.body;
    const WalkMap* map = floor();
    if (!map || boat.water >= 1.0f) return false;
    std::erase_if(m.remembered, [&](const Memory& r) { return r.until < a.around.time; });
    const int stars = h.stars(CrewTask::Carpenter);
    const auto open = [&](int i) { return i >= 0 && i < static_cast<int>(type.leakSites.size()) && boat.leaks[static_cast<size_t>(i)] > 0 && boat.leaks[static_cast<size_t>(i)] < kPatched; };
    const auto key = [](int i) { return 0x6000'0000'0000ull + static_cast<uint64_t>(i); };
    if (!open(m.leak)) {
        m.leak = -1, m.clock = 0.0f;
        float nearest = 1e9f;
        for (int i = 0; i < static_cast<int>(type.leakSites.size()); ++i) {
            if (!open(i) || std::ranges::any_of(m_minds, [&](const auto& e) { return &e.second != &m && e.second.leak == i; }) || std::ranges::any_of(m.remembered, [&](const Memory& r) { return r.key == key(i); })) continue;
            const float d = glm::length(type.leakSites[static_cast<size_t>(i)].position - p.position) - 4.0f * static_cast<float>(boat.leaks[static_cast<size_t>(i)]); // the big ones first
            if (d < nearest) nearest = d, m.leak = i;
        }
    }
    if (m.leak >= 0) {
        h.doing = CrewDoing::Patching;
        const LeakSite& site = type.leakSites[static_cast<size_t>(m.leak)];
        a.in.tool = static_cast<uint8_t>(Tool::Hammer);
        if ((m.clock += a.dt) > 40.0f) { // no getting at it from anywhere
            m.remembered.push_back({key(m.leak), a.around.time + 60.0}), m.leak = -1;
            return true;
        }
        if (leakInReach(p, boat) == m.leak) {
            m.way.clear();
            lookAt(a, site.position);
            if (stars >= 3 || std::fmod(m.clock, 1.6f) < (stars == 2 ? 1.25f : 0.95f)) a.in.buttons |= buttons::Act; // the learner looks for the next nail
            return true;
        }
        std::optional<vec3> stand;
        for (const float off : {1.0f, 1.5f, 0.6f, 0.0f})
            for (const float down : {0.0f, 0.8f, 1.6f})
                if (const auto q = map->nearest(site.position + off * site.normal + vec3(0.0f, kLift - down, 0.0f), 0.7f); q && !stand && glm::length(*q - vec3(0.0f, kLift - kEyeHeight, 0.0f) - site.position) < 2.55f) stand = *q - vec3(0.0f, kLift, 0.0f);
        if (!stand) return m.clock = 99.0f, true;
        if (walk(a, *stand, 0.25f, true)) lookAt(a, site.position);
        return true;
    }
    if (boat.water <= 0.012f && !p.bucketFull) return false;

    // --- The water that is in her
    const auto pump = std::ranges::find(type.stations, StationKind::Pump, &StationSpec::kind);
    const auto by = [&](const Person& q) { return q.id != h.id && q.state->boat == boat.id && q.state->station == static_cast<int>(pump - type.stations.begin()); };
    if (pump != type.stations.end() && !p.bucketFull && std::ranges::none_of(a.around.players, by) && std::ranges::none_of(a.around.hands, by) &&
        std::ranges::none_of(m_minds, [&](const auto& e) { return &e.second != &m && e.second.pumping; })) {
        m.pumping = true;
        h.doing = CrewDoing::Pumping;
        if (man(a, StationKind::Pump, 0)) a.in.moveY = 1.0f;
        return true;
    }
    m.pumping = false;
    h.doing = CrewDoing::Bailing;
    if (!free(a)) return true;
    a.in.tool = static_cast<uint8_t>(Tool::Bucket);
    if (p.tool != Tool::Bucket) return true;
    m.pause -= a.dt;
    if (!p.bucketFull) {
        const Flood& f = type.flood;
        const auto low = map->nearest({0.35f * p.position.x, f.floor + kLift, std::clamp(p.position.z, f.zMin + 0.8f, f.zMax - 0.8f)}, 3.0f);
        if (canScoop(p, boat)) {
            face(a, p.yaw, -0.9f);
            if (m.pause <= 0.0f) a.in.buttons |= buttons::Act, m.pause = 0.7f;
        } else if (low) walk(a, *low - vec3(0.0f, kLift, 0.0f), 0.4f, true);
        return true;
    }
    const float z = std::clamp(p.position.z, type.spawns.front().z - 3.0f, type.spawns.front().z + 3.0f), side = p.position.x < 0.0f ? -1.0f : 1.0f;
    const auto rail = map->nearest({side * (type.hull.halfWidth(z, type.hull.at(z).rim - 0.05f) - 0.8f), type.spawns.front().y + kLift, z}, 1.4f);
    if (rail && !walk(a, *rail - vec3(0.0f, kLift, 0.0f), 0.45f, true)) return true;
    face(a, side * glm::half_pi<float>(), -0.3f);
    if (m.pause <= 0.0f && std::abs(turn(p.yaw, side * glm::half_pi<float>())) < 0.3f) a.in.buttons |= buttons::Act, m.pause = 0.7f;
    return true;
}

void CrewMind::carpenter(Act& a) {
    if (repair(a)) return;
    if (a.hand.doing == CrewDoing::Patching || a.hand.doing == CrewDoing::Pumping || a.hand.doing == CrewDoing::Bailing) say(a.hand, CrewTopic::Mended, a.around.time);
    a.hand.doing = CrewDoing::AllSound;
    a.mind.pumping = false;
    idle(a, a.boat.spec().spawns.front(), 7.0f); // a tap here and a look there
}

// --- The guns

void CrewMind::gunner(Act& a) {
    Hand& h = a.hand;
    Mind& m = a.mind;
    PlayerState& p = a.body;
    const BoatState& boat = a.boat;
    const auto& guns = boat.spec().guns;
    if (guns.empty()) return h.doing = CrewDoing::Idle, idle(a, boat.spec().spawns.front(), 5.0f);
    const auto taken = [&](size_t i) { return std::ranges::any_of(m_minds, [&](const auto& e) { return &e.second != &m && e.second.gun == static_cast<int>(i); }); };
    const auto nearest = [&](auto suits) {
        int best = -1;
        for (size_t i = 0; i < guns.size(); ++i)
            if (suits(i) && !taken(i) && (best < 0 || apart(guns[i].trunnion, p.position) < apart(guns[static_cast<size_t>(best)].trunnion, p.position))) best = static_cast<int>(i);
        return best;
    };
    if (m_broadside) {
        const auto ready = [&](size_t i) { return guns[i].side == m_broadside->side && boat.guns[i].load >= 1.0f; };
        if (m.gun < 0 || !ready(static_cast<size_t>(m.gun))) m.gun = nearest(ready), m.clock = 0.0f;
        if (m.gun < 0 && std::ranges::none_of(std::views::iota(size_t{0}, guns.size()), ready)) m_broadside.reset(); // that was all of them
        if (m.gun >= 0) {
            h.doing = CrewDoing::Firing;
            const auto gun = static_cast<uint32_t>(m.gun);
            if (!man(a, StationKind::Cannon, gun)) return;
            m.clock += a.dt;
            const GunAim aim = gunAim(boat, gun);
            const vec2 to = m_broadside->at - flat(aim.muzzle);
            const float off = turn(std::atan2(aim.direction.x, aim.direction.z), std::atan2(to.x, to.y)), range = glm::length(to), falls = gunRange(boat, gun);
            const float skill = h.stars(CrewTask::Gunner) >= 3 ? 0.02f : 0.06f;
            // Training it to its right turns it clockwise, seen from above
            a.in.moveX = std::abs(off) > 0.5f * skill ? std::clamp(-8.0f * off, -1.0f, 1.0f) : 0.0f;
            a.in.moveY = std::abs(range - falls) > 6.0f ? std::clamp(0.05f * (range - falls), -1.0f, 1.0f) : 0.0f;
            if (m.clock > 0.6f && ((std::abs(off) < skill && std::abs(range - falls) < 14.0f) || m.clock > 4.0f)) {
                a.in.buttons |= buttons::Act;
                if (m.said > 4.0f) say(h, CrewTopic::Fire, a.around.time);
            }
            return;
        }
    }
    const auto empty = [&](size_t i) { return boat.guns[i].load < 1.0f; };
    if (m.gun < 0 || !empty(static_cast<size_t>(m.gun))) m.gun = nearest(empty);
    if (m.gun < 0) return h.doing = CrewDoing::GunsReady, idle(a, boat.spec().spawns.front(), 6.0f);
    h.doing = CrewDoing::Loading;
    if (man(a, StationKind::Cannon, static_cast<uint32_t>(m.gun))) a.in.buttons |= buttons::Act;
}

// --- Ashore with the captain

std::optional<CrewMind::Person> CrewMind::landed(const Around& around, const BoatState& boat) const { // who of the players is on land, near the ship
    std::optional<Person> best;
    float nearest = kAshoreReach;
    for (const Person& p : around.players)
        if (!p.state->boat && p.state->mode == PlayerMode::Walk && p.state->position.y > -0.5f)
            if (const float d = apart(p.state->position, boat.position); d < nearest) nearest = d, best = p;
    return best;
}

bool CrewMind::shore(Act& a) { // false: they are being moved from here
    Hand& h = a.hand;
    Mind& m = a.mind;
    PlayerState& p = a.body;
    Adventure& adventure = a.around.adventure;
    const SimulationWorld& sim = a.around.sim;
    const auto captain = landed(a.around, a.boat);
    const bool wanted = captain && m_held && !m_trail.empty() && apart(captain->state->position, a.boat.position) > a.boat.spec().hull.halfWidth(0.0f, 1.0f) + 2.5f;
    const auto held = std::ranges::find(adventure.state().items, h.id, &ItemState::holder);
    const bool laden = p.carrying && held != adventure.state().items.end();
    const auto harbour = harbourOf(a.boat, sim);
    const auto over = harbour ? gangway(a.boat, *harbour, false) : std::vector<vec3>{};

    if (p.boat == a.boat.id) {
        if (laden) { // down with it, where it is out of the way
            h.doing = CrewDoing::Carrying;
            const auto& cargo = a.boat.spec().cargo;
            const auto spot = m.stage == 6 ? std::optional(m.spot) : spotNear(m, cargo.empty() ? a.boat.spec().spawns.front() : cargo[static_cast<size_t>(h.id) % cargo.size()], 2.2f);
            if (spot) m.spot = *spot, m.stage = 6;
            m.clock += a.dt;
            if (m.clock < 25.0f && spot && !walk(a, m.spot, 0.5f)) return true;
            adventure.drop(h.id, p, a.around.boats, sim);
            m.stage = 0, m.clock = 0.0f;
            return true;
        }
        if (!wanted) return h.doing = CrewDoing::Idle, idle(a, a.boat.spec().spawns.front(), 5.0f), true;
        h.doing = CrewDoing::Following;
        if (m.stage != 1) {
            if (!over.empty() ? !walk(a, a.boat.toLocal(over.front()), 0.7f, true) && (m.clock += a.dt) < 20.0f : !free(a)) return true;
            m.stage = 1, m.gone = 0.0f, m.clock = 0.0f, m.step = m_trail.size();
            say(h, CrewTopic::Ashore, a.around.time);
        }
        m.ashore = true;
        if (!over.empty()) return along(a, over, false, 1.7f), false;
        changeFrame(p, 0, a.around.boats); // at anchor: somebody has rowed them over
        p.position = m_trail[m_trail.size() > 3 ? m_trail.size() - 4 : 0] + vec3(0.0f, 0.05f, 0.0f), p.velocity = vec3(0.0f);
        m.stage = 2;
        return true;
    }
    if (m.stage == 1 && !over.empty()) {
        if (along(a, over, false, 1.7f)) m.stage = 2;
        return false;
    }
    if (m.stage == 3) { // back over the side
        if (over.empty() || along(a, over, true, laden ? 1.3f : 1.8f)) return aboard(a), m.stage = 0, m.clock = 0.0f, false;
        return false;
    }
    m.stage = 2;

    // Where the captain has walked, one can walk
    const auto follow = [&](size_t to) {
        if (m_trail.empty()) return true;
        to = std::min(to, m_trail.size() - 1);
        if (m.step >= m_trail.size() || apart(m_trail[m.step], p.position) > 7.0f) {
            m.step = 0;
            for (size_t i = 0; i < m_trail.size(); ++i)
                if (glm::length(m_trail[i] - p.position) < glm::length(m_trail[m.step] - p.position)) m.step = i;
        }
        if (apart(m_trail[m.step], p.position) < 0.7f) {
            if (m.step == to) return true;
            m.step += m.step < to ? 1 : -1;
        }
        const vec3 d = m_trail[m.step] - p.position;
        const float yaw = std::atan2(d.x, d.z), off = std::abs(turn(p.yaw, yaw));
        const size_t behind = m.step < to ? to - m.step : m.step - to;
        face(a, yaw);
        a.in.moveY = off > 1.0f ? 0.2f : 1.0f;
        if (behind > 6 && !p.carrying && off < 0.6f) a.in.buttons |= buttons::Run;
        if ((m.sinceLast += a.dt) > 0.5f) m.stuck = apart(p.position, m.last) < 0.2f ? m.stuck + m.sinceLast : 0.0f, m.sinceLast = 0.0f, m.last = p.position;
        if (m.stuck > 0.9f && p.grounded) a.in.buttons |= buttons::Jump;
        if (m.stuck > 4.0f || p.mode == PlayerMode::Swim || behind > 45) // a stream, a cliff, or far behind
            p.position = m_trail[behind > 45 ? (m.step < to ? to - 8 : to + 8) : m.step] + vec3(0.0f, 0.05f, 0.0f), p.velocity = vec3(0.0f), p.mode = PlayerMode::Walk, m.stuck = 0.0f, m.step = m_trail.size();
        return false;
    };
    if (laden || !wanted) {
        h.doing = laden ? CrewDoing::Carrying : CrewDoing::Following;
        if (follow(0)) m.stage = 3, m.gone = 0.0f;
        return true;
    }
    const PlayerState& c = *captain->state;
    const vec2 here = flat(p.position);

    // The captain digs, or stands on the X
    const auto& hunts = adventure.state().hunts;
    const auto hunt = std::ranges::find_if(hunts, [&](const Hunt& q) { return glm::length(q.spot - here) < 9.0f; });
    if (hunt != hunts.end() && c.tool == Tool::Shovel && glm::length(hunt->spot - flat(c.position)) < 6.0f) {
        h.doing = CrewDoing::Digging;
        a.in.tool = static_cast<uint8_t>(Tool::Shovel);
        const vec2 out = here - hunt->spot;
        const float yaw = std::atan2(-out.x, -out.y), away = glm::length(out);
        face(a, yaw, -0.5f);
        if (away > 1.25f) a.in.moveY = std::clamp(away - 1.0f, 0.2f, 0.9f);
        else if (away < 0.75f) a.in.moveY = -0.4f;
        else if (c.acting || h.stars(CrewTask::Shore) >= 3) a.in.buttons |= buttons::Act;
        return true;
    }
    // Something to carry
    const auto worth = [&](const ItemState& i) { return !i.holder && !i.boat && (i.spec().treasure || i.spec().goods()) && glm::length(flat(i.position) - here) < 14.0f; };
    if (const auto item = std::ranges::find_if(adventure.state().items, worth); item != adventure.state().items.end() && (m.wait -= a.dt) < 0.0f) {
        h.doing = CrewDoing::Carrying;
        const vec3 d = item->position - p.position;
        face(a, std::atan2(d.x, d.z), glm::length(flat(d)) < 2.0f ? -0.6f : 0.0f);
        if (glm::length(flat(d)) > 1.2f) a.in.moveY = 0.9f;
        else a.in.buttons |= buttons::Grab, a.in.target = item->id;
        if ((m.clock += a.dt) > 9.0f) m.clock = 0.0f, m.wait = 20.0f; // out of reach
        if (m.said > 15.0f) say(h, CrewTopic::Heave, a.around.time);
        return true;
    }
    // Berries and shells along the way
    if (++m.sweep % 20 == 0 && p.grounded) {
        const auto all = findInteractions(h.id, p, adventure.state().items, adventure.ships(), a.around.boats, sim);
        if (const auto find = std::ranges::find(all, Interaction::Kind::Gather, &Interaction::kind); find != all.end()) {
            h.doing = CrewDoing::Gathering;
            a.in.buttons |= buttons::Grab, a.in.target = find->target;
            return true;
        }
    }
    if (h.doing != CrewDoing::Gathering || m.sweep % 60 == 0) h.doing = CrewDoing::Following;
    const size_t gap = 2 + 2 * static_cast<size_t>(h.id % 4u);
    if (follow(m_trail.size() > gap ? m_trail.size() - 1 - gap : 0)) face(a, std::atan2(c.position.x - p.position.x, c.position.z - p.position.z));
    return true;
}

// --- Loading and unloading

bool CrewMind::mate(Act& a) { // false: they are being moved from here
    Hand& h = a.hand;
    Mind& m = a.mind;
    PlayerState& p = a.body;
    Adventure& adventure = a.around.adventure;
    const SimulationWorld& sim = a.around.sim;
    const auto layout = m_held ? harbourOf(a.boat, sim) : nullptr;
    const auto way = layout ? gangway(a.boat, *layout, true) : std::vector<vec3>{};
    const auto held = std::ranges::find(adventure.state().items, h.id, &ItemState::holder);
    const bool laden = p.carrying && held != adventure.state().items.end();
    if (way.empty()) {
        if (p.boat != a.boat.id) return aboard(a), m.stage = 0, false;
        if (laden) adventure.drop(h.id, p, a.around.boats, sim);
        m.stage = 0;
        return h.doing = CrewDoing::Idle, idle(a, a.boat.spec().spawns.front(), 5.0f), true;
    }
    const auto island = sim.world->nearestIsland(flat(a.boat.position), 260.0f);
    const float dear = h.stars(CrewTask::Mate) >= 3 ? 1.08f : 1.2f; // knows a good price when they see one
    const auto wanted = [&](const ItemType& type, uint8_t index) { return type.goods() && quote(*sim.world, *island, index, a.around.time, adventure.state().gluts, adventure.state().standings).sell >= dear * static_cast<float>(type.price); };
    const vec3 shop = way.back();
    const auto toLoad = [&](const ItemState& i) { return !i.holder && !i.boat && i.spec().goods() && glm::length(i.position - shop) < 12.0f && !wanted(i.spec(), i.type); };
    const auto toSell = [&](const ItemState& i) { return !i.holder && i.boat == a.boat.id && wanted(i.spec(), i.type) && std::ranges::none_of(m.remembered, [&](const Memory& r) { return r.key == i.id; }); };
    const auto& items = adventure.state().items;
    std::erase_if(m.remembered, [&](const Memory& r) { return r.until < a.around.time; });
    h.doing = laden ? CrewDoing::Carrying : CrewDoing::Idle;

    switch (m.stage) {
    case 0: { // aboard: what is there to do?
        if (p.boat != a.boat.id) return m.stage = 4, m.gone = 0.0f, true;
        if (laden) return m.stage = wanted(held->spec(), held->type) ? 1 : 5, m.clock = 0.0f, true;
        const auto sell = std::ranges::find_if(items, toSell);
        if (sell != items.end()) {
            h.doing = CrewDoing::Carrying;
            m.clock += a.dt;
            if (m.clock > 25.0f) return m.remembered.push_back({sell->id, a.around.time + 240.0}), m.clock = 0.0f, true;
            if (!walk(a, sell->position, 0.95f)) return true;
            lookAt(a, sell->position);
            a.in.buttons |= buttons::Grab, a.in.target = sell->id;
            return true;
        }
        if (std::ranges::any_of(items, toLoad)) return m.stage = 1, m.clock = 0.0f, true;
        return idle(a, a.boat.spec().spawns.front(), 5.0f), true;
    }
    case 1: // to the gate
        if (!walk(a, a.boat.toLocal(way.front()), 0.7f) && (m.clock += a.dt) < 25.0f) return true;
        m.stage = 2, m.gone = 0.0f, m.ashore = true;
        return true;
    case 2: // to the merchant
        if (along(a, way, false, laden ? 1.35f : 1.8f)) m.stage = 3, m.clock = 0.0f;
        return false;
    case 3: { // the bargain
        m.clock += a.dt;
        p.position.y = std::max(p.position.y, sim.world->height(flat(p.position)));
        const auto merchant = std::ranges::find(layout->people, TownRole::Merchant, &Townsperson::role);
        const auto load = std::ranges::find_if(items, toLoad);
        if (laden && wanted(held->spec(), held->type)) {
            const vec3 d = merchant->position - p.position;
            face(a, std::atan2(d.x, d.z));
            const auto all = findInteractions(h.id, p, items, adventure.ships(), a.around.boats, sim);
            if (const auto sell = std::ranges::find(all, Interaction::Kind::Sell, &Interaction::kind); sell != all.end() && m.clock > 0.8f) {
                a.in.buttons |= buttons::Grab, a.in.target = sell->target;
                say(h, CrewTopic::Heave, a.around.time);
            }
        } else if (!laden && load != items.end()) {
            const vec3 d = load->position - p.position;
            face(a, std::atan2(d.x, d.z), glm::length(flat(d)) < 2.0f ? -0.5f : 0.0f);
            if (glm::length(flat(d)) > 1.2f) a.in.moveY = 0.8f;
            else a.in.buttons |= buttons::Grab, a.in.target = load->id;
        } else m.clock = 99.0f;
        if (m.clock > 12.0f) m.stage = 4, m.gone = 0.0f;
        return true;
    }
    case 4: // and back
        if (along(a, way, true, laden ? 1.35f : 1.8f)) aboard(a), m.stage = laden ? 5 : 0, m.clock = 0.0f;
        return false;
    default: { // down with it
        if (!laden) return m.stage = 0, true;
        const auto& cargo = a.boat.spec().cargo;
        if (m.stage == 5) m.spot = spotNear(m, cargo.empty() ? a.boat.spec().spawns.front() : cargo[static_cast<size_t>(m.rng.rangeInt(0, static_cast<int>(cargo.size()) - 1))], 1.8f).value_or(p.position), m.stage = 6;
        if (!walk(a, m.spot, 0.5f) && (m.clock += a.dt) < 25.0f) return true;
        adventure.drop(h.id, p, a.around.boats, sim);
        m.stage = 0, m.clock = 0.0f;
        return true;
    }
    }
}

} // namespace ocean
