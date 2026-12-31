#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/physics/Solids.hpp"
#include "engine/world/Scatter.hpp"
#include "engine/world/WorldEdits.hpp"

#include <glm/vec2.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace ocean {

struct HouseType;
struct VillageLife;
class JobSystem;
class WorldGenerator;

// Collision boxes of everything placed on the islands (docks, houses, trees,
// rocks) around a point. Built per 64 m chunk in the background from the same
// deterministic placement the renderer uses, so all machines agree.
class WorldColliders : NonMovable {
public:
    WorldColliders(std::shared_ptr<const WorldGenerator> world, JobSystem& jobs);
    ~WorldColliders();

    // Requests the chunks around p; returns whether they are there. wait = true blocks until they are.
    bool prefetch(glm::vec2 p, bool wait = false);
    // Asks for all of them that a box touches; true once they are there, and as the world is now.
    bool current(glm::vec2 min, glm::vec2 max);
    // Solids that could touch a circle; chunks still being built are skipped.
    void gather(glm::vec2 p, float radius, std::vector<Solid>& out) const;
    // Where ropes can be tied: the necks of the bollards in a circle.
    void gatherPosts(glm::vec2 p, float radius, std::vector<glm::vec3>& out) const;
    // The ladder on the side of a pier that is nearest, within the radius.
    struct Ladder {
        glm::vec3 top; // on the edge of the deck
        glm::vec2 out; // over the water
    };
    std::optional<Ladder> ladder(glm::vec2 p, float radius) const;
    // Bushes, and trees with leaves down to the ground: x, z and radius. One can walk through them, but sees nothing in there.
    void gatherThickets(glm::vec2 p, float radius, std::vector<glm::vec3>& out) const;
    // Houses with a corner in the circle: position of the origin and yaw.
    void gatherRoofs(glm::vec2 p, float radius, const std::function<void(const HouseType& house, glm::vec3 origin, float yaw)>& found) const;
    // Trees and rocks one could work on: where, what, and how large.
    void gatherRaw(glm::vec2 p, float radius, std::vector<Felled>& out) const;
    // Has anybody changed something here (WorldGenerator::edits())? Then what is out of date is built again, in the
    // background; until it is there, things are as they were. Call it now and then.
    void followEdits();
    void forget(); // everything that was built: after a great many changes, before anybody asks
    std::shared_ptr<const IslandLayout> layout(const Island& island) const;
    std::shared_ptr<const IslandLayout> layoutSoon(const Island& island) const; // null at first: worked out in the background
    std::shared_ptr<const IslandLayout> layoutIfReady(const Island& island) const; // null until something near it has been loaded
    // Who lives in the village; null while that is being worked out (or there is none).
    std::shared_ptr<const VillageLife> life(const Island& island, bool wait = false) const;

private:
    struct Shared;
    std::shared_ptr<Shared> m_shared; // outlives this object while jobs are running
    JobSystem& m_jobs;
};

} // namespace ocean
