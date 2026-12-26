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
    };
    for (size_t i = 0; i < kPieceCount; ++i) {
        const FurniturePiece& p = kPieces[i];
        const glm::vec3 e = furnitureExtent(p.kind, p.variant);
        const float bulk = std::clamp(8.0f * e.x * std::max(e.y, 0.2f) * e.z / 2.0f, 0.0f, 1.0f); // of about two cubic metres
        list.push_back({.id = p.id, .name = p.name, .mesh = pieceMesh(i, 0), .radius = std::clamp(0.5f * (e.x + e.z), 0.1f, 0.6f), .height = std::clamp(e.y, 0.1f, 1.4f),
                        .grip = 0.4f, .draught = std::clamp(0.45f * e.y, 0.05f, 0.5f), .carrySpeed = 0.95f - 0.33f * std::sqrt(bulk), .throwSpeed = 2.0f, .piece = static_cast<int>(i)});
    }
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

} // namespace ocean
