#pragma once

#include "engine/boats/types/ShipPlan.hpp"

// Floor plan of the junk, shared by her collision (Junk.cpp) and her meshes
// (world/meshes/Junk.cpp). Move a line here and both follow.
//
//   poop       3.75 |mizzen|pavilion with the helm|
//   main deck  1.35 |      captain's cabin        |stairs| main mast | hatch |foredeck 2.1, foremast|
//   lower deck -1.35       |washroom|crew and galley              |  hold    |
namespace ocean::junk_layout {

using namespace ship_plan;

inline constexpr float kLower = -1.35f, kMain = 1.35f, kFore = 2.1f, kPoop = 3.75f;
inline constexpr float kStern = -12.2f, kCabin = -5.0f, kForeStep = 7.96f;          // z
inline constexpr float kWash = -8.4f, kCrew = -5.2f, kHold = 1.9f, kHoldEnd = 7.2f; // z
inline constexpr float kMainMast = 0.6f, kForeMast = 8.3f, kMizzen = -11.2f;        // z
inline constexpr float kWheelZ = -7.6f, kPumpZ = 3.3f, kWindlassZ = 10.2f;
// The pavilion over the helm: four posts and a tiled roof with turned-up corners
inline constexpr float kPavilionAft = -9.9f, kPavilionFore = -6.5f, kPavilionHalf = 1.75f, kEaves = 2.3f;
inline constexpr float kMoonDoor = 1.02f; // radius of the round door to the cabin

inline const Plan& plan() {
    static const Plan p{
        .decks = {
            {kWash - 0.1f, kHoldEnd + 0.1f, kLower, kSlab},
            {-12.6f, kForeStep, kMain, kSlab, {{-0.64f, 0.64f, -3.55f, -1.05f}}},
            {kForeStep, 12.9f, kFore, kSlab},
            {-12.6f, kCabin, kPoop, kSlab},
        },
        .gates = {{-2.2f, -1.1f}},
        .stairs = {
            {0.0f, 0.58f, -3.55f, 1.0f, 0.30f, kLower, kMain, 9}, // down to the crew
            {2.70f, 0.40f, kCabin, 1.0f, 0.28f, kMain, kPoop, 9}, // up to the poop
            {-2.70f, 0.40f, kCabin, 1.0f, 0.28f, kMain, kPoop, 9},
            {0.0f, 0.90f, kForeStep, -1.0f, 0.32f, kMain, kFore, 3}, // up to the foredeck
        },
        .walls = {
            {.at = kCabin, .bottom = kMain, .top = kPoop, .doors = {{0.0f, 0.72f, 2.0f}}},
            {.at = kForeStep, .bottom = kMain, .top = kFore},
            {.at = kWash, .bottom = kLower, .top = kMain},
            {.at = kCrew, .bottom = kLower, .top = kMain, .doors = {{0.0f}}},
            {.at = kHold, .bottom = kLower, .top = kMain, .doors = {{-1.0f}}},
            {.at = kHoldEnd, .bottom = kLower, .top = kMain},
        },
        .rails = {
            {{-0.72f, kMain, -3.25f}, {-0.72f, kMain, -0.97f}}, // round the hatch
            {{0.72f, kMain, -3.25f}, {0.72f, kMain, -0.97f}},
            {{-0.72f, kMain, -0.97f}, {0.72f, kMain, -0.97f}},
            {{-2.28f, kPoop, kCabin}, {2.28f, kPoop, kCabin}}, // edge of the poop
            {{3.14f, kPoop, kCabin}, {3.75f, kPoop, kCabin}},
            {{-3.75f, kPoop, kCabin}, {-3.14f, kPoop, kCabin}},
            {{0.98f, kFore, kForeStep}, {2.9f, kFore, kForeStep}}, // edge of the foredeck
            {{-2.9f, kFore, kForeStep}, {-0.98f, kFore, kForeStep}},
        },
    };
    return p;
}

inline const std::vector<Furnishing>& furnishings() {
    using F = Furniture;
    constexpr float kPort = -1.5707963f, kStarboard = 1.5707963f, kBack = 3.1415927f; // facing away from that side's wall
    static const std::vector<Furnishing> f{
        // Captain's cabin
        {F::CaptainBed, {1.27f, kMain, -10.85f}, kPort},
        {F::NightStand, {2.45f, kMain, -9.75f}, kPort},
        {F::FoldingScreen, {1.95f, kMain, -9.25f}, kBack},
        {F::Desk, {-1.35f, kMain, -10.55f}},
        {F::Chair, {-1.35f, kMain, -11.35f}},
        {F::Bookshelf, {-2.74f, kMain, -8.6f}, kStarboard},
        {F::ChartTable, {-2.45f, kMain, -6.9f}, kStarboard},
        {F::Rug, {0.25f, kMain, -7.4f}, 0.0f, 0},
        {F::TeaTable, {0.25f, kMain, -7.4f}},
        {F::Stool, {1.0f, kMain, -7.1f}},
        {F::Stool, {-0.5f, kMain, -7.7f}},
        {F::Stool, {0.35f, kMain, -8.2f}},
        {F::SeaChest, {2.80f, kMain, -7.6f}, kPort, 1},
        {F::Aquarium, {2.95f, kMain, -6.2f}, kPort},
        {F::Plant, {-1.35f, kMain, -5.45f}, 0.0f, 0},
        {F::Plant, {1.45f, kMain, -5.45f}, 0.0f, 0},
        {F::Cat, {-0.3f, kMain, -9.4f}, 0.8f, 1},
        // Washroom
        {F::Bathtub, {0.95f, kLower, -6.65f}},
        {F::Toilet, {-0.85f, kLower, -7.95f}},
        {F::WashStand, {-1.55f, kLower, -6.15f}, kStarboard, 1},
        {F::Rug, {-0.1f, kLower, -6.5f}, 0.0f, 2},
        // Crew and galley
        {F::Bunk, {1.88f, kLower, -4.0f}, kPort, 0},
        {F::Bunk, {1.95f, kLower, -1.95f}, kPort, 4},
        {F::Stove, {-1.81f, kLower, -4.35f}, kStarboard},
        {F::Counter, {-2.05f, kLower, -2.65f}, kStarboard, 0},
        {F::IceBox, {-2.05f, kLower, 1.36f}, kStarboard},
        {F::FishChest, {0.12f, kLower, 1.52f}, kBack},
        {F::Dresser, {-2.18f, kLower, -0.95f}, kStarboard},
        {F::MessTable, {1.45f, kLower, 0.45f}, kPort},
        {F::Bench, {2.15f, kLower, 0.45f}, kPort},
        {F::Bench, {0.80f, kLower, 0.55f}, kPort},
        {F::SeaChest, {-2.05f, kLower, 0.35f}, kStarboard, 0},
        // Hold
        {F::Crate, {1.9f, kLower, 2.6f}, 0.1f},
        {F::Crate, {1.9f, kLower, 3.45f}, -0.15f, 1},
        {F::Sacks, {1.75f, kLower, 5.0f}, kPort},
        {F::Barrel, {-1.85f, kLower, 4.2f}},
        {F::Barrel, {-1.75f, kLower, 4.95f}},
        {F::Apples, {-1.65f, kLower, 5.7f}, 0.0f, 1},
        {F::Treasure, {0.0f, kLower, 6.4f}, kBack},
        {F::Cat, {0.9f, kLower, 5.1f}, 1.0f, 2},
        // On deck
        {F::Plant, {1.25f, kMain, -4.55f}, 0.0f, 0},
        {F::Plant, {-1.25f, kMain, -4.55f}, 0.0f, 0},
        {F::Plant, {1.65f, kPoop, -5.42f}, 0.0f, 2},
        {F::Plant, {-1.65f, kPoop, -5.42f}, 0.0f, 2},
        {F::RodRack, {1.55f, kPoop, -12.20f}},
        {F::Crate, {2.55f, kMain, 5.4f}, 0.05f, 1},
        {F::Barrel, {-2.6f, kMain, 5.6f}},
        {F::Apples, {-2.6f, kMain, 4.85f}},
    };
    return f;
}

} // namespace ocean::junk_layout
