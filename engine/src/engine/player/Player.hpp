#pragma once

#include "engine/boats/Boat.hpp"
#include "engine/items/Pack.hpp"

#include <glm/vec3.hpp>

#include <cstdint>
#include <functional>
#include <span>

namespace ocean {

enum class Tool : uint8_t; // engine/items/ItemType.hpp
enum class Handling : uint8_t; // engine/combat/Weapons.hpp
struct Arsenal;
class SeaSurface;
class WorldColliders;
class WorldGenerator;

namespace buttons {
inline constexpr uint16_t Jump = 1, Run = 2;
// One-shot: set in a single input when the key goes down.
inline constexpr uint16_t Use = 4;     // take or leave the nearest station
inline constexpr uint16_t Return = 8;  // back aboard the boat
inline constexpr uint16_t Refloat = 16; // put a stranded boat back where it started
inline constexpr uint16_t Grab = 32;  // act on PlayerInput::target: pick up, talk to; 0 = put down what is carried
inline constexpr uint16_t Order = 128; // PlayerInput::target says what: buy, take out of the store, ... (items/Adventure.hpp)
inline constexpr uint16_t Act = 64;    // held: use the tool in hand, or throw what is carried
inline constexpr uint16_t Aim = 256;   // held: along the sights, or a blade up as a guard
inline constexpr uint16_t Dive = 512;  // held, in the water: down. Jump: up
} // namespace buttons

inline constexpr float kPlayerStep = 1.0f / 60.0f;

inline constexpr float kLungs = 45.0f, kHelmetLungs = 150.0f; // seconds under water, without and with a diving helmet
inline constexpr float kLastGasp = 7.0f; // after that they are only carried up; so many seconds later somebody comes to the rescue

// What a person does during one step. The same input produces the same movement
// on the client (prediction) and on the server (truth).
struct PlayerInput {
    uint32_t sequence = 0;
    double viewTime = 0.0; // sea time the player saw while pressing the keys
    uint16_t frame = 0;    // boat that yaw is relative to, 0 = the world
    float yaw = 0.0f, pitch = 0.0f; // yaw 0 looks along +Z (or the bow)
    float moveX = 0.0f, moveY = 0.0f; // right, forward: -1..1
    uint16_t buttons = 0;
    uint8_t tool = 0;    // Tool the player wants in their hands
    uint8_t weapon = 0;  // which one, if that is a weapon, a lantern or an instrument: index into weapons(), lanterns() or instruments()
    uint8_t turn = 0;    // how what they carry is turned, in steps (items/Fittings.hpp)
    uint16_t target = 0; // for Grab: the id of an item, or kTownsperson + the number of somebody in the village; for Use: Gear
    glm::vec2 mark{0.0f}; // with an Order about the chart, or an island of one's own: where
    float height = 0.0f, angle = 0.0f; // likewise: how high, and facing where (homestead/Homesteads.cpp)
    uint16_t extra = 0;                // likewise: which piece, or what kind of one
};

// With Use, PlayerInput::target can say what for, if several things are in reach. Any: what comes first.
enum class Gear : uint16_t { Any, Tender, Mooring, Rigging, Bell, Station, Rope };
inline bool usesGear(const PlayerInput& in, Gear gear) { return (in.buttons & buttons::Use) && (in.target == static_cast<uint16_t>(Gear::Any) || in.target == static_cast<uint16_t>(gear)); }

inline constexpr uint16_t kTownsperson = 0x8000;
inline constexpr uint16_t kVillager = 0xc000; // the same for those who go about their day

enum class PlayerMode : uint8_t { Walk, Swim, Climb };

// Aboard, position and velocity are in the boat's space: people move with the
// boat exactly, whatever the sea does to it.
struct PlayerState {
    uint16_t boat = 0; // 0 = in the world
    glm::vec3 position{0.0f}; // of the feet
    glm::vec3 velocity{0.0f};
    float yaw = 0.0f, pitch = 0.0f;
    PlayerMode mode = PlayerMode::Walk;
    bool grounded = false;
    int8_t station = -1; // index into BoatType::stations
    uint8_t ladder = 0;
    uint8_t carrying = 0; // index into itemTypes() + 1; 0 = nothing. The server decides.
    Tool tool{};
    uint8_t held = 0;  // which lantern or instrument, if the tool is one
    Pack pack;         // the server decides
    uint16_t ship = 0; // whose crew they are in: the ship they come back to. The server decides
    bool acting = false; // digging, for example
    bool bucketFull = false; // the server decides
    uint8_t canful = 0;      // fields there is water for in the watering can (homestead/Crop.hpp); the server decides
    // Sitting, lying or busy at a piece of furniture: index into uses() + 1 (items/Uses.hpp). The
    // server says who gets the place; getting up again needs nobody's leave.
    uint8_t use = 0;
    float useYaw = 0.0f;   // of the body: they can look around
    glm::vec3 rise{0.0f};  // where they stood before, and will again
    // Fishing (fishing/Fishing.hpp). The server decides about all but the charge.
    uint8_t rod = 0;       // RodKind + 1; 0 = none. It hangs on their back while Tool::Rod is not in hand
    uint8_t bobber = 0;    // BobberKind
    bool lineOut = false;
    float charge = 0.0f;   // of a cast, 0..1; -1 = the button has to be let go of first. At a stove: 1 = done
    float fed = 0.0f;      // seconds a good meal still lasts: quicker on their feet, and stronger
    // With Tool::Weapon (combat/Weapons.hpp)
    uint8_t weapon = 0;     // index into weapons()
    Handling handling{};
    float ready = 0.0f;     // how far the hands are with that, 0..1
    float pull = 0.0f;      // how far a bow was drawn when it was last let go
    uint16_t loaded = 0;    // a bit for every weapon
    // In the sea
    bool under = false;     // swims where they look, not along the surface
    float air = kLungs;     // seconds left; < 0: nothing left
    uint8_t salvo = 0;      // goes up whenever something goes off; never 0 again
    bool aiming = false;
    bool trigger = false;   // was held during the last step
};

struct PlayerEnvironment {
    std::span<const BoatState> boats; // at the input's view time
    SeaSurface& sea;                  // set to the input's view time
    const WorldGenerator& world;
    const WorldColliders& colliders;
    std::function<bool(uint16_t boat, int station)> stationTaken; // by somebody else
    const Arsenal* arsenal = nullptr; // the crew's weapons
    float lungs = kLungs;
};

void stepPlayer(PlayerState& player, const PlayerInput& input, const PlayerEnvironment& env, float dt);
// They will be fetched out of the water at the next step.
inline bool faints(const PlayerState& p) { return p.air <= -kLastGasp; }
void placeOnBoat(PlayerState& player, const BoatState& boat, size_t spawn);

const BoatState* findBoat(std::span<const BoatState> boats, uint16_t id);
// The one they come back to: that of their crew, or the flagship if the sea has her. None if it has both
const BoatState* shipOf(const PlayerState& player, std::span<const BoatState> boats);
// Station within reach, or -1.
int reachableStation(const PlayerState& player, const BoatState& boat);
// Rigging to climb that they stand at and look towards, or the way down from a crow's nest: index into BoatType::ladders, or -1.
int reachableRigging(const PlayerState& player, const BoatState& boat);
// Standing at the ship's bell, looking at it, hands free?
bool reachableBell(const PlayerState& player, const BoatState& boat);

// Feet position and heading in world space.
struct PlayerPose {
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
};
PlayerPose worldPose(const PlayerState& player, std::span<const BoatState> boats);
// The same person expressed relative to another boat (0 = the world).
void changeFrame(PlayerState& player, uint16_t boat, std::span<const BoatState> boats);

inline constexpr float kEyeHeight = 1.6f;

} // namespace ocean
