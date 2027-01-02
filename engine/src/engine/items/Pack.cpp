#include "engine/items/Pack.hpp"

#include "engine/items/ItemType.hpp"

#include <algorithm>

namespace ocean {

const ItemType* Pack::at(size_t slot) const { return slot < kPackSlots && slots[slot] && slots[slot] <= itemTypes().size() ? &itemTypes()[slots[slot] - 1u] : nullptr; }

std::optional<size_t> Pack::find(uint8_t type) const {
    const auto it = std::ranges::find(slots, static_cast<uint8_t>(type + 1));
    return it != slots.end() ? std::optional(static_cast<size_t>(it - slots.begin())) : std::nullopt;
}
std::optional<size_t> Pack::find(Tool gear, uint8_t kind) const {
    for (size_t i = 0; i < kPackSlots; ++i)
        if (const ItemType* t = at(i); t && t->gear == gear && (kind == kAnyKind || t->kind == kind)) return i;
    return std::nullopt;
}
bool Pack::add(uint8_t type) {
    const auto it = std::ranges::find(slots, uint8_t{0});
    if (it == slots.end()) return false;
    *it = static_cast<uint8_t>(type + 1);
    return true;
}
bool Pack::full() const { return !std::ranges::contains(slots, uint8_t{0}); }

Pack firstPack() {
    Pack p;
    p.anything = false;
    for (const char* id : {"shovel", "map-case", "hammer", "bucket"}) p.add(itemType(id)); // to dig, to find the way, and to keep her afloat
    return p;
}

} // namespace ocean
