#include "engine/world/WorldColliders.hpp"

#include "engine/core/JobSystem.hpp"
#include "engine/world/HouseType.hpp"
#include "engine/world/Quay.hpp"
#include "engine/world/RicePaddy.hpp"
#include "engine/world/RockPool.hpp"
#include "engine/world/VillageLife.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <unordered_map>

namespace ocean {

namespace {

constexpr float kChunk = 64.0f;
using Clock = std::chrono::steady_clock;
constexpr size_t kKeptChunks = 400;
constexpr std::chrono::seconds kKeptUnused{10};

// Box in the prop's own space, or half.x = 0 for things people walk through.
Solid propSolid(PropKind kind) {
    using K = PropKind;
    auto trunk = [](float r) { return Solid{{0.0f, 2.5f, 0.0f}, {r, 3.0f, r}}; };
    switch (kind) {
    case K::Dock: return {{0.0f, -2.75f, 0.0f}, {1.25f, 2.75f, 2.0f}};
    case K::PierDeck: return {{0.0f, -2.75f, 0.0f}, {3.75f, 2.75f, 2.0f}};
    case K::HarbourCrane: return {{0.0f, 1.6f, 0.0f}, {0.62f, 1.6f, 0.62f}};
    case K::QuayWall: return {{0.0f, -3.5f, -5.5f}, {2.13f, 3.5f, 5.5f}};
    case K::QuayCrane: return {{0.0f, 1.8f, -0.75f}, {0.85f, 2.0f, 1.85f}};
    case K::CargoStack: return {{0.0f, 0.55f, 0.0f}, {1.45f, 0.6f, 0.85f}};
    case K::NetRack: return {{0.0f, 0.9f, 0.0f}, {1.75f, 1.0f, 0.16f}};
    case K::AnchorPile: return {{0.0f, 0.35f, 0.0f}, {0.95f, 0.4f, 0.65f}};
    case K::HarbourBeacon: return {{0.0f, 2.2f, 0.0f}, {1.0f, 2.6f, 1.0f}};
    case K::Bollard: return {{0.0f, 0.28f, 0.0f}, {0.16f, 0.28f, 0.16f}};
    case K::BambooPole: return {{0.0f, 1.2f, 0.0f}, {0.20f, 1.2f, 0.20f}};
    case K::FestoonPole: return {{0.0f, 1.2f, 0.0f}, {0.24f, 1.2f, 0.24f}};
    case K::MarketStall:
    case K::FishStall:
    case K::WoodenStall:
    case K::WoodenFishStall: return {{0.0f, 0.6f, 0.05f}, {1.25f, 0.7f, 0.65f}};
    case K::WeaponStall: return {{0.0f, 0.95f, -0.10f}, {1.25f, 1.0f, 0.55f}};
    case K::ArcheryTarget: return {{0.0f, 1.07f, 0.0f}, {0.60f, 0.62f, 0.13f}};
    case K::TrainingDummy: return {{0.0f, 0.95f, 0.0f}, {0.24f, 0.95f, 0.20f}};
    case K::TownBench: return {{0.0f, 0.2f, 0.0f}, {0.80f, 0.27f, 0.25f}};
    case K::Vegetables: return {{1.25f, 0.6f, -1.0f}, {0.15f, 0.7f, 0.15f}}; // the scarecrow
    case K::NoticeBoard: return {{0.28f, 1.0f, 0.03f}, {1.05f, 1.1f, 0.28f}};
    case K::JobBoard: return {{0.0f, 1.0f, 0.0f}, {0.95f, 1.1f, 0.10f}};
    case K::SignPost: return {{0.0f, 1.0f, 0.0f}, {0.1f, 1.2f, 0.1f}};
    case K::WoodPile: return {{0.0f, 0.6f, 0.0f}, {1.05f, 0.75f, 0.30f}};
    case K::Cart: return {{0.0f, 0.6f, 0.0f}, {0.92f, 0.6f, 0.95f}};
    case K::Well: return {{0.0f, 0.4f, 0.0f}, {0.95f, 0.5f, 0.95f}};
    case K::RoofedWell: return {{0.0f, 0.4f, 0.0f}, {1.05f, 0.5f, 0.95f}};
    case K::Scarecrow: return {{0.0f, 0.8f, 0.0f}, {0.15f, 0.9f, 0.12f}};
    case K::Barrels: return {{0.25f, 0.45f, -0.3f}, {0.7f, 0.5f, 0.85f}};
    case K::Fence: return {{0.0f, 0.4f, 0.0f}, {1.6f, 0.6f, 0.08f}};
    case K::Basalt: return {{0.1f, 0.9f, 0.0f}, {0.95f, 1.2f, 0.95f}};
    case K::IceFloe: return {{0.0f, 0.0f, 0.0f}, {1.65f, 0.41f, 1.65f}};
    case K::Snowman: return {{0.0f, 0.7f, 0.0f}, {0.34f, 0.8f, 0.34f}};
    case K::StoneLantern: return {{0.0f, 0.7f, 0.0f}, {0.20f, 0.8f, 0.20f}};
    case K::Pagoda: return {{0.0f, 4.0f, 0.0f}, {2.7f, 5.0f, 2.7f}};
    case K::FishRack: return {{0.0f, 0.8f, 0.0f}, {1.35f, 0.9f, 0.15f}};
    case K::Beehive: return {{0.0f, 0.5f, -0.05f}, {0.30f, 0.5f, 0.30f}};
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
    case K::Cedar:
    case K::Oak: return trunk(0.4f);
    case K::Palm0:
    case K::Palm1:
    case K::Palm2:
    case K::JungleTree:
    case K::Beech:
    case K::Maple:
    case K::CherryTree:
    case K::WeepingCherry:
    case K::Pine:
    case K::Spruce: return trunk(0.25f);
    case K::Mangrove:
    case K::Birch:
    case K::RedMaple:
    case K::Fir:
    case K::DeadTree: return trunk(0.16f);
    default: return {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    }
}

} // namespace

namespace {
float thicket(PropKind kind) { // how far its leaves reach, near the ground
    switch (kind) {
    case PropKind::Bush0:
    case PropKind::Bush1:
    case PropKind::Hydrangea:
    case PropKind::FlowerBush: return 1.25f;
    case PropKind::Spruce:
    case PropKind::Fir: return 1.9f;
    case PropKind::Agave: return 0.8f;
    case PropKind::Bamboo:
    case PropKind::TallBamboo:
    case PropKind::Mangrove: return 1.2f;
    case PropKind::Reeds: return 0.5f;
    default: return 0.0f;
    }
}
} // namespace

namespace {
std::vector<Solid> poolSolids(size_t size) { // a rim to step on, a lower step around it, and the bed
    std::vector<Solid> all{{{0.0f, kPoolBottom[size] - 0.2f, 0.0f}, {0.5f * kPoolRadius[size], 0.2f, 0.5f * kPoolRadius[size]}}};
    constexpr int kSides = 12;
    for (int i = 0; i < kSides; ++i) {
        const float a = 2.0f * glm::pi<float>() * static_cast<float>(i) / kSides, edge = poolEdge(size, a);
        const auto ring = [&](float out, float top, float thick) {
            const float r = edge + out;
            all.push_back({{r * std::cos(a), top - 0.4f, r * std::sin(a)}, {thick, 0.4f, 0.30f * r}, -a});
        };
        ring(0.18f, kPoolRim - 0.04f, 0.20f), ring(0.72f, 0.21f, 0.30f);
        ring(-0.28f * edge, poolBed(size, a, 0.72f), 0.13f * edge);
    }
    return all;
}
std::vector<Solid> paddySolids() { // four banks and the mud between them
    constexpr float kMiddle = 0.5f * (kPaddyBank + kPaddyFoot), kDeep = 0.5f * (kPaddyBank - kPaddyFoot);
    std::vector<Solid> all{{{0.0f, 0.5f * (kPaddyMud + kPaddyFoot), 0.0f}, {kPaddyHalf.x, 0.5f * (kPaddyMud - kPaddyFoot), kPaddyHalf.y}}};
    for (const float s : {-1.0f, 1.0f}) {
        all.push_back({{s * kPaddyHalf.x, kMiddle, 0.0f}, {kPaddyCrest, kDeep, kPaddyHalf.y + kPaddyCrest}});
        all.push_back({{0.0f, kMiddle, s * kPaddyHalf.y}, {kPaddyHalf.x + kPaddyCrest, kDeep, kPaddyCrest}});
    }
    return all;
}
std::vector<Solid> quayStairSolids() { // down along the wall into the water (meshQuayStairs)
    std::vector<Solid> all;
    for (int i = 0; i < kQuaySteps; ++i) {
        const float top = -kQuayRise * static_cast<float>(i + 1);
        all.push_back({{quayStep(i), 0.5f * (top - 7.0f), 0.5f * kQuayStairs}, {0.5f * kQuayRun, 0.5f * (top + 7.0f), 0.5f * kQuayStairs}});
    }
    return all;
}
std::vector<Solid> bridgeSolids() { // slabs along the arch (meshArchedBridge), and its rails
    std::vector<Solid> all;
    constexpr float kHalf = 4.1f, kRise = 0.95f;
    constexpr int kSlabs = 24;
    for (int i = 0; i < kSlabs; ++i) {
        const float half = kHalf / kSlabs, z = -kHalf + half * (2.0f * static_cast<float>(i) + 1.0f), top = 0.10f + kRise * (1.0f - z * z / (kHalf * kHalf));
        all.push_back({{0.0f, top - 0.12f, z}, {0.80f, 0.12f, half}});
        for (const float s : {-1.0f, 1.0f}) all.push_back({{0.80f * s, top + 0.35f, z}, {0.05f, 0.45f, half}});
    }
    return all;
}
} // namespace

struct WorldColliders::Shared {
    std::shared_ptr<const WorldGenerator> world;
    mutable std::mutex mutex;
    struct Chunk {
        std::vector<Solid> solids;
        std::vector<glm::vec3> posts, thickets;
        std::vector<Ladder> ladders;
        struct House {
            const HouseType* type;
            glm::vec3 origin;
            float yaw;
        };
        std::vector<House> houses;
    };
    struct Slot {
        std::shared_ptr<const Chunk> chunk; // null while building
        Clock::time_point used = Clock::now(); // asked for last
    };
    std::map<std::pair<int, int>, Slot> chunks;
    size_t roomFor = kKeptChunks;

