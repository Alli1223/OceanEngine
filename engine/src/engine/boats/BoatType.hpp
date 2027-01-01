#pragma once

#include "engine/world/Furniture.hpp"
#include "engine/physics/Solids.hpp"
#include "engine/world/Props.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vector_relational.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

// Data model of a boat type. To add a new kind of boat:
//   1. write a function returning a BoatType (see types/Sloop.cpp), with meshes
//      for its parts (world/meshes/Boats.cpp, PropCatalog.cpp),
//   2. list it in boatTypes() (BoatType.cpp).
// Mass, buoyancy, stability, hull collision, the hole the hull makes in the
// rendered water, controls and networking all follow from this data.
//
// Boat space: +Z is the bow, +Y up, +X port (left); y = 0 is the waterline at rest.
namespace ocean {

inline constexpr size_t kMaxSails = 5;
inline constexpr size_t kMaxLines = 4; // mooring lines
inline constexpr size_t kMaxLeaks = 8;
inline constexpr size_t kMaxGuns = 12;
inline constexpr size_t kMaxRowers = 2;

struct HullSection {
    float z;
    float halfBeam; // at the rim
    float keel;     // y of the lowest point
    float rim;      // y of the top of the bulwark
};
struct HullShape {
    std::vector<HullSection> sections; // stern to bow
    float fullness = 0.4f;             // cross-section: small = boxy, 1 = V-shaped

    HullSection at(float z) const;             // smooth in between
    float halfWidth(float z, float y) const;   // outer skin; 0 above, below, ahead or behind
    float zMin() const { return sections.front().z; }
    float zMax() const { return sections.back().z; }
};

struct SailSpec {
    glm::vec3 mast{0.0f};        // where the yard crosses the mast
    float share = 1.0f;          // of the boat's total sail power
    float maxAngle = 1.05f;      // the yard swings this far either way, radians
    float hoistSpeed = 0.28f, turnSpeed = 0.7f; // per second
    // The ropes that turn it: from the ends of the yard to the rail, port side (starboard is the mirror image)
    float yardHalf = 0.0f; // 0 = none to be seen
    glm::vec3 brace{0.0f};
    // Fore-and-aft instead of square: it swings about the mast to the lee side, as PartMotion::Boom shows.
    // `mast` is then where the boom meets the mast, and a sheet leads from the boom to the deck.
    float boom = 0.0f; // from the mast to where the sheet is made fast; 0 = a square sail
    glm::vec3 sheet{0.0f};
};

enum class StationKind : uint8_t { Helm, Sail, Anchor, Pump, Cannon, Oars };
struct StationSpec {
    StationKind kind = StationKind::Helm;
    glm::vec3 stand{0.0f}; // feet of the person using it
    float facing = 0.0f;   // yaw, 0 = towards the bow
    uint32_t index = 0;    // which sail, gun or rower
};

// A pair of davits, which hold a rowing boat (boats/Tender.hpp).
struct DavitSpec {
    glm::vec3 stowed{0.0f}; // of the boat on deck
    float post = 0.0f;      // x of what they turn on, at the rail
};

struct LadderSpec {
    glm::vec3 foot{0.0f}; // just outside the hull, under water
    float top = 1.0f;     // height of the deck it leads to
    glm::vec2 inward{1.0f, 0.0f}; // direction to step off at the top
    // Up the rigging, from the rail to a crow's nest: taken with "use", and one can stop half way.
    bool rigging = false;
    glm::vec2 lean{0.0f}; // it is not upright: x and z per metre climbed
    float step = 0.95f;   // how far inwards the top step goes

