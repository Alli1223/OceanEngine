#include "engine/items/Lantern.hpp"
#include "engine/items/Music.hpp"
#include "engine/combat/Weapons.hpp"
#include "engine/fishing/Tackle.hpp"
#include "engine/items/Pet.hpp"
#include "engine/items/ItemType.hpp"

#include "engine/core/Assert.hpp"

#include <algorithm>
#include <cmath>

namespace ocean {

const std::vector<std::pair<std::string, WagonType>>& wagonTypes() {
    static const std::vector<std::pair<std::string, WagonType>> all{
        {"wagon", {.market = true, .about = "Stout, and good for anything."}},
        {"barrow", {.holds = 6, .price = 25, .market = true, .about = "Small and light: nobody is slower for it.", .half = {0.36f, 0.48f}, .floor = 0.40f, .wheel = 0.27f, .pack = 0.48f, .paint = {0.40f, 0.26f, 0.13f}, .trim = {0.22f, 0.13f, 0.07f}, .wheels = {0.20f, 0.12f, 0.07f}}},
        {"freight-wagon", {.holds = kMostLoad, .price = 180, .about = "On four wheels: a whole wood in one go.", .half = {0.62f, 1.05f}, .floor = 0.50f, .four = true, .pack = 0.52f, .paint = {0.33f, 0.075f, 0.045f}, .trim = {0.10f, 0.10f, 0.11f}, .wheels = {0.30f, 0.17f, 0.08f}}},
        {"lantern-wagon", {.holds = 14, .price = 320, .about = "Painted blue and gold, with two lanterns to come home by.", .half = {0.52f, 0.80f}, .paint = {0.045f, 0.105f, 0.27f}, .trim = {0.74f, 0.45f, 0.08f}, .wheels = {0.74f, 0.45f, 0.08f}, .lamps = {{0.56f, 1.52f, 0.84f}, {-0.56f, 1.52f, 0.84f}}}},
        {"festival-wagon", {.holds = 20, .price = 650, .about = "A canopy, flags and four lanterns: the pride of the island.", .half = {0.62f, 1.00f}, .floor = 0.50f, .four = true, .pack = 0.52f, .paint = {0.50f, 0.07f, 0.09f}, .trim = {0.78f, 0.50f, 0.10f}, .wheels = {0.78f, 0.50f, 0.10f}, .lamps = {{0.60f, 1.52f, 1.0f}, {-0.60f, 1.52f, 1.0f}, {0.60f, 1.52f, -1.0f}, {-0.60f, 1.52f, -1.0f}}, .canopy = true}},
    };
    return all;
}

const std::vector<ItemType>& itemTypes() {
    static const std::vector<ItemType> types = [] {
    std::vector<ItemType> list{
        {.id = "castaway-chest", .name = "a castaway's chest", .mesh = PropKind::ChestSmall, .radius = 0.25f, .height = 0.38f, .carrySpeed = 0.85f, .throwSpeed = 5.0f, .treasure = true},
        {.id = "seafarer-chest", .name = "a seafarer's chest", .mesh = PropKind::Chest, .radius = 0.31f, .height = 0.48f, .draught = 0.3f, .carrySpeed = 0.75f, .throwSpeed = 4.2f, .treasure = true},
        {.id = "captain-chest", .name = "a captain's chest", .mesh = PropKind::ChestGrand, .radius = 0.36f, .height = 0.58f, .grip = 0.32f, .draught = 0.38f, .carrySpeed = 0.62f, .throwSpeed = 3.2f, .treasure = true},
        {.id = "bottle", .name = "a message in a bottle", .mesh = PropKind::Bottle, .use = ItemUse::Read, .radius = 0.12f, .height = 0.14f, .draught = 0.08f, .carrySpeed = 1.0f, .throwSpeed = 8.0f},
        // Merchandise
        {.id = "rum-keg", .name = "a keg of rum", .mesh = PropKind::RumKeg, .radius = 0.30f, .height = 0.43f, .grip = 0.30f, .draught = 0.3f, .carrySpeed = 0.70f, .throwSpeed = 3.5f, .price = 45, .home = "tropical"},
        {.id = "fruit-crate", .name = "a crate of fruit", .mesh = PropKind::FruitCrate, .radius = 0.33f, .height = 0.33f, .carrySpeed = 0.80f, .price = 24, .home = "tropical", .food = true},
        {.id = "spice-box", .name = "a box of spices", .mesh = PropKind::SpiceBox, .radius = 0.26f, .height = 0.30f, .draught = 0.15f, .carrySpeed = 0.88f, .throwSpeed = 4.8f, .price = 72, .home = "tropical"},
        {.id = "wool-bale", .name = "a bale of wool", .mesh = PropKind::WoolBale, .radius = 0.36f, .height = 0.43f, .grip = 0.45f, .draught = 0.12f, .carrySpeed = 0.78f, .price = 34, .home = "temperate"},
        {.id = "cheese-box", .name = "a box of cheeses", .mesh = PropKind::CheeseBox, .radius = 0.30f, .height = 0.26f, .carrySpeed = 0.80f, .price = 28, .home = "temperate", .food = true},
        {.id = "honey-crate", .name = "a crate of honey", .mesh = PropKind::HoneyCrate, .radius = 0.28f, .height = 0.26f, .carrySpeed = 0.82f, .price = 62, .home = "temperate"},
        {.id = "fish-barrel", .name = "a barrel of salt fish", .mesh = PropKind::FishBarrel, .radius = 0.29f, .height = 0.55f, .draught = 0.35f, .carrySpeed = 0.68f, .throwSpeed = 3.2f, .price = 20, .food = true},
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
        // What one builds with (homestead/)
        {.id = "timber", .name = "a bundle of timber", .mesh = PropKind::TimberBundle, .radius = 0.40f, .height = 0.33f, .grip = 0.42f, .draught = 0.18f, .carrySpeed = 0.80f, .throwSpeed = 3.6f, .price = 8, .planks = 4},
        {.id = "stone", .name = "a load of stone", .mesh = PropKind::StoneBlocks, .radius = 0.33f, .height = 0.43f, .grip = 0.55f, .draught = 0.38f, .carrySpeed = 0.66f, .throwSpeed = 2.6f, .price = 10},
        {.id = "iron", .name = "a chest of ironware", .mesh = PropKind::IronChest, .radius = 0.29f, .height = 0.27f, .grip = 0.40f, .draught = 0.24f, .carrySpeed = 0.70f, .throwSpeed = 3.0f, .price = 32},
        // What one's own fields give (homestead/Crop.cpp)
        {.id = "carrot-crate", .name = "a crate of carrots", .mesh = PropKind::CarrotCrate, .radius = 0.33f, .height = 0.30f, .carrySpeed = 0.82f, .price = 16, .food = true},
        {.id = "cabbage-crate", .name = "a crate of cabbages", .mesh = PropKind::CabbageCrate, .radius = 0.33f, .height = 0.29f, .carrySpeed = 0.82f, .price = 20, .food = true},
        {.id = "wheat-sheaf", .name = "a sheaf of wheat", .mesh = PropKind::WheatSheaf, .radius = 0.34f, .height = 0.31f, .grip = 0.45f, .draught = 0.10f, .carrySpeed = 0.88f, .throwSpeed = 4.4f, .price = 18},
        {.id = "sunflower-pail", .name = "a pail of sunflowers", .mesh = PropKind::SunflowerPail, .radius = 0.20f, .height = 0.56f, .draught = 0.12f, .carrySpeed = 0.88f, .price = 30},
        {.id = "tomato-crate", .name = "a crate of tomatoes", .mesh = PropKind::TomatoCrate, .radius = 0.33f, .height = 0.26f, .carrySpeed = 0.82f, .price = 25, .food = true},
        {.id = "pumpkin-crate", .name = "a crate of pumpkins", .mesh = PropKind::PumpkinCrate, .radius = 0.33f, .height = 0.36f, .draught = 0.22f, .carrySpeed = 0.74f, .throwSpeed = 3.2f, .price = 34, .food = true},
        // To bring all that home in: wagonTypes(), in the same order
        {.id = "wagon", .name = "a wagon", .mesh = PropKind::Wagon, .radius = 0.62f, .height = 0.85f, .grip = 0.95f, .draught = 0.30f, .carrySpeed = 0.92f, .throwSpeed = 0.0f, .wagon = &wagonTypes()[0].second},
        {.id = "barrow", .name = "a hand barrow", .mesh = PropKind::Barrow, .radius = 0.45f, .height = 0.75f, .grip = 0.95f, .draught = 0.28f, .carrySpeed = 1.0f, .throwSpeed = 0.0f, .wagon = &wagonTypes()[1].second},
        {.id = "freight-wagon", .name = "a freight wagon", .mesh = PropKind::FreightWagon, .radius = 0.90f, .height = 0.95f, .grip = 0.95f, .draught = 0.34f, .carrySpeed = 0.82f, .throwSpeed = 0.0f, .wagon = &wagonTypes()[2].second},
        {.id = "lantern-wagon", .name = "a lantern wagon", .mesh = PropKind::LanternWagon, .radius = 0.72f, .height = 0.95f, .grip = 0.95f, .draught = 0.30f, .carrySpeed = 0.94f, .throwSpeed = 0.0f, .wagon = &wagonTypes()[3].second},
        {.id = "festival-wagon", .name = "a festival wagon", .mesh = PropKind::FestivalWagon, .radius = 0.90f, .height = 1.90f, .grip = 0.95f, .draught = 0.34f, .carrySpeed = 0.90f, .throwSpeed = 0.0f, .wagon = &wagonTypes()[4].second},
        // What is made there (homestead/Recipe.cpp)
        {.id = "flour-sack", .name = "a sack of flour", .mesh = PropKind::FlourSack, .radius = 0.25f, .height = 0.50f, .grip = 0.5f, .draught = 0.24f, .carrySpeed = 0.80f, .price = 27},
        {.id = "bread-basket", .name = "a basket of bread", .mesh = PropKind::BreadBasket, .radius = 0.30f, .height = 0.34f, .draught = 0.10f, .carrySpeed = 0.94f, .throwSpeed = 4.6f, .price = 42, .meal = 240.0f},
        {.id = "pie-tray", .name = "a tray of pies", .mesh = PropKind::PieTray, .radius = 0.34f, .height = 0.24f, .draught = 0.10f, .carrySpeed = 0.90f, .price = 82, .meal = 360.0f},
        {.id = "stew-pot", .name = "a pot of stew", .mesh = PropKind::StewPot, .radius = 0.27f, .height = 0.36f, .draught = 0.20f, .carrySpeed = 0.78f, .throwSpeed = 3.0f, .price = 56, .meal = 300.0f},
        {.id = "fire-stew", .name = "a pot of fire stew", .mesh = PropKind::FireStewPot, .radius = 0.27f, .height = 0.36f, .draught = 0.20f, .carrySpeed = 0.78f, .throwSpeed = 3.0f, .price = 84, .meal = 480.0f},
        {.id = "honey-cakes", .name = "a plate of honey cakes", .mesh = PropKind::HoneyCakes, .radius = 0.28f, .height = 0.26f, .draught = 0.08f, .carrySpeed = 0.94f, .price = 122, .meal = 420.0f},
        {.id = "planks", .name = "a stack of planks", .mesh = PropKind::PlankStack, .radius = 0.40f, .height = 0.28f, .grip = 0.42f, .draught = 0.14f, .carrySpeed = 0.80f, .throwSpeed = 3.6f, .price = 25, .planks = 10},
        {.id = "tool-crate", .name = "a crate of tools", .mesh = PropKind::ToolCrate, .radius = 0.33f, .height = 0.40f, .draught = 0.26f, .carrySpeed = 0.72f, .throwSpeed = 3.0f, .price = 72},
        {.id = "clothes-crate", .name = "a crate of warm clothes", .mesh = PropKind::ClothesCrate, .radius = 0.33f, .height = 0.34f, .draught = 0.12f, .carrySpeed = 0.86f, .price = 145},
        // From the animals there (homestead/Livestock.hpp), and what is cooked with it
        {.id = "egg-basket", .name = "a basket of eggs", .mesh = PropKind::EggBasket, .radius = 0.25f, .height = 0.30f, .draught = 0.08f, .carrySpeed = 0.95f, .throwSpeed = 3.0f, .price = 18, .food = true},
        {.id = "milk-churn", .name = "a churn of milk", .mesh = PropKind::MilkChurn, .radius = 0.21f, .height = 0.54f, .grip = 0.45f, .draught = 0.28f, .carrySpeed = 0.80f, .throwSpeed = 3.0f, .price = 16, .food = true},
        {.id = "pancakes", .name = "a stack of pancakes", .mesh = PropKind::PancakePlate, .radius = 0.28f, .height = 0.30f, .draught = 0.08f, .carrySpeed = 0.94f, .price = 88, .meal = 420.0f},
        {.id = "omelette", .name = "an omelette", .mesh = PropKind::OmelettePan, .radius = 0.28f, .height = 0.14f, .draught = 0.08f, .carrySpeed = 0.92f, .price = 52, .meal = 280.0f},
    };
    for (const auto& [id, pet] : petTypes())
        list.push_back({.id = id, .name = std::string("a ") + propDef(pet.stands).name, .mesh = pet.sits, .radius = pet.dog ? 0.20f : 0.14f, .height = pet.dog ? 0.55f : 0.36f, .grip = 0.95f, .draught = pet.dog ? 0.30f : 0.17f, .carrySpeed = pet.dog ? 0.85f : 0.97f, .throwSpeed = 0.0f, .pet = &pet});
    for (const InstrumentType& i : instruments()) list.push_back({.id = std::string(i.id), .name = std::string(i.name), .mesh = i.mesh, .radius = 0.18f, .height = 0.20f, .grip = 0.5f, .draught = 0.06f, .carrySpeed = 0.97f, .throwSpeed = 3.0f, .instrument = &i, .gear = Tool::Instrument, .kind = static_cast<uint8_t>(&i - instruments().data()), .cost = i.price, .market = true, .about = std::string(i.about)});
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
    // For the pack. What the crew needs to keep her afloat is cheap
    struct ToolRow {
        const char *id, *name, *about;
        Tool gear;
        PropKind mesh;
        uint16_t cost;
        float radius, height;
    };
    for (const ToolRow& t : std::initializer_list<ToolRow>{
             {"shovel", "a shovel", "To dig where the cross is.", Tool::Shovel, PropKind::Shovel, 8, 0.30f, 0.12f},
             {"map-case", "a map case", "Keeps the treasure maps that the crew has found.", Tool::Map, PropKind::MapScroll, 6, 0.22f, 0.08f},
             {"hammer", "a hammer", "Nails planks over holes, and moves furniture.", Tool::Hammer, PropKind::Hammer, 8, 0.18f, 0.08f},
             {"bucket", "a bucket", "To bail her out.", Tool::Bucket, PropKind::Bucket, 6, 0.17f, 0.30f},
             {"spyglass", "a spyglass", "Brings far shores near.", Tool::Spyglass, PropKind::Spyglass, 40, 0.18f, 0.08f},
             {"insect-net", "a net", "For butterflies, and whatever else is quick.", Tool::Net, PropKind::BugNet, 18, 0.30f, 0.14f},
             {"axe", "an axe", "Trees become timber.", Tool::Axe, PropKind::Axe, 25, 0.28f, 0.10f},
             {"pickaxe", "a pickaxe", "Rocks become stone and iron.", Tool::Pickaxe, PropKind::Pickaxe, 30, 0.30f, 0.12f},
             {"watering-can", "a watering can", "For the fields of an island of your own.", Tool::WateringCan, PropKind::WateringCan, 15, 0.18f, 0.28f},
         }) list.push_back({.id = t.id, .name = t.name, .mesh = t.mesh, .radius = t.radius, .height = t.height, .grip = 0.75f, .draught = 0.05f, .throwSpeed = 3.0f, .gear = t.gear, .cost = t.cost, .market = true, .about = t.about});
    for (size_t i = 0; i < lanterns().size(); ++i) {
        const LanternType& l = lanterns()[i];
        list.push_back({.id = std::string(l.id), .name = std::string(l.name), .mesh = l.mesh, .radius = 0.14f, .height = l.hangs, .grip = 0.75f, .draught = 0.10f, .throwSpeed = 3.0f, .gear = Tool::Lantern, .kind = static_cast<uint8_t>(i), .cost = l.price, .market = l.market, .about = std::string(l.about), .lantern = &l});
    }
    for (size_t i = 0; i < weapons().size(); ++i) {
        const WeaponType& w = weapons()[i];
        std::string name = w.name;
        name[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(name[0])));
        list.push_back({.id = "weapon-" + w.id, .name = "a " + name, .mesh = w.mesh, .radius = 0.30f, .height = 0.10f, .grip = 0.75f, .draught = 0.05f, .throwSpeed = 3.0f, .gear = Tool::Weapon, .kind = static_cast<uint8_t>(i), .cost = w.price, .about = w.words});
    }
    for (size_t i = 0; i < kRodCount; ++i) {
        const RodType& r = rodType(static_cast<RodKind>(i));
        list.push_back({.id = std::string("rod-") + r.id, .name = r.name, .mesh = rodMesh(static_cast<RodKind>(i)), .radius = 0.40f, .height = 0.10f, .grip = 0.75f, .draught = 0.05f, .throwSpeed = 3.0f, .gear = Tool::Rod, .kind = static_cast<uint8_t>(i), .cost = r.price, .about = r.remark});
    }
    OCEAN_ASSERT(list.size() < 255, "PlayerState::carrying is a byte");
    std::vector<std::string_view> ids;
    for (const ItemType& t : list) ids.push_back(t.id);
    std::ranges::sort(ids);
    OCEAN_ASSERT(std::ranges::adjacent_find(ids) == ids.end(), "two kinds of things with one id: saves would mix them up");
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
uint8_t gearItem(Tool gear, uint8_t kind) {
    const auto it = std::ranges::find_if(itemTypes(), [&](const ItemType& t) { return t.gear == gear && t.kind == kind; });
    OCEAN_ASSERT(it != itemTypes().end(), "every tool is an item");
    return static_cast<uint8_t>(it - itemTypes().begin());
}
uint16_t gearReturn(uint8_t type) { return type < itemTypes().size() && itemTypes()[type].packed() ? static_cast<uint16_t>(itemTypes()[type].cost / 2) : uint16_t{0}; }
std::string itemName(uint8_t type, uint16_t worth) {
    const ItemType& t = itemTypes()[type];
    return t.isFish() ? fishName(t.fishKind(), worth) : t.pet && worth ? petName(worth) : t.name;
}

} // namespace ocean
