#pragma once

#include "engine/world/Furniture.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// The crew's own chart of the sea. It starts out blank: an island goes on it when somebody has
// told of it, seen it, or been there. A course is a row of marks to sail to, one after the other.
// The server keeps it (Adventure); it is sent whenever it has changed.
namespace ocean {

struct BoatState;
struct FittedBoat;
struct PlayerState;

enum class Known : uint8_t { Heard = 1, Seen, Visited, Count }; // Heard: roughly where, not what it looks like
struct ChartedIsland {
    int16_t cellX = 0, cellZ = 0;
    Known known = Known::Heard;
};
inline constexpr size_t kMaxCharted = 600, kMaxCourse = 12;
struct CourseMark {
    glm::vec2 at{0.0f};
    bool port = false; // the harbour of that island: to go alongside there
    bool operator==(const CourseMark&) const = default;
};
struct SeaChart {
    uint32_t revision = 0; // goes up with every change
    std::vector<ChartedIsland> islands; // in the order they were heard of
    std::vector<CourseMark> course;     // the next mark first

    const ChartedIsland* find(const Island& island) const;
    bool learn(const Island& island, Known how); // true if that was news
};

inline constexpr float kMarkReach = 140.0f; // so near a mark at sea is there; at an island, so near its shore
inline constexpr float kHeart = 0.35f; // of an island's radius: a mark in there means the island, not one side of it
inline constexpr float kMarkFurthest = 40000.0f;
// Marks that have been reached or passed come off, as many as there are at once.
// fast: her lines are out to a pier. Only then is she in a port.
int reachMarks(std::vector<CourseMark>& course, glm::vec2 ship, const WorldGenerator& world, bool fast);
// The port of an island, if it has one: where its mark goes. layout: needed for those of the crew's own.
struct IslandLayout;
std::optional<glm::vec2> portOf(const Island& island, const IslandLayout* layout);

// Furniture with the chart on it. Up on the sheet, away from who stands in front, is north.
struct ChartSheet {
    glm::vec3 middle{0.0f}; // in the furniture's space
    glm::vec2 half{0.0f};   // metres of paper
    float tilt = 0.0f;      // radians, towards the reader
    float reach = 0.0f;     // metres of sea from the middle to the left and right edges
};
std::optional<ChartSheet> chartSheet(Furniture kind);
inline constexpr float kChartReach = 3.0f; // how near one has to be to write on it
bool atChart(const PlayerState& player, std::span<const FittedBoat> ships);

// How far the shore is from the centre, in directions evenly round from +X towards +Z.
std::vector<float> coastline(const WorldGenerator& world, const Island& island, size_t directions);

} // namespace ocean
