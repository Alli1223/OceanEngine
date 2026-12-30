#include "engine/world/HouseType.hpp"

// The houses of the Japanese islands: dark timber, screens of paper, verandas and tiled roofs.
namespace ocean {

using K = PropKind;
using F = Furniture;

namespace {
constexpr float kTurned = 3.1415927f, kQuarter = 1.5707963f;

HouseType japanese(const char* id, PropKind outside, glm::vec2 half, int storeys = 1) {
    HouseType h;
    h.id = id;
    h.outside = outside;
    h.half = half;
    h.floor = 0.55f;
    h.storey = 2.55f;
    h.storeys = storeys;
    h.finish = WallFinish::Paper;
    h.wall = {0.70f, 0.64f, 0.53f};
    h.trim = {0.105f, 0.060f, 0.036f};
    h.lining = {0.60f, 0.54f, 0.43f};
    h.door = {0.20f, 0.115f, 0.065f};
    h.paint = HousePaint::Japan;
    h.roof = {RoofShape::GableX, RoofCover::Kawara, {0.090f, 0.105f, 0.120f}, 2.0f, 0.95f, 0.42f, true};
    h.engawa = h.tatami = true;
    return h;
}
constexpr glm::vec3 kIndigo{0.045f, 0.075f, 0.155f}, kPersimmon{0.46f, 0.115f, 0.040f}, kPine{0.050f, 0.115f, 0.075f}, kPlum{0.20f, 0.060f, 0.115f};
} // namespace

HouseType paperHouse() { // a family's, with a veranda to the garden
    HouseType h = japanese("paper house", K::PaperHouse, {3.9f, 3.0f});
    h.porch = 1.35f;
    h.addDoor(Side::Front, 0.9f, 1.15f);
    h.addWindow(Side::Front, -2.1f, 1.5f, 0.55f, 1.5f);
    h.addWindow(Side::Left, 1.35f, 1.2f, 0.55f, 1.5f);
    h.addWindow(Side::Right, 1.3f, 1.2f, 0.55f, 1.5f);
    h.addWindow(Side::Back, 1.6f, 1.2f, 0.95f, 1.1f);

    h.against(Side::Back, -2.75f, F::Futon, 0);
    h.put(F::Andon, -1.65f, -2.45f);
    h.against(Side::Back, -0.55f, F::Tansu);
    h.against(Side::Right, -1.1f, F::Counter, 1);
    h.put(F::Irori, 1.1f, -0.1f);
    h.put(F::TeaTable, -2.0f, 1.35f, 0.0f, 2);
    h.put(F::Stool, -2.85f, 1.4f, 0.0f, 1);
    h.put(F::Stool, -1.15f, 1.4f, 0.0f, 1);
    h.against(Side::Left, -0.1f, F::HangingScroll, 0);
    h.put(F::Bonsai, 3.4f, 2.6f);
    h.put(F::Cat, 2.0f, 0.35f, 1.2f, 0);
    h.put(F::HangingLamp, -0.6f, 0.9f, 0.0f, 1);
    return h;
}

HouseType machiya() { // narrow, in two storeys
    HouseType h = japanese("townhouse of paper", K::Machiya, {3.1f, 3.1f}, 2);
    h.roof.rise = 1.8f;
    h.skirt = 0.80f;
    h.addDoor(Side::Front, 0.0f, 1.1f);
    for (const float x : {-1.85f, 1.85f}) h.addWindow(Side::Front, x, 1.3f, 0.55f, 1.5f);
    for (const float x : {-1.35f, 1.35f}) h.addWindow(Side::Front, x, 1.5f, 0.55f, 1.5f, 1);
    h.addWindow(Side::Left, 1.6f, 1.1f, 0.55f, 1.5f);
    h.addWindow(Side::Left, -0.2f, 1.1f, 0.55f, 1.5f, 1);
    h.addWindow(Side::Right, 0.1f, 1.1f, 0.95f, 1.1f, 1);
    h.stairs = HouseStairs{.foot = 0.6f, .z = -2.42f};

    h.against(Side::Right, -0.75f, F::Counter, 1);
    h.put(F::TeaTable, 1.85f, 1.6f, 0.0f, 2);
    h.put(F::Stool, 1.15f, 1.75f, 0.0f, 2);
    h.put(F::Stool, 2.55f, 1.75f, 0.0f, 2);
    h.put(F::Irori, -0.9f, 0.5f);
    h.against(Side::Left, -0.35f, F::Tansu);
    h.against(Side::Left, -1.30f, F::Bonsai);
    h.put(F::Cat, -1.8f, 0.9f, 2.2f, 1);
    h.put(F::HangingLamp, 0.6f, 0.9f, 0.0f, 1);

    h.against(Side::Right, 1.65f, F::Futon, 1, 1);
    h.against(Side::Left, 1.65f, F::Futon, 3, 1);
    h.put(F::Andon, 0.0f, 2.6f, 0.0f, 0, 1);
    h.against(Side::Back, 1.9f, F::Tansu, 0, 1);
    h.against(Side::Right, -1.3f, F::HangingScroll, 1, 1);
    h.put(F::HangingLamp, 0.0f, -0.2f, 0.0f, 1, 1);
    return h;
}

HouseType ryokan() { // an inn, with mats for everybody upstairs
    HouseType h = japanese("ryokan", K::Ryokan, {5.0f, 3.8f}, 2);
    h.use = HouseUse::Inn;
    h.storey = 2.65f;
    h.roof.rise = 2.3f, h.roof.overhang = 1.1f, h.roof.curve = 0.55f;
    h.porch = 1.5f;
    h.skirt = 0.85f;
    h.noren = kPersimmon;
    h.sign = HouseSign::Mug;
    h.addDoor(Side::Front, 0.0f, 1.4f);
    for (const float x : {-3.1f, 3.1f}) h.addWindow(Side::Front, x, 1.7f, 0.55f, 1.5f);
    for (const float x : {-3.0f, 0.0f, 3.0f}) h.addWindow(Side::Front, x, 1.6f, 0.55f, 1.5f, 1);
    h.addWindow(Side::Left, 1.2f, 1.4f, 0.55f, 1.5f);
    h.addWindow(Side::Right, 1.2f, 1.4f, 0.55f, 1.5f);
    for (const Side s : {Side::Left, Side::Right}) h.addWindow(s, -1.6f, 1.2f, 0.75f, 1.3f, 1);
    h.addWindow(Side::Back, -2.6f, 1.4f, 0.75f, 1.3f, 1);
    h.stairs = HouseStairs{.foot = 3.5f, .z = -3.1f};

    h.put(F::BarCounter, -2.6f, -1.75f);
    h.against(Side::Back, -2.6f, F::KegRack);
    for (const float x : {-3.6f, -2.8f, -2.0f}) h.put(F::Stool, x, -1.1f, 0.0f, 1);
    h.put(F::MessTable, -3.0f, 1.3f);
    h.put(F::Bench, -3.0f, 2.0f, kTurned);
    h.put(F::Bench, -3.0f, 0.6f);
    h.put(F::Irori, 0.2f, 0.6f);
    h.put(F::TeaTable, 3.0f, 2.3f, 0.0f, 2);
    h.put(F::Stool, 2.2f, 2.4f, 0.0f, 2);
    h.put(F::Stool, 3.8f, 2.4f, 0.0f, 2);
    h.put(F::TeaTable, 3.0f, 0.2f, 0.0f, 2);
    h.put(F::Stool, 2.2f, 0.3f, 0.0f, 1);
    h.put(F::Stool, 3.8f, 0.3f, 0.0f, 1);
    h.against(Side::Right, -1.3f, F::HangingScroll, 1);
    h.put(F::Bonsai, 4.5f, -2.0f, -kQuarter);
    h.put(F::Cat, 1.1f, 1.0f, 0.6f, 2);
    h.put(F::HangingLamp, -2.8f, 0.4f, 0.0f, 1);
    h.put(F::HangingLamp, 2.6f, 1.2f, 0.0f, 1);

    for (const Side s : {Side::Left, Side::Right}) h.against(s, 2.3f, F::Futon, s == Side::Left ? 0 : 2, 1), h.against(s, 0.2f, F::Futon, s == Side::Left ? 3 : 1, 1);
    for (const float x : {-4.6f, 4.6f}) h.put(F::Andon, x, 1.25f, 0.0f, 0, 1);
    h.against(Side::Back, -0.9f, F::Tansu, 0, 1);
    h.put(F::FoldingScreen, 0.0f, 0.9f, 0.0f, 0, 1);
    h.put(F::HangingLamp, 0.0f, 2.2f, 0.0f, 1, 1);
    h.put(F::HangingLamp, -1.8f, -1.6f, 0.0f, 1, 1);
    return h;
}

HouseType silkHouse() {
    HouseType h = japanese("silk weaver's house", K::SilkHouse, {3.6f, 3.0f});
    h.use = HouseUse::Workshop;
    h.porch = 1.2f;
    h.noren = kPlum;
    h.sign = HouseSign::Spool;
    h.addDoor(Side::Front, 0.8f, 1.15f);
    h.addWindow(Side::Front, -1.9f, 1.6f, 0.55f, 1.5f);
    h.addWindow(Side::Left, 1.4f, 1.1f, 0.55f, 1.5f);
    h.addWindow(Side::Right, 1.6f, 1.1f, 0.55f, 1.5f);

    h.put(F::Loom, -2.35f, -0.35f, kQuarter);
    h.against(Side::Back, -2.2f, F::SeaChest, 0);
    h.against(Side::Back, 0.35f, F::Futon, 4);
    h.put(F::Andon, 1.4f, -2.4f);
    h.against(Side::Back, 2.6f, F::Tansu);
    h.against(Side::Right, 0.0f, F::HangingScroll, 0);
    h.put(F::Irori, 1.7f, -0.2f);
    h.put(F::TeaTable, -1.8f, 2.05f, 0.0f, 2);
    h.put(F::Stool, -2.65f, 2.1f, 0.0f, 1);
    h.put(F::Stool, -0.95f, 2.1f, 0.0f, 1);
    h.put(F::Cat, 0.3f, 1.0f, 1.2f, 0);
    h.put(F::HangingLamp, -0.6f, 0.4f, 0.0f, 1);
    return h;
}

HouseType scrollShop() {
    HouseType h = japanese("scroll shop", K::ScrollShop, {3.1f, 3.1f}, 2);
    h.use = HouseUse::Shop;
    h.roof.rise = 1.8f;
    h.skirt = 0.80f;
    h.noren = kPine;
    h.sign = HouseSign::Book;
    h.addDoor(Side::Front, 0.0f, 1.1f);
    for (const float x : {-1.85f, 1.85f}) h.addWindow(Side::Front, x, 1.4f, 0.75f, 1.3f);
    for (const float x : {-1.35f, 1.35f}) h.addWindow(Side::Front, x, 1.5f, 0.55f, 1.5f, 1);
    h.addWindow(Side::Left, -0.3f, 0.9f, 0.95f, 1.1f, 1);
    h.stairs = HouseStairs{.foot = 0.6f, .z = -2.42f};

    h.put(F::BarCounter, 1.75f, 0.1f, -kQuarter, 1);
    h.against(Side::Right, 0.1f, F::WallShelf, 2);
    h.against(Side::Right, -1.2f, F::WallShelf, 2);
    h.against(Side::Left, -0.95f, F::Bookshelf);
    h.against(Side::Left, 0.45f, F::Bookshelf);
    h.against(Side::Left, 1.9f, F::HangingScroll, 0);
    h.against(Side::Left, 1.9f, F::Bonsai);
    h.put(F::Cat, -0.9f, 0.1f, 2.0f, 2);
    h.put(F::HangingLamp, -0.6f, 0.5f, 0.0f, 1);
    h.put(F::HangingLamp, 1.6f, 0.9f, 0.0f, 1);

    h.against(Side::Right, 1.65f, F::Futon, 0, 1);
    h.put(F::Andon, 2.6f, 0.4f, 0.0f, 0, 1);
    h.against(Side::Right, -0.7f, F::Bookshelf, 0, 1);
    h.against(Side::Left, 1.6f, F::Desk, 0, 1);
    h.put(F::Stool, -1.85f, 1.6f, 0.0f, 1, 1);
    h.against(Side::Back, 2.1f, F::HangingScroll, 1, 1);
    h.put(F::HangingLamp, 0.0f, 0.4f, 0.0f, 1, 1);
    return h;
}

HouseType merchantHouse() {
    HouseType h = japanese("merchant's house", K::MerchantHouse, {3.6f, 3.2f}, 2);
    h.use = HouseUse::Shop;
    h.roof.rise = 1.9f;
    h.skirt = 0.90f;
    h.noren = kIndigo;
    h.sign = HouseSign::Anchor;
    h.addDoor(Side::Front, -0.2f, 1.3f);
    h.addWindow(Side::Front, -2.35f, 1.6f, 0.75f, 1.3f);
    h.addWindow(Side::Front, 2.1f, 1.6f, 0.75f, 1.3f);
    for (const float x : {-1.7f, 1.7f}) h.addWindow(Side::Front, x, 1.7f, 0.55f, 1.5f, 1);
    h.addWindow(Side::Left, -0.3f, 1.1f, 0.95f, 1.1f, 1);
    h.addWindow(Side::Right, 0.0f, 1.1f, 0.95f, 1.1f, 1);
    h.stairs = HouseStairs{.foot = 1.0f, .z = -2.52f};

    h.put(F::BarCounter, 2.2f, 0.0f, -kQuarter, 1);
    h.against(Side::Right, 0.8f, F::WallShelf, 0);
    h.against(Side::Right, -0.7f, F::WallShelf, 1);
    h.put(F::Sacks, -2.95f, -1.45f, kQuarter);
    h.put(F::Apples, -3.05f, -0.55f);
    h.put(F::Barrel, -3.05f, 0.20f);
    h.put(F::Crate, -3.0f, 1.0f, 0.1f);
    h.put(F::Apples, 3.0f, 2.6f, 0.0f, 1);
    h.put(F::Cat, 0.6f, 0.6f, 0.4f, 1);
    h.put(F::HangingLamp, -1.2f, 0.4f, 0.0f, 1);
    h.put(F::HangingLamp, 1.8f, 1.0f, 0.0f, 1);

    h.against(Side::Right, 1.75f, F::Futon, 1, 1);
    h.against(Side::Left, 1.75f, F::Futon, 0, 1);
    h.put(F::Andon, 0.0f, 2.7f, 0.0f, 0, 1);
    h.against(Side::Back, 2.4f, F::Tansu, 0, 1);
    h.put(F::TeaTable, 0.2f, 0.2f, 0.0f, 2, 1);
    h.put(F::Stool, 1.0f, 0.2f, 0.0f, 2, 1);
    h.put(F::HangingLamp, 0.0f, 0.4f, 0.0f, 1, 1);
    return h;
}

HouseType hairHouse() {
    HouseType h = japanese("hairdresser's", K::HairHouse, {3.4f, 2.9f});
    h.use = HouseUse::Shop;
    h.porch = 1.2f;
    h.noren = kIndigo;
    h.sign = HouseSign::Pole;
    h.addDoor(Side::Front, 0.0f, 1.2f);
    for (const float x : {-2.1f, 2.1f}) h.addWindow(Side::Front, x, 1.4f, 0.55f, 1.5f);
    h.addWindow(Side::Left, 0.9f, 1.1f, 0.75f, 1.3f);

    h.against(Side::Right, 0.6f, F::BarberMirror);
    h.put(F::BarberChair, 1.92f, 0.6f, kQuarter);
    h.against(Side::Right, -0.85f, F::WallShelf, 1);
    h.against(Side::Right, -0.85f, F::TowelRack);
    h.against(Side::Left, 0.9f, F::Bench);
    h.against(Side::Right, 1.85f, F::Bonsai);
    h.put(F::Cat, -0.8f, 0.2f, 1.0f, 0);
    h.put(F::HangingLamp, 1.2f, 0.6f, 0.0f, 1);
    h.against(Side::Back, -2.2f, F::Futon, 2);
    h.put(F::Andon, -1.1f, -2.35f);
    h.against(Side::Back, 0.0f, F::Tansu);
    h.against(Side::Back, 1.3f, F::HangingScroll, 1);
    h.put(F::HangingLamp, -1.1f, -0.4f, 0.0f, 1);
    return h;
}

HouseType teaHouse() {
    HouseType h = japanese("tea house", K::TeaHouse, {4.1f, 3.0f});
    h.use = HouseUse::Inn;
    h.roof.rise = 2.1f, h.roof.overhang = 1.05f, h.roof.curve = 0.50f;
    h.porch = 1.7f;
    h.noren = kPine;
    h.addDoor(Side::Front, 0.0f, 1.3f);
    for (const float x : {-2.5f, 2.5f}) h.addWindow(Side::Front, x, 1.7f, 0.55f, 1.5f);
    h.addWindow(Side::Left, 0.1f, 1.8f, 0.55f, 1.5f);
    h.addWindow(Side::Right, 1.3f, 1.4f, 0.55f, 1.5f);
    h.addWindow(Side::Back, 1.0f, 1.2f, 0.95f, 1.1f);

    h.put(F::Irori, 0.6f, -0.6f);
    h.against(Side::Back, 2.7f, F::Counter, 1);
    h.put(F::TeaTable, -2.4f, 1.3f, 0.0f, 2);
    h.put(F::Stool, -3.25f, 1.3f, 0.0f, 1);
    h.put(F::Stool, -1.55f, 1.3f, 0.0f, 1);
    h.put(F::TeaTable, -2.4f, -1.1f, 0.0f, 2);
    h.put(F::Stool, -3.25f, -1.1f, 0.0f, 2);
    h.put(F::Stool, -1.55f, -1.1f, 0.0f, 2);
    h.put(F::TeaTable, 2.4f, 1.3f, 0.0f, 2);
    h.put(F::Stool, 1.55f, 1.4f, 0.0f, 1);
    h.put(F::Stool, 3.25f, 1.4f, 0.0f, 1);
    h.against(Side::Back, -0.6f, F::HangingScroll, 1);
    h.against(Side::Back, -1.9f, F::HangingScroll, 0);
    h.put(F::Bonsai, -3.55f, -2.5f);
    h.put(F::Cat, 1.5f, -0.3f, 0.4f, 1);
    h.put(F::HangingLamp, -2.4f, 0.1f, 0.0f, 1);
    h.put(F::HangingLamp, 1.8f, 0.4f, 0.0f, 1);
    return h;
}

HouseType minka() { // a farmhouse under a steep roof of thatch
    HouseType h = japanese("thatched farmhouse", K::Minka, {3.9f, 3.0f});
    h.wall = {0.60f, 0.50f, 0.36f};
    h.roof = {RoofShape::GableX, RoofCover::Thatch, {0.40f, 0.31f, 0.17f}, 3.6f, 0.80f};
    h.porch = 1.35f;
    h.addDoor(Side::Front, -0.9f, 1.15f);
    h.addWindow(Side::Front, 2.1f, 1.5f, 0.55f, 1.5f);
    h.addWindow(Side::Left, 1.35f, 1.2f, 0.55f, 1.5f);
    h.addWindow(Side::Right, 1.35f, 1.2f, 0.55f, 1.5f);
    h.addWindow(Side::Back, -0.6f, 1.1f, 0.95f, 1.1f);

    h.put(F::Irori, 0.0f, 0.1f);
    h.against(Side::Back, 2.8f, F::Futon, 3);
    h.put(F::Andon, 1.7f, -2.45f);
    h.against(Side::Back, 0.8f, F::Tansu);
    h.against(Side::Left, -1.0f, F::Counter, 0);
    h.put(F::Sacks, -2.0f, -2.45f);
    h.put(F::TeaTable, 2.1f, 1.4f, 0.0f, 2);
    h.put(F::Stool, 1.25f, 1.45f, 0.0f, 2);
    h.put(F::Stool, 2.95f, 1.45f, 0.0f, 2);
    h.put(F::Barrel, -3.35f, 2.45f);
    h.put(F::Cat, 0.9f, 0.5f, 2.0f, 0);
    h.against(Side::Right, -0.1f, F::HangingScroll, 1);
    h.put(F::HangingLamp, 0.6f, 1.0f, 0.0f, 1);
    return h;
}

} // namespace ocean
