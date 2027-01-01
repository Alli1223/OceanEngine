#include "engine/boats/types/RoyalClipperLayout.hpp"

#include <algorithm>

// How the Royal Clipper is furnished, room by room.
namespace ocean::royal_clipper_layout {

namespace {

using F = Furniture;
constexpr float kPort = -1.5707963f, kStarboard = 1.5707963f, kBack = 3.1415927f; // facing away from that side's wall

struct Rooms {
    const HullShape& hull;
    std::vector<Furnishing> list;
    float deck = 0.0f;

    void put(F kind, float x, float z, float yaw = 0.0f, int variant = 0, float up = 0.0f) { list.push_back({kind, {x, deck + up, z}, yaw, variant}); }
    void both(F kind, float x, float z, float yaw = 0.0f, int variant = 0, float up = 0.0f) {
        put(kind, x, z, yaw, variant, up);
        put(kind, -x, z, yaw == kPort ? kStarboard : yaw == kStarboard ? kPort : yaw, variant, up);
    }
    void picture(float x, float z, float yaw, int variant, F kind = F::Painting) { put(kind, x, z, yaw, variant, 1.45f); }

    // So far from the lining of her side, where she is narrowest between the two ends of it
    float in(float z, float half, float off) const { return std::min(hull.halfWidth(z - half, deck), hull.halfWidth(z + half, deck)) - 0.24f - off; }
    void side(float way, F kind, float z, int variant = 0) { // with its back against her side
        const glm::vec3 size = furnitureSize(kind);
        put(kind, way * in(z, size.x, size.z), z, way > 0.0f ? kPort : kStarboard, variant);
    }
    void along(float way, F kind, float z, int variant = 0) { // lengthwise beside it
        const glm::vec3 size = furnitureSize(kind);
        put(kind, way * in(z, size.z, size.x), z, 0.0f, variant);
    }
    void sides(F kind, float z, int variant = 0) { side(1.0f, kind, z, variant), side(-1.0f, kind, z, variant); }
    void corner(float z, int table = 0) { // a sofa under the ports, a table and somebody opposite, on both sides
        sides(F::Sofa, z);
        both(F::TeaTable, in(z, 1.05f, 1.50f), z, 0.0f, table);
        both(F::ArmChair, in(z, 1.05f, 2.42f), z, kStarboard);
    }

    void suite() {
        deck = kSalon;
        side(1.0f, F::FourPoster, -41.0f);
        side(1.0f, F::NightStand, -39.7f);
        put(F::ChartTable, 2.3f, -43.3f, kBack);
        put(F::Desk, 0.0f, -44.6f);
        put(F::Chair, 0.0f, -45.45f);
        put(F::Globe, -1.75f, -45.6f);
        both(F::Plant, 2.3f, -46.7f, 0.0f, 2);
        along(-1.0f, F::CopperTub, -41.0f);
        put(F::FoldingScreen, -3.4f, -42.5f);
        put(F::MarbleBasin, -3.3f, -38.40f, kBack);
        put(F::HighTankToilet, -4.7f, -38.50f, kBack);
        put(F::TallClock, 1.05f, -38.27f, kBack);
        put(F::Bookshelf, 2.15f, -38.27f, kBack);
        put(F::Wardrobe, 3.50f, -38.40f, kBack);
        put(F::Rug, 0.0f, -41.4f, kPort, 4);
        picture(-1.5f, kSuite - 0.10f, kBack, 1);
    }

    void pianoBar() {
        deck = kSalon;
        put(F::Rug, 0.0f, -31.6f, kPort, 4);
        put(F::Piano, 0.0f, -31.4f, kBack);
        put(F::Stool, 0.0f, -32.35f);
        for (const float z : {-35.4f, -32.0f, -23.6f, -20.4f}) corner(z, z < -33.0f || z > -21.0f ? 0 : 1);
        for (const float z : {-28.6f, -27.2f}) sides(F::Dresser, z); // a bar on either side of the stairs
        for (const float z : {-28.8f, -27.0f}) both(F::Counter, in(z, 0.9f, 1.65f), z, kStarboard, z < -28.0f ? 0 : 1);
        for (const float z : {-29.1f, -27.9f, -26.7f}) both(F::Stool, in(-27.9f, 1.2f, 2.35f), z);
        for (const float z : {-33.7f, -22.0f}) sides(F::FloorLamp, z);
        sides(F::Plant, -37.3f), sides(F::Plant, -18.8f, 2);
        put(F::Gramophone, 3.4f, -37.6f);
        put(F::Globe, -3.4f, -37.6f);
        put(F::Cat, 1.3f, -33.4f, 0.8f, 0);
        for (const float way : {1.0f, -1.0f}) picture(way * 2.0f, kSuite + 0.10f, 0.0f, way > 0.0f ? 0 : 1);
        // Galleries round the atrium
        for (const float z : {-13.6f, -8.4f}) sides(F::Sofa, z);
        for (const float z : {-15.7f, -11.0f, -5.6f}) sides(F::Plant, z, z == -11.0f ? 2 : 0);
    }

