#include "engine/foraging/Foraging.hpp"

#include "engine/core/Hash.hpp"
#include "engine/items/Reputation.hpp"
#include "engine/multiplayer/Protocol.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/physics/Solids.hpp"
#include "engine/world/Scatter.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <memory>

namespace ocean {

namespace {
constexpr float kCell = 32.0f;
constexpr size_t kKeptCells = 160;
constexpr float kAbroad = 1.8f; // what they pay for what doesn't grow on their island

bool built(const std::vector<Solid>& solids, glm::vec3 p, float room) { // a trunk, a rock, a house
    return std::ranges::any_of(solids, [&](const Solid& s) { return s.top() > p.y + 0.05f && s.center.y - s.half.y < p.y + 1.0f && glm::length(glm::vec2(p.x - s.center.x, p.z - s.center.z)) < std::hypot(s.half.x, s.half.z) + room; });
}
} // namespace

// False: not loaded yet.
bool ForageMap::fill(const SimulationWorld& sim, int cx, int cz, std::vector<FindSpot>& out) {
    const WorldGenerator& world = *sim.world;
    const glm::vec2 low = glm::vec2(cx, cz) * kCell, middle = low + 0.5f * kCell;
    std::vector<Island> islands;
    world.islandsInBox(low, low + kCell, islands);
    if (islands.empty()) return true;
    if (!sim.colliders->prefetch(middle)) return false;
    std::vector<std::shared_ptr<const IslandLayout>> layouts;
    for (const Island& island : islands) {
        const auto layout = sim.colliders->layoutSoon(island);
        if (!layout) return false;
        layouts.push_back(layout);
    }
    std::vector<Solid> solids;
    sim.colliders->gather(middle, 0.75f * kCell, solids);
    std::vector<glm::vec3> thickets;
    sim.colliders->gatherThickets(middle, 0.75f * kCell + 3.0f, thickets);

    for (size_t k = 0; k < kFindKindCount; ++k) {
        const auto kind = static_cast<FindKind>(k);
        const FindType& t = findType(kind);
        if (t.density <= 0.0f || std::ranges::none_of(islands, [&](const Island& i) { return t.island.empty() || world.type(i).id == t.island; })) continue;
        const uint32_t seed = hashCombine(hashCombine(world.params().seed, 0xf04a9eu), static_cast<uint32_t>(k) * 7919u);
        const auto from = glm::ivec2(glm::floor(low / t.spacing)), to = glm::ivec2(glm::floor((low + kCell) / t.spacing));
        for (int z = from.y; z <= to.y; ++z)
            for (int x = from.x; x <= to.x; ++x) {
                const uint32_t key = hash2i(x, z, seed);
                Rng rng(key);
                const float roll = rng.uniform();
                if (roll >= t.density) continue;
                const glm::vec2 p = (glm::vec2(x, z) + glm::vec2(rng.uniform(), rng.uniform())) * t.spacing;
                if (p.x < low.x || p.y < low.y || p.x >= low.x + kCell || p.y >= low.y + kCell) continue;
                const Island* home = islandAt(islands, p);
                if (!home || (!t.island.empty() && world.type(*home).id != t.island)) continue;
                const float h = world.height(p);
                if (h < t.low || h > t.high || (home->craterRadius > 0.0f && world.lava(*home, p) > -1.5f)) continue;
                const float flat = world.normal(p).y;
                if (flat < 0.80f) continue;
                if (h > 1.5f) { // what grows, grows where the island is green
                    const IslandCoverInfo& cover = kIslandCovers[static_cast<size_t>(home->cover)];
                    if (roll >= t.density * habitatDensity(t.habitat, world.forest(*home, p), flat) * (0.35f + 0.65f * cover.plants) || (cover.plants <= 0.0f && t.habitat != Habitat::Anywhere)) continue;
                }
                const bool taken = std::ranges::any_of(layouts, [&](const auto& l) { return std::ranges::any_of(l->clearings, [&](const glm::vec3& c) { return glm::length(p - glm::vec2(c)) < c.z; }); });
                if (taken || built(solids, {p.x, h, p.y}, t.size + 0.1f)) continue;
                if (std::ranges::any_of(thickets, [&](const glm::vec3& b) { return glm::length(p - glm::vec2(b)) < b.z + 0.5f * t.size; })) continue;
                out.push_back({.key = key, .kind = kind, .position = {p.x, h, p.y}, .yaw = rng.range(0.0f, glm::two_pi<float>()), .scale = rng.range(0.88f, 1.15f)});
            }
    }
    for (size_t i = 0; i < islands.size(); ++i)
        for (size_t n = 0; n < layouts[i]->hives.size(); ++n) {
            const glm::vec4 hive = layouts[i]->hives[n];
            if (hive.x < low.x || hive.z < low.y || hive.x >= low.x + kCell || hive.z >= low.y + kCell) continue;
            const glm::vec3 front{std::sin(hive.w), 0.0f, std::cos(hive.w)};
            out.push_back({.key = hashCombine(islands[i].seed, 0xbeeu + static_cast<uint32_t>(n)), .kind = FindKind::Honeycomb, .position = glm::vec3(hive) + kHiveBoard * front + glm::vec3(0.0f, kHiveHeight, 0.0f), .yaw = hive.w, .hive = true});
        }
    return true;
}

void ForageMap::near(const SimulationWorld& sim, glm::vec2 p, float radius, std::vector<FindSpot>& out) {
    ++m_calls;
    const auto from = glm::ivec2(glm::floor((p - radius) / kCell)), to = glm::ivec2(glm::floor((p + radius) / kCell));
    for (int z = from.y; z <= to.y; ++z)
        for (int x = from.x; x <= to.x; ++x) {
            auto it = m_cells.find({x, z});
            if (it == m_cells.end()) {
                Cell cell;
                if (!fill(sim, x, z, cell.spots)) continue;
                it = m_cells.emplace(std::pair(x, z), std::move(cell)).first;
            }
            it->second.used = m_calls;
            for (const FindSpot& s : it->second.spots)
                if (glm::length(glm::vec2(s.position.x, s.position.z) - p) < radius) out.push_back(s);
        }
    if (m_cells.size() > kKeptCells) { // the older half goes
        std::vector<uint64_t> ages;
        for (const auto& [at, cell] : m_cells) ages.push_back(cell.used);
        std::ranges::nth_element(ages, ages.begin() + static_cast<std::ptrdiff_t>(ages.size() / 2));
        std::erase_if(m_cells, [&, limit = ages[ages.size() / 2]](const auto& c) { return c.second.used < limit; });
    }
}

bool completed(const ForageBox& box, const BookPage& page) {
    for (size_t k = 0; k < kFindKindCount; ++k)
        if (const auto kind = static_cast<FindKind>(k); onPage(kind, page) && !box.found(kind)) return false;
    return true;
}

bool beesAsleep(const SimulationWorld& sim, glm::vec2 p) {
    const double hour = std::fmod(sim.clock.hoursAt(sim.sea->time()), 24.0);
    return hour < 5.5 || hour > 19.5 || sim.sea->weather(p).z > 0.3f;
}

uint16_t findPrice(FindKind kind, const Island& island, const SimulationWorld& sim, std::span<const Standing> standings) {
    const FindType& t = findType(kind);
    const float price = static_cast<float>(t.price) * (t.island.empty() || sim.world->type(island).id == t.island ? 1.0f : kAbroad);
    return static_cast<uint16_t>(std::lround(price * static_cast<float>(100 + premiumFor(regardOf(standings, island))) / 100.0f));
}

} // namespace ocean
