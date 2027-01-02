#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/homestead/Homestead.hpp"
#include "engine/player/Player.hpp"
#include "engine/traffic/TradeFleet.hpp"
#include "engine/world/HousePlan.hpp"
#include "engine/world/WalkMap.hpp"

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <vector>

// Keeps the islands of the crew: carries out what players ask for, lets the yards fill, trees grow
// again and the islanders' ships trade there. It also looks after everything else that people do
// to the land: trees they fell and rocks they break up, wherever they are. Server only; what is
// shared with clients is in Homestead.hpp.
namespace ocean {

class Adventure;
struct SimulationWorld;

struct FelledTree {
    Felled what;
    double back = 0.0; // sea time at which it has grown again
};
struct HomesteadSave {
    std::vector<Homestead> lands;
    std::vector<FelledTree> felled;
    std::vector<std::pair<WorldEdits::TileKey, WorldEdits::Tile>> land;
    uint16_t nextPiece = 100;
    uint32_t plans = 0, treasures = 0; // rare plans found so far, a bit for each, and chests dug up
};

inline constexpr double kGrowsAgain = 2.5 * 24.0 * 60.0; // seconds, except on an island of one's own
inline constexpr float kChopReach = 2.3f;
// What they would hit with that in their hands: the nearest tree or rock in front of them. Client and server ask the same question.
std::optional<Felled> workInReach(const PlayerState& player, const SimulationWorld& sim);
int blowsFor(const Felled& what);  // until it falls
int yieldOf(const Felled& what);   // bundles or loads

// Whose goods can be taken to the yard from there: their own ship's, or the flagship's. None: both are too far away
const BoatState* shipToUnload(uint16_t own, std::span<const BoatState> boats, glm::vec2 yard);

class Homesteads final : public Storekeeper, NonMovable {
public:
    explicit Homesteads(Adventure& adventure) : m_adventure(adventure) {}

    struct Person {
        uint8_t id;
        PlayerState* state;
    };
    void attach(SimulationWorld& sim); // a new world: nothing has been touched
    HomesteadSave save() const;
    void restore(const HomesteadSave& save);

    const std::vector<Homestead>& lands() const { return m_lands; }
    const std::vector<FelledTree>& felled() const { return m_felled; }
    uint32_t felledRevision() const { return m_felledRevision; }
    struct Tile {
        WorldEdits::TileKey key;
        uint32_t revision;
    };
    const std::vector<Tile>& tiles() const { return m_tiles; }

    // True if it was one of these orders. ships: all of them, the crew's flagship first.
    bool obey(uint8_t id, PlayerState& player, const PlayerInput& input, std::span<const BoatState> boats);
    void work(uint8_t id, PlayerState& player, std::span<const BoatState> boats, float dt); // with an axe, a pickaxe or a watering can, after every step of theirs
    void step(std::span<const Person> people, float dt);
    std::span<const Person> pushers(); // villagers who wheel a wagon at the moment: what they push goes where they go

    // --- Whose home it is (HomesteadResidents.cpp). Players go by their names, which outlive a visit
    std::function<std::string(uint8_t)> nameOf; // of a player; none: they have no business with a town
    bool join(Homestead& h, const std::string& name); // it is their home from now on. False: there is no room
    void leave(Homestead& h, const std::string& name); // when the founder goes, the next one takes over
    const Homestead* homeOf(const std::string& name) const;
    void foundBy(const std::string& name); // all that nobody has founded: they are from before anybody wrote that down

    // For tests and tools
    const Homestead* settle(const Island& island, glm::vec2 at, float yaw);
    uint16_t put(int cellX, int cellZ, std::string_view buildable, glm::vec2 at, float yaw); // if there is room, for nothing; 0 = no
    Obstacle office(int cellX, int cellZ, std::string_view house); // for nothing
    void plant(int cellX, int cellZ, uint16_t field, std::string_view crop, float grown, float wet); // both 0..1
    uint16_t keep(int cellX, int cellZ, uint16_t pen, std::string_view kind, float grown, float fed, uint8_t love = 20); // an animal; 0 = no room
    std::vector<Beast>* beasts(int cellX, int cellZ); // to set how they are, for tests
    void dig(int cellX, int cellZ, const LandStroke& stroke);
    void stock(int cellX, int cellZ, std::string_view item, int count);
    void rule(int cellX, int cellZ, std::string_view item, StockRule rule, uint16_t level);
    void stage(int cellX, int cellZ, TownStage stage);
    void found(uint32_t plans, uint32_t treasures);
    bool finishStep(int cellX, int cellZ, uint16_t work); // of a great work, for nothing
    void mend(std::span<BoatState> boats, float dt); // those tied up at an island with a shipyard: one hole after the other
    bool feast(int cellX, int cellZ); // if everything for it is there
    bool order(int cellX, int cellZ, uint16_t piece, std::string_view recipe, uint16_t count);
    uint8_t welcome(int cellX, int cellZ, SettlerTrade trade); // somebody new, at the yard; 0 = no room
    void setMind(uint8_t settler, uint8_t mood, float fedFor);
    bool charted(int cellX, int cellZ) const { const auto it = m_folk.find({cellX, cellZ}); return it != m_folk.end() && it->second.grounds; } // do they know their way about?
    std::vector<std::string> outOfReach(int cellX, int cellZ) const; // benches and beds to which there is no way from the yard

