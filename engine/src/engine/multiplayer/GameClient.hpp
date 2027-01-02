#pragma once

#include "engine/boats/Mooring.hpp"
#include "engine/boats/Tender.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/net/UdpSocket.hpp"

#include <chrono>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ocean {

class JobSystem;
class WorldColliders;

// Keys and mouse of the local player for one frame.
struct PlayerControls {
    glm::vec2 look{0.0f}; // change of yaw and pitch, radians
    glm::vec2 move{0.0f}; // right, forward
    bool jump = false, run = false;
    bool dive = false; // held
    bool use = false, returnAboard = false, refloat = false; // pressed this frame
    bool act = false; // held: dig, or throw what is carried
    bool aim = false; // held: along the sights
    Tool tool{};
    uint8_t weapon = 0;
    int turn = 0;       // how what they carry is turned, in steps of kTurnSteps
    uint16_t order = 0; // this frame: orderFor(...)
    glm::vec2 mark{0.0f}; // that goes with it
    float height = 0.0f, angle = 0.0f; // likewise
    uint16_t extra = 0;                // likewise
};

// One of the things that "use" would do here
struct Option {
    std::optional<Interaction> what; // with something or somebody...
    Gear gear = Gear::Any;           // ...or else with this of the ship's
    uint32_t key() const { return what ? 1u << 24 | static_cast<uint32_t>(what->kind) << 16 | what->target : static_cast<uint32_t>(gear); }
};

// One player's connection. Shows the world a few hundredths of a second in the
// past, where snapshots exist on both sides: boats, the sea under them and other
// people are then all taken from the same instant of the server's simulation.
// The local player reacts at once: their movement is predicted with the server's
// own code and corrected if it disagrees.
class GameClient : NonMovable {
public:
    enum class Status : uint8_t { Connecting, Playing, Lost, Full };

    explicit GameClient(JobSystem& jobs);
    ~GameClient();

    bool connect(const NetAddress& server, const std::string& name, const NetConditions& conditions = {});
    void update(float dt, const PlayerControls& controls);
    // What they look like: before connect() how they arrive, later a wish that is only granted at a barber's
    void setLook(const Appearance& look);
    const Appearance& look() const { return m_look; } // as everybody sees them
    const std::string& name() const { return nameOf(m_id); } // as the server knows them: there may have been somebody of the same name
    const std::string& nameOf(uint8_t player) const;
    const std::string& ownerOf(uint16_t ship) const; // empty: nobody's
    bool asked() const { return m_asked; }           // they have just come: with whom do they want to sail?
    bool shipmate(const PlayerSnapshot& p) const { return p.state.ship != 0 && p.state.ship == m_state.ship; }
    uint8_t choosing() const { return m_choosing; } // the player who is picking the ship, or 0
    void chooseShip(uint16_t type, bool final);     // if that is us
    // What they are about to build: every frame, as long as they are at it
    void sketch(const BuildSketch& sketch) { m_sketch = sketch, m_sketched = true; }
    const std::vector<BuildSketch>& sketches() const { return m_sketches; } // of the others, gliding from one place to the next
    void bringShip(const ShipDesign& design);       // one of our own; as the first if we are choosing her
    bool bringing() const { return m_design.request != 0 && m_design.answer == BringResult::None; }
    BringResult brought() const { return m_design.answer; } // what became of the last one
    void lookAround(glm::vec3 p); // also load what is around p: the view may be far from the player

    Status status() const { return m_status; }
    bool playing() const { return m_sim != nullptr && m_haveSelf; } // there is something to show
    const NetAddress& server() const { return m_server; }

    // Goes up when the configuration (or the world in it) has changed.
    uint32_t configGeneration() const { return m_configGeneration; }
    uint32_t worldGeneration() const { return m_worldGeneration; }
    const SessionConfig& config() const { return m_config; }
    std::shared_ptr<const WorldGenerator> world() const { return m_sim ? m_sim->world : nullptr; }

