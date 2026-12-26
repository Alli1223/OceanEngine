#include "engine/items/Adventure.hpp"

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

glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
glm::vec3 ahead(float yaw) { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }

struct Tier {
    const char* chest;
    int least, most; // gold
};
constexpr std::array<Tier, 3> kTiers{{{"castaway-chest", 40, 80}, {"seafarer-chest", 120, 220}, {"captain-chest", 300, 500}}};

template <class T> void keepLast(std::vector<T>& list, size_t limit) {
    if (list.size() > limit) list.erase(list.begin(), list.end() - static_cast<std::ptrdiff_t>(limit));
}

} // namespace

std::string townspersonName(const Townsperson& person) {
    constexpr std::array kNames{"Old Marlow", "Nan Pettigrew", "Silas Wick", "Greta Hawk", "Barnaby Finch", "Mother Teasel", "Jory Penhale", "Ida Crabtree"};
    return kNames[person.seed % kNames.size()];
}

uint16_t salePrice(const ItemState& item) { return item.spec().treasure ? item.worth : uint16_t{0}; }

std::shared_ptr<const IslandLayout> villageAround(glm::vec3 p, const SimulationWorld& sim) {
    const auto island = sim.world->nearestIsland(flat(p), 100.0f);
    return island && island->village ? sim.colliders->layoutIfReady(*island) : nullptr;
}

std::optional<Interaction> findInteraction(uint8_t player, const PlayerState& state, std::span<const ItemState> items, std::span<const BoatState> boats, const SimulationWorld& sim) {
    if (state.station >= 0 || state.mode == PlayerMode::Climb) return std::nullopt;
    const PlayerPose pose = worldPose(state, boats);
    const glm::vec3 eye = pose.position + glm::vec3(0.0f, kEyeHeight, 0.0f);
    const glm::vec3 look{std::cos(state.pitch) * std::sin(pose.yaw), std::sin(state.pitch), std::cos(state.pitch) * std::cos(pose.yaw)};
    auto aimAt = [&](glm::vec3 p) { return glm::dot(look, glm::normalize(p - eye + glm::vec3(0.0f, 1e-3f, 0.0f))); };

    const auto held = std::ranges::find_if(items, [&](const ItemState& i) { return i.holder == player; });
    const bool full = state.carrying != 0;
    if (!state.boat)
        if (const auto village = villageAround(pose.position, sim))
            for (size_t i = 0; i < village->people.size(); ++i) {
                const Townsperson& t = village->people[i];
                const float aim = aimAt(t.position + glm::vec3(0.0f, 1.1f, 0.0f));
                if (glm::length(t.position - pose.position) > kTalkReach || aim < 0.45f) continue;
                const auto target = static_cast<uint16_t>(kTownsperson | i);
                if (full && held != items.end() && salePrice(*held) > 0) return Interaction{Interaction::Kind::Sell, target, aim};
                if (!full) return Interaction{Interaction::Kind::AskForMap, target, aim};
            }
    if (full) return Interaction{Interaction::Kind::PutDown, 0, 1.0f};

    std::optional<Interaction> best;
    float score = 0.35f;
    for (const ItemState& item : items) {
        if (item.holder) continue;
        const glm::vec3 p = worldPosition(item, boats) + glm::vec3(0.0f, 0.5f * item.spec().height, 0.0f), d = p - pose.position;
        const float reach = kItemReach + (state.mode == PlayerMode::Swim ? 0.5f : 0.0f), distance = glm::length(flat(d));
        if (distance > reach || d.y < -1.3f || d.y > 2.1f) continue;
        const float aim = aimAt(p), s = aim - 0.12f * distance + (distance < 0.7f ? 0.5f : 0.0f); // at one's feet it is out of sight
        if (s < score) continue;
        score = s;
        best = Interaction{item.spec().use == ItemUse::Read ? Interaction::Kind::Read : Interaction::Kind::PickUp, item.id, aim};
    }
    return best;
}

void Adventure::newWorld() {
    const uint32_t gold = m_state.gold;
    m_state = {};
    m_state.gold = gold;
    m_hands.clear();
    m_visited.clear();
    m_boats.clear();
    m_sinceLook = 1e9f;
}

void Adventure::tell(EventKind kind, uint8_t player, uint16_t value) {
    m_state.events.push_back({m_nextEvent++, kind, player, value});
    keepLast(m_state.events, kMaxEvents);
}

