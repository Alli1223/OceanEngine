#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

// What somebody has with them: tools, rods, weapons, lanterns and instruments (ItemType::gear), one to a place.
// The first ten places are the belt, which the number keys take from. Big things are carried in the arms instead
// (PlayerState::carrying). The server decides what is in it; it is kept with the world, by the player's name.
namespace ocean {

enum class Tool : uint8_t; // engine/items/ItemType.hpp
struct ItemType;

inline constexpr size_t kBeltSlots = 10, kPackSlots = 30;
inline constexpr uint8_t kAnyKind = 0xff;

struct Pack {
    std::array<uint8_t, kPackSlots> slots{}; // index into itemTypes() + 1; 0 = empty
    bool anything = true; // hired hands, settlers and those who only exist in tests bring whatever they need

    const ItemType* at(size_t slot) const; // null if it is empty
    std::optional<size_t> find(uint8_t type) const;
    std::optional<size_t> find(Tool gear, uint8_t kind = kAnyKind) const; // the first of them
    bool has(Tool gear, uint8_t kind = kAnyKind) const { return anything || find(gear, kind).has_value(); }
    bool add(uint8_t type); // into the first empty place; false if there is none
    bool full() const;
    bool operator==(const Pack&) const = default;
};
Pack firstPack(); // of somebody new

} // namespace ocean
