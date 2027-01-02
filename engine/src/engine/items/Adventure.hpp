#pragma once

#include "engine/boats/Shipyard.hpp"
#include "engine/combat/Weapons.hpp"
#include "engine/core/Hash.hpp"
#include "engine/fishing/Fishing.hpp"
#include "engine/foraging/Foraging.hpp"
#include "engine/items/Music.hpp"
#include "engine/items/Fittings.hpp"
#include "engine/items/Gossip.hpp"
#include "engine/items/Item.hpp"
#include "engine/items/Lookout.hpp"
#include "engine/items/Reputation.hpp"
#include "engine/items/SeaChart.hpp"
#include "engine/items/ShipDesign.hpp"
#include "engine/items/Stores.hpp"
#include "engine/items/Trade.hpp"
#include "engine/items/Uses.hpp"
#include "engine/player/Player.hpp"
#include "engine/world/Scatter.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

// What there is to do: things lying about, treasure maps, digging, gold and the
// people who pay it. The server runs an Adventure; clients get its state.
namespace ocean {

struct Island;
struct SimulationWorld;
class JobSystem;

inline constexpr size_t kMaxItems = 64, kMaxHunts = 4, kMaxHoles = 8, kMaxEvents = 4;
inline constexpr float kRationSeconds = 120.0f; // that a meal from the ship's stores lasts
inline constexpr int kDigStrokes = 4;       // to get down to a chest
inline constexpr float kDigSeconds = 0.85f; // per stroke
inline constexpr float kChopSeconds = 0.72f; // of an axe or a pickaxe; it strikes kChopLands into that
inline constexpr float kChopLands = 0.42f;
inline constexpr float kDigReach = 2.5f;    // how near the X is near enough
inline constexpr float kItemReach = 2.1f, kTalkReach = 2.8f;

// A map the crew owns.
struct Hunt {
    uint16_t id = 0;
    int16_t cellX = 0, cellZ = 0; // of the island
    glm::vec2 spot{0.0f};
    uint8_t tier = 0; // 0 castaway, 1 seafarer, 2 captain
};
struct Hole {
    glm::vec3 position{0.0f};
    uint8_t depth = 0; // strokes
};
enum class EventKind : uint8_t { MapInBottle, MapFromTrader, TreasureFound, NothingHere, Sold, TooManyMaps, NoMapsLeft, Bought, CannotAfford, StoreFull, ShipFull, SoldBack, Holed, Foundering, ShipLost,
                                BoughtGoods, SoldGoods, JobTaken, Delivered, DeliveredLate, JobLost, TooManyJobs, PierFull, Knocked, WishGranted, Called, MarkReached, BellRung,
                                Caught, LineLost, Released, CookedFish, BurntFish, StillRaw, Ate, SharedMeal, ChestFull, ChestNotEmpty, BoughtTackle, SoldFish, RodsAllOut,
                                RegardRose, FestivalCalled, FestivalPresent, Struck,
                                BoughtWeapon, BoughtUpgrade, BoughtAmmo, AmmoFull, TargetHit,
                                Gathered, BasketFull, PageFilled, SoldFinds, AteFind,
                                BoughtBoat, BoughtRefit, NewLook,
                                Salvaged, Fainted,
                                HandHired, HandDismissed, HandPlanked, CrewFull, // the first three: Hand::id (crew/Crew.hpp)
                                HandLearned, HandWish, SharesPaid, Mutiny, Peace, HandAshore, HandBack,
                                TreeFelled, RockBroken, IslandClaimed, TooMuchLand, CannotBuild, ShipUnloaded, YardSold, YardBought, Harvested, WagonLoaded, WagonEmptied, WagonBought, OfficeRebuilt,
                                Crafted, SettlerCame, SettlerLeft, // the recipe; Settler::id
                                Tended, BeastStroked, BeastBought, BeastSold, BeastBorn, PenFed, // the kind and how many << 8, as with Harvested; Beast::id; likewise; the kind; Beast::id
                                PetStroked, PetComes, PetStays, // ItemState::id
                                Tipped, // gold, for music
                                ShipBrought, NotForSale, // the ship; the type
                                StoresLaidIn, StoresBought, StoresFull, StoresLow, AteStores, // the Provision << 8 and how many; likewise; the Provision; likewise, and kNoneLeft; what is left
                                TownReady, TownGrew, // the TownStage
                                MarketDay, RoundStood, ShipMended, PacketCame, StoryCame, StoryThanks, PlanFound, WorkStep, WorkDone, // gold; gold; the ship; how many; Settler::id twice; of buildables() three times
                                BoughtGear, SoldGear, PackFull, HasRod, // the type of item; gold; the type; the type
                                CrewJoined, TownJoined, TownLeft, NotYourTown, NoBerth, // the ship; townKey(); likewise; nothing; nothing
                                Count };
struct AdventureEvent {
    uint16_t sequence = 0;
    EventKind kind = EventKind::MapInBottle;
    uint8_t player = 0;
    uint16_t value = 0; // gold, how many marks are left, the sighting, the hunt, the delivery, the ship, the standing, or the type of item
};
// Caught: the kind of fish, and with it
// Gathered: a FindKind, and how many of them << 12. Both with
inline constexpr uint16_t kFirstOfItsKind = 0x100, kHeaviestYet = 0x200;
inline constexpr uint16_t kIntoTheYard = 0x8000; // Harvested: the crop, how many crates << 8, and with it. WagonEmptied: how many things, and with it if not into the ship's store
inline constexpr uint16_t kNoneLeft = 0x100; // StoresLow
inline constexpr uint16_t kWasMeal = 0x200; // Ate, SharedMeal: the ItemType, not the kind of fish
inline constexpr uint16_t kIntoTheRack = 0x100; // BoughtGear
inline constexpr uint16_t kIsBobber = 0x100; // BoughtTackle: a BobberKind, not a RodKind
// Furniture the crew owns that is not standing anywhere at the moment.
struct Stored {
    uint8_t type = 0, count = 0;
};
inline constexpr size_t kMaxStored = kPieceCount + 90; // and merchandise (ItemType::goods())
struct AdventureState {
    double time = 0.0;
    uint32_t gold = 0;
    Arsenal arsenal = Arsenal::first();
    Shipyard yard;
    std::vector<ItemState> items;
    std::vector<Hunt> hunts;
    std::vector<Hole> holes;
    std::vector<AdventureEvent> events; // the latest, oldest first
    std::vector<Stored> store;          // in the order of the types
    Stores stores;                      // food and wood, for the ship herself
    std::vector<Delivery> deliveries;
    std::vector<Glut> gluts;
    std::vector<uint32_t> taken; // offers that are gone and wishes that came true, latest last
    std::vector<Chat> chats;
    std::vector<Performance> performances; // music and gestures
    std::vector<Sighting> sightings; // what the lookouts have called, oldest first
    std::vector<Standing> standings; // what the villages think of the crew
    std::vector<FishingLine> lines;
    std::vector<uint32_t> strays; // Swimmer::key of fish that are not with their shoal
    std::vector<Swarm> swarms;
    std::vector<Startled> startled; // creatures, oldest first
};

std::string townspersonName(const Townsperson& person);
uint16_t salePrice(const ItemState& item);
uint16_t fishOffer(const ItemState& fish, const Island& island, std::span<const Glut> gluts, std::span<const Standing> standings = {}); // of the merchant there
uint16_t furniturePrice(uint8_t type);  // 0 = not for sale
uint16_t furnitureReturn(uint8_t type); // what one gets for it second-hand

enum class Order : uint8_t { Buy = 1, SellBack, TakeOut, PutAway, BuyGoods, TakeJob, GiveUpJob, CallOut,
                             AddMark, RemoveMark, ClearCourse, // at the chart: PlayerInput::mark, or the so manieth
                             TakeRod, ChooseBobber, BuyRod, BuyBobber, // the kind
                             TakeStowed,                               // the so manieth in TackleBox::larder
                             Eat,
                             BuyWeapon, BuyUpgrade, BuyAmmo,  // at the weaponsmith's: the weapon, upgradeOf(...), the Ammo
                             SellFind, EatFind,               // from the basket: the FindKind, to sell perhaps with kAllOfThem
                             BuyBoat, BuyRefit, ChooseLook,   // at the harbour master's: nothing, the Refit, lookOf(...)
                             HireHand, DismissHand,           // at the job board: which applicant, which hand (Hand::id - kFirstHand)
                             AssignHand, ScoldHand, PlankHand, PraiseHand, TakeBack, // TakeBack: a castaway
                             ShareOut, ChooseUniform, Broadside,    // nothing, uniformOf(...), nothing
                             // On an island of one's own (homestead/Homesteads.cpp), with PlayerInput::mark, height, angle and extra:
                             ClaimIsland, Build, MovePiece, TakeDown, ClearTree, // extra: the kind, or the piece
                             Landscape,        // the Brush and its size << 4
                             Deposit, Collect, // what is in their arms; the type of item
                             SetRule,          // the type; extra: the StockRule << 14 and the level
                             UnloadShip,
                             Sow,              // the crop; extra: the field, or 0 for all that are empty around
                             Harvest,          // extra: the field
                             TakeFromWagon,    // extra: the wagon
                             BuyWagon,         // in the office of one's island; type: of item
                             RebuildOffice,    // type: of offices()
                             Craft,            // the recipe; extra: the house or bench; height: how many more, or < 0 for always. 0: just get to work there
                             StopCraft,        // likewise: no more of these
                             GiveTrade,        // the SettlerTrade; extra: Settler::id
                             SendAway,         // extra: Settler::id
                             Tend,             // 1: take what it gives, 0: stroke it; extra: Beast::id
                             FeedPen,          // 1: what they carry, 0: out of the yard; extra: the pen
                             BuyBeast,         // the kind; extra: the pen
                             SellBeast,        // extra: Beast::id
                             StrokePet, CallPet, // extra: ItemState::id. CallPet: to come along, or to stay
                             EmptyShip, FurnishShip, // in SessionConfig::designing: nothing
                             Emote, Play, StopPerforming, // which of emotes(); which of tunes(), or kAnyTune (Music.hpp)
                             AddPort,          // at the chart: PlayerInput::mark is the port of an island (portOf())
                             BuyStores, UseAsStores, EatStores, // at a merchant's: the Provision; out of the ship's store: the type of item; nothing
                             HoldFeast, BuildFreely, BuyRound, GrantStory, GiveToWork, // GrantStory: extra: Settler::id. GiveToWork: extra: the piece. BuyRound: at the board of one's own tavern. The others at the stock board: nothing; 1: everything is in the plans, 0: what the stage allows (homestead/Town.hpp)
                             SetSails,         // from the helm: how much canvas the crew is to carry, 0..kSailSteps (crew/Crew.hpp)
                             PushShip,         // off a beach, for a moment: again and again while they hold the key. extra: the ship
                             ExtendHouse,      // the HousePlan (world/HousePlan.hpp); extra: the piece
                             PackMove, PackDrop, PackStow, // a place in one's pack (Pack.hpp); extra: where to; the others: the type of item that is there
                             SailWith,         // join the crew of a ship and go aboard her. extra: the ship
                             SailOwn,          // a ship of one's own, as she comes from the yard: the type of ship
                             StartAtHome,      // only when they have just come: in the town that is their home
                             JoinTown, LeaveTown, // on that island. JoinTown also makes it their home
                             BuyGear, SellGear }; // in an office, or the basics at a merchant's: the type; a place in the pack, and extra as above
enum class GearShop : uint8_t { None, Basics, Everything };
 // assignment(...), which hand
inline constexpr uint8_t kAllOfThem = 0x80;
constexpr uint16_t orderFor(Order what, uint8_t type) { return static_cast<uint16_t>(static_cast<uint16_t>(what) << 8 | type); }

constexpr uint8_t upgradeOf(uint8_t weapon, size_t which) { return static_cast<uint8_t>(weapon << 4 | (which & 15)); }

constexpr uint8_t jobNumber(int period, uint8_t index) { return static_cast<uint8_t>((period & 15) << 4 | (index & 15)); }

// What "use" would do with the things and people around. Client and server ask the same question.
struct Interaction {
    enum class Kind : uint8_t { PickUp, Read, PutDown, Place, AskForMap, Sell, Browse, Deliver, Talk, Give, Chart, Use, Rack, Cook, Stow, OpenChest, Gather, Salvage, JobBoard, CrewBoard, Manifest, Shelve, Plans, StockBoard, Yard, Office, Sow, Harvest,
                               Load, LoadUp, TakeFrom, // into a wagon: what they carry; what lies about, while they push it; and out again
                               Craft, // at a workplace on one's own island: target as with Use
                               Beast, Tend, Pen, Feed, // on one's own island: stroke it (Beast::id), take what it gives, look after the pen (Built::id), and feed them what they carry
                               Pet, CallPet,              // ItemState::id
                               Hand, Settler } kind; // Hand, Settler: target is the id of one of them, only the client asks
    uint16_t target = 0; // PlayerInput::target
    float aim = 0.0f;    // how straight at it they look, -1..1
    glm::vec3 at{0.0f};  // where it is, in the world
};
std::optional<glm::vec2> sniffedOut(const ItemState& pet, std::span<const Hunt> hunts); // the treasure a dog knows about
std::optional<Interaction> findInteraction(uint8_t player, const PlayerState& state, std::span<const ItemState> items, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const SimulationWorld& sim, std::span<const Delivery> deliveries = {}, std::span<const Chat> chats = {}, std::span<const uint32_t> taken = {}, std::span<const Seat> seats = {});
// Everything within reach that it could be, that one first.
std::vector<Interaction> findInteractions(uint8_t player, const PlayerState& state, std::span<const ItemState> items, std::span<const FittedBoat> ships, std::span<const BoatState> boats, const SimulationWorld& sim, std::span<const Delivery> deliveries = {}, std::span<const Chat> chats = {}, std::span<const uint32_t> taken = {}, std::span<const Seat> seats = {});
// Of those, the ones in the same place as the first: a chest at somebody's feet. The rest is chosen by looking at it.
std::vector<Interaction> stacked(std::vector<Interaction> all);
// Loose things that would go into a wagon at that place, the nearest first
inline constexpr float kLoadReach = 3.2f;
std::vector<const ItemState*> aroundWagon(const ItemState& wagon, std::span<const ItemState> items);
// What the merchant pays for all the goods in it
uint16_t loadOffer(const ItemState& wagon, const SimulationWorld& sim, const Island& island, std::vector<Glut> gluts, std::span<const Standing> standings);
// The person an interaction is about
std::optional<Townsperson> townspersonFor(uint16_t target, glm::vec3 near, const SimulationWorld& sim);
// ... or the villager, who may be on the move
struct MetVillager {
    std::shared_ptr<const VillageLife> life;
    Island island;
    size_t who = 0;
    VillagerPose pose;
    const Villager& villager() const { return life->people[who]; }
};
std::optional<MetVillager> villagerFor(uint16_t target, glm::vec3 near, const SimulationWorld& sim, std::span<const Chat> chats);
// The rack of rods, or the chest of fish, that somebody stands at: null if there is none.
const Fitting* rackInReach(const PlayerState& state, std::span<const FittedBoat> ships);
const Fitting* chestInReach(const PlayerState& state, std::span<const FittedBoat> ships, uint16_t chest); // Fitting::worth
// The sunken chest within reach, if it is still there: where, and whose number.
const SunkenSite* chestBelow(const SimulationWorld& sim, const IslandLayout& layout, glm::vec3 feet);
std::shared_ptr<const IslandLayout> seabedAround(glm::vec3 p, const SimulationWorld& sim); // of the island nearest to it, if it has been loaded
// Is somebody with this job close enough to talk to?
bool nearTownsperson(const PlayerState& state, TownRole role, std::span<const BoatState> boats, const SimulationWorld& sim);
// The village somebody is in, if it has been loaded.
std::shared_ptr<const IslandLayout> villageAround(glm::vec3 p, const SimulationWorld& sim);

// What an Adventure keeps when the server stops (multiplayer/WorldSave.hpp).
struct Pieces {
    uint8_t type = 0;
    uint16_t count = 0;
};
struct FamilyFittings {
    std::string family; // of ships: BoatType::family
    std::vector<Fitting> fittings;
    // Of a ship that somebody has designed: whose family has "#" and BoatState::design behind it
    std::string title;
    uint64_t design = 0, checksum = 0; // ShipDesign::id, and of all of it
    std::vector<Pieces> brought;       // what was in her
};
struct AdventureSave {
    AdventureState state; // but no events, chats and sightings: they are over in a moment
    std::vector<FamilyFittings> fitted;
    std::vector<Pieces> strays; // see Adventure::m_strays
    bool chestsOnDeck = false; // from before the fish chests were in the galley
    bool noShelves = false;    // from before there were any for food and wood
    SeaChart chart;
    std::vector<uint64_t> visited; // islands that have had their bottle
    uint16_t nextItem = 1, nextHunt = 1, nextEvent = 1, nextDelivery = 1;
    uint32_t revision = 0; // of the furniture
    uint32_t luck = 0;     // for the dice, or every restart would throw the same again
    std::optional<TackleBox> tackle; // none in worlds from before there was fishing
    uint16_t nextChest = 1;
    std::optional<ForageBox> forage; // likewise, from before anybody gathered anything
};

class Adventure {
public:
    explicit Adventure(uint32_t seed);
    void newWorld(); // keeps the gold and the furniture

