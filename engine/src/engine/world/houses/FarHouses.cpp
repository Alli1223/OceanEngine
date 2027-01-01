#include "engine/world/HouseType.hpp"

// Houses of the volcanic islands.
namespace ocean {

using K = PropKind;
using F = Furniture;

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
    h.addDoor(Side::Front, 0.1f);
    h.addWindow(Side::Front, 1.85f, 1.1f);
    h.addWindow(Side::Front, -2.05f, 0.9f);
    h.addWindow(Side::Back, 0.0f);
    h.addWindow(Side::Left, 1.5f);
    h.addWindow(Side::Left, -0.6f);

    h.addRooms(Side::Left, 2.2f, F::Bed, 1);
    h.against(Side::Right, -0.5f, F::Hearth);
    h.put(F::ArmChair, 1.4f, -0.9f, 1.4f);
    h.put(F::Rug, 0.7f, -0.1f, 0.0f, 0);
    h.put(F::Cat, 1.6f, 0.2f, 1.0f, 0);
    h.against(Side::Back, 0.0f, F::SeaChest, 1);
    h.against(Side::Back, 1.6f, F::WallShelf, 0);
    h.put(F::TeaTable, 1.9f, 1.6f);
    h.put(F::Stool, 2.6f, 1.7f);
    h.put(F::Stool, 1.3f, 1.1f);
    h.put(F::HangingLamp, 1.0f, 0.3f);
    return h;
}
} // namespace ocean
