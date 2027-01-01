#include "engine/homestead/Homestead.hpp"

#include "engine/homestead/Office.hpp"
#include "engine/world/HousePlan.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace ocean {

namespace {

constexpr float kShipDeep = -4.8f; // as in Village.cpp
constexpr int kBerthSections = 6;  // beside a pier, for a ship
constexpr float kSteepest = 4.5f;  // metres from the lowest to the highest corner of something that wants level ground

glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
glm::vec2 facing(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
glm::vec2 turned(glm::vec2 p, float yaw) { return {std::cos(yaw) * p.x + std::sin(yaw) * p.y, -std::sin(yaw) * p.x + std::cos(yaw) * p.y}; }
glm::vec2 middle(const Buildable& b, const Site& s) { return flat(s.position) + facing(s.yaw) * b.ahead; }
float smooth(float t) { return t = std::clamp(t, 0.0f, 1.0f), t * t * (3.0f - 2.0f * t); }

// Things one walks over may lie under others
bool flatThing(const Buildable& b) { return b.group == BuildGroup::Paths && b.height < 0.3f; }

template <class F> void corners(const Buildable& b, const Site& s, float margin, F&& f) {
    const glm::vec2 m = middle(b, s);
    for (const float x : {-1.0f, 0.0f, 1.0f})
        for (const float z : {-1.0f, 0.0f, 1.0f}) f(m + turned({x * (b.half.x + margin), z * (b.half.y + margin)}, s.yaw));
}

// --- The harbour that follows from the pier sections

struct Section {
    glm::vec2 at, way;
    bool done = false;
};
void harbour(LayoutContext& ctx, std::vector<Section> sections, const Homestead& h) {
    const auto find = [&](glm::vec2 p, glm::vec2 way) {
        return std::ranges::find_if(sections, [&](const Section& s) { return !s.done && glm::length(s.at - p) < 0.35f && std::abs(glm::dot(s.way, way)) > 0.99f; });
    };
    const std::vector<Section> all = sections;
    for (size_t k = 0; k < sections.size(); ++k) {
        if (sections[k].done) continue;
        glm::vec2 way = sections[k].way, last = sections[k].at, first = last;
        sections[k].done = true;
        int count = 1;
        for (auto n = find(last + way * kPierSection, way); n != sections.end(); n = find(last + way * kPierSection, way)) n->done = true, last = n->at, ++count;
        for (auto n = find(first - way * kPierSection, way); n != sections.end(); n = find(first - way * kPierSection, way)) n->done = true, first = n->at, ++count;
        if (ctx.height(first - way * kPierSection) < ctx.height(last + way * kPierSection)) std::swap(first, last), way = -way; // out to sea
        const glm::vec2 root = first - way * (0.5f * kPierSection), across{-way.y, way.x};
        const float length = kPierSection * static_cast<float>(count);
        ctx.layout.piers.push_back({{root.x, kPierDeck, root.y}, way, length, kPierHalf});
        const auto on = [&](float s, float side) { return root + way * (kPierSection * s) + across * side; };
        const auto joined = [&](glm::vec2 p, float margin) { // does another pier stand there, or a quay?
            return std::ranges::any_of(h.pieces, [&](const Built& o) { return o.spec().quay && away(o.spec(), o.site(), p) < margin; }) || std::ranges::any_of(all, [&](const Section& o) {
                const glm::vec2 d = p - o.at;
                return std::abs(glm::dot(d, o.way)) < 0.5f * kPierSection + margin && std::abs(glm::dot(d, glm::vec2(-o.way.y, o.way.x))) < kPierHalf + margin;
            });
        };
        // Up from the beach, unless it is nearly as high there. All the way from wherever it began before piers were made higher
        if (const float ground = ctx.height(root - way * 0.4f); ground < kPierDeck - 0.35f && ground > -0.3f && !joined(root - way * 0.5f, 0.0f)) ctx.place(PropKind::PierSteps, {root.x, kPierDeck, root.y}, std::atan2(way.x, way.y));
        for (const float side : {1.0f, -1.0f}) {
            // Bollards on both edges where there is water, a ladder now and then
            for (int i = 0; i < count; ++i) {
                const glm::vec2 post = on(static_cast<float>(i) + 0.5f, side * (kPierHalf - 0.23f)), beside = on(static_cast<float>(i) + 0.5f, side * (kPierHalf + 0.6f));
                if (ctx.height(beside) > -1.0f || joined(beside, 0.0f)) continue;
                ctx.place(PropKind::Bollard, {post.x, kPierDeck, post.y}, std::atan2(way.x, way.y));
                const glm::vec2 rung = on(static_cast<float>(i) + 0.12f, side * kPierHalf);
                if (i % 4 == 3 || (count < 4 && i == count - 1)) ctx.place(PropKind::PierLadder, {rung.x, kPierDeck, rung.y}, std::atan2(across.x * side, across.y * side));
            }
            // Places for ships, from the far end inwards
            const auto free = [&](int i) {
                for (const float off : {1.5f, 5.0f, 10.0f})
                    if (const glm::vec2 p = on(static_cast<float>(i) + 0.5f, side * (kPierHalf + off)); ctx.height(p) > kShipDeep || joined(p, 1.0f)) return false;
                return true;
            };
            for (int end = count; end >= kBerthSections;) {
                int deep = 0;
                while (deep < kBerthSections && free(end - 1 - deep)) ++deep;
                if (deep < kBerthSections) {
                    end -= deep + 1;
                    continue;
                }
                const glm::vec2 edge = on(static_cast<float>(end) - 0.5f * kBerthSections, side * kPierHalf);
                ctx.layout.berths.push_back({{edge.x, kPierDeck, edge.y}, across * side, way, kPierSection * (static_cast<float>(count - end) + 0.5f * kBerthSections)});
                end -= kBerthSections + 3;
            }
        }
    }
    if (ctx.layout.berths.empty()) return;
    // The way out to sea is that of the longest pier with a berth
    ctx.layout.berth = ctx.layout.berths.front();
}

// Bollards along every edge of a quay where there is water, and here and there a ladder
void quaysides(LayoutContext& ctx, const Homestead& h) {
    for (const Built& p : h.pieces) {
        if (!p.spec().quay || p.spec().step <= 0.0f) continue; // no use on stairs
        for (int side = 0; side < 4; ++side) {
            const float yaw = p.yaw + 0.5f * glm::pi<float>() * static_cast<float>(side);
            const glm::vec2 out = facing(yaw), along{out.y, -out.x}, at = flat(p.position), beyond = at + out * 2.6f;
            if (ctx.height(beyond) > -1.0f || std::ranges::any_of(h.pieces, [&](const Built& o) { return o.id != p.id && o.spec().footing == Footing::Deck && away(o.spec(), o.site(), beyond) < 0.0f; })) continue;
            const glm::vec2 post = at + out * 1.72f, rung = at + out * 2.0f + along * 1.3f;
            ctx.place(PropKind::Bollard, {post.x, kPierDeck, post.y}, yaw);
            if ((p.id + side) % 3 == 0) ctx.place(PropKind::PierLadder, {rung.x, kPierDeck, rung.y}, yaw);
        }
    }
}

} // namespace

// --- State

const StockLine* Homestead::line(uint8_t type) const {
    const auto it = std::ranges::find(stock, type, &StockLine::type);
    return it == stock.end() ? nullptr : &*it;
}
const Built* Homestead::find(uint16_t id) const {
    const auto it = std::ranges::find(pieces, id, &Built::id);
    return it == pieces.end() ? nullptr : &*it;
}
const Built* Homestead::first(std::string_view buildable) const {
    const uint16_t kind = buildableIndex(buildable);
    const auto it = std::ranges::find(pieces, kind, &Built::kind);
    return it == pieces.end() ? nullptr : &*it;
}
const Homestead* homesteadAt(std::span<const Homestead> all, int cellX, int cellZ) {
    const auto it = std::ranges::find_if(all, [&](const Homestead& h) { return h.cellX == cellX && h.cellZ == cellZ; });
    return it == all.end() ? nullptr : &*it;
}
const Homestead* homesteadNear(std::span<const Homestead> all, const WorldGenerator& world, glm::vec2 p) {
    if (all.empty()) return nullptr;
    const auto island = world.nearestIsland(p, 140.0f);
    return island ? homesteadAt(all, island->cellX, island->cellZ) : nullptr;
}
void addStock(Homestead& h, uint8_t type, int count) {
    auto it = std::ranges::lower_bound(h.stock, type, {}, &StockLine::type);
    if (it == h.stock.end() || it->type != type) {
        if (count <= 0) return;
        it = h.stock.insert(it, {.type = type});
    }
    it->count = static_cast<uint16_t>(std::clamp(static_cast<int>(it->count) + count, 0, static_cast<int>(kMostInYard)));
    if (it->count == 0 && it->rule == StockRule::Keep) h.stock.erase(it);
}

// --- Claiming

bool claimable(const WorldGenerator&, const Island& island) { return !island.village && std::abs(island.cellX) < 30000 && std::abs(island.cellZ) < 30000; }
uint32_t claimPrice(const Island& island) { return 5u * static_cast<uint32_t>(std::lround((60.0f + 0.45f * island.radius) / 5.0f)); }

std::vector<Built> firstPieces(glm::vec2 at, float yaw) {
    std::vector<Built> all;
    const auto put = [&](std::string_view id, glm::vec2 local) {
        const glm::vec2 p = at + turned(local, yaw);
        all.push_back({static_cast<uint16_t>(all.size() + 1), buildableIndex(id), {p.x, 0.0f, p.y}, yaw});
    };
    put("house:land office", {0.0f, 0.0f});
    put("stockyard", {8.6f, 0.4f});
    put("stock-board", {4.1f, 2.9f});
    return all;
}
std::vector<StockLine> firstStock() { // enough for a first cabin, or half a pier
    std::vector<StockLine> stock;
    for (const auto& [id, count] : {std::pair("timber", 8), std::pair("stone", 3)}) stock.push_back({.type = itemType(id), .count = static_cast<uint16_t>(count)});
    std::ranges::sort(stock, {}, &StockLine::type);
    return stock;
}

// --- Building

float away(const Buildable& b, const Site& s, glm::vec2 p) {
    const glm::vec2 q = glm::abs(turned(p - middle(b, s), -s.yaw)) - b.half;
    return glm::length(glm::max(q, 0.0f)) + std::min(std::max(q.x, q.y), 0.0f);
}
const char* obstacleText(Obstacle o) {
    constexpr std::array<const char*, static_cast<size_t>(Obstacle::Count)> kTexts{"", "Too far from the island", "Something is in the way", "The ground is too steep", "It would stand in the water", "Start it on the beach, or at the end of another section",
                                                                                   "The water is too deep for piles", "The island is full", "Not enough material in the yard", "Not enough gold", "This stays where it is", "A ship lies there", "The town is not large enough for that yet"};
    return kTexts[std::min(static_cast<size_t>(o), kTexts.size() - 1)];
}
glm::vec3 footprint(const Buildable& b, const Site& s) { return {middle(b, s), glm::length(b.half)}; }

bool overlap(const Buildable& a, const Site& s, const Buildable& b, const Site& t, float margin) {
    const glm::vec2 m = middle(a, s), n = middle(b, t), d = n - m;
    if (glm::length(d) > glm::length(a.half) + glm::length(b.half) + margin) return false;
    const auto apart = [&](glm::vec2 axis) {
        const auto reach = [&](const Buildable& o, float yaw) {
            const glm::vec2 z = facing(yaw), x{z.y, -z.x};
            return std::abs(glm::dot(x, axis)) * o.half.x + std::abs(glm::dot(z, axis)) * o.half.y;
        };
        return std::abs(glm::dot(d, axis)) >= reach(a, s.yaw) + reach(b, t.yaw) + margin;
    };
    for (const float yaw : {s.yaw, t.yaw}) {
        const glm::vec2 z = facing(yaw);
        if (apart(z) || apart({z.y, -z.x})) return false;
    }
    return true;
}

Site settled(const Homestead& h, const WorldGenerator& world, const Buildable& b, Site s, float floor) {
    switch (b.footing) {
    case Footing::Deck: { // on to the nearest end or side of another section
        float nearest = 4.5f;
        const glm::vec2 want = flat(s.position);
        Site best = s;
        for (const Built& p : h.pieces) {
            if (p.spec().footing != Footing::Deck) continue;
            const glm::vec2 z = facing(p.yaw), x{z.y, -z.x}, at = flat(p.position);
            const auto offer = [&](glm::vec2 q, float yaw) {
                const float d = glm::length(q - want);
                if (d >= nearest || std::ranges::any_of(h.pieces, [&](const Built& o) { return o.spec().footing == Footing::Deck && glm::length(flat(o.position) - q) < 0.4f; })) return;
                nearest = d, best = {{q.x, 0.0f, q.y}, yaw};
            };
            for (const float side : {1.0f, -1.0f}) {
                offer(at + z * (side * (p.spec().half.y + b.half.y)), p.yaw);
                offer(at + x * (side * (p.spec().half.x + b.half.y)) + z * (p.spec().half.y - b.half.x), p.yaw + 0.5f * glm::pi<float>());
                if (p.spec().quay || b.quay) offer(at + x * (side * (p.spec().half.x + b.half.y)), p.yaw + 0.5f * glm::pi<float>()); // in the middle of it
            }
        }
        best.position.y = kPierDeck;
        if (b.quay && best.yaw != s.yaw) best.yaw += 0.5f * glm::pi<float>() * std::round(std::remainder(s.yaw - best.yaw, glm::two_pi<float>()) / (0.5f * glm::pi<float>())); // square: as they have turned it
        return best;
    }
    case Footing::Floor: s.position.y = floor; return s;
    case Footing::Level: {
        if (b.joins) { // on to the nearest side of another
            float nearest = 1.7f;
            std::optional<Site> best;
            for (const Built& p : h.pieces) {
                if (&p.spec() != &b) continue;
                const glm::vec2 z = facing(p.yaw), x{z.y, -z.x}, at = flat(p.position);
                for (const glm::vec2 q : {at + z * (2.0f * b.half.y), at - z * (2.0f * b.half.y), at + x * (2.0f * b.half.x), at - x * (2.0f * b.half.x)}) {
                    if (const float d = glm::length(q - flat(s.position)); d < nearest && std::ranges::none_of(h.pieces, [&](const Built& o) { return &o.spec() == &b && glm::length(flat(o.position) - q) < 0.4f; }))
                        nearest = d, best = Site{{q.x, p.position.y, q.y}, p.yaw};
                }
            }
            if (best) return *best;
        }
        s.position.y = levelFor(world, b, s);
        return s;
    }
    case Footing::Ground:
        if (b.path) { // its nearer end on to that of another
            float nearest = 0.6f;
            glm::vec2 by{0.0f};
            for (const Built& p : h.pieces) {
                if (!p.spec().path) continue;
                for (const float mine : {-1.0f, 1.0f})
                    for (const float theirs : {-1.0f, 1.0f}) {
                        const glm::vec2 d = flat(p.position) + facing(p.yaw) * (theirs * p.spec().half.y) - flat(s.position) - facing(s.yaw) * (mine * b.half.y);
                        if (glm::length(d) < nearest) nearest = glm::length(d), by = d;
                    }
            }
            s.position += glm::vec3(by.x, 0.0f, by.y);
        }
        s.position.y = world.height(flat(s.position));
        return s;
    }
    return s;
}

bool mayBuild(const Homestead& h, glm::vec3 feet) {
    if (h.pieces.empty()) return false;
    if (glm::length(flat(feet) - flat(planTable(h.pieces.front()))) < kOfficeReach) return true;
    return std::ranges::any_of(h.pieces, [&](const Built& p) { return p.spec().house && p.spec().house->use == HouseUse::Home && std::abs(feet.y - p.position.y) < 12.0f && away(p.spec(), p.site(), flat(feet)) < 2.5f; });
}
bool standsOn(const Built& o, const Built& under) {
    const Buildable& b = under.spec();
    if (o.spec().footing != Footing::Floor || (!b.house && b.footing != Footing::Deck)) return false;
    return o.position.y > under.position.y - 0.1f + (b.house ? 0.5f * b.house->floor : 0.0f) && away(b, under.site(), flat(o.position)) < 0.0f;
}
float floorAt(const Homestead& h, const WorldGenerator& world, glm::vec2 p) {
    float y = world.height(p);
    for (const Built& o : h.pieces)
        if (away(o.spec(), o.site(), p) < 0.0f && (o.spec().house || o.spec().footing == Footing::Deck)) y = std::max(y, o.position.y + (o.spec().house ? o.spec().house->floor : 0.0f));
    return y;
}

Obstacle roomFor(const Homestead& h, const WorldGenerator& world, const Island& island, const Buildable& b, const Site& s, uint16_t ignore) {
    if (h.pieces.size() >= kMaxPieces && !ignore) return Obstacle::TooMany;
    const glm::vec2 at = flat(s.position);
    if (glm::length(at - island.center) > 1.5f * island.radius + 60.0f) return Obstacle::NotHere;
    if (const auto near = world.nearestIsland(at, 200.0f); !near || near->id() != island.id()) return Obstacle::NotHere;
    const bool floor = b.footing == Footing::Floor;
    for (const Built& p : h.pieces) {
        if (p.id == ignore) continue;
        const Buildable& o = p.spec();
        if (flatThing(b) != flatThing(o) && !(b.footing == Footing::Level || o.footing == Footing::Level)) continue;
        if (flatThing(b) && flatThing(o)) { // they may cross, but not lie on top of each other
            if (glm::length(at - flat(p.position)) < 0.8f) return Obstacle::Occupied;
            continue;
        }
        if (o.footing == Footing::Deck && b.footing != Footing::Deck) { // on a pier there is room for things, but no pier goes through a house
            if (floor || (b.footing == Footing::Ground && s.position.y < -1.0f)) continue;
        }
        if (floor && o.house) { // in it, or against its wall
            if (s.position.y > p.position.y + 0.15f) {
                const glm::vec2 in = turned(at - flat(p.position), -p.yaw);
                if (b.furniture() && glm::max(glm::abs(in) - o.house->half, 0.0f) == glm::vec2(0.0f) && runsInto(*o.house, {in.x, s.position.y - p.position.y, in.y}, s.yaw - p.yaw, furnitureSize(kPieces[static_cast<size_t>(b.piece)].kind))) return Obstacle::Occupied;
                continue;
            }
        }
        if ((floor || o.footing == Footing::Floor) && std::abs(s.position.y - p.position.y) > 1.6f) continue; // on another storey
        if (o.footing == Footing::Floor && b.footing == Footing::Deck) continue;
        if (o.furniture() && o.half.x > 0.0f && furnitureSize(kPieces[static_cast<size_t>(o.piece)].kind).y <= 0.0f) continue; // a rug
        if (b.furniture() && furnitureSize(kPieces[static_cast<size_t>(b.piece)].kind).y <= 0.0f && floor) continue;
        if (overlap(b, s, o, p.site(), -0.06f)) return Obstacle::Occupied;
    }
    float low = 1e9f, high = -1e9f;
    corners(b, s, 0.0f, [&](glm::vec2 p) { const float y = world.height(p); low = std::min(low, y), high = std::max(high, y); });
    switch (b.footing) {
    case Footing::Level:
        if (low < 0.15f) return Obstacle::UnderWater;
        return high - low > kSteepest ? Obstacle::TooSteep : Obstacle::None;
    case Footing::Ground:
        if (world.height(at) < 0.1f && !(b.half.y > 3.0f && high > 0.1f)) return Obstacle::UnderWater;
        return Obstacle::None;
    case Footing::Floor: return s.position.y < 0.1f ? Obstacle::UnderWater : Obstacle::None;
    case Footing::Deck: {
        if (high > kPierDeck + (b.quay ? 2.5f : 0.5f)) return Obstacle::TooSteep; // a quay is cut into the beach
        if (low < -16.0f) return Obstacle::TooDeep;
        const bool joins = std::ranges::any_of(h.pieces, [&](const Built& p) {
            return p.id != ignore && p.spec().footing == Footing::Deck && overlap(b, s, p.spec(), p.site(), 0.12f);
        });
        return joins || high > 0.55f ? Obstacle::None : Obstacle::NeedsShore;
    }
    }
    return Obstacle::None;
}

Obstacle affordable(const Homestead& h, uint32_t gold, const Buildable& b) {
    if (b.furniture() && h.stocked(static_cast<uint8_t>(itemType(kPieces[static_cast<size_t>(b.piece)].id)))) return Obstacle::None;
    for (const Material& m : b.cost)
        if (h.stocked(m.type()) < m.count) return Obstacle::NoMaterial;
    return gold < b.gold ? Obstacle::NoGold : Obstacle::None;
}

Obstacle roomToSettle(const WorldGenerator& world, const Island& island, glm::vec2 at, float yaw) {
    const Homestead none{.cellX = static_cast<int16_t>(island.cellX), .cellZ = static_cast<int16_t>(island.cellZ)};
    for (const Built& p : firstPieces(at, yaw))
        if (const Obstacle o = roomFor(none, world, island, p.spec(), p.site()); o != Obstacle::None) return o;
    return Obstacle::None;
}

namespace {
void putDown(LayoutContext& ctx, const Buildable& b, Site s, uint16_t id) {
    if (b.furniture()) {
        const FurniturePiece& f = kPieces[static_cast<size_t>(b.piece)];
        ctx.layout.furniture.push_back({{f.kind, s.position, s.yaw, f.variant}, pieceMesh(static_cast<size_t>(b.piece), 0), id});
    } else if (b.build) b.build(ctx, s);
}
} // namespace

IslandLayout sketchOf(const Buildable& b, const Site& s, const WorldGenerator& world, const Island& island) {
    IslandLayout layout;
    LayoutContext ctx{world, island, layout, Rng(b.half.x > 0.0f ? 7u : 8u)};
    putDown(ctx, b, s, 0);
    return layout;
}

std::shared_ptr<const IslandLayout> layoutOf(const Homestead& h, const WorldGenerator& world, const Island& island) {
    auto layout = std::make_shared<IslandLayout>();
    LayoutContext ctx{world, island, *layout, Rng(0)};
    std::vector<Section> sections;
    for (const Built& p : h.pieces) {
        const Buildable& b = p.spec();
        ctx.rng = Rng(hashCombine(hashCombine(island.seed, 0x40e57eadu), p.id)); // each looks the same however many others there are
        Site s = p.site();
        if (!b.work.empty()) {
            const Work* w = h.work(p.id);
            s.step = w ? w->step : 0;
        }
        if (b.footing == Footing::Ground) s.position.y = world.height(flat(s.position)); // it follows the digging
        if (b.footing == Footing::Floor && std::ranges::none_of(h.pieces, [&](const Built& o) { return standsOn(p, o); })) s.position.y = world.height(flat(s.position));
        if (b.footing == Footing::Deck && !b.quay) sections.push_back({flat(p.position), facing(p.yaw)});
        putDown(ctx, b, s, p.id);
    }
    ctx.rng = Rng(hashCombine(island.seed, 0xba5eu));
    harbour(ctx, std::move(sections), h);
    quaysides(ctx, h);
    return layout;
}

// --- Fields

const Plot* Homestead::plot(uint16_t piece) const {
    const auto it = std::ranges::find(plots, piece, &Plot::piece);
    return it == plots.end() ? nullptr : &*it;
}
const Beast* Homestead::beast(uint16_t id) const {
    const auto it = std::ranges::find(beasts, id, &Beast::id);
    return it == beasts.end() ? nullptr : &*it;
}
const Work* Homestead::work(uint16_t piece) const {
    const auto it = std::ranges::find(works, piece, &Work::piece);
    return it == works.end() ? nullptr : &*it;
}
const Settler* Homestead::settler(uint8_t id) const {
    const auto it = std::ranges::find(settlers, id, &Settler::id);
    return it == settlers.end() ? nullptr : &*it;
}
const Built* fieldInReach(const Homestead& h, glm::vec3 feet, float yaw) {
    const glm::vec2 there = flat(feet) + 0.9f * facing(yaw);
    const Built* best = nullptr;
    float least = 0.35f;
    for (const Built& p : h.pieces)
        if (p.spec().field && std::abs(p.position.y - feet.y) < 1.5f)
            if (const float d = away(p.spec(), p.site(), there); d < least) least = d, best = &p;
    return best;
}
const Built* waterInReach(const Homestead& h, glm::vec3 feet, float yaw) {
    const Built* best = nullptr;
    float least = 1.5f;
    for (const Built& p : h.pieces) {
        if (!p.spec().water || std::abs(p.position.y - feet.y) > 1.8f) continue;
        const glm::vec2 to = flat(p.position) - flat(feet);
        if (glm::dot(to, facing(yaw)) < 0.35f * glm::length(to)) continue;
        if (const float d = away(p.spec(), p.site(), flat(feet)); d < least) least = d, best = &p;
    }
    return best;
}
std::vector<const Built*> fallow(const Homestead& h, glm::vec3 feet, float reach) {
    std::vector<const Built*> all;
    const auto far = [&](const Built* p) { return glm::length(flat(p->position) - flat(feet)); };
    for (const Built& p : h.pieces)
        if (p.spec().field && !h.plot(p.id) && far(&p) < reach) all.push_back(&p);
    std::ranges::stable_sort(all, {}, far);
    return all;
}
bool cartFor(const Homestead& h, const Built& field) {
    static const uint16_t cart = buildableIndex("hand-cart");
    return std::ranges::any_of(h.pieces, [&](const Built& p) { return p.kind == cart && glm::length(flat(p.position) - flat(field.position)) < kCartReach; });
}

// --- Landscaping

namespace {
int units(float metres) { return static_cast<int>(std::lround(metres / WorldEdits::kStep)); }
// How much of a change is let through at p: none where something stands on ground of its own. What the
// change is made for (`by`, of the kind `b`) has a say too: all of it where that is nearer, or as high.
float yields(const Homestead& h, glm::vec2 p, const Buildable* b = nullptr, const Site* by = nullptr) {
    float share = 1.0f;
    const float own = by ? std::max(away(*b, *by, p), 0.0f) : 0.0f;
    for (const Built& o : h.pieces) {
        if (o.spec().footing != Footing::Level || (by && (flat(by->position) == flat(o.position) || std::abs(by->position.y - o.position.y) < 0.02f))) continue;
        const float d = away(o.spec(), o.site(), p);
        share = std::min(share, std::max(smooth((d - 1.2f) / 2.5f), by ? smooth((d - own) / 0.8f) : 0.0f));
    }
    return share;
}
template <class F> std::vector<std::array<int, 3>> around(glm::vec2 lo, glm::vec2 hi, F&& f) {
    std::vector<std::array<int, 3>> points;
    const glm::ivec2 a = glm::ivec2(glm::floor(lo / WorldEdits::kSpacing)), b = glm::ivec2(glm::ceil(hi / WorldEdits::kSpacing));
    for (int z = a.y; z <= b.y; ++z)
        for (int x = a.x; x <= b.x; ++x) f(x, z, glm::vec2(x, z) * WorldEdits::kSpacing, points);
    return points;
}
} // namespace

float givesWay(const Homestead& h, glm::vec2 p) { return yields(h, p); }

std::vector<std::array<int, 3>> strokePoints(const Homestead& h, const WorldGenerator& world, const LandStroke& stroke) {
    const WorldEdits& edits = world.edits();
    const WorldGenerator& made = world.asMade();
    const float r = std::clamp(stroke.radius, kLeastBrush, kLargestBrush);
    return around(stroke.at - r, stroke.at + r, [&](int x, int z, glm::vec2 p, auto& points) {
        const float d = glm::length(p - stroke.at);
        const float weight = smooth((r - d) / (0.7f * r)) * yields(h, p);
        if (weight < 0.01f) return;
        const int before = edits.point(x, z);
        const float base = made.height(p), now = static_cast<float>(before) * WorldEdits::kStep;
        float next = now;
        switch (stroke.brush) {
        case Brush::Raise: next = now + 0.35f * weight; break;
        case Brush::Lower: next = now - 0.35f * weight; break;
        case Brush::Level: next = now + std::clamp(stroke.height - base - now, -0.6f, 0.6f) * weight; break;
        case Brush::Smooth: {
            float mean = 0.0f;
            for (const auto& [i, k] : {std::pair(1, 0), std::pair(-1, 0), std::pair(0, 1), std::pair(0, -1)})
                mean += 0.25f * (made.height(p + glm::vec2(i, k) * WorldEdits::kSpacing) + static_cast<float>(edits.point(x + i, z + k)) * WorldEdits::kStep);
            next = now + 0.5f * weight * (mean - base - now);
            break;
        }
        case Brush::Count: break;
        }
        next = std::clamp(next, -kMostLift, kMostLift);
        if (next < now) next = std::max(next, std::min(kBrushDepth - base, now)); // the sea is deep enough there
        if (const int u = units(next); u != before) points.push_back({x, z, u});
    });
}

float levelFor(const WorldGenerator& world, const Buildable& b, const Site& s) {
    float sum = 0.0f, high = -1e9f;
    int count = 0;
    corners(b, s, 0.0f, [&](glm::vec2 p) { const float y = world.height(p); sum += y, high = std::max(high, y), ++count; });
    const float mean = sum / static_cast<float>(count);
    return std::max(std::min(mean + 0.15f, high), 0.75f); // the sea comes up to that when it is rough
}

std::vector<std::array<int, 3>> quayPoints(const Homestead& h, const WorldGenerator& world, const Buildable& b, const Site& s) {
    const WorldGenerator& made = world.asMade();
    constexpr float kFade = 4.0f;
    const float reach = glm::length(b.half) + kFade + 1.0f, top = s.position.y - 0.12f;
    return around(flat(s.position) - reach, flat(s.position) + reach, [&](int x, int z, glm::vec2 p, auto& points) {
        const float off = away(b, s, p), weight = (1.0f - smooth((off - 1.0f) / kFade)) * yields(h, p);
        if (weight < 0.01f) return;
        const int before = world.edits().point(x, z);
        const float now = static_cast<float>(before) * WorldEdits::kStep, ground = made.height(p) + now;
        // What is higher than the quay goes. The dry land behind it comes up to its edge; the sea bed stays as it is
        const float want = ground > top ? top : off > -0.5f ? glm::mix(ground, top, smooth((ground - 0.25f) / 0.45f)) : ground;
        const float next = std::clamp(now + weight * (want - ground), -kMostLift, kMostLift);
        if (const int u = units(next); u != before) points.push_back({x, z, u});
    });
}

std::vector<std::array<int, 3>> levelPoints(const Homestead& h, const WorldGenerator& world, const Buildable& b, const Site& s, float height) {
    const WorldGenerator& made = world.asMade();
    const glm::vec3 round = footprint(b, s);
    constexpr float kFlat = 2.4f, kFade = 4.5f; // metres beyond the walls: the grid is coarse, and smoothed
    const float reach = round.z + kFlat + kFade;
    return around(glm::vec2(round) - reach, glm::vec2(round) + reach, [&](int x, int z, glm::vec2 p, auto& points) {
        const float weight = (1.0f - smooth((away(b, s, p) - kFlat) / kFade)) * yields(h, p, &b, &s);
        if (weight < 0.01f) return;
        const int before = world.edits().point(x, z);
        const float now = static_cast<float>(before) * WorldEdits::kStep;
        const float next = std::clamp(now + weight * (height - made.height(p) - now), -kMostLift, kMostLift);
        if (const int u = units(next); u != before) points.push_back({x, z, u});
    });
}

// --- The yard

bool storable(uint8_t type) {
    if (type >= itemTypes().size()) return false;
    const ItemType& t = itemTypes()[type];
    return t.goods() || t.furniture();
}
uint16_t traderPays(uint8_t type) { // less than on the market of an island that has none, but they come and fetch it
    return type < itemTypes().size() ? static_cast<uint16_t>(std::max(std::lround(0.9f * static_cast<float>(itemTypes()[type].price)), 1l)) : uint16_t{0};
}
uint16_t traderAsks(uint8_t type) { return type < itemTypes().size() ? static_cast<uint16_t>(std::max(std::lround(1.25f * static_cast<float>(itemTypes()[type].price)), 2l)) : uint16_t{0}; }

} // namespace ocean
