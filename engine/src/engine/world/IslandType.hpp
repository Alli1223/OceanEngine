#pragma once

#include "engine/world/Props.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Data model of an island type. To add a new kind of island:
//   1. write a function returning an IslandType (see islands/Tropical.cpp),
//   2. list it in defaultIslandTypes() (IslandType.cpp).
// Terrain, planting, wildlife, villages, ground colours and the settings window
// are all driven by this data. New plants, buildings and animals are added in
// PropCatalog.cpp; new one-off landmarks in IslandFeatures.cpp.
namespace ocean {

struct Range {
    float min = 0.0f, max = 1.0f;
};
struct IntRange {
    int min = 0, max = 0;
};

// How much grows on an island. Independent of its type (climate).
enum class IslandCover : uint8_t { Barren, Sparse, Wooded, Forest, Count };
inline constexpr size_t kIslandCoverCount = static_cast<size_t>(IslandCover::Count);
struct IslandCoverInfo {
    const char* name;
    float forest; // fraction of the land under trees
    float plants; // density of undergrowth and grass
};
inline constexpr std::array<IslandCoverInfo, kIslandCoverCount> kIslandCovers{{
    {"barren", 0.0f, 0.0f},
    {"sparse", 0.16f, 0.6f},
    {"wooded", 0.50f, 1.0f},
    {"dense forest", 0.93f, 1.0f},
}};

struct TerrainShape {
    Range peak{14.0f, 40.0f};       // hill height for a 150 m island, metres
    Range beachWidth{12.0f, 22.0f}; // metres
    float ridges = 0.5f;            // 0 = rolling hills, 1 = sharp ridges
    float roughness = 0.6f;         // small-scale bumps
    float coastWarp = 0.32f;        // irregularity of the coastline
    float cliffs = 0.2f;            // fraction of the coast that is cliffs instead of beach
    Range cliffHeight{5.0f, 10.0f};
    IntRange bays{1, 3};       // wide, open
    IntRange coves{1, 2};      // round, sheltered, narrow mouth
    IntRange peninsulas{0, 2};
    IntRange islets{0, 3};
    float crater = 0.0f;   // 1 = the hills are a volcano: a cone with lava in its crater, and streams of it down to the sea
    float terraces = 0.0f; // the hills climb in steps of this many metres; 0 = smoothly
};

// Linear colours. GPU layout: shaders/terrain.frag (GroundPalette).
struct GroundPalette {
    glm::vec3 sand{0.56f, 0.48f, 0.35f};
    glm::vec3 grassDark{0.065f, 0.14f, 0.035f};
    glm::vec3 grassLight{0.14f, 0.21f, 0.06f};
    glm::vec3 forestFloor{0.13f, 0.11f, 0.05f};
    glm::vec3 bare{0.33f, 0.27f, 0.18f}; // trails, and the inland ground of barren islands
    glm::vec3 rock{0.27f, 0.25f, 0.23f};
    glm::vec3 seabed{0.42f, 0.38f, 0.29f};
};

enum class Habitat : uint8_t {
    Forest,   // under the trees
    Edge,     // where forest meets open ground
    Open,     // glades and meadows
    Anywhere,
    Steep,    // rocky slopes, thinly elsewhere
};
enum class FloraGroup : uint8_t { Tree, Plant, Rock, Marine }; // for the global density settings

struct FloraVariant {
    PropKind kind;
    float weight = 1.0f;
};

// One layer of planting: a jittered world-space grid with a probability that
// depends on the ground.
struct FloraLayer {
    std::string name;
    FloraGroup group = FloraGroup::Plant;
    Habitat habitat = Habitat::Anywhere;
    std::vector<FloraVariant> variants;
    float spacing = 4.0f;           // grid size, metres
    float density = 0.5f;           // chance per grid cell in ideal conditions
    Range height{1.3f, 1000.0f};    // metres above the sea (negative = under water)
    float minFlatness = 0.75f;      // y of the ground normal
    Range scale{0.8f, 1.2f};
    float patchiness = 0.0f;        // 0 = even, 1 = only in patches...
    float patchSize = 25.0f;        // ...of about this size
    float rarity = 0.0f;            // up to 0.3: how much less of the ground its patches cover
    std::string within;             // another layer: grows in the patches of that one instead of its own...
    std::vector<std::string> outside; // ...and not in those of these
    float sink = 0.05f;             // pushed into the ground (times scale)
    float slopeAlign = 0.0f;        // 0 = upright, 1 = perpendicular to the ground
    bool leansSeaward = false;
    bool afloat = false;            // lies in the water, not on the sea bed; clear of harbours
};

enum class Behaviour : uint8_t {
    Circle, // birds wheeling in a flock
    School, // swimming around a point under water
    Breathe, // the same, but comes up for air now and then
    Hover,  // insects drifting around plants
    Walk,   // wandering and grazing on land
    Leap,   // jumping through the surface offshore
};
enum class ActiveTime : uint8_t { Always, Day, Night };

struct WildlifeSpec {
    std::string name;
    PropKind kind = PropKind::Seagull;
    Behaviour behaviour = Behaviour::Circle;
    ActiveTime active = ActiveTime::Always;
    IntRange groups{1, 3};         // on an island of 150 m radius; scales with its area
    IntRange groupSize{4, 10};
    Range height{1.5f, 1000.0f};   // of the ground they live on (or depth under water)
    Habitat habitat = Habitat::Anywhere;
    float range = 15.0f;           // metres the group spreads out
    float speed = 1.0f;            // m/s
    Range altitude{10.0f, 25.0f};  // flying: above the ground (or the hilltop for Circle)
    Range scale{0.85f, 1.15f};
    float wingRate = 0.0f;         // wing or flipper beats, radians per second (0 = none)
    float bounce = 0.0f;           // walking: hops this high (metres)
    float lift = 0.0f;             // walking: the middle of its body above the ground (metres)
    bool sideways = false;         // walks like a crab
    bool needsPlants = true;       // absent from barren islands
    float viewDistance = 200.0f;
};

struct VillageStyle {
    std::vector<PropKind> landmarks;   // one of each, nearest the square, as far as there is room: a tavern, a shop
    std::vector<FloraVariant> houses;  // the rest (HouseType.hpp)
    PropKind centrepiece = PropKind::Well;
    bool campfire = true;
    PropKind streetLight = PropKind::Lantern;
    std::vector<PropKind> market;      // around the square: stalls, carts
    std::vector<PropKind> gardens;     // beside the front door
    std::vector<PropKind> clutter;     // barrels, laundry, ... along the sides of the houses
    bool festoons = true;              // strings of lights and bunting over the square
    PropKind pole = PropKind::FestoonPole;                                     // what they hang from
    std::array<PropKind, 2> strings{PropKind::StringLights, PropKind::BuntingLine}; // 8 m each
    PropKind gate = PropKind::Count;   // stands across the way from the pier
    bool beachedBoat = true;           // a rowing boat pulled up on the sand
};

struct LayoutContext;
// A landmark placed at most once per island by a function (IslandFeatures.hpp).
struct IslandFeature {
    std::string name;
    float chance = 0.3f;
    void (*build)(LayoutContext&) = nullptr;
    bool wild = false; // only on islands without a village
};

// What drifts through the air when the weather is fair.
enum class Air : uint8_t { Clear, Snow, Petals, Ash };

struct IslandType {
    std::string id;   // stable, for --world type=...
    std::string name;
    float weight = 1.0f; // relative frequency
    TerrainShape terrain;
    GroundPalette ground;
    float woods = 0.0f; // 0 to 1: how far its forests spread beyond what is usual for the cover of an island
    std::vector<FloraLayer> flora;
    std::vector<WildlifeSpec> wildlife;
    VillageStyle village;
    std::vector<IslandFeature> features;
    float warmth = 0.5f;  // 0 = cold water around it, 1 = warm: which fish there are
    bool snow = false;    // lies on everything, and falls instead of rain
    Air air = Air::Clear;
    std::vector<std::string_view> names; // the first half of what some of them are called (IslandName.cpp)
};

IslandType tropicalIsland();
IslandType temperateIsland();
IslandType volcanicIsland();
IslandType snowyIsland();
IslandType cherryIsland();
std::vector<IslandType> defaultIslandTypes();

} // namespace ocean
