#pragma once

#include "engine/boats/BoatType.hpp"

#include <array>
#include <vector>

// Floor plan of the galleon, shared by her collision (Galleon.cpp) and her meshes
// (world/meshes/Galleon.cpp). Move a line here and both follow.
//
//   quarterdeck 4.9 |helm|                            |foredeck 4.9
//   main deck   2.5 |captain's cabin|   open waist    |head, washroom|
//   berth deck  0.1 |pantry|galley and mess|crew quarters|
//   hold      -1.95     |cargo and treasure|
namespace ocean::galleon_layout {

inline constexpr float kHold = -1.95f, kBerth = 0.1f, kMain = 2.5f, kUpper = 4.9f;
inline constexpr float kSlab = 0.16f;                                  // thickness of a deck
inline constexpr float kAft = -13.9f, kCabin = -5.0f, kFore = 9.0f, kForeEnd = 13.5f;
inline constexpr float kBerthAft = -11.4f, kPantry = -6.3f, kCrew = 0.6f, kBerthFore = 9.5f;
inline constexpr float kHoldAft = -9.6f, kHoldFore = 6.2f;
inline constexpr float kMainMast = 0.0f, kForeMast = 10.4f, kMizzen = -9.3f; // z
inline constexpr float kDoor = 0.5f, kDoorHeight = 1.95f;              // half width, height
inline constexpr float kWheelZ = -7.2f;

inline const std::vector<DeckLevel>& decks() {
    static const std::vector<DeckLevel> d{
        {kHoldAft, kHoldFore, kHold, kSlab},
        {kBerthAft, kBerthFore, kBerth, kSlab, {{0.45f, 1.65f, -9.2f, -6.4f}}},
        {kAft, 14.3f, kMain, kSlab, {{-0.68f, 0.68f, 1.7f, 4.5f}}},
        {kAft, kCabin, kUpper, kSlab},
        {kFore, 16.8f, kUpper, kSlab},
    };
    return d;
}
inline const std::vector<HullGate>& gates() {
    static const std::vector<HullGate> g{{-1.8f, -0.7f}};
    return g;
}

// A flight of steps: from (x, top) at z, down towards +Z or -Z.
struct Stairs {
    float x, halfWidth, zTop, direction, run; // run per step
    float bottom, top;
    int risers; // the last one is the step onto the deck above
    glm::vec3 step(int i) const { // top centre of step i = 1 .. risers - 1, counted from below
        return {x, bottom + (top - bottom) * static_cast<float>(i) / static_cast<float>(risers), zTop + direction * run * (static_cast<float>(risers - i) - 0.5f)};
    }
};
inline constexpr std::array<Stairs, 6> kStairs{{
    {0.0f, 0.62f, 1.7f, 1.0f, 0.32f, kBerth, kMain, 9},     // hatch: main deck to crew quarters
    {1.05f, 0.55f, -9.2f, 1.0f, 0.29f, kHold, kBerth, 8},   // pantry to hold
    {3.1f, 0.45f, kCabin, 1.0f, 0.3f, kMain, kUpper, 9},    // up to the quarterdeck
    {-3.1f, 0.45f, kCabin, 1.0f, 0.3f, kMain, kUpper, 9},
    {2.55f, 0.42f, kFore, -1.0f, 0.3f, kMain, kUpper, 9},   // up to the foredeck
    {-2.55f, 0.42f, kFore, -1.0f, 0.3f, kMain, kUpper, 9},
}};

// Walls across the ship, with doorways centred at the given x.
struct Bulkhead {
    float z, bottom, top;
    std::vector<float> doors;
};
inline const std::vector<Bulkhead>& bulkheads() {
    static const std::vector<Bulkhead> b{
        {kCabin, kMain, kUpper, {0.0f}},
        {kFore, kMain, kUpper, {1.15f, -1.15f}},
        {kForeEnd, kMain, kUpper, {}},
        {kBerthAft, kBerth, kMain, {}},
        {kPantry, kBerth, kMain, {-1.4f}},
        {kCrew, kBerth, kMain, {1.6f}},
        {kBerthFore, kBerth, kMain, {}},
        {kHoldAft, kHold, kBerth, {}},
        {kHoldFore, kHold, kBerth, {}},
    };
    return b;
}

// Handrails: thin boxes one can't walk through. height above y.
struct Rail {
    glm::vec3 from, to;
};
inline constexpr float kRailHeight = 0.9f;
inline constexpr std::array<Rail, 11> kRails{{
    {{-0.74f, kMain, 2.0f}, {-0.74f, kMain, 4.56f}}, // around the hatch
    {{0.74f, kMain, 2.0f}, {0.74f, kMain, 4.56f}},
    {{-0.74f, kMain, 4.56f}, {0.74f, kMain, 4.56f}},
    {{0.40f, kBerth, -8.9f}, {0.40f, kBerth, -6.4f}},
    {{1.70f, kBerth, -8.9f}, {1.70f, kBerth, -6.4f}},
    {{-2.6f, kUpper, kCabin}, {2.6f, kUpper, kCabin}}, // edges of the raised decks
    {{3.6f, kUpper, kCabin}, {4.3f, kUpper, kCabin}},
    {{-4.3f, kUpper, kCabin}, {-3.6f, kUpper, kCabin}},
    {{-2.08f, kUpper, kFore}, {2.08f, kUpper, kFore}},
    {{3.02f, kUpper, kFore}, {3.7f, kUpper, kFore}},
    {{-3.7f, kUpper, kFore}, {-3.02f, kUpper, kFore}},
}};

// Furniture stands on `at`, its front towards local +Z, its back to the wall at -Z.
enum class Furniture : uint8_t {
    CaptainBed, Bunk, Hammock, SeaChest, Desk, Chair, Stool, ArmChair, TeaTable, Bookshelf, Globe, Rug, Plant, Cat, Stove, Counter, Dresser, MessTable, Bench,
    Barrel, Apples, Crate, Sacks, Toilet, WashStand, Bathtub, TowelRack, Treasure,
};
struct Furnishing {
    Furniture kind;
    glm::vec3 at;
    float yaw = 0.0f;
    int variant = 0;
};
// Collision: half extents and height; height 0 = walk over or through it.
inline glm::vec3 furnitureSize(Furniture kind) {
    using F = Furniture;
    switch (kind) {
    case F::CaptainBed: return {0.80f, 0.62f, 1.10f};
    case F::Bunk: return {0.98f, 1.75f, 0.42f};
    case F::Hammock: return {0.36f, 1.0f, 1.05f};
    case F::SeaChest: return {0.42f, 0.55f, 0.27f};
    case F::Desk: return {0.90f, 0.80f, 0.42f};
    case F::Chair: return {0.24f, 0.46f, 0.24f};
    case F::Stool: return {0.19f, 0.46f, 0.19f};
    case F::ArmChair: return {0.42f, 0.46f, 0.38f};
    case F::TeaTable: return {0.40f, 0.62f, 0.40f};
    case F::Bookshelf: return {0.65f, 1.9f, 0.18f};
    case F::Globe: return {0.25f, 1.1f, 0.25f};
    case F::Plant: return {0.20f, 0.9f, 0.20f};
    case F::Stove: return {0.68f, 1.05f, 0.45f};
    case F::Counter: return {0.90f, 0.90f, 0.31f};
    case F::Dresser: return {0.62f, 1.8f, 0.24f};
    case F::MessTable: return {1.20f, 0.78f, 0.42f};
    case F::Bench: return {1.10f, 0.44f, 0.16f};
    case F::Barrel:
    case F::Apples: return {0.32f, 0.85f, 0.32f};
    case F::Crate: return {0.36f, 0.72f, 0.36f};
    case F::Sacks: return {0.40f, 0.55f, 0.30f};
    case F::Toilet: return {0.42f, 0.50f, 0.32f};
    case F::WashStand: return {0.36f, 0.85f, 0.22f};
    case F::Bathtub: return {0.44f, 0.62f, 0.85f};
    case F::TowelRack: return {0.35f, 1.0f, 0.10f};
    case F::Treasure: return {0.95f, 0.60f, 0.65f};
    default: return {0.0f, 0.0f, 0.0f};
    }
}

inline const std::vector<Furnishing>& furnishings() {
    using F = Furniture;
    constexpr float kPort = -1.5707963f, kStarboard = 1.5707963f, kBack = 3.1415927f; // facing away from that side's wall
    static const std::vector<Furnishing> f{
        // Captain's cabin
        {F::CaptainBed, {2.42f, kMain, -12.0f}, kPort},
        {F::Desk, {-0.8f, kMain, -11.4f}},
        {F::Chair, {-0.8f, kMain, -12.2f}},
        {F::Globe, {-2.5f, kMain, -12.6f}},
        {F::Bookshelf, {-3.62f, kMain, -9.4f}, kStarboard},
        {F::SeaChest, {-3.75f, kMain, -7.7f}, kStarboard, 1},
        {F::Rug, {0.0f, kMain, -7.4f}, 0.0f, 0},
        {F::Rug, {0.8f, kMain, -12.0f}, 0.0f, 3},
        {F::ArmChair, {3.45f, kMain, -8.6f}, -2.0f},
        {F::ArmChair, {3.55f, kMain, -6.6f}, -1.1f},
        {F::TeaTable, {2.5f, kMain, -7.5f}},
        {F::Plant, {-3.75f, kMain, -5.6f}, 0.0f, 0},
        {F::Plant, {-2.9f, kMain, -13.3f}, 0.0f, 1},
        {F::Cat, {0.9f, kMain, -7.0f}, 0.6f, 0},
        // The head (port) and the washroom (starboard), either side of the foremast
        {F::Toilet, {1.15f, kMain, 13.05f}, kBack},
        {F::WashStand, {0.30f, kMain, 11.9f}, kStarboard},
        {F::Plant, {2.55f, kMain, 11.0f}, 0.0f, 1},
        {F::Rug, {1.2f, kMain, 11.9f}, 0.0f, 1},
        {F::Bathtub, {-1.95f, kMain, 11.1f}},
        {F::WashStand, {-0.30f, kMain, 11.9f}, kPort, 1},
        {F::TowelRack, {-1.2f, kMain, 13.3f}, kBack},
        {F::Rug, {-1.0f, kMain, 11.0f}, 0.0f, 2},
        // Crew quarters
        {F::Bunk, {3.18f, kBerth, 2.0f}, kPort, 0},
        {F::Bunk, {3.12f, kBerth, 4.3f}, kPort, 1},
        {F::Bunk, {2.92f, kBerth, 6.6f}, kPort, 2},
        {F::Bunk, {-3.18f, kBerth, 2.0f}, kStarboard, 3},
        {F::Bunk, {-3.12f, kBerth, 4.3f}, kStarboard, 4},
        {F::Hammock, {-2.45f, kBerth, 7.0f}, 0.0f, 0},
        {F::SeaChest, {1.75f, kBerth, 9.15f}, kBack, 0},
        {F::SeaChest, {-1.3f, kBerth, 9.15f}, kBack, 1},
        {F::Rug, {0.0f, kBerth, 7.0f}, 0.0f, 0},
        {F::TeaTable, {0.0f, kBerth, 7.0f}, 0.0f, 1},
        {F::Stool, {0.85f, kBerth, 7.2f}},
        {F::Stool, {-0.75f, kBerth, 6.5f}},
        {F::Stool, {-0.2f, kBerth, 7.9f}},
        {F::Cat, {0.45f, kBerth, 9.0f}, 2.6f, 1},
        {F::Plant, {-2.7f, kBerth, 9.1f}, 0.0f, 0},
        // Galley and mess
        {F::Stove, {3.05f, kBerth, -5.3f}, kPort},
        {F::Counter, {3.30f, kBerth, -3.6f}, kPort, 0},
        {F::Counter, {3.32f, kBerth, -1.7f}, kPort, 1},
        {F::Dresser, {-3.35f, kBerth, -5.1f}, kStarboard},
        {F::Rug, {-1.9f, kBerth, -2.1f}, kStarboard, 4},
        {F::MessTable, {-1.9f, kBerth, -2.1f}, kStarboard},
        {F::Bench, {-2.72f, kBerth, -2.1f}, kStarboard},
        {F::Bench, {-1.08f, kBerth, -2.1f}, kStarboard},
        {F::Apples, {3.15f, kBerth, 0.1f}},
        // Pantry
        {F::Apples, {-2.75f, kBerth, -10.6f}, 0.0f, 1},
        {F::Barrel, {-2.95f, kBerth, -9.8f}},
        {F::Sacks, {-2.95f, kBerth, -8.7f}, kStarboard},
        {F::Crate, {-3.05f, kBerth, -7.2f}, 0.2f, 1},
        {F::Barrel, {2.75f, kBerth, -10.6f}},
        {F::Sacks, {2.95f, kBerth, -9.0f}, kPort},
        {F::Crate, {2.95f, kBerth, -7.4f}, -0.15f},
        // Hold
        {F::Treasure, {0.0f, kHold, 5.0f}, kBack},
        {F::Crate, {1.95f, kHold, -4.0f}, 0.1f},
        {F::Crate, {2.05f, kHold, -3.1f}, -0.2f, 1},
        {F::Barrel, {-2.0f, kHold, -5.2f}},
        {F::Barrel, {-2.1f, kHold, -4.4f}},
        {F::Sacks, {-2.0f, kHold, -2.6f}, kStarboard},
        {F::Crate, {-2.1f, kHold, 1.2f}, 0.3f},
        {F::Barrel, {2.15f, kHold, 1.4f}},
        {F::Barrel, {2.1f, kHold, 2.2f}},
        {F::Cat, {-1.7f, kHold, 3.0f}, 1.2f, 2},
        // On deck
        {F::Barrel, {1.9f, kMain, -4.55f}},
        {F::Apples, {-1.9f, kMain, -4.55f}},
        {F::Plant, {3.7f, kUpper, -5.5f}, 0.0f, 2},
        {F::Plant, {-3.7f, kUpper, -5.5f}, 0.0f, 2},
        {F::Plant, {0.0f, kUpper, -13.2f}, 0.0f, 2},
    };
    return f;
}

} // namespace ocean::galleon_layout
