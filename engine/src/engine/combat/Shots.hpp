#pragma once

#include "engine/audio/Sounds.hpp"
#include "engine/boats/Boat.hpp"
#include "engine/world/Props.hpp"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

// Whatever is fired. Every kind flies the same way and is drawn and heard from the same table: to
// add one, give it a name in ShotKind and a row in shotType() (Shots.cpp).
// The server decides where a shot ends. A flight has a formula, so a client that knows how it began
// can show it at any moment (combat/ShotView.hpp).
namespace ocean {

struct SimulationWorld;

enum class ShotKind : uint8_t { RoundShot, MusketBall, Pellet, Arrow, Cut, Count }; // Cut: what a blade does, a shot that gets no further than its point
enum class ShotEnd : uint8_t { Flying, Water, Ship, Ground, Spent, Person, Count }; // Ground: also rocks, trees, piers and houses

struct ShotType {
    const char* name = "";
    float speed = 70.0f; // m/s, as it leaves
    float drop = 1.0f;   // share of gravity
    int hole = 0;        // it makes in a hull, low down (boats/Damage.hpp); 0 = none
    float kick = 0.0f;   // rad/s of roll it gives the ship it hits
    float lasts = 12.0f; // seconds, if it hits nothing
    float girth = 0.0f;  // how near is near enough to hit a person, metres; 0 = goes past them
    bool clear = false;  // cannot hit the ship it is fired from
    bool sticks = false; // stays where it hits
    float trace = 6.0f;  // seconds it stays known after the end, for all there is to see of it
    // What there is to see and hear
    PropKind mesh = PropKind::RoundShot;
    float smoke = 0.0f, flash = 0.0f; // sizes at the muzzle, metres
    float ahead = 0.0f;               // the muzzle, from where the shot begins
    float trail = 0.0f;               // length of the streak it draws, metres
    float splash = 0.0f;              // 0..1
    float chips = 0.0f;               // size of what flies off what it hits
    float sparks = 0.0f;              // the same, glowing
    Sound report = Sound::CannonFire; // Count = silent
    Sound hit = Sound::HullCrash, land = Sound::AnchorThud; // on a ship, and on anything else
    float loudness = 1.0f;            // of these two
};
const ShotType& shotType(ShotKind kind);

inline constexpr size_t kMaxShots = 96; // known at a time
inline constexpr float kCutSeconds = 0.05f;

struct Shot {
    uint16_t id = 0;
    ShotKind kind = ShotKind::RoundShot;
    uint8_t shooter = 0; // player
    uint8_t salvo = 0, pellet = 0; // out of a hand: PlayerState::salvo, and which one of it
    uint16_t boat = 0;   // it was fired from
    glm::vec3 from{0.0f}, velocity{0.0f};
    double fired = 0.0; // sea time
    ShotEnd end = ShotEnd::Flying;
    float flight = 0.0f; // seconds, once it has ended
    uint16_t struck = 0; // the ship or the player it hit
    glm::vec3 lodged{0.0f}, along{0.0f, 0.0f, 1.0f}; // where, and which way it was going: in the space of the ship, or in the world
    // Only for a client: when it heard of a shot by somebody else, which may be after it was fired
    double heard = -1e9;
    // Only for the server
    float push = 0.0f;    // m/s for whoever it hits
    double looked = -1e9; // it has been followed up to this moment

    glm::vec3 at(float seconds) const;
    glm::vec3 velocityAt(float seconds) const;
    bool flying(double time) const { return time >= fired && (end == ShotEnd::Flying || time < fired + static_cast<double>(flight)); }
    double over() const { return fired + static_cast<double>(end == ShotEnd::Flying ? shotType(kind).lasts : flight); }
    bool same(const Shot& o) const { return salvo ? shooter == o.shooter && salvo == o.salvo && pellet == o.pellet && kind == o.kind : id == o.id; } // also before the server has given it a number
    uint32_t seed() const { return salvo ? (shooter * 65536u + salvo * 256u + pellet) * 2654435761u : id * 7919u; }
};

// A shot that has just ended.
struct Strike {
    Shot shot;
    BoatState* boat = nullptr; // hit
    glm::vec3 local{0.0f}, velocity{0.0f}; // in her space
};
struct Mark { // somebody who can be hit
    uint8_t player = 0;
    glm::vec3 feet{0.0f};
};

class Shots {
public:
    void fire(Shot shot); // gives it its number
    // Moves them on to this time, and tells which have ended.
    std::vector<Strike> step(double time, std::span<BoatState> boats, SimulationWorld& world, std::span<const Mark> people = {});
    const std::vector<Shot>& list() const { return m_shots; } // oldest first
    void clear() { m_shots.clear(); }

private:
    std::vector<Shot> m_shots;
    uint16_t m_next = 1;
};

} // namespace ocean
