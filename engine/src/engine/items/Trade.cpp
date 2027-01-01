#include "engine/items/Trade.hpp"

#include "engine/core/Hash.hpp"
#include "engine/items/ItemType.hpp"
#include "engine/items/Music.hpp"
#include "engine/items/Pet.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

int marketPeriod(double time) { return static_cast<int>(std::floor(time / kMarketSeconds)); }

bool madeHere(const WorldGenerator& world, const Island& island, uint8_t type) {
    const ItemType& t = itemTypes()[type];
    if (!t.goods()) return false;
    Rng rng(hashCombine(hashCombine(island.seed, 0x600d5u), type));
    return t.home.empty() ? rng.chance(0.5f) : t.home == world.type(island).id && rng.chance(0.8f);
}

Quote quote(const WorldGenerator& world, const Island& island, uint8_t type, double time, std::span<const Glut> gluts, std::span<const Standing> standings) {
    const ItemType& t = itemTypes()[type];
    if (t.wagon) return {t.wagon->market ? t.wagon->price : uint16_t{0}, 0};
    if (t.pet) return {t.pet->price, 0};
    if (t.instrument) return {t.instrument->price, 0};
    if (!t.goods()) return {};
    const bool made = madeHere(world, island, type);
    Rng rng(hashCombine(hashCombine(island.seed, 0x9a1ceu), type));
    float price = static_cast<float>(t.price) * (made ? rng.range(0.55f, 0.75f) : rng.range(1.05f, 1.65f));
    Rng week(hashCombine(rng.next(), static_cast<uint32_t>(marketPeriod(time))));
    price *= week.range(0.92f, 1.08f);
    const auto glut = std::ranges::find_if(gluts, [&](const Glut& g) { return g.cellX == island.cellX && g.cellZ == island.cellZ && g.type == type; });
    if (glut != gluts.end()) price *= glut->count < 0 ? std::pow(0.94f, static_cast<float>(-glut->count)) : 1.0f + 0.05f * static_cast<float>(glut->count);
    const auto whole = static_cast<uint16_t>(std::max(std::lround(price), 2l));
    const Regard regard = regardOf(standings, island);
    if (!made) return {0, static_cast<uint16_t>(whole * (100 + premiumFor(regard)) / 100)};
    const auto back = static_cast<uint16_t>(whole * 4 / 5); // what is made here they don't need, not even from friends
    return {static_cast<uint16_t>(std::max((whole * (100 - discountFor(regard)) + 99) / 100, back + 1)), back};
}

std::vector<Island> villagesAround(const WorldGenerator& world, glm::vec2 p, float reach) {
    std::vector<Island> found;
    world.islandsInBox(p - reach, p + reach, found);
    std::erase_if(found, [&](const Island& i) { return !i.village || glm::length(i.square - p) > reach || std::abs(i.cellX) > 30000 || std::abs(i.cellZ) > 30000; });
    std::ranges::sort(found, {}, [&](const Island& i) { return glm::length(i.square - p); });
    return found;
}

std::vector<Offer> offersAt(const WorldGenerator& world, const Island& island, double time, std::span<const uint32_t> taken, std::span<const Standing> standings) {
    std::vector<uint8_t> parcels, treasures;
    for (size_t i = 0; i < itemTypes().size(); ++i)
        if (itemTypes()[i].parcel) (itemTypes()[i].special ? treasures : parcels).push_back(static_cast<uint8_t>(i));
    std::vector<Island> villages = villagesAround(world, island.square);
    std::erase_if(villages, [&](const Island& i) { return i.cellX == island.cellX && i.cellZ == island.cellZ; });
    if (villages.size() > 6) villages.resize(6);
    std::vector<Offer> offers;
    Rng rng(hashCombine(hashCombine(island.seed, 0x0ffe5u), static_cast<uint32_t>(marketPeriod(time))));
    for (size_t i = 0; i < kOffers && !villages.empty(); ++i) {
        const Island& to = villages[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(villages.size()) - 1))];
        const float way = glm::length(to.square - island.square);
        const bool urgent = rng.chance(0.3f);
        Offer o{.key = rng.next(), .index = static_cast<uint8_t>(i), .type = parcels[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(parcels.size()) - 1))], .cellX = static_cast<int16_t>(to.cellX), .cellZ = static_cast<int16_t>(to.cellZ)};
        // Beating against the wind takes twice the way; then there is the walk at both ends.
        o.seconds = (240.0f + way / 1.9f) * (urgent ? 0.65f : 1.0f);
        o.reward = static_cast<uint16_t>(5 * std::lround((35.0f + 0.042f * way) * (itemTypes()[o.type].fragile ? 1.4f : 1.0f) * (urgent ? 1.4f : 1.0f) * rng.range(0.9f, 1.1f) / 5.0f));
        if (std::ranges::find(taken, o.key) == taken.end()) offers.push_back(o);
    }
    if (regardOf(standings, island) >= Regard::Friend && !villages.empty()) { // what they would not give to just anybody
        Rng trust(hashCombine(hashCombine(island.seed, 0x59ec1u), static_cast<uint32_t>(marketPeriod(time))));
        const Island& to = villages[static_cast<size_t>(trust.rangeInt(static_cast<int>(villages.size()) / 2, static_cast<int>(villages.size()) - 1))]; // a good way off
        const float way = glm::length(to.square - island.square);
        Offer o{.key = trust.next(), .index = static_cast<uint8_t>(kOffers), .type = treasures[static_cast<size_t>(trust.rangeInt(0, static_cast<int>(treasures.size()) - 1))], .cellX = static_cast<int16_t>(to.cellX), .cellZ = static_cast<int16_t>(to.cellZ)};
        o.seconds = 1.2f * (240.0f + way / 1.9f);
        o.reward = static_cast<uint16_t>(5 * std::lround(2.2f * (35.0f + 0.042f * way) * trust.range(0.95f, 1.15f) / 5.0f));
        if (std::ranges::find(taken, o.key) == taken.end()) offers.push_back(o);
    }
    return offers;
}

uint16_t payment(const Delivery& d, double time) {
    return static_cast<uint16_t>(std::lround(static_cast<float>(d.reward) * (time > d.due ? kLatePay : 1.0f) * static_cast<float>(d.condition) / 100.0f));
}

} // namespace ocean
