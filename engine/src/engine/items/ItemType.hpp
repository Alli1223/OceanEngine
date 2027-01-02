#pragma once

#include <utility>
#include <glm/vec3.hpp>
#include <glm/vec2.hpp>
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

// What somebody has out when their hands are not full. What is not Hands is an item in their Pack (ItemType::gear).
enum class Tool : uint8_t { Hands, Shovel, Map, Hammer, Bucket, Spyglass, Rod, Weapon, Net, Axe, Pickaxe, WateringCan, Lantern, Instrument, Count }; // Hammer: moving furniture about, and patching the hull

constexpr bool chops(Tool t) { return t == Tool::Axe || t == Tool::Pickaxe; }

enum class ItemUse : uint8_t {
    Carry, // taken in both hands
    Read,  // gone once picked up: there is a map in it
};

// Something with wheels to push before one. Its mesh (meshes/Homestead.cpp), what is seen in it and where hands and
// lamps are all follow from this row. In its own space the front is +Z, and y = 0 the ground.
struct WagonType {
    size_t holds = 12;             // goods or chests
    uint16_t price = 45;           // in gold
    bool market = false;           // merchants have it as well; the others are made to order in the office of one's island
    const char* about = "";
    glm::vec2 half{0.48f, 0.64f};  // of the box, inside
    float floor = 0.465f, wheel = 0.36f; // how high, and the radius
    bool four = false;             // wheels
    float pack = 0.62f;            // the size at which the load is shown
    glm::vec3 paint{0.055f, 0.21f, 0.20f}, trim{0.62f, 0.36f, 0.06f}, wheels{0.44f, 0.085f, 0.045f};
    std::vector<glm::vec3> lamps{}; // on posts at the corners, or hung from the canopy
    bool canopy = false;

    glm::vec3 handle() const { return {0.22f, 0.945f, -half.y - 0.245f}; } // for the right hand
    float ahead() const { return half.y + 0.61f; }                          // from who pushes it to its middle
    float pivot() const { return ahead() + (four ? 0.0f : axle(false).z); } // and to what it turns about
    glm::vec3 axle(bool rear) const { return {half.x + 0.12f, wheel, four ? (rear ? -0.56f : 0.60f) * half.y : 0.06f}; }
};
inline constexpr size_t kMostLoad = 24; // in any of them
const std::vector<std::pair<std::string, WagonType>>& wagonTypes(); // by the id of their item

struct PetType; // Pet.hpp
struct InstrumentType; // Music.hpp
struct LanternType; // Lantern.hpp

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
    const WagonType* wagon = nullptr; // wheeled along instead of carried: goods and chests go into it (ItemState::load)
    const PetType* pet = nullptr;     // it walks by itself
    const InstrumentType* instrument = nullptr; // it can be played
    bool food = false;     // villagers can live on it, if there is no meal
    float meal = 0.0f;     // cooked, and ready to eat (Order::Eat): seconds that it lasts, for everybody near
    uint8_t planks = 0;    // what it gives to mend the ship with (Stores.hpp)
    int piece = -1;        // furniture: the row in kPieces
    int fish = -1;         // FishKind; ItemState::worth is then its weight, see packFish()

    // What goes into somebody's pack instead of their arms (Pack.hpp)
    Tool gear = Tool::Hands;      // that it is taken out as; Hands: it does not go there
    uint8_t kind = 0;             // which weapon, rod, lantern or instrument
    uint16_t cost = 0;            // in gold, where such things are sold; 0 = nowhere
    bool market = false;          // merchants have it as well as the offices
    std::string about;
    const LanternType* lantern = nullptr;

    bool packed() const { return gear != Tool::Hands; }
    bool goods() const { return price > 0; }
    bool furniture() const { return piece >= 0; }
    bool loadable() const { return goods() || treasure; } // into a wagon
    bool lasting() const { return wagon || pet || packed(); } // never cleared away
    bool kept() const { return goods() || furniture() || wagon || packed(); } // in the ship's store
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
uint8_t gearItem(Tool gear, uint8_t kind = 0); // the item that is that
uint16_t gearReturn(uint8_t type); // what one gets for it second-hand
std::string itemName(uint8_t type, uint16_t worth); // with its article; a fish as it is by now: "a grilled cod"

} // namespace ocean
