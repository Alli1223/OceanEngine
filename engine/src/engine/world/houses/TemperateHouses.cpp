#include "engine/world/HouseType.hpp"

// Lime wash and oak, stone and slate.
namespace ocean {

using K = PropKind;
using F = Furniture;

namespace {
constexpr float kTurned = 3.1415927f; // facing -Z
}

HouseType cottage() {
    HouseType h;
    h.id = "cottage";
    h.outside = K::Cottage;
    h.half = {3.2f, 2.6f};
    h.finish = WallFinish::Timbered;
    h.wall = {0.66f, 0.60f, 0.47f};
    h.door = {0.10f, 0.19f, 0.17f};
    h.lining = {0.60f, 0.53f, 0.40f};
    h.roof = {RoofShape::GableX, RoofCover::Thatch, {0.40f, 0.30f, 0.16f}, 2.7f, 0.5f};
    h.shutters = h.flowerBoxes = h.ivy = true;
    h.addDoor(Side::Front, 0.9f);
    h.addWindow(Side::Front, -1.45f, 1.1f);
    h.addWindow(Side::Back, 1.25f, 1.1f, 1.05f);
    h.addWindow(Side::Left, 0.9f);

    h.against(Side::Right, -0.1f, F::Hearth);
    h.against(Side::Right, 1.28f, F::WoodBasket);
    h.put(F::ArmChair, 1.15f, 0.55f, 1.9f);
    h.put(F::Rug, 1.35f, -0.2f, 0.0f, 0);
    h.put(F::Cat, 1.75f, -0.55f, 1.2f, 0);
    h.against(Side::Back, -2.2f, F::Bed, 2);
    h.against(Side::Left, -1.3f, F::Painting, 0);
    h.against(Side::Back, -0.55f, F::Dresser);
    h.against(Side::Back, 1.25f, F::Counter);
    h.put(F::Herbs, 1.2f, -1.65f);
    h.against(Side::Left, 0.55f, F::SeaChest, 0);
    h.put(F::TeaTable, -1.45f, 1.55f);
    h.put(F::Stool, -2.2f, 1.75f);
    h.put(F::Stool, -0.75f, 1.85f);
    h.against(Side::Front, 2.25f, F::WallShelf, 2);
    h.put(F::HangingLamp, -0.6f, 0.3f);
    return h;
}

HouseType bakery() {
    HouseType h;
    h.id = "bakery";
    h.outside = K::StoneCottage;
    h.use = HouseUse::Bakery;
    h.half = {3.4f, 2.7f};
    h.finish = WallFinish::Stone;
    h.wall = {0.36f, 0.33f, 0.285f};
    h.door = {0.27f, 0.085f, 0.05f};
    h.lining = {0.58f, 0.52f, 0.41f};
    h.roof = {RoofShape::GableX, RoofCover::Slate, {0.155f, 0.165f, 0.185f}, 2.6f, 0.4f};
    h.shutters = h.flowerBoxes = true;
    h.sign = HouseSign::Bread;
    h.addDoor(Side::Front, 0.0f);
    h.addWindow(Side::Front, -1.95f, 1.15f);
    h.addWindow(Side::Front, 1.95f, 1.15f);
    h.addWindow(Side::Back, 0.35f, 1.2f, 1.05f);
    h.addWindow(Side::Right, -0.75f);

    h.against(Side::Left, -0.7f, F::Hearth);
    h.put(F::ArmChair, -1.15f, -0.45f, -1.9f);
    h.put(F::Rug, -1.45f, -0.6f, 0.0f, 0);
    h.against(Side::Back, 2.1f, F::Stove);
    h.against(Side::Back, 0.35f, F::Counter);
    h.put(F::Herbs, 0.35f, -1.75f);
    h.against(Side::Back, -1.45f, F::WallShelf, 0);
    h.put(F::Sacks, -1.35f, -2.15f);
    h.put(F::Barrel, -2.75f, -2.15f);
    h.against(Side::Right, 1.45f, F::Bed, 1);
    h.put(F::TeaTable, -2.2f, 1.55f);
    h.put(F::Stool, -1.5f, 1.85f);
    h.put(F::Stool, -2.75f, 0.95f);
    h.against(Side::Left, 1.55f, F::Painting, 0);
    h.put(F::Cat, -1.8f, -0.1f, 0.8f, 1);
    h.put(F::HangingLamp, 0.3f, 0.1f);
    return h;
}

HouseType townHouse() {
    HouseType h;
    h.id = "town house";
    h.outside = K::House;
    h.half = {3.7f, 2.8f};
    h.storey = 2.7f;
    h.storeys = 2;
    h.finish = WallFinish::Timbered;
    h.wall = {0.60f, 0.50f, 0.36f};
    h.door = {0.085f, 0.13f, 0.18f};
    h.lining = {0.60f, 0.52f, 0.39f};
    h.roof = {RoofShape::GableX, RoofCover::Tiles, {0.36f, 0.135f, 0.075f}, 2.7f, 0.45f};
    h.shutters = h.flowerBoxes = h.ivy = true;
    h.addDoor(Side::Front, 0.8f);
    h.addWindow(Side::Front, -1.7f, 1.15f);
    h.addWindow(Side::Front, 2.45f, 0.95f);
    h.addWindow(Side::Left, 0.9f);
    h.addWindow(Side::Back, 2.3f, 0.95f);
    for (const float x : {-1.7f, 0.4f, 2.45f}) h.addWindow(Side::Front, x, 0.95f, 0.9f, 1.0f, 1);
    h.addWindow(Side::Left, 0.6f, 0.95f, 0.9f, 1.0f, 1);
    h.addWindow(Side::Right, 1.85f, 0.85f, 0.9f, 1.0f, 1);
    h.stairs = HouseStairs{.foot = 0.4f, .z = -2.12f};

    h.against(Side::Right, 0.4f, F::Hearth);
    h.put(F::ArmChair, 1.55f, -0.35f, 1.3f);
    h.put(F::WoodBasket, 3.2f, -0.80f);
    h.put(F::Rug, 1.7f, 0.5f, 0.0f, 0);
    h.put(F::Cat, 2.0f, 0.95f, 1.8f, 0);
    h.against(Side::Back, 1.03f, F::Dresser);
    h.against(Side::Back, 2.60f, F::Counter);
    h.put(F::MessTable, -1.75f, 0.85f);
    h.put(F::Bench, -1.75f, 1.55f, kTurned);
    h.put(F::Bench, -1.75f, 0.15f);
    h.against(Side::Left, -0.5f, F::Painting, 1);
    h.put(F::HangingLamp, -1.75f, 0.85f);
    h.put(F::HangingLamp, 1.2f, 0.9f);
    // Bedroom under the roof
    h.against(Side::Back, 2.2f, F::Bed, 3, 1);
    h.against(Side::Left, 1.75f, F::Bed, 1, 1);
    h.against(Side::Left, 0.55f, F::SeaChest, 1, 1);
    h.against(Side::Front, -0.65f, F::Wardrobe, 0, 1);
    h.put(F::Rug, 0.5f, 0.3f, 0.0f, 1, 1);
    h.put(F::ArmChair, 2.3f, 2.0f, -2.5f, 0, 1);
    h.put(F::Plant, 3.2f, 1.25f, 0.0f, 1, 1);
    h.put(F::HangingLamp, 0.0f, 0.2f, 0.0f, 0, 1);
    return h;
}

HouseType tavern() {
    HouseType h;
    h.id = "tavern";
    h.outside = K::Tavern;
    h.use = HouseUse::Inn;
    h.half = {5.0f, 3.6f};
    h.floor = 0.5f;
    h.storey = 2.6f;
    h.finish = WallFinish::Timbered;
    h.wall = {0.56f, 0.44f, 0.29f};
    h.trim = {0.13f, 0.077f, 0.045f};
    h.door = {0.27f, 0.085f, 0.05f};
    h.lining = {0.40f, 0.242f, 0.140f};
    h.roof = {RoofShape::GableX, RoofCover::Shingles, {0.25f, 0.147f, 0.085f}, 3.6f, 0.6f};
    h.shutters = h.flowerBoxes = h.bunting = true;
    h.sign = HouseSign::Mug;
    h.addDoor(Side::Front, 0.0f, 1.3f);
    for (const float x : {-3.4f, -1.75f, 1.75f, 3.4f}) h.addWindow(Side::Front, x, 1.05f);
    h.addWindow(Side::Left, 0.9f, 1.2f);
    h.addWindow(Side::Right, 1.9f, 1.1f);

    h.put(F::BarCounter, -1.8f, -1.65f, 0.0f, 0);
    h.against(Side::Back, -2.9f, F::KegRack);
    h.against(Side::Back, -0.85f, F::WallShelf, 1);
    h.against(Side::Back, 0.55f, F::WallShelf, 1);
    for (const float x : {-2.9f, -2.1f, -1.3f, -0.5f}) h.put(F::Stool, x, -1.0f);
    h.against(Side::Right, -0.8f, F::Hearth);
    h.against(Side::Right, -2.15f, F::WoodBasket);
    h.put(F::ArmChair, 2.85f, -1.45f, 1.2f);
    h.put(F::ArmChair, 2.85f, 0.05f, 1.95f);
    h.put(F::Rug, 3.1f, -0.7f, 0.0f, 0);
    h.put(F::Cat, 3.45f, -0.5f, 1.3f, 0);
    h.against(Side::Back, 2.3f, F::Dresser);
    h.put(F::MessTable, -2.9f, 1.55f);
    h.put(F::Bench, -2.9f, 2.25f, kTurned);
    h.put(F::Bench, -2.9f, 0.85f);
    h.put(F::TeaTable, 2.9f, 2.0f);
    h.put(F::Stool, 2.2f, 2.45f);
    h.put(F::Stool, 3.65f, 2.35f);
    h.put(F::Stool, 2.35f, 1.45f);
    h.put(F::Barrel, 4.35f, 2.95f);
    h.put(F::Plant, -4.45f, 3.05f, 0.0f, 1);
    h.against(Side::Left, -0.9f, F::Painting, 0);
    h.put(F::HangingLamp, -2.6f, 1.2f);
    h.put(F::HangingLamp, 1.7f, 1.0f);
    h.put(F::HangingLamp, -1.7f, -1.7f);
    return h;
}

HouseType generalStore() {
    HouseType h;
    h.id = "general store";
    h.outside = K::GeneralStore;
    h.use = HouseUse::Shop;
    h.half = {3.6f, 2.9f};
    h.finish = WallFinish::Clapboard;
    h.wall = {0.135f, 0.205f, 0.215f};
    h.trim = {0.52f, 0.46f, 0.35f};
    h.door = {0.30f, 0.11f, 0.055f};
    h.lining = {0.44f, 0.270f, 0.158f};
    h.roof = {RoofShape::GableZ, RoofCover::Shingles, {0.27f, 0.158f, 0.09f}, 2.6f, 0.4f};
    h.awning = h.flowerBoxes = true;
    h.sign = HouseSign::Anchor;
    h.addDoor(Side::Front, 0.0f, 1.15f);
    h.addWindow(Side::Front, -2.05f, 1.6f, 0.85f, 1.15f);
    h.addWindow(Side::Front, 2.05f, 1.6f, 0.85f, 1.15f);
    h.addWindow(Side::Left, 1.2f);

    h.put(F::BarCounter, 0.9f, -1.1f, 0.0f, 1);
    h.against(Side::Back, -2.4f, F::WallShelf, 0);
    h.against(Side::Back, -0.9f, F::WallShelf, 2);
    h.against(Side::Back, 0.6f, F::WallShelf, 0);
    h.against(Side::Back, 2.1f, F::WallShelf, 1);
    h.against(Side::Left, -0.9f, F::Bookshelf);
    h.put(F::Sacks, -2.9f, -2.35f);
    h.put(F::Apples, -2.95f, 0.35f);
    h.put(F::Barrel, -2.95f, 1.10f);
    h.put(F::Crate, -2.9f, 2.25f, 0.1f);
    h.put(F::Apples, 3.0f, 2.3f);
    h.put(F::Crate, 2.95f, 1.45f, -0.12f);
    h.put(F::Globe, 3.05f, 0.65f);
    h.against(Side::Right, 1.2f, F::Painting, 1);
    h.put(F::Rug, 0.0f, 0.9f, 0.0f, 3);
    h.put(F::Cat, 1.7f, 0.4f, 0.4f, 1);
    h.put(F::HangingLamp, 0.0f, 0.4f);
    h.put(F::HangingLamp, 0.9f, -1.8f);
    return h;
}

} // namespace ocean