    AdventureSave save() const; // nobody holds anything: people come back with empty hands
    // sameWorld: otherwise only the gold and the furniture are taken over, as in newWorld().
    void restore(const AdventureSave& save, bool sameWorld);

    // Gives every boat her furniture: as delivered the first time, as left after that. A ship is
    // known by her family, so a new coat of paint or a day on another ship changes nothing.
    void fitOut(std::span<BoatState> boats);
    std::span<const FittedBoat> ships() const { return m_ships; }
    // Ships that players have designed have furniture of their own. Returns the number for BoatState::design.
    // Nothing that comes with one can be sold: gold is not made by bringing ships.
    uint16_t addDesign(const ShipDesign& design);
    std::optional<uint16_t> knownDesign(uint64_t id, std::span<const BoatState> among) const;
    void refit(uint16_t number, const ShipDesign& design); // unless she was brought exactly like that already
    void forgetDesigns(std::span<const BoatState> boats);  // those of ships that are not there any more
    void setDesigning(bool designing) { m_designing = designing; } // SessionConfig::designing

    // After a person has moved: what they do with their hands.
    void act(uint8_t id, PlayerState& player, const PlayerInput& input, std::span<const BoatState> boats, SimulationWorld& sim);
    void drop(uint8_t id, PlayerState& player, std::span<const BoatState> boats, const SimulationWorld& sim); // whatever they carry
    void leave(uint8_t id);

