#pragma once

#include "engine/boats/types/ShipPlan.hpp"

// Floor plan of the Dutch barge, shared by her collision (Barge.cpp) and her meshes
// (world/meshes/Barge.cpp). Move a line here and both follow.
//
//   aft deck  2.45 |      wheelhouse      |
//   main deck 1.2                         | gates, hatches | mast | windlass |
//   saloon    0.0  |stateroom|bath, study|galley and living room|
//   hold     -1.3                                      |        cargo        |crew|
namespace ocean::barge_layout {

using namespace ship_plan;

inline constexpr float kHold = -1.3f, kSaloon = 0.0f, kMain = 1.2f, kAftDeck = 2.45f;
inline constexpr float kStern = -14.6f, kStateroom = -11.0f, kLiving = -8.7f, kBreak = -3.2f, kCrew = 8.7f, kCrewEnd = 12.5f; // z
inline constexpr float kLintel = 0.86f;               // top of the wall with the door between saloon and hold, y
inline constexpr float kPit = -5.32f;                 // where the steps from the saloon to the hold begin
inline constexpr float kMast = 5.2f;                  // z
inline constexpr float kBath = -0.45f, kStudy = 1.75f; // x of the walls either side of the passage and the stairs
inline constexpr glm::vec2 kStove{2.35f, -3.72f};     // x and z, below its pipe on the aft deck
inline constexpr float kWheelZ = -7.95f, kPumpZ = 7.6f, kWindlassZ = 11.3f;

// The wheelhouse: windows all round, a door on either side
inline constexpr float kHouseAft = -11.95f, kHouseFore = -7.25f, kHouseHalf = 1.8f, kHouseHigh = 2.12f, kHouseDoor = -11.35f;
// Boards over the hold, to walk round or climb on
inline constexpr float kHatchAft = 0.95f, kHatchFore = 4.15f, kHatchHalf = 2.0f, kHatchHigh = 0.42f;

inline const Plan& plan() {
    static const Plan p{
        .decks = {
            {kPit - 0.05f, kCrewEnd + 0.1f, kHold, kSlab},
            {-15.0f, kBreak, kSaloon, kSlab, {{-0.52f, 0.52f, kPit, kBreak + 0.12f}}},
            {kBreak, 16.0f, kMain, kSlab, {{-0.64f, 0.64f, -2.1f, 0.4f}}},
            {-15.0f, kBreak, kAftDeck, kSlab, {{0.72f, 1.62f, -10.9f, -8.28f}}},
        },
        .gates = {{-1.5f, -0.4f}},
        .stairs = {
            {1.17f, 0.42f, -10.9f, 1.0f, 0.28f, kSaloon, kAftDeck, 9}, // from the wheelhouse to the saloon
            {0.0f, 0.50f, kPit, 1.0f, 0.29f, kHold, kSaloon, 5},      // from the saloon to the hold
            {0.0f, 0.58f, -2.1f, 1.0f, 0.31f, kHold, kMain, 9},       // from the deck to the hold
            {3.0f, 0.42f, kBreak, 1.0f, 0.3f, kMain, kAftDeck, 5},    // up to the aft deck
            {-3.0f, 0.42f, kBreak, 1.0f, 0.3f, kMain, kAftDeck, 5},
        },
        .walls = {
            {.at = kStateroom, .bottom = kSaloon, .top = kAftDeck, .doors = {{0.15f}}},
            {.at = kLiving, .to = kBath, .bottom = kSaloon, .top = kAftDeck},
            {.across = false, .at = kBath, .from = kStateroom, .to = kLiving, .bottom = kSaloon, .top = kAftDeck, .doors = {{-9.75f}}},
            {.across = false, .at = kStudy, .from = kStateroom, .to = kLiving, .bottom = kSaloon, .top = kAftDeck},
            {.at = kBreak, .bottom = kLintel, .top = kAftDeck},
            {.at = kBreak, .bottom = kHold, .top = kLintel, .doors = {{0.0f, 0.46f, 2.08f}}},
            {.across = false, .at = 0.59f, .from = kPit - 0.05f, .to = kBreak, .bottom = kHold, .top = kSaloon - 0.02f},
            {.across = false, .at = -0.59f, .from = kPit - 0.05f, .to = kBreak, .bottom = kHold, .top = kSaloon - 0.02f},
            {.at = kCrew, .bottom = kHold, .top = kMain, .doors = {{0.0f}}},
            {.at = kCrewEnd, .bottom = kHold, .top = kMain},
        },
        .rails = {
            {{-0.72f, kMain, -1.8f}, {-0.72f, kMain, 0.48f}}, // round the steps into the hold
            {{0.72f, kMain, -1.8f}, {0.72f, kMain, 0.48f}},
            {{-0.72f, kMain, 0.48f}, {0.72f, kMain, 0.48f}},
            {{-2.55f, kAftDeck, kBreak}, {2.55f, kAftDeck, kBreak}}, // edge of the aft deck
            {{3.46f, kAftDeck, kBreak}, {3.85f, kAftDeck, kBreak}},
            {{-3.85f, kAftDeck, kBreak}, {-3.46f, kAftDeck, kBreak}},
            {{0.62f, kAftDeck, -10.5f}, {0.62f, kAftDeck, -8.20f}}, // the stairs in the wheelhouse
            {{0.62f, kAftDeck, -8.20f}, {1.72f, kAftDeck, -8.20f}},
            {{-0.60f, kSaloon, -4.95f}, {-0.60f, kSaloon, -3.35f}}, // the steps in the saloon
            {{0.60f, kSaloon, -4.95f}, {0.60f, kSaloon, -3.35f}},
        },
    };
    return p;
}

inline const std::vector<Furnishing>& furnishings() {
    using F = Furniture;
    constexpr float kPort = -1.5707963f, kStarboard = 1.5707963f, kBack = 3.1415927f; // facing away from that side's wall
    static const std::vector<Furnishing> f{
        // Stateroom, under the stern windows
        {F::FourPoster, {1.52f, kSaloon, -12.72f}, kPort},
        {F::NightStand, {2.75f, kSaloon, -11.45f}, kPort},
        {F::Wardrobe, {-1.35f, kSaloon, -11.36f}, kBack},
        {F::DressingTable, {-2.59f, kSaloon, -12.55f}, kStarboard},
        {F::Stool, {-1.92f, kSaloon, -12.55f}},
        {F::Rug, {-0.35f, kSaloon, -12.7f}, kStarboard, 3},
        {F::Plant, {-1.75f, kSaloon, -14.1f}, 0.0f, 0},
        {F::SeaChest, {0.0f, kSaloon, -14.15f}, 0.0f, 1},
        {F::Cat, {0.05f, kSaloon, -12.0f}, 0.5f, 0},
        {F::Painting, {1.25f, 1.45f, kStateroom - 0.10f}, kBack, 0},
        // Bathroom
        {F::CopperTub, {-2.72f, kSaloon, -9.85f}},
        {F::HighTankToilet, {-1.05f, kSaloon, -10.50f}},
        {F::MarbleBasin, {-1.30f, kSaloon, -9.08f}, kBack},
        {F::Rug, {-1.65f, kSaloon, -9.85f}, 0.0f, 1},
        // The study beside the stairs
        {F::Desk, {2.80f, kSaloon, -9.75f}, kStarboard},
        {F::Chair, {2.09f, kSaloon, -9.75f}, kStarboard},
        {F::Globe, {2.15f, kSaloon, -10.65f}},
        // Living room, to port
        {F::Rug, {2.05f, kSaloon, -6.35f}, kStarboard, 4},
        {F::Sofa, {3.0f, kSaloon, -6.4f}, kPort},
        {F::TeaTable, {1.95f, kSaloon, -6.4f}},
        {F::ArmChair, {1.75f, kSaloon, -5.05f}, kBack},
        {F::PotBellyStove, {kStove.x, kSaloon, kStove.y}, 3.0f},
        {F::Bookshelf, {1.35f, kSaloon, -3.5f}, kBack},
        {F::FloorLamp, {3.12f, kSaloon, -7.8f}},
        {F::Gramophone, {3.05f, kSaloon, -4.75f}, kPort},
        {F::Cat, {2.45f, kSaloon, -4.55f}, 0.9f, 1},
        {F::Plant, {3.1f, kSaloon, -8.5f}, 0.0f, 0},
        // Galley and mess, to starboard
        {F::Range, {-2.88f, kSaloon, -7.60f}, kStarboard},
        {F::FarmSink, {-3.00f, kSaloon, -5.90f}, kStarboard},
        {F::IceBox, {-1.05f, kSaloon, -8.27f}},
        {F::MessTable, {-1.72f, kSaloon, -4.55f}, kStarboard},
        {F::Bench, {-2.52f, kSaloon, -4.45f}, kStarboard},
        {F::Bench, {-1.02f, kSaloon, -5.35f}, kStarboard},
        {F::CoffeePot, {-1.72f, kSaloon + 0.78f, -3.75f}},
        {F::Painting, {-1.9f, 1.5f, kBreak - 0.10f}, kBack, 1},
        {F::WallChart, {0.0f, 1.62f, kBreak - 0.10f}, kBack},
        // Crew
        {F::Bunk, {2.02f, kHold, 9.95f}, kPort, 0},
        {F::Bunk, {-2.02f, kHold, 9.95f}, kStarboard, 1},
        {F::Rug, {0.0f, kHold, 10.3f}, kStarboard, 3},
        {F::SeaChest, {0.0f, kHold, 12.1f}, kBack, 0},
        {F::Stool, {0.65f, kHold, 11.1f}},
        {F::PotBellyStove, {-1.15f, kHold, 11.85f}, 2.6f},
        {F::Plant, {1.05f, kHold, 11.95f}, 0.0f, 1},
        // Cargo along the sides; the middle of the hold is clear
        {F::Crate, {2.35f, kHold, -1.9f}, 0.1f},
        {F::Crate, {2.40f, kHold, -1.05f}, -0.12f, 1},
        {F::Sacks, {-2.35f, kHold, -1.7f}, kStarboard},
        {F::Sacks, {2.35f, kHold, 1.8f}, kPort},
        {F::Crate, {2.40f, kHold, 4.5f}, 0.06f, 1},
        {F::Barrel, {-2.40f, kHold, 1.45f}},
        {F::Crate, {-2.38f, kHold, 4.0f}, -0.08f},
        {F::Barrel, {-2.35f, kHold, 6.4f}},
        {F::Barrel, {-2.35f, kHold, 7.15f}},
        {F::Apples, {-2.35f, kHold, 7.9f}, 0.0f, 1},
        {F::Crate, {2.35f, kHold, 7.9f}, 0.08f, 1},
        {F::Cat, {2.2f, kHold, 6.6f}, 1.2f, 2},
        // In the wheelhouse and on deck
        {F::ChartStand, {-1.42f, kAftDeck, -9.6f}, kStarboard},
        {F::Stool, {-0.6f, kAftDeck, -11.55f}},
        {F::Plant, {1.45f, kAftDeck, -7.60f}, 0.0f, 1},
        {F::TeaTable, {-0.55f, kAftDeck, -13.35f}, 0.0f, 0},
        {F::Chair, {0.35f, kAftDeck, -13.35f}, kPort},
        {F::Chair, {-1.45f, kAftDeck, -13.35f}, kStarboard},
        {F::Plant, {0.85f, kAftDeck, -3.55f}, 0.0f, 2},
        {F::Plant, {-0.85f, kAftDeck, -3.55f}, 0.0f, 2},
        {F::RodRack, {1.45f, kAftDeck, -14.55f}},
        {F::FishChest, {-1.40f, kAftDeck, -14.45f}},
        {F::Barrel, {-3.25f, kMain, 7.6f}},
    };
    return f;
}

} // namespace ocean::barge_layout