    // The moment being shown, on the server's sea clock.
    double viewTime() const { return m_viewTime; }
    const std::vector<BoatState>& boats() const { return m_boats; }
    const std::vector<PlayerSnapshot>& others() const { return m_others; }
    // What has been fired lately. Some of it may not have happened yet at viewTime(). Their own shots
    // are in it at once, without waiting for the server to agree.
    const std::vector<Shot>& shots() const { return m_shownShots; }
    uint8_t id() const { return m_id; }
    const PlayerState& self() const { return m_shown; } // smoothed between steps
    const PlayerState& predicted() const { return m_state; }
    float lookYaw() const { return m_yaw; }
    float lookPitch() const { return m_pitch; }
    std::optional<TenderAction> tender() const; // and with a rowing boat
    std::optional<MooringAction> mooring() const; // what "use" would do to a mooring line right now
    bool pierWithinReach() const;                 // from the ship they are on
    // All that "use" could do where they stand, in an order that does not change while they look about,
    // and which of them it is to be: the one they look at, until they choose another.
    struct Options {
        std::vector<Option> list;
        size_t chosen = 0;
    };
    Options options() const;
    void choose(int step); // that many further down the list
    std::optional<Interaction> interaction() const; // what "use" would do with things and people nearby; nothing if it is for the ship's gear
    // Things, maps and gold. Items are shown at the same moment as the boats.
    const AdventureState& adventure() const { return m_adventure; }
    const ItemState* item(uint16_t id) const;
    const SeaChart& chart() const { return m_chart; } // revision 0: not heard of yet
    const ForageBox& forage() const { return m_forage; }  // likewise
    std::optional<FindSpot> find(uint16_t target) const;  // what Interaction::Kind::Gather is about
    const std::vector<Homestead>& homesteads() const;            // islands of the crew's own
    const Homestead* homestead() const;                          // the one they are on
    const CrewBook& crew() const { return m_crew; }        // the hired hands; what they look like and where they are: others()
    const TackleBox& tackle() const { return m_tackle; }   // revision 0: likewise
    std::array<uint8_t, kRodCount> rack() const;           // rods that are there to be taken
    std::optional<FishingLine> line() const;               // their own, if it is out
    std::span<const FittedBoat> ships() const { return m_fitted; } // furniture and other things in their place
    const Fitting* fitting(uint16_t id) const;                     // on the ship they are on
    std::optional<Placement> placement() const;                    // of what they carry, aboard
    const SimulationWorld* simulation() const { return m_sim.get(); }
    bool stationTaken(uint16_t boat, int station) const;
    const SeaSurface* sea() const { return m_sim ? m_sim->sea.get() : nullptr; } // at the time of the last step
    const WorldColliders* colliders() const { return m_sim ? m_sim->colliders.get() : nullptr; }

    struct Stats {
        float delay = 0.0f;      // how far in the past the world is shown, seconds
        float roundTrip = 0.0f;  // seconds
        float correction = 0.0f; // size of the last prediction error, metres
        uint32_t corrections = 0;
        uint32_t snapshots = 0;
    };
    const Stats& stats() const { return m_stats; }

private:
    struct Received {
        double time;
        std::vector<PlayerSnapshot> players;
    };
    struct Pending {
        PlayerInput input;
        PlayerState result; // predicted
        double sentAt;
    };
    void receivePackets(double now);
    void take(std::span<const uint8_t> message, double now, bool joined = false);
    bool join(ByteReader& part, std::vector<uint8_t>& whole);
    void applyConfig(SessionConfig config);
    void forgetServer();
    void onSnapshot(Snapshot& snapshot, double now);
    void reconcile(const PlayerState& truth, uint32_t acknowledged);
    void advanceClock(double now, float dt);
    void stepInput(const PlayerControls& controls, double when);
    void predict(PlayerState& state, const PlayerInput& input);
    void interpolateOthers(float dt);
    void sendHello();
    void sendLook(double now);
    void sendShip(double now);
    void sendDesign(double now);
    void updateAdventure();
    void updateShots();
    void learnOf(Shot shot);
    void sendInputs();
    double now() const;

