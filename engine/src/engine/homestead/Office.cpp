#include "engine/homestead/Office.hpp"

#include "engine/world/HouseType.hpp"

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {
glm::vec3 inWorld(const Site& s, glm::vec3 p) {
    const float c = std::cos(s.yaw), n = std::sin(s.yaw);
    return s.position + glm::vec3(c * p.x + n * p.z, p.y, -n * p.x + c * p.z);
}
struct Row {
    std::string_view house, style;
    int size;
};
constexpr std::array kRows{Row{"land office", "Logs", 0}, Row{"stone office", "Stone", 0}, Row{"whitewashed office", "Whitewash", 0}, Row{"paper office", "Paper and tiles", 0},
                           Row{"timber lodge", "Logs", 1}, Row{"stone house", "Stone", 1}, Row{"whitewashed villa", "Whitewash", 1}, Row{"tiled house", "Paper and tiles", 1},
                           Row{"great lodge", "Logs", 2}, Row{"stone manor", "Stone", 2}, Row{"grand villa", "Whitewash", 2}, Row{"tiled hall", "Paper and tiles", 2}};
} // namespace

bool isOffice(std::string_view house) { return std::ranges::contains(kRows, house, &Row::house); }
const std::vector<Office>& offices() {
    static const std::vector<Office> all = [] {
        std::vector<Office> list;
        for (const Row& r : kRows) list.push_back({r.house, r.style, r.size, buildableIndex("house:" + std::string(r.house))});
        return list;
    }();
    return all;
}
const Office* officeOf(uint16_t buildable) {
    const auto it = std::ranges::find(offices(), buildable, &Office::kind);
    return it == offices().end() ? nullptr : &*it;
}

Obstacle affordable(const Homestead& h, uint32_t gold, const Price& price) {
    for (const Material& m : price.materials)
        if (h.stocked(m.type()) < m.count) return Obstacle::NoMaterial;
    return gold < price.gold ? Obstacle::NoGold : Obstacle::None;
}

glm::vec3 planTable(const Built& office) {
    glm::vec3 at = kPlanTable;
    if (const HouseType* house = office.spec().house)
        if (const auto it = std::ranges::find(house->furniture, Furniture::ChartTable, &Furnishing::kind); it != house->furniture.end()) at = {it->at.x, house->floor, it->at.z};
    return inWorld(office.site(), at);
}
glm::vec3 beforeTable(const Built& office) { return planTable(office) + glm::vec3(std::sin(office.yaw), 0.0f, std::cos(office.yaw)) * 1.1f; }

Rebuilding rebuilding(const Homestead& h, const WorldGenerator& world, const Island& island, const Office& to) {
    Rebuilding r;
    const Built& old = h.pieces.front();
    const Buildable &from = old.spec(), &b = buildables()[to.kind];
    const Office* now = officeOf(old.kind);
    r.moves = from.house->half != b.house->half;
    const glm::vec3 shift{from.house->half.x - b.house->half.x, 0.0f, from.house->half.y + from.house->porch - b.house->half.y - b.house->porch};
    r.site = {inWorld(old.site(), shift), old.yaw};
    // All of it for a larger one; a quarter for a coat of another style, or less of a house
    const bool larger = !now || to.size > now->size;
    for (const Material& m : b.cost) r.price.materials.push_back({m.item, larger ? m.count : (m.count + 3) / 4});
    r.price.gold = larger ? (to.size == 2 ? 450u : 180u) : 30u * static_cast<uint32_t>(to.size + 1);

    Homestead without = h;
    for (const Built& p : h.pieces) {
        if (p.id == old.id) continue;
        const bool flat = p.spec().group == BuildGroup::Paths && p.spec().height < 0.3f && overlap(b, r.site, p.spec(), p.site(), -0.06f);
        if (r.moves && (flat || standsOn(p, old))) r.away.push_back(p.id);
    }
    std::erase_if(without.pieces, [&](const Built& p) { return p.id == old.id || std::ranges::contains(r.away, p.id); });
    if (!r.moves) return r;
    r.obstacle = roomFor(without, world, island, b, r.site);
    if (r.obstacle == Obstacle::Occupied)
        for (const Built& p : without.pieces)
            if (!r.blocked && overlap(b, r.site, p.spec(), p.site(), -0.06f)) r.blocked = p.id;
    return r;
}

} // namespace ocean
