#pragma once

#include "engine/boats/BoatType.hpp"
#include "engine/fishing/FishType.hpp"
#include "engine/world/Furniture.hpp"
#include "engine/world/Props.hpp"

#include <cstdint>
#include <string>
#include <vector>

// Things people can pick up, carry about, throw and stow aboard. To add one:
//   1. give it a mesh (Props.hpp, PropCatalog.cpp),
//   2. add a row to itemTypes() (ItemType.cpp). With a price merchants trade in it, as a parcel they send it.
// Furniture has its own table (world/Furniture.hpp); every row of it becomes an item too.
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
    uint16_t price = 0;    // merchandise: what it costs on average (Trade.hpp)
    std::string home;      // the type of island it is made on; empty = here and there
    bool parcel = false;   // something to deliver
    bool fragile = false;  // knocks cost money
    bool special = false;  // a parcel only friends are trusted with (Reputation.hpp)
    int piece = -1;        // furniture: the row in kPieces
    int fish = -1;         // FishKind; ItemState::worth is then its weight, see packFish()

    bool goods() const { return price > 0; }
    bool furniture() const { return piece >= 0; }
    bool isFish() const { return fish >= 0; }
    FishKind fishKind() const { return static_cast<FishKind>(fish); }
    Mount mount() const { return piece >= 0 ? furnitureMount(kPieces[static_cast<size_t>(piece)].kind) : Mount::Floor; }
    glm::vec3 extent() const; // half width, height, half depth: how much room it needs
    glm::vec3 solid() const;  // the same for people to bump into; height 0 = nothing
    PropKind look(ShipStyle style) const { return piece >= 0 ? pieceMesh(static_cast<size_t>(piece), static_cast<size_t>(style)) : mesh; }
};

const std::vector<ItemType>& itemTypes();
uint8_t itemType(const std::string& id); // index
uint8_t fishItem(FishKind kind);
std::string itemName(uint8_t type, uint16_t worth); // with its article; a fish as it is by now: "a grilled cod"

// What somebody has out when their hands are not full.
enum class Tool : uint8_t { Hands, Shovel, Map, Hammer, Bucket, Spyglass, Rod, Weapon, Net, Count }; // Hammer: moving furniture about, and patching the hull

} // namespace ocean
