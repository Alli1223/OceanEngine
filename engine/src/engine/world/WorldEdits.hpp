#pragma once

#include "engine/core/NonCopyable.hpp"
#include "engine/world/Props.hpp"

#include <glm/vec2.hpp>

#include <array>
#include <atomic>
#include <chrono>
#include <compare>
#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

// What people have done to the generated world: land dug away or heaped up, trees felled, and
// what has been built. Every WorldGenerator has one of these, and everything that is made from
// the world (terrain, planting, collision, harbours) looks at it, so none of them needs to know
// who changed something or why. homestead/ fills it, on the server and on every client alike.
//
// Safe from any thread. Whoever keeps something made from the world asks changes() what to make anew.
namespace ocean {

struct IslandLayout;

// Maps of the shore take a while to work out: they wait until nobody has dug for this long.
inline constexpr std::chrono::milliseconds kDigPause{900};

// A tree or a rock that is gone for now
struct Felled {
    glm::vec2 at{0.0f};
    PropKind kind{};
    float scale = 1.0f, yaw = 0.0f;
    uint32_t key() const { return keyAt(at); }
    static uint32_t keyAt(glm::vec2 p); // of the thing growing there
    bool operator==(const Felled&) const = default;
};
using FelledMap = std::unordered_map<uint32_t, Felled>;

class WorldEdits : NonMovable {
public:
    // --- Land: metres on top of what was generated, on a grid of its own, smooth in between
    static constexpr float kSpacing = 2.0f;
    static constexpr int kTileSize = 16; // grid points along the side of a tile
    static constexpr float kStep = 0.01f; // metres one unit stands for
    struct TileKey {
        int16_t x = 0, z = 0;
        auto operator<=>(const TileKey&) const = default;
    };
    using Tile = std::array<int16_t, static_cast<size_t>(kTileSize) * kTileSize>;

    WorldEdits();
    ~WorldEdits();

    bool landTouched() const { return m_landTouched.load(std::memory_order_relaxed); }
    float lift(glm::vec2 p) const; // cheap where nothing was touched
    int point(int x, int z) const; // of the grid, in units of kStep
    void setPoints(const std::vector<std::array<int, 3>>& points); // x, z, units
    void setTile(TileKey key, const Tile& tile);
    Tile tile(TileKey key) const;
    std::vector<TileKey> tiles() const; // that were ever touched
    static TileKey tileOf(int x, int z);

    // --- Trees and rocks
    std::shared_ptr<const FelledMap> felled() const;
    void setFelled(const std::vector<Felled>& all);

    // --- Buildings: more of the same that layoutIsland() makes, for one island
    void setBuilt(uint64_t island, glm::vec2 centre, float reach, std::shared_ptr<const IslandLayout> built); // null: nothing any more
    std::shared_ptr<const IslandLayout> built(uint64_t island) const;

    // --- What has changed
    struct Change {
        glm::vec2 min{0.0f}, max{0.0f};
        bool land = false; // the ground itself, not only what stands on it
        bool touches(glm::vec2 lo, glm::vec2 hi) const { return lo.x <= max.x && lo.y <= max.y && hi.x >= min.x && hi.y >= min.y; }
    };
    uint64_t serial() const { return m_serial.load(std::memory_order_acquire); }
    // Adds everything after `seen`, which moves on.
    std::vector<Change> changes(uint64_t& seen) const;

private:
    struct Node {
        TileKey key;
        std::array<std::atomic<int16_t>, static_cast<size_t>(kTileSize) * kTileSize> points{};
        Node* next = nullptr;
    };
    static constexpr size_t kBuckets = 1024;
    const Node* find(TileKey key) const;
    Node& make(TileKey key); // with the mutex held
    void note(glm::vec2 min, glm::vec2 max, bool land); // likewise

    std::array<std::atomic<Node*>, kBuckets> m_buckets{}; // nodes stay until the end, so readers need no lock
    std::atomic<bool> m_landTouched{false};
    mutable std::mutex m_mutex;
    std::shared_ptr<const FelledMap> m_felled;
    std::unordered_map<uint64_t, std::shared_ptr<const IslandLayout>> m_built;
    std::vector<std::pair<uint64_t, Change>> m_changes;
    std::atomic<uint64_t> m_serial{0};
};

} // namespace ocean
