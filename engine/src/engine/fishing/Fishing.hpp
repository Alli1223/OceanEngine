#pragma once

#include "engine/core/Hash.hpp"
#include "engine/fishing/FishType.hpp"
#include "engine/fishing/Shoals.hpp"
#include "engine/fishing/Tackle.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <vector>

// Lines in the water. The server works them out, 60 times a second: a bobber flies, floats on the real
// waves and is held by so many metres of line, so behind a ship under way it is towed along. Fish come
// up to it, nibble, and pull it under; whoever strikes in time has a fight on their hands, in newtons:
// the fish pulls as hard as it can, and the rod takes only so much. Rules and numbers are all here,
// the fish and the tackle are tables (FishType, Tackle), and drawing it is up to FishingView.
namespace ocean {

struct BoatState;
struct PlayerState;
struct SimulationWorld;

enum class LinePhase : uint8_t {
    Flight,  // the bobber is in the air
    Adrift,  // in the water, nobody interested
    Stalk,   // a fish comes up to it
    Nibble,
    Bite,    // it goes under: strike now
    Fight,
    Landing, // the fish is in the air, on its way into somebody's arms
    Count
};

struct FishingLine {
    uint8_t player = 0;
    LinePhase phase = LinePhase::Flight;
    glm::vec3 bobber{0.0f};   // in the world
    glm::vec3 velocity{0.0f}; // of the bobber, or of the fish that has it
    float length = 0.0f;      // of the line that is out
    float tension = 0.0f;     // share of what it takes
    float strain = 0.0f;      // at 1 it snaps
    float stamina = 1.0f;     // of the fish
    // From Stalk on
    FishKind kind = FishKind::Sardine;
    uint16_t weight = 1; // packFish()
    uint32_t key = 0;    // Swimmer::key: that one is not with its shoal any more
    glm::vec3 fish{0.0f};

    bool hasFish() const { return phase >= LinePhase::Stalk; }
};
inline constexpr size_t kMaxFishingLines = 16, kMaxStrays = 16;

// What there is to tell somebody whose line has come in empty.
enum class LineNews : uint8_t { GotAway, Spooked, Snapped, ShookOff, Fouled, OnDeck, Ashore, Count };

// --- What the crew has: seldom changes, and is sent as a message of its own
struct Stowed {
    uint16_t chest = 0; // Fitting::worth of the chest it is in
    uint8_t type = 0;   // of item
    uint16_t worth = 0;
};
inline constexpr size_t kMaxStowed = 60, kChestRoom = 12;
struct CatchRecord {
    uint16_t count = 0;
    uint16_t best = 0; // packFish(): the heaviest
};
struct TackleBox {
    uint32_t revision = 0;
    std::array<uint8_t, kRodCount> rods{};
    uint16_t bobbers = 0; // a bit for each kind
    std::vector<Stowed> larder;
    std::array<CatchRecord, kFishKindCount> book{};

    bool has(BobberKind k) const { return (bobbers >> static_cast<int>(k) & 1) != 0; }
};
TackleBox firstTackle();
size_t stowedIn(const TackleBox& box, uint16_t chest);
// Rods in the rack: what the crew owns, less what is in somebody's hands.
std::array<uint8_t, kRodCount> rodsInRack(const TackleBox& box, std::span<const uint8_t> inHands); // PlayerState::rod of everybody

inline constexpr float kChargeSeconds = 1.15f; // for a cast at full power

// Where the tip of the rod is, near enough: the server doesn't know how the rod is bent.
glm::vec3 rodTip(const PlayerState& player, std::span<const BoatState> boats);

class Fishing {
public:
    explicit Fishing(uint32_t seed) : m_rng(hashCombine(seed, 0xf15fu)) {}

    struct Angler {
        uint8_t id;
        PlayerState* state;
    };
    struct Landed {
        uint8_t player;
        FishKind kind;
        float weight;
        glm::vec3 at; // world
    };
    struct News {
        uint8_t player;
        LineNews what;
    };
    void cast(uint8_t player, PlayerState& state, float power, std::span<const BoatState> boats);
    void bringIn(uint8_t player); // whatever is on it is gone
    void step(std::span<const Angler> anglers, std::span<const BoatState> boats, const SimulationWorld& sim, float dt);
    void clear() { m_rigs.clear(), m_strays.clear(), m_shoals.clear(); }

    const std::vector<FishingLine>& lines() const { return m_lines; }
    const std::vector<uint32_t>& strays() const { return m_keys; } // fish that have left their shoal for a while
    std::vector<Landed> landed; // in the last step
    std::vector<News> news;

    // For tests and tools: this fish takes the bait as soon as the bobber floats.
    void tempt(FishKind kind, float weight) { m_next = {kind, weight}, m_tempted = true; }

private:
    struct Rig {
        FishingLine line;
        float clock = 0.0f;   // seconds in this phase
        float waiting = 0.0f; // since anybody last took an interest
        float timer = 0.0f, side = 0.0f, tip = 0.0f;
        float slack = 0.0f, foul = 0.0f, dip = 0.0f;
        int nibbles = 0;
        bool running = true, held = true, airborne = false;
        glm::vec3 from{0.0f};
    };
    void enter(Rig& rig, LinePhase phase) { rig.line.phase = phase, rig.clock = 0.0f; }
    void lose(Rig& rig, float rest); // the fish goes, the bobber stays
    bool drift(Rig& rig, const PlayerState& who, glm::vec3 tip, bool pressed, std::span<const BoatState> boats, const SimulationWorld& sim, float dt);
    bool fly(Rig& rig, const PlayerState& who, glm::vec3 tip, std::span<const BoatState> boats, const SimulationWorld& sim, float dt);
    bool fight(Rig& rig, const PlayerState& who, glm::vec3 tip, std::span<const BoatState> boats, const SimulationWorld& sim, float dt);
    void lookForFish(Rig& rig, const PlayerState& who, float towed, const SimulationWorld& sim);
    float appetite(const Rig& rig, const PlayerState& who, FishKind kind, float weight, float towed) const;

    Rng m_rng;
    Shoals m_shoals;
    std::map<uint8_t, Rig> m_rigs;
    std::vector<FishingLine> m_lines;
    struct Stray {
        uint32_t key;
        double until;
    };
    std::vector<Stray> m_strays;
    std::vector<uint32_t> m_keys;
    double m_now = 0.0;
    struct Next {
        FishKind kind = FishKind::Sardine;
        float weight = 1.0f;
    } m_next;
    bool m_tempted = false;
};

} // namespace ocean