    glm::vec3 at(float y) const { return {foot.x + lean.x * (y - foot.y), y, foot.z + lean.y * (y - foot.y)}; }
};
// Round a mast, high up. The best place to look out from (items/Lookout.hpp).
struct CrowsNest {
    glm::vec3 floor{0.0f}; // its centre, where one stands
    float radius = 1.0f, rail = 0.85f, mast = 0.12f; // mast: radius there
    std::vector<float> shrouds{}; // z of their feet along the rail, relative to the mast; one climbs the middle one
};

// Visible pieces and what moves them. Those of a boom are modelled along +X, the foot of the sail at y = 0:
// Boom only swings, BoomSail is hoisted from there, BoomFurled is the bundle that is left on it.
enum class PartMotion : uint8_t { Fixed, Wheel, Rudder, Yard, SailCloth, Capstan, Anchor, Flag, Pump, Compass, Course, Bell, Boom, BoomSail, BoomFurled, Gun, GunCarriage, Oar, Davit };
struct PartSpec {
    PropKind mesh;
    PartMotion motion = PartMotion::Fixed;
    glm::vec3 pivot{0.0f};
    uint32_t index = 0; // which sail, gun, davit, or oar: 2 * rower + side
    float yaw = 0.0f, scale = 1.0f;
    float tilt = 0.0f; // towards the stern, for things to be read from the helm
};

// A cannon at the rail, worked from its station (boats/Gunnery.hpp).
struct GunSpec {
    glm::vec3 trunnion{0.0f}; // what the barrel turns on, when it is run out
    float side = 1.0f;        // 1 = it points to port, -1 = to starboard
    float maxTraverse = 0.22f, lowest = -0.07f, highest = 0.26f; // radians
};

// Enclosed space the whole width of the hull: dry, dim, and out of the rain.
struct Room {
    float zMin, zMax, yMin, yMax;
};
struct CabinLight { // burns by day too
    glm::vec3 position{0.0f};
    float intensity = 1.0f, radius = 6.5f, flicker = 0.2f;
};

// A place where the planks can give way, seen from inside. normal: into the ship.
struct LeakSite {
    glm::vec3 position{0.0f}, normal{0.0f, 1.0f, 0.0f};
};
// Where the water that comes in gathers, and what it does to her (boats/Damage.hpp).
struct Flood {
    float zMin = 0.0f, zMax = 0.0f;
    float floor = 0.0f, depth = 1.0f; // y when dry, and how deep it gets before she founders. Keep heads above it.
    float seconds = 240.0f;           // for the smallest hole to fill her
    float buckets = 14.0f;            // to empty her
    float pumpSeconds = 60.0f;        // the same for one person at the pump, if she has one
    float settle = 0.6f;              // weight of the water when full, as metres of draught at the waterline
};

// How a ship is painted and furnished. Same ship underneath.
enum class ShipStyle : uint8_t {
    Wooden,  // weathered oak, linen, iron and brass
    Cute80s, // bright paint, tiles and hearts
};

// A room to live in, seen as a box
struct Cabin {
    std::string name;
    glm::vec3 lo{0.0f}, hi{0.0f};
    bool holds(glm::vec3 p) const { return glm::all(glm::greaterThanEqual(p, lo)) && glm::all(glm::lessThanEqual(p, hi)); }
    glm::vec3 middle() const { return {0.5f * (lo.x + hi.x), lo.y, 0.5f * (lo.z + hi.z)}; }
};

// How much she can carry of what she lives on (items/Stores.hpp)
struct Stockpile {
    uint16_t food = 0, wood = 0; // meals, planks
    uint16_t of(size_t kind) const { return kind == 0 ? food : wood; }
};

struct BoatType {
    std::string family;    // types that are the same ship in another style share this
    std::string id, name;
    std::string about; // for those who choose a ship
    bool bare = false; // delivered with empty rooms; there is another that is the same ship furnished
    HullShape hull;

    // Handling
    float centreOfMass = -0.75f; // y; lower = stiffer (ballast)
    float rollDamping = 1.1f, pitchDamping = 3.0f; // per second
    float heaveDamping = 1.8f;  // per second; how closely she follows the sea up and down
    float flare = 4.0f;         // extra lift where the hull is pushed below its waterline
    float slam = 0.25f;         // resistance to dropping into the water
    float topSpeed = 9.0f;      // m/s, all sails full and set to a 7.5 m/s wind
    float acceleration = 0.7f;  // m/s^2, from standstill
    float drift = 0.35f;        // share of the speed the sails give without any help from the wind
    float turnRate = 0.36f;     // rad/s at speed
    float wheelSpeed = 0.65f;   // full lock per second
    float trimBonus = 0.18f;    // extra drive from a sail that is set just right (sailTrim)
    float heel = 0.12f;         // sideways push of the wind relative to the drive
    float toughness = 1.0f;     // how much harder a blow has to be to hole her; iron is tougher than oak

    bool tender = false;        // a rowing boat that belongs to a ship: nobody chooses her to go to sea in
    glm::vec3 ring{0.0f};       // of a tender: where her rope is made fast
    std::vector<DavitSpec> davits;

    std::vector<SailSpec> sails;
    glm::vec3 hawse{0.0f};      // where the anchor cable leaves the hull
    float cableSpeed = 7.0f, raiseSpeed = 2.4f, maxCable = 80.0f; // m/s, m/s per person, m

    std::vector<glm::vec3> cleats; // on the rail, one mooring line each; at most kMaxLines

