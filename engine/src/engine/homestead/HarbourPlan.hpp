#pragma once

#include "engine/homestead/Office.hpp"

#include <glm/vec2.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Harbours that are put down in one go: a list of the same pieces people build with, and where the sea is to be
// dug out. Once they stand they are nothing but those pieces, each to be moved, taken down or added to.
// A row in harbourPlans() is all a new one takes; it becomes a Buildable ("plan:...").
// Space of a plan: x along the shore, +y out to sea, (0, 0) at the top of the beach.
namespace ocean {

struct PlanPart {
    std::string_view what; // Buildable::id
    glm::vec2 at{0.0f};
    float yaw = 0.0f;
    bool must = false; // without it there is no harbour; the others are left out where there is no room for them
};
struct Basin { // a rectangle
    glm::vec2 lo{0.0f}, hi{0.0f};
    float height = -6.5f;
};
struct HarbourPlan {
    std::string id, name, about;
    std::vector<PlanPart> parts;
    std::vector<Basin> basins;
    glm::vec2 half() const; // of all the pieces
    int berths = 0;         // places for ships there are to be, at least
};
const std::vector<HarbourPlan>& harbourPlans();

struct PlannedHarbour {
    Site site;                // where it begins
    std::vector<Built> parts; // without ids
    Price price;
    Obstacle obstacle = Obstacle::None; // but for the price
};
// With its beginning on the beach nearest to that place, along the way it faces. Client and server ask the same question.
PlannedHarbour plannedHarbour(const Homestead& h, const WorldGenerator& world, const Island& island, const HarbourPlan& plan, Site s);
std::vector<std::array<int, 3>> basinPoints(const Homestead& h, const WorldGenerator& world, const HarbourPlan& plan, const Site& s);
float dugOut(const HarbourPlan& plan, const Site& s, glm::vec2 p, float now); // the sea bed there, once its basins are dug
float seaward(const WorldGenerator& world, glm::vec2 p); // a yaw that faces the sea

} // namespace ocean
