#pragma once

#include "engine/world/Props.hpp"

#include <cstdint>
#include <string>
#include <vector>

// Things people can pick up, carry about, throw and stow aboard. To add one:
//   1. give it a mesh (Props.hpp, PropCatalog.cpp),
//   2. add a row to itemTypes() (ItemType.cpp).
// How it lies, slides, floats and slows its carrier follows from the numbers.
namespace ocean {

enum class ItemUse : uint8_t {
    Carry, // taken in both hands
    Read,  // gone once picked up: there is a map in it
};

struct ItemType {
    std::string id;
    std::string name; // with its article, as in "pick up a ..."
    PropKind mesh;
    ItemUse use = ItemUse::Carry;
    float radius = 0.3f, height = 0.4f;
    float grip = 0.36f;       // friction on a deck: slides once the slope is steeper than this
    float draught = 0.25f;    // how deep it floats, metres
    float carrySpeed = 0.75f; // of the walking speed
    float throwSpeed = 4.0f;
    bool treasure = false; // traders buy it
};

const std::vector<ItemType>& itemTypes();
uint8_t itemType(const std::string& id); // index

// What somebody has out when their hands are not full.
enum class Tool : uint8_t { Hands, Shovel, Map, Count };

} // namespace ocean
