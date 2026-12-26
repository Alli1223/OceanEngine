#include "engine/world/WorldColliders.hpp"

#include "engine/core/JobSystem.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <chrono>
#include <cmath>
#include <map>
#include <mutex>
#include <thread>
#include <unordered_map>

namespace ocean {

namespace {

constexpr float kChunk = 64.0f;

// Box in the prop's own space, or half.x = 0 for things people walk through.
Solid propSolid(PropKind kind) {
    using K = PropKind;
    auto trunk = [](float r) { return Solid{{0.0f, 2.5f, 0.0f}, {r, 3.0f, r}}; };
    switch (kind) {
    case K::Dock: return {{0.0f, -2.75f, 0.0f}, {1.25f, 2.75f, 2.0f}};
    case K::Bollard: return {{0.0f, 0.28f, 0.0f}, {0.16f, 0.28f, 0.16f}};
    case K::Hut: return {{0.0f, 1.6f, 0.0f}, {1.45f, 2.0f, 1.45f}};
    case K::StiltHouse: return {{0.0f, 2.0f, 0.5f}, {3.0f, 2.6f, 2.6f}};
    case K::Cottage:
    case K::StoneCottage: return {{0.0f, 2.0f, 0.0f}, {2.9f, 3.0f, 2.2f}};
    case K::House: return {{0.0f, 3.0f, 0.0f}, {3.7f, 4.0f, 2.6f}};
    case K::Well: return {{0.0f, 0.4f, 0.0f}, {0.95f, 0.5f, 0.95f}};
    case K::Barrels: return {{0.25f, 0.45f, -0.3f}, {0.7f, 0.5f, 0.85f}};
    case K::Fence: return {{0.0f, 0.4f, 0.0f}, {1.6f, 0.6f, 0.08f}};
    case K::FishRack: return {{0.0f, 0.8f, 0.0f}, {1.35f, 0.9f, 0.15f}};
    case K::Tent: return {{0.0f, 0.8f, 0.0f}, {0.9f, 0.9f, 1.4f}};
    case K::Sailboat: return {{0.0f, 0.2f, 0.0f}, {1.0f, 0.7f, 3.1f}};
    case K::Rowboat: return {{0.0f, 0.2f, 0.0f}, {0.6f, 0.35f, 1.6f}};
    case K::Lighthouse: return {{0.0f, 7.0f, 0.0f}, {2.2f, 9.0f, 2.2f}};
    case K::StandingStone: return {{0.0f, 1.2f, 0.0f}, {0.5f, 1.7f, 0.3f}};
    case K::Statue: return {{0.0f, 1.4f, 0.1f}, {0.85f, 1.7f, 0.75f}};
    case K::Lantern: return {{0.0f, 1.2f, 0.0f}, {0.08f, 1.2f, 0.08f}};
    case K::Rock0: return {{0.0f, 0.15f, 0.0f}, {0.75f, 0.55f, 0.7f}};
    case K::Rock1: return {{0.0f, 0.1f, 0.0f}, {0.95f, 0.45f, 0.6f}};
    case K::Boulder: return {{0.0f, 0.4f, 0.0f}, {1.4f, 1.5f, 1.2f}};
    case K::Kapok:
    case K::Oak: return trunk(0.4f);
    case K::Palm0:
    case K::Palm1:
    case K::Palm2:
    case K::JungleTree:
    case K::Beech:
    case K::Maple:
    case K::Pine:
    case K::Spruce: return trunk(0.25f);
    case K::Mangrove:
    case K::Birch:
    case K::Fir:
    case K::DeadTree: return trunk(0.16f);
    default: return {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    }
}

} // namespace

struct WorldColliders::Shared {
    std::shared_ptr<const WorldGenerator> world;
    mutable std::mutex mutex;
    struct Chunk {
        std::vector<Solid> solids;
        std::vector<glm::vec3> posts;
    };
    std::map<std::pair<int, int>, std::shared_ptr<const Chunk>> chunks; // null while building
    std::unordered_map<uint64_t, std::shared_ptr<const IslandLayout>> layouts;

    std::shared_ptr<const IslandLayout> layout(const Island& island) {
        {
            std::scoped_lock lock(mutex);
            if (const auto it = layouts.find(island.id()); it != layouts.end()) return it->second;
        }
        auto made = std::make_shared<const IslandLayout>(layoutIsland(*world, island));
        std::scoped_lock lock(mutex);
        return layouts.emplace(island.id(), std::move(made)).first->second;
    }

