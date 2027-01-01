#include "engine/world/WorldEdits.hpp"

#include "engine/core/Hash.hpp"
#include "engine/world/Scatter.hpp"

#include <glm/common.hpp>

#include <algorithm>
#include <unordered_set>
#include <bit>
#include <cmath>

namespace ocean {

namespace {
constexpr int kLimit = 6000; // units: 60 m
int tileIndex(int grid) { return grid >= 0 ? grid / WorldEdits::kTileSize : -((WorldEdits::kTileSize - 1 - grid) / WorldEdits::kTileSize); }
size_t bucketOf(WorldEdits::TileKey k) { return hash2i(k.x, k.z, 0x7e88au) & 1023u; }
} // namespace

uint32_t Felled::keyAt(glm::vec2 p) { return hash2i(static_cast<int32_t>(std::lround(p.x * 4.0f)), static_cast<int32_t>(std::lround(p.y * 4.0f)), 0xfe11u); }

WorldEdits::WorldEdits() : m_felled(std::make_shared<const FelledMap>()) {}
WorldEdits::~WorldEdits() {
    for (auto& bucket : m_buckets)
        for (Node* n = bucket.load(); n;) {
            Node* next = n->next;
            delete n;
            n = next;
        }
}

WorldEdits::TileKey WorldEdits::tileOf(int x, int z) { return {static_cast<int16_t>(tileIndex(x)), static_cast<int16_t>(tileIndex(z))}; }

const WorldEdits::Node* WorldEdits::find(TileKey key) const {
    for (const Node* n = m_buckets[bucketOf(key)].load(std::memory_order_acquire); n; n = n->next)
        if (n->key == key) return n;
    return nullptr;
}

WorldEdits::Node& WorldEdits::make(TileKey key) {
    if (const Node* there = find(key)) return *const_cast<Node*>(there); // NOLINT: ours, and we have the mutex
    Node* fresh = new Node; // NOLINT: see the destructor
    fresh->key = key;
    auto& bucket = m_buckets[bucketOf(key)];
    fresh->next = bucket.load(std::memory_order_relaxed);
    bucket.store(fresh, std::memory_order_release);
    m_landTouched.store(true, std::memory_order_relaxed);
    return *fresh;
}

int WorldEdits::point(int x, int z) const {
    const TileKey key = tileOf(x, z);
    const Node* n = find(key);
    return n ? n->points[static_cast<size_t>(z - key.z * kTileSize) * kTileSize + static_cast<size_t>(x - key.x * kTileSize)].load(std::memory_order_relaxed) : 0;
}

float WorldEdits::lift(glm::vec2 p) const {
    if (!landTouched()) return 0.0f;
    const glm::vec2 g = p / kSpacing, base = glm::floor(g), t = g - base;
    if (std::max(std::abs(base.x), std::abs(base.y)) > 500'000.0f) return 0.0f;
    const int x0 = static_cast<int>(base.x) - 1, z0 = static_cast<int>(base.y) - 1;
    // At most four tiles have a part in it, nearly always one
    const TileKey first = tileOf(x0, z0), last = tileOf(x0 + 3, z0 + 3);
    const Node* around[2][2] = {{find(first), nullptr}, {nullptr, nullptr}};
    if (last.x != first.x) around[0][1] = find({last.x, first.z});
    if (last.z != first.z) around[1][0] = find({first.x, last.z});
    if (last.x != first.x && last.z != first.z) around[1][1] = find(last);
    if (!around[0][0] && !around[0][1] && !around[1][0] && !around[1][1]) return 0.0f;
    const auto weights = [](float f, float* w) { // cubic B-spline: no creases anywhere
        const float f2 = f * f, f3 = f2 * f;
        w[0] = (1.0f - 3.0f * f + 3.0f * f2 - f3) / 6.0f;
        w[1] = (4.0f - 6.0f * f2 + 3.0f * f3) / 6.0f;
        w[2] = (1.0f + 3.0f * f + 3.0f * f2 - 3.0f * f3) / 6.0f;
        w[3] = f3 / 6.0f;
    };
    float wx[4], wz[4];
    weights(t.x, wx), weights(t.y, wz);
    float sum = 0.0f;
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 4; ++i) {
            const int x = x0 + i, z = z0 + j;
            const bool right = tileIndex(x) != first.x, below = tileIndex(z) != first.z;
            const Node* n = around[below ? 1 : 0][right ? 1 : 0];
            if (!n) continue;
            sum += wx[i] * wz[j] * static_cast<float>(n->points[static_cast<size_t>(z - n->key.z * kTileSize) * kTileSize + static_cast<size_t>(x - n->key.x * kTileSize)].load(std::memory_order_relaxed));
        }
    return sum * kStep;
}

void WorldEdits::setPoints(const std::vector<std::array<int, 3>>& points) {
    if (points.empty()) return;
    std::scoped_lock lock(m_mutex);
    glm::ivec2 lo{1 << 30}, hi{-(1 << 30)};
    for (const auto& [x, z, units] : points) {
        Node& n = make(tileOf(x, z));
        n.points[static_cast<size_t>(z - n.key.z * kTileSize) * kTileSize + static_cast<size_t>(x - n.key.x * kTileSize)].store(static_cast<int16_t>(std::clamp(units, -kLimit, kLimit)), std::memory_order_relaxed);
        lo = glm::min(lo, glm::ivec2(x, z)), hi = glm::max(hi, glm::ivec2(x, z));
    }
    note(glm::vec2(lo - 2) * kSpacing, glm::vec2(hi + 2) * kSpacing, true);
}

void WorldEdits::setTile(TileKey key, const Tile& tile) {
    std::scoped_lock lock(m_mutex);
    Node& n = make(key);
    bool same = true;
    for (size_t i = 0; i < tile.size(); ++i) same &= n.points[i].exchange(static_cast<int16_t>(std::clamp<int>(tile[i], -kLimit, kLimit)), std::memory_order_relaxed) == tile[i];
    const glm::vec2 corner = glm::vec2(key.x, key.z) * (kSpacing * kTileSize);
    if (!same) note(corner - 2.0f * kSpacing, corner + kSpacing * (kTileSize + 1.0f), true);
}

WorldEdits::Tile WorldEdits::tile(TileKey key) const {
    Tile t{};
    if (const Node* n = find(key))
        for (size_t i = 0; i < t.size(); ++i) t[i] = n->points[i].load(std::memory_order_relaxed);
    return t;
}

std::vector<WorldEdits::TileKey> WorldEdits::tiles() const {
    std::vector<TileKey> all;
    if (!landTouched()) return all;
    for (const auto& bucket : m_buckets)
        for (const Node* n = bucket.load(std::memory_order_acquire); n; n = n->next) all.push_back(n->key);
    std::ranges::sort(all);
    return all;
}

std::shared_ptr<const FelledMap> WorldEdits::felled() const {
    std::scoped_lock lock(m_mutex);
    return m_felled;
}

void WorldEdits::setFelled(const std::vector<Felled>& all) {
    auto map = std::make_shared<FelledMap>();
    for (const Felled& f : all) map->emplace(f.key(), f);
    std::scoped_lock lock(m_mutex);
    const auto differ = [&](const FelledMap& a, const FelledMap& b) {
        for (const auto& [key, f] : a)
            if (!b.contains(key)) note(f.at - 1.0f, f.at + 1.0f, false);
    };
    differ(*map, *m_felled), differ(*m_felled, *map);
    m_felled = std::move(map);
}

void WorldEdits::setBuilt(uint64_t island, glm::vec2 centre, float reach, std::shared_ptr<const IslandLayout> built) {
    std::scoped_lock lock(m_mutex);
    auto& there = m_built[island];
    // Only where something is different
    glm::vec2 lo{1e9f}, hi{-1e9f};
    const auto spot = [&](glm::vec2 p, float r) { lo = glm::min(lo, p - r), hi = glm::max(hi, p + r); };
    const auto mark = [](const PlacedProp& p) {
        uint32_t h = static_cast<uint32_t>(p.kind);
        for (const glm::vec4& v : {p.instance.positionScale, p.instance.params, glm::vec4(p.instance.rotation.x, p.instance.rotation.y, p.instance.rotation.z, p.instance.rotation.w)})
            for (int i = 0; i < 4; ++i) h = hashCombine(h, std::bit_cast<uint32_t>(v[i]));
        return h;
    };
    const auto differ = [&](const IslandLayout* a, const IslandLayout* b) {
        if (!a) return;
        std::unordered_set<uint32_t> known;
        if (b)
            for (const PlacedProp& p : b->props) known.insert(mark(p));
        for (const PlacedProp& p : a->props)
            if (!known.contains(mark(p))) spot({p.instance.positionScale.x, p.instance.positionScale.z}, 2.0f);
        for (const glm::vec3& c : a->clearings)
            if (!b || std::ranges::find(b->clearings, c) == b->clearings.end()) spot({c.x, c.y}, c.z + 4.0f);
        const auto same = [](const IslandLayout::Furnished& f, const IslandLayout::Furnished& g) { return f.id == g.id && f.look == g.look && f.piece.at == g.piece.at && f.piece.yaw == g.piece.yaw; };
        for (const IslandLayout::Furnished& f : a->furniture)
            if (!b || std::ranges::none_of(b->furniture, [&](const auto& g) { return same(f, g); })) spot({f.piece.at.x, f.piece.at.z}, 2.0f);
    };
    differ(there.get(), built.get()), differ(built.get(), there.get());
    if (lo.x > hi.x && there && built) lo = hi = centre; // e.g. only a berth
    else if (lo.x > hi.x) lo = centre - reach, hi = centre + reach;
    if (!built) m_built.erase(island);
    else there = std::move(built);
    note(lo, hi, false);
}

std::shared_ptr<const IslandLayout> WorldEdits::built(uint64_t island) const {
    std::scoped_lock lock(m_mutex);
    const auto it = m_built.find(island);
    return it != m_built.end() ? it->second : nullptr;
}

void WorldEdits::note(glm::vec2 min, glm::vec2 max, bool land) {
    constexpr size_t kKept = 512;
    if (m_changes.size() >= kKept) { // whoever is that far behind hears of them all at once
        const size_t half = kKept / 2;
        Change all = m_changes.front().second;
        for (size_t i = 1; i < half; ++i) all.min = glm::min(all.min, m_changes[i].second.min), all.max = glm::max(all.max, m_changes[i].second.max), all.land |= m_changes[i].second.land;
        m_changes[half - 1].second = all;
        m_changes.erase(m_changes.begin(), m_changes.begin() + half - 1);
    }
    const uint64_t next = m_serial.load(std::memory_order_relaxed) + 1;
    m_changes.push_back({next, {min, max, land}});
    m_serial.store(next, std::memory_order_release);
}

std::vector<WorldEdits::Change> WorldEdits::changes(uint64_t& seen) const {
    std::vector<Change> out;
    if (serial() == seen) return out;
    std::scoped_lock lock(m_mutex);
    for (const auto& [n, change] : m_changes)
        if (n > seen) out.push_back(change);
    seen = m_serial.load(std::memory_order_relaxed);
    return out;
}

} // namespace ocean
