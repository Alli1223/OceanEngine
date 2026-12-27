#include "engine/boats/types/ShipPlan.hpp"

#include <algorithm>
#include <cmath>

namespace ocean::ship_plan {

void addPlan(BoatType& type, const Plan& plan) {
    addHullSolids(type, plan.decks, plan.gates);
    for (const Wall& w : plan.walls) {
        const float half = w.across ? type.hull.halfWidth(w.at, w.top - 0.3f) : 99.0f;
        const float end = std::min(w.to, half), y = 0.5f * (w.bottom + w.top), high = 0.5f * (w.top - w.bottom) - 0.01f;
        std::vector<Door> doors = w.doors;
        std::ranges::sort(doors, {}, &Door::at);
        float at = std::max(w.from, -half);
        const auto wall = [&](float to) {
            const float middle = 0.5f * (at + to), length = 0.5f * (to - at);
            if (length <= 0.0f) return;
            if (w.across) type.solids.push_back({{middle, y, w.at}, {length, high, kWallHalf}});
            else type.solids.push_back({{w.at, y, middle}, {kWallHalf, high, length}});
        };
        for (const Door& d : doors) {
            wall(d.at - d.half);
            at = d.at + d.half;
        }
        wall(end);
    }
    for (const Stairs& s : plan.stairs)
        for (int i = 1; i < s.risers; ++i) {
            const glm::vec3 p = s.step(i);
            type.solids.push_back({{p.x, 0.5f * (p.y + s.bottom), p.z}, {s.halfWidth, 0.5f * (p.y - s.bottom), 0.5f * s.run + 0.01f}});
        }
    for (const Rail& r : plan.rails)
        type.solids.push_back({0.5f * (r.from + r.to) + glm::vec3(0, 0.5f * kRailHeight, 0), {0.5f * std::abs(r.to.x - r.from.x) + 0.04f, 0.5f * kRailHeight, 0.5f * std::abs(r.to.z - r.from.z) + 0.04f}});
}

void addPost(BoatType& type, glm::vec3 foot, float height, glm::vec2 half) {
    type.solids.push_back({foot + glm::vec3(0.0f, 0.5f * height, 0.0f), {half.x, 0.5f * height, half.y}});
}

void addBoardingLadders(BoatType& type, float z, float deck) {
    for (const float side : {1.0f, -1.0f}) type.ladders.push_back({{side * (type.hull.halfWidth(z, deck) + 0.42f), -1.6f, z}, deck, {-side, 0.0f}});
}

} // namespace ocean::ship_plan
