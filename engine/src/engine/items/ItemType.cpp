#include "engine/items/ItemType.hpp"

#include "engine/core/Assert.hpp"

#include <algorithm>
#include <cmath>

namespace ocean {

const std::vector<ItemType>& itemTypes() {
    static const std::vector<ItemType> types = [] {
    std::vector<ItemType> list{
        {.id = "castaway-chest", .name = "a castaway's chest", .mesh = PropKind::ChestSmall, .radius = 0.25f, .height = 0.38f, .carrySpeed = 0.85f, .throwSpeed = 5.0f, .treasure = true},
        {.id = "seafarer-chest", .name = "a seafarer's chest", .mesh = PropKind::Chest, .radius = 0.31f, .height = 0.48f, .draught = 0.3f, .carrySpeed = 0.75f, .throwSpeed = 4.2f, .treasure = true},
        {.id = "captain-chest", .name = "a captain's chest", .mesh = PropKind::ChestGrand, .radius = 0.36f, .height = 0.58f, .grip = 0.32f, .draught = 0.38f, .carrySpeed = 0.62f, .throwSpeed = 3.2f, .treasure = true},
        {.id = "bottle", .name = "a message in a bottle", .mesh = PropKind::Bottle, .use = ItemUse::Read, .radius = 0.12f, .height = 0.14f, .draught = 0.08f, .carrySpeed = 1.0f, .throwSpeed = 8.0f},
        // Merchandise
        {.id = "rum-keg", .name = "a keg of rum", .mesh = PropKind::RumKeg, .radius = 0.30f, .height = 0.43f, .grip = 0.30f, .draught = 0.3f, .carrySpeed = 0.70f, .throwSpeed = 3.5f, .price = 45, .home = "tropical"},
        {.id = "fruit-crate", .name = "a crate of fruit", .mesh = PropKind::FruitCrate, .radius = 0.33f, .height = 0.33f, .carrySpeed = 0.80f, .price = 24, .home = "tropical"},
        {.id = "spice-box", .name = "a box of spices", .mesh = PropKind::SpiceBox, .radius = 0.26f, .height = 0.30f, .draught = 0.15f, .carrySpeed = 0.88f, .throwSpeed = 4.8f, .price = 72, .home = "tropical"},
        {.id = "wool-bale", .name = "a bale of wool", .mesh = PropKind::WoolBale, .radius = 0.36f, .height = 0.43f, .grip = 0.45f, .draught = 0.12f, .carrySpeed = 0.78f, .price = 34, .home = "temperate"},
        {.id = "cheese-box", .name = "a box of cheeses", .mesh = PropKind::CheeseBox, .radius = 0.30f, .height = 0.26f, .carrySpeed = 0.80f, .price = 28, .home = "temperate"},
        {.id = "honey-crate", .name = "a crate of honey", .mesh = PropKind::HoneyCrate, .radius = 0.28f, .height = 0.26f, .carrySpeed = 0.82f, .price = 62, .home = "temperate"},
        {.id = "fish-barrel", .name = "a barrel of salt fish", .mesh = PropKind::FishBarrel, .radius = 0.29f, .height = 0.55f, .draught = 0.35f, .carrySpeed = 0.68f, .throwSpeed = 3.2f, .price = 20},
        {.id = "sailcloth", .name = "a bolt of sailcloth", .mesh = PropKind::Sailcloth, .radius = 0.36f, .height = 0.32f, .grip = 0.45f, .draught = 0.15f, .carrySpeed = 0.80f, .price = 40},
        // Parcels
        {.id = "mail-sack", .name = "a sack of mail", .mesh = PropKind::MailSack, .radius = 0.24f, .height = 0.52f, .grip = 0.5f, .draught = 0.15f, .carrySpeed = 0.90f, .throwSpeed = 5.0f, .parcel = true},
        {.id = "hen-crate", .name = "a hen in a crate", .mesh = PropKind::HenCrate, .radius = 0.29f, .height = 0.42f, .draught = 0.12f, .carrySpeed = 0.82f, .throwSpeed = 3.0f, .parcel = true},
        {.id = "glass-crate", .name = "a crate of glassware", .mesh = PropKind::GlassCrate, .radius = 0.29f, .height = 0.34f, .carrySpeed = 0.75f, .throwSpeed = 3.0f, .parcel = true, .fragile = true},
        {.id = "wedding-cake", .name = "a wedding cake", .mesh = PropKind::WeddingCake, .radius = 0.29f, .height = 0.49f, .grip = 0.45f, .draught = 0.12f, .carrySpeed = 0.70f, .throwSpeed = 3.0f, .parcel = true, .fragile = true, .special = true},
        {.id = "strongbox", .name = "the village strongbox", .mesh = PropKind::Strongbox, .radius = 0.30f, .height = 0.34f, .grip = 0.32f, .draught = 0.26f, .carrySpeed = 0.62f, .throwSpeed = 3.0f, .parcel = true, .special = true},
        // Merchandise of the far islands: here, because prices follow from the place in this list
        {.id = "obsidian-crate", .name = "a crate of obsidian", .mesh = PropKind::ObsidianCrate, .radius = 0.30f, .height = 0.32f, .draught = 0.24f, .carrySpeed = 0.70f, .price = 68, .home = "volcanic"},
        {.id = "pepper-crate", .name = "a crate of fire peppers", .mesh = PropKind::PepperCrate, .radius = 0.31f, .height = 0.27f, .draught = 0.12f, .carrySpeed = 0.86f, .price = 38, .home = "volcanic"},
        {.id = "fur-bale", .name = "a bale of furs", .mesh = PropKind::FurBale, .radius = 0.34f, .height = 0.39f, .grip = 0.45f, .draught = 0.12f, .carrySpeed = 0.80f, .price = 66, .home = "snowy"},
        {.id = "ice-block", .name = "a block of ice", .mesh = PropKind::IceBlock, .radius = 0.30f, .height = 0.38f, .draught = 0.26f, .carrySpeed = 0.70f, .price = 30, .home = "snowy"},
        {.id = "tea-chest", .name = "a chest of tea", .mesh = PropKind::TeaChest, .radius = 0.27f, .height = 0.38f, .draught = 0.15f, .carrySpeed = 0.84f, .price = 58, .home = "cherry"},
        {.id = "silk-rolls", .name = "a bundle of silk", .mesh = PropKind::SilkRolls, .radius = 0.34f, .height = 0.44f, .grip = 0.45f, .draught = 0.12f, .carrySpeed = 0.86f, .price = 76, .home = "cherry"},
    };
    for (size_t i = 0; i < kPieceCount; ++i) {
        const FurniturePiece& p = kPieces[i];
        const glm::vec3 e = furnitureExtent(p.kind, p.variant);
        const float bulk = std::clamp(8.0f * e.x * std::max(e.y, 0.2f) * e.z / 2.0f, 0.0f, 1.0f); // of about two cubic metres
        list.push_back({.id = p.id, .name = p.name, .mesh = pieceMesh(i, 0), .radius = std::clamp(0.5f * (e.x + e.z), 0.1f, 0.6f), .height = std::clamp(e.y, 0.1f, 1.4f),
                        .grip = 0.4f, .draught = std::clamp(0.45f * e.y, 0.05f, 0.5f), .carrySpeed = 0.95f - 0.33f * std::sqrt(bulk), .throwSpeed = 2.0f, .piece = static_cast<int>(i)});
    }
    for (size_t i = 0; i < kFishKindCount; ++i) {
        const auto kind = static_cast<FishKind>(i);
        const FishType& f = fishType(kind);
        const float kg = middlingWeight(kind), length = fishLength(kind, kg);
        list.push_back({.id = f.id, .name = f.name, .mesh = fishMesh(kind, Doneness::Raw), .radius = std::clamp(0.38f * length, 0.10f, 0.55f), .height = std::clamp(0.20f * length, 0.06f, 0.30f),
                        .grip = 0.22f, .draught = 0.05f, .carrySpeed = 1.0f - 0.38f * std::min(std::sqrt(kg / 100.0f), 1.0f), .throwSpeed = 6.0f - 2.5f * std::min(std::sqrt(kg / 100.0f), 1.0f), .fish = static_cast<int>(i)}); // slippery
    }
    OCEAN_ASSERT(list.size() < 255, "PlayerState::carrying is a byte");
    return list;
    }();
    return types;
}

glm::vec3 ItemType::extent() const { return piece >= 0 ? furnitureExtent(kPieces[static_cast<size_t>(piece)].kind, kPieces[static_cast<size_t>(piece)].variant) : glm::vec3(radius, height, 0.72f * radius); }
glm::vec3 ItemType::solid() const { return piece >= 0 ? furnitureSize(kPieces[static_cast<size_t>(piece)].kind) : glm::vec3(radius, height, 0.72f * radius); }

uint8_t itemType(const std::string& id) {
    const auto it = std::ranges::find(itemTypes(), id, &ItemType::id);
    OCEAN_ASSERT(it != itemTypes().end(), "unknown item type");
    return static_cast<uint8_t>(it - itemTypes().begin());
}

uint8_t fishItem(FishKind kind) {
    static const uint8_t first = itemType(fishType(FishKind{}).id);
    return static_cast<uint8_t>(first + static_cast<uint8_t>(kind));
}
std::string itemName(uint8_t type, uint16_t worth) {
    const ItemType& t = itemTypes()[type];
    return t.isFish() ? fishName(t.fishKind(), worth) : t.name;
}

} // namespace ocean