    // --- Storekeeper: the traders ask
    std::vector<Island> ports() const override;
    uint32_t version(Port port) const override;
    std::vector<Lot> wanted(Port port) const override;
    Lot forSale(Port port) const override;
    bool take(Port port, uint8_t type) override;
    bool give(Port port, uint8_t type) override;
    void settleUp(Port port) override;
    float callsOn(Port port) const override;

private:
    struct Blows {
        int count = 0;
        double last = 0.0;
    };
    struct Yard { // server's business only
        std::map<uint16_t, float> grown; // seconds, by piece
        int bought = 0, sold = 0;        // gold, with the ship that is there
        bool changed = false;            // what stands there has to be worked out again...
        double at = 0.0;                 // ...then: not while they are digging
        uint32_t version = 1;
        bool deep = false;               // a ship can come
        TownStage told = TownStage::Camp; // the crew knows that it could be that
    };
    // --- The villagers, and what is made at the workshops (HomesteadPeople.cpp)
    struct Grounds { // where one can walk there, and what there is to fell. Made in the background
        std::unique_ptr<WalkMap> map;
        std::vector<Solid> solids;
        std::vector<Felled> raw;
        std::atomic<bool> ready = false;
    };
    struct Route { // likewise
        std::vector<glm::vec3> way;
        std::atomic<bool> ready = false;
    };
    struct Mind { // of one of them
        std::shared_ptr<Route> route; // to `next`
        Errand next;
        uint32_t about = 0, nextAbout = 0; // which item, or Felled::key
        int count = 0, nextCount = 0;      // of what they carry
        bool done = false;                 // what `now` was for has been seen to
        uint8_t can = 0;
        uint16_t wagon = 0;
        double restless = 0.0;             // no pastime before that
        std::map<uint64_t, double> avoid;  // there was no way to these, until then
        uint8_t tired = 0;
    };
    struct Folk {
        std::shared_ptr<Grounds> grounds, coming;
        uint32_t version = 0;    // of the yard, that they are of
        double since = 0.0;      // when it last changed
        double nextArrival = -1.0;
        int guests = 0;          // who come right after a feast, to stay
        int portions = 0;        // left of what was opened last...
        bool cooked = false;     // ...and was it a proper meal?
        std::map<uint8_t, Mind> minds;
        std::vector<Workplace> workplaces;
        std::vector<SettlerBed> beds;
        std::map<std::pair<uint16_t, uint8_t>, uint8_t> atWork; // players, by house and bench
    };
    struct Wanted { // an errand, before there is a way there
        Errand errand;
        glm::vec3 foot{0.0f};
        uint64_t key = 0; // what to leave alone if there is none
        uint32_t about = 0;
        int count = 0;
    };
    void stepPeople(std::span<const Person> people, float dt);
    void chart(Homestead& h, Folk& folk);
    void stepJobs(Homestead& h, Folk& folk, std::span<const Person> people);
    void receive(Homestead& h, Folk& folk);
    void live(Homestead& h, Folk& folk, Settler& s, std::span<const Person> people);
    void finish(Homestead& h, Folk& folk, Settler& s, Mind& mind);
    bool set(Homestead& h, Folk& folk, Settler& s, Mind& mind, Wanted wanted); // off to it, or at least to find the way
    void visitors(Homestead& h);  // once a day
    void packets();               // what one island has over goes to another that asks for it
    void luck();
    void learn(const Buildable& plan, uint8_t player);
    bool giveToWork(Homestead& h, uint16_t piece, uint8_t player);
    uint32_t m_plans = 0, m_treasures = 0;
    float m_sinceMend = 0.0f;
    void grow(Homestead& h, Folk& folk, uint8_t player);
    std::optional<Wanted> dance(const Homestead& h, const Folk& f, const Settler& s);
    std::optional<Wanted> errandFor(Homestead& h, Folk& folk, Settler& s, Mind& mind, std::span<const Person> people);
    std::optional<Wanted> choreFor(Homestead& h, Folk& folk, Settler& s, Mind& mind, std::span<const Person> people);
    std::optional<Wanted> pastime(Homestead& h, Folk& folk, Settler& s, Mind& mind);
    std::optional<Wanted> benchWork(Homestead& h, Folk& folk, Settler& s, std::initializer_list<Bench> benches);
    bool sheet(uint8_t id, PlayerState& player, const PlayerInput& input, std::span<const BoatState> boats, Homestead& h); // an order about jobs or villagers
    // --- The animals (HomesteadBeasts.cpp)
    bool herd(uint8_t id, PlayerState& player, const PlayerInput& input, Homestead& h); // an order about them
    uint16_t addBeast(Homestead& h, const Built& pen, uint8_t kind, bool young); // 0: there is no room
    bool feed(Homestead& h, uint16_t pen);
    std::pair<uint8_t, int> produceOf(Homestead& h, uint16_t beast); // taken from it: which item, and how many
    void calm(Beast& beast, const Built& pen, glm::vec3 who); // it stands still, and looks at them
    bool multiply(Homestead& h, float dt);
    std::map<std::pair<uint16_t, uint8_t>, float> m_courting; // seconds, by pen and kind
    void moved(Homestead& h, Settler& s) { s.revision = ++m_revision; (void)h; }
    uint8_t newcomer(Homestead& h, glm::vec3 at, SettlerTrade trade, uint8_t story = 0);
    std::map<Port, Folk> m_folk;
    std::vector<PlayerState> m_pushing;
    std::vector<Person> m_pushers;
    Rng m_dice{0x5e771e5u};
    float m_sincePeople = 0.0f;

