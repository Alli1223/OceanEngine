#pragma once

#include "engine/core/Hash.hpp"
#include "engine/items/Item.hpp"
#include "engine/player/Player.hpp"
#include "engine/world/Scatter.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

// What there is to do: things lying about, treasure maps, digging, gold and the
// people who pay it. The server runs an Adventure; clients get its state.
namespace ocean {

struct Island;
struct SimulationWorld;
class JobSystem;

inline constexpr size_t kMaxItems = 32, kMaxHunts = 4, kMaxHoles = 8, kMaxEvents = 4;
inline constexpr int kDigStrokes = 4;       // to get down to a chest
inline constexpr float kDigSeconds = 0.85f; // per stroke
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
enum class EventKind : uint8_t { MapInBottle, MapFromTrader, TreasureFound, NothingHere, Sold, TooManyMaps, NoMapsLeft, Count };
struct AdventureEvent {
    uint16_t sequence = 0;
    EventKind kind = EventKind::MapInBottle;
    uint8_t player = 0;
    uint16_t value = 0; // gold, or the hunt
};
struct AdventureState {
    double time = 0.0;
    uint32_t gold = 0;
    std::vector<ItemState> items;
    std::vector<Hunt> hunts;
    std::vector<Hole> holes;
    std::vector<AdventureEvent> events; // the latest, oldest first
};

std::string townspersonName(const Townsperson& person);
uint16_t salePrice(const ItemState& item);

// What "use" would do with the things and people around. Client and server ask the same question.
struct Interaction {
    enum class Kind : uint8_t { PickUp, Read, PutDown, AskForMap, Sell } kind;
    uint16_t target = 0; // PlayerInput::target
    float aim = 0.0f;    // how straight at it they look, -1..1
};
std::optional<Interaction> findInteraction(uint8_t player, const PlayerState& state, std::span<const ItemState> items, std::span<const BoatState> boats, const SimulationWorld& sim);
// The village somebody is in, if it has been loaded.
std::shared_ptr<const IslandLayout> villageAround(glm::vec3 p, const SimulationWorld& sim);

class Adventure {
public:
    explicit Adventure(uint32_t seed) : m_rng(hashCombine(seed, 0x7a11u)) {}
    void newWorld(); // keeps the gold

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
    // For tests and tools
    ItemState* spawn(uint8_t type, glm::vec3 position, uint16_t boat = 0, uint16_t worth = 0);
    bool giveMap(uint8_t tier, uint8_t player, glm::vec2 from, SimulationWorld& sim, bool here = false);

private:
    struct Hands {
        bool acting = false;
        float dig = 0.0f; // seconds into the stroke
    };
    void tell(EventKind kind, uint8_t player, uint16_t value = 0);
    void strike(uint8_t id, const PlayerState& player, const SimulationWorld& sim);
    std::optional<glm::vec2> treasureSpot(const Island& island, SimulationWorld& sim);
    void washUpBottle(const Island& island, glm::vec2 visitor, SimulationWorld& sim);
    glm::vec3 arms(const PlayerState& player) const;

    AdventureState m_state;
    Rng m_rng;
    uint16_t m_nextItem = 1, m_nextHunt = 1, m_nextEvent = 1;
    std::map<uint8_t, Hands> m_hands;
    std::set<uint64_t> m_visited; // islands that have had their bottle
    struct Before {
        glm::vec3 velocity{0.0f}, spin{0.0f}, acceleration{0.0f}, twist{0.0f}, position{0.0f};
    };
    std::map<uint16_t, Before> m_boats; // to know how they are being thrown about
    std::vector<BoatMotion> m_motions;
    float m_sinceLook = 1e9f;
};

} // namespace ocean