    struct Person {
        uint8_t id;
        PlayerState* state;
    };
    void step(std::span<const Person> people, std::span<const BoatState> boats, SimulationWorld& sim, float dt);

    const AdventureState& state() const { return m_state; }
    std::span<const MusicAt> music() const { return m_music; } // that players make
    bool musicAboard(uint16_t boat) const;
    const SeaChart& chart() const { return m_chart; }
    // They have done a village a good turn.
    void please(const Island& island, int points, uint8_t player, const SimulationWorld& sim);
    const TackleBox& tackle() const { return m_tackle; }
    Fishing& fishing() { return m_fishing; }
    const ForageBox& forage() const { return m_forage; }
    void fillBasket(); // for tests and tools
    void giveTackle(); // one of everything, for tests and tools
    void fillBook();
    void modifyHeld(uint8_t player, uint16_t worth); // of what they carry
    void hand(uint8_t player, uint8_t type, uint16_t worth); // puts it in their arms
    bool takeFrom(uint8_t player, PlayerState& state);              // what they carry is gone
    bool giveTo(uint8_t player, PlayerState& state, uint8_t type);  // into their empty arms
    int unload(const std::function<bool(uint8_t type)>& ashore, uint16_t boat); // all the merchandise of that ship; what is not wanted stays. How many went
    int unloadWagon(uint8_t player, const std::function<bool(const Loaded&)>& take); // the one they push: whatever is taken
    // For those who are no players: a loose thing is gone from where it lay; a wagon has somebody at its handle, or nobody (0)
    bool clearAway(uint16_t item);
    bool grip(uint16_t wagon, uint8_t by);
    void earn(uint32_t gold) { m_state.gold += gold; }
    bool useHere(uint8_t id, PlayerState& player, uint8_t use, std::span<const BoatState> boats, const SimulationWorld& sim); // sits them down there, or puts them to work: false if it is taken
    bool pay(uint32_t gold) { return m_state.gold >= gold && (m_state.gold -= gold, true); }
    void report(uint8_t id, const Sight& sight, double now); // called out to the whole crew
    void addMark(glm::vec2 at, bool port = false) { if (m_chart.course.size() < kMaxCourse) m_chart.course.push_back({at, port}), ++m_chart.revision; } // tests and tools
    void strikeMark();                                      // the first one off the chart
    void stockGalley(size_t cooked); // tests and tools: that many fish into the first ship's ice box
    bool dishUp(); // a cooked fish out of the chests, for the crew's table; false: there is none
    bool ration() { return useUp(Provision::Food); } // one meal from the stores
    bool useUp(Provision kind, uint16_t units = 1); // false: there is not that much
    void setStores(uint16_t food, uint16_t wood); // tests and tools
    void putBy(uint8_t id, PlayerState& player, uint16_t fitting) { stowFish(id, player, fitting); } // the fish in their arms, into that chest
    void spend(Ammo ammo); // one of them
    void arm(const Arsenal& arsenal) { m_state.arsenal = arsenal; } // for tests and tools
    void fitRefit(Refit refit) { m_state.yard.refits = static_cast<uint8_t>(m_state.yard.refits | 1u << static_cast<unsigned>(refit)); } // likewise
    void rumour(uint8_t tier, uint8_t player, glm::vec2 from) { sendForMap(tier, player, from, false, 0); }
    struct Luck { // something has been dug up, or a village has come to trust the crew: there may be a rare plan in it (homestead/Town.hpp)
        uint8_t player = 0, tier = 0;
        bool treasure = false;
    };
    std::vector<Luck> takeLuck() { return std::exchange(m_luck, {}); }
    // Buying, selling, dropping and moving what is in their pack (AdventurePack.cpp)
    void handleGear(uint8_t id, PlayerState& player, Order what, uint8_t which, uint16_t extra, GearShop shop, std::span<const BoatState> boats, const SimulationWorld& sim);
    void announce(EventKind kind, uint16_t value = 0, uint8_t player = 0) { tell(kind, player, value); }
    // She has gone down: her cargo floats up, her furniture is saved.
    void shipLost(const BoatState& boat, const SimulationWorld& sim);
    void shipGone(uint16_t boat); // over the horizon, with whatever people have left aboard
    bool stow(uint8_t type, int count = 1); // into the store
    // For tests and tools
    uint16_t fit(uint16_t boat, uint8_t type, glm::vec3 position, float yaw); // furniture, just like that
    ItemState* spawn(uint8_t type, glm::vec3 position, uint16_t boat = 0, uint16_t worth = 0);
    bool giveMap(uint8_t tier, uint8_t player, glm::vec2 from, SimulationWorld& sim, bool here = false);

private:
    struct Hands {
        bool acting = false;
        float dig = 0.0f; // seconds into the stroke
        float charge = 0.0f; // of a cast, or of what is on the fire
        bool cooking = false;
        float net = 0.0f;    // seconds left of a swing
    };
    void tell(EventKind kind, uint8_t player, uint16_t value = 0);
    void strike(uint8_t id, const PlayerState& player, const SimulationWorld& sim);
    // Finding a place for something on an island needs that part of it loaded, and nobody is to wait
    // for that: it is tried again at every step, each time from the start and with the same luck.
    struct Errand {
        enum class Kind : uint8_t { Bottle, Map } kind = Kind::Bottle;
        Island island;        // of the bottle
        glm::vec2 from{0.0f}; // where the visitor is
        uint8_t tier = 0, player = 0;
        bool here = false;
        uint16_t opened = 0;  // the bottle that the map is in
        Rng rng;
    };
    enum class Search : uint8_t { Loading, Found, Nothing };
    Search treasureSpot(const Island& island, SimulationWorld& sim, Rng& rng, bool wait, glm::vec2& spot) const;
    Search seekMap(const Errand& errand, SimulationWorld& sim, bool wait);
    Search washUpBottle(const Errand& errand, SimulationWorld& sim);
    void sendForMap(uint8_t tier, uint8_t player, glm::vec2 from, bool here, uint16_t opened);
    void runErrands(SimulationWorld& sim);
    glm::vec3 arms(const PlayerState& player) const;
    bool pocket(uint8_t id, PlayerState& player, uint8_t type); // false: they have been told why not
    ItemState* layDown(const PlayerState& player, uint8_t type, std::span<const BoatState> boats, const SimulationWorld& sim);
    void ownWeapon(uint8_t weapon);
    uint16_t newId();
    void obey(uint8_t id, PlayerState& player, const PlayerInput& input, std::span<const BoatState> boats, const SimulationWorld& sim);
    bool place(uint8_t id, PlayerState& player, uint8_t turn, std::span<const BoatState> boats);
    bool takeUp(uint8_t id, PlayerState& player, uint16_t fitting, std::span<const BoatState> boats);
    void trade(uint8_t id, PlayerState& player, Order what, uint8_t which, std::span<const BoatState> boats, const SimulationWorld& sim);
    ItemState* handOver(uint8_t id, PlayerState& player, uint8_t type, uint16_t worth, const Townsperson& from);
    void arms(uint8_t id, PlayerState& player, Order what, uint8_t which, std::span<const BoatState> boats, const SimulationWorld& sim);
    void shipyard(uint8_t id, const PlayerState& player, Order what, uint8_t which, std::span<const BoatState> boats, const SimulationWorld& sim);
    void callOut(uint8_t id, const PlayerState& player, std::span<const BoatState> boats, const SimulationWorld& sim);
    void press(const Island& island, uint8_t type, int count);
    void talk(const MetVillager& to, const SimulationWorld& sim);
    void grant(uint8_t id, PlayerState& player, const MetVillager& to, const SimulationWorld& sim);
    void makeWay(std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim);
    void celebrate(std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim);
    void lookAfterDeliveries(std::span<const Person> people);
    FittedBoat* shipOf(uint16_t boat);
    void changed(FittedBoat& ship);

