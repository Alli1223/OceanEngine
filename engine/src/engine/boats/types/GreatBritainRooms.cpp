#include "engine/boats/types/GreatBritainLayout.hpp"

// How the SS Great Britain is furnished, room by room.
namespace ocean::great_britain_layout {

namespace {

using F = Furniture;
constexpr float kPort = -1.5707963f, kStarboard = 1.5707963f, kBack = 3.1415927f; // facing away from that side's wall

struct Rooms {
    std::vector<Furnishing> list;
    float deck = 0.0f;

    void put(F kind, float x, float z, float yaw = 0.0f, int variant = 0, float up = 0.0f) { list.push_back({kind, {x, deck + up, z}, yaw, variant}); }
    // The same on both sides. Against the ship's side: yaw = kPort
    void both(F kind, float x, float z, float yaw = 0.0f, int variant = 0, float up = 0.0f) {
        put(kind, x, z, yaw, variant, up);
        put(kind, -x, z, yaw == kPort ? kStarboard : yaw == kStarboard ? kPort : yaw, variant, up);
    }
    void picture(float x, float z, float yaw, int variant, F kind = F::Painting) { put(kind, x, z, yaw, variant, 1.45f); }

    void captain() {
        deck = kProm;
        put(F::FourPoster, 3.45f, -42.4f, kPort);
        put(F::NightStand, 4.85f, -40.9f, kPort);
        put(F::SeaChest, 3.75f, -44.6f, kPort, 1);
        put(F::Desk, 0.0f, -44.4f);
        put(F::Chair, 0.0f, -45.25f);
        put(F::Globe, -1.75f, -45.6f);
        put(F::ChartTable, 2.3f, -39.3f, kBack);
        put(F::Bookshelf, -1.75f, -38.3f, kBack);
        put(F::Bookshelf, -3.15f, -38.3f, kBack);
        put(F::Sofa, -4.45f, -41.6f, kStarboard);
        put(F::TeaTable, -3.35f, -41.6f);
        put(F::ArmChair, -3.35f, -43.0f);
        put(F::FloorLamp, -4.9f, -39.8f);
        put(F::Rug, 0.0f, -41.4f, kPort, 4);
        put(F::Rug, 0.0f, -45.4f, 0.0f, 3);
        put(F::Plant, -2.5f, -46.6f, 0.0f, 0);
        put(F::Plant, 2.5f, -46.6f, 0.0f, 2);
        put(F::TallClock, 1.05f, -38.27f, kBack);
        put(F::Cat, 0.7f, -41.0f, 0.6f, 0);
        picture(-4.6f, kCaptain - 0.10f, kBack, 0, F::WallChart);
    }

    void promenadeSaloon() {
        deck = kProm;
        put(F::Sofa, 0.0f, -34.10f);
        put(F::Sofa, 0.0f, -35.90f, kBack);
        both(F::Plant, 2.75f, -37.5f, 0.0f, 0);
        put(F::Rug, 0.0f, -31.3f, kPort, 4);
        put(F::TeaTable, 0.0f, -31.3f);
        both(F::ArmChair, 1.25f, -31.3f, kPort);
        put(F::Piano, 0.0f, -27.80f, kBack);
        put(F::Stool, 0.0f, -28.75f);
        both(F::Plant, 2.75f, -27.0f, 0.0f, 2);
        both(F::ChessTable, 2.35f, -22.6f);
        both(F::Chair, 2.35f, -21.75f, kBack);
        both(F::Chair, 2.35f, -23.45f);
        both(F::Sofa, 2.62f, -17.4f, kPort);
        put(F::Rug, 0.0f, -17.2f, 0.0f, 0);
        put(F::TallClock, 0.0f, -14.08f, kBack);
        put(F::Gramophone, 2.75f, -14.2f, kBack);
        put(F::Globe, -2.75f, -14.2f, kBack);
        for (const float side : {1.0f, -1.0f})
            for (const float z : {-36.6f, -31.9f, -25.9f}) picture(side * (kCabins - 0.10f), z, side > 0 ? kPort : kStarboard, side > 0 ? 0 : 1);
    }

