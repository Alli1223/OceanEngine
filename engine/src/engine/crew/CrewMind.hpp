#pragma once

#include "engine/boats/Mooring.hpp"
#include "engine/items/SeaChart.hpp"
#include "engine/traffic/Harbour.hpp"
#include "engine/core/Hash.hpp"
#include "engine/core/NonCopyable.hpp"
#include "engine/crew/Crew.hpp"
#include "engine/items/Adventure.hpp"
#include "engine/items/Lookout.hpp"
#include "engine/player/Player.hpp"
#include "engine/world/WalkMap.hpp"

#include <atomic>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace ocean {

class JobSystem;

// What goes on in the heads of the hired hands. The server gives each of them a body like a
// player's and asks here, once a step, which keys they press: they walk, steer, haul and fish by
// the same rules as everybody else. What concerns the whole ship, where she is bound and how much
// sail she is to carry, they decide together. Server only.
class CrewMind : NonMovable {
public:
    explicit CrewMind(JobSystem& jobs) : m_jobs(jobs) {}

    struct Person {
        uint8_t id;
        PlayerState* state;
    };
    struct Around {
        std::span<const BoatState> boats; // all of them, as they are now
        uint16_t ship = 0;                // the one the hands belong to
        SimulationWorld& sim;             // its sea set to `time`
        Adventure& adventure;
        std::span<const Person> players;
        std::span<const Person> hands;
        double time = 0.0;
    };

    const CrewBook& book() const { return m_book; }
    const Hand* anybody(uint8_t id, double time) const { // of the crew, or on a beach
        for (const Castaway& c : m_book.castaways)
            if (c.hand.id == id) return time < c.until ? &c.hand : nullptr;
        return m_book.find(id);
    }
    void restore(CrewBook book);  // from a save
    void clear();                 // nobody
    void forgetShip();            // she is somewhere else, or another one

    // What a player has said to somebody, or signed. True if it was one of these orders.
    bool obey(uint8_t player, const PlayerState& state, uint16_t order, const Around& around);
    void hire(const Applicant& who, double time, std::optional<Temper> temper = {}); // tests and tools: just like that
    void assign(uint8_t id, CrewTask task) { if (Hand* h = hand(id)) take(*h, task, 0.0); } // likewise
    void provoke(uint8_t id, Mischief what, double time); // likewise
    void condemn(uint8_t id) { m_minds[id].plank = true, m_minds[id].stage = 0, m_minds[id].clock = 0.0f; } // likewise: over the plank
    void upset(uint8_t id, uint8_t hunger) { m_minds[id].hunger = 0.01f * static_cast<float>(hunger); }

    void tire(uint8_t id, uint8_t tired, bool starving = false) { m_minds[id].tired = 0.01f * static_cast<float>(tired); if (starving) m_minds[id].hunger = 1.0f, m_minds[id].starved = 1e3f; } // likewise
    void cheer(uint8_t id, float mood) { m_minds[id].mood = mood; }                    // likewise: how happy they are
    void longFor(uint8_t id, const CrewWish& wish) { if (Hand* h = hand(id)) h->wish = wish; } // likewise
    void drill(uint8_t id, CrewTask task, uint8_t practice) { if (Hand* h = hand(id)) h->practice[static_cast<size_t>(task)] = practice; } // likewise
    void owe(uint32_t gold) { m_book.owed = gold; } // likewise
    void stir() { for (const Hand& h : m_book.hands) m_minds[h.id].mood = 0.1f; m_sour = 1000.0f; } // likewise: a mutiny
    void dress(Uniform uniform) { m_book.uniform = uniform; }                          // likewise
    void maroon(uint8_t id, glm::vec3 beach, bool angry, double stay, const Around& around); // likewise: on that beach

    void step(const Around& around, float dt); // once, before the hands
    // What this one does next. Nothing: they are being moved from here, and are not to be stepped.
    std::optional<PlayerInput> think(uint8_t id, PlayerState& body, const Around& around, float dt);
    void publish(); // after that: has anything changed that everybody should know?