    // With the mutex held. What somebody stands on or sails past stays.
    void forgetUnused() {
        if (chunks.size() <= roomFor) return;
        const auto before = Clock::now() - kKeptUnused;
        std::erase_if(chunks, [&](const auto& c) { return c.second.chunk && c.second.used < before; });
        roomFor = std::max(kKeptChunks, chunks.size() + kKeptChunks / 4); // when all are in use, don't look again at once
    }
    const Chunk* find(int x, int z) { // the same
        const auto it = chunks.find({x, z});
        if (it == chunks.end()) return nullptr;
        it->second.used = Clock::now();
        return it->second.chunk.get();
    }
    std::unordered_map<uint64_t, std::shared_ptr<const IslandLayout>> layouts;
    std::set<uint64_t> asked; // layouts on their way

    std::shared_ptr<const IslandLayout> layout(const Island& island) {
        {
            std::scoped_lock lock(mutex);
            if (const auto it = layouts.find(island.id()); it != layouts.end()) return it->second;
        }
        auto made = std::make_shared<const IslandLayout>(layoutIsland(*world, island));
        std::scoped_lock lock(mutex);
        return layouts.emplace(island.id(), std::move(made)).first->second;
    }

    std::map<uint64_t, std::shared_ptr<const VillageLife>> lives; // null while being worked out

