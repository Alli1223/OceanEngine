#include "engine/items/Reputation.hpp"

#include "engine/world/WorldGenerator.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace ocean {

namespace {
constexpr double kNotice = 1.5; // hours they need to hang up the lights
}

const RegardInfo& regardInfo(Regard regard) {
    static constexpr std::array<RegardInfo, static_cast<size_t>(Regard::Count)> kInfo{{
        {0, "a stranger"},
        {10, "a known face"},
        {30, "a friend"},
        {60, "a dear friend"},
        {120, "one of the family"},
    }};
    return kInfo[std::min(static_cast<size_t>(regard), kInfo.size() - 1)];
}

const Standing* standingWith(std::span<const Standing> standings, const Island& island) {
    const auto it = std::ranges::find_if(standings, [&](const Standing& s) { return s.cellX == island.cellX && s.cellZ == island.cellZ; });
    return it != standings.end() ? &*it : nullptr;
}

Regard regardFor(int points) {
    auto r = static_cast<size_t>(Regard::Count) - 1;
    while (r > 0 && points < regardInfo(static_cast<Regard>(r)).points) --r;
    return static_cast<Regard>(r);
}
Regard regardOf(std::span<const Standing> standings, const Island& island) {
    const Standing* s = standingWith(standings, island);
    return s ? regardFor(s->points) : Regard::Stranger;
}

int discountFor(Regard regard) { return 3 * static_cast<int>(regard); }
int premiumFor(Regard regard) { return 4 * static_cast<int>(regard); }

int festivalsEarned(int points) {
    const int first = regardInfo(Regard::Dear).points;
    return points < first ? 0 : 1 + (points - first) / kFestivalEvery;
}

int32_t nextFestival(const Standing& standing, double time, const DayClock& clock) {
    const double hours = clock.hoursAt(time);
    auto day = static_cast<int32_t>(std::floor(hours / 24.0));
    if (!clock.paused && hours - 24.0 * day > static_cast<double>(kFestivalFrom) - kNotice) ++day;
    return standing.festival == kNoFestival ? day : std::max(day, standing.festival + 2); // everybody needs a night's sleep
}

uint16_t festivalPresent(Regard regard) { return static_cast<uint16_t>(40 * static_cast<int>(regard)); }

std::vector<Festival> festivalsOf(std::span<const Standing> standings) {
    std::vector<Festival> all;
    for (const Standing& s : standings)
        if (s.festival != kNoFestival) all.push_back({s.cellX, s.cellZ, s.festival});
    return all;
}

} // namespace ocean
