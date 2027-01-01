#pragma once

#include "engine/homestead/Homestead.hpp"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// How an island of one's own grows from a camp to a port. Every stage asks for people and goods, not for gold; when
// all of it is there the crew holds a feast, which uses up the goods, and the town is larger: more people come, and
// there is more in the plans (Buildable::stage). Client and server work it out from the same Homestead.
//
// Another goal: a row in stageInfo() (Town.cpp). Something else the villagers wish for: a row in wishes().
namespace ocean {

enum class GoalKind : uint8_t {
    People,  // that many live there
    Mood,    // on average
    Water,   // somewhere to fetch it
    Berths,  // for ships
    Food,    // crates of anything to eat, for the feast
    Meals,   // so many different meals in the yard
    Goods,   // of `what`, an ItemType, for the feast
    Building, // `what`, a Buildable
    Earned,  // from trading ships, all in all
};
struct Ask {
    GoalKind kind;
    int count = 1;
    std::string_view what{};
};
struct StageInfo {
    std::string_view id; // saves know it by this
    const char *name, *about;
    size_t room;              // people who will live there, if there are beds
    std::vector<Ask> asks{};  // to get there from the stage before
};
const StageInfo& stageInfo(TownStage stage);
constexpr TownStage after(TownStage s) { return static_cast<TownStage>(static_cast<uint8_t>(s) + 1); } // Count: there is none

struct Goal {
    std::string text; // "A crate of warm clothes"
    std::string hint; // how one comes by it
    int have = 0, want = 1;
    bool used = false; // up, at the feast
    bool met() const { return have >= want; }
};
// What is asked for to reach that stage. berths: places for ships there are
std::vector<Goal> goalsFor(const Homestead& h, TownStage stage, size_t berths);
bool readyToGrow(const Homestead& h, size_t berths); // everything for the next one is there
void layTable(Homestead& h);                         // the feast: takes what the next stage asks for out of the yard
TownStage earnedStage(const Homestead& h, size_t berths); // of an island from before there were any: goods don't count
size_t berthsOf(const Homestead& h, const WorldGenerator& world);

bool opened(const Homestead& h, const Buildable& b); // may it be built already?
std::vector<const Buildable*> newAt(TownStage stage); // what it opens

// What villagers wish for besides food and a bed. They are a little happier with it, and a little less so without
struct WishInfo {
    const char *name, *about;
    const char* words; // theirs, while it is missing
    TownStage since;
    bool (*granted)(const Homestead& h);
};
std::span<const WishInfo> wishes();
int wishesMood(const Homestead& h); // added to everybody's mood
const WishInfo* missing(const Homestead& h, uint32_t dice); // one that is not granted; null: none

// --- What the island is known for: what its traders have bought most of. They pay more for that
struct Fame {
    uint8_t type = 0;
    int level = 0; // 0: nobody has heard of it, 1..3
    int sold = 0;
};
inline constexpr std::array<int, 3> kFameFrom{15, 50, 120}; // sold
inline constexpr std::array<const char*, 4> kFameWords{"", "Known for", "Famous for", "Renowned for"};
Fame fameOf(const Homestead& h);
uint16_t paysHere(const Homestead& h, uint8_t type); // a trader, for one from this yard

// --- People with a story of their own: they come once they have been earned, and ask for something. Whoever gets it
// gives something back, for as long as they live there. Another one: a row in stories(), at the end
struct Story {
    std::string_view id;
    const char *name, *title; // "Ebba", "the shipwright"
    SettlerTrade trade;
    Temper temper;
    TownStage since;
    bool (*drawn)(const Homestead& h); // what brings them
    bool rescued;                      // found at sea: only after a treasure has been dug up
    const char* asks;                  // what they say until they have it
    std::vector<Material> wants;       // out of the yard
    const char* thanks;
    std::string_view plan{};           // a rare one that they bring
};
const std::vector<Story>& stories();
const Story* storyOf(const Settler& s);
bool blessed(const Homestead& h, std::string_view story); // somebody lives there who has been given what they asked for
bool canGrant(const Homestead& h, const Settler& s);

// --- Rare plans
bool planKnown(const Homestead& h, const Buildable& b);
std::vector<uint16_t> plansToFind(uint32_t known); // of buildables(), but for those that somebody brings

// --- Great works
bool workDone(const Homestead& h, std::string_view buildable); // one of these has been finished
int missingFor(const Homestead& h, const Work& w, size_t material); // of the next step

// --- Visitors, every morning
int visitorsGold(const Homestead& h, int finds); // finds: kinds in the collection book, for the museum
bool hasShipyard(const Homestead& h);
float callsOn(const Homestead& h); // how gladly trading ships come, 1 being as anywhere
uint32_t roundPrice(const Homestead& h); // a drink for everybody in the tavern
inline constexpr int kPractised = 35; // Hand::practice of those on the board of one's own tavern

inline constexpr double kFeastSeconds = 150.0;
inline bool feasting(const Homestead& h, double time) { return time < h.feast; }

} // namespace ocean
