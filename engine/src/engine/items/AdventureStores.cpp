#include "engine/items/Adventure.hpp"

#include <algorithm>

// The part of an Adventure that has to do with what the ship lives on: meals and planks.
namespace ocean {

void Adventure::setStores(uint16_t food, uint16_t wood) { m_state.stores = {.have = {food, wood}, .fresh = false}; }

uint16_t Adventure::roomFor(Provision kind) const {
    const int room = m_room.of(static_cast<size_t>(kind)) - m_state.stores.of(kind);
    return static_cast<uint16_t>(std::max(room, 0));
}

// As much of it as there is room for. False: for none at all
bool Adventure::layIn(uint8_t id, Worth what, EventKind news) {
    const uint16_t units = std::min(what.units, roomFor(what.kind));
    if (units == 0) return tell(EventKind::StoresFull, id, static_cast<uint16_t>(what.kind)), false;
    m_state.stores.of(what.kind) = static_cast<uint16_t>(m_state.stores.of(what.kind) + units);
    m_state.stores.fresh = false;
    tell(news, id, static_cast<uint16_t>(static_cast<uint16_t>(what.kind) << 8 | std::min<uint16_t>(units, 0xff)));
    return true;
}

bool Adventure::useUp(Provision kind, uint16_t units) {
    uint16_t& left = m_state.stores.of(kind);
    if (left < units || units == 0) return false;
    const int low = m_room.of(static_cast<size_t>(kind)) / 5, before = left;
    left = static_cast<uint16_t>(left - units);
    m_state.stores.fresh = false;
    if (left == 0) tell(EventKind::StoresLow, 0, static_cast<uint16_t>(kNoneLeft | static_cast<uint16_t>(kind)));
    else if (before > low && left <= low) tell(EventKind::StoresLow, 0, static_cast<uint16_t>(kind));
    return true;
}

void Adventure::shelve(uint8_t id, PlayerState& p) { // what is in their arms
    const auto item = std::ranges::find(m_state.items, id, &ItemState::holder);
    if (item == m_state.items.end()) return;
    if (const Worth worth = provisionsIn(item->type, item->worth); worth.units == 0 || !layIn(id, worth, EventKind::StoresLaidIn)) return;
    m_state.items.erase(item);
    p.carrying = 0;
}

bool Adventure::storesOrder(uint8_t id, PlayerState& p, Order what, uint8_t which, std::span<const BoatState> boats, const SimulationWorld& sim) {
    switch (what) {
    case Order::BuyStores: {
        if (which >= kProvisions || !nearTownsperson(p, TownRole::Merchant, boats, sim)) return true;
        const auto kind = static_cast<Provision>(which);
        const uint16_t units = std::min(provisionInfo(kind).lot, roomFor(kind)), price = lotPrice(kind, units);
        if (units && m_state.gold < price) return tell(EventKind::CannotAfford, id, 0), true;
        if (layIn(id, {kind, units}, EventKind::StoresBought)) m_state.gold -= price;
        return true;
    }
    case Order::UseAsStores: { // goods in the ship's store
        const auto stored = std::ranges::find(m_state.store, which, &Stored::type);
        const Worth worth = provisionsIn(which);
        if (!p.boat || stored == m_state.store.end() || stored->count == 0 || worth.units == 0 || !layIn(id, worth, EventKind::StoresLaidIn)) return true;
        if (--stored->count == 0) m_state.store.erase(stored);
        return true;
    }
    case Order::EatStores:
        if (!p.boat || p.carrying || p.station >= 0 || p.use || !useUp(Provision::Food)) return true;
        p.fed = std::max(p.fed, kRationSeconds);
        tell(EventKind::AteStores, id, m_state.stores.of(Provision::Food));
        return true;
    default: return false;
    }
}

} // namespace ocean
