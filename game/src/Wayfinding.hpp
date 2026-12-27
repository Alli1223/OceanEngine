#pragma once

#include <engine/items/Trade.hpp>

#include <glm/gtc/constants.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>

// Directions, distances and times in words. North is -Z, and the sun rises in the east, +X.
namespace game {

inline float bearing(glm::vec2 d) { return std::atan2(d.x, -d.y); } // radians clockwise from north
inline const char* compassPoint(float angle) {
    constexpr std::array kPoints{"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"};
    return kPoints[static_cast<size_t>(std::lround(angle / glm::quarter_pi<float>()) + 16) % 8];
}
inline std::string distanceText(float metres) { return metres < 950.0f ? std::format("{:.0f} m", static_cast<double>(std::round(metres / 10.0f) * 10.0f)) : std::format("{:.1f} km", static_cast<double>(metres / 1000.0f)); }
inline std::string clockText(double seconds) {
    const int s = static_cast<int>(std::max(seconds, 0.0));
    return std::format("{}:{:02}", s / 60, s % 60);
}
// When a festival is, in words
inline std::string festivalText(const ocean::Standing& standing, double hours) {
    const auto days = standing.festival - static_cast<int32_t>(std::floor(hours / 24.0));
    return days <= 0 ? "tonight" : days == 1 ? "tomorrow evening" : std::format("in {} days", days);
}
inline std::string jobText(const ocean::Delivery& job, double now) {
    const std::string state = job.condition < 100 ? std::format(", {} % whole", job.condition) : "";
    return now > job.due ? std::format("Late: {} gold{}", ocean::payment(job, now), state) : std::format("{} gold{}, {} left", ocean::payment(job, now), state, clockText(job.due - now));
}

} // namespace game
