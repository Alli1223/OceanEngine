#pragma once

#include "engine/core/JobSystem.hpp"
#include "engine/crew/CrewMind.hpp"
#include "engine/homestead/Homesteads.hpp"
#include "engine/boats/Damage.hpp"
#include "engine/boats/Gunnery.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/multiplayer/WorldSave.hpp"
#include "engine/net/AddressToken.hpp"
#include "engine/net/UdpSocket.hpp"
#include "engine/traffic/TradeFleet.hpp"

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <vector>

namespace ocean {

// The one true simulation. Runs on its own thread, with or without a window:
// boats and people are stepped here from the clients' inputs and sent to all.
class GameServer : NonMovable {
public:
    explicit GameServer(const SessionConfig& config);
    ~GameServer();

    // Tries this port and, if anyFree, the ones after it. 0 = any.
    bool start(uint16_t port, bool anyFree = false);
    uint16_t port() const { return m_socket.port(); }
    void setConditions(const NetConditions& c) { m_socket.setConditions(c); } // before start()
    void setPauseWhenEmpty(bool pause) { m_pauseWhenEmpty = pause; }             // before start(): time stands still while nobody is there, and it hardly wakes
    // Before start(): go on where that server stopped. If its world was a different one, only the
    // gold and the furniture come along; returns whether it was the same.
    bool resume(WorldSave save);
    void setDesign(ShipDesign design); // before start(): the first ship is this one

