#include "engine/traffic/Harbour.hpp"

#include "engine/boats/Boat.hpp"
#include "engine/world/Scatter.hpp"
#include "engine/world/Undersea.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <queue>
#include <unordered_map>
#include <unordered_set>

namespace ocean {

namespace {

constexpr float kDeep = -5.5f;  // a galleon draws 3.3 m, and there are waves
constexpr float kCell = 24.0f;  // of the grid a route is looked for on
constexpr float kShoal = -5.0f; // what may hide between its points
constexpr std::array<glm::vec2, 4> kCorners{glm::vec2(0.5f * kCell, 0.5f * kCell), {-0.5f * kCell, 0.5f * kCell}, {0.5f * kCell, 0.0f}, {0.0f, 0.5f * kCell}};
constexpr float kAside = 12.0f; // to starboard of the shortest way, so that ships on opposite courses pass each other
constexpr size_t kPatience = 300'000; // cells looked at
constexpr size_t kBasin = 2500;       // cells: more water than that is the open sea
constexpr int kFarOff = 12;           // cells to look for open water round either end
constexpr float kWarps = 5.0f;         // metres off her place where she comes to a stop, to be hauled in
constexpr float kLeastTrade = 20.0f;   // metres: no islander comes with anything as small as a sloop

glm::vec2 ahead(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
float headingOf(glm::vec2 d) { return std::atan2(d.x, d.y); }
glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }

float pointToLine(glm::vec2 p, glm::vec2 a, glm::vec2 b) {
    const glm::vec2 ab = b - a;
    return glm::length(p - a - ab * std::clamp(glm::dot(p - a, ab) / std::max(glm::dot(ab, ab), 1e-6f), 0.0f, 1.0f));
}

struct Chart {
    const WorldGenerator& world;
    std::span<const Shoal> shoals;
    int round = 1;       // cells of deep water to have on all sides
    bool careful = true; // look for shoals between the points as well
    std::unordered_map<uint64_t, bool> known{};

    static glm::vec2 at(glm::ivec2 c) { return glm::vec2(c) * kCell; }
    static glm::ivec2 cell(glm::vec2 p) { return glm::ivec2(glm::round(p / kCell)); }
    static uint64_t key(glm::ivec2 c) { return static_cast<uint64_t>(static_cast<uint32_t>(c.x)) << 32 | static_cast<uint32_t>(c.y); }

