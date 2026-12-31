#pragma once

#include "engine/world/Heightfield.hpp"
#include "engine/world/IslandType.hpp"
#include "engine/world/Noise.hpp"
#include "engine/world/Settlement.hpp"
#include "engine/world/WorldEdits.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace ocean {

struct WorldParams {
    uint32_t seed = 1337;
    float cellSize = 1150.0f;   // islands are placed on a jittered grid of this spacing
    float islandChance = 0.75f; // probability that a cell holds an island
    Range radius{90.0f, 330.0f};
    float oceanDepth = 26.0f; // open-ocean floor
    float shelfDepth = 3.2f;  // depth at the outer edge of the shallow shelf around islands
    float shelfWidth = 26.0f; // metres
    float slopeWidth = 85.0f; // drop-off from the shelf to the ocean floor, metres

    // What the islands are like
    std::vector<IslandType> types = defaultIslandTypes();
    std::array<float, kIslandCoverCount> coverWeights{0.15f, 0.2f, 0.35f, 0.3f};
    float villageChance = 0.45f; // on islands that aren't barren
    IntRange villageHouses{4, 50}; // limits; how many there are depends on the settlement (Settlement.cpp)
    // Now and then there is a huge island with a harbour town on it, and only islets next to it.
    float giantChance = 0.5f;      // in every block of 4 x 4 cells
    Range giantRadius{520.0f, 740.0f};
    float featureChance = 1.0f;  // multiplies the chance of every landmark
    float treeDensity = 1.0f, plantDensity = 1.0f, rockDensity = 1.0f, marineDensity = 1.0f;
    float coastDetail = 1.0f;    // multiplies the number of bays, coves and peninsulas

    // The island next to the start: a fixed choice, so there is always something to see.
    int homeType = 0;
    IslandCover homeCover = IslandCover::Wooded;
    bool homeVillage = true;
    float homeRadius = 210.0f;
    int homeHouses = 0; // in its harbour town, if it is large enough for one; 0 = as many as they usually have
};

// Land added to, or sea cut out of, an island: a capsule relative to its centre.
struct CoastFeature {
    glm::vec2 a{0.0f}, b{0.0f};
    float radius = 10.0f;
    bool land = false;
};

struct Island {
    int32_t cellX = 0, cellZ = 0;
    uint32_t seed = 0;
    uint32_t type = 0; // index into WorldParams::types
    IslandCover cover = IslandCover::Wooded;
    glm::vec2 center{0.0f};
    float radius = 100.0f; // nominal coastline radius
    float peak = 20.0f;    // highest point above sea level (approximate)
    float beachWidth = 16.0f;
    float cliffHeight = 7.0f;
    std::array<CoastFeature, 14> coast{};
    uint32_t coastCount = 0;

    // A village lies on level ground behind a sheltered bay, which the terrain is shaped for.
    bool village = false;
    glm::vec2 villageDir{1.0f, 0.0f}; // from the square out to sea
    glm::vec2 square{0.0f};           // world position of its centre
    float squareRadius = 0.0f;
    uint8_t settlement = 0;           // index into settlementTypes()
    StreetPlan plan = StreetPlan::Ring;
    int houses = 0;                   // as many as there is room for, up to this
    float rise = 0.0f, channel = 17.0f;
    glm::vec2 townCentre{0.0f}, townHalf{0.0f}; // level ground: a box (along the shore, inland) with round corners
    float townRound = 0.0f;
    std::array<Street, kMaxStreets> streets{};
    uint32_t streetCount = 0;
    glm::vec2 bay{0.0f};
    float bayRadius = 0.0f;
    std::array<float, 2> quays{}; // SettlementType::quays, those there is room for
    bool quayWall = false;        // a large harbour with a wall of stone round the bay, instead of a beach

    // A volcano (TerrainShape::crater)
    glm::vec2 crater{0.0f};    // the middle of it
    float craterRadius = 0.0f; // of its rim; 0 = there is none
    std::array<float, 2> streams{}; // which way lava runs down from it
    uint32_t streamCount = 0;
    float lavaLevel = 0.0f;    // height of the lava in the crater

    float townDistance(glm::vec2 p) const;   // to the level ground of the village, < 0 on it
    float streetDistance(glm::vec2 p) const; // to the edge of the nearest street, < 0 on it
    float bayDistance(glm::vec2 p) const;    // to the shore of the bay, < 0 on the water
    const SettlementType& town() const;
    bool largeHarbour() const;
    bool giant() const { return radius > 480.0f; }

