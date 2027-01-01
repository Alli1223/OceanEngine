#pragma once

#include "engine/boats/Boat.hpp"
#include "engine/characters/Appearance.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// People who can be hired to work on the ship: who they are, what they are told to do, what they
// say. This is what client and server both know; how they go about it is in CrewMind.hpp.
//
// Another character: a Temper, a row in tempers() (Crew.cpp) and their lines in CrewTalk.cpp.
// Another task: a CrewTask with a row in crewTasks(), and a case in CrewMind::think().
namespace ocean {

struct Fitting;
struct PlayerState;
struct SimulationWorld;

inline constexpr size_t kMostHands = 8, kMostCastaways = 2, kMostBodies = kMostHands + kMostCastaways;
inline constexpr uint8_t kFirstHand = 200, kFirstCastaway = kFirstHand + kMostHands; // PlayerSnapshot::id: they are people like the players, numbered from here
constexpr bool isHand(uint8_t player) { return player >= kFirstHand && player < kFirstHand + kMostBodies; }
constexpr bool isCastaway(uint8_t player) { return player >= kFirstCastaway && isHand(player); }

enum class CrewTask : uint8_t { Relax, Navigate, Sails, Galley, Lookout, Carpenter, Gunner, Shore, Mate, Count };
inline constexpr size_t kCrewTasks = static_cast<size_t>(CrewTask::Count);
struct CrewTaskInfo {
    const char *id, *name, *about;
};
const CrewTaskInfo& crewTask(CrewTask task);

enum class Temper : uint8_t { Sunny, Grump, Dreamer, Rascal, OldSalt, Timid, Glutton, Peacock, Count };
struct TemperInfo {
    const char *id, *name, *about;
    std::array<uint8_t, kCrewTasks> knack; // 1..3: how good they are at each task
    float mischief;  // how often they get up to something, per quarter of an hour when neither happy nor sad
    float cheer;     // how happy they are when nothing is the matter, 0..1
    float pace;      // of their walk
    float appetite;  // how quickly they get hungry
    uint16_t price;  // gold, to sign on
};
const TemperInfo& temperInfo(Temper temper);
// How two of them get on: 1 friends, -1 they can't stand each other, 0 neither
int bond(Temper a, Temper b);

// What they are up to when they should be working
enum class Mischief : uint8_t { None, Nap, Bell, Raid, Alarm, Count };
// What they are doing at the moment: for the board
enum class CrewDoing : uint8_t { Idle, ComingAboard, CastingOff, Weighing, Setting, Steering, Anchoring, WaitingForMark, WaitingForCaptain, HelmTaken, Trimming, Furling,
                                 Fishing, Cooking, Stowing, LarderFull, Climbing, LookingOut, Eating, Sleeping, Strolling, Resting, Misbehaving, Plank, Overboard,
                                 Patching, Bailing, Pumping, AllSound, Loading, GunsReady, Firing, Following, Digging, Carrying, Gathering, Chatting, Quarrelling, Sulking, Playing, Dancing, Striking, Castaway,
                                 Retiring, Starving, Dining, Mooring, Count };
const char* doingWords(CrewDoing doing);

// Something they say, over their heads for everybody to read.
enum class CrewTopic : uint8_t { Hired, Task, Idle, Hungry, Meal, NoFood, Storm, Sight, Mischief, Scolded, PlankPlea, LastWords, NoMark, SettingOff, Arrived, HelmTaken, Caught, FoodReady, Greeting, Shocked,
                                 Learned, Chat, Quarrel, Leak, Mended, Fire, Ashore, Heave, Song, Wish, WishDone, Praised, Unpaid, Paid, Mutiny, Peace, Sorry, Angry, Tired, Starving, Dinner, Plate, Docked, HarbourFull, PierTooSmall, NoWay, Sails, Count };
struct CrewSaying {
    CrewTopic topic = CrewTopic::Idle;
    uint8_t about = 0;  // the CrewTask, SightKind or Mischief it is about, or how much sail
    uint8_t pick = 0;   // which of their lines
    double until = 0.0; // sea time
};
inline constexpr double kSayingSeconds = 5.5;
std::string crewLine(Temper temper, const CrewSaying& saying);

// Something they would love to see or do. Whoever has it granted is happy for a long time, and better at their work.
struct CrewWish {
    enum class Kind : uint8_t { None, Islands, Village, Whales, Treasure, Count } kind = Kind::None;
    uint8_t what = 0;    // Islands: index into WorldParams::types
    glm::vec2 at{0.0f};  // Village: the middle of its island
    double until = 0.0;  // sea time
};
std::string wishWords(const CrewWish& wish, const WorldGenerator& world); // "wants to ..."

struct Hand {
    uint8_t id = kFirstHand;
    uint32_t key = 0; // of the notice they came by
    std::string name;
    Temper temper = Temper::Sunny;
    Appearance look;
    CrewTask task = CrewTask::Relax;
    CrewDoing doing = CrewDoing::ComingAboard;
    Mischief mischief = Mischief::None;
    uint8_t mood = 70;    // 0..100
    uint8_t hunger = 0;   // 0..100, and hungry from 60
    uint8_t tired = 0;    // 0..100: with that they go to bed, whatever they have been told to do
    uint8_t strikes = 0;  // how often they have misbehaved, less what is forgotten
    CrewSaying saying;
    std::array<uint8_t, kCrewTasks> practice{}; // 0..100, at each task
    CrewWish wish;

