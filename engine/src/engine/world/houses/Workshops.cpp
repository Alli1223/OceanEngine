#include "engine/world/HouseType.hpp"

// Shops and workshops. Whoever works in one stands at its counter, anvil, loom or
// millstone (VillageLife.cpp, callings()).
namespace ocean {

using K = PropKind;
using F = Furniture;

namespace {
constexpr float kQuarter = 1.5707963f;
}

HouseType bookshop() {
    HouseType h;
    h.id = "bookshop";
    h.outside = K::Bookshop;
    h.use = HouseUse::Shop;
    h.half = {3.1f, 3.1f};
    h.storeys = 2;
    h.storey = 2.6f;
    h.finish = WallFinish::Plaster;
    h.wall = {0.62f, 0.55f, 0.42f};
    h.door = {0.10f, 0.18f, 0.13f};
    h.lining = {0.58f, 0.50f, 0.37f};
    h.roof = {RoofShape::GableZ, RoofCover::Tiles, {0.33f, 0.135f, 0.08f}, 3.0f, 0.4f};
    h.awning = h.shutters = true;
    h.sign = HouseSign::Book;
    h.addDoor(Side::Front, 0.0f);
    for (const float x : {-1.85f, 1.85f}) h.addWindow(Side::Front, x, 1.5f, 0.85f, 1.15f);
    for (const float x : {-1.2f, 1.2f}) h.addWindow(Side::Front, x, 0.95f, 0.9f, 1.05f, 1);
    h.addWindow(Side::Front, 0.0f, 0.7f, 3.35f, 0.7f, 1); // the attic
    h.addWindow(Side::Left, -0.3f, 0.9f, 1.0f, 0.95f, 1);
    h.stairs = HouseStairs{.foot = 0.6f, .z = -2.42f};

    h.put(F::BarCounter, 1.75f, 0.1f, -kQuarter, 1);
    h.against(Side::Right, 0.1f, F::WallShelf, 2);
    h.against(Side::Right, -1.2f, F::WallShelf, 2);
    h.against(Side::Left, -0.95f, F::Bookshelf);
    h.against(Side::Left, 0.45f, F::Bookshelf);
    h.put(F::Globe, -2.55f, 1.55f);
    h.put(F::ArmChair, -2.1f, 2.35f, 2.2f);
    h.put(F::Rug, -0.6f, 0.4f, 0.0f, 0);
    h.put(F::Cat, -0.9f, 0.1f, 2.0f, 2);
    h.put(F::HangingLamp, -0.6f, 0.5f);
    h.put(F::HangingLamp, 1.6f, 0.9f);
    // Lives upstairs, with yet more books
    h.against(Side::Right, 1.75f, F::Bed, 4, 1);
    h.against(Side::Right, -0.1f, F::Bookshelf, 0, 1);
    h.against(Side::Back, 2.1f, F::Stove, 0, 1);
    h.against(Side::Left, 1.6f, F::Desk, 0, 1);
    h.put(F::Stool, -1.85f, 1.6f, 0.0f, 0, 1);
    h.put(F::Rug, -0.2f, 0.4f, 0.0f, 1, 1);
    h.put(F::HangingLamp, 0.0f, 0.4f, 0.0f, 0, 1);
    return h;
}

HouseType smithy() {
    HouseType h;
    h.id = "smithy";
    h.outside = K::Smithy;
    h.use = HouseUse::Workshop;
    h.half = {3.3f, 3.0f};
    h.floor = 0.3f;
    h.finish = WallFinish::Stone;
    h.wall = {0.27f, 0.255f, 0.235f};
    h.door = {0.19f, 0.125f, 0.07f};
    h.lining = {0.36f, 0.220f, 0.130f};
    h.roof = {RoofShape::GableZ, RoofCover::Slate, {0.17f, 0.165f, 0.165f}, 2.5f, 0.45f};
    h.sign = HouseSign::Horseshoe;
    h.weathervane = true;
    h.addDoor(Side::Front, 0.0f, 1.9f);
    h.addWindow(Side::Right, -0.9f, 1.1f);
    h.addWindow(Side::Back, 0.9f, 1.1f, 1.05f);
    h.addWindow(Side::Front, 0.0f, 0.8f, 3.0f, 0.7f);

    h.against(Side::Left, -0.9f, F::Hearth);
    h.against(Side::Left, 0.35f, F::WoodBasket);
    h.put(F::Anvil, -1.1f, -0.75f, -kQuarter);
    h.against(Side::Left, 1.6f, F::WallShelf, 0);
    h.put(F::Barrel, -2.7f, 2.4f);
    h.put(F::Barrel, -2.7f, -2.4f);
    h.against(Side::Back, 0.9f, F::Counter);
    h.put(F::Crate, 2.6f, -2.4f, 0.1f);
    h.against(Side::Right, -0.9f, F::SeaChest, 1);
    h.against(Side::Right, 1.85f, F::Bed, 1);
    h.put(F::Cat, 1.2f, 0.4f, 0.8f, 2);
    h.put(F::HangingLamp, 0.9f, -0.6f);
    return h;
}

HouseType windmill() {
    HouseType h;
    h.id = "windmill";
    h.outside = K::Windmill;
    h.use = HouseUse::Workshop;
    h.half = {2.8f, 2.8f};
    h.storeys = 2;
    h.storey = 2.75f;
    h.finish = WallFinish::Shakes;
    h.wall = {0.37f, 0.235f, 0.145f};
    h.trim = {0.24f, 0.145f, 0.085f};
    h.door = {0.27f, 0.085f, 0.05f};
    h.lining = {0.46f, 0.285f, 0.168f};
    h.roof = {RoofShape::Hip, RoofCover::Shingles, {0.24f, 0.145f, 0.088f}, 2.4f, 0.35f};
    h.sails = 3.4f;
    h.sign = HouseSign::Wheat;
    h.addDoor(Side::Front, 0.0f, 1.2f);
    h.addWindow(Side::Left, 0.6f);
    h.addWindow(Side::Right, 0.9f);
    for (const float x : {-1.5f, 1.5f}) h.addWindow(Side::Front, x, 0.8f, 0.9f, 0.9f, 1);
    h.addWindow(Side::Left, 0.3f, 0.8f, 0.9f, 0.9f, 1);
    h.stairs = HouseStairs{.foot = 1.0f, .z = -2.12f};

    h.put(F::Millstone, 1.45f, 0.35f);
    h.put(F::Sacks, 2.2f, 1.95f, -kQuarter);
    h.put(F::Sacks, -2.15f, 2.2f, 0.2f);
    h.against(Side::Left, 0.6f, F::Counter);
    h.put(F::Barrel, 2.25f, -0.85f);
    h.put(F::Cat, -0.6f, 0.2f, 0.9f, 1);
    h.put(F::HangingLamp, 0.0f, 0.6f);
    // The miller's room
    h.against(Side::Right, 1.45f, F::Bed, 2, 1);
    h.against(Side::Left, 1.7f, F::SeaChest, 0, 1);
    h.against(Side::Back, 2.0f, F::Wardrobe, 0, 1);
    h.put(F::Rug, -0.4f, 0.5f, 0.0f, 1, 1);
    h.put(F::ArmChair, -0.6f, 2.0f, 2.8f, 0, 1);
    h.put(F::HangingLamp, 0.0f, 0.3f, 0.0f, 0, 1);
    return h;
}

HouseType weaversHouse() {
    HouseType h;
    h.id = "weaver's house";
    h.outside = K::WeaversHouse;
    h.use = HouseUse::Workshop;
    h.half = {3.1f, 2.9f};
    h.finish = WallFinish::Timbered;
    h.wall = {0.64f, 0.57f, 0.44f};
    h.door = {0.20f, 0.10f, 0.13f};
    h.lining = {0.60f, 0.52f, 0.39f};
    h.roof = {RoofShape::GableZ, RoofCover::Shingles, {0.25f, 0.150f, 0.090f}, 3.3f, 0.5f};
    h.shutters = h.flowerBoxes = h.ivy = true;
    h.sign = HouseSign::Spool;
    h.addDoor(Side::Front, 0.9f);
    h.addWindow(Side::Front, -1.35f, 1.5f, 0.9f, 1.1f);
    h.addWindow(Side::Front, 0.0f, 0.8f, 3.1f, 0.8f);
    h.addWindow(Side::Left, 1.3f, 1.1f);
    h.addWindow(Side::Back, -1.5f);

    h.put(F::Loom, -1.9f, -0.65f, kQuarter);
    h.against(Side::Back, -1.5f, F::SeaChest, 0);
    h.against(Side::Back, 0.55f, F::Bed, 3);
    h.against(Side::Right, 0.35f, F::Hearth);
    h.against(Side::Back, 2.3f, F::Dresser);
    h.put(F::ArmChair, 1.45f, 0.75f, 1.8f);
    h.put(F::Rug, 0.2f, 0.9f, 0.0f, 0);
    h.put(F::Cat, 0.35f, 1.3f, 1.2f, 0);
    h.put(F::TeaTable, -1.6f, 1.75f);
    h.put(F::Stool, -2.35f, 2.0f);
    h.put(F::Stool, -0.95f, 2.15f);
    h.against(Side::Right, 1.9f, F::WallShelf, 2);
    h.put(F::HangingLamp, -0.4f, 0.4f);
    return h;
}

HouseType netLoft() {
    HouseType h;
    h.id = "net loft";
    h.outside = K::NetLoft;
    h.use = HouseUse::Workshop;
    h.half = {2.9f, 3.1f};
    h.floor = 0.35f;
    h.storeys = 2;
    h.storey = 2.5f;
    h.finish = WallFinish::Shakes;
    h.wall = {0.37f, 0.250f, 0.165f};
    h.lining = {0.42f, 0.258f, 0.152f};
    h.door = {0.11f, 0.19f, 0.20f};
    h.roof = {RoofShape::GableZ, RoofCover::Shingles, {0.27f, 0.165f, 0.10f}, 2.7f, 0.5f};
    h.sign = HouseSign::Fish;
    h.shutters = h.hoist = true;
    h.addDoor(Side::Front, 0.0f, 1.7f);
    h.addWindow(Side::Left, 0.3f, 1.1f);
    h.addWindow(Side::Right, 0.3f, 1.1f);
    h.addWindow(Side::Front, 0.0f, 1.2f, 0.4f, 1.5f, 1); // where the nets are swung in
    h.addWindow(Side::Left, 0.2f, 0.9f, 1.0f, 0.9f, 1);
    h.stairs = HouseStairs{.foot = 0.9f, .z = -2.42f};

    h.against(Side::Left, 0.3f, F::Counter);
    h.against(Side::Left, 1.75f, F::WallNet);
    h.against(Side::Right, 1.75f, F::WallNet);
    h.put(F::Crate, -2.25f, 2.5f, 0.1f);
    h.put(F::Barrel, 2.3f, 2.5f);
    h.put(F::Barrel, 2.3f, 1.75f);
    h.against(Side::Right, 0.3f, F::SeaChest, 1);
    h.put(F::Sacks, 2.25f, -0.9f, -kQuarter);
    h.put(F::Cat, -0.5f, 0.2f, 1.3f, 0);
    h.put(F::HangingLamp, 0.0f, 0.5f);
    // Up among the rafters
    h.against(Side::Right, 1.4f, F::Bed, 0, 1);
    h.against(Side::Back, 2.05f, F::Stove, 0, 1);
    h.put(F::ArmChair, -1.95f, 2.1f, 2.4f, 0, 1);
    h.put(F::Rug, -0.4f, 0.5f, 0.0f, 0, 1);
    h.against(Side::Right, -0.5f, F::Painting, 1, 1);
    h.put(F::HangingLamp, 0.0f, 0.4f, 0.0f, 0, 1);
    return h;
}

// Along the quay of a large harbour, its gable to the water: goods go in at the wide door, or up on the hoist
HouseType warehouse() {
    HouseType h;
    h.id = "warehouse";
    h.outside = K::Warehouse;
    h.use = HouseUse::Workshop;
    h.half = {4.2f, 5.2f};
    h.floor = 0.25f;
    h.storeys = 2;
    h.storey = 2.6f;
    h.finish = WallFinish::Stone;
    h.wall = {0.40f, 0.33f, 0.25f};
    h.trim = {0.17f, 0.10f, 0.06f};
    h.lining = {0.42f, 0.30f, 0.19f};
    h.door = {0.24f, 0.07f, 0.045f};
    h.roof = {RoofShape::GableZ, RoofCover::Slate, {0.15f, 0.17f, 0.20f}, 3.3f, 0.4f};
    h.sign = HouseSign::Anchor;
    h.shutters = h.hoist = true;
    h.addDoor(Side::Front, 0.0f, 1.9f);
    for (const float x : {-2.7f, 2.7f}) h.addWindow(Side::Front, x, 1.0f, 1.1f, 0.9f);
    h.addWindow(Side::Front, 0.0f, 1.4f, 0.4f, 1.6f, 1); // where the goods are swung in
    for (const Side side : {Side::Left, Side::Right}) h.addWindow(side, 1.6f, 1.0f, 1.2f, 0.8f), h.addWindow(side, 0.8f, 1.0f, 1.0f, 0.9f, 1);
    h.stairs = HouseStairs{.foot = 1.4f, .z = -4.50f};

    h.put(F::Counter, 2.9f, 2.2f, -kQuarter); // where the clerk writes down what comes and goes
    for (const float z : {-2.4f, -1.6f, -0.8f}) h.put(F::Crate, -3.6f, z, 0.05f * z), h.put(F::Barrel, 3.6f, z);
    for (const float z : {-2.0f, -1.2f}) h.put(F::Crate, -2.8f, z, -0.08f), h.put(F::Sacks, 2.7f, z, -kQuarter);
    h.put(F::Barrel, -3.55f, 4.5f);
    h.put(F::Barrel, -2.85f, 4.55f);
    h.put(F::Sacks, -3.45f, 0.2f, kQuarter);
    h.against(Side::Right, 3.9f, F::SeaChest, 1);
    h.put(F::Cat, -1.2f, 2.6f, 0.8f, 1);
    h.put(F::HangingLamp, 0.0f, 1.2f);
    // The loft
    for (const float z : {-1.2f, -0.3f, 0.6f}) h.put(F::Crate, 3.4f, z, 0.04f, 0, 1), h.put(F::Sacks, -3.4f, z, kQuarter, 0, 1);
    h.put(F::Barrel, 3.4f, 3.6f, 0.0f, 0, 1);
    h.put(F::Barrel, 2.6f, 4.2f, 0.0f, 0, 1);
    h.against(Side::Left, 3.2f, F::WallNet, 0, 1);
    h.put(F::HangingLamp, 0.0f, 0.8f, 0.0f, 0, 1);
    return h;
}

HouseType tradingPost() {
    HouseType h;
    h.id = "trading post";
    h.outside = K::TradingPost;
    h.use = HouseUse::Shop;
    h.half = {3.8f, 3.0f};
    h.floor = 0.6f;
    h.finish = WallFinish::Planks;
    h.wall = {0.36f, 0.220f, 0.128f};
    h.lining = {0.50f, 0.310f, 0.182f};
    h.door = {0.25f, 0.12f, 0.05f};
    h.paint = HousePaint::Island;
    h.roof = {RoofShape::GableZ, RoofCover::Thatch, {0.45f, 0.34f, 0.17f}, 2.8f, 0.55f};
    h.porch = 1.7f;
    h.bunting = h.shutters = true;
    h.sign = HouseSign::Anchor;
    h.addDoor(Side::Front, 0.0f, 1.3f);
    for (const float x : {-2.2f, 2.2f}) h.addWindow(Side::Front, x, 1.2f);
    h.addWindow(Side::Left, 1.2f);
    h.addWindow(Side::Right, 1.4f);

    h.put(F::BarCounter, -0.9f, -1.15f, 0.0f, 1);
    h.against(Side::Back, -2.6f, F::WallShelf, 0);
    h.against(Side::Back, -1.1f, F::WallShelf, 1);
    h.against(Side::Back, 0.4f, F::WallShelf, 2);
    h.against(Side::Back, 2.2f, F::KegRack);
    h.against(Side::Right, -0.6f, F::Bookshelf);
    h.put(F::Apples, 3.2f, 0.55f);
    h.put(F::Apples, 3.2f, 2.5f, 0.0f, 1);
    h.put(F::Crate, 2.4f, 2.45f, 0.1f);
    h.put(F::Sacks, -3.25f, 0.3f, kQuarter);
    h.put(F::Crate, -3.15f, 2.35f, -0.1f);
    h.put(F::Barrel, -2.35f, 2.45f);
    h.put(F::Rug, 0.3f, 0.7f, 0.0f, 3);
    h.put(F::Cat, 1.2f, 0.4f, 0.9f, 2);
    h.put(F::HangingLamp, 0.0f, 0.5f);
    h.put(F::HangingLamp, -0.9f, -1.9f);
    return h;
}

// Whoever has a BarberChair has a barber behind it (Village.cpp), who changes how players look
HouseType barberShop() {
    HouseType h;
    h.id = "barber's shop";
    h.outside = K::BarberShop;
    h.use = HouseUse::Shop;
    h.half = {3.1f, 2.8f};
    h.storey = 2.6f;
    h.finish = WallFinish::Clapboard;
    h.wall = {0.55f, 0.50f, 0.40f};
    h.trim = {0.30f, 0.075f, 0.05f};
    h.door = {0.30f, 0.075f, 0.05f};
    h.lining = {0.60f, 0.53f, 0.41f};
    h.roof = {RoofShape::GableZ, RoofCover::Shingles, {0.26f, 0.155f, 0.092f}, 2.7f, 0.45f};
    h.awning = h.shutters = h.flowerBoxes = true;
    h.sign = HouseSign::Pole;
    h.addDoor(Side::Front, -0.9f);
    h.addWindow(Side::Front, 1.35f, 1.8f, 0.8f, 1.25f);
    h.addWindow(Side::Front, 0.0f, 0.8f, 3.2f, 0.7f);
    h.addWindow(Side::Left, 0.6f, 1.1f);
    h.addWindow(Side::Back, 1.6f);

    h.against(Side::Right, 0.75f, F::BarberMirror);
    h.put(F::BarberChair, 1.62f, 0.75f, kQuarter);
    h.against(Side::Right, -0.75f, F::WallShelf, 1);
    h.against(Side::Right, -0.75f, F::TowelRack);
    h.against(Side::Left, 0.6f, F::Bench); // to wait on
    h.against(Side::Left, 2.0f, F::Plant);
    h.put(F::Rug, 0.0f, 0.75f, 0.0f, 0);
    h.put(F::Cat, -0.5f, 0.3f, 1.0f, 1);
    h.put(F::HangingLamp, 1.0f, 0.75f);
    // The barber's own corner
    h.against(Side::Left, -1.45f, F::Bed, 2);
    h.against(Side::Back, 0.35f, F::Stove);
    h.against(Side::Back, 1.6f, F::SeaChest, 0);
    h.against(Side::Back, 2.6f, F::TallClock);
    h.put(F::HangingLamp, -1.0f, -1.0f);
    return h;
}

// By the shore end of the pier, with a view of who comes in. The harbour master stands behind the
// counter (Village.cpp).
HouseType landOffice() {
    HouseType h;
    h.id = "land office";
    h.outside = K::LandOffice;
    h.use = HouseUse::Shop;
    h.half = {2.9f, 2.4f};
    h.floor = 0.42f;
    h.storey = 2.5f;
    h.finish = WallFinish::Logs;
    h.wall = {0.36f, 0.215f, 0.115f};
    h.trim = {0.20f, 0.115f, 0.06f};
    h.door = {0.09f, 0.21f, 0.20f};
    h.lining = {0.47f, 0.31f, 0.18f};
    h.roof = {RoofShape::GableX, RoofCover::Shingles, {0.36f, 0.135f, 0.075f}, 1.9f, 0.45f};
    h.porch = 1.3f;
    h.weathervane = h.shutters = h.flowerBoxes = h.bunting = true;
    h.addDoor(Side::Front, -1.0f);
    h.addWindow(Side::Front, 1.15f, 1.1f, 0.95f, 1.0f);
    h.addWindow(Side::Left, 0.0f, 0.95f, 0.95f, 1.0f);
    h.addWindow(Side::Right, 0.3f, 0.95f, 0.95f, 1.0f);

    h.put(F::ChartTable, 0.75f, -0.35f); // the plans of the island (homestead/Buildable.hpp, kPlanTable)
    h.against(Side::Back, -1.9f, F::Bookshelf);
    h.against(Side::Back, 0.75f, F::WallChart);
    h.against(Side::Left, 1.45f, F::Stove);
    h.against(Side::Right, -1.6f, F::SeaChest);
    h.against(Side::Right, 1.5f, F::Plant, 2);
    h.put(F::Rug, -0.9f, 0.6f, 0.0f, 0);
    h.put(F::HangingLamp, 0.4f, 0.3f);
    return h;
}

HouseType settlersCabin() {
    HouseType h;
    h.id = "settler's cabin";
    h.outside = K::SettlersCabin;
    h.half = {3.0f, 2.5f};
    h.floor = 0.42f;
    h.storey = 2.5f;
    h.finish = WallFinish::Planks;
    h.wall = {0.43f, 0.30f, 0.18f};
    h.trim = {0.22f, 0.13f, 0.07f};
    h.door = {0.30f, 0.09f, 0.05f};
    h.lining = {0.52f, 0.36f, 0.21f};
    h.roof = {RoofShape::GableX, RoofCover::Shingles, {0.27f, 0.17f, 0.10f}, 1.9f, 0.42f};
    h.shutters = true;
    h.addDoor(Side::Front, 0.0f);
    for (const float x : {-1.85f, 1.85f}) h.addWindow(Side::Front, x, 1.0f, 0.9f, 1.0f);
    h.addWindow(Side::Left, -0.7f, 1.0f, 0.95f, 1.0f);
    h.addWindow(Side::Left, 1.3f, 0.9f, 0.95f, 1.0f);
    h.addWindow(Side::Right, 0.0f, 1.0f, 0.95f, 1.0f);

    h.addRooms(Side::Left, 2.1f, F::Bed, 1);
    h.against(Side::Back, 1.1f, F::Stove);
    h.put(F::HangingLamp, 1.0f, 0.3f);
    return h;
}
HouseType settlersHouse() {
    HouseType h;
    h.id = "settler's house";
    h.outside = K::SettlersHouse;
    h.half = {3.7f, 3.1f};
    h.storeys = 2;
    h.floor = 0.42f;
    h.storey = 2.55f;
    h.finish = WallFinish::Clapboard;
    h.wall = {0.60f, 0.52f, 0.37f};
    h.trim = {0.15f, 0.22f, 0.20f};
    h.door = {0.08f, 0.23f, 0.22f};
    h.lining = {0.56f, 0.44f, 0.29f};
    h.roof = {RoofShape::GableX, RoofCover::Shingles, {0.20f, 0.23f, 0.24f}, 2.2f, 0.45f};
    h.porch = 1.4f;
    h.shutters = h.flowerBoxes = true;
    h.addDoor(Side::Front, 0.0f, 1.15f);
    for (const float x : {-2.2f, 2.2f}) h.addWindow(Side::Front, x, 1.1f, 0.9f, 1.05f), h.addWindow(Side::Front, x, 0.95f, 0.9f, 1.05f, 1);
    h.addWindow(Side::Left, 0.5f, 1.0f, 0.95f, 1.0f);
    h.addWindow(Side::Right, 0.5f, 1.0f, 0.95f, 1.0f);
    h.addWindow(Side::Left, -0.2f, 0.95f, 0.95f, 1.0f, 1);
    h.stairs = HouseStairs{.foot = 0.9f, .z = -2.42f};

    h.against(Side::Right, -1.2f, F::Stove);
    h.put(F::HangingLamp, -1.0f, 0.6f);
    h.put(F::HangingLamp, 1.8f, 0.6f);
    h.addRoomsUpstairs(1.12f, F::Bed, 1);
    return h;
}
HouseType harbourOffice() {
    HouseType h;
    h.id = "harbour master's office";
    h.outside = K::HarbourOffice;
    h.use = HouseUse::Shop;
    h.half = {3.6f, 2.9f};
    h.floor = 0.55f;
    h.storey = 2.7f;
    h.finish = WallFinish::Clapboard;
    h.wall = {0.58f, 0.56f, 0.49f};
    h.trim = {0.045f, 0.10f, 0.19f};
    h.door = {0.045f, 0.10f, 0.19f};
    h.lining = {0.52f, 0.42f, 0.29f};
    h.roof = {RoofShape::Hip, RoofCover::Slate, {0.13f, 0.17f, 0.21f}, 2.1f, 0.5f};
    h.porch = 1.5f;
    h.cupola = h.weathervane = h.shutters = h.bunting = true;
    h.sign = HouseSign::Anchor;
    h.addDoor(Side::Front, 0.0f, 1.25f);
    h.addWindow(Side::Front, -2.1f, 1.3f, 0.9f, 1.15f);
    h.addWindow(Side::Front, 2.1f, 1.3f, 0.9f, 1.15f);
    h.addWindow(Side::Left, 0.6f, 1.5f, 0.9f, 1.15f);
    h.addWindow(Side::Right, 0.6f, 1.5f, 0.9f, 1.15f);
    h.addWindow(Side::Back, 0.0f, 1.1f, 1.1f, 1.0f);

    h.put(F::Counter, -0.91f, -0.75f);
    h.put(F::Counter, 0.91f, -0.75f);
    h.against(Side::Back, -2.2f, F::Bookshelf);
    h.against(Side::Back, 2.2f, F::WallChart);
    h.against(Side::Left, -1.5f, F::SeaChest, 1);
    h.against(Side::Right, -1.6f, F::TallClock);
    h.against(Side::Left, 0.9f, F::Bench); // to wait on
    h.against(Side::Right, 1.0f, F::Desk);
    h.put(F::Globe, 3.0f, 2.3f);
    h.put(F::Plant, -3.1f, 2.4f);
    h.put(F::Rug, 0.0f, 0.95f, 0.0f, 0);
    h.put(F::HangingLamp, 0.0f, 0.4f);
    return h;
}

HouseType barberHut() {
    HouseType h;
    h.id = "barber's hut";
    h.outside = K::BarberHut;
    h.use = HouseUse::Shop;
    h.half = {3.0f, 2.8f};
    h.floor = 0.6f;
    h.finish = WallFinish::Bamboo;
    h.wall = {0.42f, 0.31f, 0.17f};
    h.lining = {0.50f, 0.335f, 0.19f};
    h.door = {0.08f, 0.17f, 0.17f};
    h.paint = HousePaint::Island;
    h.roof = {RoofShape::Hip, RoofCover::Thatch, {0.44f, 0.33f, 0.165f}, 2.6f, 0.6f};
    h.porch = 1.6f;
    h.bunting = h.shutters = true;
    h.sign = HouseSign::Pole;
    h.addDoor(Side::Front, 0.0f, 1.2f);
    for (const float x : {-1.85f, 1.85f}) h.addWindow(Side::Front, x, 1.1f);
    h.addWindow(Side::Left, 0.7f, 1.1f);
    h.addWindow(Side::Back, 1.5f);

    h.against(Side::Right, 0.6f, F::BarberMirror);
    h.put(F::BarberChair, 1.52f, 0.6f, kQuarter);
    h.against(Side::Right, -0.85f, F::WallShelf, 1);
    h.against(Side::Right, -0.85f, F::TowelRack);
    h.against(Side::Left, 0.7f, F::Bench);
    h.put(F::Plant, 2.5f, 2.3f);
    h.put(F::Rug, 0.0f, 0.6f, 0.0f, 0);
    h.put(F::Cat, -0.6f, 0.2f, 1.0f, 0);
    h.put(F::HangingLamp, 0.9f, 0.6f);
    h.against(Side::Left, -1.45f, F::Bed, 1);
    h.against(Side::Back, 0.0f, F::SeaChest, 1);
    h.against(Side::Back, 1.5f, F::Barrel);
    h.put(F::HangingLamp, -0.9f, -1.1f);
    return h;
}

} // namespace ocean