    // Thread-safe.
    WorldSave save() const; // after start()
    double time() const;
    void setConfig(const SessionConfig& config); // takes effect for everybody at the next step
    SessionConfig config() const;
    size_t playerCount() const;
    std::vector<BoatState> boatsAt(double time) const; // recent past
    void modifyBoats(const std::function<void(std::vector<BoatState>&)>& change); // tests and tools
    void movePlayer(uint8_t id, glm::vec3 position, std::optional<uint16_t> boat = {}); // where they are aboard (of that ship, or the one they are on), or on land; tests and tools
    // For whoever runs the server: a player somewhere else. What is in their arms stays behind, their pack comes along.
    enum class Moved : uint8_t { Yes, Loading, Nobody, Nowhere }; // Loading: ask again in a moment
    Moved board(uint8_t id, uint16_t ship = 0); // 0: the one they sail on
    Moved join(uint8_t id, uint8_t other);      // to where another player is
    Moved land(uint8_t id, int cellX, int cellZ); // on that island: at the main building, in the village, or on a beach
    bool refloatShip(uint16_t ship);
    struct Crewmate {
        uint8_t id = 0;
        std::string name;
        PlayerState state;
    };
    std::vector<Crewmate> crewmates() const;
    std::shared_ptr<const WorldGenerator> world() const;
    void modifyConfig(const std::function<void(SessionConfig&, double time)>& change); // like setConfig()
    void fillCan(uint8_t id, uint8_t fields); // tests and tools
    void giveRod(uint8_t id, RodKind rod); // tests and tools
    void givePack(uint8_t id, const std::function<void(Pack&)>& change); // likewise
    void moorAtPier(); // the first ship, at the nearest village
    void modifyAdventure(const std::function<void(Adventure&, const std::vector<BoatState>&, SimulationWorld&)>& change); // tests and tools
    AdventureState adventure() const;
    std::vector<Shot> shots() const;
    void modifyCrew(const std::function<void(CrewMind&, double time)>& change); // tests and tools
    void maroon(uint8_t hand, glm::vec3 beach, bool angry, double stay = kBeachSeconds); // likewise
    CrewBook crew() const;
    void modifyLand(const std::function<void(Homesteads&, SimulationWorld&)>& change); // tests and tools
    std::vector<Homestead> homesteads() const;
    CrewMind::Report crewReport() const;
    std::optional<PlayerState> handState(uint8_t id) const; // where that hired hand is
    void hurry(double seconds); // tests and tools: that much time goes by at once
    std::vector<std::pair<BoatState, TradeFleet::Report>> traders() const; // tests and tools
    float stepMilliseconds() const;
    struct Stats {
        uint64_t steps = 0;        // since the start; a few a second while paused
        float stepMs = 0.0f;       // average
        float slowestStepMs = 0.0f; // since the last call
        double time = 0.0;         // of the sea clock
        double hours = 0.0;        // time of day
        bool paused = false;       // nobody is there
        size_t ships = 0;
        std::string ship; // the first of them: BoatType::id
        std::vector<std::string> players;
        WeatherMode weather = WeatherMode::Dynamic;
    };
    Stats takeStats();

private:
    struct Client {
        NetAddress address;
        uint64_t session = 0;
        uint8_t id = 0;
        std::string name;
        bool ownsName = true; // nobody else here had it first: what they have with them is kept under it
        PlayerState state;
        Appearance look;
        std::vector<PlayerInput> queue; // in order, not yet applied
        uint32_t lastSequence = 0;      // applied
        double lastViewTime = 0.0;
        double lastHeard = 0.0;
        double sketched = -1.0; // when what they are building was last passed on
        uint16_t toldShip = 0; // the others know that they sail on her
        double joined = 0.0, lookedNew = 0.0; // when; the others are told for a while
        float budget = 0.0f; // steps this client may still take: nobody runs faster than time
        bool spawned = false;
        uint16_t berth = 0;  // the ship they are about to go aboard
        bool asked = false;  // they have just come, and have not said yet with whom they want to sail
        struct Upload {
            uint16_t request = 0;
            std::vector<std::vector<uint8_t>> parts;
        } upload;            // the design they are sending
        uint16_t answered = 0; // the last request
        BringResult answer = BringResult::None;
        HullWork work;
        GunWork gun;
        std::map<uint16_t, std::pair<uint32_t, int>> fitted; // what they have been told of each ship: revision, how often
        std::pair<uint32_t, int> charted, tackled, foraged, mustered, felled, enrolled; // and of the chart, the tackle, the basket, the hired hands, the trees that are gone and the owners of the ships
        std::map<std::pair<int, int>, std::pair<uint32_t, int>> settled, yards; // of each island of the crew's own
        std::map<uint8_t, std::pair<uint32_t, int>> settlers; // and everybody who lives there
        std::map<WorldEdits::TileKey, std::pair<uint32_t, int>> dug;     // and each tile of the ground
    };
    std::vector<std::pair<std::string, Pack>> m_packs; // of those who have left, by name
    void keepPack(const Client& client, std::vector<std::pair<std::string, Pack>>& packs) const;

