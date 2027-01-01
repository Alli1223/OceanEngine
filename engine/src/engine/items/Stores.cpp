#include "engine/items/Stores.hpp"

#include "engine/crew/Crew.hpp"

#include <glm/geometric.hpp>

#include <cmath>
#include <vector>

namespace ocean {

const ProvisionInfo& provisionInfo(Provision kind) {
    static constexpr std::array<ProvisionInfo, kProvisions> kInfo{{
        {"food", "Food", "meal", "meals", 10, 14},
        {"wood", "Wood", "plank", "planks", 6, 12},
    }};
    return kInfo[static_cast<size_t>(kind)];
}

Worth provisionsIn(uint8_t type, uint16_t worth) {
    if (type >= itemTypes().size()) return {};
    const ItemType& t = itemTypes()[type];
    if (t.planks) return {Provision::Wood, t.planks};
    if (t.meal > 0.0f) return {Provision::Food, static_cast<uint16_t>(std::lround(t.meal / 30.0f))};
    if (t.food) return {Provision::Food, 8};
    if (t.isFish() && fishDone(worth) == Doneness::Cooked) return {Provision::Food, static_cast<uint16_t>(std::clamp(std::lround(fishWeight(worth)), 2l, 12l))};
    return {};
}

uint16_t lotPrice(Provision kind, uint16_t units) {
    const ProvisionInfo& info = provisionInfo(kind);
    return static_cast<uint16_t>((units * info.price + info.lot - 1) / info.lot);
}

std::span<const Shelved> shelved(Furniture kind, Provision what) {
    using K = PropKind;
    static const std::vector<Shelved> shelf = [] {
        constexpr std::array kGoods{K::FishBarrel, K::CabbageCrate, K::FlourSack, K::FruitCrate, K::CheeseBox, K::CarrotCrate, K::BreadBasket, K::TomatoCrate, K::PumpkinCrate};
        std::vector<Shelved> all;
        for (size_t i = 0; i < kGoods.size(); ++i)
            all.push_back({kGoods[i], {0.385f * (static_cast<float>(i % 3) - 1.0f), 0.105f + 0.48f * static_cast<float>(i / 3), 0.01f}, 0.12f * (static_cast<float>(i * 7 % 5) - 2.0f), 0.56f});
        return all;
    }();
    static const std::vector<Shelved> rack = [] {
        std::vector<Shelved> all;
        for (int i = 0; i < 4; ++i) all.push_back({K::PlankStack, {i % 2 ? 0.03f : -0.02f, 0.09f + 0.33f * static_cast<float>(i), 0.0f}});
        return all;
    }();
    static const std::vector<Shelved> lockerFood{{K::CabbageCrate, {-0.51f, 0.14f, -0.13f}, 0.05f, 0.40f}, {K::FishBarrel, {-0.20f, 0.14f, -0.13f}, 0.4f, 0.46f}, {K::FruitCrate, {-0.50f, 0.14f, 0.15f}, -0.08f, 0.40f}, {K::BreadBasket, {-0.20f, 0.14f, 0.15f}, 0.0f, 0.44f}};
    static const std::vector<Shelved> lockerWood{{K::PlankStack, {0.34f, 0.14f, -0.135f}, 0.0f, 0.48f}, {K::PlankStack, {0.34f, 0.14f, 0.135f}, 0.0f, 0.48f}, {K::PlankStack, {0.33f, 0.275f, -0.13f}, 0.0f, 0.48f}, {K::PlankStack, {0.35f, 0.275f, 0.13f}, 0.0f, 0.48f}};
    if (!keeps(kind, what)) return {};
    if (kind == Furniture::StoreLocker) return what == Provision::Food ? lockerFood : lockerWood;
    return what == Provision::Food ? shelf : rack;
}

size_t seenOf(size_t places, float share) { return share > 0.0f ? std::min(static_cast<size_t>(std::ceil(share * static_cast<float>(places) - 0.01f)), places) : 0; }

bool atManifest(const PlayerState& player, std::span<const BoatState> boats) {
    const BoatState* boat = player.boat ? findBoat(boats, player.boat) : nullptr;
    return boat && !isTrader(boat->id) && boat->spec().manifest && beforeBoard(player, *boat->spec().manifest);
}

} // namespace ocean