    void staterooms() {
        deck = kProm;
        for (size_t i = 0; i + 1 < kStaterooms.size(); ++i) {
            const float aft = kStaterooms[i], fore = kStaterooms[i + 1];
            for (const float side : {1.0f, -1.0f}) {
                const size_t which = 2 * i + (side > 0.0f ? 0 : 1);
                const float wall = side > 0.0f ? kPort : kStarboard; // the ship's side
                put(which % 3 == 0 ? F::FourPoster : which % 3 == 1 ? F::CaptainBed : F::Bed, side * 4.85f, aft + 1.24f, 0.0f, which % 3 == 2 ? 1 : 0);
                put(F::NightStand, side * 3.65f, aft + 0.33f);
                put(which % 2 ? F::WashStand : F::MarbleBasin, side * 4.45f, fore - 0.40f, kBack, 0);
                put(F::Wardrobe, side * 5.62f, fore - 0.40f, kBack);
                put(F::Rug, side * 4.65f, aft + 2.95f, 0.0f, 3);
                if (which % 4 < 2) put(F::ArmChair, side * 5.55f, aft + 3.15f, wall);
                else put(F::SeaChest, side * 5.55f, aft + 3.15f, wall, 1);
                picture(side * 4.85f, aft + 0.10f, 0.0f, static_cast<int>(which / 2 % 2));
            }
        }
    }

    void roundTheEngine() {
        deck = kProm;
        // Smoking room
        put(F::Sofa, 6.25f, -12.0f, kPort);
        put(F::TeaTable, 5.15f, -12.0f, 0.0f, 1);
        put(F::ArmChair, 4.75f, -13.25f);
        put(F::PotBellyStove, 6.30f, -9.9f, kPort);
        put(F::ChessTable, 5.55f, -8.25f);
        put(F::Chair, 4.75f, -8.25f, kStarboard);
        put(F::Chair, 6.35f, -8.25f, kPort);
        put(F::FloorLamp, 4.25f, -7.35f);
        put(F::Rug, 5.4f, -10.4f, kPort, 3);
        picture(5.9f, kMidAft + 0.10f, 0.0f, 1);
        // Library
        put(F::Bookshelf, 4.75f, -6.72f);
        put(F::Bookshelf, 6.10f, -6.72f);
        put(F::Bookshelf, 5.95f, -0.78f, kBack);
        put(F::Desk, 6.25f, -3.5f, kStarboard);
        put(F::Chair, 5.40f, -3.5f, kStarboard);
        put(F::Globe, 6.35f, -5.2f);
        put(F::ArmChair, 4.60f, -1.15f, kBack);
        put(F::Rug, 5.2f, -4.7f, 0.0f, 0);
        put(F::ShipModel, 6.32f, -2.95f, kPort, 0, 0.80f);
        // The surgeon
        put(F::Bed, 5.95f, 0.78f, 0.0f, 1);
        put(F::LinenShelf, 4.45f, -0.20f);
        put(F::FoldingScreen, 5.60f, 2.05f);
        put(F::Desk, 6.25f, 4.15f, kStarboard);
        put(F::Chair, 5.40f, 4.15f, kStarboard);
        put(F::MarbleBasin, 5.05f, kMidFore - 0.40f, kBack);
        // Ladies' boudoir
        put(F::Sofa, -6.25f, -12.0f, kStarboard);
        put(F::TeaTable, -5.15f, -12.0f);
        put(F::ArmChair, -4.75f, -13.25f);
        put(F::Aquarium, -6.45f, -9.5f, kStarboard);
        put(F::DressingTable, -5.6f, -7.36f, kBack);
        put(F::Stool, -5.6f, -8.05f);
        put(F::Plant, -4.25f, -7.4f, 0.0f, 2);
        put(F::Rug, -5.4f, -10.3f, kPort, 3);
        picture(-5.9f, kMidAft + 0.10f, 0.0f, 0);
        // First officer, chief engineer
        for (const float aft : {-7.0f, -0.5f}) {
            put(F::CaptainBed, -5.85f, aft + 1.24f);
            put(F::NightStand, -4.60f, aft + 0.33f);
            put(F::Desk, -6.25f, aft + 4.55f, kPort);
            put(F::Chair, -5.40f, aft + 4.55f, kPort);
            put(F::Wardrobe, -5.10f, aft + 6.10f, kBack);
            put(F::Rug, -5.1f, aft + 3.4f, kPort, 3);
            put(F::SeaChest, -6.30f, aft + 3.0f, kStarboard, aft < -1.0f ? 0 : 1);
            picture(-5.85f, aft + 0.10f, 0.0f, 0, aft < -1.0f ? F::Painting : F::WallChart);
        }
    }

