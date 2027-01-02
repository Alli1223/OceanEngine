#pragma once

#include "engine/fishing/FishType.hpp"
#include "engine/fishing/Tackle.hpp"
#include "engine/foraging/FindType.hpp"
#include "engine/world/Furniture.hpp"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cstdint>

namespace ocean {

class MeshBuilder;

// Everything placed on top of the terrain: vegetation, man-made props and
// animals. Each kind has a procedural mesh drawn with instancing. To add one:
// name it here and describe it in PropCatalog.cpp, in the same order.
enum class PropKind : uint16_t {
    // Trees
    Palm0, Palm1, Palm2, Kapok, JungleTree, Mangrove, Banana, Bamboo,
    Oak, Beech, Birch, Maple, Pine, Spruce, Fir, DeadTree,
    // Undergrowth
    Bush0, Bush1, FlowerBush, Heather, Fern, Grass, TallGrass, Reeds, Flowers, Agave, Mushrooms,
    // Ground and sea floor
    Rock0, Rock1, Boulder, Log, Stump, Driftwood, Kelp, Seagrass, Coral0, Coral1,
    // Man-made
    // Houses: each is followed by its inside (HouseType.hpp)
    Hut, HutInside, StiltHouse, StiltHouseInside, BeachBar, BeachBarInside, BoatShed, BoatShedInside,
    Cottage, CottageInside, StoneCottage, StoneCottageInside, House, HouseInside, Tavern, TavernInside, GeneralStore, GeneralStoreInside,
    LogCabin, LogCabinInside, Farmhouse, FarmhouseInside, CaptainsHouse, CaptainsHouseInside, Longhouse, LonghouseInside,
    WhiteHouse, WhiteHouseInside, BeachHouse, BeachHouseInside, TallHut, TallHutInside, Bookshop, BookshopInside,
    Smithy, SmithyInside, Windmill, WindmillInside, WeaversHouse, WeaversHouseInside, NetLoft, NetLoftInside,
    TradingPost, TradingPostInside, BarberShop, BarberShopInside, BarberHut, BarberHutInside, HarbourOffice, HarbourOfficeInside,
    FestoonPole, StringLights, BuntingLine, MarketStall, FishStall, TownBench, FlowerBed, Vegetables, SignPost, PavingStones, Laundry, WoodPile, Cart, ChimneySmoke,
    Lantern, Torch, Campfire, Well, Barrels, Fence, FishRack, Tent,
    Dock, PierDeck, PierGate, HarbourCrane, Bollard, NoticeBoard, Rowboat, Sailboat, Lighthouse, StandingStone, Statue,
    // Ships and people (always drawn as moving instances)
    SloopHull, ShipWheel, Rudder, Yard, SailCloth, Capstan, Anchor, AnchorCable, ShipFlag, Cleat, Rope, RopeLoop, Gangplank,
    GalleonHull, GalleonInterior, GalleonSail, GalleonTopsail,
    GalleonHull80s, GalleonInterior80s, GalleonSail80s, GalleonTopsail80s,
    WarGalleonHull, WarGalleonSail, WarGalleonTopsail, GunCarriage, GunBarrel, RoundShot, GunSmoke, GunFlash, Spark, Splinter,
    Cutlass, Rapier, Greatsword, Pistol, Musket, Blunderbuss, ShortBow, Longbow, BowString, Arrow, MusketBall, ShotTrail, // a bow is drawn without its string: that moves
    WeaponStall, ArcheryTarget, TrainingDummy,
    BargeHull, BargeInterior, BargeRudder, BargeBoom, BargeFurled, BargeSail, BargePennant,
    JunkHull, JunkInterior, JunkRudder, JunkBoom, JunkFurled, JunkSail, JunkPennant,
    GreatBritainHull, GreatBritainInterior, GreatBritainRudder, GreatBritainCourse, GreatBritainTopsail, GreatBritainBoom, GreatBritainFurled, GreatBritainSpanker,
    RoyalClipperHull, RoyalClipperInterior, RoyalClipperRudder, RoyalClipperCourse, RoyalClipperTopsail,
    RowboatHull, Oar, Davit, BoatLantern,
    WheelBrass, WheelIron, WheelGilded, // instead of ShipWheel (boats/Shipyard.hpp)
    Binnacle, CompassCard, CoursePointer, Belfry, ShipBell, CrewBoard, ManifestBoard, JobBoard, Brace,
    ChartInk, ChartLand, ChartPaper, ChartHouse, ChartShip, ChartPin, ChartDot, // on the chart table
    Broom, WateringCan, FishingRod, Basket, Mug, HandLantern, Blanket, Apple, OpenBook,
    FishingLine, // a length of it, along +Z: params.z = its length by its thickness
    // Things to find and to use (engine/items)
    ChestSmall, Chest, ChestGrand, Bottle, Shovel, MapScroll, DugHole,
    LeakHole, LeakPatch, WaterDrop, BilgeWater, BilgePump, PumpHandle, Bucket, BucketFull, Hammer, Spyglass,
    RumKeg, FruitCrate, SpiceBox, WoolBale, CheeseBox, HoneyCrate, FishBarrel, Sailcloth, MailSack, HenCrate, GlassCrate, WeddingCake, Strongbox,
    // Animals
    Seagull, Parrot, Songbird, Butterfly, Fish, Turtle, Dolphin, Crab, Deer, Rabbit, Sheep, Firefly, Hen,
    Beehive, Bee, Glint,
    // The volcanic, the snowy and the cherry blossom islands
    CraterSmoke, Steam, Basalt, LavaBomb, HotSpring,
    IceFloe, Snowman, Penguin, Seal,
    CherryTree, StoneLantern, Torii, Pagoda, KoiPond, Koi,
    ObsidianCrate, PepperCrate, FurBale, IceBlock, TeaChest, SilkRolls,
    BasaltHouse, BasaltHouseInside, TeaHouse, TeaHouseInside, Minka, MinkaInside,
    // Rock pools (RockPool.hpp), their water, and what one catches things with
    PoolLarge, PoolMiddling, PoolSmall, PoolWaterLarge, PoolWaterMiddling, PoolWaterSmall, BugNet,
    // The Japanese islands: their woods, houses, streets and rice
    WeepingCherry, RedMaple, Cedar, TallBamboo, Hydrangea,
    PaperHouse, PaperHouseInside, Machiya, MachiyaInside, Ryokan, RyokanInside, SilkHouse, SilkHouseInside,
    ScrollShop, ScrollShopInside, MerchantHouse, MerchantHouseInside, HairHouse, HairHouseInside,
    LanternLine, BambooPole, WoodenStall, WoodenFishStall, RoofedWell, ZenGarden, ArchedBridge,
    PaddyYoung, PaddyLush, PaddyWater, Scarecrow, Crane,
    // Large harbours
    Warehouse, WarehouseInside, QuayWall, QuayStairs, QuayCrane, CargoStack, NetRack, AnchorPile, HarbourBeacon,
    PierLadder, // on the side of every pier
    Humpback, Orca, Manta, // life of the sea (SeaLife.hpp)
    Wreck, SeaCave, DivingHelmet, // Undersea.hpp
    ConcertinaEnd, ConcertinaFold,
    // One's own island (homestead/)
    LandOffice, LandOfficeInside, SettlersCabin, SettlersCabinInside, SettlersHouse, SettlersHouseInside, Stockyard, StockBoard, TimberBundle, StoneBlocks, IronChest, Axe, Pickaxe, Chips, SaplingBed,
    // Its fields (homestead/Crop.hpp)
    Field, FieldWet, Sprout, Carrots, CarrotsRipe, Cabbages, CabbagesRipe, Wheat, WheatRipe, Sunflowers, SunflowersRipe, Tomatoes, TomatoesRipe, Peppers, PeppersRipe, Pumpkins, PumpkinsRipe, Tea, TeaRipe,
    RainBarrel, CarrotCrate, CabbageCrate, WheatSheaf, SunflowerPail, TomatoCrate, PumpkinCrate,
    Wagon, WagonWheel, Barrow, BarrowWheel, FreightWagon, FreightWheel, LanternWagon, LanternWheel, FestivalWagon, FestivalWheel, // each wheel after its own
    // The main building there, in every style and size (homestead/Office.hpp)
    StoneOffice, StoneOfficeInside, WhiteOffice, WhiteOfficeInside, PaperOffice, PaperOfficeInside, TimberLodge, TimberLodgeInside, StoneHall, StoneHallInside, WhiteVilla, WhiteVillaInside, TiledHouse, TiledHouseInside, GreatLodge, GreatLodgeInside, StoneManor, StoneManorInside, GrandVilla, GrandVillaInside, TiledHall, TiledHallInside,
    // What is made there (homestead/Recipe.hpp), and the bench for boards
    FlourSack, BreadBasket, PieTray, StewPot, FireStewPot, HoneyCakes, PlankStack, ToolCrate, ClothesCrate, SawBench,
    // Its animals (homestead/Livestock.hpp), their pens and what comes of them
    Goat, GoatHead, Cow, CowHead, SheepWoolly, SheepShorn, SheepHead, Egg, HenRun, Paddock, EggBasket, MilkChurn, PancakePlate, OmelettePan, Heart, HayHeap,
    // Instruments (items/Music.hpp)
    Concertina, Fiddle, FiddleBow, TinWhistle, HandDrum, Drumstick, Bandstand,
    // Pets (items/Pet.hpp)
    GingerCat, GingerCatSits, GingerCatLies, GingerCatTail,
    TuxedoCat, TuxedoCatSits, TuxedoCatLies, TuxedoCatTail,
    GreyCat, GreyCatSits, GreyCatLies, GreyCatTail,
    GoldenDog, GoldenDogSits, GoldenDogLies, GoldenDogTail,
    SpottedDog, SpottedDogSits, SpottedDogLies, SpottedDogTail,
    BlackDog, BlackDogSits, BlackDogLies, BlackDogTail,
    // Of a town that has grown (homestead/Town.hpp). The great works: one for every step
    Schoolhouse, SchoolhouseInside, Museum, MuseumInside, Slipway, GreatLight0, GreatLight1, GreatLight2, GreatLight3, Cathedral0, Cathedral1, Cathedral2, Cathedral3,
    // Paths, 1.2 m of each, and what fills the corners of those that cover the ground. Blocks of a quay (Paths.cpp)
    SteppingStones, Flagstones, FlagstoneTurn, GravelTrail, GravelPath, GravelTurn, PlankTrail, Boardwalk, BoardwalkTurn,
    StoneQuay, StoneQuayFoot, StoneQuaySteps, WoodenQuay, WoodenQuayFoot, WoodenQuaySteps,
    PierSteps, // from the beach up to a pier of one's own
    CandleLantern, PaperLantern, BullseyeLantern, GlowJar, StormLantern, // to hold (items/Lantern.hpp); and HandLantern
    // Houses that people have added to, as they come up: outside and inside in turn (HousePlan.hpp). They stay last
    PlannedHouse, PlannedHouseLast = PlannedHouse + 255,
    Count
};
// Kinds that are part of the world; after them comes the movable furniture of ships, one
// kind for every piece in every style (kPieces, ShipStyle), then fish, rods and bobbers (fishing/), and what is gathered (foraging/).
inline constexpr size_t kWorldKindCount = static_cast<size_t>(PropKind::Count);
inline constexpr size_t kFurnitureStyles = 2;
inline constexpr size_t kFirstFish = kWorldKindCount + kPieceCount * kFurnitureStyles;
inline constexpr size_t kFirstRod = kFirstFish + kFishKindCount * kDonenessCount;
inline constexpr size_t kFirstBobber = kFirstRod + kRodCount;
inline constexpr size_t kFirstFind = kFirstBobber + kBobberCount;
inline constexpr size_t kPropKindCount = kFirstFind + kFindKindCount;
constexpr PropKind findMesh(FindKind kind) { return static_cast<PropKind>(kFirstFind + static_cast<size_t>(kind)); }
constexpr PropKind fishMesh(FishKind kind, Doneness done) { return static_cast<PropKind>(kFirstFish + static_cast<size_t>(kind) * kDonenessCount + static_cast<size_t>(done)); } // one metre long
constexpr PropKind rodMesh(RodKind kind) { return static_cast<PropKind>(kFirstRod + static_cast<size_t>(kind)); }
constexpr PropKind bobberMesh(BobberKind kind) { return static_cast<PropKind>(kFirstBobber + static_cast<size_t>(kind)); }
constexpr PropKind pieceMesh(size_t piece, size_t style) { return static_cast<PropKind>(kWorldKindCount + piece * kFurnitureStyles + style); }

// GPU layout: shaders/include/mesh.glsl (Instance). 48 bytes.
struct PropInstance {
    glm::vec4 positionScale{0.0f, 0.0f, 0.0f, 1.0f}; // xyz world position, w uniform scale
    glm::vec4 rotation{0.0f, 0.0f, 0.0f, 1.0f};      // unit quaternion (xyzw)
    glm::vec4 params{0.0f};                          // x random [0,1), y tint / gait / flap strength (>= 2: floats on water), z emissive scale or wing tint, w animation phase
};
static_assert(sizeof(PropInstance) == 48);
inline constexpr float kScorched = 16.0f; // the same: a dark rock
inline constexpr float kPlanned = 64.0f, kForbidden = 128.0f; // the same: something that is not there yet, and something that can't go there
inline constexpr float kInPool = 32.0f;   // light plays on it, as under water
inline constexpr float kSnowed = 8.0f; // added to params.x: snow lies on it (shaders/mesh.frag)

// GPU layout: shaders/include/lights.glsl (PointLight). 48 bytes.
struct PointLight {
    glm::vec3 position{0.0f};
    float radius = 10.0f;     // influence radius (smooth falloff to zero)
    glm::vec3 color{1.0f};
    float intensity = 1.0f;
    float flicker = 0.0f;     // 0 = steady lamp, 1 = open flame
    float seed = 0.0f;
    float dayFactor = 0.0f;   // brightness multiplier during the day (0 = only at night)
    float indoor = 0.0f;      // 1 = in a ship's cabin: lights nothing outside it; 2 = in a house (WorldRenderer fills in which room)
};
static_assert(sizeof(PointLight) == 48);

inline constexpr int kPropLodCount = 3;

struct PropDef {
    PropKind kind;
    const char* name;
    float drawDistance;   // metres
    float shadowDistance; // 0 = never casts shadows
    // Distances at which the coarser meshes take over; 0 = there is only one mesh.
    float lod1, lod2;
    void (*build)(MeshBuilder&, int lod);
    bool apart = false;    // few but rich in detail: culled and given its level of detail one by one
    bool openings = false; // mesh 2 is for the shadows: coarse, but the sun shines in through its windows
    bool water = false;    // seen through: drawn after everything else (shaders/pool.frag)
};
const PropDef& propDef(PropKind kind);

} // namespace ocean