ItemState* Adventure::spawn(uint8_t type, glm::vec3 position, uint16_t boat, uint16_t worth) {
    if (m_state.items.size() >= kMaxItems) { // the oldest thing lying ashore or adrift makes room, then the oldest of all
        auto old = std::ranges::find_if(m_state.items, [](const ItemState& i) { return !i.holder && !i.boat; });
        if (old == m_state.items.end()) old = std::ranges::find_if(m_state.items, [](const ItemState& i) { return !i.holder; });
        if (old == m_state.items.end()) return nullptr;
        m_state.items.erase(old);
    }
    ItemState item;
    do {
        item.id = m_nextItem;
        m_nextItem = static_cast<uint16_t>(m_nextItem % (kTownsperson - 1) + 1);
    } while (std::ranges::any_of(m_state.items, [&](const ItemState& i) { return i.id == item.id; }));
    item.type = type;
    item.boat = boat;
    item.worth = worth;
    item.position = position;
    item.yaw = m_rng.range(0.0f, glm::two_pi<float>());
    m_state.items.push_back(item);
    return &m_state.items.back();
}

glm::vec3 Adventure::arms(const PlayerState& p) const { return p.position + ahead(p.yaw) * 0.5f + glm::vec3(0.0f, 0.62f, 0.0f); }

void Adventure::drop(uint8_t id, PlayerState& p, std::span<const BoatState> boats, const SimulationWorld& sim) {
    for (ItemState& item : m_state.items)
        if (item.holder == id) {
            item.holder = 0;
            item.boat = p.boat;
            item.yaw = p.yaw;
            item.velocity = glm::vec3(p.velocity.x, 0.0f, p.velocity.z) * 0.5f;
            const glm::vec3 from = p.position + glm::vec3(0.0f, 0.55f, 0.0f);
            letGo(item, from, from + ahead(p.yaw) * (0.45f + item.spec().radius), {boats, m_motions, *sim.sea, *sim.world, *sim.colliders});
        }
    p.carrying = 0;
}

void Adventure::leave(uint8_t id) {
    for (ItemState& item : m_state.items)
        if (item.holder == id) item.holder = 0; // falls where they stood
    m_hands.erase(id);
}

void Adventure::act(uint8_t id, PlayerState& p, const PlayerInput& in, std::span<const BoatState> boats, SimulationWorld& sim) {
    Hands& hands = m_hands[id];
    const bool pressed = (in.buttons & buttons::Act) && !hands.acting;
    hands.acting = (in.buttons & buttons::Act) != 0;

    if (p.carrying && pressed && p.station < 0) { // throw it
        for (ItemState& item : m_state.items)
            if (item.holder == id) {
                const ItemType& type = item.spec();
                drop(id, p, boats, sim);
                item.velocity = glm::vec3(p.velocity.x, 0.0f, p.velocity.z) + type.throwSpeed * (ahead(p.yaw) * std::cos(p.pitch) + glm::vec3(0.0f, std::sin(p.pitch) + 0.45f, 0.0f));
                break;
            }
        return;
    }
    if (in.buttons & buttons::Grab) {
        const auto what = findInteraction(id, p, m_state.items, boats, sim);
        if (what && (what->target == in.target || (in.target == 0 && p.carrying))) {
            const glm::vec2 here = flat(worldPose(p, boats).position);
            const auto item = std::ranges::find(m_state.items, in.target, &ItemState::id);
            switch (in.target == 0 ? Interaction::Kind::PutDown : what->kind) {
            case Interaction::Kind::PutDown: drop(id, p, boats, sim); break;
            case Interaction::Kind::PickUp:
                item->holder = id;
                p.carrying = static_cast<uint8_t>(item->type + 1);
                p.tool = Tool::Hands;
                break;
            case Interaction::Kind::Read:
                if (giveMap(0, id, here, sim, true)) m_state.items.erase(item);
                break;
            case Interaction::Kind::AskForMap: giveMap(m_rng.chance(0.3f) ? 2 : 1, id, here, sim); break;
            case Interaction::Kind::Sell:
                for (auto it = m_state.items.begin(); it != m_state.items.end(); ++it)
                    if (it->holder == id) {
                        const uint16_t price = salePrice(*it);
                        m_state.gold += price;
                        tell(EventKind::Sold, id, price);
                        m_state.items.erase(it);
                        break;
                    }
                p.carrying = 0;
                break;
            }
        }
    }
    if (p.acting && p.tool == Tool::Shovel && !p.boat) {
        hands.dig += kPlayerStep;
        if (hands.dig >= kDigSeconds) {
            hands.dig = 0.0f;
            strike(id, p, sim);
        }
    } else {
        hands.dig = 0.0f;
    }
}