    Homestead* at(int cellX, int cellZ);
    void credit(Homestead& h, uint8_t player, uint32_t worth, int pieces = 0);
    Homestead* landOf(const PlayerState& player);
    Yard& yard(const Homestead& h) { return m_yards[{h.cellX, h.cellZ}]; }
    void changed(Homestead& h, bool pieces = false);
    void rebuild(Homestead& h);
    void move(const std::vector<std::array<int, 3>>& points, Homestead* on);
    void fell(const Felled& what, bool forGood);
    int uproot(const Felled& what); // the tree or rock is gone; what there is to get from it
    bool shipAt(const Homestead& h, const Built& pier, std::span<const BoatState> boats) const;
    std::vector<std::pair<WorldEdits::TileKey, WorldEdits::Tile>> landSave() const;
    Obstacle buildHarbour(Homestead& h, const Island& island, const Buildable& b, const Site& s, bool pay);
    Obstacle extend(Homestead& h, const Island& island, uint16_t piece, HousePlan plan, bool pay);
    Obstacle rebuildOffice(Homestead& h, const Island& island, const struct Office& to, bool pay);
    void giveBack(Homestead& h, const Built& piece); // what it was made of, to the yard
    Obstacle build(Homestead& h, const Island& island, const Buildable& b, uint16_t kind, Site s, float floor, bool pay);

    Adventure& m_adventure;
    SimulationWorld* m_sim = nullptr;
    std::vector<Homestead> m_lands;
    std::map<Port, Yard> m_yards;
    std::vector<FelledTree> m_felled;
    std::vector<Tile> m_tiles;
    std::map<uint32_t, Blows> m_blows;
    void water(uint8_t id, PlayerState& player, float dt);
    struct Pour {
        uint16_t piece = 0; // the field; 0 = they are filling it
        float seconds = 0.0f;
    };
    std::map<uint8_t, Pour> m_pours;
    std::map<uint8_t, float> m_strokes; // seconds into it, by player
    struct Rehoused { // the walls of the office moved: whoever is in them has to be put somewhere
        Port port;
        float seconds = 0.0f; // since. For a while also those who fell through the floor before it was there
    };
    std::vector<Rehoused> m_rehoused;
    uint32_t m_felledRevision = 1, m_revision = 1;
    uint16_t m_nextPiece = 100;
    float m_sinceLook = 0.0f;
};

} // namespace ocean
