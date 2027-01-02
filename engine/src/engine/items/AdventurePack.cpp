#include "engine/items/Adventure.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <algorithm>
#include <cmath>

// What people have with them: picked up, put down, bought and sold.
namespace ocean {

namespace {
glm::vec3 ahead(float yaw) { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }
} // namespace

// Into somebody's pack. Nobody has more than one rod: that is what the rack is for
bool Adventure::pocket(uint8_t id, PlayerState& p, uint8_t type) {
    if (itemTypes()[type].gear == Tool::Rod && p.pack.find(Tool::Rod)) return tell(EventKind::HasRod, id, type), false;
    if (!p.pack.add(type)) return tell(EventKind::PackFull, id, type), false;
    return true;
}

ItemState* Adventure::layDown(const PlayerState& p, uint8_t type, std::span<const BoatState> boats, const SimulationWorld& sim) {
    ItemState* item = spawn(type, arms(p), p.boat);
    if (!item) return nullptr;
    item->yaw = p.yaw;
    item->velocity = glm::vec3(p.velocity.x, 0.0f, p.velocity.z) * 0.5f;
    const glm::vec3 from = p.position + glm::vec3(0.0f, 0.55f, 0.0f);
    letGo(*item, from, from + ahead(p.yaw) * (0.45f + item->spec().radius), {boats, m_motions, *sim.sea, *sim.world, *sim.colliders});
    return item;
}

void Adventure::handleGear(uint8_t id, PlayerState& p, Order what, uint8_t which, uint16_t extra, GearShop shop, std::span<const BoatState> boats, const SimulationWorld& sim) {
    if (what == Order::BuyGear) {
        if (which >= itemTypes().size()) return;
        const ItemType& type = itemTypes()[which];
        if (!type.packed() || type.cost == 0 || shop == GearShop::None || (shop == GearShop::Basics && !type.market)) return;
        const bool rod = type.gear == Tool::Rod, toRack = rod && (p.pack.find(Tool::Rod) || p.pack.full());
        if (rod && m_tackle.rods[type.kind] >= 9) return;
        if (m_state.gold < type.cost) return tell(EventKind::CannotAfford, id, which);
        if (!toRack && !pocket(id, p, which)) return;
        m_state.gold -= type.cost;
        if (rod) ++m_tackle.rods[type.kind], ++m_tackle.revision;
        if (type.gear == Tool::Weapon) ownWeapon(type.kind);
        return tell(EventKind::BoughtGear, id, static_cast<uint16_t>(which | (toRack ? kIntoTheRack : 0)));
    }
    // The others are about one place in the pack, and what the player saw there
    const ItemType* type = p.pack.at(which);
    if (!type) return;
    const auto index = static_cast<uint8_t>(p.pack.slots[which] - 1u);
    if (what == Order::PackMove) {
        if (extra < kPackSlots) std::swap(p.pack.slots[which], p.pack.slots[extra]);
        return;
    }
    if (extra != index || (type->gear == Tool::Rod && p.lineOut)) return;
    if (what == Order::PackDrop) {
        if (!layDown(p, index, boats, sim)) return;
    } else if (what == Order::PackStow) {
        if (!p.boat) return;
        if (type->gear != Tool::Rod && !stow(index)) return tell(EventKind::StoreFull, id, index); // a rod goes back in the rack
    } else { // SellGear
        if (shop == GearShop::None || gearReturn(index) == 0) return;
        if (type->gear == Tool::Rod && m_tackle.rods[type->kind] > 0) --m_tackle.rods[type->kind], ++m_tackle.revision;
        m_state.gold += gearReturn(index);
        tell(EventKind::SoldGear, id, gearReturn(index));
    }
    p.pack.slots[which] = 0;
}

// The first of its kind comes with something to shoot
void Adventure::ownWeapon(uint8_t weapon) {
    Arsenal& own = m_state.arsenal;
    if (own.owns(weapon)) return;
    own.weapons[weapon] = {.owned = true};
    const Ammo ammo = weapons()[weapon].ammo;
    uint16_t& left = own.ammo[static_cast<size_t>(ammo)];
    left = std::min<uint16_t>(static_cast<uint16_t>(left + ammoType(ammo).bundle), kMostAmmo);
}

} // namespace ocean