void Adventure::strike(uint8_t id, const PlayerState& p, const SimulationWorld& sim) {
    const glm::vec2 at = flat(p.position + ahead(p.yaw) * 1.0f);
    const float ground = sim.world->height(at);
    if (std::abs(ground - p.position.y) > 0.9f || ground < 0.15f) return; // on planks, or under water
    auto hole = std::ranges::find_if(m_state.holes, [&](const Hole& h) { return glm::length(flat(h.position) - at) < 1.4f; });
    if (hole == m_state.holes.end()) {
        m_state.holes.push_back({{at.x, ground, at.y}, 0});
        keepLast(m_state.holes, kMaxHoles);
        hole = m_state.holes.end() - 1;
    }
    if (hole->depth > kDigStrokes) return;
    ++hole->depth;
    if (hole->depth < kDigStrokes) return;
    const auto hunt = std::ranges::find_if(m_state.hunts, [&](const Hunt& h) { return glm::length(h.spot - flat(hole->position)) < kDigReach; });
    if (hunt == m_state.hunts.end()) {
        if (hole->depth == kDigStrokes) tell(EventKind::NothingHere, id);
        hole->depth = kDigStrokes + 1;
        return;
    }
    const Tier& tier = kTiers[hunt->tier % kTiers.size()];
    if (ItemState* chest = spawn(itemType(tier.chest), hole->position + glm::vec3(0.0f, 0.15f, 0.0f), 0, static_cast<uint16_t>(m_rng.rangeInt(tier.least, tier.most)))) {
        const glm::vec3 to = p.position - hole->position;
        chest->velocity = glm::vec3(0.5f * to.x, 3.6f, 0.5f * to.z);
        chest->yaw = p.yaw + glm::pi<float>();
    }
    hole->depth = kDigStrokes + 1;
    tell(EventKind::TreasureFound, id, hunt->tier);
    m_state.hunts.erase(hunt);
}

// Open, level ground that somebody can stand on and dig in.
std::optional<glm::vec2> Adventure::treasureSpot(const Island& island, SimulationWorld& sim) {
    const auto layout = sim.colliders->layout(island);
    for (int attempt = 0; attempt < 300; ++attempt) {
        const float r = 1.1f * island.radius * std::sqrt(m_rng.uniform()), a = m_rng.range(0.0f, glm::two_pi<float>());
        const glm::vec2 p = island.center + glm::vec2(std::cos(a), std::sin(a)) * r;
        const float h = sim.world->height(island, p);
        if (h < 1.3f || h > 24.0f || sim.world->normal(island, p).y < 0.94f || (attempt < 200 && sim.world->forest(island, p) > 0.55f)) continue;
        if (std::ranges::any_of(layout->clearings, [&](const glm::vec3& c) { return glm::length(glm::vec2(c) - p) < c.z + 2.0f; })) continue;
        sim.colliders->prefetch(p, true);
        std::vector<Solid> solids;
        sim.colliders->gather(p, 1.6f, solids);
        if (solids.empty()) return p;
    }
    return std::nullopt;
}

bool Adventure::giveMap(uint8_t tier, uint8_t player, glm::vec2 from, SimulationWorld& sim, bool here) {
    if (m_state.hunts.size() >= kMaxHunts) {
        tell(EventKind::TooManyMaps, player);
        return false;
    }
    std::vector<Island> islands;
    sim.world->islandsInBox(from - 3600.0f, from + 3600.0f, islands);
    auto distance = [&](const Island& i) { return std::max(glm::length(i.center - from) - i.radius, 0.0f); };
    std::erase_if(islands, [&](const Island& i) {
        return std::abs(i.cellX) > 30000 || std::abs(i.cellZ) > 30000 || std::ranges::any_of(m_state.hunts, [&](const Hunt& h) { return h.cellX == i.cellX && h.cellZ == i.cellZ; }) ||
               (!here && distance(i) < 150.0f);
    });
    std::ranges::sort(islands, {}, distance);
    // Bottles tell of the island they wash up on; seafarers hide things close by, captains further off.
    const size_t first = here ? 0 : std::min<size_t>(tier >= 2 ? 3 : 0, islands.size() / 2), range = here ? 1 : 3;
    if (!here && first < islands.size()) std::swap(islands[first], islands[std::min(first + static_cast<size_t>(m_rng.rangeInt(0, static_cast<int>(range) - 1)), islands.size() - 1)]);
    for (size_t i = first; i < std::min(first + 6, islands.size()); ++i) {
        const auto spot = treasureSpot(islands[i], sim);
        if (!spot) continue;
        const uint16_t id = m_nextHunt++;
        m_state.hunts.push_back({id, static_cast<int16_t>(islands[i].cellX), static_cast<int16_t>(islands[i].cellZ), *spot, tier});
        tell(here ? EventKind::MapInBottle : EventKind::MapFromTrader, player, id);
        return true;
    }
    tell(EventKind::NoMapsLeft, player);
    return false;
}

