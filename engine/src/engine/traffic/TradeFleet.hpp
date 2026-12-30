#pragma once

#include "engine/boats/Boat.hpp"
#include "engine/core/Hash.hpp"
#include "engine/core/NonCopyable.hpp"
#include "engine/traffic/Harbour.hpp"

#include <glm/vec2.hpp>

#include <atomic>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace ocean {

class JobSystem;
struct SimulationWorld;

// The ships of the islanders. They lie at a pier, take on crates of what is made there, sail to
// another village, wait outside until there is a free place, come in, unload and go on. They
// belong to nobody aboard: no wind stops them and nothing holes them, but they keep clear of
// other ships, and people can climb aboard and sail along.
//
// Which kinds of ship take part: BoatType::trade. Where goods stand on deck: BoatType::cargo.
// Server only. Clients get BoatStates like any other, with `trading` filled in; what the crew
// does with the crates is only for show (items/CrewView.cpp).
//
// There are only as many as asked for, and always near the crew: one that is left far behind
// is gone, and another turns up in a harbour out of sight.
class TradeFleet : NonMovable {
public:
    explicit TradeFleet(JobSystem& jobs) : m_jobs(jobs) {}

    struct Surroundings {
        const SimulationWorld& sim;       // its sea set to the moment at the end of the step
        std::span<const BoatState> boats; // the crew's own ships
        std::span<const glm::vec2> people;
        std::span<const uint16_t> boarded; // ships with people on them: these are not taken away
    };
    void step(int wanted, const Surroundings& around, float dt);
    void clear(uint32_t seed); // for another world

    std::span<const BoatState> ships() const { return m_boats; }
    std::vector<uint16_t> takeGone() { return std::exchange(m_gone, {}); } // ids, since the last call
    // Tests and tools: how each of ships() is doing.
    struct Report {
        std::pair<int32_t, int32_t> port; // where she lies, waits or goes
        int berth = -1;                   // that she has or is making for
    };
    std::vector<Report> reports() const;

private:
    using Port = std::pair<int32_t, int32_t>; // the island's cell
    struct Survey {
        std::atomic<bool> done{false};
        std::optional<Harbour> harbour;
    };
    struct Voyage {
        std::atomic<bool> done{false};
        std::vector<glm::vec2> way;
    };
    struct Leg {
        enum class Kind : uint8_t {
            Sail,  // towards a point, bow first
            Line,  // the same, exactly along the line that leads there
            Shift, // hauled there with ropes, whichever way she points, and turned to the heading
            Turn,  // on the spot
        };
        Kind kind = Kind::Sail;
        glm::vec2 to{0.0f}, from{0.0f};
        float heading = 0.0f, speed = 1.0f;
    };
    struct Trader {
        BoatState boat;
        glm::vec2 at{0.0f};
        float heading = 0.0f, speed = 0.0f, turning = 0.0f;
        glm::vec3 lie{0.0f}; // height, pitch and roll on the waves
        std::deque<Leg> legs;
        Port port{};         // where she lies or is bound for
        int berth = -1;
        bool inHarbour = false; // on the move between the piers: one at a time
        uint64_t ticket = 0;    // the lower, the longer she has been waiting
        float clock = 0.0f;     // seconds at the present task
        float stopped = 0.0f;   // seconds that something has been in her way
        float held = 0.0f;      // seconds that she could not move at all without touching somebody
        std::optional<Port> next;
        std::shared_ptr<Voyage> voyage;
    };
    struct Arrival { // a ship on her way that has yet to appear
        uint16_t type = 0;
        Port port{};
        float left = 0.0f; // of the way
        std::shared_ptr<Voyage> voyage;
    };

    // Harbours and who is in them
    void lookAround(const Surroundings& around);
    const Harbour* harbour(Port port) const;
    std::vector<Port> usable() const; // nearest to the crew first
    bool laneClear(const Harbour& h, int berth, uint16_t type, const Surroundings& around) const;
    bool berthFree(const Harbour& h, int berth, uint16_t type, const Surroundings& around, uint16_t self) const;
    std::optional<int> freeBerth(const Harbour& h, uint16_t type, const Surroundings& around, uint16_t self) const;
    bool busy(Port port, uint16_t self) const;
    size_t boundFor(Port port) const;

    // The fleet
    void keepNumbers(int wanted, const Surroundings& around);
    void launch(uint16_t type, glm::vec2 at, float heading, Port port, Trader&& t);
    uint16_t pickType();
    uint8_t pickGood(Port port, const Surroundings& around);
    std::optional<Port> pickPort(Port from);

    // One ship
    void think(Trader& t, const Surroundings& around, float dt);
    void begin(Trader& t, TradeTask task);
    void chooseVoyage(Trader& t, glm::vec2 from, const Surroundings& around);
    void leave(Trader& t, const Harbour& h);
    void enter(Trader& t, const Harbour& h, int berth);
    void backOut(Trader& t, const Harbour& h);
    void toRoads(Trader& t, const Harbour& h);
    std::shared_ptr<Voyage> plan(glm::vec2 from, glm::vec2 to, std::vector<Shoal> shoals, const Surroundings& around);
    const BoatState* inTheWay(const Trader& t, const Surroundings& around) const;
    float giveWay(const Trader& t, const Surroundings& around) const; // radians to starboard
    const BoatState* touching(const Trader& t, glm::vec2 wasAt, float wasHeading, const Surroundings& around) const; // with the step she has just made
    bool haulOff(Trader& t, glm::vec2 from, const Surroundings& around); // a little way, to where there is room
    void move(Trader& t, const Surroundings& around, float dt);
    void show(Trader& t, const Surroundings& around, float dt);

    JobSystem& m_jobs;
    Rng m_rng{0x54ade5u};
    std::map<Port, std::shared_ptr<Survey>> m_surveys;
    std::vector<Port> m_near;
    std::vector<Trader> m_traders;
    std::vector<Arrival> m_arrivals;
    std::vector<BoatState> m_boats;
    std::vector<uint16_t> m_gone;
    uint16_t m_nextId = kFirstTrader;
    uint64_t m_nextTicket = 1;
    float m_age = 0.0f, m_sinceLook = 1e9f, m_sinceCount = 0.0f;
    int m_launched = 0;
};

} // namespace ocean
