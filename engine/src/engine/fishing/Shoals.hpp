#pragma once

#include "engine/fishing/FishType.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <utility>
#include <vector>

// The fish that are about, all over the sea. Where they swim is a pure function of the world, the
// place and the time, so everybody sees the same ones and nothing has to be sent: what takes the bait
// is a fish that was there to be seen (Fishing.cpp).
namespace ocean {

struct SimulationWorld;
class Rng;

struct Swimmer {
    uint32_t key = 0; // the same one, for everybody
    FishKind kind = FishKind::Sardine;
    float weight = 1.0f; // kg
    glm::vec3 position{0.0f}; // y: below the surface of the sea there, so negative
    glm::vec3 velocity{0.0f};
};

FishWaters habitatAt(const SimulationWorld& sim, glm::vec2 p, double time);
FishKind rollFish(const FishWaters& at, Rng& rng, const std::span<const float> taste = {}); // taste: a factor for every kind
float rollWeight(FishKind kind, Rng& rng); // big ones are rare

class Shoals {
public:
    // Appends those within `radius` of p.
    void near(const SimulationWorld& sim, glm::vec2 p, float radius, double time, std::vector<Swimmer>& out);
    void clear() { m_cells.clear(); }

private:
    struct School {
        FishKind kind;
        glm::vec2 centre;
        float radius, depth, floor, turn, phase; // turn: radians per second, the sign says which way round
        uint32_t seed;
        std::vector<float> weights;
    };
    struct Cell {
        int period = -1;
        double used = 0.0;
        std::vector<School> schools;
    };
    const Cell& cell(const SimulationWorld& sim, int x, int z, double time, double& age);
    const void* m_world = nullptr;
    std::map<std::pair<int, int>, Cell> m_cells;
};

} // namespace ocean
