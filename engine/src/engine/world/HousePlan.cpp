#include "engine/world/HousePlan.hpp"

#include "engine/core/Log.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <deque>
#include <mutex>
#include <optional>
#include <tuple>

namespace ocean {

namespace {

using F = Furniture;
constexpr float kWall = HouseType::kWall, kCell = 0.2f;
constexpr size_t kMostPlanned = (static_cast<size_t>(PropKind::PlannedHouseLast) - static_cast<size_t>(PropKind::PlannedHouse) + 1) / 2;

// The rooms of a storey as a grid, doorways between them shut: where is it, and what is it?
class Rooms {
public:
    Rooms(const HouseType& h, int storey) : m_h(h), m_storey(storey) {
        m_nx = static_cast<int>(std::ceil(2.0f * h.half.x / kCell - 0.01f)), m_nz = static_cast<int>(std::ceil(2.0f * h.half.y / kCell - 0.01f));
        m_room.assign(static_cast<size_t>(m_nx * m_nz), 0);
        for (int i = 0; i < m_nx * m_nz; ++i)
            if (!m_room[static_cast<size_t>(i)]) fill(i, ++m_count);
        const HouseOpening& door = h.mainDoor();
        if (storey == 0) m_main = at({door.at, h.half.y - kWall - 0.3f});
        else if (h.stairs) m_main = at({h.stairs->foot + h.stairs->direction * (h.stairs->run * static_cast<float>(h.stairs->risers) + 0.35f), h.stairs->z}); // where one comes up
        for (const Furnishing& f : h.furniture)
            if ((f.kind == F::Toilet || f.kind == F::HighTankToilet) && std::abs(f.at.y - h.level(storey)) < 0.5f) m_wash = at({f.at.x, f.at.z});
    }
    int at(glm::vec2 p) const {
        const int x = std::clamp(static_cast<int>((p.x + m_h.half.x) / kCell), 0, m_nx - 1), z = std::clamp(static_cast<int>((p.y + m_h.half.y) / kCell), 0, m_nz - 1);
        return m_room[static_cast<size_t>(z * m_nx + x)];
    }
    int main() const { return m_main; }
    float strangeness(glm::vec2 p) const { const int r = at(p); return r == m_main ? 0.0f : r == m_wash ? 90.0f : 25.0f; } // nobody likes to go through there

private:
    glm::vec2 middle(int i) const { return (glm::vec2(static_cast<float>(i % m_nx), static_cast<float>(i / m_nx)) + 0.5f) * kCell - m_h.half; }
    bool apart(glm::vec2 a, glm::vec2 b) const {
        return std::ranges::any_of(m_h.walls, [&](const InnerWall& w) {
            const int k = w.alongX ? 1 : 0;
            return w.storey == m_storey && (a[k] < w.at) != (b[k] < w.at) && 0.5f * (a + b)[1 - k] > w.from - kWall - 0.05f && 0.5f * (a + b)[1 - k] < w.to + kWall + 0.05f; // and through the outer wall it ends at
        });
    }
    void fill(int from, int room) {
        std::vector<int> todo{from};
        while (!todo.empty()) {
            const int i = todo.back();
            todo.pop_back();
            if (m_room[static_cast<size_t>(i)]) continue;
            m_room[static_cast<size_t>(i)] = room;
            const int x = i % m_nx, z = i / m_nx;
            const auto go = [&](int nx, int nz) {
                if (nx < 0 || nz < 0 || nx >= m_nx || nz >= m_nz) return;
                const int n = nz * m_nx + nx;
                if (!m_room[static_cast<size_t>(n)] && !apart(middle(i), middle(n))) todo.push_back(n);
            };
            go(x + 1, z), go(x - 1, z), go(x, z + 1), go(x, z - 1);
        }
    }
    const HouseType& m_h;
    int m_storey, m_nx = 0, m_nz = 0, m_count = 0, m_main = 0, m_wash = -1;
    std::vector<int> m_room;
};

struct Box { // on the floor
    glm::vec2 lo, hi;
    bool meets(const Box& o) const { return lo.x < o.hi.x && hi.x > o.lo.x && lo.y < o.hi.y && hi.y > o.lo.y; }
};
Box boxOf(const Furnishing& f) {
    const glm::vec3 e = furnitureExtent(f.kind, f.variant);
    const float c = std::abs(std::cos(f.yaw)), s = std::abs(std::sin(f.yaw));
    const glm::vec2 span{c * e.x + s * e.z, s * e.x + c * e.z}, at{f.at.x, f.at.z};
    return {at - span, at + span};
}
// How much of a pity it would be to have this out of the way
float dear(Furniture kind) {
    switch (kind) {
    case F::Bed: case F::Futon: case F::FourPoster: case F::Bunk: case F::Toilet: case F::WashStand: case F::Hearth: case F::Stove: return 40.0f;
    case F::Rug: case F::Cat: case F::HangingLamp: case F::Herbs: return 0.05f;
    default: return 1.0f + furnitureSize(kind).x;
    }
}
bool hangs(Furniture kind) { return kind == F::HangingLamp || kind == F::Herbs || kind == F::Rug; } // in nobody's way
float costOf(const HouseType& h, int storey, const Box& box) {
    float sum = 0.0f;
    for (const Furnishing& f : h.furniture)
        if (!hangs(f.kind) && std::abs(f.at.y - h.level(storey)) < 0.5f && boxOf(f).meets(box)) sum += dear(f.kind);
    return sum;
}
bool needed(Furniture kind) { return kind == F::Bed || kind == F::Futon || kind == F::FourPoster || kind == F::Bunk || kind == F::Toilet || kind == F::WashStand; }
// What nobody can do without is put up somewhere else afterwards: see resettle()
using Homeless = std::vector<std::pair<Furnishing, int>>; // and its storey
void clearAway(HouseType& h, int storey, const Box& box, Homeless& homeless) {
    std::erase_if(h.furniture, [&](const Furnishing& f) {
        if (hangs(f.kind) || std::abs(f.at.y - h.level(storey)) >= 0.5f || !boxOf(f).meets(box)) return false;
        if (needed(f.kind)) homeless.emplace_back(f, storey);
        return true;
    });
}

// Is this place taken: by furniture, a wall, a doorway, the stairs, a door, or a window that it would cover?
bool taken(const HouseType& h, int storey, const Box& box, float top) {
    for (const Furnishing& f : h.furniture)
        if (!hangs(f.kind) && std::abs(f.at.y - h.level(storey)) < 0.5f && furnitureMount(f.kind) != Mount::Wall && boxOf(f).meets(box)) return true;
    for (const InnerWall& w : h.walls) {
        if (w.storey != storey) continue;
        if ((w.alongX ? Box{{w.from, w.at - InnerWall::kHalf}, {w.to, w.at + InnerWall::kHalf}} : Box{{w.at - InnerWall::kHalf, w.from}, {w.at + InnerWall::kHalf, w.to}}).meets(box)) return true;
        for (const float t : w.doorways)
            if (const glm::vec2 m = w.alongX ? glm::vec2(t, w.at) : glm::vec2(w.at, t), r = w.alongX ? glm::vec2(0.47f, 0.7f) : glm::vec2(0.7f, 0.47f); Box{m - r, m + r}.meets(box)) return true;
    }
    if (h.stairs && h.storeys > 1) {
        const glm::vec4 hole = h.stairwell();
        if (Box{{hole.x - 0.75f, hole.y}, {hole.z + 0.75f, hole.w}}.meets(box)) return true;
    }
    for (const HouseOpening& o : h.openings) {
        if (o.storey != storey || (!o.door && top < o.sill + 0.1f)) continue;
        const bool ends = o.side == Side::Front || o.side == Side::Back;
        const float out = o.side == Side::Front || o.side == Side::Right ? 1.0f : -1.0f, wall = out * (ends ? h.half.y : h.half.x), in = wall - out * (o.door ? 1.1f : 0.6f), w = 0.5f * o.width + 0.05f;
        if ((ends ? Box{{o.at - w, std::min(wall, in)}, {o.at + w, std::max(wall, in)}} : Box{{std::min(wall, in), o.at - w}, {std::max(wall, in), o.at + w}}).meets(box)) return true;
    }
    return false;
}

// How much of a floor one can get to from the door or the stairs: 1 if that is all of it, and less for every thing one needs but cannot reach
float walkable(const HouseType& h, int storey) {
    constexpr float kStep = 0.1f;
    const std::vector<Solid> solids = houseSolids(h);
    const int nx = static_cast<int>(std::lround(2.0f * h.half.x / kStep)), nz = static_cast<int>(std::lround(2.0f * h.half.y / kStep));
    const float floor = h.level(storey);
    const glm::vec4 hole = h.stairwell();
    std::vector<char> open(static_cast<size_t>(nx * nz), 1);
    int all = 0, reached = 0;
    for (const Solid& s : solids) {
        if (s.top() <= floor + 0.48f || s.bottom() >= floor + 1.75f) continue;
        const float r = glm::length(glm::vec2(s.half.x, s.half.z)) + 0.3f;
        const int x0 = std::max(static_cast<int>((s.center.x - r + h.half.x) / kStep), 0), x1 = std::min(static_cast<int>((s.center.x + r + h.half.x) / kStep), nx - 1);
        const int z0 = std::max(static_cast<int>((s.center.z - r + h.half.y) / kStep), 0), z1 = std::min(static_cast<int>((s.center.z + r + h.half.y) / kStep), nz - 1);
        for (int z = z0; z <= z1; ++z)
            for (int x = x0; x <= x1; ++x) {
                const glm::vec2 q = glm::max(glm::abs(s.toLocal((glm::vec2(x, z) + 0.5f) * kStep - h.half)) - glm::vec2(s.half.x, s.half.z), 0.0f);
                if (glm::length(q) < 0.3f) open[static_cast<size_t>(z * nx + x)] = 0;
            }
    }
    for (int z = 0; z < nz; ++z)
        for (int x = 0; x < nx; ++x) {
            const glm::vec2 p = (glm::vec2(x, z) + 0.5f) * kStep - h.half;
            char& o = open[static_cast<size_t>(z * nx + x)];
            if (storey > 0 && p.x > hole.x && p.x < hole.z && p.y > hole.y && p.y < hole.w) o = 0;
            all += o;
        }
    glm::vec2 from{h.mainDoor().at, h.half.y - 0.05f};
    if (storey > 0) from = {h.stairs->foot + h.stairs->direction * (h.stairs->run * static_cast<float>(h.stairs->risers) + 0.33f), h.stairs->z};
    std::vector<glm::ivec2> todo{glm::ivec2((from + h.half) / kStep)};
    while (!todo.empty()) {
        const glm::ivec2 c = todo.back();
        todo.pop_back();
        if (c.x < 0 || c.y < 0 || c.x >= nx || c.y >= nz || open[static_cast<size_t>(c.y * nx + c.x)] != 1) continue;
        open[static_cast<size_t>(c.y * nx + c.x)] = 2, ++reached;
        for (const glm::ivec2 n : {glm::ivec2(1, 0), {-1, 0}, {0, 1}, {0, -1}}) todo.push_back(c + n);
    }
    const auto missed = [&](const Box& box) {
        for (int z = 0; z < nz; ++z)
            for (int x = 0; x < nx; ++x)
                if (open[static_cast<size_t>(z * nx + x)] == 2 && glm::length(glm::max(glm::max(box.lo - (glm::vec2(x, z) + 0.5f) * kStep + h.half, (glm::vec2(x, z) + 0.5f) * kStep - h.half - box.hi), 0.0f)) < 0.45f) return false;
        return true;
    };
    float share = static_cast<float>(reached) / static_cast<float>(std::max(all, 1));
    if (storey + 1 < h.storeys) {
        const glm::vec2 foot{h.stairs->foot - h.stairs->direction * 0.35f, h.stairs->z};
        if (missed({foot - 0.1f, foot + 0.1f})) share -= 1.0f;
    }
    for (const Furnishing& f : h.furniture) {
        const glm::vec2 size{furnitureSize(f.kind).x, furnitureSize(f.kind).z}, half = std::abs(std::sin(f.yaw)) > 0.7f ? glm::vec2(size.y, size.x) : size, at{f.at.x, f.at.z};
        if (needed(f.kind) && std::abs(f.at.y - floor) < 0.5f && missed({at - half, at + half})) share -= 0.3f;
    }
    return share;
}

// Furniture that shuts somebody off from a part of the house has to go, the piece that opens up most of it first
void makeWay(HouseType& h) {
    for (int s = 0; s < h.storeys; ++s)
        for (float share = walkable(h, s); share < 0.95f;) {
            size_t which = h.furniture.size();
            float most = share + 0.01f;
            for (size_t i = 0; i < h.furniture.size(); ++i) {
                const Furnishing f = h.furniture[i];
                if (hangs(f.kind) || needed(f.kind) || std::abs(f.at.y - h.level(s)) >= 0.5f || furnitureSize(f.kind).y <= 0.0f) continue;
                HouseType without = h;
                without.furniture.erase(without.furniture.begin() + static_cast<std::ptrdiff_t>(i));
                if (const float then = walkable(without, s); then > most) most = then, which = i;
            }
            if (which == h.furniture.size()) break;
            h.furniture.erase(h.furniture.begin() + static_cast<std::ptrdiff_t>(which)), share = most;
        }
}

// With nothing in it but what has to be there
HouseType bare(const HouseType& h) {
    HouseType b = h;
    std::erase_if(b.furniture, [](const Furnishing& f) { return !needed(f.kind) && f.kind != F::Hearth; });
    return b;
}
// The cheapest that is good, out of as many as there is time to try
template <class T, class Good> std::optional<T> firstThat(std::vector<std::pair<float, T>>& list, const Good& good) {
    if (list.empty()) return std::nullopt;
    std::ranges::stable_sort(list, {}, &std::pair<float, T>::first);
    const size_t step = std::max<size_t>(list.size() / 200, 1);
    for (size_t i = 0; i < list.size(); i += i < 40 ? 1 : step)
        if (good(list[i].second)) return list[i].second;
    return std::nullopt;
}

// Another place along a wall, in the same room if there is one
bool settle(HouseType& h, const Furnishing& f, int storey) {
        const Rooms rooms(h, storey);
        const int before = rooms.at({f.at.x, f.at.z});
        const glm::vec2 in = h.half - kWall, size{furnitureSize(f.kind).x, furnitureSize(f.kind).z};
        std::vector<std::pair<float, Furnishing>> places;
        const auto along = [&](bool alongX, float face, float into) { // a wall, and the side of it that the room is on
            const float reach = (alongX ? in.x : in.y) - size.x;
            for (float t = -reach; t <= reach + 0.001f; t += 0.05f) {
                const float d = face + into * (size.y + 0.02f);
                const glm::vec2 at = alongX ? glm::vec2(t, d) : glm::vec2(d, t), half = alongX ? size : glm::vec2(size.y, size.x);
                if (std::abs(at.x) + half.x > in.x + 0.01f || std::abs(at.y) + half.y > in.y + 0.01f || taken(h, storey, {at - half + 0.01f, at + half - 0.01f}, furnitureSize(f.kind).y)) continue;
                const int room = rooms.at(at);
                float side = reach - std::abs(t); // to the next corner, so that it is out of the way
                for (const InnerWall& w : h.walls)
                    if (w.storey == storey && w.alongX != alongX) side = std::min(side, std::max(std::abs(w.at - t) - size.x, 0.0f));
                const float cost = (room == before ? 0.0f : room == rooms.main() ? 20.0f : 10.0f + rooms.strangeness(at) * 0.5f) + side;
                places.push_back({cost, {f.kind, {at.x, h.level(storey), at.y}, alongX ? (into > 0.0f ? 0.0f : 3.1415927f) : into * 1.5707963f, f.variant}});
            }
        };
        for (const float s : {-1.0f, 1.0f}) along(true, s * in.y, -s), along(false, s * in.x, -s);
        for (const InnerWall& w : h.walls)
            if (w.storey == storey)
                for (const float s : {-1.0f, 1.0f}) along(w.alongX, w.at + s * InnerWall::kHalf, s);
        if (const auto best = firstThat(places, [&](const Furnishing& place) {
                HouseType then = bare(h);
                then.furniture.push_back(place);
                return walkable(then, storey) >= 0.95f;
            }))
            return h.furniture.push_back(*best), true;
    return false;
}
void resettle(HouseType& h, Homeless& homeless) {
    for (auto& [f, storey] : homeless) {
        if (settle(h, f, storey) || (f.kind != F::Bed && f.kind != F::FourPoster)) continue;
        f.kind = F::Bunk, f.variant = 0; // takes up half as much room
        settle(h, f, storey);
    }
    homeless.clear();
}

// Where in this wall a doorway is least in the way; what stands there goes.
void openDoorway(HouseType& h, InnerWall& wall, float inwards, Homeless& homeless) { // inwards: the side of the house as it was
    const Rooms rooms(h, wall.storey);
    const auto room = [&](float t) {
        const float d0 = wall.at + inwards * 0.06f, d1 = wall.at + inwards * 0.85f, half = 0.5f * InnerWall::kDoor + 0.04f;
        return wall.alongX ? Box{{t - half, std::min(d0, d1)}, {t + half, std::max(d0, d1)}} : Box{{std::min(d0, d1), t - half}, {std::max(d0, d1), t + half}};
    };
    const auto beside = [&](float t) { const float d = wall.at + inwards * 0.45f; return wall.alongX ? glm::vec2(t, d) : glm::vec2(d, t); };
    float best = 0.5f * (wall.from + wall.to), least = 1e9f;
    for (float t = wall.from + 0.62f; t <= wall.to - 0.62f; t += 0.05f) {
        float cost = costOf(h, wall.storey, room(t)) + rooms.strangeness(beside(t)) + 0.15f * std::abs(t);
        for (const InnerWall& w : h.walls) // not where another wall meets it
            if (w.storey == wall.storey && w.alongX != wall.alongX && std::abs(w.at - t) < 0.62f && std::min(std::abs(w.from - wall.at), std::abs(w.to - wall.at)) < 0.4f) cost += 200.0f;
        if (h.stairs && h.storeys > 1) { // nor behind the stairs, or over the hole they come up through
            const glm::vec4 hole = h.stairwell();
            if (room(t).meets({{hole.x - 0.05f, hole.y}, {hole.z + 0.05f, hole.w}})) cost += 200.0f;
        }
        if (cost < least) least = cost, best = t;
    }
    clearAway(h, wall.storey, room(best), homeless);
    wall.doorways = {best};
}

// For a house that had none: along X, in the room behind the front door
void fitStairs(HouseType& h, Homeless& homeless) {
    const Rooms rooms(h, 0);
    std::vector<std::pair<float, HouseStairs>> places;
    const auto wayOf = [](const HouseStairs& st) {
        const float end = st.foot + st.direction * st.run * 10.0f, before = st.foot - st.direction * 0.75f;
        return Box{{std::min(before, end), st.z - 0.5f}, {std::max(before, end), st.z + 0.5f}};
    };
    const float reach = h.half.x - kWall, deep = h.half.y - kWall;
    for (const float run : {0.27f, 0.24f, 0.215f}) {
        for (float z = -deep + 0.5f; z <= deep - 0.5f; z += 0.1f)
            for (const float d : {-1.0f, 1.0f})
                for (float foot = -reach + 0.1f; foot <= reach - 0.1f; foot += 0.1f) {
                    const HouseStairs st{.foot = foot, .z = z, .direction = d, .run = run};
                    const float end = foot + d * run * 10.0f, before = foot - d * 0.75f;
                    if (std::abs(before) > reach || std::abs(end + d * 0.75f) > reach) continue; // a step to stand on, below and above
                    const Box all = wayOf(st);
                    float cost = (0.27f - run) * 60.0f + costOf(h, 0, all);
                    for (float x = all.lo.x + 0.1f; x < all.hi.x && cost < 500.0f; x += 0.3f)
                        for (const float dz : {-0.45f, 0.45f})
                            if (rooms.at({x, z + dz}) != rooms.main()) cost += 500.0f;
                    for (const HouseOpening& o : h.openings) {
                        if (o.storey != 0) continue;
                        const bool ends = o.side == Side::Front || o.side == Side::Back;
                        const float wall = (ends ? h.half.y : h.half.x) * (o.side == Side::Front || o.side == Side::Right ? 1.0f : -1.0f), w = 0.5f * o.width + (o.door ? 0.15f : 0.0f), in = wall - std::copysign(o.door ? 1.1f : 0.5f, wall);
                        const Box before0 = ends ? Box{{o.at - w, std::min(wall, in)}, {o.at + w, std::max(wall, in)}} : Box{{std::min(wall, in), o.at - w}, {std::max(wall, in), o.at + w}};
                        if (before0.meets(all)) cost += o.door ? 500.0f : 3.0f;
                    }
                    for (const InnerWall& w : h.walls)
                        for (const float t : w.doorways)
                            if (const glm::vec2 m = w.alongX ? glm::vec2(t, w.at) : glm::vec2(w.at, t); w.storey == 0 && all.meets({m - 0.62f, m + 0.62f})) cost += 300.0f;
                    const float toWall = deep - 0.5f - std::abs(z);
                    cost += 0.8f * std::min(toWall, 1.0f) + (toWall > 0.05f && toWall < 0.75f ? 2.0f : 0.0f); // along a wall, and no slot behind them
                    places.emplace_back(cost, st);
                }
    }
    const HouseStairs best = firstThat(places, [&](const HouseStairs& st) {
        HouseType then = bare(h);
        Homeless gone;
        clearAway(then, 0, wayOf(st), gone);
        then.stairs = st, ++then.storeys;
        return walkable(then, 0) >= 0.95f;
    }).value_or(places.front().second);
    const Box way = wayOf(best);
    clearAway(h, 0, way, homeless);
    std::erase_if(h.furniture, [&](const Furnishing& f) { return f.kind == F::HangingLamp && boxOf(f).meets(way); });
    h.stairs = best;
}

void furnishAnnex(HouseType& h, AnnexSide side, Annex what, glm::vec2 lo, glm::vec2 hi) { // the room between those corners
    const bool japan = h.paint == HousePaint::Japan;
    const glm::vec2 mid = 0.5f * (lo + hi);
    const int lamp = japan ? 1 : 0;
    const float outer = side == AnnexSide::Left ? -1.0f : 1.0f;
    const Side wall = side == AnnexSide::Left ? Side::Left : Side::Right;
    h.put(F::HangingLamp, mid.x, mid.y, 0.0f, lamp);
    if (what == Annex::Bedroom) {
        const F bed = japan ? F::Futon : F::Bed;
        const float x = side == AnnexSide::Back ? lo.x + furnitureSize(bed).x + 0.03f : outer * (h.half.x - kWall - furnitureSize(bed).x - 0.03f);
        h.against(Side::Back, x, bed, japan ? 1 : h.paint == HousePaint::Island ? 1 : 3);
        h.put(F::Rug, side == AnnexSide::Back ? lo.x + 2.6f : mid.x, side == AnnexSide::Back ? mid.y : lo.y + 3.1f, side == AnnexSide::Back ? 1.5708f : 0.0f, 3);
        if (side == AnnexSide::Back) h.against(Side::Back, hi.x - 0.75f, japan ? F::Tansu : F::SeaChest, 1);
        else h.against(Side::Front, outer * (h.half.x - kWall - furnitureExtent(japan ? F::Tansu : F::SeaChest, 1).x - 0.05f), japan ? F::Tansu : F::SeaChest, 1);
    } else if (what == Annex::Washroom) {
        if (side == AnnexSide::Back) {
            h.against(Side::Back, lo.x + 0.48f, F::Bathtub);
            h.against(Side::Back, lo.x + 1.65f, F::Toilet);
            h.against(Side::Back, hi.x - 0.45f, F::WashStand, 1);
            h.put(F::Rug, lo.x + 1.7f, mid.y + 0.3f, 0.0f, 1);
        } else {
            h.against(Side::Back, outer * (h.half.x - kWall - 0.48f), F::Bathtub);
            h.against(wall, lo.y + 2.45f, F::Toilet);
            h.against(wall, hi.y - 0.50f, F::WashStand, 1);
            h.put(F::Rug, mid.x - 0.2f * outer, lo.y + 2.5f, 0.0f, 1);
        }
    }
}

bool covered(const HouseType& h, const HouseOpening& o) { // by furniture
    const bool ends = o.side == Side::Front || o.side == Side::Back;
    const float out = o.side == Side::Front || o.side == Side::Right ? 1.0f : -1.0f, face = (ends ? h.half.y : h.half.x) * out, in = face - 0.62f * out, w = 0.5f * o.width;
    const Box before = ends ? Box{{o.at - w, std::min(face, in)}, {o.at + w, std::max(face, in)}} : Box{{std::min(face, in), o.at - w}, {std::max(face, in), o.at + w}};
    return std::ranges::any_of(h.furniture, [&](const Furnishing& f) {
        const float top = furnitureMount(f.kind) == Mount::Wall ? 2.0f : furnitureSize(f.kind).y;
        return !hangs(f.kind) && std::abs(f.at.y - h.level(o.storey)) < 0.5f && top > o.sill + 0.1f && boxOf(f).meets(before);
    });
}

// No window where furniture or another wall is in the way, or too near the next one
void tryWindow(HouseType& h, Side side, float at, int storey) {
    const bool ends = side == Side::Front || side == Side::Back;
    const float reach = (ends ? h.half.x : h.half.y) - 0.35f;
    const bool paper = h.finish == WallFinish::Paper;
    HouseOpening o{side, at, 0.95f, 1.0f, 0.95f, storey, false};
    for (const HouseOpening& other : h.openings)
        if (!other.door && other.storey == 0 && other.side == Side::Front && other.sill < 2.0f) o.width = std::min(other.width, 1.2f), o.sill = other.sill, o.height = other.height;
    if (paper && side == Side::Back) o.sill = 0.95f, o.height = 1.1f;
    if (std::abs(at) + 0.5f * o.width > reach) return;
    for (const HouseOpening& other : h.openings)
        if (other.side == side && other.storey == storey && std::abs(other.at - at) < 0.5f * (other.width + o.width) + (h.shutters ? 0.95f : 0.25f)) return;
    for (const InnerWall& w : h.walls)
        if (w.storey == storey && w.alongX != ends && std::abs(w.at - at) < 0.5f * o.width + 0.15f && std::max(std::abs(w.from), std::abs(w.to)) > (ends ? h.half.y : h.half.x) - 0.5f) return;
    if (covered(h, o)) return;
    h.openings.push_back(o);
}

} // namespace

const char* annexName(Annex annex) {
    constexpr std::array<const char*, static_cast<size_t>(Annex::Count)> kNames{"Nothing", "Empty room", "Bedroom", "Washroom"};
    return kNames[std::min(static_cast<size_t>(annex), kNames.size() - 1)];
}

bool extendable(const HouseType& h) { return h.use == HouseUse::Home && !isPlanned(h.outside); }
bool possible(const HouseType& h, HousePlan plan) { return plan.code == 0 || (extendable(h) && h.storeys + plan.floors() <= std::max(kMostFloors, h.storeys)); }

glm::vec2 planShift(HousePlan plan) {
    const auto there = [&](AnnexSide s) { return plan.annex(s) != Annex::None ? 0.5f * kAnnexDepth : 0.0f; };
    return {there(AnnexSide::Right) - there(AnnexSide::Left), -there(AnnexSide::Back)};
}

HouseType extended(const HouseType& base, HousePlan plan) {
    HouseType h = base;
    Homeless homeless;
    const bool left = plan.annex(AnnexSide::Left) != Annex::None, right = plan.annex(AnnexSide::Right) != Annex::None, back = plan.annex(AnnexSide::Back) != Annex::None;
    // --- The stairs find their place first: the doorways of the new rooms then keep clear of them
    if (const int more = plan.floors(); more > 0) {
        if (!h.stairs) fitStairs(h, homeless);
        else { // somewhere to stand before the next flight
            const HouseStairs& st = *h.stairs;
            const float before = st.foot - st.direction * 0.8f;
            clearAway(h, base.storeys - 1, {{std::min(before, st.foot), st.z - 0.5f * st.width}, {std::max(before, st.foot), st.z + 0.5f * st.width}}, homeless);
        }
        h.storeys += more;
    }

    // --- The house as it was, in the new space
    const glm::vec2 shift = planShift(plan), old = base.half;
    h.half += glm::vec2((left ? 0.5f : 0.0f) + (right ? 0.5f : 0.0f), back ? 0.5f : 0.0f) * kAnnexDepth;
    for (Furnishing& f : h.furniture) f.at.x -= shift.x, f.at.z -= shift.y;
    for (auto& [f, storey] : homeless) f.at.x -= shift.x, f.at.z -= shift.y;
    for (HouseOpening& o : h.openings) o.at -= o.side == Side::Front || o.side == Side::Back ? shift.x : shift.y;
    for (InnerWall& w : h.walls) {
        const float along = w.alongX ? shift.x : shift.y;
        w.at -= w.alongX ? shift.y : shift.x, w.from -= along, w.to -= along;
        for (float& d : w.doorways) d -= along;
    }
    for (float& x : h.dormers) x -= shift.x;
    h.balconyAt -= shift.x;
    if (h.stairs) h.stairs->foot -= shift.x, h.stairs->z -= shift.y;
    const float wider = h.roof.shape == RoofShape::GableX ? h.half.y / old.y : h.roof.shape == RoofShape::GableZ ? h.half.x / old.x : std::min(h.half.x / old.x, h.half.y / old.y);
    h.roof.rise *= std::min(std::sqrt(wider), 1.25f);

    // --- New rooms: what was the outer wall has a doorway now
    const glm::vec2 in = h.half - kWall;
    const float x0 = -old.x - shift.x + kWall - InnerWall::kHalf, x1 = old.x - shift.x - kWall + InnerWall::kHalf, z0 = -old.y - shift.y + kWall - InnerWall::kHalf;
    for (int s = 0; s < base.storeys; ++s) {
        std::vector<std::pair<InnerWall, float>> fresh;
        if (left) fresh.push_back({{false, x0, -in.y, in.y, {}, s}, 1.0f});
        if (right) fresh.push_back({{false, x1, -in.y, in.y, {}, s}, -1.0f});
        if (back) fresh.push_back({{true, z0, left ? x0 : -in.x, right ? x1 : in.x, {}, s}, 1.0f});
        // All of them stand before the first doorway is chosen: none leads into the corner of another new room
        const size_t first = h.walls.size();
        for (const auto& [wall, inwards] : fresh) h.walls.push_back(wall);
        for (size_t i = 0; i < fresh.size(); ++i) {
            InnerWall wall = h.walls[first + i];
            if (!wall.alongX && back) { // not from the room behind
                InnerWall part = wall;
                part.from = z0 + 0.1f;
                openDoorway(h, part, fresh[i].second, homeless);
                wall.doorways = part.doorways;
            } else openDoorway(h, wall, fresh[i].second, homeless);
            h.walls[first + i].doorways = wall.doorways;
        }
    }
    std::vector<std::tuple<AnnexSide, glm::vec2, glm::vec2>> fresh;
    for (const AnnexSide side : {AnnexSide::Left, AnnexSide::Right, AnnexSide::Back}) {
        if (plan.annex(side) == Annex::None) continue;
        const glm::vec2 lo = side == AnnexSide::Left ? glm::vec2(-in.x, -in.y) : side == AnnexSide::Right ? glm::vec2(x1 + InnerWall::kHalf, -in.y) : glm::vec2(left ? x0 + InnerWall::kHalf : -in.x, -in.y);
        const glm::vec2 hi = side == AnnexSide::Left ? glm::vec2(x0 - InnerWall::kHalf, in.y) : side == AnnexSide::Right ? glm::vec2(in.x, in.y) : glm::vec2(right ? x1 - InnerWall::kHalf : in.x, z0 - InnerWall::kHalf);
        furnishAnnex(h, side, plan.annex(side), lo, hi);
        fresh.emplace_back(side, lo, hi);
    }
    resettle(h, homeless);
    std::erase_if(h.openings, [&](const HouseOpening& o) { return !o.door && covered(h, o); }); // the outer walls took their windows along
    for (const auto& [side, lo, hi] : fresh) {
        const glm::vec2 mid = 0.5f * (lo + hi);
        for (int s = 0; s < base.storeys; ++s) {
            if (s > 0) h.put(F::HangingLamp, mid.x, mid.y, 0.0f, h.paint == HousePaint::Japan ? 1 : 0, s);
            if (side == AnnexSide::Back) tryWindow(h, Side::Back, mid.x, s), tryWindow(h, Side::Back, lo.x + 0.75f * (hi.x - lo.x), s), tryWindow(h, Side::Back, lo.x + 0.25f * (hi.x - lo.x), s);
            else tryWindow(h, Side::Front, mid.x, s), tryWindow(h, side == AnnexSide::Left ? Side::Left : Side::Right, 0.0f, s);
        }
    }

    // --- More floors, each with the windows of the one below
    if (const int more = plan.floors(); more > 0) {
        for (HouseOpening& o : h.openings) if (!o.door && o.sill > 2.0f) o.sill += h.storey * static_cast<float>(more); // high up in the gable
        const int top = base.storeys - 1;
        std::vector<HouseOpening> below;
        for (const HouseOpening& o : h.openings) if (o.storey == top && !o.door && o.sill < 2.0f) below.push_back(o);
        for (int s = base.storeys; s < base.storeys + more; ++s) {
            for (HouseOpening o : below) {
                if (o.sill < 0.3f) o.sill = 1.0f, o.height = 0.95f, o.width = std::min(o.width, 1.0f); // that was the way to a balcony
                o.storey = s, h.openings.push_back(o);
            }
            if (top == 0) tryWindow(h, Side::Front, h.mainDoor().at, s);
        }
        const glm::vec4 hole = h.stairwell();
        for (int s = base.storeys; s < h.storeys; ++s) // over the part without the stairs
            h.put(F::HangingLamp, 0.0f, std::clamp(hole.y > -hole.w ? 0.5f * (hole.y - in.y) : 0.5f * (hole.w + in.y), -in.y + 0.6f, in.y - 0.6f), 0.0f, h.paint == HousePaint::Japan ? 1 : 0, s);
    }
    makeWay(h);
    return h;
}

// --- The ones there are

namespace {
struct Register {
    std::mutex mutex;
    struct Row {
        const HouseType* base;
        HousePlan plan;
        HouseType house;
    };
    std::deque<Row> rows; // stay where they are
    std::array<std::atomic<const HouseType*>, kMostPlanned> byKind{};
};
Register& registered() {
    static Register all;
    return all;
}
} // namespace

const HouseType* planned(const HouseType& base, HousePlan plan) {
    if (plan.code == 0) return &base;
    if (!possible(base, plan)) return nullptr;
    Register& all = registered();
    std::scoped_lock lock(all.mutex);
    for (const Register::Row& r : all.rows)
        if (r.base == &base && r.plan == plan) return &r.house;
    if (all.rows.size() >= kMostPlanned) {
        log::warn("There are {} kinds of extended houses already: a {} stays as it is", kMostPlanned, base.id);
        return nullptr;
    }
    const size_t n = all.rows.size();
    all.rows.push_back({&base, plan, extended(base, plan)});
    HouseType& h = all.rows.back().house;
    h.outside = static_cast<PropKind>(static_cast<size_t>(PropKind::PlannedHouse) + 2 * n);
    all.byKind[n].store(&h, std::memory_order_release);
    return &h;
}

const HouseType* plannedHouse(PropKind outside) {
    if (!isPlanned(outside)) return nullptr;
    const size_t i = static_cast<size_t>(outside) - static_cast<size_t>(PropKind::PlannedHouse);
    return i % 2 ? nullptr : registered().byKind[i / 2].load(std::memory_order_acquire);
}

bool runsInto(const HouseType& h, glm::vec3 at, float yaw, glm::vec3 half) {
    if (half.y <= 0.05f) return false;
    const float c = std::cos(yaw), s = std::sin(yaw);
    const glm::vec2 x{c, -s}, z{s, c};
    for (const Solid& o : houseSolids(h)) {
        if (o.top() < at.y + 0.08f || o.bottom() > at.y + half.y - 0.02f) continue;
        const glm::vec2 d{o.center.x - at.x, o.center.z - at.z}, ox{std::cos(o.yaw), -std::sin(o.yaw)}, oz{std::sin(o.yaw), std::cos(o.yaw)};
        const auto apart = [&](glm::vec2 axis) {
            const float mine = std::abs(glm::dot(x, axis)) * half.x + std::abs(glm::dot(z, axis)) * half.z, theirs = std::abs(glm::dot(ox, axis)) * o.half.x + std::abs(glm::dot(oz, axis)) * o.half.z;
            return std::abs(glm::dot(d, axis)) > mine + theirs - 0.03f;
        };
        if (!apart(x) && !apart(z) && !apart(ox) && !apart(oz)) return true;
    }
    return false;
}

} // namespace ocean
