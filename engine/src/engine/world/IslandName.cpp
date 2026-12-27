#include "engine/world/IslandName.hpp"

#include "engine/core/Hash.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <span>
#include <string_view>

namespace ocean {

std::string islandName(const WorldGenerator& world, const Island& island) {
    using V = std::string_view;
    static constexpr V kAny[] = {"Gull", "Lantern", "Hollow", "Lonely", "Marrow", "Tinker's", "Widow's", "Whistling", "Crooked", "Old Tom's", "Saltwind", "Thirsty", "Broken Oar", "Sleeping", "Magpie", "Kettle", "Barnacle", "Drowned Bell", "Halfmoon", "Mutton"};
    static constexpr V kWarm[] = {"Parrot", "Coconut", "Turtle", "Mango", "Sunburnt", "Palm", "Rum", "Coral", "Monkey's", "Golden"};
    static constexpr V kCool[] = {"Heather", "Raven", "Oak", "Foxglove", "Bramble", "Mossy", "Thistle", "Owl's", "Birch", "Grey"};
    static constexpr V kVillage[] = {"Haven", "Harbour", "Landing", "Rest"}, kHamlet[] = {"Rest", "Landing", "Nook", "End"}, kTown[] = {"Harbour", "Quay", "Market", "Wharf"}, kCity[] = {"Port", "Grand Harbour", "Roads"};
    static constexpr V kSmall[] = {"Rock", "Cay", "Holm", "Skerry"};
    static constexpr V kLarge[] = {"Island", "Isle", "Reach", "Head", "Hills"};
    Rng rng(hashCombine(island.seed, 0x4e414d45u));
    auto pick = [&](std::span<const V> list) { return std::string(list[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(list.size()) - 1))]); };
    const bool warm = world.type(island).id == "tropical";
    const std::string first = rng.chance(0.55f) ? pick(kAny) : warm ? pick(kWarm) : pick(kCool);
    return first + " " + (island.village ? (island.houses <= 6 ? pick(kHamlet) : island.houses < 16 ? pick(kVillage) : island.houses <= 32 ? pick(kTown) : pick(kCity)) : island.radius < 150.0f ? pick(kSmall) : pick(kLarge));
}

} // namespace ocean
