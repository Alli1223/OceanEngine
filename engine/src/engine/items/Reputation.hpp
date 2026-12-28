#pragma once

#include "engine/world/VillageLife.hpp"

#include <cstdint>
#include <span>
#include <vector>

// What the villages think of the crew. Deliveries, goods from elsewhere and wishes that come true
// earn a village's trust, and it is never lost. Those they like pay less and get more, are asked
// to take special things, and now and then a festival is held for them.
namespace ocean {

struct Island;

enum class Regard : uint8_t { Stranger, Known, Friend, Dear, Family, Count };
struct RegardInfo {
    uint16_t points; // from here on
    const char* saying; // "You are ..." there
};
const RegardInfo& regardInfo(Regard regard);

// How many points things are worth
inline constexpr int kPointsDelivery = 10, kPointsSpecial = 20, kPointsLate = 4, kPointsWish = 6, kPointsSale = 1;
inline constexpr int kFestivalEvery = 40; // points from one festival to the next; the first is for those who are Dear
inline constexpr size_t kMaxStandings = 32;
inline constexpr int32_t kNoFestival = -1;

struct Standing {
    int16_t cellX = 0, cellZ = 0;
    uint16_t points = 0;
    int32_t festival = kNoFestival; // the day of the latest, or of the next; see Festival
    bool thanked = false;           // the crew has been there and had its present
};
const Standing* standingWith(std::span<const Standing> standings, const Island& island);
Regard regardFor(int points);
Regard regardOf(std::span<const Standing> standings, const Island& island);

// Per cent off what one buys, and on top of what one sells
int discountFor(Regard regard);
int premiumFor(Regard regard);

int festivalsEarned(int points);
// The next evening they can have everything ready by
int32_t nextFestival(const Standing& standing, double time, const DayClock& clock);
uint16_t festivalPresent(Regard regard); // gold
std::vector<Festival> festivalsOf(std::span<const Standing> standings);

} // namespace ocean