    void sitDown(uint8_t id, PlayerState& player, uint8_t use, std::span<const BoatState> boats, const SimulationWorld& sim);
    std::vector<Seat> seats() const;
    // Fishing (AdventureFishing.cpp)
    bool angle(uint8_t id, PlayerState& player, const PlayerInput& input, Hands& hands, std::span<const BoatState> boats); // true: their hands are busy with it
    bool tackleOrder(uint8_t id, PlayerState& player, Order what, uint8_t which, std::span<const BoatState> boats, const SimulationWorld& sim);
    // Music and gestures (AdventureMusic.cpp)
    std::vector<MusicAt> m_music;
    std::vector<uint16_t> m_musicAboard;
    std::map<uint8_t, uint8_t> m_lastTune; // by player
    std::map<uint64_t, std::pair<int32_t, uint32_t>> m_purses; // by island: the day, and what they have given
    float m_sinceCoin = 0.0f;
    bool performOrder(uint8_t id, PlayerState& player, Order what, uint8_t which, std::span<const BoatState> boats, double now);
    std::vector<MusicAt> music(std::span<const Person> people, std::span<const BoatState> boats) const;
    void stepMusic(std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim, float dt);
    // Pets (AdventurePets.cpp)
    struct Trotting {
        glm::vec2 at{0.0f};
        float stuck = 0.0f, behind = 0.0f, hop = 0.0f; // seconds
        bool runs = false;
    };
    std::map<uint16_t, Trotting> m_pets;
    bool petOrder(uint8_t id, PlayerState& player, Order what, uint16_t which, std::span<const BoatState> boats);
    void walkPet(ItemState& pet, std::span<const Person> people, std::span<const BoatState> boats, const ItemEnvironment& env, float dt);
    // Food and wood (AdventureStores.cpp)
    Stockpile m_room; // of the ship that is the crew's
    uint16_t roomFor(Provision kind) const;
    bool layIn(uint8_t id, Worth what, EventKind news);
    void shelve(uint8_t id, PlayerState& player);
    bool storesOrder(uint8_t id, PlayerState& player, Order what, uint8_t which, std::span<const BoatState> boats, const SimulationWorld& sim);
    void stowFish(uint8_t id, PlayerState& player, uint16_t fitting);
    void takeOffTheFire(uint8_t id, PlayerState& player, float done);
    void eat(uint8_t id, PlayerState& player, std::span<const BoatState> boats);
    void stepFishing(std::span<const Person> people, std::span<const BoatState> boats, SimulationWorld& sim, float dt);
    std::vector<uint8_t> rodsOut() const;
    // Gathering (AdventureForaging.cpp)
    void gather(uint8_t id, const PlayerState& player, uint16_t target, SimulationWorld& sim);
    bool forageOrder(uint8_t id, PlayerState& player, Order what, uint8_t which, std::span<const BoatState> boats, const SimulationWorld& sim);
    void sweep(uint8_t id, const PlayerState& player, Hands& hands, bool pressed, SimulationWorld& sim); // the net
    void take(uint8_t id, const FindSpot& spot, glm::vec3 from, SimulationWorld& sim);
    void startle(const FindSpot& spot, SimulationWorld& sim);
    uint32_t m_looks = 0;
    void stepForaging(std::span<const Person> people, SimulationWorld& sim, float dt);
    void salvage(uint8_t id, PlayerState& player, uint16_t target, SimulationWorld& sim);
    void showPicked(SimulationWorld& sim) const; // to everybody who asks what there is
    void draw(const PlayerState& player, Order what, uint8_t which, glm::vec2 at, std::span<const BoatState> boats, const SimulationWorld& sim);
    void keepChart(std::span<const Person> people, std::span<const BoatState> boats, const SimulationWorld& sim);

