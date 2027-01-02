#include "engine/items/Adventure.hpp"

#include "engine/crew/Crew.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

// The part of an Adventure that has to do with fish: rods from the rack, what is caught, the fire, the chest.
namespace ocean {

namespace {
constexpr float kDone = 0.92f, kBurnt = 1.65f; // of the cooking time
constexpr float kShared = 4.0f;                // kg: enough for everybody near
constexpr float kMealSeconds = 180.0f;

const Fitting* nearest(const PlayerState& p, std::span<const FittedBoat> ships, auto&& which) {
    const auto ship = std::ranges::find(ships, p.boat, &FittedBoat::boat);
    if (!p.boat || ship == ships.end()) return nullptr;
    const Fitting* best = nullptr;
    float distance = 3.4f;
    for (const Fitting& f : ship->fittings)
        if (const float d = glm::length(f.position - p.position); d < distance && f.spec().furniture() && which(f, kPieces[static_cast<size_t>(f.spec().piece)].kind)) best = &f, distance = d;
    return best;
}
} // namespace

const Fitting* rackInReach(const PlayerState& p, std::span<const FittedBoat> ships) {
    return nearest(p, ships, [](const Fitting&, Furniture kind) { return kind == Furniture::RodRack; });
}
const Fitting* chestInReach(const PlayerState& p, std::span<const FittedBoat> ships, uint16_t chest) {
    return nearest(p, ships, [&](const Fitting& f, Furniture kind) { return holdsFish(kind) && f.worth == chest; });
}

uint16_t fishOffer(const ItemState& fish, const Island& island, std::span<const Glut> gluts, std::span<const Standing> standings) {
    if (!fish.spec().isFish()) return 0;
    const auto glut = std::ranges::find_if(gluts, [&](const Glut& g) { return g.cellX == island.cellX && g.cellZ == island.cellZ && g.type == fish.type; });
    const float price = static_cast<float>(fishPrice(fish.spec().fishKind(), fish.worth)) * (glut != gluts.end() && glut->count < 0 ? std::pow(0.92f, static_cast<float>(-glut->count)) : 1.0f);
    return static_cast<uint16_t>(std::max(std::lround(price), 1l) * (100 + premiumFor(regardOf(standings, island))) / 100);
}

std::vector<uint8_t> Adventure::rodsOut() const {
    std::vector<uint8_t> out;
    for (const auto& [id, rod] : m_rods) out.push_back(rod);
    for (const ItemState& i : m_state.items) // somebody has put it down
        if (i.spec().gear == Tool::Rod) out.push_back(static_cast<uint8_t>(i.spec().kind + 1));
    return out;
}

void Adventure::giveTackle() {
    for (uint8_t& n : m_tackle.rods) n = std::max<uint8_t>(n, 1);
    m_tackle.bobbers = (1u << kBobberCount) - 1u;
    ++m_tackle.revision;
}

void Adventure::modifyHeld(uint8_t id, uint16_t worth) {
    for (ItemState& item : m_state.items)
        if (item.holder == id) item.worth = worth;
}
void Adventure::hand(uint8_t id, uint8_t type, uint16_t worth) {
    const auto who = std::ranges::find(m_crew, id, &Person::id);
    if (who == m_crew.end() || who->state->carrying) return;
    if (ItemState* item = spawn(type, who->state->position, who->state->boat, worth)) item->holder = id, who->state->carrying = static_cast<uint8_t>(type + 1);
}
void Adventure::fillBook() {
    for (size_t i = 0; i < kFishKindCount; ++i) {
        const auto kind = static_cast<FishKind>(i);
        m_tackle.book[i] = {static_cast<uint16_t>(1 + i % 5), packFish(middlingWeight(kind))};
    }
    ++m_tackle.revision;
}

bool Adventure::angle(uint8_t id, PlayerState& p, const PlayerInput& in, Hands& hands, std::span<const BoatState> boats) {
    const float charged = std::exchange(hands.charge, p.charge);
    if (p.use || !p.rod || p.tool != Tool::Rod || p.carrying) {
        if (p.lineOut) m_fishing.bringIn(id), p.lineOut = false;
        return false;
    }
    if (p.lineOut) {
        if (in.buttons & (buttons::Use | buttons::Grab)) m_fishing.bringIn(id), p.lineOut = false; // enough for today
        return true;
    }
    if (charged > 0.06f && !(in.buttons & buttons::Act) && p.station < 0 && p.mode == PlayerMode::Walk) m_fishing.cast(id, p, charged, boats);
    return p.lineOut;
}

bool Adventure::tackleOrder(uint8_t id, PlayerState& p, Order what, uint8_t which, std::span<const BoatState> boats, const SimulationWorld& sim) {
    switch (what) {
    case Order::TakeRod:
        if (which >= kRodCount || p.lineOut || p.carrying || !rackInReach(p, m_ships)) return true;
        if (!p.rod && !p.pack.anything && p.pack.full()) return tell(EventKind::PackFull, id, gearItem(Tool::Rod, which)), true;
        m_rods.erase(id); // the one they have goes back
        if (rodsInRack(m_tackle, rodsOut())[which] == 0) {
            if (p.rod) m_rods[id] = p.rod;
            tell(EventKind::RodsAllOut, id, which);
            return true;
        }
        if (!p.pack.anything) {
            if (const auto old = p.pack.find(Tool::Rod)) p.pack.slots[*old] = static_cast<uint8_t>(gearItem(Tool::Rod, which) + 1);
            else p.pack.add(gearItem(Tool::Rod, which));
        }
        p.rod = m_rods[id] = static_cast<uint8_t>(which + 1);
        return true;
    case Order::ChooseBobber:
        if (which < kBobberCount && !p.lineOut && m_tackle.has(static_cast<BobberKind>(which))) p.bobber = which;
        return true;
    case Order::BuyRod:
    case Order::BuyBobber: {
        const bool rod = what == Order::BuyRod;
        if (which >= (rod ? kRodCount : kBobberCount) || !nearTownsperson(p, TownRole::Merchant, boats, sim)) return true;
        const uint16_t price = rod ? rodType(static_cast<RodKind>(which)).price : bobberType(static_cast<BobberKind>(which)).price;
        if (price == 0 || (rod ? m_tackle.rods[which] >= 9 : m_tackle.has(static_cast<BobberKind>(which)))) return true;
        const auto value = static_cast<uint16_t>(which | (rod ? 0 : kIsBobber));
        if (m_state.gold < price) return tell(EventKind::CannotAfford, id, value), true;
        m_state.gold -= price;
        if (rod) ++m_tackle.rods[which];
        else m_tackle.bobbers = static_cast<uint16_t>(m_tackle.bobbers | 1u << which);
        ++m_tackle.revision;
        tell(EventKind::BoughtTackle, id, value);
        return true;
    }
    case Order::TakeStowed: {
        if (which >= m_tackle.larder.size() || p.carrying || p.station >= 0 || p.lineOut) return true;
        const Stowed fish = m_tackle.larder[which];
        if (!chestInReach(p, m_ships, fish.chest)) return true;
        if (ItemState* item = spawn(fish.type, arms(p), p.boat, fish.worth)) {
            item->holder = id;
            p.carrying = static_cast<uint8_t>(fish.type + 1);
            p.tool = Tool::Hands;
            m_tackle.larder.erase(m_tackle.larder.begin() + which);
            ++m_tackle.revision;
        }
        return true;
    }
    case Order::Eat: eat(id, p, boats); return true;
    default: return false;
    }
}

void Adventure::stowFish(uint8_t id, PlayerState& p, uint16_t fitting) {
    FittedBoat* ship = shipOf(p.boat);
    const auto fish = std::ranges::find(m_state.items, id, &ItemState::holder);
    if (!ship || fish == m_state.items.end() || !fish->spec().isFish()) return;
    const auto chest = std::ranges::find(ship->fittings, fitting, &Fitting::id);
    if (chest == ship->fittings.end()) return;
    if (m_tackle.larder.size() >= kMaxStowed || (chest->worth && stowedIn(m_tackle, chest->worth) >= kChestRoom)) return tell(EventKind::ChestFull, id);
    if (!chest->worth) { // its number goes wherever the chest goes, and the fish with it
        chest->worth = m_nextChest;
        m_nextChest = static_cast<uint16_t>(m_nextChest % 0xffff + 1);
        changed(*ship);
    }
    m_tackle.larder.push_back({chest->worth, fish->type, fish->worth});
    ++m_tackle.revision;
    m_state.items.erase(fish);
    p.carrying = 0;
}

void Adventure::stockGalley(size_t cooked) {
    if (m_ships.empty()) return;
    FittedBoat& ship = m_ships.front();
    const auto chest = std::ranges::find_if(ship.fittings, [](const Fitting& f) { return f.spec().furniture() && kPieces[static_cast<size_t>(f.spec().piece)].kind == Furniture::IceBox; });
    if (chest == ship.fittings.end()) return;
    if (!chest->worth) chest->worth = m_nextChest++, changed(ship);
    for (size_t i = 0; i < cooked; ++i) m_tackle.larder.push_back({chest->worth, fishItem(FishKind::Cod), packFish(3.0f, Doneness::Cooked)});
    ++m_tackle.revision;
}

bool Adventure::dishUp() {
    const auto fish = std::ranges::find_if(m_tackle.larder, [](const Stowed& f) { return fishDone(f.worth) == Doneness::Cooked; });
    if (fish == m_tackle.larder.end()) return false;
    m_tackle.larder.erase(fish);
    ++m_tackle.revision;
    return true;
}

void Adventure::takeOffTheFire(uint8_t id, PlayerState& p, float done) {
    const auto fish = std::ranges::find(m_state.items, id, &ItemState::holder);
    if (!p.carrying || fish == m_state.items.end() || !fish->spec().isFish()) return;
    const auto kind = static_cast<uint16_t>(fish->spec().fish);
    const bool twice = fishDone(fish->worth) == Doneness::Cooked;
    if (done > kBurnt || (twice && done > 0.6f)) {
        fish->worth = packFish(fishWeight(fish->worth), Doneness::Burnt);
        tell(EventKind::BurntFish, id, kind);
    } else if (twice) return;
    else if (done > kDone) {
        fish->worth = packFish(fishWeight(fish->worth), Doneness::Cooked);
        tell(EventKind::CookedFish, id, kind);
    } else tell(EventKind::StillRaw, id, kind);
}

void Adventure::eat(uint8_t id, PlayerState& p, std::span<const BoatState> boats) {
    const auto fish = std::ranges::find(m_state.items, id, &ItemState::holder);
    if (p.use || !p.carrying || fish == m_state.items.end()) return;
    const float meal = fish->spec().meal; // from the oven: there is always enough for everybody
    if (meal <= 0.0f && (!fish->spec().isFish() || fishDone(fish->worth) == Doneness::Raw)) return;
    const bool good = meal > 0.0f || fishDone(fish->worth) == Doneness::Cooked, shared = good && (meal > 0.0f || fishWeight(fish->worth) >= kShared);
    const float lasts = meal > 0.0f ? meal : good ? kMealSeconds : 10.0f;
    p.fed = std::max(p.fed, lasts);
    bool company = false;
    if (shared)
        for (const Person& other : m_crew)
            if (other.id != id && glm::length(worldPose(*other.state, boats).position - worldPose(p, boats).position) < 9.0f) other.state->fed = std::max(other.state->fed, lasts), company = true;
    tell(company ? EventKind::SharedMeal : EventKind::Ate, id, meal > 0.0f ? static_cast<uint16_t>(kWasMeal | fish->type) : static_cast<uint16_t>(fish->spec().fish | (good ? 0 : 0x100)));
    m_state.items.erase(fish);
    p.carrying = 0;
}

void Adventure::stepFishing(std::span<const Person> people, std::span<const BoatState> boats, SimulationWorld& sim, float dt) {
    m_crew.assign(people.begin(), people.end());
    std::vector<Fishing::Angler> anglers;
    m_rods.clear();
    for (const Person& p : people) {
        anglers.push_back({p.id, p.state});
        if (p.state->rod && !isHand(p.id)) m_rods[p.id] = p.state->rod; // hired hands bring their own
    }
    m_fishing.step(anglers, boats, sim, dt);
    for (const Fishing::News& n : m_fishing.news) tell(EventKind::LineLost, n.player, static_cast<uint16_t>(n.what));
    for (const Fishing::Landed& l : m_fishing.landed) {
        const auto who = std::ranges::find(people, l.player, &Person::id);
        if (who == people.end()) continue;
        PlayerState& p = *who->state;
        const uint16_t worth = packFish(l.weight);
        CatchRecord spare; // what the hired hands catch is not for the book
        CatchRecord& record = isHand(l.player) ? spare : m_tackle.book[static_cast<size_t>(l.kind)];
        const bool first = record.count == 0, best = worth > record.best;
        record.count = static_cast<uint16_t>(std::min(record.count + 1, 0xffff));
        record.best = std::max(record.best, worth);
        if (!isHand(l.player)) ++m_tackle.revision;
        if (!isHand(l.player)) tell(EventKind::Caught, l.player, static_cast<uint16_t>(static_cast<uint16_t>(l.kind) | (first ? kFirstOfItsKind : 0) | (best && !first ? kHeaviestYet : 0)));
        if (ItemState* item = spawn(fishItem(l.kind), arms(p), p.boat, worth); item && !p.carrying) {
            item->holder = l.player;
            item->yaw = p.yaw;
            p.carrying = static_cast<uint8_t>(item->type + 1);
            p.tool = Tool::Hands;
        }
    }
    // A fish that gets back into the sea is gone
    for (auto it = m_state.items.begin(); it != m_state.items.end();) {
        const bool home = !it->holder && !it->boat && it->spec().isFish() && fishDone(it->worth) == Doneness::Raw && it->position.y < sim.sea->height({it->position.x, it->position.z}) - 0.02f;
        if (home) tell(EventKind::Released, 0, static_cast<uint16_t>(it->spec().fish));
        it = home ? m_state.items.erase(it) : std::next(it);
    }
    m_state.lines = m_fishing.lines();
    m_state.strays = m_fishing.strays();
}

} // namespace ocean