    std::shared_ptr<const Chunk> build(int cx, int cz) {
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
            for (size_t k = 0; k < kWorldKindCount; ++k) {
                const auto kind = static_cast<PropKind>(k);
                if (scatter.instances[k].empty()) continue;
                const HouseType* house = houseType(kind);
                const std::vector<Solid> shapes = house ? houseSolids(*house) : kind == PropKind::PaddyYoung || kind == PropKind::PaddyLush ? paddySolids() : kind == PropKind::ArchedBridge ? bridgeSolids() : kind == PropKind::QuayStairs ? quayStairSolids() : kind == PropKind::Wreck ? std::vector<Solid>(wreckSolids().begin(), wreckSolids().end()) : kind == PropKind::SeaCave ? std::vector<Solid>(caveSolids().begin(), caveSolids().end()) : kind >= PropKind::PoolLarge && kind <= PropKind::PoolSmall ? poolSolids(static_cast<size_t>(kind) - static_cast<size_t>(PropKind::PoolLarge)) : kind == PropKind::Torii ? std::vector<Solid>{{{-1.68f, 1.5f, 0.0f}, {0.2f, 2.0f, 0.2f}}, {{1.68f, 1.5f, 0.0f}, {0.2f, 2.0f, 0.2f}}} : std::vector<Solid>{propSolid(kind)};
                for (const PropInstance& inst : scatter.instances[k]) {
                    const glm::vec3 position{inst.positionScale};
                    const float scale = inst.positionScale.w, yaw = 2.0f * std::atan2(inst.rotation.y, inst.rotation.w);
                    if (kind == PropKind::Bollard) chunk->posts.push_back(position + glm::vec3(0.0f, 0.36f * scale, 0.0f));
                    if (kind == PropKind::PierLadder) chunk->ladders.push_back({position, {std::sin(yaw), std::cos(yaw)}});
                    if (const float r = thicket(kind); r > 0.0f) chunk->thickets.push_back({position.x, position.z, r * scale});
                    if (house) chunk->houses.push_back({house, position, yaw});
                    for (const Solid& shape : shapes) {
                        if (shape.half.x <= 0.0f || (!house && shape.half.x * scale < 0.1f && kind != PropKind::Lantern && kind != PropKind::SignPost && kind != PropKind::ArchedBridge)) continue; // saplings
                        const glm::vec2 offset = Solid{{}, {}, yaw}.directionToWorld({shape.center.x * scale, shape.center.z * scale});
                        chunk->solids.push_back({position + glm::vec3(offset.x, shape.center.y * scale, offset.y), shape.half * scale, yaw + shape.yaw});
                    }
                }
            }
        }
        std::scoped_lock lock(mutex);
        return chunks[{cx, cz}].chunk = std::move(chunk);
    }

