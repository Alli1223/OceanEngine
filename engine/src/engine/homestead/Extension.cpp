#include "engine/homestead/Extension.hpp"

#include <glm/common.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {
glm::vec2 turned(glm::vec2 p, float yaw) { return {std::cos(yaw) * p.x + std::sin(yaw) * p.y, -std::sin(yaw) * p.x + std::cos(yaw) * p.y}; }
} // namespace

Extension extension(const Homestead& h, const WorldGenerator& world, const Island& island, const Built& house, HousePlan plan) {
    Extension e{.now = house};
    const HouseType* base = buildables()[house.kind].house;
    if (!base || !extendable(*base)) return e.obstacle = Obstacle::Fixed, e;
    if (!possible(*base, plan)) return e.obstacle = Obstacle::TooMany, e;
    // Worked out without keeping it: somebody may only be wondering
    const HouseType next = extended(*base, plan);
    const Buildable row = houseRow(next), &before = house.spec();
    const glm::vec2 shift = turned(planShift(plan) - planShift({house.plan}), house.yaw);
    e.now.plan = plan.code;
    e.now.position += glm::vec3(shift.x, 0.0f, shift.y);

    for (const Material& m : row.cost) {
        const auto had = std::ranges::find(before.cost, m.item, &Material::item);
        const int more = m.count - (had == before.cost.end() ? 0 : had->count);
        if (more) (more > 0 ? e.price : e.back).materials.push_back({m.item, std::abs(more)});
    }
    for (const Material& m : before.cost)
        if (std::ranges::find(row.cost, m.item, &Material::item) == row.cost.end()) e.back.materials.push_back(m);
    if (row.gold > before.gold) e.price.gold = row.gold - before.gold;
    else e.back.gold = before.gold - row.gold;

    // What stood in it stays where it is, as long as there is a floor under it and no wall through it
    Homestead without = h;
    std::erase_if(without.pieces, [&](const Built& p) { return p.id == house.id || standsOn(p, house); });
    for (const Built& p : h.pieces) {
        if (p.id == house.id || !standsOn(p, house)) continue;
        const glm::vec2 d{p.position.x - e.now.position.x, p.position.z - e.now.position.z}, in = turned(d, -house.yaw);
        const float y = p.position.y - e.now.position.y;
        const glm::vec2 room = next.half + glm::vec2(0.0f, in.y > 0.0f ? next.porch : 0.0f);
        const glm::vec3 size = p.spec().furniture() ? furnitureSize(kPieces[static_cast<size_t>(p.spec().piece)].kind) : glm::vec3(p.spec().half.x, p.spec().height, p.spec().half.y);
        if (std::abs(in.x) > room.x || std::abs(in.y) > room.y || y > next.eaves() - 0.2f || runsInto(next, {in.x, y, in.y}, p.yaw - house.yaw, size)) e.away.push_back(p.id);
    }
    e.obstacle = roomFor(without, world, island, row, e.now.site());
    return e;
}

} // namespace ocean
