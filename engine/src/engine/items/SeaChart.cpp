#include "engine/items/SeaChart.hpp"

#include "engine/items/Fittings.hpp"
#include "engine/player/Player.hpp"
#include "engine/world/Scatter.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace ocean {

const ChartedIsland* SeaChart::find(const Island& island) const {
    const auto it = std::ranges::find_if(islands, [&](const ChartedIsland& c) { return c.cellX == island.cellX && c.cellZ == island.cellZ; });
    return it != islands.end() ? &*it : nullptr;
}

bool SeaChart::learn(const Island& island, Known how) {
    if (std::abs(island.cellX) > 32000 || std::abs(island.cellZ) > 32000) return false;
    const auto it = std::ranges::find_if(islands, [&](const ChartedIsland& c) { return c.cellX == island.cellX && c.cellZ == island.cellZ; });
    if (it != islands.end()) {
        if (it->known >= how) return false;
        it->known = how;
    } else {
        if (islands.size() >= kMaxCharted) { // no more room on the paper: hearsay goes first, then what is oldest
            const auto rumour = std::ranges::find(islands, Known::Heard, &ChartedIsland::known);
            islands.erase(rumour != islands.end() ? rumour : islands.begin());
        }
        islands.push_back({static_cast<int16_t>(island.cellX), static_cast<int16_t>(island.cellZ), how});
    }
    ++revision;
    return true;
}

std::optional<glm::vec2> portOf(const Island& island, const IslandLayout* layout) {
    if (layout && !layout->berths.empty()) return glm::vec2(layout->berths.front().edge.x, layout->berths.front().edge.z);
    return island.village && !layout ? std::optional(island.bay) : std::nullopt;
}

int reachMarks(std::vector<CourseMark>& course, glm::vec2 ship, const WorldGenerator& world, bool fast) {
    auto reached = [&](size_t i) {
        const glm::vec2 mark = course[i].at;
        const float away = glm::length(mark - ship);
        if (course[i].port) return fast && away < 2.0f * kMarkReach;
        if (away < kMarkReach) return true;
        if (away > 2000.0f) return false;
        if (const auto island = world.nearestIsland(mark, 1.0f)) { // on land: along its shore, on that side of it
            const auto near = world.nearestIsland(ship, kMarkReach);
            if (!near || near->id() != island->id()) return false;
            const glm::vec2 side = mark - island->center, here = ship - island->center;
            return glm::length(side) < kHeart * island->radius || glm::dot(side, here) > 0.8f * glm::length(side) * glm::length(here);
        }
        // Cut the corner: already closer to the next one than this mark is
        return i + 1 < course.size() && away < 3.0f * kMarkReach && glm::length(course[i + 1].at - ship) < glm::length(course[i + 1].at - mark);
    };
    int gone = 0;
    while (!course.empty() && reached(0)) course.erase(course.begin()), ++gone;
    return gone;
}

std::optional<ChartSheet> chartSheet(Furniture kind) {
    switch (kind) {
    case Furniture::ChartTable: return ChartSheet{{0.0f, 0.864f, 0.0f}, {0.74f, 0.47f}, 0.0f, 3600.0f};
    case Furniture::ChartStand: return ChartSheet{{0.0f, 0.985f, 0.0f}, {0.36f, 0.25f}, 0.30f, 2600.0f};
    default: return std::nullopt;
    }
}

bool atChart(const PlayerState& p, std::span<const FittedBoat> ships) {
    const auto ship = std::ranges::find(ships, p.boat, &FittedBoat::boat);
    return p.boat && ship != ships.end() && std::ranges::any_of(ship->fittings, [&](const Fitting& f) {
        return f.spec().furniture() && chartSheet(kPieces[static_cast<size_t>(f.spec().piece)].kind) && glm::length(f.position - p.position) < kChartReach;
    });
}

std::vector<float> coastline(const WorldGenerator& world, const Island& island, size_t directions) {
    std::vector<float> out(directions);
    for (size_t k = 0; k < directions; ++k) {
        const float a = glm::two_pi<float>() * static_cast<float>(k) / static_cast<float>(directions);
        const glm::vec2 way{std::cos(a), std::sin(a)};
        const float step = 0.02f * island.radius;
        float r = 1.65f * island.radius;
        while (r > 0.25f * island.radius && world.height(island, island.center + way * r) < 0.0f) r -= step;
        out[k] = r;
    }
    // Drawn by hand: a headland is a round thing, not a spike
    std::vector<float> drawn(directions);
    for (size_t k = 0; k < directions; ++k) drawn[k] = 0.5f * out[k] + 0.25f * (out[(k + 1) % directions] + out[(k + directions - 1) % directions]);
    return drawn;
}

} // namespace ocean
