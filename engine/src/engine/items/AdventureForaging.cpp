#include "engine/items/Adventure.hpp"

#include "engine/multiplayer/Protocol.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

// The part of an Adventure that has to do with what is gathered ashore: the basket, the book, the bees.
namespace ocean {

void Adventure::showPicked(SimulationWorld& sim) const {
    sim.picked.clear();
    for (const Picked& p : m_forage.picked) sim.picked.push_back(p.key);
    sim.salvaged = m_forage.salvaged;
}

void Adventure::gather(uint8_t id, const PlayerState& p, uint16_t target, SimulationWorld& sim) {
    if (std::ranges::find(m_state.swarms, id, &Swarm::player) != m_state.swarms.end()) return; // busy waving their arms
    std::vector<FindSpot> spots;
    sim.forage->near(sim, {p.position.x, p.position.z}, kItemReach + 0.5f + kRoams, spots);
    const FindSpot* spot = nullptr;
    float nearest = kItemReach + 0.5f;
    for (const FindSpot& s : spots) {
        if (s.target() != target || findType(s.kind).net || !present(sim, s)) continue;
        const glm::vec3 to = findNow(sim, s, sim.sea->time()).position - p.position;
        if (const float far = std::hypot(to.x, to.z); far < nearest) nearest = far, spot = &s;
    }
    if (spot) take(id, *spot, p.position, sim);
}

void Adventure::take(uint8_t id, const FindSpot& found, glm::vec3 from, SimulationWorld& sim) {
    const FindSpot* spot = &found;
    const auto k = static_cast<size_t>(spot->kind);
    if (m_forage.basket[k] >= kBasketRoom) return tell(EventKind::BasketFull, id, static_cast<uint16_t>(k));
    const bool asleep = spot->hive && beesAsleep(sim, {from.x, from.z});
    const int count = std::min(asleep ? 3 : 1, kBasketRoom - m_forage.basket[k]);
    const bool first = m_forage.book[k] == 0;
    m_forage.basket[k] = static_cast<uint8_t>(m_forage.basket[k] + count);
    m_forage.book[k] = static_cast<uint16_t>(std::min(m_forage.book[k] + count, 0xffff));
    m_forage.picked.push_back({spot->key, sim.sea->time() + kGrowSeconds});
    if (m_forage.picked.size() > kMaxPicked) m_forage.picked.erase(m_forage.picked.begin());
    ++m_forage.revision;
    showPicked(sim);
    tell(EventKind::Gathered, id, static_cast<uint16_t>(k | (first ? kFirstOfItsKind : 0u) | static_cast<unsigned>(count) << 12));
    if (spot->hive && !asleep) m_state.swarms.push_back({id, kBeeSeconds});
    for (size_t i = 0; first && i < bookPages().size(); ++i)
        if (!(m_forage.pages >> i & 1) && completed(m_forage, bookPages()[i])) {
            m_forage.pages = static_cast<uint8_t>(m_forage.pages | 1u << i);
            m_state.gold += bookPages()[i].reward;
            tell(EventKind::PageFilled, id, static_cast<uint16_t>(i));
        }
}

void Adventure::startle(const FindSpot& spot, SimulationWorld& sim) {
    if (std::ranges::contains(m_state.startled, spot.key, &Startled::key)) return;
    m_state.startled.push_back({spot.key, sim.sea->time()});
    if (m_state.startled.size() > kMaxStartled) m_state.startled.erase(m_state.startled.begin());
    sim.startled = m_state.startled;
}

// One swing for each click. What is nearest to the middle of the sweep is caught; the rest is off.
void Adventure::sweep(uint8_t id, const PlayerState& p, Hands& hands, bool pressed, SimulationWorld& sim) {
    const bool ready = p.tool == Tool::Net && !p.boat && !p.carrying && !p.use && p.station < 0 && p.mode == PlayerMode::Walk;
    const float before = hands.net;
    hands.net = ready ? std::max(hands.net - kPlayerStep, 0.0f) : 0.0f;
    if (ready && pressed && before <= 0.0f) hands.net = kNetSeconds;
    constexpr float kMeets = kNetSeconds - kNetMeets;
    if (!(before > kMeets && hands.net <= kMeets && hands.net > 0.0f)) return;
    const glm::vec3 eye = p.position + glm::vec3(0.0f, kEyeHeight, 0.0f), way{std::sin(p.yaw) * std::cos(p.pitch), std::sin(p.pitch), std::cos(p.yaw) * std::cos(p.pitch)};
    std::vector<FindSpot> spots;
    sim.forage->near(sim, {p.position.x, p.position.z}, 6.0f, spots);
    const FindSpot* best = nullptr;
    float nearest = kNetWide;
    for (const FindSpot& s : spots) {
        if (!findType(s.kind).wild() || !present(sim, s)) continue;
        const FindNow now = findNow(sim, s, sim.sea->time());
        const glm::vec3 to = now.position - eye;
        const float off = glm::length(to - way * std::clamp(glm::dot(to, way), kNetNear, kNetFar));
        if (!now.away && off < nearest) nearest = off, best = &s;
    }
    for (const FindSpot& s : spots)
        if (&s != best && findType(s.kind).net && present(sim, s) && glm::length(findNow(sim, s, sim.sea->time()).position - eye - 1.6f * way) < 1.6f) startle(s, sim);
    if (best) take(id, *best, p.position, sim);
}

bool Adventure::forageOrder(uint8_t id, PlayerState& p, Order what, uint8_t which, std::span<const BoatState> boats, const SimulationWorld& sim) {
    if (what != Order::EatFind && what != Order::SellFind) return false;
    const size_t k = which & 0x7fu;
    if (k >= kFindKindCount || m_forage.basket[k] == 0) return true;
    const FindType& type = findType(static_cast<FindKind>(k));
    if (what == Order::EatFind) {
        if (type.meal <= 0.0f || p.use) return true;
        p.fed = std::max(p.fed, type.meal);
        --m_forage.basket[k];
        tell(EventKind::AteFind, id, static_cast<uint16_t>(k));
    } else {
        const glm::vec3 here = worldPose(p, boats).position;
        const auto island = sim.world->nearestIsland({here.x, here.z}, 100.0f);
        if (!island || !nearTownsperson(p, TownRole::Merchant, boats, sim)) return true;
        const int count = which & kAllOfThem ? m_forage.basket[k] : 1;
        const int pays = count * findPrice(static_cast<FindKind>(k), *island, sim, m_state.standings);
        m_forage.basket[k] = static_cast<uint8_t>(m_forage.basket[k] - count);
        m_state.gold += static_cast<uint32_t>(pays);
        tell(EventKind::SoldFinds, id, static_cast<uint16_t>(pays));
    }
    ++m_forage.revision;
    return true;
}

void Adventure::stepForaging(std::span<const Person> people, SimulationWorld& sim, float dt) {
    const size_t before = m_forage.picked.size();
    const double now = sim.sea->time();
    std::erase_if(m_forage.picked, [&](const Picked& p) { return p.until < now; });
    if (m_forage.picked.size() != before) ++m_forage.revision, showPicked(sim);
    if (m_forage.picked.size() != sim.picked.size()) showPicked(sim); // another world
    std::erase_if(m_state.startled, [&](const Startled& s) { return now > s.since + kShySeconds || now < s.since; });
    if (++m_looks % 6 == 0) // whoever runs scares them off
        for (const Person& person : people) {
            const PlayerState& p = *person.state;
            if (p.boat || std::hypot(p.velocity.x, p.velocity.z) < kTooFast) continue;
            std::vector<FindSpot> spots;
            sim.forage->near(sim, {p.position.x, p.position.z}, kShyOf + 2.0f, spots);
            for (const FindSpot& s : spots)
                if (findType(s.kind).net && present(sim, s) && glm::length(findNow(sim, s, now).position - p.position - glm::vec3(0.0f, 0.8f, 0.0f)) < kShyOf) startle(s, sim);
        }
    sim.startled = m_state.startled;
    std::erase_if(m_state.swarms, [&](Swarm& s) {
        const auto who = std::ranges::find(people, s.player, &Person::id);
        s.left -= dt;
        return s.left <= 0.0f || who == people.end() || who->state->mode == PlayerMode::Swim; // bees can't
    });
}

void Adventure::fillBasket() {
    for (size_t k = 0; k < kFindKindCount; ++k) m_forage.basket[k] = static_cast<uint8_t>(2 + k % 5), m_forage.book[k] = static_cast<uint16_t>(3 + k % 7);
    m_forage.pages = static_cast<uint8_t>((1u << bookPages().size()) - 1u);
    ++m_forage.revision;
}

} // namespace ocean
