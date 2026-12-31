#include "engine/world/WorldStreamer.hpp"

#include "engine/core/JobSystem.hpp"
#include "engine/core/Log.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

namespace ocean {

WorldStreamer::WorldStreamer(std::shared_ptr<const WorldGenerator> world, JobSystem& jobs, WorldStreamerSettings settings)
    : m_world(std::move(world)), m_jobs(jobs), m_settings(settings) {}

WorldStreamer::~WorldStreamer() { waitForJobs(); }

void WorldStreamer::waitForJobs() {
    ++m_generation; // in-flight results are discarded
    while (m_inFlight.load() > 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

void WorldStreamer::reset(std::shared_ptr<const WorldGenerator> world) {
    waitForJobs();
    for (const auto& [key, state] : m_chunks)
        if (state.loaded) m_removed.push_back(key);
    m_chunks.clear();
    m_loadedCount = 0;
    {
        std::scoped_lock lock(m_completedMutex);
        m_completed.clear();
    }
    {
        std::scoped_lock lock(m_layoutMutex);
        m_layouts.clear();
    }
    m_world = std::move(world);
    m_editsSeen = 0;
}

// What people have changed since the last time is made again, soonest what is nearest.
void WorldStreamer::followEdits() {
    const float cs = m_settings.chunkSize;
    for (const WorldEdits::Change& c : m_world->edits().changes(m_editsSeen)) {
        const glm::ivec2 lo = glm::ivec2(glm::floor((c.min - 1.0f) / cs)), hi = glm::ivec2(glm::floor((c.max + 1.0f) / cs));
        for (int z = lo.y; z <= hi.y; ++z)
            for (int x = lo.x; x <= hi.x; ++x) {
                const auto it = m_chunks.find({x, z});
                if (it == m_chunks.end()) continue; // not seen yet: it will be made as it is now
                ChunkState& s = it->second;
                s.stale = true;
                s.staleScatter |= s.scatterDone || s.pendingLod >= 0;
                s.classified = false; // a pier may stand where there was only sea
            }
    }
}

void WorldStreamer::update(glm::vec3 camera, const WorldFocus& focus) {
    followEdits();
    const float cs = m_settings.chunkSize;
    const float ordinary = m_settings.lodDistances[3] * focus.reach;
    const bool magnified = focus.zoom > 1.0f && focus.halfAngle > 0.0f;
    const float maxDist = magnified ? std::max(ordinary, focus.furthest) : ordinary;
    // How much nearer than it is a chunk is to look
    auto zoomOf = [&](glm::vec2 way, float distance) {
        if (!magnified) return 1.0f;
        const float cosine = glm::dot(way, focus.direction) / std::max(distance, 1.0f), slack = focus.halfAngle + cs / std::max(distance, cs);
        return cosine > std::cos(std::min(slack, 1.5f)) ? focus.zoom : 1.0f;
    };
    const auto cx = static_cast<int32_t>(std::floor(camera.x / cs));
    const auto cz = static_cast<int32_t>(std::floor(camera.z / cs));
    const int32_t radius = static_cast<int32_t>(std::ceil(maxDist / cs)) + 1;

    struct Request {
        ChunkKey key;
        int lod;
        bool scatter;
        float distance;
    };
    std::vector<Request> requests;

    for (int32_t z = cz - radius; z <= cz + radius; ++z)
        for (int32_t x = cx - radius; x <= cx + radius; ++x) {
            const glm::vec2 centre = (glm::vec2(static_cast<float>(x), static_cast<float>(z)) + 0.5f) * cs;
            const float horizontal = glm::length(centre - glm::vec2(camera.x, camera.z));
            if (horizontal > maxDist) continue;
            const float zoom = horizontal > m_settings.lodDistances[0] ? zoomOf(centre - glm::vec2(camera.x, camera.z), horizontal) : 1.0f;
            if (zoom <= 1.0f && horizontal > ordinary) continue;
            // Height matters too: from high up, nearby chunks can be coarser.
            const float distance = std::sqrt(horizontal * horizontal + 0.5f * camera.y * camera.y) / zoom;
            ChunkState& state = m_chunks[{x, z}];
            if (!state.classified) {
                const glm::vec2 min = glm::vec2(static_cast<float>(x), static_cast<float>(z)) * cs;
                state.openOcean = m_world->isOpenOcean(min, min + cs);
                state.classified = true;
            }
            if (state.openOcean) continue;
            int lod = 3;
            for (int l = 0; l < 4; ++l)
                if (distance < m_settings.lodDistances[l]) {
                    lod = l;
                    break;
                }
            const bool wantScatter = (!state.scatterDone || state.staleScatter) && horizontal / zoom < m_settings.scatterDistance;
            if (state.pendingLod >= 0) continue;
            if (state.loadedLod != lod || wantScatter || state.stale) requests.push_back({{x, z}, lod, wantScatter, distance});
        }

    // Nearest first; never more than a bounded number of jobs in flight.
    std::sort(requests.begin(), requests.end(), [](const Request& a, const Request& b) { return a.distance < b.distance; });
    const uint64_t generation = m_generation.load();
    for (const Request& r : requests) {
        if (m_inFlight.load() >= m_settings.maxJobsInFlight) break;
        ChunkState& state = m_chunks[r.key];
        state.pendingLod = r.lod;
        state.stale = false;
        if (r.scatter) state.staleScatter = false;
        ++m_inFlight;
        m_jobs.submit([this, r, generation] { runJob(r.key, r.lod, r.scatter, generation); });
    }

    // Unload chunks well outside the streaming radius (hysteresis avoids churn).
    for (auto it = m_chunks.begin(); it != m_chunks.end();) {
        const glm::vec2 centre = (glm::vec2(static_cast<float>(it->first.x), static_cast<float>(it->first.z)) + 0.5f) * cs;
        const float d = glm::length(centre - glm::vec2(camera.x, camera.z));
        const bool shown = d <= ordinary + 2.0f * cs || (d <= maxDist + 2.0f * cs && zoomOf(centre - glm::vec2(camera.x, camera.z), d) > 1.0f);
        if (!shown && it->second.pendingLod < 0) {
            if (it->second.loaded) {
                m_removed.push_back(it->first);
                --m_loadedCount;
            }
            it = m_chunks.erase(it);
        } else {
            ++it;
        }
    }
}

std::shared_ptr<const IslandLayout> WorldStreamer::layoutFor(const Island& island) {
    {
        std::scoped_lock lock(m_layoutMutex);
        auto it = m_layouts.find(island.id());
        if (it != m_layouts.end()) return withBuilt(it->second, m_world->edits().built(island.id()));
    }
    auto layout = std::make_shared<const IslandLayout>(layoutIsland(*m_world, island));
    std::scoped_lock lock(m_layoutMutex);
    return withBuilt(m_layouts.emplace(island.id(), std::move(layout)).first->second, m_world->edits().built(island.id()));
}

void WorldStreamer::runJob(ChunkKey key, int lod, bool wantScatter, uint64_t generation) {
    struct Guard {
        std::atomic<int>& counter;
        ~Guard() { --counter; }
    } guard{m_inFlight};
    if (generation != m_generation.load()) return;

    const float cs = m_settings.chunkSize;
    const glm::vec2 origin = glm::vec2(static_cast<float>(key.x), static_cast<float>(key.z)) * cs;
    const uint32_t res = resolutionForLod(lod);
    const float spacing = cs / static_cast<float>(res - 1);

    // Heights with a one-sample border (seamless normals across chunks). The
    // full-detail 0.5 m grid is also what vegetation placement samples.
    const bool detail = wantScatter || lod == 0;
    const uint32_t sampleRes = detail ? resolutionForLod(0) : res;
    const float sampleSpacing = cs / static_cast<float>(sampleRes - 1);
    Heightfield hf;
    hf.resolution = sampleRes + 2;
    hf.origin = origin - sampleSpacing;
    hf.size = sampleSpacing * static_cast<float>(sampleRes + 1);
    hf.heights.resize(size_t{hf.resolution} * hf.resolution);
    m_world->fillHeightfield(hf, 0, hf.resolution);
    if (generation != m_generation.load()) return;

    ChunkData data;
    data.key = key;
    data.lod = lod;
    data.origin = origin;
    data.size = cs;
    TerrainChunkMesh& mesh = data.mesh;
    mesh.resolution = res;
    mesh.minHeight = 1e9f;
    mesh.maxHeight = -1e9f;
    const uint32_t stride = (sampleRes - 1) / (res - 1);
    auto heightAt = [&](int i, int j) { // grid coordinates at this LOD, may be -1 or res
        const int si = i * static_cast<int>(stride) + 1, sj = j * static_cast<int>(stride) + 1;
        const int ci = std::clamp(si, 0, static_cast<int>(hf.resolution) - 1);
        const int cj = std::clamp(sj, 0, static_cast<int>(hf.resolution) - 1);
        return hf.heights[static_cast<size_t>(cj) * hf.resolution + static_cast<size_t>(ci)];
    };
    auto normalAt = [&](int i, int j) {
        // Central differences one LOD step apart (the border makes edges seamless).
        const float l = i == 0 ? heightAt(-1, j) : heightAt(i - 1, j);
        const float r = heightAt(i + 1, j);
        const float d = j == 0 ? heightAt(i, -1) : heightAt(i, j - 1);
        const float u = heightAt(i, j + 1);
        // Steps of one LOD spacing except where clamped to the one-sample border.
        const float sx = (i == 0 || i == static_cast<int>(res) - 1) && stride > 1 ? spacing * 0.5f + sampleSpacing * 0.5f : spacing;
        const float sz = (j == 0 || j == static_cast<int>(res) - 1) && stride > 1 ? spacing * 0.5f + sampleSpacing * 0.5f : spacing;
        return glm::normalize(glm::vec3(-(r - l) / (2.0f * sx), 1.0f, -(u - d) / (2.0f * sz)));
    };
    std::vector<Island> islands;
    m_world->islandsInBox(origin, origin + cs, islands);
    mesh.vertices.reserve(size_t{res} * res * 2 + size_t{res} * 8);
    for (uint32_t j = 0; j < res; ++j)
        for (uint32_t i = 0; i < res; ++i) {
            const float h = heightAt(static_cast<int>(i), static_cast<int>(j));
            mesh.minHeight = std::min(mesh.minHeight, h);
            mesh.maxHeight = std::max(mesh.maxHeight, h);
            const glm::vec2 xz = origin + glm::vec2(static_cast<float>(i), static_cast<float>(j)) * spacing;
            const Island* island = islandAt(islands, xz);
            const float cover = island && h > 0.3f ? m_world->groundCover(*island, xz) : 0.0f;
            mesh.vertices.emplace_back(xz.x, h, xz.y, island ? static_cast<float>(island->type) : 0.0f);
            mesh.vertices.emplace_back(normalAt(static_cast<int>(i), static_cast<int>(j)), cover);
        }
    // Skirts: bottom (j=0), top (j=res-1), left (i=0), right (i=res-1) edges.
    const float skirt = spacing * 2.0f + 1.0f;
    auto addSkirt = [&](uint32_t i, uint32_t j) {
        const glm::vec4 p = mesh.vertices[(size_t{j} * res + i) * 2];
        const glm::vec4 n = mesh.vertices[(size_t{j} * res + i) * 2 + 1];
        mesh.vertices.emplace_back(p.x, p.y - skirt, p.z, p.w);
        mesh.vertices.push_back(n);
    };
    for (uint32_t i = 0; i < res; ++i) addSkirt(i, 0);
    for (uint32_t i = 0; i < res; ++i) addSkirt(i, res - 1);
    for (uint32_t j = 0; j < res; ++j) addSkirt(0, j);
    for (uint32_t j = 0; j < res; ++j) addSkirt(res - 1, j);

    if (wantScatter) {
        auto scatter = std::make_shared<ChunkScatter>();
        if (!islands.empty()) { // however deep it is there: piers reach a long way out
            std::vector<std::shared_ptr<const IslandLayout>> layouts;
            for (const Island& is : islands) layouts.push_back(layoutFor(is));
            scatterChunk(*m_world, hf, origin, cs, islands, layouts, *scatter);
        }
        data.scatter = std::move(scatter);
    }
    if (generation != m_generation.load()) return;
    std::scoped_lock lock(m_completedMutex);
    m_completed.push_back(std::move(data));
}

std::vector<ChunkData> WorldStreamer::takeCompleted(size_t maxCount) {
    std::vector<ChunkData> out;
    {
        std::scoped_lock lock(m_completedMutex);
        const size_t n = std::min(maxCount, m_completed.size());
        out.assign(std::make_move_iterator(m_completed.begin()), std::make_move_iterator(m_completed.begin() + static_cast<std::ptrdiff_t>(n)));
        m_completed.erase(m_completed.begin(), m_completed.begin() + static_cast<std::ptrdiff_t>(n));
    }
    // Update bookkeeping; drop results for chunks that were unloaded meanwhile.
    std::vector<ChunkData> valid;
    for (ChunkData& d : out) {
        auto it = m_chunks.find(d.key);
        if (it == m_chunks.end()) continue;
        ChunkState& s = it->second;
        s.pendingLod = -1;
        s.loadedLod = d.lod;
        if (d.scatter) s.scatterDone = true;
        if (!s.loaded) {
            s.loaded = true;
            ++m_loadedCount;
        }
        valid.push_back(std::move(d));
    }
    return valid;
}

std::vector<ChunkKey> WorldStreamer::takeRemoved() { return std::exchange(m_removed, {}); }

} // namespace ocean
