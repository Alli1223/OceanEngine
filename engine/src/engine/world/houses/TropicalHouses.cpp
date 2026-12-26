#include "engine/world/HouseType.hpp"

// Driftwood, bamboo and thatch.
namespace ocean {

using K = PropKind;
using F = Furniture;

namespace {
constexpr glm::vec3 kThatch{0.47f, 0.36f, 0.18f}, kDriftwood{0.40f, 0.245f, 0.140f}, kPale{0.52f, 0.325f, 0.190f};
}

HouseType fishermansHut() {
    HouseType h;
    h.id = "fisherman's hut";
    h.outside = K::Hut;
    h.half = {2.5f, 2.3f};
    h.floor = 0.55f;
    h.finish = WallFinish::Bamboo;
    h.wall = {0.47f, 0.36f, 0.17f};
    h.lining = kPale;
    h.door = {0.09f, 0.20f, 0.19f};
    h.paint = HousePaint::Island;
    h.roof = {RoofShape::Hip, RoofCover::Thatch, kThatch, 2.1f, 0.65f};
    h.shutters = true;
    h.addDoor(Side::Front, 0.0f);
    h.addWindow(Side::Left, 0.6f);
    h.addWindow(Side::Right, 0.4f);

    h.put(F::Hammock, -1.80f, -0.95f, 0.0f, 0);
    h.against(Side::Back, 0.2f, F::SeaChest, 1);
    h.against(Side::Back, 0.3f, F::WallNet);
    h.put(F::Rug, 0.0f, 0.3f, 0.0f, 0);
    h.put(F::TeaTable, 1.35f, 0.35f, 0.0f, 1);
    h.put(F::Stool, 1.95f, 0.95f);
    h.put(F::Stool, 0.85f, -0.35f);
    h.put(F::Barrel, 1.92f, -1.72f);
    h.against(Side::Front, 1.55f, F::WallShelf, 0);
    h.put(F::Plant, -2.0f, 1.80f, 0.0f, 1);
    h.put(F::HangingLamp, 0.0f, 0.0f);
    return h;
}

HouseType stiltHouse() {
    HouseType h;
    h.id = "stilt house";
    h.outside = K::StiltHouse;
    h.half = {3.3f, 2.5f};
    h.floor = 1.15f;
    h.finish = WallFinish::Planks;
    h.wall = kDriftwood;
    h.lining = kPale;
    h.door = {0.30f, 0.10f, 0.055f};
    h.paint = HousePaint::Island;
    h.roof = {RoofShape::GableX, RoofCover::Thatch, kThatch, 2.3f, 0.55f};
    h.porch = 1.8f;
    h.shutters = h.bunting = true;
    h.addDoor(Side::Front, 0.0f);
    h.addWindow(Side::Front, -1.95f);
    h.addWindow(Side::Front, 1.95f);
    h.addWindow(Side::Left, 1.1f);
    h.addWindow(Side::Right, 1.2f);

    h.against(Side::Back, -2.25f, F::Bed, 0);
    h.against(Side::Left, -1.2f, F::Painting, 1);
    h.against(Side::Left, 0.75f, F::SeaChest, 0);
    h.against(Side::Right, -1.0f, F::Stove);
    h.against(Side::Back, 1.05f, F::Counter);
    h.against(Side::Back, 1.05f, F::WallShelf, 0);
    h.put(F::Herbs, 0.0f, -1.7f);
    h.put(F::Rug, 0.0f, 0.4f, 0.0f, 0);
    h.put(F::Cat, 0.35f, 0.1f, 0.6f, 0);
    h.put(F::TeaTable, 1.95f, 1.25f);
    h.put(F::Stool, 2.65f, 1.55f);
    h.put(F::Stool, 1.25f, 1.65f);
    h.put(F::ArmChair, -2.15f, 1.65f, 2.3f);
    h.put(F::Plant, -0.95f, 2.0f, 0.0f, 1);
    h.put(F::HangingLamp, 0.0f, 0.0f);
    return h;
}

HouseType beachBar() {
    HouseType h;
    h.id = "beach bar";
    h.outside = K::BeachBar;
    h.use = HouseUse::Inn;
    h.half = {4.0f, 2.9f};
    h.floor = 0.45f;
    h.finish = WallFinish::Bamboo;
    h.wall = {0.45f, 0.34f, 0.16f};
    h.lining = kPale;
    h.door = {0.30f, 0.10f, 0.055f};
    h.paint = HousePaint::Island;
    h.roof = {RoofShape::Hip, RoofCover::Thatch, kThatch * 1.05f, 2.7f, 0.85f};
    h.bunting = true;
    h.sign = HouseSign::Mug;
    h.addDoor(Side::Front, 0.0f, 1.5f);
    for (const float s : {-1.0f, 1.0f}) h.addWindow(Side::Front, s * 2.35f, 1.9f, 0.95f, 1.1f);
    h.addWindow(Side::Left, 0.9f, 1.9f, 0.95f, 1.1f);
    h.addWindow(Side::Right, 0.9f, 1.9f, 0.95f, 1.1f);

    h.put(F::BarCounter, 1.0f, -1.05f, 0.0f, 0);
    h.against(Side::Back, 1.1f, F::KegRack);
    h.against(Side::Back, -1.0f, F::WallShelf, 1);
    h.against(Side::Back, 3.05f, F::WallShelf, 1);
    h.against(Side::Back, -2.75f, F::WallNet);
    for (const float x : {-0.1f, 0.65f, 1.4f, 2.15f}) h.put(F::Stool, x, -0.42f);
    h.put(F::TeaTable, -2.7f, 1.2f, 0.0f, 0);
    h.put(F::Stool, -3.3f, 0.75f);
    h.put(F::Stool, -2.1f, 1.65f);
    h.put(F::Stool, -2.65f, 2.0f);
    h.put(F::TeaTable, 2.7f, 1.3f, 0.0f, 1);
    h.put(F::Stool, 3.3f, 1.7f);
    h.put(F::Stool, 2.05f, 1.75f);
    h.put(F::Crate, -3.35f, -2.25f, 0.2f);
    h.put(F::Barrel, -2.55f, -2.28f);
    h.put(F::Plant, 3.45f, 2.35f, 0.0f, 1);
    h.put(F::Rug, -0.6f, 0.9f, 0.0f, 3);
    h.put(F::HangingLamp, -2.2f, 0.5f);
    h.put(F::HangingLamp, 1.8f, 0.3f);
    return h;
}

HouseType boatShed() {
    HouseType h;
    h.id = "boat shed";
    h.outside = K::BoatShed;
    h.use = HouseUse::Workshop;
    h.half = {2.9f, 3.0f};
    h.floor = 0.3f;
    h.finish = WallFinish::Planks;
    h.wall = {0.33f, 0.20f, 0.122f};
    h.lining = {0.38f, 0.232f, 0.140f};
    h.door = {0.11f, 0.19f, 0.20f};
    h.paint = HousePaint::Island;
    h.roof = {RoofShape::GableZ, RoofCover::Shingles, {0.33f, 0.195f, 0.11f}, 2.3f, 0.45f};
    h.sign = HouseSign::Fish;
    h.addDoor(Side::Front, 0.0f, 1.9f);
    h.addWindow(Side::Left, 0.4f, 1.1f);
    h.addWindow(Side::Right, 0.4f, 1.1f);
    h.addWindow(Side::Back, 0.0f, 1.0f, 1.3f, 0.8f);

    h.against(Side::Left, -1.5f, F::WallNet);
    h.against(Side::Left, 0.4f, F::Counter);
    h.against(Side::Back, 0.0f, F::SeaChest, 0);
    h.put(F::Crate, -2.25f, -2.4f, 0.15f);
    h.put(F::Barrel, 2.30f, -2.4f);
    h.put(F::Barrel, 1.60f, -2.45f);
    h.put(F::Sacks, 2.20f, -1.45f, -1.4f);
    h.against(Side::Right, 1.65f, F::WallShelf, 0);
    h.put(F::Hammock, 2.15f, 0.55f, 0.0f, 0);
    h.put(F::Stool, -1.45f, 0.45f);
    h.put(F::Rug, 0.0f, -0.6f, 0.0f, 3);
    h.put(F::Cat, -0.3f, -0.8f, 1.9f, 1);
    h.put(F::HangingLamp, 0.0f, -0.4f);
    return h;
}

} // namespace ocean