    bool deep(glm::ivec2 c) {
        const auto [it, fresh] = known.try_emplace(key(c), false);
        if (fresh) it->second = world.height(at(c)) < kDeep && (!careful || std::ranges::none_of(kCorners, [&](glm::vec2 o) { return world.height(at(c) + o) > kShoal; })) && std::ranges::none_of(shoals, [&](const Shoal& s) { return glm::length(at(c) - s.at) < s.radius; });
        return it->second;
    }
    bool open(glm::ivec2 c) { // with water all round
        for (int z = -round; z <= round; ++z)
            for (int x = -round; x <= round; ++x)
                if (!deep(c + glm::ivec2(x, z))) return false;
        return true;
    }
    bool clear(glm::vec2 a, glm::vec2 b) {
        const int steps = static_cast<int>(glm::length(b - a) / (0.5f * kCell)) + 1;
        for (int i = 0; i <= steps; ++i)
            if (!open(cell(a + (b - a) * (static_cast<float>(i) / static_cast<float>(steps))))) return false;
        return true;
    }
    // Is there no way out from there? Much quicker to see from that end than by searching the whole sea from the other
    bool enclosed(glm::ivec2 from, glm::ivec2 to) {
        std::unordered_set<uint64_t> seen{key(from)};
        std::vector<glm::ivec2> todo{from};
        for (size_t i = 0; i < todo.size(); ++i) {
            const glm::ivec2 c = todo[i];
            if (c == to || todo.size() > kBasin) return false;
            for (int z = -1; z <= 1; ++z)
                for (int x = -1; x <= 1; ++x)
                    if (const glm::ivec2 next = c + glm::ivec2(x, z); !seen.contains(key(next)) && open(next)) seen.insert(key(next)), todo.push_back(next);
        }
        return true;
    }
    std::optional<glm::ivec2> nearestOpen(glm::vec2 p) {
        const glm::ivec2 middle = cell(p);
        for (int r = 0; r <= kFarOff; ++r)
            for (int z = -r; z <= r; ++z)
                for (int x = -r; x <= r; ++x)
                    if (std::max(std::abs(x), std::abs(z)) == r && open(middle + glm::ivec2(x, z))) return middle + glm::ivec2(x, z);
        return std::nullopt;
    }
};

std::vector<glm::vec2> findWay(Chart chart, glm::vec2 from, glm::vec2 to) {
    const auto start = chart.nearestOpen(from), goal = chart.nearestOpen(to);
    if (!start || !goal || chart.enclosed(*goal, *start)) return {};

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
    auto left = [&](glm::ivec2 c) { // as the steps go: straight and slantwise
        const glm::ivec2 d = glm::abs(*goal - c);
        return 1.0005f * (static_cast<float>(std::max(d.x, d.y)) + 0.41421f * static_cast<float>(std::min(d.x, d.y)));
    };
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

} // namespace

std::optional<Harbour> surveyHarbour(const WorldGenerator& world, const Island& island, const IslandLayout& layout) {
    std::vector<Berth> berths = layout.berths;
    std::erase_if(berths, [](const Berth& b) { return b.longest < kLeastTrade; }); // those for sloops are not for the islanders' ships
    if (berths.empty()) return std::nullopt;
    Harbour h{.cellX = island.cellX, .cellZ = island.cellZ, .berths = berths, .head = layout.head, .sea = berths.front().sea, .mouth = {}, .roads = {}};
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

std::vector<glm::vec2> planRoute(const WorldGenerator& world, glm::vec2 from, glm::vec2 to, std::span<const Shoal> shoals, float halfLength) {
    std::vector<Shoal> all(shoals.begin(), shoals.end()); // and the hollow rocks: the terrain knows nothing of them
    std::vector<Island> islands;
    world.islandsInBox(glm::min(from, to) - 700.0f, glm::max(from, to) + 700.0f, islands);
    for (const Island& island : islands)
        for (const SunkenSite& s : sunkenSites(world, island))
            if (s.kind == SunkenSite::Kind::Cave) all.push_back({{s.position.x, s.position.z}, kCaveReach + 8.0f});
    // A very long ship goes wide of every cape, if there is a way like that. And into some harbours there is only a narrow channel
    std::vector<glm::vec2> way;
    if (halfLength > 38.0f) way = findWay({.world = world, .shoals = all, .round = 2}, from, to);
    if (way.empty()) way = findWay({.world = world, .shoals = all}, from, to);
    if (way.empty()) way = findWay({.world = world, .shoals = all, .careful = false}, from, to);
    return way;
}

// --- In and out of a berth

Outline outline(glm::vec2 at, float heading, uint16_t type) {
    const BoatModel& m = boatModel(type);
    const glm::vec2 half = ahead(heading) * std::max(m.halfLength - 0.5f * m.halfBeam, 0.1f);
    return {at - half, at + half, m.halfBeam};
}
Outline outline(const BoatState& b) { return outline(flat(b.position), b.heading(), b.type); }

float gap(const Outline& p, const Outline& q) { // between their sides; < 0 = they touch
    auto cross = [](glm::vec2 a, glm::vec2 b) { return a.x * b.y - a.y * b.x; };
    const glm::vec2 u = p.b - p.a, v = q.b - q.a;
    const bool crossing = cross(u, q.a - p.a) * cross(u, q.b - p.a) < 0.0f && cross(v, p.a - q.a) * cross(v, p.b - q.a) < 0.0f;
    const float apart = crossing ? 0.0f : std::min({pointToLine(p.a, q.a, q.b), pointToLine(p.b, q.a, q.b), pointToLine(q.a, p.a, p.b), pointToLine(q.b, p.a, p.b)});
    return apart - p.radius - q.radius;
}

BerthPlace placeAt(const Berth& b, uint16_t type) {
    const BoatModel& m = boatModel(type);
    const float off = m.halfBeam + 0.3f, lane = std::max(off + kWarps, b.arm + m.halfBeam + 3.0f);
    const glm::vec2 edge = flat(b.edge);
    const glm::vec2 outside = edge + b.sea * (b.head + m.halfLength + 12.0f);
    return {edge + b.out * off, edge + b.out * lane, outside + b.out * lane, outside + b.out * 4.0f + b.sea * 14.0f, headingOf(-b.sea)};
}

std::optional<Approach> approachTo(const WorldGenerator& world, const Harbour& h, const Berth& b, uint16_t type, float heading) {
    if (!fits(type, b)) return std::nullopt;
    const BoatModel& m = boatModel(type);
    const auto deep = [&](const Outline& o) {
        const glm::vec2 keel = o.b - o.a, across = glm::normalize(glm::vec2(keel.y, -keel.x)) * 0.5f * o.radius;
        for (int i = 0; i <= 8; ++i)
            for (const float side : {-1.0f, 1.0f})
                if (world.height(o.a + keel * (static_cast<float>(i) / 8.0f) + across * side) > m.lowest - 0.3f) return false;
        return true;
    };
    Approach a;
    a.legs.push_back({.to = h.mouth, .speed = 3.0f});
    const float port = headingOf({b.out.y, -b.out.x}), off = m.halfBeam + 0.3f; // port: with that side to the pier
    if (b.across) {
        const bool round = glm::dot(ahead(port), ahead(heading)) < 0.0f; // whichever is less of a turn
        const float lies = round ? port + glm::pi<float>() : port;
        const glm::vec2 at = flat(b.edge) + b.out * off, before = at + b.out * (m.halfLength + 6.0f);
        a.side = round ? -1.0f : 1.0f;
        a.lies = outline(at, lies, type);
        a.legs.push_back({.to = before, .speed = 2.5f});
        a.legs.push_back({.to = before, .heading = lies, .speed = 1.0f});
        a.legs.push_back({.to = at + b.out * 7.0f, .heading = lies, .speed = 1.6f});
        a.legs.push_back({.to = at, .heading = lies, .speed = 0.6f});
        if (!deep(a.lies) || !deep(outline(before, lies, type))) return std::nullopt;
        return a;
    }
    const BerthPlace p = placeAt(b, type);
    a.side = glm::dot(ahead(port), ahead(p.heading)) > 0.0f ? 1.0f : -1.0f;
    const glm::vec2 further = b.sea * mooredFurther(type, b), gate = p.gate + b.sea * 18.0f;
    a.lies = outline(p.at + further, p.heading, type);
    if (!deep(a.lies)) return std::nullopt;
    for (int i = 0; i <= 6; ++i)
        if (!deep(outline(glm::mix(p.abreast + further, gate, static_cast<float>(i) / 6.0f), p.heading, type))) return std::nullopt;
    a.legs.push_back({.to = gate, .speed = 2.8f});
    a.legs.push_back({.to = gate, .heading = p.heading, .speed = 1.0f});
    a.legs.push_back({.to = p.abreast + further, .heading = p.heading, .speed = 2.2f});
    a.legs.push_back({.to = p.at + further, .heading = p.heading, .speed = 0.6f});
    return a;
}

std::vector<WarpLeg> wayOut(const Harbour& h, const BoatState& boat) {
    const BoatModel& m = boatModel(boat.type);
    const glm::vec2 here = flat(boat.position);
    const float heading = boat.heading();
    std::vector<Berth> all = h.berths;
    if (h.head) all.insert(all.begin(), *h.head);
    for (const Berth& b : all) {
        const glm::vec2 from = here - flat(b.edge);
        const float off = glm::dot(from, b.out), along = glm::dot(from, b.sea) - mooredFurther(boat.type, b);
        if (off < 0.0f || off > m.halfBeam + 7.0f || std::abs(along) > 14.0f || std::abs(glm::dot(ahead(heading), b.out)) > 0.35f) continue;
        if (b.across) return {{.to = here + b.out * (m.halfLength + 4.0f), .heading = heading, .speed = 2.0f}, {.to = h.mouth, .speed = 3.0f}};
        const BerthPlace p = placeAt(b, boat.type);
        const float lies = glm::dot(ahead(heading), b.sea) > 0.0f ? p.heading + glm::pi<float>() : p.heading;
        return {{.to = p.abreast + b.sea * glm::dot(here - p.abreast, b.sea), .heading = lies, .speed = 1.0f},
                {.to = p.gate, .heading = lies, .speed = 2.2f},
                {.to = p.basin, .heading = lies, .speed = 2.0f},
                {.to = h.mouth, .speed = 3.0f}};
    }
    return {};
}

} // namespace ocean
