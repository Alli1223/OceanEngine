#pragma once

#include "engine/characters/Outfits.hpp"
#include "engine/world/Props.hpp"
#include "engine/world/Scatter.hpp"
#include "engine/world/WalkMap.hpp"

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

// The people who live in a village and what they do all day. Who they are, where they go and how
// they get there is worked out once from the island's seed; after that, where somebody is at any
// moment is a pure function of the time, so that nothing about them has to be simulated or sent.
//
// Something new for them to do: name it in Doing, give it a row in doings() (VillageLife.cpp) and
// say in findPlaces() where it can be done. A new kind of person: a row in callings().
namespace ocean {

// Time of day as a function of the sea clock.
struct DayClock {
    double base = 0.0, hoursAtBase = 9.5; // it was hoursAtBase at sea time `base`
    float dayMinutes = 24.0f;
    bool paused = false;
    double hoursAt(double time) const { return paused || dayMinutes <= 0.0f ? hoursAtBase : hoursAtBase + (time - base) / secondsPerHour(); } // not wrapped at midnight
    double secondsPerHour() const { return dayMinutes > 0.0f ? static_cast<double>(dayMinutes) * 2.5 : 60.0; }
};

// An evening on which the whole village dances on its square. They come as they finish work, so it
// fills up from kFestivalFrom on, and at kFestivalUntil they go home.
inline constexpr float kFestivalFrom = 17.0f, kFestivalUntil = 23.0f; // hours
struct Festival {
    int16_t cellX = 0, cellZ = 0; // of the island
    int32_t day = 0;              // DayClock::hoursAt() / 24, rounded down
    bool on(double hours) const { return hours >= 24.0 * day + static_cast<double>(kFestivalFrom) && hours < 24.0 * day + static_cast<double>(kFestivalUntil); }
};

enum class Doing : uint8_t { Sleep, Rest, Cook, Sweep, Garden, Tend, Fish, Keep, Browse, Chat, Bench, Drink, Look, Play, Dance, Count };
// Roughly how arms and legs are held; items/VillageView.cpp makes motions of it
enum class Posture : uint8_t { Stand, Carry, Sit, Sip, Wave, Broom, Rod, Gesture, Asleep };
struct DoingInfo {
    const char* saying; // "is ..."
    Posture posture = Posture::Stand;
    std::optional<PropKind> held;
};
const DoingInfo& doingInfo(Doing doing);

// Somewhere to do something.
struct Spot {
    Doing doing = Doing::Look;
    glm::vec3 foot{0.0f}; // where the way there ends
    glm::vec3 at{0.0f};   // where they then are: on the seat, in the bed
    float yaw = 0.0f;
    int house = -1;       // the house it is in
    int group = -1;       // people here keep each other company
    PropKind by = PropKind::Count; // the stall, the bench...
};

struct Calling {
    const char* name; // "the baker"
    struct Hour {
        float from;
        Doing doing;
    };
    std::vector<Hour> day; // in order, ends with going to bed
    std::vector<Outfit> looks;
    float pace = 1.1f; // m/s
    float weight = 1.0f; // how many there are of them
    PropKind needs = PropKind::Count; // only where there is one of these
    bool child = false, lantern = false;
};
const std::vector<Calling>& callings();

struct Villager {
    std::string name;
    uint32_t seed = 0;
    uint8_t calling = 0;
    Outfit look = Outfit::Farmer;
    float size = 1.0f, pace = 1.1f, tint = 0.0f;
    int home = -1;
    struct Stop {
        float from = 0.0f; // hour of the day they set out
        uint16_t spot = 0;
        std::vector<glm::vec3> way; // from the stop before
        std::vector<float> along;   // metres to each point
    };
    std::vector<Stop> day;
    std::vector<Stop> festive; // the same with a festival in it; empty if they don't go
    const Calling& job() const { return callings()[calling]; }
};

struct VillagerPose {
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    bool walking = false, lying = false, indoors = false;
    float speed = 0.0f; // m/s
    Doing doing = Doing::Look; // or on the way to
    Posture posture = Posture::Stand;
    std::optional<PropKind> held;
    PropKind by = PropKind::Count;
    bool seated() const { return posture == Posture::Sit || posture == Posture::Sip || posture == Posture::Rod; }
};

struct VillageLife {
    std::vector<Villager> people;
    std::vector<Spot> spots;
    std::vector<glm::vec3> loop; // where the children run
    std::vector<float> loopAlong;
    std::vector<glm::vec3> hens; // where they scratch about: xyz
    int homes = 0;
    glm::vec3 music{0.0f}; // where the gramophone stands when there is a festival
    float musicYaw = 0.0f;

    // festival: the day of the latest or the next one here, if any
    VillagerPose pose(size_t who, double time, const DayClock& clock, std::optional<int32_t> festival = {}) const;
    // A hen: position and yaw; pecking 0..1
    struct Hen {
        glm::vec3 position;
        float yaw, peck, stride;
    };
    static constexpr int kHensPerYard = 4;
    std::optional<Hen> hen(size_t yard, int which, double time, const DayClock& clock) const; // none at night
};

// solids: collision boxes of everything around the village.
VillageLife settleVillage(const WorldGenerator& world, const Island& island, const IslandLayout& layout, std::span<const Solid> solids);
// The part of the world that takes.
WalkMap::Site villageSite(const Island& island, const IslandLayout& layout);

} // namespace ocean
