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
    float common = 0.0f;
    for (size_t k = 0; k < kFindKindCount; ++k) common += findType(static_cast<FindKind>(k)).lives;
    for (const auto& layout : layouts)
        for (const RockPool& pool : layout->rockPools) {
            if (pool.foot.x < low.x || pool.foot.z < low.y || pool.foot.x >= low.x + kCell || pool.foot.z >= low.y + kCell) continue;
            const int tenants = pool.size == 0 ? 5 : pool.size == 1 ? 3 : 2;
            const float turn = Rng(pool.seed).range(0.0f, glm::two_pi<float>());
            for (int n = 0; n < tenants; ++n) {
                const uint32_t key = hashCombine(pool.seed, 0x5eau + static_cast<uint32_t>(n));
                Rng rng(key);
                float pick = rng.uniform() * common;
                size_t k = 0;
                while (k + 1 < kFindKindCount && (pick -= findType(static_cast<FindKind>(k)).lives) >= 0.0f) ++k;
                while (findType(static_cast<FindKind>(k)).lives <= 0.0f) --k; // rounding
                const float angle = turn + glm::two_pi<float>() * (static_cast<float>(n) + rng.range(-0.25f, 0.25f)) / static_cast<float>(tenants);
                out.push_back({.key = key, .kind = static_cast<FindKind>(k), .position = poolToWorld(pool, poolPoint(pool.size, angle, rng.range(0.38f, 0.66f))), .yaw = angle, .scale = rng.range(0.9f, 1.15f), .pool = pool});
            }
        }
    return true;
}

namespace {
struct Whim { // numbers of its own
    uint32_t key;
    float operator()(uint32_t k) const { return static_cast<float>(hashCombine(key, k) % 4096u) / 4096.0f; }
    float turn(uint32_t k) const { return glm::two_pi<float>() * (*this)(k); }
};
float yawOf(glm::vec3 way) { return std::atan2(way.x, way.z); }
} // namespace

