#pragma once

#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <optional>

// Furniture for ships and houses. To add a piece: name it here with its size, and
// draw it in meshes/Decor.cpp. For people to buy it, carry it about and put it on a
// ship, give it a row in kPieces below as well.
namespace ocean {

// Furniture stands on `at`, its front towards local +Z, its back to the wall at -Z.
enum class Furniture : uint8_t {
    CaptainBed, Bunk, Hammock, SeaChest, Desk, Chair, Stool, ArmChair, TeaTable, Bookshelf, Globe, Rug, Plant, Cat, Stove, Counter, Dresser, MessTable, Bench,
    Barrel, Apples, Crate, Sacks, Toilet, WashStand, Bathtub, TowelRack, Treasure,
    Bed, Hearth, BarCounter, WallShelf, HangingLamp, Painting, Wardrobe, WoodBasket, Herbs, KegRack, WallNet,
    // Upgrades for a ship
    Range, FarmSink, IceBox, ButcherBlock, SpiceRack, CoffeePot,
    CopperTub, HighTankToilet, MarbleBasin, LinenShelf, FoldingScreen,
    Sofa, PotBellyStove, Gramophone, ChessTable, TallClock, Aquarium, FloorLamp, Piano,
    FourPoster, NightStand, DressingTable,
    TableLantern, FlowerVase, ShipModel, WallChart,
    // Of a trade
    Anvil, Loom, Millstone, BarberChair, BarberMirror,
    // With the crew's chart on it (items/SeaChart.hpp)
    ChartTable, ChartStand,
    // For fishing (fishing/Fishing.hpp)
    RodRack, FishChest, FishingStep,
    // Of Japanese houses
    Futon, Irori, Tansu, HangingScroll, Andon, Bonsai,
    // For what a ship lives on (items/Stores.hpp): what is on them is drawn by ItemView
    FoodShelf, WoodRack, StoreLocker,
};
struct Furnishing {
    Furniture kind;
    glm::vec3 at;
    float yaw = 0.0f;
    int variant = 0;
};
// Collision: half extents and height; height 0 = walk over or through it.
inline glm::vec3 furnitureSize(Furniture kind) {
    using F = Furniture;
    switch (kind) {
    case F::CaptainBed: return {0.80f, 0.62f, 1.10f};
    case F::Bunk: return {0.98f, 1.75f, 0.42f};
    case F::Hammock: return {0.36f, 1.0f, 1.05f};
    case F::SeaChest: return {0.42f, 0.55f, 0.27f};
    case F::Desk: return {0.90f, 0.80f, 0.42f};
    case F::Chair: return {0.24f, 0.46f, 0.24f};
    case F::Stool: return {0.19f, 0.46f, 0.19f};
    case F::ArmChair: return {0.42f, 0.46f, 0.38f};
    case F::TeaTable: return {0.40f, 0.62f, 0.40f};
    case F::Bookshelf: return {0.65f, 1.9f, 0.18f};
    case F::Globe: return {0.25f, 1.1f, 0.25f};
    case F::Plant: return {0.20f, 0.9f, 0.20f};
    case F::Stove: return {0.68f, 1.05f, 0.45f};
    case F::Counter: return {0.90f, 0.90f, 0.31f};
    case F::Dresser: return {0.62f, 1.8f, 0.24f};
    case F::MessTable: return {1.20f, 0.78f, 0.42f};
    case F::Bench: return {1.10f, 0.44f, 0.16f};
    case F::Barrel:
    case F::Apples: return {0.32f, 0.85f, 0.32f};
    case F::Crate: return {0.36f, 0.72f, 0.36f};
    case F::Sacks: return {0.40f, 0.55f, 0.30f};
    case F::Toilet: return {0.42f, 0.50f, 0.32f};
    case F::WashStand: return {0.36f, 0.85f, 0.22f};
    case F::Bathtub: return {0.44f, 0.62f, 0.85f};
    case F::TowelRack: return {0.35f, 1.0f, 0.10f};
    case F::Treasure: return {0.95f, 0.60f, 0.65f};
    case F::Bed: return {0.78f, 0.62f, 1.08f};
    case F::Hearth: return {0.86f, 1.26f, 0.36f};
    case F::BarCounter: return {1.55f, 1.02f, 0.34f};
    case F::Wardrobe: return {0.55f, 1.95f, 0.28f};
    case F::WoodBasket: return {0.26f, 0.5f, 0.26f};
    case F::KegRack: return {1.30f, 1.15f, 0.32f};
    case F::Range: return {0.95f, 2.08f, 0.46f};
    case F::FarmSink: return {0.72f, 0.92f, 0.32f};
    case F::IceBox: return {0.44f, 1.45f, 0.33f};
    case F::ButcherBlock: return {0.58f, 0.92f, 0.42f};
    case F::CoffeePot: return {0.17f, 0.36f, 0.12f};
    case F::CopperTub: return {0.50f, 0.74f, 0.95f};
    case F::HighTankToilet: return {0.32f, 1.98f, 0.38f};
    case F::MarbleBasin: return {0.66f, 0.88f, 0.28f};
    case F::LinenShelf: return {0.42f, 1.42f, 0.20f};
    case F::FoldingScreen: return {0.78f, 1.65f, 0.14f};
    case F::Sofa: return {1.05f, 0.46f, 0.42f};
    case F::PotBellyStove: return {0.32f, 1.05f, 0.32f};
    case F::Gramophone: return {0.27f, 1.30f, 0.27f};
    case F::ChessTable: return {0.38f, 0.74f, 0.38f};
    case F::TallClock: return {0.27f, 2.0f, 0.18f};
    case F::Aquarium: return {0.58f, 1.30f, 0.24f};
    case F::FloorLamp: return {0.17f, 1.62f, 0.17f};
    case F::Piano: return {0.78f, 1.25f, 0.33f};
    case F::FourPoster: return {0.90f, 0.62f, 1.12f};
    case F::NightStand: return {0.25f, 0.60f, 0.21f};
    case F::DressingTable: return {0.56f, 0.78f, 0.25f};
    case F::TableLantern: return {0.09f, 0.28f, 0.09f};
    case F::FlowerVase: return {0.08f, 0.20f, 0.08f};
    case F::ShipModel: return {0.30f, 0.46f, 0.10f};
    case F::Anvil: return {0.42f, 0.85f, 0.26f};
    case F::Loom: return {0.80f, 1.60f, 0.52f};
    case F::Millstone: return {0.62f, 0.90f, 0.62f};
    case F::BarberChair: return {0.34f, 0.56f, 0.42f};
    case F::BarberMirror: return {0.68f, 0.86f, 0.23f};
    case F::ChartTable: return {0.86f, 0.86f, 0.58f};
    case F::ChartStand: return {0.42f, 1.02f, 0.30f};
    case F::RodRack: return {0.62f, 1.00f, 0.17f};
    case F::FishChest: return {0.46f, 0.62f, 0.29f};
    case F::FishingStep: return {0.75f, 0.34f, 0.42f}; // low enough to walk onto
    case F::FoodShelf: return {0.62f, 1.52f, 0.25f};
    case F::WoodRack: return {0.80f, 1.42f, 0.28f};
    case F::StoreLocker: return {0.74f, 0.56f, 0.34f};
    case F::Futon: return {0.80f, 0.20f, 1.05f};
    case F::Irori: return {0.55f, 0.07f, 0.55f};
    case F::Tansu: return {0.58f, 1.12f, 0.24f};
    case F::Andon: return {0.15f, 0.75f, 0.15f};
    case F::Bonsai: return {0.25f, 0.95f, 0.18f};
    default: return {0.0f, 0.0f, 0.0f};
    }
}

// Pieces that shine: a lamp or fire in the furniture's own space.
struct FurnitureLight {
    glm::vec3 at, color;
    float radius, intensity, flicker, dayFactor;
};
inline std::optional<FurnitureLight> furnitureLight(Furniture kind) {
    switch (kind) {
    case Furniture::HangingLamp: return FurnitureLight{{0.0f, 1.84f, 0.0f}, {1.0f, 0.76f, 0.52f}, 8.5f, 0.55f, 0.12f, 8.0f};
    case Furniture::Hearth: return FurnitureLight{{0.0f, 0.62f, 0.62f}, {1.0f, 0.50f, 0.22f}, 7.5f, 0.80f, 1.0f, 8.5f};
    case Furniture::Stove: return FurnitureLight{{0.0f, 0.55f, 0.70f}, {1.0f, 0.42f, 0.15f}, 3.5f, 0.30f, 0.8f, 8.0f};
    case Furniture::Range: return FurnitureLight{{-0.40f, 0.50f, 0.72f}, {1.0f, 0.42f, 0.15f}, 4.0f, 0.36f, 0.8f, 8.0f};
    case Furniture::PotBellyStove: return FurnitureLight{{0.0f, 0.45f, 0.55f}, {1.0f, 0.45f, 0.17f}, 4.5f, 0.42f, 0.8f, 8.0f};
    case Furniture::FloorLamp: return FurnitureLight{{0.0f, 1.42f, 0.0f}, {1.0f, 0.76f, 0.50f}, 5.5f, 0.45f, 0.1f, 6.5f};
    case Furniture::NightStand: return FurnitureLight{{0.0f, 0.88f, 0.05f}, {1.0f, 0.74f, 0.48f}, 3.5f, 0.26f, 0.12f, 6.5f};
    case Furniture::ChartTable: return FurnitureLight{{0.76f, 1.10f, -0.48f}, {1.0f, 0.74f, 0.46f}, 4.0f, 0.34f, 0.15f, 6.5f};
    case Furniture::ChartStand: return FurnitureLight{{0.0f, 1.32f, -0.26f}, {1.0f, 0.72f, 0.42f}, 2.6f, 0.24f, 0.15f, 6.5f};
    case Furniture::TableLantern: return FurnitureLight{{0.0f, 0.20f, 0.0f}, {1.0f, 0.70f, 0.42f}, 4.0f, 0.30f, 0.2f, 6.5f};
    case Furniture::Aquarium: return FurnitureLight{{0.0f, 1.0f, 0.45f}, {0.45f, 0.85f, 0.95f}, 3.0f, 0.16f, 0.05f, 6.5f};
    case Furniture::Irori: return FurnitureLight{{0.0f, 0.45f, 0.0f}, {1.0f, 0.46f, 0.18f}, 5.0f, 0.42f, 0.9f, 8.0f};
    case Furniture::Andon: return FurnitureLight{{0.0f, 0.82f, 0.0f}, {1.0f, 0.70f, 0.42f}, 4.5f, 0.34f, 0.12f, 6.5f};
    default: return std::nullopt;
    }
}

// --- What can be bought, carried and put on a ship

enum class Area : uint8_t { Kitchen, Head, Living, Bedroom, Decoration, Cargo, Count };
enum class Mount : uint8_t { Floor, Wall, Ceiling };
struct FurniturePiece {
    Furniture kind;
    int variant;
    const char* id;
    const char* name; // with its article
    Area area;
    uint16_t price; // gold; 0 = not for sale
};
// The row is what ItemType and PropKind are numbered by: add new ones at the end of their area
// as you like, everything follows.
inline constexpr auto kPieces = std::to_array<FurniturePiece>({
    // Kitchen
    {Furniture::Stove, 0, "stove", "an iron stove", Area::Kitchen, 45},
    {Furniture::Range, 0, "range", "a copper-hooded range", Area::Kitchen, 240},
    {Furniture::Counter, 0, "baking-counter", "a baking counter", Area::Kitchen, 40},
    {Furniture::Counter, 1, "washing-counter", "a washing-up counter", Area::Kitchen, 40},
    {Furniture::FarmSink, 0, "farm-sink", "a stone sink with a pump", Area::Kitchen, 120},
    {Furniture::ButcherBlock, 0, "butcher-block", "a butcher's block", Area::Kitchen, 85},
    {Furniture::IceBox, 0, "ice-box", "an oak ice box", Area::Kitchen, 130},
    {Furniture::Dresser, 0, "dresser", "a dresser with crockery", Area::Kitchen, 60},
    {Furniture::MessTable, 0, "mess-table", "a laid table", Area::Kitchen, 55},
    {Furniture::Bench, 0, "bench", "a bench", Area::Kitchen, 20},
    {Furniture::SpiceRack, 0, "spice-rack", "a spice rack", Area::Kitchen, 35},
    {Furniture::CoffeePot, 0, "coffee-pot", "a coffee pot with cups", Area::Kitchen, 25},
    // Head and washroom
    {Furniture::Toilet, 0, "toilet", "a wooden toilet", Area::Head, 30},
    {Furniture::HighTankToilet, 0, "high-tank-toilet", "a toilet with a pull chain", Area::Head, 140},
    {Furniture::WashStand, 0, "wash-stand", "a wash stand", Area::Head, 35},
    {Furniture::WashStand, 1, "blue-wash-stand", "a blue wash stand", Area::Head, 35},
    {Furniture::MarbleBasin, 0, "marble-basin", "a marble basin with a mirror", Area::Head, 160},
    {Furniture::Bathtub, 0, "bathtub", "a bathtub", Area::Head, 60},
    {Furniture::CopperTub, 0, "copper-tub", "a copper tub", Area::Head, 230},
    {Furniture::TowelRack, 0, "towel-rack", "a towel rack", Area::Head, 20},
    {Furniture::LinenShelf, 0, "linen-shelf", "a linen shelf", Area::Head, 60},
    {Furniture::FoldingScreen, 0, "folding-screen", "a folding screen", Area::Head, 55},
    {Furniture::Rug, 1, "bath-mat", "a round bath mat", Area::Head, 15},
    {Furniture::Rug, 2, "blue-bath-mat", "a blue bath mat", Area::Head, 15},
    // Living
    {Furniture::ArmChair, 0, "armchair", "an armchair", Area::Living, 45},
    {Furniture::Sofa, 0, "sofa", "a deep sofa", Area::Living, 150},
    {Furniture::TeaTable, 0, "tea-table", "a tea table", Area::Living, 35},
    {Furniture::TeaTable, 1, "card-table", "a card table", Area::Living, 35},
    {Furniture::ChessTable, 0, "chess-table", "a chess table", Area::Living, 90},
    {Furniture::Desk, 0, "desk", "a writing desk", Area::Living, 70},
    {Furniture::ChartTable, 0, "chart-table", "a chart table", Area::Living, 120},
    {Furniture::ChartStand, 0, "chart-stand", "a chart stand", Area::Living, 60},
    {Furniture::Chair, 0, "chair", "a chair", Area::Living, 15},
    {Furniture::Stool, 0, "stool", "a stool", Area::Living, 10},
    {Furniture::Bookshelf, 0, "bookshelf", "a bookshelf", Area::Living, 70},
    {Furniture::Globe, 0, "globe", "a globe", Area::Living, 65},
    {Furniture::PotBellyStove, 0, "pot-belly-stove", "a pot-bellied stove", Area::Living, 130},
    {Furniture::Gramophone, 0, "gramophone", "a gramophone", Area::Living, 170},
    {Furniture::TallClock, 0, "tall-clock", "a tall clock", Area::Living, 140},
    {Furniture::Aquarium, 0, "aquarium", "an aquarium", Area::Living, 200},
    {Furniture::Piano, 0, "piano", "a piano", Area::Living, 280},
    // Bedroom
    {Furniture::Bunk, 0, "bunk-1", "a bunk bed", Area::Bedroom, 50},
    {Furniture::Bunk, 1, "bunk-2", "a bunk bed", Area::Bedroom, 0},
    {Furniture::Bunk, 2, "bunk-3", "a bunk bed", Area::Bedroom, 0},
    {Furniture::Bunk, 3, "bunk-4", "a bunk bed", Area::Bedroom, 0},
    {Furniture::Bunk, 4, "bunk-5", "a bunk bed", Area::Bedroom, 0},
    {Furniture::Hammock, 0, "hammock", "a hammock", Area::Bedroom, 25},
    {Furniture::CaptainBed, 0, "captain-bed", "a captain's bed", Area::Bedroom, 90},
    {Furniture::Bed, 1, "country-bed", "a country bed", Area::Bedroom, 80},
    {Furniture::FourPoster, 0, "four-poster", "a four-poster bed", Area::Bedroom, 260},
    {Furniture::NightStand, 0, "night-stand", "a bedside table with a lamp", Area::Bedroom, 50},
    {Furniture::DressingTable, 0, "dressing-table", "a dressing table", Area::Bedroom, 95},
    {Furniture::Wardrobe, 0, "wardrobe", "a wardrobe", Area::Bedroom, 85},
    {Furniture::SeaChest, 0, "sea-chest", "a sea chest", Area::Bedroom, 30},
    {Furniture::SeaChest, 1, "painted-sea-chest", "a painted sea chest", Area::Bedroom, 30},
    // Decoration
    {Furniture::Rug, 0, "round-rug", "a round rug", Area::Decoration, 30},
    {Furniture::Rug, 3, "small-rug", "a small rug", Area::Decoration, 30},
    {Furniture::Rug, 4, "large-rug", "a large rug", Area::Decoration, 55},
    {Furniture::Plant, 0, "leafy-plant", "a leafy plant", Area::Decoration, 20},
    {Furniture::Plant, 1, "cactus", "a cactus", Area::Decoration, 20},
    {Furniture::Plant, 2, "flower-pot", "a pot of flowers", Area::Decoration, 20},
    {Furniture::FlowerVase, 0, "flower-vase", "a vase of flowers", Area::Decoration, 12},
    {Furniture::TableLantern, 0, "table-lantern", "a table lantern", Area::Decoration, 25},
    {Furniture::HangingLamp, 0, "hanging-lamp", "a hanging lamp", Area::Decoration, 40},
    {Furniture::FloorLamp, 0, "floor-lamp", "a standing lamp", Area::Decoration, 60},
    {Furniture::Painting, 0, "island-painting", "a painting of an island", Area::Decoration, 25},
    {Furniture::Painting, 1, "sunset-painting", "a painting of a sunset", Area::Decoration, 25},
    {Furniture::WallChart, 0, "wall-chart", "an old sea chart", Area::Decoration, 45},
    {Furniture::WallShelf, 0, "jar-shelf", "a wall shelf with jars", Area::Decoration, 30},
    {Furniture::WallShelf, 2, "wall-bookshelf", "a wall shelf with books", Area::Decoration, 30},
    {Furniture::WallNet, 0, "fishing-net", "a fishing net for the wall", Area::Decoration, 30},
    {Furniture::ShipModel, 0, "ship-model", "a model ship", Area::Decoration, 110},
    {Furniture::Cat, 0, "ginger-cat", "the ginger cat", Area::Decoration, 0},
    {Furniture::Cat, 1, "grey-cat", "the grey cat", Area::Decoration, 0},
    {Furniture::Cat, 2, "black-cat", "the black cat", Area::Decoration, 0},
    // Cargo
    {Furniture::Barrel, 0, "barrel", "a barrel", Area::Cargo, 10},
    {Furniture::Apples, 0, "apple-barrel", "a barrel of apples", Area::Cargo, 15},
    {Furniture::Apples, 1, "orange-barrel", "a barrel of oranges", Area::Cargo, 15},
    {Furniture::Crate, 0, "crate", "a crate", Area::Cargo, 10},
    {Furniture::Crate, 1, "marked-crate", "a marked crate", Area::Cargo, 10},
    {Furniture::Sacks, 0, "sacks", "some sacks of flour", Area::Cargo, 10},
    {Furniture::RodRack, 0, "rod-rack", "a rack of fishing rods", Area::Cargo, 60},
    {Furniture::FishChest, 0, "fish-chest", "a fish chest", Area::Cargo, 35},
    {Furniture::FishingStep, 0, "fishing-step", "a step to see over the rail", Area::Cargo, 20},
    {Furniture::FoodShelf, 0, "food-shelf", "a shelf for the ship's food", Area::Cargo, 40},
    {Furniture::WoodRack, 0, "wood-rack", "a rack for the ship's planks", Area::Cargo, 30},
    {Furniture::StoreLocker, 0, "store-locker", "a locker for food and planks", Area::Cargo, 40},
    {Furniture::Treasure, 0, "treasure-heap", "a heap of treasure", Area::Cargo, 0},
});
inline constexpr size_t kPieceCount = kPieces.size();
// Where the butt of the so manieth rod stands in a RodRack, as seen from the rack.
inline constexpr int kRackSlots = 10;
constexpr glm::vec3 rackSlot(int i) { return {0.115f * (static_cast<float>(i) - 0.5f * static_cast<float>(kRackSlots - 1)), 0.165f, 0.055f}; }
// Fish can be stowed in these.
constexpr bool holdsFish(Furniture kind) { return kind == Furniture::FishChest || kind == Furniture::IceBox || kind == Furniture::SeaChest; }
constexpr size_t pieceIndex(Furniture kind, int variant) {
    for (size_t i = 0; i < kPieceCount; ++i)
        if (kPieces[i].kind == kind && kPieces[i].variant == variant) return i;
    return kPieceCount;
}

inline Mount furnitureMount(Furniture kind) {
    using F = Furniture;
    switch (kind) {
    case F::Painting: case F::WallShelf: case F::WallNet: case F::SpiceRack: case F::WallChart: case F::HangingScroll: return Mount::Wall;
    case F::HangingLamp: return Mount::Ceiling;
    default: return Mount::Floor;
    }
}
// In the meshes, what hangs in houses is drawn at its height above the floor. On its own it is
// lowered by this, so that its middle (wall) or its hook (ceiling) is at 0.
inline float furnitureLift(Furniture kind) {
    switch (kind) {
    case Furniture::WallShelf: return 1.66f;
    case Furniture::WallNet: return 1.74f;
    case Furniture::HangingLamp: return 2.46f;
    case Furniture::Painting: case Furniture::SpiceRack: case Furniture::WallChart: return 1.55f;
    default: return 0.0f;
    }
}
// How much room it takes up, also for the pieces one can walk over or through. From the floor
// up; around the middle on a wall; from the ceiling down.
inline glm::vec3 furnitureExtent(Furniture kind, int variant) {
    using F = Furniture;
    switch (kind) {
    case F::Rug: return variant == 0 ? glm::vec3{1.15f, 0.02f, 1.15f} : variant == 1 ? glm::vec3{0.55f, 0.02f, 0.55f} : variant == 2 ? glm::vec3{0.48f, 0.02f, 0.48f} : variant == 3 ? glm::vec3{0.95f, 0.02f, 0.55f} : glm::vec3{1.6f, 0.02f, 1.15f};
    case F::Cat: return {0.21f, 0.20f, 0.18f};
    case F::Painting: return {0.36f, 0.56f, 0.05f};
    case F::WallShelf: return {0.62f, 0.80f, 0.24f};
    case F::WallNet: return {0.95f, 1.05f, 0.08f};
    case F::SpiceRack: return {0.42f, 0.46f, 0.13f};
    case F::WallChart: return {0.62f, 0.86f, 0.05f};
    case F::HangingLamp: return {0.20f, 0.62f, 0.20f};
    case F::FourPoster: return {0.90f, 2.10f, 1.12f};
    case F::FlowerVase: return {0.10f, 0.40f, 0.10f};
    default: return furnitureSize(kind);
    }
}

// Colours of a house's furniture (meshes/Decor.cpp).
enum class HousePaint : uint8_t { Cottage, Island, Japan };

} // namespace ocean
