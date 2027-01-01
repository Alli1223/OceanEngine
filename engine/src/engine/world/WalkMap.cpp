#include "engine/world/WalkMap.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <queue>
#include <utility>

namespace ocean {

namespace {
constexpr float kHead = 1.5f;    // clearance people need
constexpr float kRoomy = 0.5f;   // they keep this far from walls if they can
constexpr float kDry = 0.35f;    // above the sea
constexpr float kLeastCost = 0.7f;

// Opposite directions are four apart
constexpr std::array<glm::ivec2, 8> kAround{{{1, 0}, {0, 1}, {1, 1}, {-1, 1}, {-1, 0}, {0, -1}, {-1, -1}, {1, -1}}};

float gap(const Solid& s, glm::vec2 p) { return glm::length(glm::max(glm::abs(s.toLocal(p)) - glm::vec2(s.half.x, s.half.z), 0.0f)); }
} // namespace

WalkMap::WalkMap(const Site& site) : m_min(site.min), m_climb(site.climb), m_strict(site.step > 0.0f && site.step < site.climb) {
    const glm::ivec2 size = glm::ivec2(glm::ceil((site.max - site.min) / kCell));
    m_nx = std::max(size.x, 1);
    m_nz = std::max(size.y, 1);
    const auto cells = static_cast<size_t>(m_nx) * static_cast<size_t>(m_nz);

    auto each = [&](glm::vec2 centre, float radius, auto&& visit) { // cells whose middle is in a square
        const glm::ivec2 lo = glm::max(glm::ivec2(glm::floor((centre - radius - m_min) / kCell)), 0), hi = glm::min(glm::ivec2(glm::floor((centre + radius - m_min) / kCell)), glm::ivec2(m_nx - 1, m_nz - 1));
        for (int z = lo.y; z <= hi.y; ++z)
            for (int x = lo.x; x <= hi.x; ++x) visit(static_cast<size_t>(z) * static_cast<size_t>(m_nx) + static_cast<size_t>(x), m_min + (glm::vec2(x, z) + 0.5f) * kCell);
    };

    // Which boxes matter to which cell
    std::vector<std::pair<uint32_t, uint32_t>> touching;
    for (size_t i = 0; i < site.solids.size(); ++i) {
        const Solid& s = site.solids[i];
        each({s.center.x, s.center.z}, glm::length(glm::vec2(s.half.x, s.half.z)) + kRoomy, [&](size_t cell, glm::vec2 p) {
            if (gap(s, p) < kRoomy) touching.emplace_back(static_cast<uint32_t>(cell), static_cast<uint32_t>(i));
        });
    }
    std::ranges::sort(touching);
    std::vector<float> liking(cells, 1.0f);
    for (const glm::vec3& c : site.paths) each({c.x, c.y}, c.z, [&](size_t cell, glm::vec2 p) { if (glm::length(p - glm::vec2(c)) < c.z) liking[cell] = kLeastCost; });
    for (const glm::vec3& c : site.avoid) each({c.x, c.y}, c.z, [&](size_t cell, glm::vec2 p) { if (glm::length(p - glm::vec2(c)) < c.z) liking[cell] = -1.0f; });

    m_first.reserve(cells + 1);
    size_t next = 0;
    std::vector<float> levels;
    std::vector<size_t> firstTouching;
    for (size_t cell = 0; cell < cells; ++cell) {
        m_first.push_back(static_cast<uint32_t>(m_nodes.size()));
        const size_t begin = next;
        firstTouching.push_back(begin);
        while (next < touching.size() && touching[next].first == cell) ++next;
        const glm::vec2 p = m_min + (glm::vec2(cell % static_cast<size_t>(m_nx), cell / static_cast<size_t>(m_nx)) + 0.5f) * kCell;
        if (liking[cell] < 0.0f) continue;
        levels.assign(1, site.ground(p));
        for (size_t i = begin; i < next; ++i)
            if (const Solid& s = site.solids[touching[i].second]; gap(s, p) <= site.toes) levels.push_back(s.top());
        std::ranges::sort(levels, std::greater{});
        float last = 1e9f;
        for (const float y : levels) {
            if (y < kDry || last - y < 0.1f) continue;
            bool blocked = false, tight = false;
            for (size_t i = begin; i < next && !blocked; ++i) {
                const Solid& s = site.solids[touching[i].second];
                if (s.bottom() < y + 0.05f && s.top() > y + 0.02f && gap(s, p) <= 0.0f) blocked = true; // the floor inside a step: a way down that is none up
                if (s.bottom() > y + kHead || s.top() < y + 0.38f) continue;
                tight = true;
                blocked = blocked || gap(s, p) < (s.top() < y + site.knee ? 0.02f : site.radius);
            }
            if (blocked) continue;
            last = y;
            m_nodes.push_back({y, tight ? 1.7f : liking[cell], static_cast<int32_t>(cell), false, 0});
        }
    }
    m_first.push_back(static_cast<uint32_t>(m_nodes.size()));

    // Nobody gets onto a flight of stairs from the side: where the next cell is more than a step away, look for the treads between
    if (m_strict) {
        const auto climbs = [&](const Node& low, const Node& high) {
            const glm::vec3 from = position(low), to = position(high);
            const auto cell = static_cast<size_t>(low.cell);
            float y = low.height;
            for (int i = 1; i <= 10; ++i) {
                const glm::vec2 p = glm::mix(glm::vec2(from.x, from.z), glm::vec2(to.x, to.z), 0.1f * static_cast<float>(i));
                float up = y;
                for (size_t k = firstTouching[cell]; k < touching.size() && touching[k].first == cell; ++k)
                    if (const Solid& s = site.solids[touching[k].second]; gap(s, p) <= 0.0f && s.top() <= y + site.step) up = std::max(up, s.top());
                y = up;
            }
            return y > high.height - 0.05f;
        };
        for (uint32_t n = 0; n < m_nodes.size(); ++n)
            for (int k = 0; k < 8; ++k)
                if (const uint32_t to = beside(n, k); to != kNone && m_nodes[to].height > m_nodes[n].height + site.step && !climbs(m_nodes[n], m_nodes[to]))
                    m_nodes[n].shut |= static_cast<uint8_t>(1u << k), m_nodes[to].shut |= static_cast<uint8_t>(1u << ((k + 4) % 8));
    }

    // Flood from the middle
    std::vector<uint32_t> todo;
    for (Node& n : m_nodes) n.reached = true; // so that nodeNear() finds it
    const uint32_t start = nodeNear(site.centre, 6.0f);
    for (Node& n : m_nodes) n.reached = false;
    if (start != kNone) todo.push_back(start), m_nodes[start].reached = true;
    while (!todo.empty()) {
        const uint32_t n = todo.back();
        todo.pop_back();
        neighbours(n, [&](uint32_t to, float) {
            if (!m_nodes[to].reached) m_nodes[to].reached = true, todo.push_back(to);
        });
    }
}

int WalkMap::cellAt(glm::vec2 p) const {
    const glm::ivec2 c = glm::ivec2(glm::floor((p - m_min) / kCell));
    return c.x < 0 || c.y < 0 || c.x >= m_nx || c.y >= m_nz ? -1 : c.y * m_nx + c.x;
}

glm::vec3 WalkMap::position(const Node& n) const {
    const glm::vec2 p = m_min + (glm::vec2(n.cell % m_nx, n.cell / m_nx) + 0.5f) * kCell;
    return {p.x, n.height, p.y};
}

uint32_t WalkMap::nodeAt(glm::vec2 p, float height, float tolerance) const {
    const int cell = cellAt(p);
    if (cell < 0) return kNone;
    uint32_t best = kNone;
    for (uint32_t i = m_first[static_cast<size_t>(cell)]; i < m_first[static_cast<size_t>(cell) + 1]; ++i)
        if (const float d = std::abs(m_nodes[i].height - height); d < tolerance) tolerance = d, best = i;
    return best;
}

uint32_t WalkMap::nodeNear(glm::vec3 p, float reach) const {
    uint32_t best = kNone;
    float nearest = reach * reach;
    const int r = static_cast<int>(std::ceil(reach / kCell));
    for (int z = -r; z <= r; ++z)
        for (int x = -r; x <= r; ++x) {
            const uint32_t n = nodeAt(glm::vec2(p.x, p.z) + glm::vec2(x, z) * kCell, p.y, 0.7f);
            if (n == kNone || !m_nodes[n].reached) continue;
            const glm::vec3 d = position(m_nodes[n]) - p;
            if (const float l = d.x * d.x + d.z * d.z + 0.5f * std::abs(d.y); l < nearest) nearest = l, best = n;
        }
    return best;
}

std::optional<glm::vec3> WalkMap::nearest(glm::vec3 p, float reach) const {
    const uint32_t n = nodeNear(p, reach);
    return n == kNone ? std::nullopt : std::optional(position(m_nodes[n]));
}

uint32_t WalkMap::beside(uint32_t node, int direction) const {
    const Node& n = m_nodes[node];
    const glm::ivec2 d = kAround[static_cast<size_t>(direction)];
    const int x = n.cell % m_nx + d.x, z = n.cell / m_nx + d.y;
    if ((n.shut & (1u << direction)) || x < 0 || z < 0 || x >= m_nx || z >= m_nz) return kNone;
    const auto cell = static_cast<size_t>(z) * static_cast<size_t>(m_nx) + static_cast<size_t>(x);
    uint32_t best = kNone;
    float least = m_climb;
    for (uint32_t i = m_first[cell]; i < m_first[cell + 1]; ++i)
        if (const float h = std::abs(m_nodes[i].height - n.height); h < least) least = h, best = i;
    return best;
}

template <class F> void WalkMap::neighbours(uint32_t node, F&& visit) const {
    const uint32_t e = beside(node, 0), w = beside(node, 4), s = beside(node, 1), t = beside(node, 5);
    for (const uint32_t i : {e, w, s, t})
        if (i != kNone) visit(i, kCell);
    auto corner = [&](uint32_t a, uint32_t b, int direction) { // not across the corner of something
        if (a == kNone || b == kNone) return;
        if (const uint32_t i = beside(node, direction); i != kNone) visit(i, kCell * 1.4142f);
    };
    corner(e, s, 2);
    corner(e, t, 7);
    corner(w, s, 3);
    corner(w, t, 6);
}

bool WalkMap::straight(glm::vec3 a, glm::vec3 b, float cost) const {
    const glm::vec2 from{a.x, a.z}, to{b.x, b.z};
    const int steps = std::max(static_cast<int>(glm::length(to - from) / 0.1f), 1);
    float y = a.y;
    uint32_t last = kNone;
    for (int i = 0; i <= steps; ++i) {
        const uint32_t n = nodeAt(glm::mix(from, to, static_cast<float>(i) / static_cast<float>(steps)), y, m_climb);
        if (n == kNone || m_nodes[n].cost > cost + 0.01f) return false;
        if (last != kNone && m_nodes[last].shut) { // not over the side of the stairs
            const glm::ivec2 d{m_nodes[n].cell % m_nx - m_nodes[last].cell % m_nx, m_nodes[n].cell / m_nx - m_nodes[last].cell / m_nx};
            for (size_t k = 0; k < kAround.size(); ++k)
                if (kAround[k] == d && (m_nodes[last].shut & (1u << k))) return false;
        }
        y = m_nodes[n].height, last = n;
    }
    return std::abs(y - b.y) < m_climb;
}

std::vector<glm::vec3> WalkMap::route(glm::vec3 from, glm::vec3 to) const {
    const uint32_t start = nodeNear(from, 1.0f), goal = nodeNear(to, 1.0f);
    if (start == kNone || goal == kNone) return {};
    std::vector<float> best(m_nodes.size(), 1e9f);
    std::vector<uint32_t> before(m_nodes.size(), kNone);
    const glm::vec3 end = position(m_nodes[goal]);
    auto ahead = [&](uint32_t n) { return kLeastCost * glm::length(position(m_nodes[n]) - end); };
    std::priority_queue<std::pair<float, uint32_t>, std::vector<std::pair<float, uint32_t>>, std::greater<>> open;
    best[start] = 0.0f;
    open.emplace(ahead(start), start);
    while (!open.empty()) {
        const auto [estimate, n] = open.top();
        open.pop();
        if (n == goal) break;
        if (estimate > best[n] + ahead(n) + 1e-3f) continue;
        neighbours(n, [&](uint32_t next, float length) {
            const float g = best[n] + length * 0.5f * (m_nodes[n].cost + m_nodes[next].cost);
            if (g >= best[next]) return;
            best[next] = g;
            before[next] = n;
            open.emplace(g + ahead(next), next);
        });
    }
    if (best[goal] > 1e8f) return {};
    std::vector<uint32_t> nodes;
    for (uint32_t n = goal; n != kNone; n = before[n]) nodes.push_back(n);
    std::ranges::reverse(nodes);

    // Cut the corners of the grid where that is no worse, but don't leave the paths for it
    std::vector<glm::vec3> corners{position(m_nodes[nodes.front()])};
    for (size_t i = 0; i + 1 < nodes.size();) {
        size_t next = i + 1;
        float cost = m_nodes[nodes[i]].cost;
        for (size_t k = i + 1; k < std::min(i + 14, nodes.size()); ++k) {
            cost = std::max(cost, m_nodes[nodes[k]].cost);
            if (straight(position(m_nodes[nodes[i]]), position(m_nodes[nodes[k]]), cost)) next = k;
        }
        corners.push_back(position(m_nodes[nodes[next]]));
        i = next;
    }
    std::vector<glm::vec3> way{corners.front()};
    for (size_t i = 0; i + 1 < corners.size(); ++i) {
        const int pieces = std::max(static_cast<int>(std::lround(glm::length(corners[i + 1] - corners[i]) / kStride)), 1);
        for (int k = 1; k <= pieces; ++k) {
            glm::vec3 p = glm::mix(corners[i], corners[i + 1], static_cast<float>(k) / static_cast<float>(pieces));
            if (const uint32_t n = nodeAt({p.x, p.z}, p.y, 0.6f); n != kNone) p.y = m_nodes[n].height;
            way.push_back(p);
        }
    }
    // People walk in curves, and up steps without a jerk
    for (int round = 0; round < 3; ++round)
        for (size_t i = 1; i + 1 < way.size(); ++i) {
            if (m_strict && std::max(std::abs(way[i - 1].y - way[i].y), std::abs(way[i + 1].y - way[i].y)) > 0.1f) continue; // on narrow stairs the corner is the stairs' own
            const glm::vec3 p = 0.25f * (way[i - 1] + 2.0f * way[i] + way[i + 1]);
            if (nodeAt({p.x, p.z}, p.y, 0.6f) != kNone) way[i] = p;
        }
    return way;
}

} // namespace ocean
