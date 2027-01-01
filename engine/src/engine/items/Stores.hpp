#pragma once

#include "engine/boats/Boat.hpp"
#include "engine/items/ItemType.hpp"
#include "engine/player/Player.hpp"
#include "engine/world/Furniture.hpp"

#include <glm/vec3.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

// What the ship lives on: meals for the crew, and planks to nail over holes. They lie on shelves in her
// stockpile room, or in a locker on a small deck, and are listed on the manifest beside the crew's board.
// How much she holds is a line of her BoatType (stockpile); what an item is good for follows from its row in itemTypes().
namespace ocean {

enum class Provision : uint8_t { Food, Wood, Count };
inline constexpr size_t kProvisions = static_cast<size_t>(Provision::Count);
struct ProvisionInfo {
    const char *id, *name, *unit, *units;
    uint16_t lot, price; // what merchants sell at once, and for how much
};
const ProvisionInfo& provisionInfo(Provision kind);

struct Stores {
    std::array<uint16_t, kProvisions> have{};
    bool fresh = true; // nothing has been used yet: half of what the ship holds, whichever ship it is (Adventure::fitOut)

    uint16_t of(Provision kind) const { return have[static_cast<size_t>(kind)]; }
    uint16_t& of(Provision kind) { return have[static_cast<size_t>(kind)]; }
    float share(Provision kind, const BoatType& ship) const { // of what fits
        const uint16_t room = ship.stockpile.of(static_cast<size_t>(kind));
        return room ? std::min(static_cast<float>(of(kind)) / static_cast<float>(room), 1.0f) : 0.0f;
    }
};
struct Worth {
    Provision kind = Provision::Food;
    uint16_t units = 0; // 0: no use as provisions
};
Worth provisionsIn(uint8_t type, uint16_t worth = 0);
uint16_t lotPrice(Provision kind, uint16_t units);

inline constexpr float kScrapsTake = 3.0f; // times as long as planks: what is nailed over a hole when there are none

// Furniture that they are kept in, and where things are seen in it: each of them once there is enough.
constexpr bool keeps(Furniture kind, Provision what) { return kind == Furniture::StoreLocker || kind == (what == Provision::Food ? Furniture::FoodShelf : Furniture::WoodRack); }
constexpr bool keepsStores(Furniture kind) { return keeps(kind, Provision::Food) || keeps(kind, Provision::Wood); }
struct Shelved {
    PropKind mesh;
    glm::vec3 at; // as seen from the shelf
    float yaw = 0.0f, scale = 1.0f;
};
std::span<const Shelved> shelved(Furniture kind, Provision what);
size_t seenOf(size_t places, float share); // how many of them are full

bool atManifest(const PlayerState& player, std::span<const BoatState> boats); // of the ship they are on

} // namespace ocean
