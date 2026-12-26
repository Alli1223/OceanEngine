#include "engine/world/HouseType.hpp"

// Places to live in, for either climate: cabins, farms, and houses with a view.
namespace ocean {

using K = PropKind;
using F = Furniture;

namespace {
constexpr float kTurned = 3.1415927f; // facing -Z
constexpr glm::vec3 kThatch{0.47f, 0.36f, 0.18f}, kPale{0.52f, 0.325f, 0.190f};
}

HouseType logCabin() {
    HouseType h;
    h.id = "log cabin";
    h.outside = K::LogCabin;
    h.half = {3.1f, 2.6f};
    h.finish = WallFinish::Logs;
    h.wall = {0.33f, 0.200f, 0.115f};
    h.lining = {0.42f, 0.256f, 0.150f};
    h.door = {0.12f, 0.17f, 0.10f};
    h.roof = {RoofShape::GableX, RoofCover::Turf, {0.125f, 0.165f, 0.060f}, 2.0f, 0.55f};
    h.shutters = true;
    h.addDoor(Side::Front, -0.9f);
    h.addWindow(Side::Front, 1.35f, 1.1f);
    h.addWindow(Side::Back, -0.2f);
    h.addWindow(Side::Right, 1.1f);

    h.against(Side::Left, -0.6f, F::Hearth);
    h.against(Side::Left, -1.85f, F::WoodBasket);
    h.put(F::ArmChair, -1.0f, -0.95f, -1.5f);
    h.put(F::Rug, -1.0f, 0.0f, 0.0f, 0);
    h.put(F::Cat, -1.55f, 0.05f, -1.2f, 1);
    h.against(Side::Back, 1.95f, F::Bed, 2);
    h.against(Side::Back, -0.2f, F::SeaChest, 1);
    h.put(F::TeaTable, 1.6f, 1.45f);
    h.put(F::Stool, 2.35f, 1.6f);
    h.put(F::Stool, 0.9f, 1.75f);
    h.against(Side::Right, 0.05f, F::Painting, 1);
    h.against(Side::Left, 1.4f, F::WallShelf, 0);
    h.put(F::Herbs, 0.6f, -1.6f);
    h.put(F::HangingLamp, 0.4f, 0.4f);
    return h;
}

HouseType farmhouse() {
    HouseType h;
    h.id = "farmhouse";
    h.outside = K::Farmhouse;
    h.half = {4.4f, 2.7f};
    h.finish = WallFinish::Stone;
    h.wall = {0.40f, 0.355f, 0.285f};
    h.door = {0.10f, 0.17f, 0.12f};
    h.lining = {0.60f, 0.53f, 0.41f};
    h.roof = {RoofShape::GableX, RoofCover::Thatch, {0.40f, 0.30f, 0.16f}, 2.9f, 0.5f};
    h.shutters = h.flowerBoxes = h.ivy = true;
    h.dormers = {-2.3f, 2.3f};
    h.addDoor(Side::Front, 0.6f);
    h.addWindow(Side::Front, -1.35f, 1.1f);
    h.addWindow(Side::Front, -3.25f, 0.9f);
    h.addWindow(Side::Front, 2.7f, 1.1f);
    h.addWindow(Side::Back, 0.75f, 1.1f, 1.05f);
    h.addWindow(Side::Left, 0.9f);

    h.against(Side::Right, 0.1f, F::Hearth);
    h.against(Side::Right, 1.45f, F::WoodBasket);
    h.put(F::ArmChair, 2.35f, 0.75f, 2.0f);
    h.put(F::Rug, 2.45f, -0.15f, 0.0f, 0);
    h.put(F::Cat, 2.9f, -0.35f, 1.4f, 0);
    h.against(Side::Back, 2.6f, F::Dresser);
    h.against(Side::Back, 0.75f, F::Counter);
    h.put(F::Herbs, 0.75f, -1.75f);
    h.against(Side::Back, -3.4f, F::Bed, 2);
    h.against(Side::Back, -1.45f, F::Bed, 3);
    h.put(F::MessTable, -1.95f, 1.35f);
    h.put(F::Bench, -1.95f, 2.05f, kTurned);
    h.put(F::Bench, -1.95f, 0.65f);
    h.against(Side::Left, -0.25f, F::Painting, 0);
    h.put(F::HangingLamp, -1.95f, 0.9f);
    h.put(F::HangingLamp, 1.6f, 0.0f);
    return h;
}

HouseType captainsHouse() {
    HouseType h;
    h.id = "captain's house";
    h.outside = K::CaptainsHouse;
    h.half = {3.9f, 3.0f};
    h.floor = 0.6f;
    h.storey = 2.65f;
    h.storeys = 2;
    h.finish = WallFinish::Clapboard;
    h.wall = {0.60f, 0.55f, 0.43f};
    h.trim = {0.30f, 0.18f, 0.105f};
    h.door = {0.085f, 0.13f, 0.18f};
    h.lining = {0.58f, 0.52f, 0.40f};
    h.roof = {RoofShape::Hip, RoofCover::Slate, {0.155f, 0.165f, 0.185f}, 2.2f, 0.45f};
    h.porch = 1.7f;
    h.shutters = h.cupola = true;
    h.addDoor(Side::Front, 0.0f);
    for (const float x : {-2.3f, 2.3f}) h.addWindow(Side::Front, x, 1.1f);
    h.addWindow(Side::Left, 1.1f);
    for (const float x : {-2.4f, 0.0f, 2.4f}) h.addWindow(Side::Front, x, 0.95f, 0.9f, 1.05f, 1);
    h.addWindow(Side::Left, 0.1f, 0.95f, 0.9f, 1.05f, 1);
    h.addWindow(Side::Back, 0.95f, 0.8f, 0.9f, 1.05f, 1);
    h.stairs = HouseStairs{.foot = 0.4f, .z = -2.32f};

    h.against(Side::Right, 0.35f, F::Hearth);
    h.put(F::ArmChair, 1.75f, -0.45f, 1.2f);
    h.against(Side::Front, 2.45f, F::Sofa);
    h.put(F::Rug, 1.8f, 0.7f, 0.0f, 0);
    h.put(F::Cat, 2.35f, 0.75f, 1.5f, 2);
    h.against(Side::Back, 1.05f, F::TallClock);
    h.against(Side::Back, 2.3f, F::Bookshelf);
    h.put(F::Globe, 3.3f, -1.2f);
    h.put(F::MessTable, -2.1f, 1.0f);
    h.put(F::Bench, -2.1f, 1.7f, kTurned);
    h.put(F::Bench, -2.1f, 0.3f);
    h.against(Side::Left, -0.7f, F::WallChart);
    h.put(F::HangingLamp, -2.0f, 1.0f);
    h.put(F::HangingLamp, 1.6f, 0.4f);
    // Upstairs
    h.against(Side::Back, 2.6f, F::FourPoster, 0, 1);
    h.against(Side::Front, 1.2f, F::DressingTable, 0, 1);
    h.against(Side::Front, -1.2f, F::Wardrobe, 0, 1);
    h.against(Side::Left, 1.75f, F::Desk, 0, 1);
    h.put(F::Stool, -2.35f, 1.75f, 0.0f, 0, 1);
    h.against(Side::Right, 1.9f, F::SeaChest, 0, 1);
    h.put(F::Rug, 0.6f, 0.5f, 0.0f, 1, 1);
    h.put(F::HangingLamp, 0.0f, 0.2f, 0.0f, 0, 1);
    return h;
}

HouseType longhouse() {
    HouseType h;
    h.id = "longhouse";
    h.outside = K::Longhouse;
    h.half = {4.6f, 2.6f};
    h.floor = 0.75f;
    h.finish = WallFinish::Bamboo;
    h.wall = {0.44f, 0.33f, 0.16f};
    h.lining = kPale;
    h.door = {0.27f, 0.11f, 0.055f};
    h.paint = HousePaint::Island;
    h.roof = {RoofShape::GableX, RoofCover::Thatch, kThatch * 0.95f, 2.8f, 0.6f};
    h.porch = 1.8f;
    h.bunting = h.shutters = true;
    h.addDoor(Side::Front, 0.0f, 1.2f);
    for (const float x : {-3.1f, -1.6f, 1.6f, 3.1f}) h.addWindow(Side::Front, x, 0.8f);
    h.addWindow(Side::Left, 1.2f);
    h.addWindow(Side::Right, 1.3f);
    h.addWindow(Side::Back, 2.0f, 1.0f, 1.05f);

    h.against(Side::Back, -3.6f, F::Bed, 0);
    h.against(Side::Back, -1.5f, F::Bed, 1);
    h.against(Side::Back, 0.15f, F::SeaChest, 0);
    h.against(Side::Back, 0.15f, F::WallNet);
    h.against(Side::Back, 2.0f, F::Counter);
    h.put(F::Herbs, 2.0f, -1.6f);
    h.against(Side::Right, -0.95f, F::Stove);
    h.put(F::MessTable, 2.5f, 1.2f);
    h.put(F::Bench, 2.5f, 1.88f, kTurned);
    h.put(F::Bench, 2.5f, 0.5f);
    h.put(F::ArmChair, -3.6f, 1.6f, 2.3f);
    h.put(F::Rug, -1.9f, 1.0f, 0.0f, 0);
    h.put(F::Cat, -1.5f, 0.8f, 0.5f, 0);
    h.put(F::Plant, -2.35f, 2.15f, 0.0f, 1);
    h.put(F::HangingLamp, -2.2f, 0.4f);
    h.put(F::HangingLamp, 2.3f, 0.6f);
    return h;
}

HouseType whitewashedHouse() {
    HouseType h;
    h.id = "whitewashed house";
    h.outside = K::WhiteHouse;
    h.half = {3.1f, 2.7f};
    h.finish = WallFinish::Plaster;
    h.wall = {0.68f, 0.62f, 0.50f};
    h.lining = {0.62f, 0.56f, 0.45f};
    h.door = {0.10f, 0.20f, 0.23f};
    h.paint = HousePaint::Island;
    h.roof = {RoofShape::Hip, RoofCover::Tiles, {0.38f, 0.155f, 0.085f}, 1.7f, 0.5f};
    h.shutters = h.flowerBoxes = true;
    h.addDoor(Side::Front, 0.75f);
    h.addWindow(Side::Front, -1.35f, 1.2f);
    h.addWindow(Side::Left, 1.45f);
    h.addWindow(Side::Back, 0.6f, 1.0f, 1.05f);
    h.addWindow(Side::Right, 1.2f, 0.9f);

    h.against(Side::Back, -2.05f, F::Bed, 3);
    h.against(Side::Back, 0.6f, F::Counter);
    h.against(Side::Back, 2.3f, F::WallShelf, 0);
    h.against(Side::Right, -0.7f, F::Stove);
    h.put(F::TeaTable, -1.4f, 1.3f);
    h.put(F::Stool, -2.1f, 1.7f);
    h.put(F::Stool, -0.75f, 1.75f);
    h.put(F::ArmChair, 2.15f, 1.55f, -2.4f);
    h.put(F::Rug, 0.5f, 0.5f, 0.0f, 0);
    h.put(F::Cat, 0.9f, 0.15f, 1.0f, 1);
    h.against(Side::Left, 0.2f, F::Painting, 1);
    h.put(F::HangingLamp, 0.0f, 0.3f);
    return h;
}

HouseType beachHouse() {
    HouseType h;
    h.id = "beach house";
    h.outside = K::BeachHouse;
    h.half = {3.6f, 2.8f};
    h.floor = 0.6f;
    h.storey = 2.6f;
    h.storeys = 2;
    h.finish = WallFinish::Planks;
    h.wall = {0.40f, 0.245f, 0.140f};
    h.lining = kPale;
    h.door = {0.09f, 0.20f, 0.19f};
    h.paint = HousePaint::Island;
    h.roof = {RoofShape::Hip, RoofCover::Thatch, kThatch, 2.3f, 0.7f};
    h.shutters = true;
    h.balcony = 1.15f;
    h.addDoor(Side::Front, 0.8f);
    h.addWindow(Side::Front, -1.6f, 1.3f);
    h.addWindow(Side::Left, 0.8f);
    h.addWindow(Side::Back, 2.35f, 0.9f, 1.05f);
    h.addWindow(Side::Front, 0.0f, 1.4f, 0.06f, 1.95f, 1); // out to the balcony
    for (const float x : {-2.3f, 2.3f}) h.addWindow(Side::Front, x, 0.8f, 1.0f, 0.95f, 1);
    h.addWindow(Side::Left, 0.4f, 0.95f, 1.0f, 0.95f, 1);
    h.stairs = HouseStairs{.foot = 0.4f, .z = -2.12f};

    h.against(Side::Right, -0.35f, F::Stove);
    h.against(Side::Back, 2.35f, F::Counter);
    h.put(F::MessTable, -1.8f, 0.95f);
    h.put(F::Bench, -1.8f, 1.65f, kTurned);
    h.put(F::Bench, -1.8f, 0.25f);
    h.put(F::ArmChair, 2.65f, 1.85f, -2.5f);
    h.put(F::Rug, 1.0f, 0.5f, 0.0f, 0);
    h.put(F::Cat, 1.35f, 0.3f, 0.7f, 0);
    h.against(Side::Right, 0.95f, F::Painting, 1);
    h.put(F::HangingLamp, -1.8f, 0.95f);
    h.put(F::HangingLamp, 1.4f, 0.3f);
    // Upstairs
    h.against(Side::Back, 1.9f, F::Bed, 0, 1);
    h.against(Side::Left, 1.85f, F::Bed, 1, 1);
    h.against(Side::Right, 1.35f, F::SeaChest, 1, 1);
    h.put(F::Plant, -1.0f, 2.35f, 0.0f, 1, 1);
    h.put(F::Rug, 0.2f, 0.7f, 0.0f, 3, 1);
    h.put(F::HangingLamp, 0.0f, 0.3f, 0.0f, 0, 1);
    return h;
}

HouseType tallHut() {
    HouseType h;
    h.id = "tall hut";
    h.outside = K::TallHut;
    h.half = {2.7f, 2.7f};
    h.floor = 1.0f; // on stilts
    h.storey = 2.3f;
    h.finish = WallFinish::Bamboo;
    h.wall = {0.50f, 0.385f, 0.185f};
    h.lining = kPale;
    h.door = {0.32f, 0.17f, 0.05f};
    h.paint = HousePaint::Island;
    h.roof = {RoofShape::GableZ, RoofCover::Thatch, kThatch * 0.9f, 4.0f, 0.6f};
    h.bunting = true;
    h.addDoor(Side::Front, 0.0f);
    h.addWindow(Side::Front, 0.0f, 0.8f, 3.0f, 0.8f); // up in the gable
    h.addWindow(Side::Back, 0.0f, 0.8f, 3.0f, 0.8f);
    h.addWindow(Side::Left, 0.5f, 1.1f);
    h.addWindow(Side::Right, 0.5f, 1.1f);

    h.against(Side::Back, -1.55f, F::Bed, 1);
    h.against(Side::Back, 0.15f, F::SeaChest, 0);
    h.against(Side::Back, 1.2f, F::WallNet);
    h.put(F::Hammock, 2.1f, -1.05f, 0.0f, 0);
    h.put(F::TeaTable, 1.45f, 1.25f, 0.0f, 0);
    h.put(F::Stool, 2.15f, 1.5f);
    h.put(F::Stool, 1.35f, 2.0f);
    h.put(F::ArmChair, -1.95f, 1.75f, 2.4f);
    h.put(F::Rug, 0.0f, 0.2f, 0.0f, 3);
    h.put(F::Cat, -0.4f, 0.3f, 0.2f, 0);
    h.put(F::HangingLamp, 0.0f, 0.3f);
    return h;
}

} // namespace ocean