    // --- Whose ship is whose, and who sails on which (GameServerCrews.cpp)
    std::vector<std::pair<std::string, uint16_t>> m_crews; // of those who have left, by name
    std::map<std::string, double> m_left;                  // when
    std::string m_flagOwner;
    bool m_unclaimed = false; // the islands are from a save without founders
    ShipRoll m_roll;
    void arrive(Client& client); // remembers whose crew they were in, or has them asked
    void depart(const Client& client, bool cutOff); // cutOff: they did not mean to go
    void rememberCrew(const Client& client, std::vector<std::pair<std::string, uint16_t>>& crews) const;
    void claimFlagship();
    void enrol();
    bool isHere(const std::string& name) const;
    bool sign(Client& client, const PlayerInput& in); // an order about that
    BringResult fitNew(Client& client, BoatState ship, std::string_view what);
    bool makeRoom(const Client& client); // for one more ship of a player's
    BringResult goAboard(Client& client, uint16_t ship);
    BringResult sailOwn(Client& client, uint16_t type);
    void dismissSilent(const std::string& name, const NetAddress& from);
    std::string freeName(const std::string& wanted, const NetAddress& from) const;
    void run(std::stop_token stop);
    Client* playing(uint8_t id); // null: not there, or not aboard yet
    void put(Client& client, uint16_t boat, glm::vec3 position, float yaw);
    std::optional<glm::vec3> standingRoom(glm::vec2 near) const; // dry, level and free, as near as there is
    void buildWorld();
    void refloat(size_t which);
    BoatState spawnBoat(uint16_t type, size_t berth) const;
    uint16_t nextShip() const;     // a number that no ship or boat of the crew has
    void addShip(BoatState ship); // before the rowing boats
    bool dock(BoatState& boat) const;
    void stepTraders();
    std::vector<BoatState> allShips() const; // the crew's own first
    void launchBoats();
    void unpack(WorldSave save);
    void receivePackets();
    void step();
    void stepClient(Client& client);
    void stepCrew();
    void muster(); // a body for everybody who has been hired
    CrewMind::Around aroundCrew(std::span<const BoatState> ships, std::span<const CrewMind::Person> players, std::span<const CrewMind::Person> hands);
    std::vector<CrewMind::Person> players(), hands();
    void stepShots();
    void stepTenders();
    void bringHome(BoatState& tender);
    void provideTenders(size_t count);
    void stepPierBoats();
    size_t m_tenders = 1; // that the flagship comes with
    std::span<const BoatState> crewShips() const; // without the rowing boats, which come after them
    void knock(const Shot& shot);
    void score(const Shot& shot);
    void appointChooser();
    void chooseShip(uint16_t type, bool final);
    void receiveDesign(Client& client, ByteReader& r);
    BringResult bring(Client& client, const ShipDesign& design); // a ship of their own: as the first if they are to choose her, or else beside the others
    std::optional<BoatState> berthBeside(uint16_t type) const;   // near the flagship
    bool clearAt(glm::vec2 spot, uint16_t type) const;           // deep water, and nothing in the way
    void sendAway(uint16_t boat);
    void sendConfig(const Client& client);
    void sendSnapshots();
    void sendLand();
    void deliver(const NetAddress& to, uint64_t session, std::span<const uint8_t> message); // in parts if need be

    mutable std::mutex m_mutex; // guards everything below except the socket and the thread
    JobSystem m_jobs{2};
    SessionConfig m_config;
    std::optional<SessionConfig> m_pendingConfig;
    std::optional<WorldSave> m_saved; // until start()
    std::vector<uint8_t> m_encodedConfig;
    uint32_t m_revision = 1;
    std::unique_ptr<SimulationWorld> m_sim;
    std::vector<BoatState> m_boats;
    TradeFleet m_traders{m_jobs};
    BoatHistory m_history; // of all ships
    Rng m_rng{0x5ea5u}; // accidents
    Adventure m_adventure;
    Homesteads m_land{m_adventure};
    Shots m_shots;
    std::map<NetAddress, Client> m_clients;
    CrewMind m_crew{m_jobs};
    std::map<uint8_t, Client> m_hands; // the hired ones: like clients, but nobody is connected
    double m_time = 0.0;
    uint64_t m_tick = 0;
    float m_stepMs = 0.0f, m_slowestMs = 0.0f;
    uint64_t m_steps = 0; // m_tick stands still while paused
    double m_lastRefloat = -1e9;
    std::map<uint8_t, std::pair<uint16_t, double>> m_pushing; // player: the ship, and until when
    bool m_pauseWhenEmpty = false;
    std::optional<ShipDesign> m_startDesign;    // until start()
    uint16_t m_flagDesign = 0, m_flagType = 0; // BoatState::design of the first ship, and which type it is for
    bool m_choosing = false; // SessionConfig::chooseShip, and nobody has yet
    uint8_t m_chooser = 0;   // who may
    double m_waited = 0.0;   // seconds the others have been waiting for them
    const AddressToken m_tokens;

    uint16_t m_cutUp = 0; // messages sent in parts
    UdpSocket m_socket;
    std::jthread m_thread;
};

} // namespace ocean