    JobSystem& m_jobs;
    UdpSocket m_socket;
    NetAddress m_server;
    std::string m_name;
    Appearance m_look = Appearance::ordinary();
    std::optional<Appearance> m_wish; // asked for, not granted yet
    double m_wishedAt = 0.0, m_lastWish = 0.0;
    uint8_t m_choosing = 0;
    bool m_asked = false;
    ShipRoll m_roll;
    std::optional<std::pair<uint16_t, bool>> m_ship; // asked for: which, and whether that is final
    double m_lastShip = 0.0;
    struct {
        uint16_t request = 0;
        std::vector<uint8_t> data;
        BringResult answer = BringResult::None;
        double sent = 0.0;
    } m_design;
    BuildSketch m_sketch;
    bool m_sketched = false;
    int m_sketchEnds = 0; // times to say that it is over
    double m_lastSketch = 0.0;
    std::map<uint8_t, std::pair<BuildSketch, double>> m_heard; // the latest of each of the others, and when
    std::vector<BuildSketch> m_sketches;
    void sendSketch(double now);
    void showSketches(double now, float dt);
    uint64_t m_session = 0;
    uint64_t m_token = 0; // from the server's challenge
    Status m_status = Status::Connecting;
    double m_lastHello = -1.0, m_lastHeard = 0.0;

    SessionConfig m_config;
    uint32_t m_revision = 0, m_wantedRevision = 0;
    uint32_t m_configGeneration = 0, m_worldGeneration = 0;
    std::vector<std::vector<uint8_t>> m_configParts;
    uint32_t m_partsRevision = 0;
    std::unique_ptr<SimulationWorld> m_sim;

    // Server clock: offsets (server time - local time) of recent snapshots.
    std::deque<std::pair<double, double>> m_offsets;
    float m_jitter = 0.0f;
    double m_viewTime = 0.0;
    bool m_clockSet = false;

    BoatHistory m_history;
    std::deque<Received> m_received;
    std::vector<BoatState> m_boats;
    std::vector<Shot> m_shots, m_ownShots, m_shownShots; // from the server, fired here and not heard of yet, and both
    std::vector<PlayerSnapshot> m_others;
    // Where each of them was last frame, and what is left of a jump being smoothed out.
    struct Glide {
        uint16_t boat = 0;
        glm::vec3 position{0.0f}, velocity{0.0f}, offset{0.0f};
    };
    std::map<uint8_t, Glide> m_glides;
    struct Known { // of everybody: it is not said every time
        std::string name;
        Appearance look;
        uint16_t ship = 0;
    };
    std::map<uint8_t, Known> m_known;
    struct CutUp { // a message of which parts have come
        uint16_t number = 0;
        std::vector<std::vector<uint8_t>> parts;
    };
    std::deque<CutUp> m_cutUp;

    std::vector<FittedBoat> m_fitted;
    SeaChart m_chart;
    TackleBox m_tackle;
    ForageBox m_forage;
    CrewBook m_crew;
    void followLand();
    void rebuildLand(const Homestead& land);
    std::map<WorldEdits::TileKey, uint32_t> m_tiles; // revisions of the ground
    uint32_t m_felledRevision = 0;
    std::optional<std::chrono::steady_clock::time_point> m_dug; // what stands there is to be looked at again
    struct Fitted {
        uint32_t revision = 0;
        uint16_t type = 0xffff;
        std::shared_ptr<const std::vector<Solid>> solids;
    };
    std::map<uint16_t, Fitted> m_solids; // by boat
    void fitOut(std::vector<BoatState>& boats);
    int m_turn = 0;
    uint16_t m_order = 0;
    glm::vec2 m_mark{0.0f};
    float m_height = 0.0f, m_angle = 0.0f;
    uint16_t m_extra = 0;
    std::deque<AdventureState> m_adventures; // received
    AdventureState m_adventure;               // shown

    uint8_t m_id = 0;
    bool m_haveSelf = false;
    PlayerState m_state, m_previous, m_shown;
    std::deque<Pending> m_pending;
    uint32_t m_sequence = 0;
    float m_accumulator = 0.0f;
    float m_yaw = 0.0f, m_pitch = 0.0f;
    bool m_still = false; // sat down with a movement key held: it does nothing until it is let go
    uint16_t m_target = 0;   // goes with buttons::Grab, or a Gear with buttons::Use
    std::optional<uint32_t> m_choice; // Option::key() of what they picked from the list
    uint16_t m_oneShot = 0; // buttons waiting for the next step
    glm::vec3 m_error{0.0f}; // of the shown position, fading out after a correction
    Stats m_stats;
};

} // namespace ocean
