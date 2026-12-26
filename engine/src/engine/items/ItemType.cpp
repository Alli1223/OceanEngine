#include "engine/items/ItemType.hpp"

#include "engine/core/Assert.hpp"

#include <algorithm>

namespace ocean {

const std::vector<ItemType>& itemTypes() {
    static const std::vector<ItemType> types{
        {.id = "castaway-chest", .name = "a castaway's chest", .mesh = PropKind::ChestSmall, .radius = 0.25f, .height = 0.38f, .carrySpeed = 0.85f, .throwSpeed = 5.0f, .treasure = true},
        {.id = "seafarer-chest", .name = "a seafarer's chest", .mesh = PropKind::Chest, .radius = 0.31f, .height = 0.48f, .draught = 0.3f, .carrySpeed = 0.75f, .throwSpeed = 4.2f, .treasure = true},
        {.id = "captain-chest", .name = "a captain's chest", .mesh = PropKind::ChestGrand, .radius = 0.36f, .height = 0.58f, .grip = 0.32f, .draught = 0.38f, .carrySpeed = 0.62f, .throwSpeed = 3.2f, .treasure = true},
        {.id = "bottle", .name = "a message in a bottle", .mesh = PropKind::Bottle, .use = ItemUse::Read, .radius = 0.12f, .height = 0.14f, .draught = 0.08f, .carrySpeed = 1.0f, .throwSpeed = 8.0f},
    };
    return types;
}

uint8_t itemType(const std::string& id) {
    const auto it = std::ranges::find(itemTypes(), id, &ItemType::id);
    OCEAN_ASSERT(it != itemTypes().end(), "unknown item type");
    return static_cast<uint8_t>(it - itemTypes().begin());
}

} // namespace ocean