    // Lines to cast off that nobody could get at from where they stood
    std::vector<uint8_t> takeCastOff() { return std::exchange(m_castOff, {}); }
    // Hauled in or out of a harbour, or off a shoal
    const std::optional<Warping>& warping() const { return m_warping; }
    std::optional<float> takeTie() { return std::exchange(m_tie, {}); } // she lies alongside: lines out on that side, 1 = port
    struct Report { // tests and tools
        bool voyage = false, planned = false;
        size_t legs = 0;
        float left = 0.0f; // metres of the way
        float canvas = 0.0f;
        bool warping = false;
        int shoves = 0; // how often somebody had to be helped past something
        bool mapped = false;
    };
    Report report() const;

private:
    struct Memory {
        uint64_t key;
        double until;
    };
    struct Mind {
        uint32_t sequence = 0;
        Rng rng{1};
        // Walking
        std::vector<glm::vec3> way;
        size_t at = 0;
        glm::vec3 goal{1e9f}, last{0.0f};
        float stuck = 0.0f, sinceLast = 0.0f, retry = 0.0f; // seconds without getting any further; until they look for a way again
        float ahead = 1e9f;               // metres: the least that has been left of the way
        // What they are at
        int stage = 0;
        float clock = 0.0f, wait = 0.0f, pause = 0.0f;
        int sail = -1, tries = 0;
        int post = -1; // the station, or the ladder, they are on their way to: from halfway between two either is the nearest
        glm::vec3 spot{0.0f};
        float look = 0.0f;
        std::optional<std::pair<uint16_t, uint8_t>> piece; // a fitting, and the use of it
        std::vector<Memory> remembered; // that they have called out, or could not get to
        std::optional<Sight> sight;
        int sweep = 0;
        bool under = false; // way: the navigator has the ship moving
        // How they are
        float mood = 0.7f, hunger = 0.0f, trouble = 0.0f, calm = 120.0f, good = 0.0f, said = 0.0f, adrift = 0.0f;
        float tired = 0.0f, starved = 0.0f; // the latter: seconds with nothing in their stomach
        enum class Spent : uint8_t { No, Tired, Hungry } spent = Spent::No; // in their room until that is better
        bool dining = false, served = false; // it is dinner time, and they have come; they have eaten
        float misled = 0.0f; // seconds left of their mischief
        bool eating = false, plank = false;
        // In the galley
        bool batch = false; // cooking what is in the fish chest, until it is empty
        bool meal = false;  // what they carry is for themselves
        uint16_t box = 0;   // the chest they are taking a fish to
        // Work
        int leak = -1, gun = -1;
        bool pumping = false;
        bool ashore = false;  // on purpose, not overboard
        size_t step = 0;      // of the captain's trail
        float gone = 0.0f;    // metres along a line
        float lesson = 0.0f, praised = 1e9f;
        // Company
        uint8_t partner = 0;
        float talk = 0.0f;
        float fed = 0.0f;
    };
    struct Act { // one of them, at this step
        Hand& hand;
        Mind& mind;
        PlayerState& body;
        const BoatState& boat;
        const Around& around;
        PlayerInput& in;
        float dt;
    };
    struct Plan {
        std::atomic<bool> done{false};
        std::vector<glm::vec2> way;
        std::optional<Harbour> home, port; // that she lies in; that she is to go to
        bool blind = false;                // nobody knows yet what the port looks like
    };
    struct Voyage {
        CourseMark mark;
        std::shared_ptr<Plan> plan;
        std::vector<glm::vec2> way; // nothing until it has been worked out
        bool ending = false;        // that mark has been struck off: only to the end of the way
        bool stopping = false;
        bool anchored = false;
        float trimmed = 1e9f;       // seconds since the sails were last seen to
        std::optional<Harbour> home, port; // as in Plan
        bool blind = false;
        enum class Warp : uint8_t { None, Out, In, Off } warp = Warp::None; // Off: a shoal
        std::deque<WarpLeg> legs;
        float side = 1.0f;          // at the pier
        Outline lies;
        float waited = 0.0f, tying = 0.0f, slow = 0.0f, planned = 0.0f; // seconds
    };
    struct Broadside {
        float side = 1.0f;
        glm::vec2 at{0.0f}; // the captain has pointed there
        double until = 0.0;
    };
    struct Floor {
        std::atomic<bool> done{false};
        std::unique_ptr<const WalkMap> map;
    };

    Hand* hand(uint8_t id);
    void take(Hand& hand, CrewTask task, double time);
    void say(Hand& hand, CrewTopic topic, double time, uint8_t about = 0);
    void remove(uint8_t id, bool gone);
    void feel(Hand& hand, Mind& mind, const Around& around, float dt);
    void misbehaves(Hand& hand, Mind& mind, const Around& around, std::optional<Mischief> what = {});

    // Getting about. True once it is done.
    const WalkMap* floor() const { return m_floor ? m_floor->map.get() : nullptr; }
    void layFloor(const BoatState& boat);
    bool free(Act& a);
    bool walk(Act& a, glm::vec3 to, float near = 0.4f, bool run = false);
    void face(Act& a, float yaw, float pitch = 0.0f);
    void lookAt(Act& a, glm::vec3 local);
    bool man(Act& a, StationKind kind, uint32_t index);
    bool settle(Act& a, uint16_t fitting, uint8_t use);
    void idle(Act& a, glm::vec3 near, float reach);
    bool company(const Act& a, float reach) const;
    std::optional<glm::vec3> spotNear(Mind& mind, glm::vec3 near, float reach) const;