    int stars(CrewTask task) const; // 1..5: what they brought with them, and what they have learned aboard
    const TemperInfo& character() const { return temperInfo(temper); }
};
// What the crew wears: their own things, or all the same.
struct Uniform {
    uint8_t style = 0, dye = 0; // of uniforms(), of the colours for clothes
    bool operator==(const Uniform&) const = default;
};
std::span<const char* const> uniforms();
Appearance inUniform(Appearance look, Uniform uniform);
constexpr uint8_t uniformOf(Uniform u) { return static_cast<uint8_t>(u.style << 4 | (u.dye & 15)); } // PlayerInput::target with Order::ChooseUniform

// Somebody who has walked the plank. They wash up on the nearest beach; whoever does not take them back
// from there meets them again at the job board, where the angry ones tell everybody.
struct Castaway {
    Hand hand; // id: from kFirstCastaway while they are on the beach
    glm::vec3 beach{0.0f};
    double until = 0.0; // sea time: then they are off to a harbour
    bool angry = false;
    uint16_t price = 0; // to have them back
};
inline constexpr double kBeachSeconds = 900.0, kTalkSeconds = 3600.0; // that long on the beach, and after that at the job boards

struct CrewBook {
    uint32_t revision = 0; // goes up with every change
    std::vector<Hand> hands;
    std::vector<Castaway> castaways;
    Uniform uniform;
    uint32_t owed = 0;   // gold: their share of what the ship has earned
    bool mutiny = false;
    uint8_t canvas = 0; // how much sail she is to carry just now, in kSailSteps; not saved
    std::vector<uint32_t> gone; // Hand::key of those who are not on the board any more, latest last

    const Hand* find(uint8_t id) const;
};
inline constexpr size_t kMostGone = 24;
inline constexpr uint8_t kSailSteps = 4; // from furled to all of it: what can be ordered from the helm
const char* sailWords(uint8_t steps);    // "half sail"

// --- The job board of a large harbour: who is looking for a ship there today
struct Applicant {
    uint32_t key = 0;
    std::string name;
    Temper temper = Temper::Sunny;
    Appearance look;
    uint16_t price = 0;
    uint8_t practice = 0; // at every task: Hand::practice
};
inline constexpr size_t kApplicants = 4;
std::array<Applicant, kApplicants> applicantsAt(const Island& island, int day);
// Everybody on the board: these, dearer while somebody angry is about, and then the castaways.
std::vector<Applicant> onTheBoard(const Island& island, int day, const CrewBook& book, double time);
uint32_t demands(const CrewBook& book); // gold that ends a mutiny at once
bool available(const Applicant& who, const CrewBook& book);
Applicant anybody(const CrewBook& book, uint32_t dice); // tools: somebody who is not aboard yet, as they might be on any board
int dayOf(const SimulationWorld& sim, double time);

inline constexpr float kBoardReach = 3.2f;
// The large harbour whose job board somebody stands at.
std::optional<Island> atJobBoard(const PlayerState& player, std::span<const BoatState> boats, const SimulationWorld& sim);
bool beforeBoard(const PlayerState& player, glm::vec4 board); // near enough to read it, and not behind it
bool atCrewBoard(const PlayerState& player, std::span<const BoatState> boats); // of the ship they are on

// Far enough from land to walk the plank
bool outAtSea(const BoatState& boat, const WorldGenerator& world);
// Where that is laid out: from the deck inside the rail over the side.
struct PlankPlace {
    glm::vec3 deck{0.0f}, rail{0.0f}, tip{0.0f}; // boat space: where one steps up, the top of the bulwark, the far end
};
const std::optional<PlankPlace>& plankOf(uint16_t type);

// Whose bunk is which: the so manieth place to lie down, for the so manieth hand. The captain's bed is left alone.
struct Bunk {
    uint16_t fitting = 0; // Fitting::id
    uint8_t use = 0;      // index into uses()
};
std::vector<Bunk> bunksOf(std::span<const Fitting> fittings);
// Where the crew eats together: the places to sit at the table with the most of them, the nearest first. None: on deck.
struct Mess {
    glm::vec3 table{0.0f};
    std::vector<Bunk> seats;
};
std::optional<Mess> messOf(std::span<const Fitting> fittings);
inline constexpr double kDinnerFrom = 17.25, kDinnerTo = 19.0; // o'clock
// The room of their own, on ships with enough of them for a full crew
const Cabin* cabinOf(const BoatType& type, uint8_t hand);
// Where they sleep: in there, or else in the bunk that is theirs. Not in one of `but` (Fitting::id).
std::optional<Bunk> bedOf(const BoatType& type, std::span<const Fitting> fittings, uint8_t hand, std::span<const uint16_t> but = {});

// PlayerInput::target with Order::AssignHand
constexpr uint8_t assignment(uint8_t hand, CrewTask task) { return static_cast<uint8_t>((hand - kFirstHand) << 4 | static_cast<uint8_t>(task)); }

} // namespace ocean