    void library() {
        deck = kSalon;
        both(F::Bench, kLibraryWall - 0.30f, -3.4f, kPort);
        both(F::Plant, 2.8f, 2.6f, 0.0f, 2);
        for (const float x : {4.10f, 5.50f}) put(F::Bookshelf, x, kHall + 0.30f), put(F::Bookshelf, x, kDeluxe - 0.30f, kBack);
        put(F::Desk, in(-1.6f, 0.9f, 0.45f), -1.6f, kStarboard);
        put(F::Chair, in(-1.6f, 0.9f, 1.25f), -1.6f, kStarboard);
        side(1.0f, F::Globe, 0.0f);
        put(F::ArmChair, 5.6f, 1.3f, kPort);
        put(F::FloorLamp, 5.9f, 2.2f);
        put(F::Rug, 4.7f, 0.9f, 0.0f, 0);
        // Card room
        put(F::ChessTable, -5.2f, -3.4f);
        put(F::Chair, -4.4f, -3.4f, kPort), put(F::Chair, -6.0f, -3.4f, kStarboard);
        side(-1.0f, F::PotBellyStove, -1.2f);
        put(F::TeaTable, -5.2f, 1.0f, 0.0f, 1);
        put(F::Stool, -4.4f, 1.0f), put(F::Stool, -6.0f, 1.0f), put(F::Stool, -5.2f, 0.2f);
        put(F::Bookshelf, -5.5f, kDeluxe - 0.30f, kBack);
        put(F::Gramophone, -4.2f, kDeluxe - 0.42f, kBack);
        picture(-4.6f, kHall + 0.10f, 0.0f, 1);
    }

    void deluxeCabins() {
        deck = kSalon;
        for (size_t i = 0; i + 1 < kDeluxeCabins.size(); ++i) {
            const float aft = kDeluxeCabins[i], fore = kDeluxeCabins[i + 1];
            for (const float way : {1.0f, -1.0f}) {
                put(F::FourPoster, way * 4.85f, aft + 1.26f);
                put(F::NightStand, way * 3.55f, aft + 0.33f);
                put(F::HighTankToilet, way * 2.95f, fore - 0.50f, kBack);
                put(F::MarbleBasin, way * 4.05f, fore - 0.40f, kBack);
                put(F::Wardrobe, way * in(fore - 0.4f, 0.28f, 0.60f), fore - 0.40f, kBack);
                put(F::Rug, way * 3.9f, aft + 3.1f, 0.0f, 3);
                if ((i % 2 == 0) == (way > 0.0f)) along(way, F::CopperTub, aft + 3.95f);
                else side(way, F::Sofa, aft + 3.75f);
                picture(way * 4.85f, aft + 0.10f, 0.0f, static_cast<int>(i % 2));
            }
        }
    }

    void observation() {
        deck = kSalon;
        for (const float z : {29.6f, 32.4f, 35.2f}) corner(z);
        put(F::Aquarium, 2.2f, kObservation + 0.36f);
        put(F::Aquarium, -2.2f, kObservation + 0.36f);
        sides(F::Plant, 27.6f);
        put(F::Rug, 0.0f, 36.4f, 0.0f, 4);
        put(F::ChartStand, 0.0f, 38.3f, kBack);
        put(F::Bookshelf, 0.0f, kSalonFore - 0.30f, kBack);
        both(F::Plant, 1.4f, kSalonFore - 0.5f, 0.0f, 2);
        sides(F::FloorLamp, 37.4f);
    }