    // Tasks
    void navigate(Act& a);
    void sails(Act& a);
    void galley(Act& a);
    const Fitting* larderFor(const Act& a, bool raw) const;
    std::optional<std::pair<uint16_t, uint8_t>> fireNear(const Act& a) const;
    bool before(Act& a, const Fitting& chest); // true: they stand there and look at it
    void lookout(Act& a);
    void relax(Act& a);
    std::optional<std::pair<uint16_t, uint8_t>> bedOf(const Act& a) const;
    void wearOut(Hand& hand, Mind& mind, const Around& around, float dt);
    void retire(Act& a);
    bool dine(Act& a); // false: they have something else to do
    void serve(Hand& hand, Mind& mind, const Around& around);
    bool heaveTo(Act& a); // true: the ship can be left to herself
    bool eat(Act& a); // false: there is nothing
    void misbehave(Act& a);
    bool walkPlank(Act& a);
    // CrewWork.cpp
    bool along(Act& a, const std::vector<glm::vec3>& way, bool back, float pace);
    void aboard(Act& a);
    bool repair(Act& a); // false: there is nothing to repair
    void carpenter(Act& a);
    void gunner(Act& a);
    std::optional<Person> landed(const Around& around, const BoatState& boat) const;
    bool shore(Act& a);
    bool mate(Act& a);
    // CrewLife.cpp
    void learn(Hand& hand, Mind& mind, const Around& around, float dt);
    void practise(Hand& hand, CrewTask task, int points, const Around& around);
    float companyOf(const Hand& hand) const;
    bool seekCompany(Act& a);
    void converse(Act& a);
    void sulk(Act& a);
    bool spare(const Hand& hand) const;
    void gatherBand(const Around& around, const BoatState& boat);
    void music(Act& a);
    void wishes(const Around& around, const BoatState& boat, float dt);
    void grantWish(Hand& hand, CrewWish::Kind kind, const Around& around);
    void shares(const Around& around);
    float grudge() const;
    void brew(const Around& around, const BoatState& boat, float dt);
    void rise(const Around& around, const BoatState& boat);
    void makePeace(const Around& around);
    void strike(Act& a);
    void washUp(uint8_t id, const PlayerState& body, const Around& around);
    void takeBack(const Castaway& who, double time);
    void stranded(Hand& hand, Mind& mind, PlayerState& body, const Around& around, PlayerInput& in, float dt);
    bool workSails(Act& a, float canvas, bool finely); // true: there is nothing left to do
    void steer(Act& a);
    float headingError(const BoatState& boat, const Around& around) const;
    float left(const BoatState& boat) const; // metres of the voyage
    bool clearAhead(const BoatState& boat, const Around& around, float reach) const;
    std::optional<std::pair<uint16_t, uint8_t>> choosePiece(Act& a, bool bed);
    const Fitting* fitting(const Act& a, uint16_t id) const;
    std::shared_ptr<Plan> plan(const BoatState& boat, const CourseMark& mark, const Around& around);
    void setOut(const BoatState& boat, const CourseMark& mark, const Around& around);
    bool warp(const BoatState& boat, const Around& around, float dt); // true: she is being warped
    bool findBerth(const BoatState& boat, const Around& around);
    void watchTheWay(const BoatState& boat, const Around& around, float dt);
    Hand* sailHand();
    bool onDuty(CrewTask task) const; // is anybody seeing to that?

    JobSystem& m_jobs;
    CrewBook m_book;
    std::vector<Hand> m_told; // what the book said when it last changed
    std::map<uint8_t, Mind> m_minds;
    std::shared_ptr<Floor> m_floor, m_nextFloor;
    std::shared_ptr<const std::vector<Solid>> m_floorOf;
    std::optional<Voyage> m_voyage;
    std::optional<Warping> m_warping;
    std::optional<float> m_tie;
    std::optional<std::pair<CourseMark, double>> m_layover; // she has just put in: that mark has time until then
    std::optional<CourseMark> m_refused; // a mark there is no way to
    float m_canvas = 0.0f;              // how much sail she is to carry
    std::optional<uint8_t> m_sailOrder; // the captain wants this much of it, in kSailSteps, until somebody else navigates
    bool m_held = true;                 // by her anchor or her lines
    bool m_helmTaken = false;           // by a player
    bool m_atRopes = false;             // likewise
    std::vector<uint8_t> m_castOff;
    bool m_dinner = false;              // it is time
    int m_plates = 0;                   // left of the fish on the table
    bool m_alarm = false;               // she takes in water
    std::optional<Broadside> m_broadside;
    std::vector<glm::vec3> m_trail;     // where the captain has walked ashore, metre by metre
    uint8_t m_musician = 0, m_ringleader = 0;
    float m_wishing = 0.0f, m_looking = 0.0f, m_sour = 0.0f, m_share = 0.0f;
    uint16_t m_event = 0;
    std::optional<uint32_t> m_gold;     // the ship's, as last seen
    int m_shoves = 0;
    Rng m_rng{0xc2e3u};
};

} // namespace ocean
