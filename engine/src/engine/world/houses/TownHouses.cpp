#include "engine/world/HouseType.hpp"

// For a town of one's own that has grown (homestead/Town.hpp)
namespace ocean {

using K = PropKind;
using F = Furniture;

namespace {
constexpr float kQuarter = 1.5707963f;
}

HouseType schoolhouse() {
    HouseType h;
    h.id = "schoolhouse";
    h.outside = K::Schoolhouse;
    h.use = HouseUse::Workshop;
    h.half = {3.6f, 4.4f};
    h.floor = 0.5f;
    h.storey = 2.9f;
    h.finish = WallFinish::Clapboard;
    h.wall = {0.50f, 0.13f, 0.085f};
    h.trim = {0.66f, 0.62f, 0.53f};
    h.door = {0.10f, 0.17f, 0.12f};
    h.lining = {0.60f, 0.52f, 0.38f};
    h.roof = {RoofShape::GableZ, RoofCover::Shingles, {0.21f, 0.145f, 0.10f}, 2.6f, 0.45f};
    h.sign = HouseSign::Book;
    h.cupola = h.shutters = h.flowerBoxes = true;
    h.addDoor(Side::Front, 0.0f, 1.2f);
    for (const float x : {-2.2f, 2.2f}) h.addWindow(Side::Front, x, 1.0f, 0.95f, 1.2f);
    for (const Side side : {Side::Left, Side::Right})
        for (const float z : {-2.6f, 0.0f, 2.6f}) h.addWindow(side, z, 1.1f, 0.95f, 1.25f);

    h.put(F::Desk, 0.0f, -2.9f);
    h.against(Side::Back, 0.0f, F::WallChart);
    h.against(Side::Back, -2.3f, F::Bookshelf);
    h.against(Side::Back, 2.3f, F::PotBellyStove);
    h.put(F::Globe, 1.5f, -2.8f);
    for (const float z : {-1.0f, 0.6f, 2.2f})
        for (const float x : {-1.75f, 1.75f}) h.put(F::Bench, x, z, 2.0f * kQuarter);
    h.put(F::HangingLamp, 0.0f, -1.6f);
    h.put(F::HangingLamp, 0.0f, 1.6f);
    return h;
}

HouseType museum() {
    HouseType h;
    h.id = "museum";
    h.outside = K::Museum;
    h.use = HouseUse::Shop;
    h.half = {5.4f, 4.0f};
    h.floor = 0.7f;
    h.storey = 3.4f;
    h.finish = WallFinish::Stone;
    h.wall = {0.50f, 0.45f, 0.36f};
    h.trim = {0.62f, 0.58f, 0.49f};
    h.door = {0.07f, 0.13f, 0.15f};
    h.lining = {0.44f, 0.20f, 0.15f};
    h.roof = {RoofShape::Hip, RoofCover::Slate, {0.13f, 0.18f, 0.17f}, 2.3f, 0.5f};
    h.porch = 2.0f;
    h.cupola = true;
    h.addDoor(Side::Front, 0.0f, 1.5f);
    for (const float x : {-3.6f, -2.0f, 2.0f, 3.6f}) h.addWindow(Side::Front, x, 0.9f, 1.0f, 1.6f);
    for (const Side side : {Side::Left, Side::Right}) h.addWindow(side, 0.0f, 1.3f, 1.2f, 1.4f);

    h.put(F::Counter, 3.6f, 2.4f, -kQuarter); // tickets
    h.put(F::Treasure, 0.0f, -0.4f);
    h.put(F::Rug, 0.0f, 1.2f, 0.0f, 0);
    h.against(Side::Back, 0.0f, F::ShipModel);
    h.against(Side::Back, -1.9f, F::Painting, 0);
    h.against(Side::Back, 1.9f, F::Painting, 1);
    h.against(Side::Back, -3.9f, F::Aquarium);
    h.against(Side::Back, 3.9f, F::TallClock);
    h.put(F::Globe, -2.6f, 0.9f);
    h.against(Side::Left, -2.2f, F::WallChart);
    h.against(Side::Left, 2.3f, F::Bookshelf);
    h.against(Side::Right, -2.2f, F::SeaChest, 1);
    h.put(F::Bench, 2.6f, -0.4f, kQuarter);
    h.put(F::HangingLamp, -2.4f, 0.0f);
    h.put(F::HangingLamp, 2.4f, 0.0f);
    return h;
}

} // namespace ocean