    // Beyond this distance from the centre the island no longer affects the terrain.
    float influenceRadius(const WorldParams& p) const { return radius * 1.6f + p.shelfWidth + p.slopeWidth + 15.0f; }
    uint64_t id() const { return (static_cast<uint64_t>(static_cast<uint32_t>(cellX)) << 32) | static_cast<uint32_t>(cellZ); }
};

// Deterministic, unbounded procedural world: islands on a jittered cell grid,
// each with a type, a cover and its own coastline, hills and shallow shelf. All
// queries are pure functions of (parameters, position), and of what people have done to the
// land since (edits()); safe from any thread.
class WorldGenerator {
public:
    explicit WorldGenerator(const WorldParams& params);

    const WorldParams& params() const { return m_params; }
    uint64_t id() const { return m_id; } // another one for every generator: for remembering what follows from it
    const IslandType& type(const Island& island) const { return m_params.types[island.type]; }

    // What has been dug, felled and built. Heights and normals are those of today;
    // asMade() is the same world before anybody came, for whatever must not depend on that.
    WorldEdits& edits() const { return *m_edits; }
    const WorldGenerator& asMade() const { return m_asMade ? *m_asMade : *this; }
    void share(const WorldGenerator& other) { m_edits = other.m_edits; } // the same edits; before anybody else has this one

    std::optional<Island> islandInCell(int32_t cx, int32_t cz) const;
    // Islands whose influence circle touches the box [min, max].
    void islandsInBox(glm::vec2 min, glm::vec2 max, std::vector<Island>& out) const;
    std::optional<Island> nearestIsland(glm::vec2 p, float searchRadius) const;

    // The nearest huge island, wherever it is within `cells` cells.
    std::optional<Island> nearestGiant(glm::vec2 p, int cells = 14) const;

    float height(glm::vec2 p) const;
    glm::vec3 normal(glm::vec2 p, float eps = 0.5f) const;
    // Faster, when it is known which island p belongs to.
    float height(const Island& island, glm::vec2 p) const;
    glm::vec3 normal(const Island& island, glm::vec2 p, float eps = 1.0f) const;

    // Tree cover at a point of an island, 0..1 (ignores height and slope).
    float forest(const Island& island, glm::vec2 p) const;
    // How far a point is inside molten rock, metres (< 0: outside). lava(p) looks for the island itself.
    float lava(const Island& island, glm::vec2 p) const;
    bool lava(glm::vec2 p) const;
    // The middle of a stream of lava, this far from the middle of the crater.
    static glm::vec2 lavaStream(const Island& island, uint32_t stream, float distance);
    // Ground cover: 0 = bare, 1 = grass, 2 = forest floor; < 0 = lava.
    float groundCover(const Island& island, glm::vec2 p) const;

    // True if no island affects the box: only open ocean floor.
    bool isOpenOcean(glm::vec2 min, glm::vec2 max) const;

    // Regularly sampled height map (used by the fluid solver and as a GPU texture).
    // Rows [rowBegin, rowEnd) only, so large maps can be split across jobs.
    void fillHeightfield(Heightfield& hf, uint32_t rowBegin, uint32_t rowEnd) const;

    float seaLevel() const { return 0.0f; }

private:
    void shapeCoast(Island& island) const;
    std::optional<Island> makeIsland(int32_t cx, int32_t cz) const;
    const std::optional<Island>& cell(int32_t cx, int32_t cz) const; // remembered; valid until the thread has looked at many others
    std::optional<std::array<int32_t, 2>> giantNear(int32_t cx, int32_t cz) const; // the huge island in this cell or next to it
    float coastDistance(const Island& island, glm::vec2 p) const; // metres, > 0 on land
    float islandHeight(const Island& island, glm::vec2 p) const;
    void raiseVolcano(Island& island) const;
    float seabed(glm::vec2 p) const;

    float lift(glm::vec2 p) const { return m_asMade ? m_edits->lift(p) : 0.0f; }

    WorldParams m_params;
    uint64_t m_id;
    std::shared_ptr<WorldEdits> m_edits = std::make_shared<WorldEdits>();
    std::shared_ptr<const WorldGenerator> m_asMade; // null in that one itself
    Noise2D m_noise, m_warpNoise, m_detailNoise, m_forestNoise;
};

} // namespace ocean
