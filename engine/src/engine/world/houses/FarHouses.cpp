#include "engine/world/HouseType.hpp"

// Houses of the volcanic and the cherry blossom islands.
namespace ocean {

using K = PropKind;
using F = Furniture;

namespace {
constexpr float kTurned = 3.1415927f; // facing -Z
}

HouseType basaltHouse() { // thick walls of what lies about
    HouseType h;
    h.id = "basalt house";
    h.outside = K::BasaltHouse;
    h.half = {3.3f, 2.7f};
    h.floor = 0.4f;
    h.finish = WallFinish::Stone;
    h.wall = {0.150f, 0.140f, 0.142f};
    h.lining = {0.46f, 0.285f, 0.165f};
    h.door = {0.42f, 0.10f, 0.04f};
    h.paint = HousePaint::Island;
    h.roof = {RoofShape::Hip, RoofCover::Thatch, {0.40f, 0.31f, 0.16f}, 2.1f, 0.6f};
    h.shutters = h.flowerBoxes = true;
    h.addDoor(Side::Front, -1.0f);
    h.addWindow(Side::Front, 1.4f, 1.1f);
    h.addWindow(Side::Back, 0.0f);
    h.addWindow(Side::Left, 0.2f);

    h.against(Side::Right, -0.5f, F::Hearth);
    h.put(F::ArmChair, 1.4f, -0.9f, 1.4f);
    h.put(F::Rug, 0.5f, -0.1f, 0.0f, 0);
    h.put(F::Cat, 1.6f, 0.2f, 1.0f, 0);
    h.against(Side::Back, -2.15f, F::Bed, 1);
    h.against(Side::Back, 0.0f, F::SeaChest, 1);
    h.put(F::TeaTable, 1.5f, 1.55f);
    h.put(F::Stool, 2.35f, 1.65f);
    h.put(F::Stool, 0.75f, 1.75f);
    h.against(Side::Left, 1.75f, F::WallShelf, 0);
    h.put(F::HangingLamp, 0.3f, 0.3f);
    return h;
}

HouseType teaHouse() {
    HouseType h;
    h.id = "tea house";
    h.outside = K::TeaHouse;
    h.use = HouseUse::Inn;
    h.half = {4.1f, 3.0f};
    h.floor = 0.55f;
    h.storey = 2.5f;
    h.finish = WallFinish::Timbered;
    h.wall = {0.70f, 0.64f, 0.53f};
    h.trim = {0.135f, 0.080f, 0.050f};
    h.lining = {0.52f, 0.335f, 0.200f};
    h.door = {0.46f, 0.075f, 0.035f};
    h.roof = {RoofShape::Hip, RoofCover::Tiles, {0.085f, 0.105f, 0.115f}, 2.0f, 0.95f};
    h.porch = 1.7f;
    h.bunting = true;
    h.addDoor(Side::Front, 0.0f, 1.2f);
    for (const float x : {-2.5f, 2.5f}) h.addWindow(Side::Front, x, 1.5f, 0.7f, 1.35f);
    for (const float z : {-1.2f, 1.2f}) h.addWindow(Side::Left, z, 1.1f, 0.8f, 1.2f);
    h.addWindow(Side::Right, 1.2f, 1.1f, 0.8f, 1.2f);
    h.addWindow(Side::Back, 0.6f, 1.2f, 0.9f, 1.1f);

    h.against(Side::Right, -1.3f, F::Stove);
    h.against(Side::Back, 2.6f, F::Counter);
    h.put(F::TeaTable, -2.4f, 1.2f);
    h.put(F::Stool, -3.2f, 1.2f);
    h.put(F::Stool, -1.6f, 1.2f);
    h.put(F::TeaTable, -2.4f, -1.0f);
    h.put(F::Stool, -3.2f, -1.0f);
    h.put(F::Stool, -1.6f, -1.0f);
    h.put(F::TeaTable, 2.3f, 1.3f, 0.0f, 1);
    h.put(F::Stool, 1.5f, 1.4f);
    h.put(F::Stool, 3.1f, 1.4f);
    h.put(F::Rug, 0.0f, 0.5f, 0.0f, 0);
    h.against(Side::Back, -0.9f, F::Painting, 1);
    h.put(F::Plant, -3.55f, -2.45f, 0.0f, 1);
    h.put(F::Cat, 0.6f, -0.2f, 0.4f, 1);
    h.put(F::HangingLamp, -2.4f, 0.1f);
    h.put(F::HangingLamp, 1.6f, 0.2f);
    return h;
}

HouseType minka() { // a farmhouse under a steep roof of thatch
    HouseType h;
    h.id = "thatched farmhouse";
    h.outside = K::Minka;
    h.half = {3.7f, 2.9f};
    h.floor = 0.5f;
    h.finish = WallFinish::Timbered;
    h.wall = {0.62f, 0.54f, 0.40f};
    h.trim = {0.150f, 0.090f, 0.055f};
    h.lining = {0.47f, 0.295f, 0.170f};
    h.door = {0.17f, 0.11f, 0.07f};
    h.roof = {RoofShape::GableX, RoofCover::Thatch, {0.43f, 0.34f, 0.19f}, 3.3f, 0.75f};
    h.porch = 1.5f;
    h.addDoor(Side::Front, 0.8f);
    h.addWindow(Side::Front, -1.7f, 1.5f, 0.75f, 1.25f);
    h.addWindow(Side::Left, 0.5f, 1.1f);
    h.addWindow(Side::Back, 1.5f);
    h.addWindow(Side::Right, 0.9f);

    h.against(Side::Right, -1.2f, F::Hearth);
    h.put(F::ArmChair, 1.9f, -0.5f, 1.9f);
    h.against(Side::Back, -2.6f, F::Bed, 0);
    h.against(Side::Back, -0.6f, F::SeaChest, 1);
    h.put(F::TeaTable, -1.9f, 1.3f);
    h.put(F::Stool, -2.7f, 1.4f);
    h.put(F::Stool, -1.1f, 1.4f);
    h.put(F::Rug, 0.3f, 0.2f, 0.0f, 1);
    h.put(F::Plant, 3.15f, 2.35f, 0.0f, 1);
    h.put(F::HangingLamp, -0.2f, 0.5f);
    return h;
}

} // namespace ocean
