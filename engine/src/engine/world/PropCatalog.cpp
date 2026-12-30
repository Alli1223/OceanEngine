#include "engine/world/Props.hpp"
#include "engine/boats/BoatType.hpp"
#include "engine/world/meshes/Meshes.hpp"

#include <utility>

namespace ocean {

namespace {

using K = PropKind;
using B = MeshBuilder;

// A house is drawn in full, inside and out, up to this distance; beyond it the windows are painted on.
constexpr float kHouseDetail = 42.0f;
template <PropKind kind>
constexpr PropDef houseOutside(const char* name) {
    return {kind, name, 1700, 400, kHouseDetail, 1700, [](B& b, int lod) { meshHouse(b, kind, lod); }, true, true};
}
template <PropKind kind>
constexpr PropDef houseInside(const char* name) {
    return {kind, name, kHouseDetail, 0, 0, 0, [](B& b, int) { meshHouseInside(b, kind); }, true};
}

// clang-format off
constexpr std::array<PropDef, kWorldKindCount> kCatalog{{
    // kind             name              draw    shadow  lod1   lod2   mesh
    {K::Palm0,          "palm A",         1700,   450,    70,    240,   [](B& b, int l) { meshPalm(b, l, 0); }},
    {K::Palm1,          "palm B",         1700,   450,    70,    240,   [](B& b, int l) { meshPalm(b, l, 1); }},
    {K::Palm2,          "palm C",         1700,   450,    70,    240,   [](B& b, int l) { meshPalm(b, l, 2); }},
    {K::Kapok,          "kapok",          1700,   450,    60,    260,   [](B& b, int l) { meshJungleTree(b, l, 0); }},
    {K::JungleTree,     "jungle tree",    1700,   450,    55,    220,   [](B& b, int l) { meshJungleTree(b, l, 1); }},
    {K::Mangrove,       "mangrove",       1200,   250,    50,    180,   [](B& b, int l) { meshMangrove(b, l); }},
    {K::Banana,         "banana plant",   500,    130,    45,    0,     [](B& b, int l) { meshBanana(b, l); }},
    {K::Bamboo,         "bamboo",         900,    200,    45,    0,     [](B& b, int l) { meshBamboo(b, l); }},
    {K::Oak,            "oak",            1700,   450,    60,    240,   [](B& b, int l) { meshOak(b, l, 0); }},
    {K::Beech,          "beech",          1700,   450,    60,    240,   [](B& b, int l) { meshOak(b, l, 1); }},
    {K::Birch,          "birch",          1700,   450,    55,    220,   [](B& b, int l) { meshBirch(b, l); }},
    {K::Maple,          "maple",          1700,   450,    55,    220,   [](B& b, int l) { meshMaple(b, l); }},
    {K::Pine,           "pine",           1700,   450,    60,    240,   [](B& b, int l) { meshPine(b, l); }},
    {K::Spruce,         "spruce",         1700,   450,    60,    220,   [](B& b, int l) { meshSpruce(b, l, 0); }},
    {K::Fir,            "fir",            1700,   450,    50,    180,   [](B& b, int l) { meshSpruce(b, l, 1); }},
    {K::DeadTree,       "dead tree",      800,    200,    50,    180,   [](B& b, int l) { meshDeadTree(b, l); }},

    {K::Bush0,          "bush A",         350,    70,     40,    0,     [](B& b, int l) { meshBush(b, l, 0); }},
    {K::Bush1,          "bush B",         350,    70,     40,    0,     [](B& b, int l) { meshBush(b, l, 1); }},
    {K::FlowerBush,     "flowering bush", 250,    70,     40,    0,     [](B& b, int l) { meshFlowerBush(b, l); }},
    {K::Heather,        "heather",        140,    0,      0,     0,     [](B& b, int) { meshHeather(b); }},
    {K::Fern,           "fern",           110,    0,      0,     0,     [](B& b, int) { meshFern(b); }},
    {K::Grass,          "grass",          95,     0,      0,     0,     [](B& b, int) { meshGrass(b, false); }},
    {K::TallGrass,      "tall grass",     120,    0,      0,     0,     [](B& b, int) { meshTallGrass(b); }},
    {K::Reeds,          "reeds",          160,    0,      0,     0,     [](B& b, int) { meshReeds(b); }},
    {K::Flowers,        "flowers",        100,    0,      0,     0,     [](B& b, int) { meshGrass(b, true); }},
    {K::Agave,          "agave",          200,    50,     0,     0,     [](B& b, int) { meshAgave(b); }},
    {K::Mushrooms,      "mushrooms",      50,     0,      0,     0,     [](B& b, int) { meshMushrooms(b); }},

    {K::Rock0,          "rock A",         700,    150,    0,     0,     [](B& b, int) { meshRock(b, 0); }},
    {K::Rock1,          "rock B",         700,    150,    0,     0,     [](B& b, int) { meshRock(b, 1); }},
    {K::Boulder,        "boulder",        1200,   250,    0,     0,     [](B& b, int) { meshRock(b, 2); }},
    {K::Log,            "fallen log",     180,    50,     0,     0,     [](B& b, int) { meshLog(b); }},
    {K::Stump,          "stump",          150,    40,     0,     0,     [](B& b, int) { meshStump(b); }},
    {K::Driftwood,      "driftwood",      180,    50,     0,     0,     [](B& b, int) { meshDriftwood(b); }},
    {K::Kelp,           "kelp",           110,    0,      0,     0,     [](B& b, int) { meshKelp(b); }},
    {K::Seagrass,       "sea grass",      70,     0,      0,     0,     [](B& b, int) { meshSeagrass(b); }},
    {K::Coral0,         "staghorn coral", 110,    0,      0,     0,     [](B& b, int) { meshCoral(b, 0); }},
    {K::Coral1,         "brain coral",    110,    0,      30,    0,     [](B& b, int lod) { meshCoral(b, 1, lod); }, true},

    houseOutside<K::Hut>("fisherman's hut"), houseInside<K::HutInside>("inside of the fisherman's hut"),
    houseOutside<K::StiltHouse>("stilt house"), houseInside<K::StiltHouseInside>("inside of the stilt house"),
    houseOutside<K::BeachBar>("beach bar"), houseInside<K::BeachBarInside>("inside of the beach bar"),
    houseOutside<K::BoatShed>("boat shed"), houseInside<K::BoatShedInside>("inside of the boat shed"),
    houseOutside<K::Cottage>("cottage"), houseInside<K::CottageInside>("inside of the cottage"),
    houseOutside<K::StoneCottage>("bakery"), houseInside<K::StoneCottageInside>("inside of the bakery"),
    houseOutside<K::House>("town house"), houseInside<K::HouseInside>("inside of the town house"),
    houseOutside<K::Tavern>("tavern"), houseInside<K::TavernInside>("inside of the tavern"),
    houseOutside<K::GeneralStore>("general store"), houseInside<K::GeneralStoreInside>("inside of the general store"),
    houseOutside<K::LogCabin>("log cabin"), houseInside<K::LogCabinInside>("inside of the log cabin"),
    houseOutside<K::Farmhouse>("farmhouse"), houseInside<K::FarmhouseInside>("inside of the farmhouse"),
    houseOutside<K::CaptainsHouse>("captain's house"), houseInside<K::CaptainsHouseInside>("inside of the captain's house"),
    houseOutside<K::Longhouse>("longhouse"), houseInside<K::LonghouseInside>("inside of the longhouse"),
    houseOutside<K::WhiteHouse>("whitewashed house"), houseInside<K::WhiteHouseInside>("inside of the whitewashed house"),
    houseOutside<K::BeachHouse>("beach house"), houseInside<K::BeachHouseInside>("inside of the beach house"),
    houseOutside<K::TallHut>("tall hut"), houseInside<K::TallHutInside>("inside of the tall hut"),
    houseOutside<K::Bookshop>("bookshop"), houseInside<K::BookshopInside>("inside of the bookshop"),
    houseOutside<K::Smithy>("smithy"), houseInside<K::SmithyInside>("inside of the smithy"),
    houseOutside<K::Windmill>("windmill"), houseInside<K::WindmillInside>("inside of the windmill"),
    houseOutside<K::WeaversHouse>("weaver's house"), houseInside<K::WeaversHouseInside>("inside of the weaver's house"),
    houseOutside<K::NetLoft>("net loft"), houseInside<K::NetLoftInside>("inside of the net loft"),
    houseOutside<K::TradingPost>("trading post"), houseInside<K::TradingPostInside>("inside of the trading post"),
    houseOutside<K::BarberShop>("barber's shop"), houseInside<K::BarberShopInside>("inside of the barber's shop"),
    houseOutside<K::BarberHut>("barber's hut"), houseInside<K::BarberHutInside>("inside of the barber's hut"),
    houseOutside<K::HarbourOffice>("harbour master's office"), houseInside<K::HarbourOfficeInside>("inside of the harbour master's office"),

    {K::FestoonPole,     "festoon pole",     300,    60,     0,     0,     [](B& b, int) { meshFestoonPole(b); }, true},
    {K::StringLights,    "string of lights", 350,    0,      0,     0,     [](B& b, int) { meshStringLights(b); }},
    {K::BuntingLine,     "bunting",          250,    50,     0,     0,     [](B& b, int) { meshBuntingLine(b); }},
    {K::MarketStall,     "market stall",     400,    80,     0,     0,     [](B& b, int) { meshMarketStall(b, 0); }, true},
    {K::FishStall,       "fish stall",       400,    80,     0,     0,     [](B& b, int) { meshMarketStall(b, 1); }, true},
    {K::TownBench,       "bench",            200,    50,     0,     0,     [](B& b, int) { meshTownBench(b); }},
    {K::FlowerBed,       "flower bed",       110,    25,     0,     0,     [](B& b, int) { meshFlowerBed(b); }, true},
    {K::Vegetables,      "kitchen garden",   130,    30,     0,     0,     [](B& b, int) { meshVegetables(b); }, true},
    {K::SignPost,        "signpost",         250,    50,     0,     0,     [](B& b, int) { meshSignPost(b); }},
    {K::PavingStones,    "paving stones",    150,    0,      0,     0,     [](B& b, int) { meshPavingStones(b); }},
    {K::Laundry,         "laundry",          250,    60,     0,     0,     [](B& b, int) { meshLaundry(b); }, true},
    {K::WoodPile,        "wood pile",        250,    60,     0,     0,     [](B& b, int) { meshWoodPile(b); }, true},
    {K::Cart,            "cart",             300,    70,     0,     0,     [](B& b, int) { meshCart(b); }, true},
    {K::ChimneySmoke,    "chimney smoke",    600,    0,      0,     0,     [](B& b, int) { meshSmoke(b); }},

    {K::Lantern,        "lantern",        700,    100,    0,     0,     [](B& b, int) { meshLantern(b); }},
    {K::Torch,          "torch",          500,    80,     0,     0,     [](B& b, int) { meshTorch(b); }},
    {K::Campfire,       "campfire",       500,    60,     0,     0,     [](B& b, int) { meshCampfire(b); }},
    {K::Well,           "well",           500,    120,    0,     0,     [](B& b, int) { meshWell(b); }},
    {K::Barrels,        "barrels",        250,    60,     0,     0,     [](B& b, int) { meshBarrels(b); }},
    {K::Fence,          "fence",          350,    60,     0,     0,     [](B& b, int) { meshFence(b); }},
    {K::FishRack,       "fish rack",      300,    60,     0,     0,     [](B& b, int) { meshFishRack(b); }},
    {K::Tent,           "tent",           700,    120,    0,     0,     [](B& b, int) { meshTent(b); }},
    {K::Dock,           "dock",           1200,   200,    0,     0,     [](B& b, int) { meshDock(b); }},
    {K::PierDeck,       "wide pier",      1200,   200,    0,     0,     [](B& b, int) { meshPierDeck(b); }},
    {K::PierGate,       "pier gate",      900,    200,    0,     0,     [](B& b, int) { meshPierGate(b); }},
    {K::HarbourCrane,   "harbour crane",  900,    200,    0,     0,     [](B& b, int) { meshHarbourCrane(b); }},
    {K::Bollard,        "bollard",        250,    60,     0,     0,     [](B& b, int) { meshBollard(b); }},
    {K::NoticeBoard,    "notice board",   250,    50,     0,     0,     [](B& b, int) { meshNoticeBoard(b); }},
    {K::Rowboat,        "rowing boat",    700,    120,    0,     0,     [](B& b, int) { meshRowboat(b); }},
    {K::Sailboat,       "sailing boat",   1400,   250,    0,     0,     [](B& b, int) { meshSailboat(b); }},
    {K::Lighthouse,     "lighthouse",     1900,   500,    0,     0,     [](B& b, int) { meshLighthouse(b); }},
    {K::StandingStone,  "standing stone", 1000,   250,    0,     0,     [](B& b, int) { meshStandingStone(b); }},
    {K::Statue,         "statue",         900,    200,    0,     0,     [](B& b, int) { meshStatue(b); }},

    {K::SloopHull,      "sloop",          2000,   500,    0,     0,     [](B& b, int) { meshSloopHull(b); }},
    {K::ShipWheel,      "ship's wheel",   300,    60,     0,     0,     [](B& b, int) { meshShipWheel(b); }},
    {K::Rudder,         "rudder",         500,    100,    0,     0,     [](B& b, int) { meshRudder(b); }},
    {K::Yard,           "yard",           2000,   500,    0,     0,     [](B& b, int) { meshYard(b); }},
    {K::SailCloth,      "sail",           2000,   500,    0,     0,     [](B& b, int) { meshSail(b); }},
    {K::Capstan,        "capstan",        300,    60,     0,     0,     [](B& b, int) { meshCapstan(b); }},
    {K::Anchor,         "anchor",         400,    80,     0,     0,     [](B& b, int) { meshAnchor(b); }},
    {K::AnchorCable,    "anchor cable",   300,    60,     0,     0,     [](B& b, int) { meshAnchorCable(b); }},
    {K::ShipFlag,       "flag",           1200,   250,    0,     0,     [](B& b, int) { meshShipFlag(b); }},
    {K::Cleat,          "cleat",          150,    40,     0,     0,     [](B& b, int) { meshCleat(b); }},
    {K::Rope,           "mooring line",   250,    60,     0,     0,     [](B& b, int) { meshRope(b); }},
    {K::RopeLoop,       "rope loop",      150,    40,     0,     0,     [](B& b, int) { meshRopeLoop(b); }},
    {K::Gangplank,      "gangplank",      300,    60,     0,     0,     [](B& b, int) { meshGangplank(b); }},
    {K::GalleonHull,    "galleon",        2500,   500,    0,     0,     [](B& b, int) { meshGalleonHull(b, ShipStyle::Wooden); }},
    {K::GalleonInterior, "cabins",        90,     0,      0,     0,     [](B& b, int) { meshGalleonInterior(b, ShipStyle::Wooden); }},
    {K::GalleonSail,    "galleon's sail", 2500,   500,    0,     0,     [](B& b, int) { meshGalleonSail(b, ShipStyle::Wooden, true); }},
    {K::GalleonTopsail, "topsail",        2500,   500,    0,     0,     [](B& b, int) { meshGalleonSail(b, ShipStyle::Wooden, false); }},
    {K::GalleonHull80s, "galleon (80s)",        2500,   500,    0,     0,     [](B& b, int) { meshGalleonHull(b, ShipStyle::Cute80s); }},
    {K::GalleonInterior80s, "cabins (80s)",        90,     0,      0,     0,     [](B& b, int) { meshGalleonInterior(b, ShipStyle::Cute80s); }},
    {K::GalleonSail80s, "galleon's sail (80s)", 2500,   500,    0,     0,     [](B& b, int) { meshGalleonSail(b, ShipStyle::Cute80s, true); }},
    {K::GalleonTopsail80s, "topsail (80s)",        2500,   500,    0,     0,     [](B& b, int) { meshGalleonSail(b, ShipStyle::Cute80s, false); }},
    {K::WarGalleonHull, "war galleon",    2500,   500,    0,     0,     [](B& b, int) { meshGalleonHull(b, ShipStyle::Wooden, true); }},
    {K::WarGalleonSail, "war galleon's sail", 2500, 500,  0,     0,     [](B& b, int) { meshGalleonSail(b, ShipStyle::Wooden, true, true); }},
    {K::WarGalleonTopsail, "war galleon's topsail", 2500, 500, 0, 0,    [](B& b, int) { meshGalleonSail(b, ShipStyle::Wooden, false, true); }},
    {K::GunCarriage,    "gun carriage",   400,    80,     0,     0,     [](B& b, int) { meshGunCarriage(b); }},
    {K::GunBarrel,      "cannon",         600,    80,     0,     0,     [](B& b, int) { meshGunBarrel(b); }},
    {K::RoundShot,      "round shot",     500,    40,     0,     0,     [](B& b, int) { meshRoundShot(b); }},
    {K::GunSmoke,       "gun smoke",      1500,   0,      25,    70,    [](B& b, int lod) { meshGunSmoke(b, lod); }, true},
    {K::GunFlash,       "muzzle flash",   1500,   0,      0,     0,     [](B& b, int) { meshGunFlash(b); }},
    {K::Spark,          "spark",          300,    0,      0,     0,     [](B& b, int) { meshSpark(b); }},
    {K::Splinter,       "splinter",       400,    0,      0,     0,     [](B& b, int) { meshSplinter(b); }},
    {K::Cutlass, "cutlass", 400, 40, 0, 0, [](B& b, int) { meshCutlass(b); }},
    {K::Rapier, "rapier", 400, 40, 0, 0, [](B& b, int) { meshRapier(b); }},
    {K::Greatsword, "greatsword", 400, 40, 0, 0, [](B& b, int) { meshGreatsword(b); }},
    {K::Pistol, "pistol", 300, 30, 0, 0, [](B& b, int) { meshPistol(b); }},
    {K::Musket, "musket", 400, 40, 0, 0, [](B& b, int) { meshMusket(b); }},
    {K::Blunderbuss, "blunderbuss", 400, 40, 0, 0, [](B& b, int) { meshBlunderbuss(b); }},
    {K::ShortBow, "short bow", 400, 40, 0, 0, [](B& b, int) { meshBow(b, false); }},
    {K::Longbow, "longbow", 400, 40, 0, 0, [](B& b, int) { meshBow(b, true); }},
    {K::BowString, "bow string", 150, 0, 0, 0, [](B& b, int) { meshBowString(b); }},
    {K::Arrow, "arrow", 250, 0, 0, 0, [](B& b, int) { meshArrow(b); }},
    {K::MusketBall, "musket ball", 250, 0, 0, 0, [](B& b, int) { meshMusketBall(b); }},
    {K::ShotTrail, "streak of a shot", 300, 0, 0, 0, [](B& b, int) { meshShotTrail(b); }},
    {K::WeaponStall, "weaponsmith's stall", 400, 80, 0, 0, [](B& b, int) { meshWeaponStall(b); }, true},
    {K::ArcheryTarget, "archery target", 400, 80, 0, 0, [](B& b, int) { meshArcheryTarget(b); }, true},
    {K::TrainingDummy, "training dummy", 400, 80, 0, 0, [](B& b, int) { meshTrainingDummy(b); }, true},
    {K::BargeHull,      "Dutch barge", 2500, 500, 0, 0, [](B& b, int) { meshBargeHull(b); }},
    {K::BargeInterior,  "barge's cabins", 90, 0, 0, 0, [](B& b, int) { meshBargeInterior(b); }},
    {K::BargeRudder,    "barge's rudder", 700, 150, 0, 0, [](B& b, int) { meshBargeRudder(b); }},
    {K::BargeBoom,      "barge's boom", 2000, 500, 0, 0, [](B& b, int) { meshBargeBoom(b); }},
    {K::BargeFurled,    "barge's furled sail", 2000, 500, 0, 0, [](B& b, int) { meshBargeFurled(b); }},
    {K::BargeSail,      "barge's sail", 2500, 500, 0, 0, [](B& b, int) { meshBargeSail(b); }},
    {K::BargePennant,   "barge's pennant", 1200, 250, 0, 0, [](B& b, int) { meshBargePennant(b); }},
    {K::JunkHull,       "junk", 2500, 500, 0, 0, [](B& b, int) { meshJunkHull(b); }},
    {K::JunkInterior,   "junk's cabins", 90, 0, 0, 0, [](B& b, int) { meshJunkInterior(b); }},
    {K::JunkRudder,     "junk's rudder", 700, 150, 0, 0, [](B& b, int) { meshJunkRudder(b); }},
    {K::JunkBoom,       "junk's boom", 2000, 500, 0, 0, [](B& b, int) { meshJunkBoom(b); }},
    {K::JunkFurled,     "junk's furled sail", 2000, 500, 0, 0, [](B& b, int) { meshJunkFurled(b); }},
    {K::JunkSail,       "junk's sail", 2500, 500, 0, 0, [](B& b, int) { meshJunkSail(b); }},
    {K::JunkPennant,    "junk's pennant", 1200, 250, 0, 0, [](B& b, int) { meshJunkPennant(b); }},
    {K::GreatBritainHull, "SS Great Britain", 3500, 600, 0, 0, [](B& b, int) { meshGreatBritainHull(b); }},
    {K::GreatBritainInterior, "her cabins, engine and holds", 90, 0, 0, 0, [](B& b, int) { meshGreatBritainInterior(b); }},
    {K::GreatBritainRudder, "her rudder", 700, 150, 0, 0, [](B& b, int) { meshGreatBritainRudder(b); }},
    {K::GreatBritainCourse, "her courses", 3500, 600, 0, 0, [](B& b, int) { meshGreatBritainSail(b, true); }},
    {K::GreatBritainTopsail, "her topsails", 3500, 600, 0, 0, [](B& b, int) { meshGreatBritainSail(b, false); }},
    {K::GreatBritainBoom, "her spanker boom", 2000, 500, 0, 0, [](B& b, int) { meshGreatBritainBoom(b); }},
    {K::GreatBritainFurled, "her furled spanker", 2000, 500, 0, 0, [](B& b, int) { meshGreatBritainFurled(b); }},
    {K::GreatBritainSpanker, "her spanker", 3500, 600, 0, 0, [](B& b, int) { meshGreatBritainSpanker(b); }},
    {K::RowboatHull, "ship's rowing boat", 900, 180, 0, 0, [](B& b, int) { meshRowboatHull(b); }},
    {K::Oar, "oar", 400, 80, 0, 0, [](B& b, int) { meshOar(b); }},
    {K::Davit, "davit", 900, 180, 0, 0, [](B& b, int) { meshDavit(b); }},
    {K::BoatLantern, "boat's lantern", 500, 40, 0, 0, [](B& b, int) { meshBoatLantern(b); }},
    {K::WheelBrass,  "brass-bound wheel", 300, 60, 0, 0, [](B& b, int) { meshShipWheel(b, 1); }},
    {K::WheelIron,   "iron wheel", 300, 60, 0, 0, [](B& b, int) { meshShipWheel(b, 2); }},
    {K::WheelGilded, "gilded wheel", 300, 60, 0, 0, [](B& b, int) { meshShipWheel(b, 3); }},
    {K::Binnacle,       "compass stand",  200,    50,     0,     0,     [](B& b, int) { meshBinnacle(b); }},
    {K::CompassCard,    "compass card",   60,     0,      0,     0,     [](B& b, int) { meshCompassCard(b); }},
    {K::CoursePointer,  "course pointer", 60,     0,      0,     0,     [](B& b, int) { meshCoursePointer(b); }},
    {K::Belfry,         "belfry",         250,    60,     0,     0,     [](B& b, int) { meshBelfry(b); }},
    {K::ShipBell,       "ship's bell",    250,    60,     0,     0,     [](B& b, int) { meshShipBell(b); }},
    {K::Brace,          "brace",          200,    0,      0,     0,     [](B& b, int) { meshBrace(b); }},
    {K::ChartInk, "coast on the chart", 14, 0, 0, 0, [](B& b, int) { meshChartPiece(b, K::ChartInk); }},
    {K::ChartLand, "island on the chart", 14, 0, 0, 0, [](B& b, int) { meshChartPiece(b, K::ChartLand); }},
    {K::ChartPaper, "blank on the chart", 14, 0, 0, 0, [](B& b, int) { meshChartPiece(b, K::ChartPaper); }},
    {K::ChartHouse, "village on the chart", 14, 0, 0, 0, [](B& b, int) { meshChartPiece(b, K::ChartHouse); }},
    {K::ChartShip, "ship on the chart", 14, 0, 0, 0, [](B& b, int) { meshChartPiece(b, K::ChartShip); }},
    {K::ChartPin, "mark on the chart", 14, 0, 0, 0, [](B& b, int) { meshChartPiece(b, K::ChartPin); }},
    {K::ChartDot, "course on the chart", 14, 0, 0, 0, [](B& b, int) { meshChartPiece(b, K::ChartDot); }},
    {K::Broom, "broom", 120, 30, 0, 0, [](B& b, int) { meshBroom(b); }},
    {K::WateringCan, "watering can", 120, 30, 0, 0, [](B& b, int) { meshWateringCan(b); }},
    {K::FishingRod, "fishing rod", 120, 30, 0, 0, [](B& b, int) { meshFishingRod(b); }},
    {K::Basket, "basket", 120, 30, 0, 0, [](B& b, int) { meshBasket(b); }},
    {K::Mug, "mug", 120, 30, 0, 0, [](B& b, int) { meshMug(b); }},
    {K::HandLantern, "hand lantern", 120, 30, 0, 0, [](B& b, int) { meshHandLantern(b); }},
    {K::Blanket, "blanket", 60, 0, 0, 0, [](B& b, int) { meshBlanket(b); }},
    {K::Apple, "apple", 60, 0, 0, 0, [](B& b, int) { meshApple(b); }},
    {K::OpenBook, "open book", 60, 0, 0, 0, [](B& b, int) { meshOpenBook(b); }},
    {K::FishingLine, "fishing line", 200, 0, 0, 0, [](B& b, int) { meshFishingLine(b); }},

    {K::ChestSmall,     "castaway's chest", 250,  60,     0,     0,     [](B& b, int) { meshChest(b, 0); }},
    {K::Chest,          "seafarer's chest", 250,  60,     0,     0,     [](B& b, int) { meshChest(b, 1); }},
    {K::ChestGrand,     "captain's chest", 250,   60,     0,     0,     [](B& b, int) { meshChest(b, 2); }},
    {K::Bottle,         "bottle",         150,    25,     0,     0,     [](B& b, int) { meshBottle(b); }},
    {K::Shovel,         "shovel",         150,    40,     0,     0,     [](B& b, int) { meshShovel(b); }},
    {K::MapScroll,      "map",            100,    25,     0,     0,     [](B& b, int) { meshMapScroll(b); }},
    {K::DugHole,        "hole",           150,    0,      0,     0,     [](B& b, int) { meshDugHole(b); }},
    {K::LeakHole,       "leak",           60,     0,      0,     0,     [](B& b, int) { meshLeakHole(b); }},
    {K::LeakPatch,      "patch",          60,     0,      0,     0,     [](B& b, int) { meshLeakPatch(b); }},
    {K::WaterDrop,      "water",          80,     0,      0,     0,     [](B& b, int) { meshWaterDrop(b); }},
    {K::BilgeWater,     "water in the hold", 90,  0,      0,     0,     [](B& b, int) { meshBilgeWater(b); }},
    {K::BilgePump,      "bilge pump",     200,    50,     0,     0,     [](B& b, int) { meshBilgePump(b); }},
    {K::PumpHandle,     "pump handle",    200,    50,     0,     0,     [](B& b, int) { meshPumpHandle(b); }},
    {K::Bucket,         "bucket",         150,    30,     0,     0,     [](B& b, int) { meshBucket(b, false); }},
    {K::BucketFull,     "full bucket",    150,    30,     0,     0,     [](B& b, int) { meshBucket(b, true); }},
    {K::Hammer,         "hammer",         150,    30,     0,     0,     [](B& b, int) { meshHammer(b); }},
    {K::Spyglass,       "spyglass",       150,    30,     0,     0,     [](B& b, int) { meshSpyglass(b); }},
    {K::RumKeg, "rumkeg", 150, 45, 0, 0, [](B& b, int) { meshRumKeg(b); }},
    {K::FruitCrate, "fruitcrate", 150, 45, 0, 0, [](B& b, int) { meshFruitCrate(b); }},
    {K::SpiceBox, "spicebox", 150, 45, 0, 0, [](B& b, int) { meshSpiceBox(b); }},
    {K::WoolBale, "woolbale", 150, 45, 0, 0, [](B& b, int) { meshWoolBale(b); }},
    {K::CheeseBox, "cheesebox", 150, 45, 0, 0, [](B& b, int) { meshCheeseBox(b); }},
    {K::HoneyCrate, "honeycrate", 150, 45, 0, 0, [](B& b, int) { meshHoneyCrate(b); }},
    {K::FishBarrel, "fishbarrel", 150, 45, 0, 0, [](B& b, int) { meshFishBarrel(b); }},
    {K::Sailcloth, "sailcloth", 150, 45, 0, 0, [](B& b, int) { meshSailcloth(b); }},
    {K::MailSack, "mailsack", 150, 45, 0, 0, [](B& b, int) { meshMailSack(b); }},
    {K::HenCrate, "hencrate", 150, 45, 0, 0, [](B& b, int) { meshHenCrate(b); }},
    {K::GlassCrate, "glasscrate", 150, 45, 0, 0, [](B& b, int) { meshGlassCrate(b); }},
    {K::WeddingCake, "weddingcake", 150, 45, 0, 0, [](B& b, int) { meshWeddingCake(b); }},
    {K::Strongbox, "strongbox", 150, 45, 0, 0, [](B& b, int) { meshStrongbox(b); }},

    {K::Seagull,        "seagull",        600,    0,      0,     0,     [](B& b, int) { meshSeagull(b); }},
    {K::Parrot,         "parrot",         500,    0,      0,     0,     [](B& b, int) { meshParrot(b); }},
    {K::Songbird,       "songbird",       300,    0,      0,     0,     [](B& b, int) { meshSongbird(b); }},
    {K::Butterfly,      "butterfly",      80,     0,      0,     0,     [](B& b, int) { meshButterfly(b); }},
    {K::Fish,           "fish",           120,    0,      0,     0,     [](B& b, int) { meshFish(b); }},
    {K::Turtle,         "sea turtle",     120,    0,      0,     0,     [](B& b, int) { meshTurtle(b); }},
    {K::Dolphin,        "dolphin",        600,    0,      0,     0,     [](B& b, int) { meshDolphin(b); }},
    {K::Crab,           "crab",           70,     0,      0,     0,     [](B& b, int) { meshCrab(b); }},
    {K::Deer,           "deer",           350,    80,     0,     0,     [](B& b, int) { meshDeer(b); }},
    {K::Rabbit,         "rabbit",         120,    30,     0,     0,     [](B& b, int) { meshRabbit(b); }},
    {K::Sheep,          "sheep",          350,    80,     0,     0,     [](B& b, int) { meshSheep(b); }},
    {K::Firefly,        "firefly",        120,    0,      0,     0,     [](B& b, int) { meshFirefly(b); }},
    {K::Hen,            "hen in the yard", 120,  30,     0,     0,     [](B& b, int) { meshHen(b); }},
    {K::Beehive,        "beehive",        260,    60,     0,     0,     [](B& b, int) { meshBeehive(b); }},
    {K::Bee,            "bee",            40,     0,      0,     0,     [](B& b, int) { meshBee(b); }},
    {K::Glint,          "glint",          60,     0,      0,     0,     [](B& b, int) { meshGlint(b); }},
    {K::CraterSmoke, "smoke of a volcano", 1900, 0, 0, 0, [](B& b, int) { meshCraterSmoke(b); }},
    {K::Steam, "steam", 260, 0, 0, 0, [](B& b, int) { meshSteam(b); }},
    {K::Basalt, "basalt", 900, 200, 0, 0, [](B& b, int) { meshBasalt(b); }},
    {K::LavaBomb, "lava bomb", 900, 0, 0, 0, [](B& b, int) { meshLavaBomb(b); }},
    {K::HotSpring, "hot spring", 300, 40, 0, 0, [](B& b, int) { meshHotSpring(b); }},
    {K::IceFloe, "ice floe", 900, 0, 0, 0, [](B& b, int) { meshIceFloe(b); }},
    {K::Snowman, "snowman", 260, 70, 0, 0, [](B& b, int) { meshSnowman(b); }},
    {K::Penguin, "penguin", 260, 50, 0, 0, [](B& b, int) { meshPenguin(b); }},
    {K::Seal, "seal", 300, 60, 0, 0, [](B& b, int) { meshSeal(b); }},
    {K::CherryTree, "cherry tree", 1700, 450, 42, 220, [](B& b, int l) { meshCherryTree(b, l); }},
    {K::StoneLantern, "stone lantern", 350, 60, 0, 0, [](B& b, int) { meshStoneLantern(b); }},
    {K::Torii, "gate", 1200, 250, 0, 0, [](B& b, int) { meshTorii(b); }},
    {K::Pagoda, "pagoda", 1900, 500, 0, 0, [](B& b, int) { meshPagoda(b); }},
    {K::KoiPond, "koi pond", 400, 40, 0, 0, [](B& b, int) { meshKoiPond(b); }},
    {K::Koi, "koi", 70, 0, 0, 0, [](B& b, int) { meshKoi(b); }},
    {K::ObsidianCrate, "obsidiancrate", 150, 45, 0, 0, [](B& b, int) { meshObsidianCrate(b); }},
    {K::PepperCrate, "peppercrate", 150, 45, 0, 0, [](B& b, int) { meshPepperCrate(b); }},
    {K::FurBale, "furbale", 150, 45, 0, 0, [](B& b, int) { meshFurBale(b); }},
    {K::IceBlock, "iceblock", 150, 45, 0, 0, [](B& b, int) { meshIceBlock(b); }},
    {K::TeaChest, "teachest", 150, 45, 0, 0, [](B& b, int) { meshTeaChest(b); }},
    {K::SilkRolls, "silkrolls", 150, 45, 0, 0, [](B& b, int) { meshSilkRolls(b); }},
    houseOutside<K::BasaltHouse>("basalt house"), houseInside<K::BasaltHouseInside>("inside of the basalt house"),
    houseOutside<K::TeaHouse>("tea house"), houseInside<K::TeaHouseInside>("inside of the tea house"),
    houseOutside<K::Minka>("thatched farmhouse"), houseInside<K::MinkaInside>("inside of the thatched farmhouse"),
    {K::PoolLarge, "rock pool", 500, 60, 24, 0, [](B& b, int l) { meshRockPool(b, 0, l); }, true},
    {K::PoolMiddling, "rock pool B", 500, 60, 24, 0, [](B& b, int l) { meshRockPool(b, 1, l); }, true},
    {K::PoolSmall, "rock pool C", 500, 60, 24, 0, [](B& b, int l) { meshRockPool(b, 2, l); }, true},
    {K::PoolWaterLarge, "water of a rock pool", 500, 0, 0, 0, [](B& b, int) { meshPoolWater(b, 0); }, true, false, true},
    {K::PoolWaterMiddling, "water of a rock pool B", 500, 0, 0, 0, [](B& b, int) { meshPoolWater(b, 1); }, true, false, true},
    {K::PoolWaterSmall, "water of a rock pool C", 500, 0, 0, 0, [](B& b, int) { meshPoolWater(b, 2); }, true, false, true},
    {K::BugNet, "net", 90, 25, 0, 0, [](B& b, int) { meshBugNet(b); }},
    {K::WeepingCherry, "weeping cherry", 1700, 450, 42, 220, [](B& b, int l) { meshWeepingCherry(b, l); }},
    {K::RedMaple, "red maple", 1700, 450, 55, 220, [](B& b, int l) { meshRedMaple(b, l); }},
    {K::Cedar, "cedar", 1700, 450, 42, 220, [](B& b, int l) { meshCedar(b, l); }},
    {K::TallBamboo, "tall bamboo", 1500, 300, 38, 150, [](B& b, int l) { meshTallBamboo(b, l); }},
    {K::Hydrangea, "hydrangea", 420, 90, 32, 0, [](B& b, int l) { meshHydrangea(b, l); }},
    houseOutside<K::PaperHouse>("paper house"), houseInside<K::PaperHouseInside>("inside of the paper house"),
    houseOutside<K::Machiya>("townhouse of paper"), houseInside<K::MachiyaInside>("inside of the townhouse of paper"),
    houseOutside<K::Ryokan>("ryokan"), houseInside<K::RyokanInside>("inside of the ryokan"),
    houseOutside<K::SilkHouse>("silk weaver's house"), houseInside<K::SilkHouseInside>("inside of the silk weaver's house"),
    houseOutside<K::ScrollShop>("scroll shop"), houseInside<K::ScrollShopInside>("inside of the scroll shop"),
    houseOutside<K::MerchantHouse>("merchant's house"), houseInside<K::MerchantHouseInside>("inside of the merchant's house"),
    houseOutside<K::HairHouse>("hairdresser's"), houseInside<K::HairHouseInside>("inside of the hairdresser's"),
    {K::LanternLine, "paper lanterns", 260, 60, 0, 0, [](B& b, int) { meshLanternLine(b); }},
    {K::BambooPole, "bamboo pole", 260, 60, 0, 0, [](B& b, int) { meshBambooPole(b); }},
    {K::WoodenStall, "wooden stall", 420, 120, 0, 0, [](B& b, int) { meshWoodenStall(b, 0); }},
    {K::WoodenFishStall, "wooden fish stall", 420, 120, 0, 0, [](B& b, int) { meshWoodenStall(b, 1); }},
    {K::RoofedWell, "roofed well", 420, 120, 0, 0, [](B& b, int) { meshRoofedWell(b); }},
    {K::ZenGarden, "zen garden", 220, 40, 0, 0, [](B& b, int) { meshZenGarden(b); }},
    {K::ArchedBridge, "arched bridge", 700, 160, 0, 0, [](B& b, int) { meshArchedBridge(b); }},
    {K::PaddyYoung, "rice paddy", 900, 60, 34, 130, [](B& b, int l) { meshPaddy(b, 0, l); }, true},
    {K::PaddyLush, "rice paddy B", 900, 60, 34, 130, [](B& b, int l) { meshPaddy(b, 1, l); }, true},
    {K::PaddyWater, "water of a rice paddy", 900, 0, 0, 0, [](B& b, int) { meshPaddyWater(b); }, true, false, true},
    {K::Scarecrow, "scarecrow", 350, 90, 0, 0, [](B& b, int) { meshScarecrow(b); }},
    {K::Crane, "crane", 350, 70, 0, 0, [](B& b, int) { meshCrane(b); }},
}};
// clang-format on

constexpr bool inEnumOrder() {
    for (size_t i = 0; i < kCatalog.size(); ++i)
        if (static_cast<size_t>(kCatalog[i].kind) != i || kCatalog[i].build == nullptr) return false;
    return true;
}
static_assert(inEnumOrder(), "PropCatalog: one row per PropKind, in the order of the enum");

template <size_t I>
constexpr PropDef furniture() {
    constexpr size_t piece = I / kFurnitureStyles;
    return {pieceMesh(piece, I % kFurnitureStyles), kPieces[piece].name, 90, 40, 0, 0, [](B& b, int) { meshPiece(b, piece, I % kFurnitureStyles ? ShipStyle::Cute80s : ShipStyle::Wooden); }};
}
template <size_t... I>
constexpr std::array<PropDef, sizeof...(I)> allFurniture(std::index_sequence<I...>) { return {furniture<I>()...}; }
constexpr auto kFurniture = allFurniture(std::make_index_sequence<kPieceCount * kFurnitureStyles>{});

template <size_t I>
constexpr PropDef fishy() {
    constexpr size_t rod = I + kFirstFish - kFirstRod, bobber = I + kFirstFish - kFirstBobber;
    if constexpr (I + kFirstFish >= kFirstFind) return {static_cast<PropKind>(kFirstFish + I), "find", 90, 20, 0, 0, [](B& b, int) { meshFind(b, static_cast<FindKind>(I + kFirstFish - kFirstFind)); }};
    else if constexpr (I + kFirstFish >= kFirstBobber) return {static_cast<PropKind>(kFirstFish + I), "bobber", 160, 0, 0, 0, [](B& b, int) { meshBobber(b, static_cast<BobberKind>(bobber)); }};
    else if constexpr (I + kFirstFish >= kFirstRod) return {static_cast<PropKind>(kFirstFish + I), "rod", 90, 25, 0, 0, [](B& b, int) { meshRod(b, static_cast<RodKind>(rod)); }};
    else return {static_cast<PropKind>(kFirstFish + I), "caught fish", 90, 25, 0, 0, [](B& b, int) { meshFishKind(b, static_cast<FishKind>(I / kDonenessCount), static_cast<Doneness>(I % kDonenessCount)); }};
}
template <size_t... I>
constexpr std::array<PropDef, sizeof...(I)> allFishy(std::index_sequence<I...>) { return {fishy<I>()...}; }
constexpr auto kFishy = allFishy(std::make_index_sequence<kPropKindCount - kFirstFish>{});

} // namespace

const PropDef& propDef(PropKind kind) {
    const auto k = static_cast<size_t>(kind);
    return k < kWorldKindCount ? kCatalog[k] : k < kFirstFish ? kFurniture[k - kWorldKindCount] : kFishy[k - kFirstFish];
}

} // namespace ocean
