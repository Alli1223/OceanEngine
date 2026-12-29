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

enum class ShotKind : uint8_t { RoundShot, Count };
enum class ShotEnd : uint8_t { Flying, Water, Ship, Ground, Spent, Count }; // Ground: also rocks, trees, piers and houses

struct ShotType {
    const char* name = "";
    float speed = 70.0f; // m/s, as it leaves
    float drop = 1.0f;   // share of gravity
    int hole = 0;        // it makes in a hull, low down (boats/Damage.hpp); 0 = none
    float kick = 0.0f;   // rad/s of roll it gives the ship it hits
    // What there is to see and hear
    PropKind mesh = PropKind::RoundShot;
    float smoke = 0.0f, flash = 0.0f; // sizes at the muzzle, metres
    float splash = 0.0f;              // 0..1
    float chips = 0.0f;               // size of what flies off what it hits
    Sound report = Sound::CannonFire;
};
const ShotType& shotType(ShotKind kind);

inline constexpr size_t kMaxShots = 24;       // known at a time: they fit in one packet
inline constexpr float kLongestFlight = 12.0f; // seconds
inline constexpr float kShotTrace = 6.0f;      // seconds it stays known after the end, for smoke and splinters

struct Shot {
    uint16_t id = 0;
    ShotKind kind = ShotKind::RoundShot;
    uint8_t shooter = 0; // player
    uint16_t boat = 0;   // it was fired from: flies clear of her
    glm::vec3 from{0.0f}, velocity{0.0f};
    double fired = 0.0; // sea time
    ShotEnd end = ShotEnd::Flying;
    float flight = 0.0f; // seconds, once it has ended
    uint16_t struck = 0; // the ship it hit

    glm::vec3 at(float seconds) const;
    glm::vec3 velocityAt(float seconds) const;
    bool flying(double time) const { return time >= fired && (end == ShotEnd::Flying || time < fired + static_cast<double>(flight)); }
};

// A shot that has just ended.
struct Strike {
    Shot shot;
    BoatState* boat = nullptr; // hit
    glm::vec3 local{0.0f}, velocity{0.0f}; // in her space
};

class Shots {
public:
    void fire(Shot shot); // gives it its number
    // Moves them on to this time, and tells which have ended.
    std::vector<Strike> step(double time, std::span<BoatState> boats, SimulationWorld& world);
    const std::vector<Shot>& list() const { return m_shots; } // oldest first
    void clear() { m_shots.clear(); }

private:
    std::vector<Shot> m_shots;
    uint16_t m_next = 1;
    double m_time = 0.0;
};

} // namespace ocean
