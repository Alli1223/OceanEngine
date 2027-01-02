#pragma once

#include "engine/boats/BoatType.hpp"
#include "engine/boats/Shipyard.hpp"

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace ocean {

class SeaSurface;
class WorldGenerator;

struct SailState {
    float lowered = 0.0f; // 0 = furled, 1 = full
    float angle = 0.0f;   // radians; positive = the sail faces to port
};

struct GunState {
    float load = 1.0f;     // 0 = just fired, 1 = ready: she comes with a broadside in her guns (boats/Gunnery.hpp)
    float traverse = 0.0f; // radians, towards the bow
    float elevation = 0.0f;
};

struct MooringLine {
    bool tied = false;
    glm::vec3 post{0.0f}; // top of the bollard
    float length = 0.0f;  // of rope between it and the cleat; the crew takes up the slack
};

// Of one rower, with an oar on either side
struct Stroke {
    float port = 0.0f, starboard = 0.0f; // how hard they pull, 1 = ahead, -1 = astern
    float phase = 0.0f;                  // radians: the blade is in the water during the first half
    bool manned = false;
    float idle = 0.0f;                   // seconds since somebody last had them in hand; server only
};
// A rowing boat on a ship's rope, or in her davits (boats/Tender.hpp)
struct TowRope {
    uint16_t ship = 0; // 0 = none
    uint8_t point = 0; // tiePoints()
    float length = 0.0f;
};
struct Hanging {
    uint16_t ship = 0; // 0 = she is in the water
    uint8_t davit = 0;
    bool lowering = false, turned = false; // turned: stern first
    float out = 0.0f;  // metres of the way from the deck to the water
    glm::vec3 slip{0.0f}; // how far she is from where she should hang, in the ship; server only
    glm::quat askew{1.0f, 0.0f, 0.0f, 0.0f};
};

// What a trading ship of the islanders is about (traffic/TradeFleet.hpp).
enum class TradeTask : uint8_t { Unloading, Clearing, Stocking, Loading, Ready, Leaving, Sailing, Waiting, Entering, Count };
struct Trading {
    TradeTask task = TradeTask::Sailing;
    uint8_t good = 0;      // index into itemTypes() + 1; 0 = nothing
    float aboard = 0.0f;   // crates of it on deck; with a fraction, somebody is on their way with one
    float ashore = 0.0f;   // and on the pier next to her
    float side = 1.0f;     // where the pier is: 1 = to port
    int16_t cellX = 0, cellZ = 0; // the island she is bound for, or lies at
    bool alongside() const { return task <= TradeTask::Ready; }
};
inline constexpr uint16_t kFirstPierBoat = 0x80; // rowing boats that lie at the piers, for anybody to borrow
inline constexpr uint16_t kFirstTrader = 0x100; // ids below are the crew's own ships
constexpr bool isTrader(uint16_t boat) { return boat >= kFirstTrader; }
constexpr bool isPierBoat(uint16_t boat) { return boat >= kFirstPierBoat && boat < kFirstTrader; }

inline constexpr uint8_t kPatched = 4; // BoatState::leaks: 0 = sound, 1..3 = a hole of that size
struct Blow {
    glm::vec3 at{0.0f}; // boat space
    float speed = 0.0f; // m/s
};

// Everything there is to know about a boat: the whole state is replicated, the furniture on
// its own (items/Fittings.hpp).
struct BoatState {
    uint16_t id = 0;
    uint16_t type = 0;
    glm::vec3 position{0.0f}; // of the boat-space origin
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 velocity{0.0f}; // of the centre of mass
    glm::vec3 spin{0.0f};     // angular velocity, world space
    float wheel = 0.0f;       // -1 = hard to port .. 1 = hard to starboard
    std::array<SailState, kMaxSails> sails{};
    float cable = 0.0f;       // metres of anchor cable out; 0 = anchor aweigh
    bool dropping = false;    // cable running out
    bool holding = false;     // the anchor is on the sea floor
    glm::vec3 anchor{0.0f};   // where it lies

    std::array<MooringLine, kMaxLines> lines{}; // one per cleat

    std::array<uint8_t, kMaxLeaks> leaks{}; // one per BoatType::leakSites
    float water = 0.0f; // in the hull: 1 = full, then she founders and at 2 she is gone
    float pump = 0.0f;  // radians its handle has worked

    std::array<GunState, kMaxGuns> guns{}; // one per BoatType::guns

    // Of a tender
    std::array<Stroke, kMaxRowers> strokes{};
    TowRope tow;
    Hanging hang;
    uint8_t refit = 0;      // what has been done to her (Shipyard.hpp)
    uint16_t design = 0;    // whose furniture she has (Adventure::addDesign); 0 = that of her family; server only
    uint16_t home = 0;      // the ship she belongs to; server only, like the rest
    std::string owner;      // the name of the player whose ship she is, or nobody's; clients hear of it in the ShipRoll
    float aground = 0.0f;   // seconds she has lain on the beach
    float stray = 0.0f;     // seconds that nobody has been near her
    glm::vec3 strain{0.0f}; // what the rope has pulled at her with since the ship was last told, N s

    // Only the server needs these (boats/Damage.hpp)
    Blow blow;                       // the hardest since the last look at the damage
    float sore = 0.0f, mend = 0.0f; // seconds

    uint8_t bell = 0;    // counts the strokes
    double rung = -1e9;  // when the last one was; server only
    double struck = -1e9; // when a shot last hit her; server only

    Trading trading; // only of the islanders' ships

    std::shared_ptr<const std::vector<Solid>> fitted; // hull and furniture; none = just the hull

    const BoatType& spec() const { return boatTypes()[type]; }
    std::span<const Solid> solids() const { return fitted ? std::span<const Solid>(*fitted) : std::span<const Solid>(spec().solids); }
    glm::vec3 toWorld(glm::vec3 local) const { return position + rotation * local; }
    glm::vec3 toLocal(glm::vec3 world) const { return glm::conjugate(rotation) * (world - position); }
    glm::vec3 velocityAt(glm::vec3 world) const;
    bool awash() const { return water >= 1.1f; } // the sea has her: nobody stays below, nothing holds it out
    float heading() const; // yaw of the bow: it points along (sin, cos)
};

// Physical properties derived from a type's hull shape: columns of displaced
// water, the mass that makes it float at its waterline, inertia, contact points.
struct BoatModel {
    struct Column {
        glm::vec3 bottom; // on the hull, boat space
        float height, area;
    };
    std::vector<Column> columns;
    std::vector<glm::vec3> keelPoints, sidePoints;
    glm::vec3 centreOfMass{0.0f};
    glm::vec3 inertia{1.0f};
    float mass = 1.0f;
    float waterplane = 1.0f; // m^2
    float volume = 1.0f;     // m^3 up to the rim
    float halfLength = 1.0f, halfBeam = 1.0f;
    float lowest = 0.0f; // y of the keel
    float draught = 1.0f; // mean, at rest; at most 1
};
const BoatModel& boatModel(uint16_t type);

// Is a point in boat space more than `margin` outside the rail? (Whatever its height.)
bool overTheSide(const BoatType& type, glm::vec3 local, float margin);

// Rough world-space boxes around a hull, for other boats to bump into.
void appendHullBoxes(const BoatState& boat, std::vector<Solid>& out);

// The other end of a rope that pulls at BoatType::ring.
struct TowLine {
    glm::vec3 post{0.0f}, velocity{0.0f};
    float length = 0.0f;
    std::optional<glm::vec3> haul; // she is not pulled straight there, but walked along by way of this point
};

// Hauled along with warps by her own crew, slowly and with care: into a berth, or off a shoal.
struct Warping {
    glm::vec2 to{0.0f};
    float heading = 0.0f, speed = 1.0f;
};

// By people who stand beside her: off a beach she has run on to.
struct Shove {
    glm::vec2 way{0.0f}; // a direction
    float speed = 0.0f;  // as fast as they can walk her there
};

struct BoatEnvironment {
    const SeaSurface& sea; // at the time of the step
    const WorldGenerator& world;
    std::span<const Solid> solids; // docks and the like nearby
    const TowLine* tow = nullptr;
    const Warping* warping = nullptr;
    const Shove* shove = nullptr;
};
// Advances the rigid body: buoyancy, drag, sails, rudder, anchor, mooring lines, grounding.
void stepBoat(BoatState& boat, const BoatEnvironment& env, float dt);
inline constexpr float kBoatStep = 1.0f / 120.0f;

// How to set a sail. wind: where it blows to, x and z.
float bestSailAngle(const BoatState& boat, size_t sail, glm::vec2 wind);
struct SailTrim {
    float fill = 0.0f;  // of the wind that a sail square to it would catch
    float reach = 0.0f; // the same if it were set as well as it can be; about 0 = too close to the wind
    float set = 0.0f;   // 1 = just right, 0 = far off: gives BoatType::trimBonus
};
SailTrim sailTrim(const BoatState& boat, size_t sail, glm::vec2 wind);

// A person working a station. axes: x = right, y = forward, -1..1.
// Helm: x turns the wheel. Sail: y raises (+) and lowers (-), x swings the yard.
// Oars: y rows ahead (+) or astern (-), x turns her.
// Cannon: x trains it, y raises (+) and lowers (-) the muzzle. Loading and firing: boats/Gunnery.hpp.
// Anchor: y heaves in (+) or, with the anchor up, lets it go (-).
void operateStation(BoatState& boat, const StationSpec& station, glm::vec2 axes, float dt);

BoatState interpolateBoats(const BoatState& a, const BoatState& b, float t, float dt);
BoatState extrapolateBoat(const BoatState& a, float dt);

} // namespace ocean
