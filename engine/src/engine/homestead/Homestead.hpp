#pragma once

#include "engine/homestead/Buildable.hpp"
#include "engine/homestead/Crop.hpp"
#include "engine/homestead/Livestock.hpp"
#include "engine/homestead/Recipe.hpp"
#include "engine/homestead/Settler.hpp"
#include "engine/world/WorldEdits.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

// An island of one's own: what the crew has built there and what is in its yard. Plain state and
// the rules both sides know; the server keeps it (Homesteads.hpp), and clients get it whenever it
// changes. What stands there is worked out from it by layoutOf(), the same everywhere, and handed
// to the world as WorldEdits::setBuilt().
namespace ocean {

class WorldGenerator;
struct Island;

inline constexpr size_t kMaxHomesteads = 3, kMaxPieces = 500, kMaxStockLines = 96, kMaxFelled = 500;
inline constexpr uint16_t kMostInYard = 999;
inline constexpr int kPlentyRaw = 120; // of timber or stone: villagers fetch no more then
inline constexpr float kYardReach = 9.0f;   // from the middle of the yard: to deposit something
inline constexpr float kStockBoardReach = 3.2f;
inline constexpr float kOfficeReach = 9.0f; // from the plans, while somebody builds
inline constexpr float kUnloadReach = 160.0f; // from the yard to the ship

struct Built {
    uint16_t id = 0;
    uint16_t kind = 0; // index into buildables()
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    uint8_t plan = 0; // what has been added to a house (HousePlan.hpp)
    const Buildable& spec() const { return plan ? buildableAs(kind, plan) : buildables()[kind]; }
    Site site() const { return {position, yaw}; }
};

// What a trading ship may do with one kind of thing
enum class StockRule : uint8_t {
    Keep, // leave it alone
    Sell, // take whatever is over `level`
    Buy,  // bring some until there are `level`
    Count
};
struct StockLine {
    uint8_t type = 0; // of item
    uint16_t count = 0;
    StockRule rule = StockRule::Keep;
    uint16_t level = 0;
};

struct IslandLayout;

struct Work { // a great work that stands there, finished or not
    uint16_t piece = 0;
    uint8_t step = 0; // so many are done
    std::array<uint16_t, 4> brought{}; // for the next, in the order of what it takes
};
struct Sold { // to trading ships, since the claim
    uint8_t type = 0;
    uint16_t count = 0;
};
inline constexpr size_t kMostWorks = 6;

// Somebody whose home it is, or who has lent a hand there
struct Resident {
    std::string name;
    bool member = false; // may build there, and give the villagers their work
    bool home = false;   // the one town where they wake up
    uint32_t given = 0;  // worth of what they have brought to the yard, and gold they have spent there
    uint16_t built = 0;  // pieces
};
inline constexpr size_t kMostResidents = 32;
struct Homestead {
    int16_t cellX = 0, cellZ = 0; // of the island
    uint32_t revision = 0;
    uint32_t built = 0; // the revision at which `pieces` was last changed
    std::vector<Built> pieces; // the land office, the yard and its board come first
    std::vector<Plot> plots; // the fields something grows in
    std::vector<Beast> beasts; // the animals in the pens
    std::vector<StockLine> stock; // in the order of the types; also what there is none of, if there is a rule for it
    uint32_t earned = 0, spent = 0; // by trading, since the claim
    std::vector<Job> jobs;         // to be made at the workshops, in the order they were asked for
    std::vector<Settler> settlers; // who lives there; clients hear of each of them separately
    TownStage stage = TownStage::Camp;
    bool freely = false; // everything is in the plans, whatever the stage
    double feast = 0.0;  // they celebrate until this sea time
    uint32_t plans = 0;  // the rare ones the crew has found, a bit for each: the same on all its islands
    int32_t roundDay = -1, marketDay = -1; // when somebody last stood everybody a drink, and when visitors last came
    std::vector<Work> works;
    std::vector<Sold> sold;
    std::string founder;             // who claimed it; nobody: it belongs to everybody
    std::vector<Resident> residents; // and others who have helped
    std::map<uint16_t, uint8_t> sown; // the crop each field had last: what a farmer sows again. The server's business