    void crew() {
        deck = kCabin;
        int n = 0;
        for (const float z : {-38.4f, -36.0f, -33.6f, -31.2f}) sides(F::Bunk, z, n++);
        both(F::MessTable, 2.4f, -32.3f, kPort);
        both(F::Bench, 1.58f, -32.3f, kPort);
        both(F::Bench, 3.22f, -32.3f, kPort);
        put(F::PotBellyStove, 0.0f, kCabinAft + 0.55f);
        both(F::SeaChest, 1.3f, kCabinAft + 0.45f, 0.0f, 1);
        both(F::SeaChest, 2.2f, -28.45f, kBack, 0);
        both(F::HighTankToilet, 3.3f, -28.52f, kBack);
        both(F::WashStand, 4.4f, -28.36f, kBack, 1);
        put(F::Cat, 1.2f, -35.2f, 1.9f, 2);
    }

    void cabins(std::span<const float> at) {
        deck = kCabin;
        for (size_t i = 0; i + 1 < at.size(); ++i) {
            const float aft = at[i], fore = at[i + 1];
            for (const float way : {1.0f, -1.0f}) {
                const size_t which = 2 * i + (way > 0.0f ? 0 : 1);
                put(which % 2 ? F::CaptainBed : F::Bed, way * 4.45f, aft + 1.24f, 0.0f, which % 2 ? 0 : 1);
                put(F::NightStand, way * 3.25f, aft + 0.33f);
                put(F::HighTankToilet, way * 2.75f, fore - 0.50f, kBack);
                put(F::WashStand, way * 3.60f, fore - 0.35f, kBack, static_cast<int>(which / 2 % 2));
                put(F::Wardrobe, way * 4.70f, fore - 0.40f, kBack);
                if (which % 4 < 2) side(way, F::ArmChair, aft + 3.3f);
                else side(way, F::SeaChest, aft + 3.3f, 1);
                put(F::Rug, way * 3.8f, aft + 2.9f, 0.0f, 3);
                picture(way * 4.45f, aft + 0.10f, 0.0f, static_cast<int>(which / 2 % 2));
            }
        }
    }

    void atrium() {
        deck = kCabin;
        for (const float z : {-14.4f, -11.6f}) sides(F::Sofa, z);
        for (const float z : {-16.4f, -9.9f}) sides(F::Plant, z, z < -12.0f ? 2 : 0);
        put(F::Desk, 4.0f, -6.7f, kBack); // the purser's
        put(F::Chair, 4.0f, -5.85f, kBack);
        put(F::TallClock, -3.0f, kHall - 0.30f, kBack);
        put(F::LinenShelf, -4.3f, kHall - 0.32f, kBack);
        side(-1.0f, F::Sofa, -7.4f);
    }

    void bosun() {
        deck = kCabin;
        for (const float z : {25.0f, 25.8f, 26.6f}) sides(F::Barrel, z);
        for (const float z : {27.7f, 28.6f}) sides(F::Crate, z, z > 28.0f);
        for (const float z : {29.8f, 30.9f}) sides(F::Sacks, z);
        both(F::WallNet, 2.3f, kBosun + 0.09f, 0.0f, 0, 1.25f);
        both(F::Hammock, 1.6f, 36.4f);
        both(F::SeaChest, 1.1f, kCabinFore - 0.45f, kBack, 1);
        sides(F::Crate, 34.4f, 1);
    }

    void stores() {
        deck = kLower;
        put(F::Treasure, 0.0f, kLowerAft + 0.85f);
        sides(F::FoodShelf, -32.8f); // what she lives on
        sides(F::WoodRack, -31.1f);
        for (const float z : {-29.6f, -28.7f}) sides(F::Crate, z, z > -29.0f);
        sides(F::Sacks, -27.7f);
        both(F::IceBox, 2.0f, kGalley - 0.46f, kBack);
        put(F::Apples, 1.15f, kGalley - 0.46f, 0.0f, 0);
        put(F::Apples, -1.15f, kGalley - 0.46f, 0.0f, 1);
    }

    void galley() {
        deck = kLower;
        side(1.0f, F::Range, -24.3f);
        side(1.0f, F::Range, -22.2f);
        side(1.0f, F::Counter, -20.1f, 0);
        side(-1.0f, F::FarmSink, -24.6f);
        side(-1.0f, F::Counter, -22.8f, 1);
        side(-1.0f, F::Dresser, -21.1f);
        put(F::ButcherBlock, 0.0f, -22.6f, kPort);
        put(F::CoffeePot, 0.0f, -22.3f, kStarboard, 0, 0.92f);
        put(F::FishChest, 0.45f, kDining - 0.43f, kBack);
        put(F::IceBox, -0.65f, kDining - 0.46f, kBack);
        both(F::Sacks, 3.1f, kDining - 0.45f, kBack);
        put(F::Cat, -1.3f, -18.3f, 2.4f, 1);
        for (const float way : {1.0f, -1.0f}) picture(way * 2.2f, kGalley + 0.10f, 0.0f, 0, F::SpiceRack);
    }