    void galley() {
        deck = kProm;
        put(F::Range, 6.25f, 8.2f, kPort);
        put(F::Range, 6.25f, 10.3f, kPort);
        put(F::Counter, 6.38f, 12.4f, kPort, 0);
        put(F::FarmSink, -6.38f, 7.6f, kStarboard);
        put(F::Counter, -6.38f, 9.4f, kStarboard, 1);
        put(F::Dresser, -6.45f, 11.1f, kStarboard);
        put(F::IceBox, -6.35f, 12.7f, kStarboard);
        put(F::FishChest, -4.95f, 13.58f, kBack);
        both(F::ButcherBlock, 3.5f, 9.6f, kPort);
        put(F::CoffeePot, 3.5f, 9.3f, kStarboard, 0, 0.92f);
        put(F::Apples, 5.7f, 6.55f, 0.0f, 0);
        put(F::Apples, 4.9f, 6.55f, 0.0f, 1);
        put(F::Barrel, -5.2f, 6.55f);
        put(F::Sacks, 4.6f, 13.55f, kBack);
        put(F::Dresser, -3.4f, 13.65f, kBack);
        put(F::Cat, 1.8f, 13.3f, 2.4f, 1);
        picture(-2.6f, kMidFore + 0.10f, 0.0f, 0, F::SpiceRack);
        picture(2.6f, kMidFore + 0.10f, 0.0f, 0, F::SpiceRack);
    }

    void secondClass() {
        deck = kProm;
        for (size_t i = 0; i + 1 < kSecondCabins.size(); ++i) {
            const float aft = kSecondCabins[i], fore = kSecondCabins[i + 1];
            both(F::Bunk, 4.50f, aft + 0.55f, 0.0f, static_cast<int>(i));
            both(F::Bunk, 4.95f - 0.12f * static_cast<float>(i), fore - 0.55f, kBack, static_cast<int>(i + 2));
            both(F::WashStand, 5.95f - 0.12f * static_cast<float>(i), aft + 2.0f, kPort, 1);
            both(F::SeaChest, 3.65f, aft + 2.0f, kStarboard, 0);
            both(F::Rug, 4.6f, aft + 2.6f, 0.0f, 3);
        }
        both(F::Plant, 2.75f, 14.45f, 0.0f, 1);
        both(F::Bench, 2.92f, 19.65f, kPort);
        both(F::TeaTable, 2.15f, 19.65f, 0.0f, 1);
        both(F::Stool, 1.45f, 19.65f);
        put(F::PotBellyStove, -2.65f, 25.1f, kStarboard);
        put(F::Bookshelf, 2.90f, 24.9f, kPort);
        put(F::Rug, 0.0f, 26.5f, 0.0f, 0);
        put(F::ArmChair, 2.15f, 25.55f, kBack);
        put(F::ArmChair, -2.10f, 24.2f);
    }

