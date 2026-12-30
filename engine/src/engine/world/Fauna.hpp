#pragma once

#include "engine/world/IslandType.hpp"
#include "engine/world/Props.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace ocean {

class SeaSurface;
class WorldGenerator;
struct Island;
struct SkyState;

struct FaunaSettings {
    bool enabled = true;
    float density = 1.0f;
    float radius = 600.0f; // animals live on islands within this distance of the camera
    int maxIslands = 4;
};

// Animals around the islands near the camera. Which ones is data: every island
// type lists its wildlife (WildlifeSpec), and each entry picks one of the
// behaviours implemented here. An island's population is derived from its seed,
// so it is the same whenever it is revisited, and all motion is a pure function
// of time: nothing to simulate for animals that are out of sight.
class Fauna {
public:
    explicit Fauna(std::shared_ptr<const WorldGenerator> world);

    void setWorld(std::shared_ptr<const WorldGenerator> world);
    void update(glm::vec3 camera, double time, float dt, const SkyState& sky, float seaLevel, const SeaSurface* sea = nullptr); // sea: for those that come up to the waves

    std::span<const PropInstance> instances(PropKind kind) const { return static_cast<size_t>(kind) < kWorldKindCount ? std::span<const PropInstance>(m_instances[static_cast<size_t>(kind)]) : std::span<const PropInstance>{}; }
    size_t count() const;
    // Where a species lives on an island, if it does.
    std::optional<glm::vec3> locate(const Island& island, const WildlifeSpec& species);
    FaunaSettings& settings() { return m_settings; }

private:
    static constexpr size_t kWaypoints = 8;
    struct Group {
        uint32_t species = 0; // index into IslandType::wildlife
        uint32_t seed = 0;
        glm::vec3 center{0.0f}; // y = ground height (Circle: highest ground below the flock)
        uint32_t members = 1;
        // Walking animals: a loop of reachable places per member.
        std::vector<std::array<glm::vec2, kWaypoints>> paths;
    };
    const std::vector<Group>& population(const Island& island);
    void addGroup(const Island& island, const WildlifeSpec& spec, const Group& group, float t, float activity, float seaLevel);

    std::shared_ptr<const WorldGenerator> m_world;
    const SeaSurface* m_sea = nullptr; // during update()
    FaunaSettings m_settings;
    float m_builtDensity = 1.0f;
    std::unordered_map<uint64_t, std::vector<Group>> m_cache;
    std::array<std::vector<PropInstance>, kWorldKindCount> m_instances;
};

} // namespace ocean
