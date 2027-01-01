#pragma once

#include "engine/characters/Appearance.hpp"
#include "engine/characters/Motions.hpp"
#include "engine/characters/Outfits.hpp"
#include "engine/crew/Crew.hpp"
#include "engine/items/ItemType.hpp"
#include "engine/player/Player.hpp"

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// The villagers of an island of one's own. They come when there is a bed for them, and do what their
// trade asks for. The server thinks of one errand after the other for everybody (HomesteadPeople.cpp):
// a way to walk, and something to do at the end of it. Where somebody is at any moment follows from
// the errand and the time, the same everywhere, so only a new errand has to be sent.
//
// A new trade: a row in settlerTrade(), and what they do all day in Homesteads::choreFor().
// Something new to do: a row in choreInfo(), and what comes of it in Homesteads::finish().
namespace ocean {

struct Homestead;
class WorldGenerator;

inline constexpr size_t kMostSettlers = 24; // on one island
inline constexpr uint8_t kFirstSettler = 120; // between the players and the hired hands (Crew.hpp), in all the islands together
inline constexpr size_t kSettlerIds = 72; // three islands full of them
constexpr bool isSettler(uint8_t id) { return id >= kFirstSettler && id < kFirstSettler + kSettlerIds; }

enum class SettlerTrade : uint8_t { Rest, Farmer, Woodcutter, Quarryman, Fisher, Porter, Cook, Crafter, Herder, Count };
inline constexpr size_t kSettlerTrades = static_cast<size_t>(SettlerTrade::Count);
struct SettlerTradeInfo {
    const char *id, *name; // "woodcutter"
    const char* about;     // what they do
    const char* needs;     // ...and what for
    Outfit outfit;
};
const SettlerTradeInfo& settlerTrade(SettlerTrade trade);

enum class Chore : uint8_t { Idle, Arrive, Stroll, Sit, Warm, Chat, Sleep, Eat, Harvest, FillCan, Water, Sow, Chop, Quarry, Fish, Fetch, Carry, TakeWagon, Haul, Craft, Leave, TakeFeed, Feed, Tend, Perform, Revel, Count };
struct ChoreInfo {
    const char* words; // "is ..."
    Tool tool = Tool::Hands;      // in hand, on the way as well
    Motion pose = Motion::None;   // once they are there
    bool work = false;            // a day's work, not a pastime
};
const ChoreInfo& choreInfo(Chore chore);

struct Errand {
    Chore chore = Chore::Idle;
    double start = 0.0;         // sea time at which they set out
    std::vector<glm::vec3> way; // where they walk; never empty
    float pace = 1.2f;          // m/s
    float stay = 1.0f;          // seconds at the end of it
    float yaw = 0.0f;           // facing there
    glm::vec3 at{0.0f};         // with `use`: on the seat, in the bed, at the bench
    uint8_t use = 0;            // index into uses() + 1; 0 = just standing there
    uint8_t load = 0;           // in their arms: index into itemTypes() + 1
    uint16_t piece = 0;         // what it is about: Built::id

    float length() const;
    double arrives() const { return start + static_cast<double>(length() / pace); }
    double ends() const { return arrives() + static_cast<double>(stay); }
};
inline constexpr size_t kMostCorners = 60; // of a way

struct Settler {
    uint8_t id = 0;
    uint32_t revision = 0;
    uint32_t seed = 0;
    std::string name;
    Temper temper = Temper::Sunny;
    SettlerTrade trade = SettlerTrade::Rest;
    uint16_t home = 0;  // the house, or the bed itself: Built::id; 0 = none
    uint8_t bed = 0;    // which one in there
    uint8_t mood = 60;  // 0..100
    double fed = 0.0;   // until this sea time
    bool leaving = false;
    uint8_t story = 0;    // somebody special: index into stories() (Town.hpp) + 1
    bool granted = false; // ...who has been given what they asked for
    Errand now;

    Appearance look() const { return dress(settlerTrade(trade).outfit, seed); }
    glm::vec3 position(double time) const;
    bool there(double time) const { return time >= now.arrives(); } // at the end of their way
    float diligence() const { return 0.45f + 0.0055f * static_cast<float>(mood); } // how quick they are at a job, a player being 1
};
// Everything PeopleView needs to show them, as if they were one of the players
struct SettlerBody {
    PlayerState state;
    Motion pose = Motion::None;
    bool talking = false, eating = false;
    int instrument = -1; // that they play: index into instruments()
};
SettlerBody bodyOf(const Settler& s, double time);

// Where people could sleep: one in every bed, but not in the main building
struct SettlerBed {
    uint16_t piece = 0;
    uint8_t number = 0, use = 0; // index into uses()
    glm::vec3 at{0.0f};
    float yaw = 0.0f;
    glm::vec3 side{0.0f}; // to get in from
};
std::vector<SettlerBed> settlerBeds(const Homestead& h, const WorldGenerator& world);

std::string settlerDoing(const Settler& s, double time);            // "walking to the yard with a crate of carrots"
std::string settlerMood(const Settler& s, double time);             // "Happy, and well fed"
std::string settlerThought(const Homestead& h, const Settler& s, double time); // what they say when somebody asks
// What they say to themselves now and then, for whoever is near
struct Remark {
    std::string text;
    double since = 0.0; // sea time
};
inline constexpr double kRemarkSeconds = 4.5;
std::optional<Remark> settlerRemark(const Homestead& h, const Settler& s, double time);

// The same way with fewer corners, no further than so much from it
std::vector<glm::vec3> thinned(std::vector<glm::vec3> way);

} // namespace ocean