    void crewQuarters() {
        deck = kProm;
        both(F::Bunk, 4.85f, 29.3f, kPort, 0);
        both(F::Bunk, 4.55f, 31.5f, kPort, 1);
        both(F::Bunk, 3.95f, 33.7f, kPort, 3);
        both(F::Bunk, 3.25f, 35.9f, kPort, 4);
        both(F::MessTable, 2.45f, 30.0f, kPort);
        both(F::Bench, 1.62f, 30.0f, kPort);
        both(F::Bench, 3.28f, 30.0f, kPort);
        put(F::PotBellyStove, 0.0f, 33.55f, kBack);
        both(F::Hammock, 2.05f, 38.5f);
        both(F::SeaChest, 1.05f, 40.1f, kBack, 1);
        both(F::SeaChest, 1.9f, 32.7f, kPort, 0);
        put(F::Cat, 1.3f, 34.2f, 1.9f, 2);
    }

    void diningSaloon() {
        deck = kSaloon;
        for (const float z : {-29.6f, -27.1f, -24.6f, -22.1f, -19.6f}) {
            both(F::MessTable, 3.0f, z, kPort);
            both(F::Bench, 2.18f, z, kPort);
            both(F::Bench, 3.82f, z, kStarboard);
        }
        both(F::Dresser, 5.35f, -20.2f, kPort);
        both(F::Dresser, 5.25f, -26.6f, kPort);
        both(F::Sofa, 5.20f, -16.6f, kPort);
        both(F::Sofa, 5.10f, -23.4f, kPort);
        both(F::Plant, 5.45f, -18.3f, 0.0f, 0);
        both(F::Plant, 4.95f, -31.5f, 0.0f, 2);
        both(F::FloorLamp, 5.45f, -14.3f);
        put(F::Piano, 0.0f, -16.15f, kBack);
        put(F::Stool, 0.0f, -17.05f);
        put(F::TallClock, 0.95f, -31.75f);
        for (const float z : {-29.4f, -21.0f}) put(F::Rug, 0.0f, z, kPort, 4);
        for (const float side : {1.0f, -1.0f}) {
            picture(side * 2.6f, kPantry + 0.10f, 0.0f, side > 0 ? 0 : 1);
            picture(side * 3.5f, kMidAft - 0.10f, kBack, side > 0 ? 1 : 0);
        }
        // Stewards' pantry
        put(F::Counter, 4.55f, -36.0f, kPort, 1);
        put(F::IceBox, 4.70f, -34.2f, kPort);
        both(F::Dresser, 2.6f, -32.33f, kBack);
        put(F::ButcherBlock, 2.0f, -36.2f, kPort);
        for (const float z : {-33.8f, -34.6f, -35.4f, -36.2f, -37.0f}) put(F::Barrel, -4.35f, z);
        for (const float x : {-2.4f, -1.6f, -0.8f}) put(F::Crate, x, -39.45f, 0.06f, 1);
        put(F::Crate, -2.0f, -39.45f, 0.1f, 0, 0.72f);
        put(F::Apples, 0.7f, -39.45f, 0.0f, 0);
        put(F::Apples, 1.5f, -39.45f, 0.0f, 1);
        put(F::Sacks, 2.7f, -39.4f);
    }

    void baths() {
        deck = kSaloon;
        for (const float side : {1.0f, -1.0f}) {
            const float wall = side > 0.0f ? kPort : kStarboard;
            put(F::CopperTub, side * 5.35f, -12.5f);
            put(F::TowelRack, side * 4.40f, -13.60f);
            put(F::MarbleBasin, side * 5.0f, -7.42f, kBack);
            put(F::LinenShelf, side * 5.68f, -9.2f, wall);
            put(F::Rug, side * 4.7f, -11.2f, 0.0f, 1);

            put(F::HighTankToilet, side * 4.55f, -6.48f);
            put(F::HighTankToilet, side * 5.50f, -6.48f);
            put(F::WashStand, side * 5.65f, -4.3f, wall, 0);
            put(F::WashStand, side * 5.65f, -2.5f, wall, 1);
            put(F::TowelRack, side * 4.6f, -0.70f, kBack);
            put(F::Rug, side * 4.8f, -3.4f, 0.0f, 2);

            put(F::Bathtub, side * 5.35f, 0.65f);
            put(F::Toilet, side * 4.40f, -0.05f);
            put(F::WashStand, side * 5.0f, kMidFore - 0.32f, kBack, 1);
            put(F::LinenShelf, side * 5.68f, 4.0f, wall);
            put(F::Rug, side * 4.7f, 2.0f, 0.0f, 2);
        }
    }