    const StockLine* line(uint8_t type) const;
    int stocked(uint8_t type) const { const StockLine* l = line(type); return l ? l->count : 0; }
    const Built* find(uint16_t id) const;
    const Built* first(std::string_view buildable) const;
    const Plot* plot(uint16_t piece) const; // null: nothing grows there
    const Beast* beast(uint16_t id) const;
    const Settler* settler(uint8_t id) const;
    const Work* work(uint16_t piece) const;
    const Resident* resident(std::string_view name) const;
    bool open(std::string_view name) const; // may they build there?
};
constexpr uint16_t townKey(int cellX, int cellZ) { return static_cast<uint16_t>(cellX * 211 + cellZ); } // to name one in an event
const Homestead* homesteadAt(std::span<const Homestead> all, int cellX, int cellZ);
const Homestead* homesteadNear(std::span<const Homestead> all, const WorldGenerator& world, glm::vec2 p); // of the island there

// --- Claiming
bool claimable(const WorldGenerator& world, const Island& island); // nobody lives there
uint32_t claimPrice(const Island& island);
// The first pieces, with the land office (Office.hpp) at that place. Heights are left at 0.
std::vector<Built> firstPieces(glm::vec2 at, float yaw);
std::vector<StockLine> firstStock();

// --- Building
enum class Obstacle : uint8_t { None, NotHere, Occupied, TooSteep, UnderWater, NeedsShore, TooDeep, TooMany, NoMaterial, NoGold, Fixed, ShipThere, NotYet, Count };
const char* obstacleText(Obstacle o);
glm::vec3 footprint(const Buildable& b, const Site& s); // xz of its middle, and the radius round it
bool overlap(const Buildable& a, const Site& s, const Buildable& b, const Site& t, float margin = 0.0f);
// Where it goes when somebody points there: pier sections join on to others, and everything stands at its proper
// height. `floor`: the height of what they point at (Footing::Floor).
Site settled(const Homestead& h, const WorldGenerator& world, const Buildable& b, Site s, float floor);
float away(const Buildable& b, const Site& s, glm::vec2 p); // metres from p to the edge of the ground it takes up; < 0 on it
bool mayBuild(const Homestead& h, glm::vec3 feet); // from there: at the plans, or in a home or just outside it
bool standsOn(const Built& thing, const Built& under); // furniture in a house, a lamp on a pier
float floorAt(const Homestead& h, const WorldGenerator& world, glm::vec2 p); // of a pier, a house, or the ground
// Is there room, and the right ground? `ignore`: a piece that is being moved.
Obstacle roomFor(const Homestead& h, const WorldGenerator& world, const Island& island, const Buildable& b, const Site& s, uint16_t ignore = 0);
Obstacle affordable(const Homestead& h, uint32_t gold, const Buildable& b);
// The office and all that comes with it: is this a place for it?
Obstacle roomToSettle(const WorldGenerator& world, const Island& island, glm::vec2 at, float yaw);

// Everything that stands there, as if it had been a village from the start
std::shared_ptr<const IslandLayout> layoutOf(const Homestead& h, const WorldGenerator& world, const Island& island);

IslandLayout sketchOf(const Buildable& b, const Site& s, const WorldGenerator& world, const Island& island); // that one alone, to show where it would go

// --- Fields
// The field in front of somebody's feet, and somewhere to fill a can. Client and server ask the same question.
const Built* fieldInReach(const Homestead& h, glm::vec3 feet, float yaw);
const Built* waterInReach(const Homestead& h, glm::vec3 feet, float yaw);
std::vector<const Built*> fallow(const Homestead& h, glm::vec3 feet, float reach); // fields with nothing in them, the nearest first
bool cartFor(const Homestead& h, const Built& field);

// --- Landscaping
enum class Brush : uint8_t { Raise, Lower, Level, Smooth, Count };
inline constexpr float kLeastBrush = 3.0f, kLargestBrush = 12.0f;
inline constexpr float kMostLift = 14.0f; // metres up or down from how the land was made
inline constexpr float kBrushDepth = -9.0f; // and never deeper than this
struct LandStroke {
    Brush brush = Brush::Raise;
    glm::vec2 at{0.0f};
    float radius = 5.0f;
    float height = 0.0f; // Level: how high it is to be
};
// The points of the grid this moves (WorldEdits::setPoints()). What stands on level ground keeps it.
std::vector<std::array<int, 3>> strokePoints(const Homestead& h, const WorldGenerator& world, const LandStroke& stroke);
std::vector<std::array<int, 3>> quayPoints(const Homestead& h, const WorldGenerator& world, const Buildable& b, const Site& s); // for a block of a quay: nothing of the beach looks over it
std::vector<std::array<int, 3>> levelPoints(const Homestead& h, const WorldGenerator& world, const Buildable& b, const Site& s, float height); // the ground under something new
float givesWay(const Homestead& h, glm::vec2 p); // how much the ground may be moved there: 0 under what stands on level ground, 1 away from it
float levelFor(const WorldGenerator& world, const Buildable& b, const Site& s); // a height that takes little digging

// --- The yard
bool storable(uint8_t type);           // can it be put into the yard?
uint16_t traderPays(uint8_t type);     // for one, taken from the yard
uint16_t traderAsks(uint8_t type);     // and brought there
struct YardPile {
    uint8_t type = 0;
    std::vector<glm::vec4> places; // of each piece one can see, and how it is turned
};
std::vector<YardPile> yardPiles(const Homestead& h); // items/HomesteadView.cpp
void addStock(Homestead& h, uint8_t type, int count);

} // namespace ocean