    void settle(const Island& island) {
        const auto town = layout(island);
        const WalkMap::Site site = villageSite(island, *town);
        std::vector<Solid> solids;
        const glm::ivec2 lo = glm::ivec2(glm::floor((site.min - 9.0f) / kChunk)), hi = glm::ivec2(glm::floor((site.max + 9.0f) / kChunk));
        for (int z = lo.y; z <= hi.y; ++z)
            for (int x = lo.x; x <= hi.x; ++x) {
                std::shared_ptr<const Chunk> chunk;
                {
                    std::scoped_lock lock(mutex);
                    if (const auto it = chunks.find({x, z}); it != chunks.end()) chunk = it->second.chunk;
                }
                if (!chunk) chunk = build(x, z);
                solids.insert(solids.end(), chunk->solids.begin(), chunk->solids.end());
            }
        auto life = std::make_shared<const VillageLife>(settleVillage(*world, island, *town, solids));
        std::scoped_lock lock(mutex);
        lives[island.id()] = std::move(life);
    }
};

WorldColliders::WorldColliders(std::shared_ptr<const WorldGenerator> world, JobSystem& jobs)
    : m_shared(std::make_shared<Shared>()), m_jobs(jobs) {
    m_shared->world = std::move(world);
}
WorldColliders::~WorldColliders() = default;

std::shared_ptr<const IslandLayout> WorldColliders::layout(const Island& island) const { return m_shared->layout(island); }

std::shared_ptr<const IslandLayout> WorldColliders::layoutIfReady(const Island& island) const {
    std::scoped_lock lock(m_shared->mutex);
    const auto it = m_shared->layouts.find(island.id());
    return it != m_shared->layouts.end() ? it->second : nullptr;
}

std::shared_ptr<const IslandLayout> WorldColliders::layoutSoon(const Island& island) const {
    if (auto ready = layoutIfReady(island)) return ready;
    std::scoped_lock lock(m_shared->mutex);
    if (m_shared->asked.insert(island.id()).second) m_jobs.submit([shared = m_shared, island] { shared->layout(island); });
    return nullptr;
}

std::shared_ptr<const VillageLife> WorldColliders::life(const Island& island, bool wait) const {
    if (!island.village) return nullptr;
    {
        std::scoped_lock lock(m_shared->mutex);
        const auto [it, fresh] = m_shared->lives.try_emplace(island.id(), nullptr);
        if (it->second || (!fresh && !wait)) return it->second;
        if (fresh) m_jobs.submit([shared = m_shared, island] { shared->settle(island); });
    }
    while (wait) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        std::scoped_lock lock(m_shared->mutex);
        if (const auto& life = m_shared->lives[island.id()]) return life;
    }
    return nullptr;
}

