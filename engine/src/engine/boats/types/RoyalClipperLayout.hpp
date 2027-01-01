#pragma once

#include "engine/boats/types/ShipPlan.hpp"

#include <array>
#include <span>

// Floor plan of the Royal Clipper, shared by her collision (RoyalClipper.cpp) and her meshes
// (world/meshes/RoyalClipper.cpp). Move a line here and both follow. 98 m from stern to stem.
//
//   sun deck     4.15 |helm|M5| pool |stairs|M4|   main pool   |M3| bar |boats|M2|stairs| pool |M1|hatch|capstan|
//   salon deck   1.65 |owner's suite| piano bar |    atrium    |library, card room| 8 deluxe cabins |observation|
//   cabin deck  -0.85    |   crew   |  4 cabins |    atrium    |        10 cabins          |  bosun, sails |
//   lower deck  -3.35       |stores|   galley   | dining room  | Captain Nemo's lounge |     hold    |
//
// The atrium is open through three decks, from the dining room up to the glass floor of the main pool.
namespace ocean::royal_clipper_layout {

using namespace ship_plan;

inline constexpr float kLower = -3.35f, kCabin = -0.85f, kSalon = 1.65f, kSunDeck = 4.15f;
// Bulkheads right across her, z
inline constexpr float kSuite = -38.0f, kHall = -5.0f, kDeluxe = 3.0f, kObservation = 27.0f, kSalonFore = 40.5f;
inline constexpr float kCabinAft = -40.0f, kCrew = -28.0f, kAtriumAft = -17.0f, kBosun = 24.0f, kCabinFore = 40.0f;
inline constexpr float kLowerAft = -34.0f, kGalley = -26.0f, kDining = -17.0f, kNemo = -1.0f, kHold = 17.0f, kLowerFore = 34.0f;
// x of the walls along the cabins and along the library
inline constexpr float kDeluxeWall = 2.4f, kCabinWall = 2.2f, kLibraryWall = 3.2f;
// z of the walls between them, and how far forward of the wall abaft it each door is
inline constexpr std::array kDeluxeCabins{kDeluxe, 9.0f, 15.0f, 21.0f, kObservation};
inline constexpr std::array kAftCabins{kCrew, -22.5f, kAtriumAft};
inline constexpr std::array kForeCabins{kHall, 0.8f, 6.6f, 12.4f, 18.2f, kBosun};
inline constexpr float kDeluxeDoor = 3.9f, kCabinDoor = 3.7f, kLibraryDoor = -0.6f;
// The atrium: a great opening in the salon deck, and the after half of it in the cabin deck as well
inline constexpr float kWellHalf = 2.7f, kWellAft = -16.0f, kWellFore = -6.0f, kWellLower = -10.2f, kGrandHalf = 1.0f;
// Masts from the bow aft, and gear, z
inline constexpr std::array kMasts{33.0f, 15.5f, -2.0f, -19.5f, -36.5f};
inline constexpr float kWheelZ = -42.5f, kPumpZ = -17.1f, kCapstanZ = 39.6f, kLadderZ = -4.6f;

// On the sun deck: middle z, half width, half length
struct Pool {
    float z, half, along;
};
inline constexpr std::array kPools{Pool{-31.6f, 1.8f, 2.3f}, Pool{-11.0f, 2.3f, 3.6f}, Pool{26.6f, 1.7f, 2.3f}};
inline constexpr size_t kGlassPool = 1; // the one over the atrium
inline constexpr float kPoolRim = 0.40f, kPoolWall = 0.14f, kPoolWater = 0.31f; // heights over the deck, half the width of the rim
struct DeckBox {
    float z, half, along, high;
};
inline constexpr DeckBox kHatch{36.6f, 1.1f, 1.1f, 0.45f}, kBar{6.0f, 1.9f, 2.5f, 2.5f}; // kBar: an awning on four posts
inline constexpr std::array kBoats{-30.5f, -22.0f, 11.0f, 20.0f}; // z of the lifeboats on both sides
inline constexpr std::array kWorkingBoats{-22.0f, 11.0f};          // of these: the rowing boats that can be lowered
constexpr bool working(float z) { return z == kWorkingBoats[0] || z == kWorkingBoats[1]; }
inline constexpr float kChocks = 0.51f, kDavitZ = 1.9f, kBoatX = 5.3f, kBoatScale = 1.55f; // as on the SS Great Britain

inline const Plan& plan() {
    static const Plan p = [] {
        Plan q;
        q.decks = {
            {kLowerAft - 0.1f, kLowerFore + 0.1f, kLower, kSlab},
            {kCabinAft - 0.1f, kCabinFore + 0.1f, kCabin, kSlab, {{-kWellHalf, kWellHalf, kWellAft, kWellLower}, {-0.85f, 0.85f, 11.0f, 13.8f}}},
            {-48.0f, 42.0f, kSalon, kSlab, {{-kWellHalf, kWellHalf, kWellAft, kWellFore}, {-0.85f, 0.85f, 6.2f, 9.0f}}},
            {-48.0f, 49.0f, kSunDeck, kSlab, {{-0.85f, 0.85f, -27.8f, -25.0f}, {-0.85f, 0.85f, 19.2f, 22.0f}}},
        };
        q.gates = {{kLadderZ - 1.0f, kLadderZ + 1.0f}};
        q.stairs = {
            {0.0f, 0.70f, -25.0f, -1.0f, 0.30f, kSalon, kSunDeck, 9},              // down to the piano bar
            {0.0f, 0.70f, 22.0f, -1.0f, 0.30f, kSalon, kSunDeck, 9},               // and to the deluxe cabins
            {0.0f, kGrandHalf, kWellFore, -1.0f, 0.30f, kCabin, kSalon, 9},    // the grand staircase, in the atrium,
            {0.0f, kGrandHalf, kWellAft, 1.0f, 0.30f, kLower, kCabin, 9},      // and on into the dining room
            {0.0f, 0.70f, 9.0f, -1.0f, 0.30f, kCabin, kSalon, 9},              // between the cabins
            {0.0f, 0.70f, 11.0f, 1.0f, 0.30f, kLower, kCabin, 9},              // to Captain Nemo's lounge
        };
        const auto across = [&](float z, float bottom, std::vector<Door> doors) { q.walls.push_back({.at = z, .bottom = bottom, .top = bottom + 2.5f, .doors = std::move(doors)}); };
        const std::vector<Door> middle{{0.0f, 0.5f}}, pair{{-1.7f}, {1.7f}};
        for (const float z : {kSuite, kDeluxe, kObservation}) across(z, kSalon, middle);
        across(kSalonFore, kSalon, {});
        across(kCabinAft, kCabin, {});
        for (const float z : {kCrew, kBosun}) across(z, kCabin, middle);
        across(kCabinFore, kCabin, {});
        across(kLowerAft, kLower, {});
        across(kGalley, kLower, middle);
        for (const float z : {kDining, kNemo}) across(z, kLower, pair); // a mast or the stairs are behind the middle
        across(kHold, kLower, middle);
        across(kLowerFore, kLower, {});
        // Rooms on both sides of a passage. ends: walls there too, if there is no bulkhead
        const auto rooms = [&](std::span<const float> at, float x, float bottom, const std::vector<Door>& doors, bool aftEnd, bool foreEnd) {
            for (const float side : {1.0f, -1.0f}) {
                q.walls.push_back({.across = false, .at = side * x, .from = at.front(), .to = at.back(), .bottom = bottom, .top = bottom + 2.5f, .doors = doors});
                for (size_t i = aftEnd ? 0 : 1; i + (foreEnd ? 0 : 1) < at.size(); ++i) q.walls.push_back({.at = at[i], .from = side > 0.0f ? x : -99.0f, .to = side > 0.0f ? 99.0f : -x, .bottom = bottom, .top = bottom + 2.5f});
            }
        };
        const auto doors = [](std::span<const float> at, float offset) {
            std::vector<Door> all;
            for (size_t i = 0; i + 1 < at.size(); ++i) all.push_back({at[i] + offset});
            return all;
        };
        constexpr std::array library{kHall, kDeluxe};
        rooms(library, kLibraryWall, kSalon, {{kLibraryDoor}}, true, false);
        rooms(kDeluxeCabins, kDeluxeWall, kSalon, doors(kDeluxeCabins, kDeluxeDoor), false, false);
        rooms(kAftCabins, kCabinWall, kCabin, doors(kAftCabins, kCabinDoor), false, true);
        rooms(kForeCabins, kCabinWall, kCabin, doors(kForeCabins, kCabinDoor), true, false);
        // Rails: three sides of every stairwell, and round the atrium
        const auto round = [&](float half, float open, float end, float y) { // open: z at the top of the steps
            const float from = open + (end > open ? 0.3f : -0.3f);
            for (const float side : {1.0f, -1.0f}) q.rails.push_back({{side * half, y, std::min(from, end)}, {side * half, y, std::max(from, end)}});
            q.rails.push_back({{-half, y, end}, {half, y, end}});
        };
        round(0.95f, -25.0f, -27.9f, kSunDeck);
        round(0.95f, 22.0f, 19.1f, kSunDeck);
        round(0.95f, 9.0f, 6.1f, kSalon);
        round(0.95f, 11.0f, 13.9f, kCabin);
        constexpr float kOut = 0.1f, x = kWellHalf + kOut, gap = kGrandHalf + 0.12f;
        const auto well = [&](float y, float closed, float open) {
            for (const float side : {1.0f, -1.0f}) {
                q.rails.push_back({{side * x, y, std::min(closed, open)}, {side * x, y, std::max(closed, open)}});
                q.rails.push_back({{std::min(side * gap, side * x), y, open}, {std::max(side * gap, side * x), y, open}});
            }
            q.rails.push_back({{-x, y, closed}, {x, y, closed}});
        };
        well(kSalon, kWellAft - kOut, kWellFore + kOut);
        well(kCabin, kWellLower + kOut, kWellAft - kOut);
        return q;
    }();
    return p;
}

std::vector<Furnishing> furnishings(const HullShape& hull); // RoyalClipperRooms.cpp

} // namespace ocean::royal_clipper_layout
