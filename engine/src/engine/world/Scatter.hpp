#pragma once

#include "engine/world/RockPool.hpp"
#include "engine/world/Undersea.hpp"
#include "engine/boats/Mooring.hpp"

#include "engine/world/Furniture.hpp"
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

// Somebody who lives in a village and can be talked to.
enum class TownRole : uint8_t { TreasureTrader, FurnitureSeller, Merchant, Barber, Weaponsmith, HarbourMaster };
struct Townsperson {
    TownRole role = TownRole::TreasureTrader;
    glm::vec3 position{0.0f}; // of the feet
    float yaw = 0.0f;
    uint32_t seed = 0; // name and looks
};

// Hand-placed-looking features of one island (village, dock, landmarks),
// generated once per island from its seed.
inline constexpr float kTargetRadius = 0.60f;
inline constexpr float kPondRadius = 2.7f; // that koi can swim in
inline constexpr float kHiveHeight = 0.50f, kHiveBoard = 0.40f; // of the board the bees land on, and how far in front

struct IslandLayout {
    std::optional<Berth> berth; // beside the village pier
    std::optional<Berth> head;  // across its end, facing the open sea; only if the pier is wide there. The crew's
    std::vector<Berth> berths;  // that one first, then those at the other piers
    struct Pier {
        glm::vec3 root;  // on the deck
        glm::vec2 way;   // out
        float length, half; // width
    };
    struct BoatPlace { // beside a pier, for a rowing boat that anybody may borrow
        glm::vec3 position; // y = 0
        float yaw;
        glm::vec3 post;     // the top of the bollard she is tied to
    };
    std::vector<BoatPlace> boats;
    std::vector<Pier> piers; // the main one first, then its arms
    std::vector<Townsperson> people;
    size_t stores = 0; // warehouses and the like round a large harbour, besides the houses of the town
    struct Target { // to practise on
        glm::vec3 centre;
        float yaw; // it faces
    };
    std::vector<Target> targets;
    std::optional<glm::vec4> jobBoard; // of a large harbour: its foot, and which way it faces. Who looks for a ship: crew/Crew.hpp
    std::vector<glm::vec4> hives; // of bees: on the ground, and which way they face
    std::vector<glm::vec3> ponds; // with koi in them: the middle of the water
    std::vector<RockPool> rockPools;
    std::vector<SunkenSite> sunken;
    std::vector<PlacedProp> props;
    struct Furnished { // out in the open, or in a house that somebody else furnished: not part of its mesh
        Furnishing piece;  // `at` and yaw in the world
        PropKind look;
        uint16_t id;       // of the piece (homestead/Homestead.hpp)
    };
    std::vector<Furnished> furniture;
    std::vector<PointLight> lights;
    std::vector<glm::vec3> clearings; // xz centre + radius: no vegetation here
};

struct ChunkScatter {
    std::array<std::vector<PropInstance>, kWorldKindCount> instances;
    std::vector<PointLight> lights;
    size_t totalInstances() const {
        size_t n = 0;
        for (const auto& v : instances) n += v.size();
        return n;
    }
};

IslandLayout layoutIsland(const WorldGenerator& world, const Island& island); // as it was made, whatever has been dug since
// With what people have built there (WorldEdits::built()).
std::shared_ptr<const IslandLayout> withBuilt(std::shared_ptr<const IslandLayout> made, const std::shared_ptr<const IslandLayout>& built);

// Trees to fell and rocks to break: what somebody with the right tool gets out of one.
enum class Raw : uint8_t { None, Timber, Stone };
Raw rawOf(PropKind kind);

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