    void stores() {
        deck = kSaloon;
        put(F::Stove, -5.25f, 7.6f, kStarboard); // the baker's
        put(F::Counter, -5.45f, 9.5f, kStarboard, 0);
        put(F::Sacks, -5.35f, 11.2f, kStarboard);
        put(F::Sacks, -5.35f, 12.2f, kStarboard);
        put(F::ButcherBlock, -3.0f, 9.2f, kPort);
        for (const float z : {6.7f, 7.5f, 8.3f, 9.1f}) put(F::Barrel, 5.35f, z);
        put(F::Apples, 4.55f, 6.6f, 0.0f, 0);
        put(F::Apples, 3.8f, 6.6f, 0.0f, 1);
        for (const float z : {10.4f, 11.25f, 12.1f, 13.0f}) put(F::Crate, 5.3f, z, 0.05f, z > 11.0f);
        for (const float z : {10.8f, 12.5f}) put(F::Crate, 5.3f, z, -0.08f, 0, 0.72f);
        put(F::IceBox, -2.2f, 13.6f, kBack);
        put(F::IceBox, -3.2f, 13.6f, kBack);
    }

    void steerage() {
        deck = kSaloon;
        int n = 0;
        for (const float z : {14.55f, 17.85f, 21.15f, 24.45f}) { // berths that face each other across a narrow gangway
            const float x = z < 20.0f ? 4.55f : z < 24.0f ? 4.40f : 4.10f;
            both(F::Bunk, x, z, 0.0f, n % 5);
            both(F::Bunk, x - (z > 24.0f ? 0.15f : 0.0f), z + 2.40f, kBack, (n + 2) % 5);
            ++n;
        }
        for (const float z : {17.3f, 27.4f}) {
            both(F::MessTable, 1.85f, z, kPort);
            both(F::Bench, 1.03f, z, kPort);
            if (z < 20.0f) both(F::Bench, 2.67f, z, kStarboard);
        }
        put(F::PotBellyStove, 0.0f, 20.3f, kBack);
        both(F::SeaChest, 3.0f, 29.6f, kBack, 0);
        both(F::SeaChest, 2.8f, 14.45f, 0.0f, 1);
        both(F::Barrel, 4.2f, 29.4f);
        put(F::Cat, 0.6f, 26.0f, 0.9f, 0);
    }

    void bosun() {
        deck = kSaloon;
        both(F::Barrel, 4.10f, 30.6f);
        both(F::Barrel, 3.95f, 31.4f);
        both(F::Crate, 3.45f, 33.2f, 0.1f);
        both(F::Crate, 3.25f, 34.1f, -0.12f, 1);
        both(F::Sacks, 2.75f, 36.0f, kPort);
        both(F::Sacks, 2.45f, 37.1f, kPort);
        put(F::SeaChest, 0.0f, 39.6f, kBack, 0);
        put(F::Hammock, -0.9f, 36.4f);
        both(F::WallNet, 2.3f, kBosun + 0.09f, 0.0f, 0, 1.25f);
    }

