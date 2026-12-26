#pragma once

#include "engine/boats/Mooring.hpp"

#include "engine/world/Heightfield.hpp"
#include "engine/world/Props.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/vec2.hpp>

#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace ocean {

struct PlacedProp {
    PropKind kind;
    PropInstance instance;
};

// Hand-placed-looking features of one island (village, dock, landmarks),
// generated once per island from its seed.
struct IslandLayout {
    std::optional<Berth> berth; // at the head of the village pier
    std::vector<PlacedProp> props;
    std::vector<PointLight> lights;
    std::vector<glm::vec3> clearings; // xz centre + radius: no vegetation here
};

struct ChunkScatter {
    std::array<std::vector<PropInstance>, kPropKindCount> instances;
    std::vector<PointLight> lights;
    size_t totalInstances() const {
        size_t n = 0;
        for (const auto& v : instances) n += v.size();
        return n;
    }
};

IslandLayout layoutIsland(const WorldGenerator& world, const Island& island);

// The island a point belongs to (nullptr if the list is empty).
const Island* islandAt(const std::vector<Island>& islands, glm::vec2 p);
// How well a spot suits a plant or animal, 0..1. flatness = y of the ground normal.
float habitatDensity(Habitat habitat, float forest, float flatness);

// Vegetation and rocks inside [chunkMin, chunkMin + chunkSize), plus the island
// features that fall inside the chunk. `heights` must cover the chunk.
void scatterChunk(const WorldGenerator& world, const Heightfield& heights, glm::vec2 chunkMin, float chunkSize,
                  const std::vector<Island>& islands, const std::vector<std::shared_ptr<const IslandLayout>>& layouts,
                  ChunkScatter& out);

glm::vec4 yawQuaternion(float yaw);
glm::vec4 quaternionFromTo(glm::vec3 from, glm::vec3 to);
glm::vec4 multiplyQuaternions(glm::vec4 a, glm::vec4 b);

} // namespace ocean
