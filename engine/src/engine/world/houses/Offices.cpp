#include "engine/world/HouseType.hpp"

// The main building of an island of one's own (homestead/Office.hpp): three sizes, each in four styles.
// All of one size have the same walls, floors, stairs and hearth, so that what people have furnished it
// with stays where it is when they choose another style. Rooms are left nearly empty for that.
// The smallest in logs is landOffice() (Workshops.cpp).
namespace ocean {

using K = PropKind;
using F = Furniture;

namespace {

HouseType shell(const char* id, PropKind outside, int size) {
    HouseType h;
    h.id = id;
    h.outside = outside;
    h.use = HouseUse::Shop;
    h.floor = 0.42f;
    if (size == 0) { // as landOffice()
        h.half = {2.9f, 2.4f}, h.storey = 2.5f, h.porch = 1.3f;
        h.addDoor(Side::Front, -1.0f);
        h.addWindow(Side::Front, 1.15f, 1.1f, 0.95f, 1.0f);
        h.addWindow(Side::Left, 0.0f, 0.95f, 0.95f, 1.0f);
        h.addWindow(Side::Right, 0.3f, 0.95f, 0.95f, 1.0f);
        h.put(F::ChartTable, 0.75f, -0.35f);
        h.against(Side::Left, 1.45f, F::Stove);
        h.put(F::HangingLamp, 0.4f, 0.3f);
        return h;
    }
    h.storeys = 2;
    if (size == 1) {
        h.half = {3.9f, 3.1f}, h.storey = 2.55f, h.porch = 1.5f;
        h.addDoor(Side::Front, 0.0f, 1.15f);
        for (const float x : {-2.3f, 2.3f}) h.addWindow(Side::Front, x, 1.15f, 0.9f, 1.1f);
        for (const float x : {-2.3f, 0.0f, 2.3f}) h.addWindow(Side::Front, x, 1.0f, 0.9f, 1.05f, 1);
        h.addWindow(Side::Left, 0.6f, 1.1f, 0.9f, 1.1f), h.addWindow(Side::Left, 0.6f, 1.0f, 0.9f, 1.05f, 1);
        h.addWindow(Side::Right, -1.6f, 0.95f, 0.95f, 1.0f, 1);
        h.stairs = HouseStairs{.foot = 0.9f, .z = -2.42f};
        h.put(F::ChartTable, -2.1f, 0.2f);
        h.against(Side::Right, 0.5f, F::Hearth);
        h.put(F::HangingLamp, -1.9f, 0.9f), h.put(F::HangingLamp, 1.4f, 0.9f);
        h.put(F::HangingLamp, 0.0f, 0.8f, 0.0f, 0, 1);
        return h;
    }
    h.half = {5.4f, 3.9f}, h.storey = 2.75f, h.porch = 1.8f;
    h.addDoor(Side::Front, 0.0f, 1.4f);
    for (const float x : {-3.6f, -1.9f, 1.9f, 3.6f}) h.addWindow(Side::Front, x, 1.05f, 0.85f, 1.25f);
    for (const float x : {-3.6f, -1.8f, 0.0f, 1.8f, 3.6f}) h.addWindow(Side::Front, x, 1.0f, 0.85f, 1.2f, 1);
    for (const float z : {-1.2f, 1.6f}) h.addWindow(Side::Left, z, 1.1f, 0.9f, 1.2f), h.addWindow(Side::Left, z, 1.0f, 0.9f, 1.1f, 1);
    h.addWindow(Side::Right, 2.4f, 1.0f, 0.9f, 1.2f), h.addWindow(Side::Right, 2.4f, 1.0f, 0.9f, 1.1f, 1);
    h.addWindow(Side::Back, -3.2f, 1.2f, 0.95f, 1.1f);
    h.stairs = HouseStairs{.foot = 3.4f, .z = -3.2f};
    h.put(F::ChartTable, -3.1f, 0.3f);
    h.against(Side::Right, 0.4f, F::Hearth);
    h.put(F::HangingLamp, -3.0f, 1.0f), h.put(F::HangingLamp, 0.0f, 1.0f), h.put(F::HangingLamp, 3.0f, 1.0f);
    h.put(F::HangingLamp, -2.6f, 0.9f, 0.0f, 0, 1), h.put(F::HangingLamp, 2.6f, 0.9f, 0.0f, 0, 1);
    return h;
}

HouseType logs(HouseType h) {
    h.finish = WallFinish::Logs;
    h.wall = {0.36f, 0.215f, 0.115f}, h.trim = {0.20f, 0.115f, 0.06f}, h.door = {0.09f, 0.21f, 0.20f}, h.lining = {0.47f, 0.31f, 0.18f};
    h.roof = {RoofShape::GableX, RoofCover::Shingles, {0.36f, 0.135f, 0.075f}, 1.9f + 0.35f * static_cast<float>(h.storeys - 1), 0.5f};
    h.weathervane = h.shutters = h.flowerBoxes = h.bunting = true;
    return h;
}
HouseType stone(HouseType h) {
    h.finish = WallFinish::Stone;
    h.wall = {0.40f, 0.385f, 0.36f}, h.trim = {0.12f, 0.15f, 0.16f}, h.door = {0.34f, 0.07f, 0.05f}, h.lining = {0.55f, 0.48f, 0.37f};
    h.roof = {RoofShape::GableX, RoofCover::Slate, {0.145f, 0.165f, 0.195f}, 2.1f + 0.4f * static_cast<float>(h.storeys - 1), 0.35f};
    h.shutters = h.ivy = h.flowerBoxes = true;
    return h;
}
HouseType white(HouseType h) {
    h.finish = WallFinish::Plaster;
    h.wall = {0.80f, 0.77f, 0.70f}, h.trim = {0.32f, 0.20f, 0.11f}, h.door = {0.05f, 0.17f, 0.34f}, h.lining = {0.74f, 0.68f, 0.57f};
    h.roof = {RoofShape::Hip, RoofCover::Tiles, {0.50f, 0.175f, 0.085f}, 1.6f + 0.3f * static_cast<float>(h.storeys - 1), 0.55f};
    h.shutters = h.flowerBoxes = true;
    return h;
}
HouseType paper(HouseType h) {
    h.finish = WallFinish::Paper;
    h.wall = {0.70f, 0.64f, 0.53f}, h.trim = {0.105f, 0.060f, 0.036f}, h.door = {0.20f, 0.115f, 0.065f}, h.lining = {0.60f, 0.54f, 0.43f};
    h.paint = HousePaint::Japan;
    h.roof = {RoofShape::GableX, RoofCover::Kawara, {0.090f, 0.105f, 0.120f}, 1.9f + 0.2f * static_cast<float>(h.storeys - 1), 0.95f, 0.45f, true};
    h.engawa = h.tatami = true;
    h.noren = {0.045f, 0.075f, 0.155f};
    if (h.storeys > 1) h.skirt = 0.80f;
    return h;
}

} // namespace

HouseType stoneOffice() { return stone(shell("stone office", K::StoneOffice, 0)); }
HouseType whiteOffice() { return white(shell("whitewashed office", K::WhiteOffice, 0)); }
HouseType paperOffice() { return paper(shell("paper office", K::PaperOffice, 0)); }
HouseType timberLodge() { return logs(shell("timber lodge", K::TimberLodge, 1)); }
HouseType stoneHall() { return stone(shell("stone house", K::StoneHall, 1)); }
HouseType whiteVilla() { return white(shell("whitewashed villa", K::WhiteVilla, 1)); }
HouseType tiledHouse() { return paper(shell("tiled house", K::TiledHouse, 1)); }
HouseType greatLodge() {
    HouseType h = logs(shell("great lodge", K::GreatLodge, 2));
    h.dormers = {-2.8f, 0.0f, 2.8f};
    return h;
}
HouseType stoneManor() {
    HouseType h = stone(shell("stone manor", K::StoneManor, 2));
    h.dormers = {-2.8f, 2.8f};
    h.weathervane = true;
    return h;
}
HouseType grandVilla() {
    HouseType h = white(shell("grand villa", K::GrandVilla, 2));
    h.cupola = h.weathervane = true;
    return h;
}
HouseType tiledHall() { return paper(shell("tiled hall", K::TiledHall, 2)); }

} // namespace ocean