    AdventureState m_state;
    TackleBox m_tackle = firstTackle();
    Fishing m_fishing;
    ForageBox m_forage{.revision = 1};
    std::map<uint8_t, uint8_t> m_rods; // who has which
    std::vector<Person> m_crew;        // as of the last step, only to be used within one
    uint16_t m_nextChest = 1;
    SeaChart m_chart{.revision = 1, .islands = {}, .course = {}};
    Rng m_rng;
    uint16_t m_nextItem = 1, m_nextHunt = 1, m_nextEvent = 1, m_nextSighting = 1;
    std::map<uint8_t, Hands> m_hands;
    std::map<uint8_t, Seat> m_seats; // who is using a piece of furniture, and where
    std::vector<Errand> m_errands;
    std::set<uint64_t> m_visited; // islands that have had their bottle
    struct Before {
        glm::vec3 velocity{0.0f}, spin{0.0f}, acceleration{0.0f}, twist{0.0f}, position{0.0f};
    };
    std::map<uint16_t, Before> m_boats; // to know how they are being thrown about
    std::vector<BoatMotion> m_motions;
    std::vector<FittedBoat> m_ships; // of the boats there are now
    struct Fitted {
        FittedBoat fittings;
        std::shared_ptr<const std::vector<Solid>> solids;
        uint64_t design = 0, checksum = 0; // as in FamilyFittings
        std::map<uint8_t, int> brought;
        int missing(uint8_t type) const; // of what was brought
    };
    std::map<std::string, Fitted> m_fitted; // by family, for good
    std::map<uint8_t, int> m_strays; // pieces that came with a ship which has gone, and stayed
    int notForSale(uint8_t type) const; // how many of those in the store may be somebody's
    bool m_designing = false;
    std::vector<Luck> m_luck;
    void shipshape(uint8_t id, const PlayerState& p, Order what, std::span<const BoatState> boats); // empties or furnishes her
    std::map<uint16_t, std::string> m_family; // of the boats there are now
    uint32_t m_revision = 0;
    struct Toes {
        uint8_t id;
        uint16_t boat;
        glm::vec3 position;
    };
    std::vector<Toes> m_toes; // where everybody stood last
    std::map<std::pair<uint64_t, uint8_t>, uint8_t> m_lines; // how much villagers have said so far
    float m_sinceLook = 1e9f, m_sinceCalm = 0.0f, m_sinceStep = 0.0f;
    uint16_t m_nextDelivery = 1;
};

} // namespace ocean