    void build(int cx, int cz) {
        const glm::vec2 origin = glm::vec2(cx, cz) * kChunk;
        auto chunk = std::make_shared<Chunk>();
        std::vector<Island> islands;
        world->islandsInBox(origin, origin + kChunk, islands);
        if (!islands.empty()) {
            // The same height samples as WorldStreamer::runJob, for identical placement.
            Heightfield hf;
            constexpr float kSpacing = 0.5f;
            hf.resolution = 131;
            hf.origin = origin - kSpacing;
            hf.size = kSpacing * 130.0f;
            hf.heights.resize(size_t{hf.resolution} * hf.resolution);
            world->fillHeightfield(hf, 0, hf.resolution);
            std::vector<std::shared_ptr<const IslandLayout>> found;
            for (const Island& is : islands) found.push_back(layout(is));
            ChunkScatter scatter;
            scatterChunk(*world, hf, origin, kChunk, islands, found, scatter);
            for (size_t k = 0; k < kPropKindCount; ++k) {
                const Solid shape = propSolid(static_cast<PropKind>(k));
                if (shape.half.x <= 0.0f) continue;
                for (const PropInstance& inst : scatter.instances[k]) {
                    const float scale = inst.positionScale.w;
                    if (shape.half.x * scale < 0.1f && static_cast<PropKind>(k) != PropKind::Lantern) continue; // saplings
                    const float yaw = 2.0f * std::atan2(inst.rotation.y, inst.rotation.w);
                    const glm::vec2 offset = Solid{{}, {}, yaw}.directionToWorld({shape.center.x * scale, shape.center.z * scale});
                    if (static_cast<PropKind>(k) == PropKind::Bollard) chunk->posts.push_back(glm::vec3(inst.positionScale) + glm::vec3(0.0f, 0.36f * scale, 0.0f));
                    chunk->solids.push_back({glm::vec3(inst.positionScale) + glm::vec3(offset.x, shape.center.y * scale, offset.y), shape.half * scale, yaw});
                }
            }
        }
        std::scoped_lock lock(mutex);
        chunks[{cx, cz}] = std::move(chunk);
    }
};

WorldColliders::WorldColliders(std::shared_ptr<const WorldGenerator> world, JobSystem& jobs)
    : m_shared(std::make_shared<Shared>()), m_jobs(jobs) {
    m_shared->world = std::move(world);
}
WorldColliders::~WorldColliders() = default;

std::shared_ptr<const IslandLayout> WorldColliders::layout(const Island& island) const { return m_shared->layout(island); }

void WorldColliders::prefetch(glm::vec2 p, bool wait) {
    const glm::ivec2 lo = glm::ivec2(glm::floor((p - 24.0f) / kChunk)), hi = glm::ivec2(glm::floor((p + 24.0f) / kChunk));
    for (int z = lo.y; z <= hi.y; ++z)
        for (int x = lo.x; x <= hi.x; ++x) {
            {
                std::scoped_lock lock(m_shared->mutex);
                if (m_shared->chunks.size() > 400) // far more than anybody needs: start over
                    std::erase_if(m_shared->chunks, [](const auto& c) { return c.second != nullptr; });
                if (!m_shared->chunks.try_emplace({x, z}, nullptr).second) continue;
            }
            m_jobs.submit([shared = m_shared, x, z] { shared->build(x, z); });
        }
    while (wait) {
        wait = false;
        std::unique_lock lock(m_shared->mutex);
        for (int z = lo.y; z <= hi.y; ++z)
            for (int x = lo.x; x <= hi.x; ++x) wait |= m_shared->chunks[{x, z}] == nullptr;
        lock.unlock();
        if (wait) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

void WorldColliders::gather(glm::vec2 p, float radius, std::vector<Solid>& out) const {
    constexpr float kLargest = 4.6f; // boxes may stick out of the chunk they belong to
    const float reach = radius + kLargest;
    const glm::ivec2 lo = glm::ivec2(glm::floor((p - reach) / kChunk)), hi = glm::ivec2(glm::floor((p + reach) / kChunk));
    std::scoped_lock lock(m_shared->mutex);
    for (int z = lo.y; z <= hi.y; ++z)
        for (int x = lo.x; x <= hi.x; ++x) {
            const auto it = m_shared->chunks.find({x, z});
            if (it == m_shared->chunks.end() || !it->second) continue;
            for (const Solid& s : it->second->solids) {
                const float r = radius + glm::length(glm::vec2(s.half.x, s.half.z));
                const glm::vec2 d = p - glm::vec2(s.center.x, s.center.z);
                if (glm::dot(d, d) < r * r) out.push_back(s);
            }
        }
}

void WorldColliders::gatherPosts(glm::vec2 p, float radius, std::vector<glm::vec3>& out) const {
    const glm::ivec2 lo = glm::ivec2(glm::floor((p - radius) / kChunk)), hi = glm::ivec2(glm::floor((p + radius) / kChunk));
    std::scoped_lock lock(m_shared->mutex);
    for (int z = lo.y; z <= hi.y; ++z)
        for (int x = lo.x; x <= hi.x; ++x)
            if (const auto it = m_shared->chunks.find({x, z}); it != m_shared->chunks.end() && it->second)
                for (const glm::vec3& post : it->second->posts)
                    if (glm::length(p - glm::vec2(post.x, post.z)) < radius) out.push_back(post);
}

} // namespace ocean