bool WorldColliders::prefetch(glm::vec2 p, bool wait) {
    bool there = true;
    const glm::ivec2 lo = glm::ivec2(glm::floor((p - 24.0f) / kChunk)), hi = glm::ivec2(glm::floor((p + 24.0f) / kChunk));
    for (int z = lo.y; z <= hi.y; ++z)
        for (int x = lo.x; x <= hi.x; ++x) {
            {
                std::scoped_lock lock(m_shared->mutex);
                const auto [it, fresh] = m_shared->chunks.try_emplace({x, z});
                it->second.used = Clock::now();
                there = there && it->second.chunk;
                if (!fresh) continue;
                m_shared->forgetUnused();
            }
            m_jobs.submit([shared = m_shared, x, z] { shared->build(x, z); });
        }
    if (there || !wait) return there;
    while (wait) {
        wait = false;
        std::unique_lock lock(m_shared->mutex);
        for (int z = lo.y; z <= hi.y; ++z)
            for (int x = lo.x; x <= hi.x; ++x) wait |= m_shared->chunks[{x, z}].chunk == nullptr;
        lock.unlock();
        if (wait) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

void WorldColliders::gather(glm::vec2 p, float radius, std::vector<Solid>& out) const {
    constexpr float kLargest = 14.0f; // boxes may stick out of the chunk they belong to
    const float reach = radius + kLargest;
    const glm::ivec2 lo = glm::ivec2(glm::floor((p - reach) / kChunk)), hi = glm::ivec2(glm::floor((p + reach) / kChunk));
    std::scoped_lock lock(m_shared->mutex);
    for (int z = lo.y; z <= hi.y; ++z)
        for (int x = lo.x; x <= hi.x; ++x) {
            const Shared::Chunk* chunk = m_shared->find(x, z);
            if (!chunk) continue;
            for (const Solid& s : chunk->solids) {
                const float r = radius + glm::length(glm::vec2(s.half.x, s.half.z));
                const glm::vec2 d = p - glm::vec2(s.center.x, s.center.z);
                if (glm::dot(d, d) < r * r) out.push_back(s);
            }
        }
}

void WorldColliders::gatherThickets(glm::vec2 p, float radius, std::vector<glm::vec3>& out) const {
    const glm::ivec2 lo = glm::ivec2(glm::floor((p - radius) / kChunk)), hi = glm::ivec2(glm::floor((p + radius) / kChunk));
    std::scoped_lock lock(m_shared->mutex);
    for (int z = lo.y; z <= hi.y; ++z)
        for (int x = lo.x; x <= hi.x; ++x)
            if (const Shared::Chunk* chunk = m_shared->find(x, z))
                for (const glm::vec3& t : chunk->thickets)
                    if (glm::length(p - glm::vec2(t)) < radius) out.push_back(t);
}
void WorldColliders::gatherRoofs(glm::vec2 p, float radius, const std::function<void(const HouseType&, glm::vec3, float)>& found) const {
    const float reach = radius + 8.0f;
    const glm::ivec2 lo = glm::ivec2(glm::floor((p - reach) / kChunk)), hi = glm::ivec2(glm::floor((p + reach) / kChunk));
    std::scoped_lock lock(m_shared->mutex);
    for (int z = lo.y; z <= hi.y; ++z)
        for (int x = lo.x; x <= hi.x; ++x)
            if (const Shared::Chunk* chunk = m_shared->find(x, z))
                for (const Shared::Chunk::House& h : chunk->houses)
                    if (glm::length(p - glm::vec2(h.origin.x, h.origin.z)) < radius + glm::length(h.type->half)) found(*h.type, h.origin, h.yaw);
}

std::optional<WorldColliders::Ladder> WorldColliders::ladder(glm::vec2 p, float radius) const {
    const glm::ivec2 lo = glm::ivec2(glm::floor((p - radius) / kChunk)), hi = glm::ivec2(glm::floor((p + radius) / kChunk));
    std::optional<Ladder> best;
    std::scoped_lock lock(m_shared->mutex);
    for (int z = lo.y; z <= hi.y; ++z)
        for (int x = lo.x; x <= hi.x; ++x)
            if (const Shared::Chunk* chunk = m_shared->find(x, z))
                for (const Ladder& l : chunk->ladders)
                    if (const float d = glm::length(p - glm::vec2(l.top.x, l.top.z)); d < radius) radius = d, best = l;
    return best;
}

void WorldColliders::gatherPosts(glm::vec2 p, float radius, std::vector<glm::vec3>& out) const {
    const glm::ivec2 lo = glm::ivec2(glm::floor((p - radius) / kChunk)), hi = glm::ivec2(glm::floor((p + radius) / kChunk));
    std::scoped_lock lock(m_shared->mutex);
    for (int z = lo.y; z <= hi.y; ++z)
        for (int x = lo.x; x <= hi.x; ++x)
            if (const Shared::Chunk* chunk = m_shared->find(x, z))
                for (const glm::vec3& post : chunk->posts)
                    if (glm::length(p - glm::vec2(post.x, post.z)) < radius) out.push_back(post);
}

} // namespace ocean
