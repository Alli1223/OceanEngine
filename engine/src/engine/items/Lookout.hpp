#pragma once

#include "engine/boats/Boat.hpp"
#include "engine/world/SeaLife.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>

// Keeping a lookout: what somebody sees where they look, and calling it out to the crew.
// Client (what the spyglass shows) and server (what is called) ask the same question.
// Another kind of thing to spot: name it in SightKind, find it in lookOut(), and say how
// it is called and marked in LookoutHud.cpp.
namespace ocean {

class SeaSurface;
struct PlayerState;

enum class SightKind : uint8_t { Spot, Land, Ship, Storm, Fog, Whales, Wreck, Count }; // Spot: nothing in particular, "over there". Wreck: only hired lookouts see one

struct Sight {
    SightKind kind = SightKind::Spot;
    glm::vec2 position{0.0f};
    float distance = 0.0f; // to its near side
    bool clear = false;    // close enough to tell what exactly it is
    std::optional<Island> island;
    uint16_t boat = 0;
    std::optional<Pod> pod;
};
// Called out: every one of the crew sees where, for a while.
struct Sighting {
    uint16_t id = 0;
    SightKind kind = SightKind::Spot;
    uint8_t player = 0;
    bool clear = false;
    glm::vec2 position{0.0f};
    double until = 0.0;
};
inline constexpr size_t kMaxSightings = 6;
inline constexpr double kSightingSeconds = 90.0;

inline constexpr float kSpyglassReach = 1.6f;  // how much further one sees with it
inline constexpr float kFurthest = 3200.0f;    // nobody makes out anything beyond this
// How far away the coast of an island can be to be noticed. The higher one stands, the further.
float sightRange(float eyeHeight, bool spyglass, float fog);

// boats: at this moment. aboard: her own people don't report her.
Sight lookOut(glm::vec3 eye, glm::vec3 direction, bool spyglass, uint16_t aboard, std::span<const BoatState> boats, const WorldGenerator& world, const SeaSurface& sea);
Sight lookOut(const PlayerState& player, std::span<const BoatState> boats, const WorldGenerator& world, const SeaSurface& sea);

} // namespace ocean