    void holds() {
        deck = kHold;
        // Aft: the strong room's worth, and casks
        put(F::Treasure, 1.75f, -33.1f);
        put(F::SeaChest, -1.6f, -33.55f, 0.0f, 1);
        for (const float z : {-31.6f, -30.8f, -30.0f}) both(F::Barrel, 2.75f, z);
        for (const float z : {-25.4f, -24.5f, -23.6f}) both(F::Crate, 3.35f, z, 0.07f, z > -25.0f);
        both(F::Crate, 3.30f, -24.05f, -0.05f, 0, 0.72f);
        // Wine and spirits
        for (const float z : {-21.3f, -20.5f, -19.7f}) both(F::Barrel, 3.45f, z);
        for (const float z : {-21.3f, -20.5f}) both(F::Barrel, 2.70f, z);
        both(F::Barrel, 3.05f, -20.9f, 0.0f, 0, 0.85f);
        both(F::Crate, 3.45f, -15.3f, 0.1f, 1);
        both(F::Crate, 3.45f, -14.4f, -0.1f);
        both(F::Barrel, 3.45f, -13.2f); // oil for the engine
        both(F::SeaChest, 3.60f, -11.6f, kPort, 0);
        // Main hold
        for (const float z : {14.2f, 15.1f, 16.0f, 16.9f}) {
            put(F::Crate, 3.45f, z, 0.05f, z > 15.5f);
            put(F::Crate, 2.62f, z, -0.06f, z < 15.5f);
        }
        for (const float z : {14.65f, 16.45f}) put(F::Crate, 3.05f, z, 0.1f, 1, 0.72f);
        for (const float z : {18.4f, 19.4f, 20.4f}) put(F::Sacks, 3.35f, z, kPort);
        for (const float z : {7.0f, 7.8f, 8.6f, 9.4f, 10.2f}) put(F::Barrel, -3.55f, z);
        for (const float z : {7.4f, 8.2f, 9.0f}) put(F::Barrel, -3.55f, z, 0.0f, 0, 0.85f);
        for (const float z : {11.6f, 12.5f, 13.4f, 14.3f}) put(F::Crate, -3.45f, z, -0.04f, z > 13.0f);
        for (const float z : {12.05f, 13.85f}) put(F::Crate, -3.4f, z, 0.08f, 0, 0.72f);
        for (const float z : {19.7f, 20.6f, 21.4f}) put(F::Crate, -3.3f, z, 0.05f, 1);
        put(F::Cat, -1.8f, 15.0f, 1.2f, 2);
        // Fore hold: the mails, and what has to stay dry
        both(F::Crate, 3.15f, 22.7f, 0.06f, 1);
        both(F::Crate, 3.10f, 23.6f, -0.06f);
        both(F::Sacks, 3.05f, 24.7f, kPort);
        both(F::Barrel, 2.55f, 29.4f);
        both(F::Barrel, 2.45f, 30.2f);
        both(F::Sacks, 2.15f, 31.5f, kPort);
        both(F::SeaChest, 1.1f, 33.6f, kBack, 0);
    }

    void onDeck() {
        deck = kMain;
        put(F::FishingStep, 0.25f, -46.95f);
        put(F::RodRack, 1.95f, -47.2f);
        both(F::Plant, 2.9f, -45.7f, 0.0f, 2);
        for (const float z : {-31.8f, -29.4f}) both(F::Bench, 1.28f, z, kStarboard);
        both(F::Bench, 1.18f, 26.6f, kStarboard);
        put(F::Barrel, 0.95f, 8.3f);
        put(F::Apples, -0.95f, 8.3f, 0.0f, 0);
        both(F::Barrel, 2.4f, 33.6f);
        both(F::Crate, 2.1f, 21.0f, 0.1f, 1);
        both(F::SeaChest, 2.2f, 42.6f, kPort, 0);
    }
};

} // namespace

const std::vector<Furnishing>& furnishings() {
    static const std::vector<Furnishing> f = [] {
        Rooms r;
        r.captain(), r.promenadeSaloon(), r.staterooms(), r.roundTheEngine(), r.galley(), r.secondClass(), r.crewQuarters();
        r.diningSaloon(), r.baths(), r.stores(), r.steerage(), r.bosun();
        r.holds(), r.onDeck();
        return r.list;
    }();
    return f;
}

} // namespace ocean::great_britain_layout
