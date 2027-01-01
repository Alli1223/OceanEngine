#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/world/Scatter.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <vector>

namespace ocean {

class JobSystem;

struct ChunkKey {
    int32_t x = 0, z = 0;
    bool operator==(const ChunkKey&) const = default;
};
struct ChunkKeyHash {
    size_t operator()(ChunkKey k) const {
        return std::hash<uint64_t>()((static_cast<uint64_t>(static_cast<uint32_t>(k.x)) << 32) | static_cast<uint32_t>(k.z));
    }
};

// Terrain mesh of one chunk: a regular grid plus a skirt that hides cracks
// between neighbouring levels of detail. Vertices are (position, island type),
// (normal, ground cover: 0 = bare, 1 = grass, 2 = forest floor).
struct TerrainChunkMesh {
    uint32_t resolution = 0; // grid samples per side
    std::vector<glm::vec4> vertices;
    float minHeight = 0.0f, maxHeight = 0.0f;
};

struct ChunkData {
    ChunkKey key;
    int lod = 0;
    glm::vec2 origin{0.0f};
    float size = 0.0f;
    TerrainChunkMesh mesh;
    std::shared_ptr<const ChunkScatter> scatter; // the first time the chunk comes into scatter range, and when something there has changed
};

struct WorldStreamerSettings {
    float chunkSize = 64.0f;
    // Chunk-centre distance up to which each level of detail is used.
    float lodDistances[4] = {170.0f, 420.0f, 950.0f, 1900.0f};
    float scatterDistance = 1750.0f;
    int maxJobsInFlight = 16;
};

// Where more is wanted than usual: through a spyglass, or from high up.
struct WorldFocus {
    glm::vec2 direction{0.0f, 1.0f};
    float halfAngle = 0.0f; // of the cone that is magnified; 0 = none
    float zoom = 1.0f, furthest = 0.0f; // detail as if that much nearer, and terrain up to this distance
    float reach = 1.0f;     // factor on the distance terrain is seen at, all round
};

// Streams the unbounded world around the camera: decides which chunks are
// needed at which level of detail, generates them on worker threads (terrain
// mesh + scatter) and hands finished chunks to the main thread for upload.
// Open-ocean chunks (no island nearby) are skipped entirely.
class WorldStreamer : NonCopyable {
public:
    WorldStreamer(std::shared_ptr<const WorldGenerator> world, JobSystem& jobs, WorldStreamerSettings settings = {});
    ~WorldStreamer();

    void update(glm::vec3 camera, const WorldFocus& focus = {});
    std::vector<ChunkData> takeCompleted(size_t maxCount);
    std::vector<ChunkKey> takeRemoved();

    // Resolution per LOD level: 129, 65, 33, 17 samples per 64 m.
    static uint32_t resolutionForLod(int lod) { return (128u >> lod) + 1u; }
    const WorldStreamerSettings& settings() const { return m_settings; }
    size_t loadedChunks() const { return m_loadedCount; }
    int jobsInFlight() const { return m_inFlight.load(); }
    const WorldGenerator& world() const { return *m_world; }

    // Waits for in-flight jobs and forgets everything (e.g. new world seed).
    void reset(std::shared_ptr<const WorldGenerator> world);

private:
    struct ChunkState {
        int loadedLod = -1;
        int pendingLod = -1;
        bool scatterDone = false;
        bool openOcean = false;
        bool classified = false;
        bool loaded = false;
        bool stale = false, staleScatter = false; // the ground, or what stands on it, has been changed (WorldEdits)
    };
    void followEdits();
    void runJob(ChunkKey key, int lod, bool wantScatter, uint64_t generation);
    std::shared_ptr<const IslandLayout> layoutFor(const Island& island);
    void waitForJobs();

    std::shared_ptr<const WorldGenerator> m_world;
    JobSystem& m_jobs;
    WorldStreamerSettings m_settings;

    std::unordered_map<ChunkKey, ChunkState, ChunkKeyHash> m_chunks;
    size_t m_loadedCount = 0;
    std::vector<ChunkKey> m_removed;

    std::mutex m_completedMutex;
    std::vector<ChunkData> m_completed;
    std::atomic<int> m_inFlight{0};
    std::atomic<uint64_t> m_generation{0};

    uint64_t m_editsSeen = 0;
    std::mutex m_layoutMutex;
    std::unordered_map<uint64_t, std::shared_ptr<const IslandLayout>> m_layouts;
};

} // namespace ocean