FindNow findNow(const SimulationWorld& sim, const FindSpot& s, double time) {
    const FindType& type = findType(s.kind);
    const Whim whim{s.key};
    const auto clock = static_cast<float>(std::fmod(time, 3600.0));
    const float hurry = 0.8f + 0.4f * whim(1);
    float fright = 0.0f, since = 0.0f;
    if (const auto it = std::ranges::find(sim.startled, s.key, &Startled::key); it != sim.startled.end() && time >= it->since) {
        since = static_cast<float>(time - it->since);
        fright = glm::smoothstep(0.0f, 0.45f, since) * (1.0f - glm::smoothstep(static_cast<float>(kShySeconds) - 2.0f, static_cast<float>(kShySeconds), since));
    }
    FindNow now{.position = s.position, .rotation = glm::angleAxis(s.yaw, glm::vec3(0, 1, 0)), .away = fright > 0.2f};
    if (!type.wild()) return now;

    if (s.pool) { // keeps to its side of the pool, and hides under the rim
        const size_t size = s.pool->size;
        const auto at = [&](float t) {
            const float k = hurry * t;
            float angle = s.yaw, out = 0.5f, up = 0.0f;
            switch (type.habit) {
            case Habit::Swim: // a dash, and a rest
            {
                const float period = 2.1f + whim(2), n = std::floor(t / period), f = glm::smoothstep(0.0f, 0.30f, t / period - n);
                const auto stop = [&](float i) { const Whim w{hashCombine(s.key, static_cast<uint32_t>(static_cast<int>(i) + 4000))}; return glm::vec3(1.5f * w(1) - 0.75f, 0.30f + 0.38f * w(2), 0.05f + 0.10f * w(3)); };
                const glm::vec3 p = glm::mix(stop(n), stop(n + 1.0f), f);
                angle += p.x, out = p.y, up = p.z;
                break;
            }
            case Habit::Drift: angle += 0.6f * std::sin(0.13f * k + whim.turn(2)), out = 0.38f + 0.16f * std::sin(0.17f * k + whim.turn(3)), up = 0.18f + 0.045f * std::sin(0.9f * k); break;
            case Habit::Bob: angle += 0.25f * std::sin(0.21f * k + whim.turn(2)), out = 0.52f + 0.05f * std::sin(0.33f * k), up = 0.10f + 0.035f * std::sin(1.1f * k); break;
            default: angle += 0.45f * std::sin(0.11f * k + whim.turn(2)), out = 0.50f + 0.10f * std::sin(0.16f * k + whim.turn(3)); break;
            }
            glm::vec3 p = poolPoint(size, angle, glm::mix(out, 0.86f, fright));
            p.y = std::min(p.y + glm::mix(up, 0.0f, fright), kPoolWater - 0.07f);
            return poolToWorld(*s.pool, p);
        };
        now.position = at(clock);
        const glm::vec3 way = at(clock + 0.06f) - now.position;
        now.effort = std::clamp(glm::length(way) / 0.06f * 3.0f, 0.15f, 1.0f);
        const bool faces = type.habit != Habit::Drift && type.habit != Habit::Bob && glm::length(way) > 1e-5f;
        now.rotation = glm::angleAxis(faces ? yawOf(way) : s.yaw + 0.5f * std::sin(0.3f * clock), glm::vec3(0, 1, 0));
        return now;
    }

    const auto ground = [&](glm::vec2 p) { return sim.world->height(p); };
    const float bolt = whim.turn(9);
    const glm::vec3 flight{std::sin(bolt), 0.0f, std::cos(bolt)};
    const auto at = [&](float t) {
        const float k = hurry * t;
        const auto stops = [&](float period, float reach, float dash) { // from one place to the next: x, z and how far along
            const float n = std::floor(t / period), f = glm::smoothstep(0.0f, dash, t - n * period);
            const auto stop = [&](float i) { const Whim w{hashCombine(s.key, static_cast<uint32_t>(static_cast<int>(i) + 4000))}; const float a = w.turn(1), r = reach * std::sqrt(w(2)); return glm::vec2(r * std::cos(a), r * std::sin(a)); };
            return glm::vec3(glm::mix(stop(n), stop(n + 1.0f), f), f);
        };
        glm::vec2 off{0.0f};
        float up = 0.0f;
        switch (type.habit) {
        case Habit::Flutter:
            off = 1.35f * glm::vec2(std::sin(0.43f * k + whim.turn(2)), std::cos(0.37f * k + whim.turn(3))) + 0.28f * glm::vec2(std::sin(1.9f * k), std::cos(2.3f * k + 1.0f));
            up = 0.95f + 0.30f * std::sin(0.61f * k + whim.turn(4)) + 0.09f * std::sin(5.3f * k);
            break;
        case Habit::Dart: {
            const glm::vec3 p = stops(2.3f + whim(5), 1.9f, 0.5f);
            off = glm::vec2(p), up = 0.85f + 0.25f * std::sin(0.7f * k + whim.turn(4)) + 0.02f * std::sin(9.0f * k);
            break;
        }
        case Habit::Drift:
            off = 1.1f * glm::vec2(std::sin(0.23f * k + whim.turn(2)), std::cos(0.29f * k + whim.turn(3)));
            up = 0.95f + 0.35f * std::sin(0.41f * k + whim.turn(4));
            break;
        case Habit::Hop: {
            const glm::vec3 p = stops(2.8f + whim(5), 1.3f, 0.45f);
            off = glm::vec2(p), up = 0.45f * 4.0f * p.z * (1.0f - p.z);
            break;
        }
        default: off = 0.28f * glm::vec2(std::sin(0.19f * k + whim.turn(2)), std::cos(0.23f * k + whim.turn(3))); break;
        }
        const glm::vec3 fled = fright * 3.4f * flight;
        const glm::vec2 p = glm::vec2(s.position.x + fled.x, s.position.z + fled.z) + off;
        const float lift = type.habit == Habit::Hop ? 1.1f * std::sin(glm::pi<float>() * std::min(since / 0.45f, 1.0f)) * (fright > 0.0f ? 1.0f : 0.0f) : 2.8f * fright;
        return glm::vec3(p.x, ground(p) + up + lift, p.y);
    };
    now.position = at(clock);
    const glm::vec3 way = at(clock + 0.05f) - now.position;
    const bool crawls = type.habit == Habit::Crawl || type.habit == Habit::Hop;
    now.effort = crawls ? 0.0f : 1.0f;
    const glm::vec3 up = crawls ? glm::normalize(sim.world->normal({s.position.x, s.position.z})) : glm::vec3(0, 1, 0);
    const glm::vec3 axis{up.z, 0.0f, -up.x};
    const glm::quat lean = glm::length(axis) > 1e-4f ? glm::angleAxis(std::asin(std::min(glm::length(axis), 1.0f)), glm::normalize(axis)) : glm::quat(1, 0, 0, 0);
    now.rotation = lean * glm::angleAxis(glm::length(glm::vec2(way.x, way.z)) > 1e-5f ? yawOf(way) : s.yaw, glm::vec3(0, 1, 0));
    return now;
}

bool present(const SimulationWorld& sim, const FindSpot& s) {
    if (const UpAt hours = findType(s.kind).hours; hours != UpAt::Any) {
        const double hour = std::fmod(sim.clock.hoursAt(sim.sea->time()), 24.0);
        if ((hour < 5.5 || hour > 19.0) != (hours == UpAt::Night)) return false;
    }
    return std::ranges::find(sim.picked, s.key) == sim.picked.end();
}

void ForageMap::near(const SimulationWorld& sim, glm::vec2 p, float radius, std::vector<FindSpot>& out) {
    ++m_calls;
    if (sim.world->edits().serial() != m_edits)
        for (const WorldEdits::Change& c : sim.world->edits().changes(m_edits)) // where people have built or dug
            std::erase_if(m_cells, [&](const auto& cell) { const glm::vec2 low = glm::vec2(cell.first.first, cell.first.second) * kCell; return c.touches(low, low + kCell); });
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