    std::vector<Solid> solids;  // decks, bulwarks, masts
    std::vector<LadderSpec> ladders;
    std::vector<CrowsNest> nests;
    std::vector<StationSpec> stations;
    std::optional<glm::vec4> crewBoard; // its foot on deck and which way it faces: who does what aboard (addCrewBoard)
    std::optional<glm::vec4> manifest;  // likewise: what she has aboard (addManifest)
    Stockpile stockpile;
    std::optional<glm::vec3> bell; // what it swings from: rung with "use" (addBell)
    std::vector<glm::vec3> spawns;
    std::vector<PartSpec> parts;
    std::vector<glm::vec3> lanterns;
    std::vector<CabinLight> cabinLights;
    std::vector<Furnishing> furnishings; // what she is delivered with; people move it about
    std::vector<Room> rooms;    // at most kHullRooms
    std::vector<Cabin> cabins;  // for the crew, one each, if there is one for everybody; none = they share the bunks
    std::vector<LeakSite> leakSites; // at most kMaxLeaks; none = she can't be holed
    Flood flood;
    std::vector<GunSpec> guns; // at most kMaxGuns; addCannon()
    // Ships of the islanders (traffic/TradeFleet.hpp)
    float trade = 1.0f;           // how common she is among those who trade; 0 = never seen there
    std::vector<glm::vec3> cargo; // on deck, where they stow their goods, in this order
};

struct DeckHole { // for stairs
    float xMin, xMax, zMin, zMax;
};
struct DeckLevel {
    float zMin, zMax, y;
    float thickness = 0.6f; // of the collision slab; keep it thin where people walk below
    std::vector<DeckHole> holes = {};
};
// The parts of a deck between z0 and z1, |x| < width, that are not holes: calls piece(xMin, xMax, zMin, zMax).
template <class F> void deckPieces(const DeckLevel& deck, float z0, float z1, float width, F&& piece) {
    std::vector<float> zs{z0, z1};
    for (const DeckHole& h : deck.holes)
        for (const float z : {h.zMin, h.zMax})
            if (z > z0 + 1e-4f && z < z1 - 1e-4f) zs.push_back(z);
    std::sort(zs.begin(), zs.end());
    for (size_t i = 0; i + 1 < zs.size(); ++i) {
        const float mid = 0.5f * (zs[i] + zs[i + 1]);
        float x = -width;
        std::vector<DeckHole> open;
        for (const DeckHole& h : deck.holes)
            if (mid > h.zMin && mid < h.zMax) open.push_back(h);
        std::sort(open.begin(), open.end(), [](const DeckHole& a, const DeckHole& b) { return a.xMin < b.xMin; });
        for (const DeckHole& h : open) {
            if (h.xMin > x) piece(x, std::min(h.xMin, width), zs[i], zs[i + 1]);
            x = std::max(x, h.xMax);
        }
        if (x < width) piece(x, width, zs[i], zs[i + 1]);
    }
}
struct HullGate { // opening in the bulwark on both sides
    float zMin, zMax;
};
// Collision for a hull: decks filling it at the given levels (lowest first where they lie
// above each other), and its skin up to the rim.
void addHullSolids(BoatType& type, const std::vector<DeckLevel>& decks, const std::vector<HullGate>& gates);

// The nest, its floor and rail to stand in, and the way up on both sides.
void addCrowsNest(BoatType& type, const CrowsNest& nest);
// A shroud of hers: from the rail to the edge of the nest. offset: z of its foot relative to the mast.
struct Shroud {
    glm::vec3 foot, head;
};
Shroud shroudOf(const HullShape& hull, const CrowsNest& nest, float side, float offset);
// The compass on its stand, to starboard of a wheel at z.
void addCompass(BoatType& type, float deck, float wheelZ);
// A bell in its little belfry, across the deck at `foot`.
void addBell(BoatType& type, glm::vec3 foot);
// The board with everybody's name and task on it.
void addCrewBoard(BoatType& type, glm::vec3 foot, float yaw);
// The board with the list of what she has aboard.
void addManifest(BoatType& type, glm::vec3 foot, float yaw);

// A cannon that looks out through the bulwark at z, on this deck, with the place to work it from.
void addCannon(BoatType& type, float deck, float z, float side);

// On the inside of the skin.
LeakSite leakInSide(const HullShape& hull, float z, float y, float side);

BoatType sloop();
BoatType galleon(ShipStyle style = ShipStyle::Wooden);
BoatType barge();
BoatType junk();
BoatType warGalleon();
BoatType greatBritain();
BoatType royalClipper(bool furnished = true);
BoatType rowboat();
// Every boat type in the game, tenders last. The index is what goes over the network.
const std::vector<BoatType>& boatTypes();
std::span<const BoatType> shipTypes(); // without the tenders
uint16_t tenderType();

} // namespace ocean
