#include "engine/traffic/Harbour.hpp"

#include "engine/world/Scatter.hpp"
#include "engine/world/Undersea.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <queue>
#include <unordered_map>

namespace ocean {

namespace {

constexpr float kDeep = -5.5f;  // a galleon draws 3.3 m, and there are waves
constexpr float kCell = 24.0f;  // of the grid a route is looked for on
constexpr float kAside = 12.0f; // to starboard of the shortest way, so that ships on opposite courses pass each other
constexpr size_t kPatience = 60'000; // cells looked at

struct Chart {
    const WorldGenerator& world;
    std::span<const Shoal> shoals;
    std::unordered_map<uint64_t, bool> known{};

    static glm::vec2 at(glm::ivec2 c) { return glm::vec2(c) * kCell; }
    static glm::ivec2 cell(glm::vec2 p) { return glm::ivec2(glm::round(p / kCell)); }
    static uint64_t key(glm::ivec2 c) { return static_cast<uint64_t>(static_cast<uint32_t>(c.x)) << 32 | static_cast<uint32_t>(c.y); }

    bool deep(glm::ivec2 c) {
        const auto [it, fresh] = known.try_emplace(key(c), false);
        if (fresh) it->second = world.height(at(c)) < kDeep && std::ranges::none_of(shoals, [&](const Shoal& s) { return glm::length(at(c) - s.at) < s.radius; });
        return it->second;
    }
    bool open(glm::ivec2 c) { // with water all round
        for (int z = -1; z <= 1; ++z)
            for (int x = -1; x <= 1; ++x)
                if (!deep(c + glm::ivec2(x, z))) return false;
        return true;
    }
    bool clear(glm::vec2 a, glm::vec2 b) {
        const int steps = static_cast<int>(glm::length(b - a) / (0.5f * kCell)) + 1;
        for (int i = 0; i <= steps; ++i)
            if (!open(cell(a + (b - a) * (static_cast<float>(i) / static_cast<float>(steps))))) return false;
        return true;
    }
    std::optional<glm::ivec2> nearestOpen(glm::vec2 p) {
        const glm::ivec2 middle = cell(p);
        for (int r = 0; r <= 5; ++r)
            for (int z = -r; z <= r; ++z)
                for (int x = -r; x <= r; ++x)
                    if (std::max(std::abs(x), std::abs(z)) == r && open(middle + glm::ivec2(x, z))) return middle + glm::ivec2(x, z);
        return std::nullopt;
    }
};

} // namespace

std::optional<Harbour> surveyHarbour(const WorldGenerator& world, const Island& island, const IslandLayout& layout) {
    if (layout.berths.empty()) return std::nullopt;
    Harbour h{.cellX = island.cellX, .cellZ = island.cellZ, .berths = layout.berths, .sea = layout.berths.front().sea, .mouth = {}, .roads = {}};
    const Berth& main = h.berths.front();
    const glm::vec2 along{-h.sea.y, h.sea.x}, head = glm::vec2(main.edge.x, main.edge.z) + h.sea * main.head;
    auto roomy = [&](glm::vec2 p, float radius) {
        for (int i = 0; i < 8; ++i) {
            const float a = static_cast<float>(i) * glm::quarter_pi<float>();
            if (world.height(p + radius * glm::vec2(std::cos(a), std::sin(a))) > kDeep) return false;
        }
        return world.height(p) < kDeep;
    };
    float furthest = main.head; // the pier that reaches out furthest, from the main one's place
    for (const Berth& b : h.berths) furthest = std::max(furthest, glm::dot(glm::vec2(b.edge.x - main.edge.x, b.edge.z - main.edge.z), h.sea) + b.head);
    for (Berth& b : h.berths) b.head = furthest - glm::dot(glm::vec2(b.edge.x - main.edge.x, b.edge.z - main.edge.z), h.sea);
    for (float s = 50.0f + furthest - main.head; s < 500.0f; s += 10.0f) {
        h.mouth = head + h.sea * s;
        if (!roomy(h.mouth, 24.0f)) continue;
        h.roads.clear();
        for (const float side : {55.0f, -55.0f, 95.0f, -95.0f})
            if (const glm::vec2 p = h.mouth + h.sea * 15.0f + along * side; roomy(p, 20.0f)) h.roads.push_back(p);
        if (h.roads.size() >= 3) return h;
    }
    return std::nullopt;
}

std::vector<glm::vec2> planRoute(const WorldGenerator& world, glm::vec2 from, glm::vec2 to, std::span<const Shoal> shoals) {
    std::vector<Shoal> all(shoals.begin(), shoals.end()); // and the hollow rocks: the terrain knows nothing of them
    std::vector<Island> islands;
    world.islandsInBox(glm::min(from, to) - 700.0f, glm::max(from, to) + 700.0f, islands);
    for (const Island& island : islands)
        for (const SunkenSite& s : sunkenSites(world, island))
            if (s.kind == SunkenSite::Kind::Cave) all.push_back({{s.position.x, s.position.z}, kCaveReach + 8.0f});
    Chart chart{world, all};
    const auto start = chart.nearestOpen(from), goal = chart.nearestOpen(to);
    if (!start || !goal) return {};

    // --- A* over the grid
    struct Node {
        float cost = 1e30f;
        glm::ivec2 before{0};
    };
    struct Open {
        float guess;
        float cost;
        glm::ivec2 at;
        bool operator<(const Open& o) const { return guess > o.guess; }
    };
    std::unordered_map<uint64_t, Node> nodes;
    std::priority_queue<Open> todo;
    auto left = [&](glm::ivec2 c) { return glm::length(glm::vec2(*goal - c)); };
    nodes[Chart::key(*start)] = {0.0f, *start};
    todo.push({left(*start), 0.0f, *start});
    bool found = false;
    while (!todo.empty() && nodes.size() < kPatience) {
        const Open here = todo.top();
        todo.pop();
        if (here.at == *goal) {
            found = true;
            break;
        }
        if (here.cost > nodes[Chart::key(here.at)].cost) continue;
        for (int z = -1; z <= 1; ++z)
            for (int x = -1; x <= 1; ++x) {
                const glm::ivec2 next = here.at + glm::ivec2(x, z);
                if ((x == 0 && z == 0) || !chart.open(next)) continue;
                const float cost = here.cost + (x != 0 && z != 0 ? 1.41421f : 1.0f);
                Node& n = nodes[Chart::key(next)];
                if (cost >= n.cost) continue;
                n = {cost, here.at};
                todo.push({cost + left(next), cost, next});
            }
    }
    if (!found) return {};
    std::vector<glm::vec2> way;
    for (glm::ivec2 c = *goal; c != *start; c = nodes[Chart::key(c)].before) way.push_back(Chart::at(c));
    way.push_back(Chart::at(*start));
    std::ranges::reverse(way);

    // --- Straight wherever there is nothing in between
    std::vector<glm::vec2> corners{way.front()};
    for (size_t i = 0; i + 1 < way.size();) {
        size_t k = way.size() - 1;
        while (k > i + 1 && !chart.clear(way[i], way[k])) k = i + std::max<size_t>((k - i) / 2, 1);
        while (k + 1 < way.size() && chart.clear(way[i], way[k + 1])) ++k;
        corners.push_back(way[k]);
        i = k;
    }
    // --- And a little to starboard: the bow points along d, and starboard is to its right
    std::vector<glm::vec2> route;
    for (size_t i = 0; i + 1 < corners.size(); ++i) {
        const glm::vec2 leg = corners[i + 1] - corners[i];
        const float length = glm::length(leg);
        if (length < 1.0f) continue;
        const glm::vec2 d = leg / length, starboard{-d.y, d.x};
        const float margin = std::min(40.0f, 0.4f * length);
        route.push_back(corners[i] + d * margin + starboard * kAside);
        route.push_back(corners[i + 1] - d * margin + starboard * kAside);
    }
    route.push_back(to);
    return route;
}

} // namespace ocean
