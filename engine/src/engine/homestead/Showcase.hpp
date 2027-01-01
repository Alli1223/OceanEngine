#pragma once

#include "engine/homestead/Homesteads.hpp"

#include <optional>

// Settles an island without anybody having to do it: for tests, pictures and trying things out.
namespace ocean {

struct Landing { // a good place for a homestead
    glm::vec2 office{0.0f};
    float yaw = 0.0f;     // of the office: it looks out to sea
    glm::vec2 root{0.0f}; // of a pier, on the beach
    glm::vec2 sea{0.0f};  // the way it goes
    int sections = 0;     // until there is room for a ship beside it
};
std::optional<Landing> findLanding(const WorldGenerator& world, const Island& island);
// The nearest island that can be claimed and has such a place
std::optional<std::pair<Island, Landing>> nearestLanding(const WorldGenerator& world, glm::vec2 from, float reach = 3000.0f);
// Office, yard and pier; and with `all`, houses, paths, a garden and goods in the yard.
// Every kind of path side by side, winding away from `from`; and a harbour front of stone on one side of the pier, of wood on the other
int showPaths(Homesteads& lands, const Island& island, glm::vec2 from, float yaw);
int showQuay(Homesteads& lands, const Island& island, const Landing& at);
bool showHomestead(Homesteads& lands, const WorldGenerator& world, const Island& island, const Landing& where, bool all);

} // namespace ocean
