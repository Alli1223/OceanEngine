#pragma once

#include "engine/boats/types/ShipPlan.hpp"

#include <array>
#include <span>

// Floor plan of the SS Great Britain, shared by her collision (GreatBritain.cpp) and her meshes
// (world/meshes/GreatBritain.cpp). Move a line here and both follow. 98 m from stern to stem.
//
//   weather deck  4.15 |helm|skylight, boats|mizzen|engine skylight|funnel|main mast|hatch|fore mast|capstan|
//   promenade     1.65 |captain|promenade saloon, 10 staterooms|officers, library|galley|second class|   crew   |
//   saloon deck  -0.85    |pantry|   first class dining saloon |     baths     |stores|  steerage  | bosun |
//   hold         -3.35       |aft hold|wine and spirits | engine and boiler rooms|  main hold  |fore hold|
//
// The engine stands in a well that is open through the saloon and the promenade deck.
namespace ocean::great_britain_layout {

using namespace ship_plan;

inline constexpr float kHold = -3.35f, kSaloon = -0.85f, kProm = 1.65f, kMain = 4.15f;
// Bulkheads right across her, z
inline constexpr float kCaptain = -38.0f, kPantry = -32.0f, kMidAft = -13.8f, kMidFore = 6.0f, kSecond = 14.0f, kCrew = 28.0f, kCrewEnd = 40.5f;
inline constexpr float kSaloonAft = -40.0f, kBosun = 30.0f, kSaloonFore = 40.0f;
inline constexpr float kHoldAft = -34.0f, kSpirits = -22.0f, kForeHold = 22.0f, kHoldFore = 34.0f;
inline constexpr float kCabins = 3.2f, kSides = 3.9f; // x of the walls along the cabins, and of the rooms round the engine well
inline constexpr std::array kStaterooms{kCaptain, -33.2f, -28.4f, -23.6f, -18.8f, kMidAft}; // z of the walls between them
inline constexpr std::array kSecondCabins{kSecond, 18.7f, 23.4f, kCrew};
inline constexpr std::array kMidRooms{kMidAft, -7.0f, -0.5f, kMidFore};
inline constexpr std::array kMidDoors{-10.0f, -3.5f, 3.0f};
inline constexpr float kStateroomDoor = 3.75f, kSecondDoor = 3.4f; // from the wall abaft of it
// Masts, funnel and gear, z
inline constexpr float kJigger = -35.0f, kMizzen = -15.4f, kMainMast = 11.0f, kForeMast = 32.0f, kFunnel = 2.1f;
inline constexpr float kWheelZ = -42.5f, kPumpZ = -13.0f, kCapstanZ = 40.0f, kLadderZ = -9.2f;
// The engine well, and what stands in it
inline constexpr float kWellHalf = 2.6f, kWellAft = -12.5f, kWellFore = -2.0f;
inline constexpr float kEngineAft = -9.7f, kEngineFore = -4.3f, kEngineHalf = 1.2f, kWheelMid = -7.0f, kCrankY = 1.35f, kWheelRadius = 1.7f;
inline constexpr float kBoilerAft = 0.2f, kBoilerFore = 4.6f, kBoilerHalf = 2.2f, kUptakeHalf = 1.15f, kUptakeAft = 0.8f, kUptakeFore = 3.4f;
inline constexpr float kTunnelHalf = 0.32f, kTunnelHigh = 0.38f; // over the propeller shaft, low enough to step across
inline constexpr std::array kColumns{-30.9f, -28.35f, -23.35f, -20.85f, -18.2f}; // of the dining saloon, z
inline constexpr float kColumnX = 1.72f;

// On the weather deck: middle z, half width, half length, height
struct DeckBox {
    float z, half, along, high;
};
inline constexpr std::array kSkylights{DeckBox{-30.6f, 1.05f, 2.6f, 0.95f}, DeckBox{-7.2f, 1.6f, 3.5f, 1.10f}, DeckBox{26.6f, 0.95f, 1.6f, 0.90f}};
inline constexpr DeckBox kHatch{22.0f, 1.6f, 1.5f, 0.45f}, kCowHouse{6.7f, 1.7f, 1.15f, 2.05f};
inline constexpr std::array kBoats{-29.0f, -22.0f, 1.0f, 18.5f, 25.5f}; // z of the lifeboats on both sides
inline constexpr std::array kWorkingBoats{-22.0f, 1.0f}; // of these: the rowing boats that can be lowered
constexpr bool working(float z) { return z == kWorkingBoats[0] || z == kWorkingBoats[1]; }
inline constexpr float kChocks = 0.51f, kDavitZ = 1.9f; // from the deck to the waterline of a boat; from her middle to the davits
inline constexpr float kBoatX = 5.6f, kBoatScale = 1.55f;

inline const Plan& plan() {
    static const Plan p = [] {
        Plan q;
        const DeckHole well{-kWellHalf, kWellHalf, kWellAft, kWellFore};
        q.decks = {
            {kHoldAft - 0.1f, kHoldFore + 0.1f, kHold, kSlab},
            {kSaloonAft - 0.1f, kSaloonFore + 0.1f, kSaloon, kSlab, {well, {1.9f, 3.3f, 10.0f, 12.8f}}},
            {-48.0f, 42.0f, kProm, kSlab, {{-0.85f, 0.85f, -27.2f, -24.4f}, well, {-0.85f, 0.85f, 22.0f, 24.8f}}},
            {-48.0f, 49.0f, kMain, kSlab, {{-0.85f, 0.85f, -21.8f, -19.0f}, {-0.85f, 0.85f, 15.8f, 18.6f}, {-0.75f, 0.75f, 35.0f, 37.8f}}},
        };
        q.gates = {{kLadderZ - 1.0f, kLadderZ + 1.0f}};
        q.stairs = {
            {0.0f, 0.70f, -19.0f, -1.0f, 0.30f, kProm, kMain, 9},    // down to the promenade saloon
            {0.0f, 0.70f, -24.4f, -1.0f, 0.30f, kSaloon, kProm, 9},  // and on to the dining saloon
            {0.0f, 0.70f, 18.6f, -1.0f, 0.30f, kProm, kMain, 9},     // down to the second class
            {0.0f, 0.70f, 22.0f, 1.0f, 0.30f, kSaloon, kProm, 9},    // and on to the steerage
            {0.0f, 0.60f, 35.0f, 1.0f, 0.30f, kProm, kMain, 9},      // the crew's own
            {2.6f, 0.58f, 12.8f, -1.0f, 0.30f, kHold, kSaloon, 9},   // from the stores to the main hold
            {-1.9f, 0.48f, kWellAft, 1.0f, 0.30f, kHold, kSaloon, 9}, // into the engine room
        };
        const auto across = [&](float z, float bottom, std::vector<Door> doors) { q.walls.push_back({.at = z, .bottom = bottom, .top = bottom + 2.5f, .doors = std::move(doors)}); };
        const std::vector<Door> pair{{-1.9f}, {1.9f}}, middle{{0.0f, 0.5f}};
        across(kCaptain, kProm, middle);
        across(kMidAft, kProm, pair);
        for (const float z : {kMidFore, kSecond, kCrew}) across(z, kProm, middle);
        across(kCrewEnd, kProm, {});
        across(kSaloonAft, kSaloon, {});
        across(kPantry, kSaloon, middle);
        across(kMidAft, kSaloon, pair);
        for (const float z : {kMidFore, kSecond, kBosun}) across(z, kSaloon, middle);
        across(kSaloonFore, kSaloon, {});
        across(kHoldAft, kHold, {});
        for (const float z : {kSpirits, kMidAft}) across(z, kHold, {{-1.7f}, {1.7f}});
        for (const float z : {kMidFore, kForeHold}) across(z, kHold, middle);
        across(kHoldFore, kHold, {});
        // Cabins on both sides
        const auto cabins = [&](std::span<const float> at, float x, float bottom, const std::vector<Door>& doors) {
            for (const float side : {1.0f, -1.0f}) {
                q.walls.push_back({.across = false, .at = side * x, .from = at.front(), .to = at.back(), .bottom = bottom, .top = bottom + 2.5f, .doors = doors});
                for (size_t i = 1; i + 1 < at.size(); ++i) q.walls.push_back({.at = at[i], .from = side > 0.0f ? x : -99.0f, .to = side > 0.0f ? 99.0f : -x, .bottom = bottom, .top = bottom + 2.5f});
            }
        };
        std::vector<Door> first, second, mid;
        for (size_t i = 0; i + 1 < kStaterooms.size(); ++i) first.push_back({kStaterooms[i] + kStateroomDoor});
        for (size_t i = 0; i + 1 < kSecondCabins.size(); ++i) second.push_back({kSecondCabins[i] + kSecondDoor});
        for (const float z : kMidDoors) mid.push_back({z});
        cabins(kStaterooms, kCabins, kProm, first);
        cabins(kSecondCabins, kCabins, kProm, second);
        for (const float deck : {kProm, kSaloon}) cabins(kMidRooms, kSides, deck, mid);
        // Rails: three sides of every stairwell, and round the engine
        const auto round = [&](float x, float half, float open, float end, float y) { // open: z at the top of the steps
            const float from = open + (end > open ? 0.3f : -0.3f);
            for (const float side : {1.0f, -1.0f}) q.rails.push_back({{x + side * half, y, std::min(from, end)}, {x + side * half, y, std::max(from, end)}});
            q.rails.push_back({{x - half, y, end}, {x + half, y, end}});
        };
        round(0.0f, 0.95f, -19.0f, -21.9f, kMain);
        round(0.0f, 0.95f, -24.4f, -27.3f, kProm);
        round(0.0f, 0.95f, 18.6f, 15.7f, kMain);
        round(0.0f, 0.95f, 22.0f, 24.9f, kProm);
        round(0.0f, 0.85f, 35.0f, 37.9f, kMain);
        round(2.6f, 0.80f, 12.8f, 9.9f, kSaloon);
        constexpr float kOut = 0.1f, x = kWellHalf + kOut, aft = kWellAft - kOut, fore = kWellFore + kOut;
        for (const float y : {kProm, kSaloon}) {
            for (const float side : {1.0f, -1.0f}) q.rails.push_back({{side * x, y, aft}, {side * x, y, fore}});
            q.rails.push_back({{-x, y, fore}, {x, y, fore}});
            q.rails.push_back({{y == kSaloon ? -1.30f : -x, y, aft}, {x, y, aft}}); // the steps begin beside it
        }
        return q;
    }();
    return p;
}

const std::vector<Furnishing>& furnishings(); // GreatBritainRooms.cpp

} // namespace ocean::great_britain_layout
