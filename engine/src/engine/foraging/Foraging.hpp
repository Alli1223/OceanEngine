#pragma once

#include "engine/foraging/FindType.hpp"
#include "engine/world/RockPool.hpp"

#include <glm/vec2.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <utility>
#include <vector>

// Things to gather ashore. Where they lie is a pure function of the world, so the server and all
// clients know the same ones and only what has been picked is sent. It grows again after 24 minutes.
namespace ocean {

struct Island;
struct SimulationWorld;
struct Standing;

struct FindSpot {
    uint32_t key = 0; // the same one, for everybody
    FindKind kind = FindKind::Scallop;
    glm::vec3 position{0.0f}; // on the ground, or on the board of its hive
    float yaw = 0.0f, scale = 1.0f;
    bool hive = false;
    std::optional<RockPool> pool = {}; // that it lives in
    uint16_t target() const { return static_cast<uint16_t>(key & 0x7fffu); } // PlayerInput::target
};

// Where it is at a moment: small creatures move about.
struct FindNow {
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    float effort = 0.0f; // of its wings, or its tail
    bool away = false;   // frightened: out of reach for a few seconds
};
struct Startled {
    uint32_t key = 0;  // FindSpot
    double since = 0.0; // of the sea clock
};
inline constexpr double kShySeconds = 7.0;
inline constexpr size_t kMaxStartled = 24;
inline constexpr float kShyOf = 2.9f, kTooFast = 4.4f; // metres, and metres per second: walking is fine
FindNow findNow(const SimulationWorld& sim, const FindSpot& spot, double time);
inline constexpr float kRoams = 1.2f; // metres: how far a slow one may be from its FindSpot::position
bool present(const SimulationWorld& sim, const FindSpot& spot); // not picked, and up at this hour

// A net is swept from in front of the face to as far as its pole reaches.
inline constexpr float kNetNear = 0.5f, kNetFar = 2.7f, kNetWide = 0.62f, kNetSeconds = 0.62f, kNetMeets = 0.26f;

class ForageMap {
public:
    // Appends those within `radius` of p, also if they have been picked. Places that are still being
    // loaded have none yet, and are asked for.
    void near(const SimulationWorld& sim, glm::vec2 p, float radius, std::vector<FindSpot>& out);

private:
    struct Cell {
        uint64_t used = 0;
        std::vector<FindSpot> spots;
    };
    static bool fill(const SimulationWorld& sim, int x, int z, std::vector<FindSpot>& spots);
    std::map<std::pair<int, int>, Cell> m_cells;
    uint64_t m_calls = 0, m_edits = 0; // WorldEdits::changes()
};

// What the crew has gathered. Seldom changes, and is sent as a message of its own.
struct Picked {
    uint32_t key = 0;
    double until = 0.0; // of the sea clock: then it has grown again. Not sent
};
inline constexpr size_t kMaxPicked = 250; // with more than that, the first ones are back early
inline constexpr uint8_t kBasketRoom = 99; // of each kind
inline constexpr size_t kMaxSalvaged = 400;
struct ForageBox {
    uint32_t revision = 0;
    std::array<uint8_t, kFindKindCount> basket{};
    std::array<uint16_t, kFindKindCount> book{}; // how many so far
    uint8_t pages = 0; // a bit for each that has been completed
    std::vector<Picked> picked; // in that order
    std::vector<uint32_t> salvaged; // sunken chests that are gone for good (world/Undersea.hpp)

    bool found(FindKind k) const { return book[static_cast<size_t>(k)] > 0; }
    uint8_t have(FindKind k) const { return basket[static_cast<size_t>(k)]; }
};
bool completed(const ForageBox& box, const BookPage& page);

inline constexpr double kGrowSeconds = 24.0 * 60.0;
inline constexpr float kBeeSeconds = 14.0f; // they are after whoever has robbed them
inline constexpr size_t kMaxSwarms = 16;
struct Swarm { // of angry bees
    uint8_t player = 0;
    float left = 0.0f; // seconds
};

bool beesAsleep(const SimulationWorld& sim, glm::vec2 p); // at night, and in the rain

// What a merchant gives for one: more where it does not grow, and more to friends.
uint16_t findPrice(FindKind kind, const Island& island, const SimulationWorld& sim, std::span<const Standing> standings = {});

} // namespace ocean