    void diningRoom() {
        deck = kLower;
        for (const float z : {-13.9f, -10.9f, -7.9f, -4.9f}) {
            both(F::MessTable, 2.9f, z, kPort);
            both(F::Bench, 2.08f, z, kPort);
            both(F::Bench, 3.72f, z, kStarboard);
        }
        for (const float z : {-10.6f, -5.6f}) put(F::Rug, 0.0f, z, kPort, 4);
        both(F::Dresser, 3.15f, kNemo - 0.36f, kBack);
        both(F::Plant, 0.75f, kNemo - 0.42f, 0.0f, 0);
        both(F::Plant, 2.9f, kDining + 0.42f, 0.0f, 2);
    }

    void nemo() { // down here the ports look out under the water
        deck = kLower;
        put(F::Aquarium, 0.0f, kNemo + 0.37f);
        for (const float z : {1.4f, 4.6f, 7.8f}) sides(F::Sofa, z), both(F::TeaTable, in(z, 1.05f, 1.45f), z, 0.0f, z == 4.6f);
        put(F::Rug, 0.0f, 2.6f, 0.0f, 4);
        put(F::ChessTable, 0.0f, 6.0f);
        put(F::Chair, 0.0f, 6.85f, kBack), put(F::Chair, 0.0f, 5.15f);
        both(F::FoldingScreen, 3.05f, 9.5f);
        for (const float way : {1.0f, -1.0f}) along(way, F::CopperTub, 11.0f);
        sides(F::LinenShelf, 12.8f);
        sides(F::TowelRack, 13.9f);
        both(F::Rug, 2.3f, 11.0f, 0.0f, 2);
        both(F::Bookshelf, 2.5f, kHold - 0.30f, kBack);
        both(F::Plant, 3.55f, kHold - 0.45f);
        put(F::Cat, -1.0f, 2.2f, 1.2f, 2);
    }

    void hold() {
        deck = kLower;
        for (const float z : {18.0f, 18.9f, 19.8f}) sides(F::Crate, z, z > 19.0f), both(F::Crate, in(z, 0.36f, 1.15f), z, -0.06f, z < 18.5f);
        for (const float z : {18.45f, 19.35f}) both(F::Crate, in(z, 0.36f, 0.76f), z, 0.1f, 1, 0.72f);
        for (const float z : {21.2f, 22.0f, 22.8f, 23.6f}) sides(F::Barrel, z);
        for (const float z : {25.0f, 26.1f, 27.2f}) sides(F::Sacks, z);
        for (const float z : {28.7f, 29.6f}) sides(F::Crate, z);
        both(F::SeaChest, 1.3f, kLowerFore - 0.45f, kBack, 0);
    }

    void onDeck() {
        deck = kSunDeck;
        put(F::FishingStep, 0.25f, -46.95f);
        put(F::RodRack, 1.95f, -47.2f);
        for (const float z : {-12.8f, -9.2f}) both(F::Bench, 4.3f, z, kPort); // beside the main pool
        for (const float z : {-34.9f, 23.4f}) both(F::Plant, 1.5f, z, 0.0f, 2);
        both(F::Counter, 0.95f, 6.0f, kStarboard, 0);
        for (const float z : {5.4f, 6.6f}) both(F::Stool, 1.65f, z);
        put(F::IceBox, 0.0f, 7.9f, kBack);
        both(F::SeaChest, 2.6f, 42.2f, kPort, 0);
    }
};

} // namespace

std::vector<Furnishing> furnishings(const HullShape& hull) {
    Rooms r{hull, {}};
    r.suite(), r.pianoBar(), r.library(), r.deluxeCabins(), r.observation();
    r.crew(), r.cabins(kAftCabins), r.cabins(kForeCabins), r.atrium(), r.bosun();
    r.stores(), r.galley(), r.diningRoom(), r.nemo(), r.hold(), r.onDeck();
    return r.list;
}

} // namespace ocean::royal_clipper_layout
