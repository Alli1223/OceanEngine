#pragma once

#include "engine/boats/Boat.hpp"
#include "engine/characters/Actor.hpp"
#include "engine/characters/Appearance.hpp"
#include "engine/player/Player.hpp"

#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <vector>

namespace ocean {

struct ItemState;
struct SimulationWorld;

// Everybody there is to be seen: one Actor each, for as long as they are around. Whoever knows
// what somebody is doing (sailor() for players, ItemView for the village) says so once a frame.
class PeopleView {
public:
    struct Person {
        Actor actor;
        Dressed look;
        Act act;
        bool seen = false;       // this frame
        bool fromInside = false; // the camera is their head: only their shadow is drawn
        float since = 0.0f;      // since their hands were last busy with something new
    };
    static constexpr uint32_t kPlayers = 0, kTown = 0x1000'0000, kVillagers = 0x2000'0000, kOthers = 0x3000'0000; // keys: these and a number

    void begin(); // of a frame
    void end();   // forgets those who have not been seen
    // Moves them on. Actors keep their motion as long as the key and roughly the place are the same.
    Person& play(uint32_t key, const Appearance& look, const Act& act, float dt);

    // A player, or somebody else of whom a PlayerState is known (id: a key), whatever they are up to. work: 0..1, how far into a stroke with the tool in hand; swing: seconds since the bucket was dipped or emptied
    struct Work {
        bool busy = false;
        float stroke = 0.0f, swing = 1.0f;
        const ItemState* held = nullptr;
        bool placing = false; // what they carry is shown elsewhere
        bool talking = false;
        double time = 0.0;
        float sinceCast = 9.0f; // of a fishing line
        bool eating = false;
        float net = 9.0f; // seconds since it was swung
        Motion pose = Motion::None; // with free hands: what they do meanwhile
        Motion performs = Motion::None; // music or a gesture, whatever they hold (items/Music.hpp)
        double since = 0.0;
        bool still = false; // with the whole body
    };
    Person& sailor(uint32_t id, const PlayerState& state, const Appearance& look, const Work& work, std::span<const BoatState> boats, const SimulationWorld& sim, bool fromInside, float dt);

    const Person* find(uint32_t key) const;
    const std::map<uint32_t, Person>& all() const { return m_people; }

private:
    std::map<uint32_t, Person> m_people;
};

// How things are held. s: how large the thing is drawn
struct Held {
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
};
// The wagon somebody pushes, in the world
Held wagonPose(const PlayerState& by, std::span<const BoatState> boats, const SimulationWorld& sim);
Held inFist(const Actor& who, BodySide side);                               // a handle through the fist: +Y out past the thumb, +Z the way the knuckles strike
Held hanging(const Actor& who, BodySide side);                              // from the fist, upright
Held between(const Actor& who, BodySide from, float reach, bool along);     // a long thing in both hands: from one fist towards the other, +Y along it (or +Z if along); reach: how far past the first fist its origin is
Held spread(const Actor& who);                                              // a sheet between the fists: +X to the left hand, -Z to the reader

} // namespace ocean