// Every island people come near has a message in a bottle, on the beach on their side.
void Adventure::washUpBottle(const Island& island, glm::vec2 visitor, SimulationWorld& sim) {
    const glm::vec2 to = visitor - island.center;
    const float base = std::atan2(to.y, to.x);
    for (int attempt = 0; attempt < 24; ++attempt) {
        const float a = base + (m_rng.chance(0.5f) ? 1.0f : -1.0f) * m_rng.range(0.2f, 0.75f);
        const glm::vec2 out{std::cos(a), std::sin(a)};
        float r = 1.7f * island.radius;
        while (r > 0.0f && sim.world->height(island, island.center + out * r) < 1.35f) r -= 1.0f;
        const glm::vec2 p = island.center + out * r;
        if (r <= 0.0f || sim.world->normal(island, p).y < 0.93f) continue;
        sim.colliders->prefetch(p, true);
        std::vector<Solid> solids;
        sim.colliders->gather(p, 1.0f, solids);
        if (!solids.empty()) continue;
        spawn(itemType("bottle"), {p.x, sim.world->height(p) + 0.02f, p.y});
        return;
    }
}

void Adventure::step(std::span<const Person> people, std::span<const BoatState> boats, SimulationWorld& sim, float dt) {
    m_motions.clear();
    for (const BoatState& boat : boats) {
        const auto [it, fresh] = m_boats.try_emplace(boat.id);
        Before& b = it->second;
        if (fresh || glm::length(boat.position - b.position) > 5.0f) b = {boat.velocity, boat.spin, {}, {}, boat.position};
        const float ease = 1.0f - std::exp(-12.0f * dt);
        auto limited = [](glm::vec3 v, float most) { const float l = glm::length(v); return l > most ? v * (most / l) : v; };
        b.acceleration += (limited((boat.velocity - b.velocity) / dt, 14.0f) - b.acceleration) * ease;
        b.twist += (limited((boat.spin - b.spin) / dt, 2.0f) - b.twist) * ease;
        b.velocity = boat.velocity;
        b.spin = boat.spin;
        b.position = boat.position;
        m_motions.push_back({boat.id, b.acceleration, b.twist});
    }

    const ItemEnvironment env{boats, m_motions, *sim.sea, *sim.world, *sim.colliders};
    for (ItemState& item : m_state.items) {
        if (item.holder) {
            const auto who = std::ranges::find(people, item.holder, &Person::id);
            if (who != people.end()) { // follows them about
                item.boat = who->state->boat;
                item.position = arms(*who->state);
                item.velocity = who->state->velocity;
                item.yaw = who->state->yaw;
                continue;
            }
            item.holder = 0;
        }
        if (!item.boat) { // the world only exists around people
            const glm::vec2 p = flat(item.position);
            if (std::ranges::none_of(people, [&](const Person& w) { return glm::length(flat(worldPose(*w.state, boats).position) - p) < 220.0f; })) continue;
            if (item.velocity != glm::vec3(0.0f) || item.position.y < 2.5f) sim.prefetch(item.position);
        }
        stepItem(item, env, dt);
    }
    separateItems(m_state.items);

    m_sinceLook += dt;
    if (m_sinceLook > 1.0f) {
        m_sinceLook = 0.0f;
        for (const Person& person : people) {
            const glm::vec2 p = flat(worldPose(*person.state, boats).position);
            const auto island = sim.world->nearestIsland(p, 250.0f);
            if (island && m_visited.insert(island->id()).second) washUpBottle(*island, p, sim);
        }
    }
}

} // namespace ocean
